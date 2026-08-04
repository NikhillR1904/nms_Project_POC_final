/*********************************************************************
 *  nms_thread.h - MULTITHREADING SUPPORT (POSIX pthreads)
 *
 *  WHAT IS THREADED
 *  ----------------
 *    Monitoring        - devices are polled by several worker threads
 *                        at the same time instead of one by one
 *    Fault Detection   - runs inside each worker thread, so a device's
 *                        thresholds are checked by the same thread
 *                        that just read its sensors
 *    Alarm Management  - alarms raised from many threads at once are
 *                        protected by a mutex
 *    Dashboard         - a background thread refreshes ui/data.js on a
 *                        timer while the user is still in the menu
 *    Log Management    - logEvent() is made safe for concurrent calls
 *
 *  THE LOCKING RULES  (read this before adding code)
 *  -------------------------------------------------
 *  Five mutexes, each guarding one kind of shared thing:
 *
 *      nmsDeviceLock  devices[], deviceCount, the hash index
 *      nmsAlarmLock   alarms[], alarmCount
 *      nmsLogLock     nms_log.txt
 *      nmsDashLock    ui/data.js
 *      nmsPrintLock   the console (keeps output lines from mixing)
 *
 *  All five are RECURSIVE. That matters because our functions call
 *  each other: raiseAlarm() calls logEvent(), pollDevices() calls
 *  checkThresholds() which calls raiseAlarm(). With a plain mutex a
 *  thread that already holds a lock would freeze when it tried to
 *  take the same lock again. A recursive mutex simply counts, so
 *  nested calls are safe and no deadlock is possible.
 *
 *  WHY PARALLEL POLLING IS SAFE
 *  ----------------------------
 *  Each worker thread is given its OWN slice of the device array
 *  (thread 0 takes devices 0-4, thread 1 takes 5-9, and so on). Two
 *  threads never touch the same Device, so the readings themselves
 *  need no lock. Only genuinely shared things - the alarm list, the
 *  log file, the console - are locked.
 *
 *  BUILD NOTE
 *  ----------
 *  Compiling and linking needs the -pthread flag. The Makefile
 *  already includes it; the README shows the one-line gcc command.
 *********************************************************************/

#ifndef NMS_THREAD_H
#define NMS_THREAD_H

#include "nms_types.h"
#include <pthread.h>

/* How many worker threads share out the polling work. */
#define POLL_THREADS 4

/* ---------------- the five shared-data mutexes ---------------- */
extern pthread_mutex_t nmsDeviceLock;
extern pthread_mutex_t nmsAlarmLock;
extern pthread_mutex_t nmsLogLock;
extern pthread_mutex_t nmsDashLock;
extern pthread_mutex_t nmsPrintLock;

/* A sixth, internal mutex guards the background threads' stop flags.
 * Those flags are written by the main thread and read by the worker,
 * so without it the two would race. */
extern pthread_mutex_t nmsCtrlLock;

/* ---------------- start-up / shutdown ---------------- */

/* Creates all five mutexes. Call once, before any thread starts. */
void nmsThreadInit(void);

/* Stops the background threads and destroys the mutexes. */
void nmsThreadShutdown(void);

/* ---------------- Monitoring + Fault Detection ---------------- */

/* Runs ONE polling cycle using POLL_THREADS worker threads.
 * Same end result as the single-threaded pollDevices(), just faster
 * on multi-core machines. */
void pollDevicesParallel(void);

/* Runs several parallel cycles back to back, printing timings. */
void startParallelMonitoring(void);

/* ---------------- background monitoring thread ---------------- */

/* Starts a thread that keeps polling every `intervalSec` seconds
 * while the user carries on using the menus.
 * Returns 1 if the thread started, 0 if one is already running. */
int  startBackgroundMonitoring(int intervalSec);

/* Asks the background thread to finish, then waits for it. */
void stopBackgroundMonitoring(void);

/* 1 while the background monitor is running, otherwise 0. */
int  isBackgroundMonitoringRunning(void);

/* ---------------- Dashboard refresh thread ---------------- */

/* Starts a thread that rewrites ui/data.js every `intervalSec`
 * seconds so the browser dashboard stays live. */
int  startDashboardRefresh(int intervalSec);

/* Stops the dashboard refresh thread and waits for it. */
void stopDashboardRefresh(void);

/* ---------------- alarm batching (used during parallel polls) --- */

/* While batch mode is on, raiseAlarm() keeps the alarm in memory but
 * skips its immediate saveAlarms() disk write. The caller writes once
 * at the end instead of once per alarm - much faster when several
 * threads raise alarms together. Pass 1 to enable, 0 to disable. */
void setAlarmBatchMode(int on);
int  getAlarmBatchMode(void);

/* ---------------- thread-safe time formatting ---------------- */
/*  The C library's localtime() returns a pointer to ONE shared static
 *  struct. Two threads calling it at the same moment overwrite each
 *  other's result - a real race, and one ThreadSanitizer flags.
 *
 *  nmsLocalTime() is the reentrant replacement: the caller supplies
 *  its own struct tm, so nothing is shared. Use it everywhere instead
 *  of localtime().                                                   */
struct tm *nmsLocalTime(const time_t *t, struct tm *out);

/* ---------------- convenience wrappers ---------------- */
/* Thin helpers so module code reads clearly, e.g. lockDevices(). */
void lockDevices(void);
void unlockDevices(void);
void lockAlarms(void);
void unlockAlarms(void);
void lockPrint(void);
void unlockPrint(void);

#endif /* NMS_THREAD_H */
