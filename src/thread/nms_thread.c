/*********************************************************************
 *  nms_thread.c - MULTITHREADING SUPPORT (POSIX pthreads)
 *
 *  Implements everything described in include/nms_thread.h:
 *      - the five recursive mutexes
 *      - parallel polling (Monitoring + Fault Detection)
 *      - the background monitoring thread
 *      - the background dashboard refresh thread
 *      - alarm batch mode
 *********************************************************************/

#include "nms_thread.h"
#include "monitoring.h"
#include "fault.h"
#include "device.h"
#include "alarm.h"
#include "dashboard.h"
#include "logger.h"
#include "common.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <pthread.h>  /* pthread_mutex_lock */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#define sleep(x) Sleep((x) * 1000)
#else
#include <unistd.h>
#endif      /* sleep() */

/* ================================================================
 *  THE FIVE MUTEXES
 * ================================================================ */
pthread_mutex_t nmsDeviceLock;
pthread_mutex_t nmsAlarmLock;
pthread_mutex_t nmsLogLock;
pthread_mutex_t nmsDashLock;
pthread_mutex_t nmsPrintLock;
pthread_mutex_t nmsCtrlLock;

static int mutexesReady = 0;      /* guards against double-init */

/* Creates one recursive mutex. See the header for why recursive. */
static void makeRecursiveMutex(pthread_mutex_t *m)
{
    pthread_mutexattr_t attr;

    (void)pthread_mutexattr_init(&attr);
    (void)pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    (void)pthread_mutex_init(m, &attr);
    (void)pthread_mutexattr_destroy(&attr);
}

void nmsThreadInit(void)
{
    if (mutexesReady != 0)
    {
        return;
    }
    makeRecursiveMutex(&nmsDeviceLock);
    makeRecursiveMutex(&nmsAlarmLock);
    makeRecursiveMutex(&nmsLogLock);
    makeRecursiveMutex(&nmsDashLock);
    makeRecursiveMutex(&nmsPrintLock);
    makeRecursiveMutex(&nmsCtrlLock);
    mutexesReady = 1;
}

/* ---------------- convenience wrappers ----------------
 *  MISRA 14.4  - the condition is an explicit comparison, not a bare int
 *  MISRA 15.6  - every if has braces, even for a single statement
 *  MISRA 17.7  - the pthread return value is deliberately discarded
 *                with (void): a lock on a valid, initialised mutex
 *                cannot fail here, and there is no caller to report to
 * ------------------------------------------------------------------ */
void lockDevices(void)
{
    if (mutexesReady != 0)
    {
        (void)pthread_mutex_lock(&nmsDeviceLock);
    }
}

void unlockDevices(void)
{
    if (mutexesReady != 0)
    {
        (void)pthread_mutex_unlock(&nmsDeviceLock);
    }
}

void lockAlarms(void)
{
    if (mutexesReady != 0)
    {
        (void)pthread_mutex_lock(&nmsAlarmLock);
    }
}

void unlockAlarms(void)
{
    if (mutexesReady != 0)
    {
        (void)pthread_mutex_unlock(&nmsAlarmLock);
    }
}

void lockPrint(void)
{
    if (mutexesReady != 0)
    {
        (void)pthread_mutex_lock(&nmsPrintLock);
    }
}

void unlockPrint(void)
{
    if (mutexesReady != 0)
    {
        (void)pthread_mutex_unlock(&nmsPrintLock);
    }
}

/* ================================================================
 *  THREAD-SAFE TIME FORMATTING
 *
 *  localtime() hands back a pointer to one shared static buffer, so
 *  two threads calling it together corrupt each other's result. The
 *  _r / _s variants write into a caller-supplied struct instead.
 * ================================================================ */
struct tm *nmsLocalTime(const time_t *t, struct tm *out)
{
    if ((t == NULL) || (out == NULL))
    {
        return NULL;
    }
#ifdef _WIN32
    (void)localtime_s(out, t);              /* Windows / MSVC + MinGW */
#else
    (void)localtime_r(t, out);              /* POSIX                  */
#endif
    return out;
}

/* ================================================================
 *  ALARM BATCH MODE
 * ================================================================ */
static int alarmBatchMode = 0;

void setAlarmBatchMode(int on) { alarmBatchMode = on ? 1 : 0; }
int  getAlarmBatchMode(void)   { return alarmBatchMode; }

/* ================================================================
 *  PARALLEL POLLING  (Monitoring + Fault Detection)
 *
 *  Each worker thread receives a start index and an end index and
 *  handles only that slice of devices[]. Because the slices never
 *  overlap, two threads can never write to the same Device, so the
 *  sensor readings need no lock at all.
 * ================================================================ */

typedef struct
{
    int threadNo;      /* 0, 1, 2 ... - used only for the printout   */
    int start;         /* first device index this thread handles     */
    int end;           /* one past the last index                    */
    int polled;        /* how many devices it actually processed     */
} PollJob;

/* ---------------------------------------------------------------
 *  Thread-safe random numbers
 *
 *  rand() keeps ONE hidden seed shared by the whole program, so two
 *  threads calling it at the same moment fight over that seed. The
 *  POSIX fix is rand_r(), but MinGW on Windows does not provide it.
 *
 *  This little generator avoids the problem entirely: the seed lives
 *  in the caller's own variable, so each thread has its own. It is a
 *  standard "linear congruential generator" - the same formula the C
 *  standard shows as an example rand() implementation.
 * --------------------------------------------------------------- */
static int nextRandom(unsigned int *seed)
{
    unsigned int bits;

    /* multiply, add, and keep the high bits (they vary the most) */
    *seed = (*seed * 1103515245u) + 12345u;

    /* MISRA 10.8: finish the unsigned arithmetic first, then make one
     * conversion of a simple value - not of a composite expression. */
    bits = (*seed >> 16) & 0x7FFFu;
    return (int)bits;                           /* 0 .. 32767 */
}

/* The function every worker thread runs. */
static void *pollWorker(void *arg)
{
    PollJob     *job = (PollJob *)arg;
    int          i;
    int          offset;
    unsigned int seed;

    /* Each thread seeds its own generator differently, so the four
     * workers do not all produce the same readings. 7919 is just a
     * prime that spreads the starting points apart. */
    /* MISRA 10.8: compute in int, then convert the plain result. */
    offset = (job->threadNo + 1) * 7919;
    seed   = (unsigned int)time(NULL) + (unsigned int)offset;

    job->polled = 0;

    for (i = job->start; i < job->end; i++)
    {
        Device *d = &devices[i];      /* this slice belongs to us alone */

        /* -------- simulate live sensor readings --------
         * nextRandom(&seed) uses this thread's own seed, so no two
         * threads can corrupt each other's random state. */
        d->cpuUsage       = nextRandom(&seed) % 101;
        d->memoryUsage    = nextRandom(&seed) % 101;
        d->signalStrength = -(50 + (nextRandom(&seed) % 71));
        const int tempStep = nextRandom(&seed) % 60;
        d->temperature     = 30.0f + (float)tempStep;

        /* -------- performance counters (Module 5) -------- */
        d->totalPolls++;
        d->cpuSum += d->cpuUsage;
        d->memSum += d->memoryUsage;
        if (d->cpuUsage    > d->peakCpu) { d->peakCpu = d->cpuUsage;    }
        if (d->memoryUsage > d->peakMem) { d->peakMem = d->memoryUsage; }

        /* Console output IS shared, so it is locked - otherwise two
         * threads printing at once would interleave mid-line. */
        lockPrint();
        (void)printf("  [thread %d] Device %d (%s): CPU=%d%% MEM=%d%% "
               "SIG=%ddBm TEMP=%.1fC\n",
               job->threadNo, d->deviceId, d->name,
               d->cpuUsage, d->memoryUsage,
               d->signalStrength, d->temperature);
        unlockPrint();

        /* -------- Fault Detection runs in this same thread -------- */
        /* checkThresholds() may call raiseAlarm(), which takes
         * nmsAlarmLock internally - that is the only shared state
         * touched here. */
        checkThresholds(i);

        job->polled++;
    }
    return NULL;
}

void pollDevicesParallel(void)
{
    pthread_t threads[POLL_THREADS];
    PollJob   jobs[POLL_THREADS];
    int       t;
    int       created = 0;
    int       count;
    int       per;
    int       start;

    lockDevices();
    count = deviceCount;
    unlockDevices();

    if (count == 0)
    {
        (void)printf("No devices to monitor. Ask ADMIN to add devices first.\n");
        return;
    }

    (void)printf("\n--- Parallel poll: %d device(s) across %d thread(s) ---\n",
           count, POLL_THREADS);

    /* Alarms are written to disk once at the end, not once each. */
    setAlarmBatchMode(1);

    /* -------- split the array into equal slices -------- */
    per   = (count + POLL_THREADS - 1) / POLL_THREADS;   /* round up */
    start = 0;

    for (t = 0; (t < POLL_THREADS) && (start < count); t++)
    {
        jobs[t].threadNo = t;
        jobs[t].start    = start;
        jobs[t].end      = start + per;
        if (jobs[t].end > count)
        {
            jobs[t].end = count;      /* last thread gets the remainder */
        }
        jobs[t].polled   = 0;

        if (pthread_create(&threads[t], NULL, pollWorker, &jobs[t]) != 0)
        {
            /* If a thread cannot start, do its work on this thread so
             * no device is skipped. */
            (void)printf("  [warn] thread %d could not start - polling inline\n", t);
            (void)pollWorker(&jobs[t]);
        }
        else
        {
            created++;
        }
        start = jobs[t].end;
    }

    /* -------- wait for every worker to finish -------- */
    for (t = 0; t < created; t++)
    {
        (void)pthread_join(threads[t], NULL);
    }

    /* -------- back on one thread: save once, refresh once -------- */
    setAlarmBatchMode(0);

    lockAlarms();
    saveAlarms();
    unlockAlarms();

    lockDevices();
    saveDevices();
    unlockDevices();

    exportDashboardData();
    logEvent("Parallel polling cycle completed");

    (void)printf("--- Parallel poll finished (%d device(s)) ---\n", count);
}

void startParallelMonitoring(void)
{
    int    cycles;
    int    c;
    time_t begin;
    time_t finish;

    cycles = readInt("Enter number of parallel cycles to run (1-20): ", 1, 20);

    begin = time(NULL);
    for (c = 1; c <= cycles; c++)
    {
        (void)printf("\n========== PARALLEL CYCLE %d ==========\n", c);
        pollDevicesParallel();
    }
    finish = time(NULL);

    (void)printf("\n%d parallel cycle(s) finished in %ld second(s).\n",
           cycles, (long)(finish - begin));
    (void)printf("Check alarms and the dashboard for the results.\n");
}

/* ================================================================
 *  BACKGROUND MONITORING THREAD
 *
 *  Keeps polling on a timer while the user is still using the menus,
 *  which is what a real NMS does - monitoring never pauses just
 *  because an operator opened a screen.
 * ================================================================ */

static pthread_t bgMonitorThread;
static int       bgMonitorRunning  = 0;   /* 1 while the thread lives  */
static int       bgMonitorStop     = 0;   /* set to 1 to ask it to end */
static int       bgMonitorInterval = 5;   /* seconds between polls     */

/* The stop flag is written by the main thread and read by the worker.
 * Reading or writing it through these two helpers - both of which take
 * nmsCtrlLock - keeps that access race-free. */
static void setBgStop(int v)
{
    (void)pthread_mutex_lock(&nmsCtrlLock);
    bgMonitorStop = v;
    (void)pthread_mutex_unlock(&nmsCtrlLock);
}

static int getBgStop(void)
{
    int v;
    (void)pthread_mutex_lock(&nmsCtrlLock);
    v = bgMonitorStop;
    (void)pthread_mutex_unlock(&nmsCtrlLock);
    return v;
}

static void *backgroundMonitor(void *arg)
{
    int slept;
    (void)arg;                        /* no argument needed */

    while (!getBgStop())
    {
        /* Sleep one second at a time so a stop request is noticed
         * quickly instead of after the whole interval. */
        for (slept = 0; (slept < bgMonitorInterval) && (getBgStop() == 0); slept++)
        {
            (void)sleep(1);
        }
        if (getBgStop() != 0)
        {
            break;
        }

        lockDevices();
        if (deviceCount > 0)
        {
            lockPrint();
            (void)printf("\n[background monitor] running a poll cycle...\n");
            unlockPrint();

            pollDevices();            /* the ordinary single-threaded poll */
        }
        unlockDevices();
    }

    bgMonitorRunning = 0;
    return NULL;
}

int startBackgroundMonitoring(int intervalSec)
{
    if (bgMonitorRunning != 0)
    {
        (void)printf("Background monitoring is already running.\n");
        return 0;
    }
    /* MISRA 17.8: parameters are read-only, so clamp a local copy. */
    int seconds = intervalSec;
    if (seconds < 1)
    {
        seconds = 1;
    }

    bgMonitorInterval = seconds;
    setBgStop(0);

    if (pthread_create(&bgMonitorThread, NULL, backgroundMonitor, NULL) != 0)
    {
        (void)printf("[ERROR] Could not start the background monitor thread.\n");
        return 0;
    }

    bgMonitorRunning = 1;
    (void)printf("Background monitoring started (every %d second(s)).\n",
           intervalSec);
    logEvent("Background monitoring thread started");
    return 1;
}

void stopBackgroundMonitoring(void)
{
    if (!bgMonitorRunning)
    {
        return;
    }
    setBgStop(1);
    (void)pthread_join(bgMonitorThread, NULL);
    bgMonitorRunning = 0;
    (void)printf("Background monitoring stopped.\n");
    logEvent("Background monitoring thread stopped");
}

int isBackgroundMonitoringRunning(void)
{
    return bgMonitorRunning;
}

/* ================================================================
 *  DASHBOARD REFRESH THREAD
 *
 *  Rewrites ui/data.js on a timer so the browser dashboard keeps
 *  showing current values without the user doing anything.
 * ================================================================ */

static pthread_t dashThread;
static int       dashRunning  = 0;
static int       dashStop     = 0;
static int       dashInterval = 3;

/* Same pattern as the background monitor's stop flag. */
static void setDashStop(int v)
{
    (void)pthread_mutex_lock(&nmsCtrlLock);
    dashStop = v;
    (void)pthread_mutex_unlock(&nmsCtrlLock);
}

static int getDashStop(void)
{
    int v;
    (void)pthread_mutex_lock(&nmsCtrlLock);
    v = dashStop;
    (void)pthread_mutex_unlock(&nmsCtrlLock);
    return v;
}

static void *dashboardRefresher(void *arg)
{
    int slept;
    (void)arg;

    while (!getDashStop())
    {
        for (slept = 0; (slept < dashInterval) && (getDashStop() == 0); slept++)
        {
            (void)sleep(1);
        }
        if (getDashStop() != 0)
        {
            break;
        }
        exportDashboardData();        /* takes nmsDashLock internally */
    }

    dashRunning = 0;
    return NULL;
}

int startDashboardRefresh(int intervalSec)
{
    if (dashRunning != 0)
    {
        (void)printf("Dashboard auto-refresh is already running.\n");
        return 0;
    }
    /* MISRA 17.8: parameters are read-only, so clamp a local copy. */
    int seconds = intervalSec;
    if (seconds < 1)
    {
        seconds = 1;
    }

    dashInterval = seconds;
    setDashStop(0);

    if (pthread_create(&dashThread, NULL, dashboardRefresher, NULL) != 0)
    {
        (void)printf("[ERROR] Could not start the dashboard refresh thread.\n");
        return 0;
    }

    dashRunning = 1;
    (void)printf("Dashboard auto-refresh started (every %d second(s)).\n",
           intervalSec);
    logEvent("Dashboard refresh thread started");
    return 1;
}

void stopDashboardRefresh(void)
{
    if (!dashRunning)
    {
        return;
    }
    setDashStop(1);
    (void)pthread_join(dashThread, NULL);
    dashRunning = 0;
    (void)printf("Dashboard auto-refresh stopped.\n");
    logEvent("Dashboard refresh thread stopped");
}

/* ================================================================
 *  SHUTDOWN
 * ================================================================ */
void nmsThreadShutdown(void)
{
    stopBackgroundMonitoring();
    stopDashboardRefresh();

    if (!mutexesReady)
    {
        return;
    }
    (void)pthread_mutex_destroy(&nmsDeviceLock);
    (void)pthread_mutex_destroy(&nmsAlarmLock);
    (void)pthread_mutex_destroy(&nmsLogLock);
    (void)pthread_mutex_destroy(&nmsDashLock);
    (void)pthread_mutex_destroy(&nmsPrintLock);
    (void)pthread_mutex_destroy(&nmsCtrlLock);
    mutexesReady = 0;
}
