/*********************************************************************
 *  test_integration.c - INTEGRATION TEST SUITE
 *
 *  HOW THIS DIFFERS FROM tests/test_nms.c
 *  --------------------------------------
 *  test_nms.c is a UNIT test suite: it checks one function at a time
 *  in isolation ("does raiseAlarm() add exactly one alarm?").
 *
 *  This file checks that the modules work together CORRECTLY AS A
 *  SYSTEM - the paths where a bug lives in the seam between two
 *  modules rather than inside either one:
 *
 *      Monitoring  -> Fault Detection -> Alarm -> Log -> Dashboard
 *      Device CRUD -> Hash index      -> Persistence
 *      Threads     -> shared alarm list / log file / device array
 *
 *  Like the unit suite, it supplies its own main(), its own copies of
 *  the global data, and scripted stand-ins for the input helpers, so
 *  every scenario runs end to end with no keyboard input.
 *
 *  Build:  make integration
 *  Run  :  build/test_integration     (exit code 0 = all passed)
 *********************************************************************/

#include "nms.h"
#include <pthread.h>
#include <unistd.h>

#ifdef _WIN32
  #include <io.h>
  #define DUP     _dup
  #define DUP2    _dup2
  #define FILENO  _fileno
  #define CLOSEFD _close
  #define NULLDEV "NUL"
#else
  #include <unistd.h>
  #define DUP     dup
  #define DUP2    dup2
  #define FILENO  fileno
  #define CLOSEFD close
  #define NULLDEV "/dev/null"
#endif

/* =================================================================
 *  GLOBAL DATA (normally defined in src/main.c, excluded from this
 *  build because it owns main())
 * ================================================================= */
Device devices[MAX_DEVICES];
int    deviceCount = 0;

Alarm  alarms[MAX_ALARMS];
int    alarmCount  = 0;

User   users[MAX_USERS];
int    userCount   = 0;

User   currentUser;

/* =================================================================
 *  TEST FRAMEWORK
 * ================================================================= */
static int testsRun = 0, testsPassed = 0, testsFailed = 0;

static void scenario(const char *name)
{
    printf("\n--------------------------------------------------------\n");
    printf("  %s\n", name);
    printf("--------------------------------------------------------\n");
}

static void check(int condition, const char *description)
{
    testsRun++;
    if (condition)
    {
        testsPassed++;
        printf("  [ PASS ]  %s\n", description);
    }
    else
    {
        testsFailed++;
        printf("  [ FAIL ]  %s\n", description);
    }
}

/* =================================================================
 *  OUTPUT SUPPRESSION - the modules print a lot while running
 * ================================================================= */
static int savedStdout = -1;

static void mute(void)
{
    fflush(stdout);
    savedStdout = DUP(FILENO(stdout));
    if (freopen(NULLDEV, "w", stdout) == NULL) { /* keep going */ }
}

static void unmute(void)
{
    fflush(stdout);
    if (savedStdout != -1)
    {
        DUP2(savedStdout, FILENO(stdout));
        CLOSEFD(savedStdout);
        savedStdout = -1;
    }
}

/* =================================================================
 *  SCRIPTED INPUT (replaces the real readInt / readString)
 * ================================================================= */
#define MAX_SCRIPT 60

static int  intScript[MAX_SCRIPT];
static int  intLen = 0, intPos = 0;
static char strScript[MAX_SCRIPT][NAME_LEN];
static int  strLen = 0, strPos = 0;

static void resetScript(void) { intLen = intPos = strLen = strPos = 0; }
static void queueInt(int v)
{
    if (intLen < MAX_SCRIPT) { intScript[intLen++] = v; }
}
static void queueString(const char *s)
{
    if (strLen < MAX_SCRIPT)
    {
        strncpy(strScript[strLen], s, NAME_LEN - 1);
        strScript[strLen][NAME_LEN - 1] = '\0';
        strLen++;
    }
}

int readInt(const char *prompt, int min, int max)
{
    int v;
    (void)prompt;
    v = (intPos < intLen) ? intScript[intPos++] : min;
    if (v < min) { v = min; }
    if (v > max) { v = max; }
    return v;
}

void readString(const char *prompt, char *dest, int size)
{
    (void)prompt;
    if (dest == NULL || size <= 1) { return; }
    if (strPos < strLen)
    {
        strncpy(dest, strScript[strPos++], (size_t)size - 1);
    }
    else
    {
        strncpy(dest, "TEST", (size_t)size - 1);
    }
    dest[size - 1] = '\0';
}

/* =================================================================
 *  FIXTURES
 * ================================================================= */
static void becomeAdmin(void)
{
    memset(&currentUser, 0, sizeof(User));
    currentUser.userId = 1;
    strncpy(currentUser.username, "admin", USER_LEN - 1);
    strncpy(currentUser.role,     "ADMIN", ROLE_LEN - 1);
}

static void becomeOperator(void)
{
    memset(&currentUser, 0, sizeof(User));
    currentUser.userId = 2;
    strncpy(currentUser.username, "operator1", USER_LEN - 1);
    strncpy(currentUser.role,     "OPERATOR",  ROLE_LEN - 1);
}

static void clearAll(void)
{
    memset(devices, 0, sizeof(devices));
    memset(alarms,  0, sizeof(alarms));
    deviceCount = 0;
    alarmCount  = 0;
    hashRebuild();                 /* index must match the empty array */
    resetScript();
}

/* Registers a device through the real addDevice() path, so the hash
 * index, persistence and logging all run exactly as in production. */
static void addDeviceViaUI(int id, const char *name, const char *type)
{
    resetScript();
    queueInt(id);
    queueString(name);
    queueString(type);
    mute();
    addDevice();
    unmute();
}

/* Forces a device into a state that must breach every threshold. */
static void forceBreach(int idx)
{
    devices[idx].cpuUsage       = 99;
    devices[idx].memoryUsage    = 99;
    devices[idx].temperature    = 88.0f;
    devices[idx].signalStrength = -120;
}

static int fileExists(const char *path)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) { return 0; }
    fclose(fp);
    return 1;
}

static int fileContains(const char *path, const char *needle)
{
    char  line[512];
    FILE *fp = fopen(path, "r");
    if (fp == NULL) { return 0; }
    while (fgets(line, sizeof(line), fp) != NULL)
    {
        if (strstr(line, needle) != NULL) { fclose(fp); return 1; }
    }
    fclose(fp);
    return 0;
}

static int countActiveAlarms(void)
{
    int i, n = 0;
    for (i = 0; i < alarmCount; i++)
    {
        if (strcmp(alarms[i].status, "ACTIVE") == 0) { n++; }
    }
    return n;
}

/* =================================================================
 *  SCENARIO 1 : DEVICE MANAGEMENT  <->  HASH INDEX  <->  PERSISTENCE
 * ================================================================= */
static void scenarioDeviceHashPersistence(void)
{
    int i, ok = 1;

    scenario("SCENARIO 1 : Device CRUD + Hash Index + Persistence");

    clearAll();
    becomeAdmin();
    remove(DEVICE_FILE);

    addDeviceViaUI(101, "Router-North", "router");
    addDeviceViaUI(102, "Tower-East",   "tower");
    addDeviceViaUI(103, "Switch-West",  "switch");

    check(deviceCount == 3,
          "three devices registered through the real addDevice() path");
    check(hashCount() == 3,
          "hash index holds one entry per registered device");

    /* the index must agree with a brute-force scan for every device */
    for (i = 0; i < deviceCount; i++)
    {
        int id = devices[i].deviceId;
        if (findDeviceIndex(id) != findDeviceIndexLinear(id)) { ok = 0; }
    }
    check(ok == 1,
          "hash lookup returns the same index as a linear scan (all devices)");

    check(findDeviceIndex(999) == -1,
          "hash lookup correctly reports an unregistered ID as missing");

    /* delete the middle device: every later index shifts down by one,
     * so this is the case where a stale index would break */
    resetScript();
    queueInt(102);
    mute(); deleteDevice(); unmute();

    check(deviceCount == 2 && findDeviceIndex(102) == -1,
          "deleteDevice() removes the record and drops it from the index");
    check(findDeviceIndex(103) == findDeviceIndexLinear(103),
          "index stays correct after the array shifts (rebuild works)");
    check(hashCount() == deviceCount,
          "index size matches device count after deletion");

    /* full save -> wipe memory -> reload -> index rebuilt */
    mute();
    saveDevices();
    deviceCount = 0;
    memset(devices, 0, sizeof(devices));
    hashInit();
    loadDevices();
    unmute();

    check(deviceCount == 2,
          "saveDevices() / loadDevices() round-trip restores the registry");
    check((findDeviceIndex(101) != -1) && (findDeviceIndex(103) != -1),
          "hash index is rebuilt automatically on load");

    /* ---- exercise hashDelete() and the self-healing contract ----
     * Removing an entry from the index WITHOUT removing the device from
     * devices[] is exactly the "index went stale" case the table is
     * built to survive. */
    check(hashDelete(101) == 1,
          "hashDelete() reports success when the ID is present");
    check(hashDelete(101) == 0,
          "hashDelete() reports failure on an ID it just removed");
    check(hashIsStale() == 1,
          "index knows it is stale once it disagrees with deviceCount");

    /* hashSearch() must notice the mismatch and repair itself, so a
     * lookup still returns the right answer. */
    check(hashSearch(101) == findDeviceIndexLinear(101),
          "hashSearch() self-heals a stale index and still finds the device");
    check(hashIsStale() == 0,
          "index is back in step after the automatic rebuild");
}

/* =================================================================
 *  SCENARIO 2 : MONITORING -> FAULT -> ALARM -> LOG -> DASHBOARD
 *  The full end-to-end pipeline, which is the heart of the system.
 * ================================================================= */
static void scenarioMonitoringPipeline(void)
{
    int alarmsBefore, idx;

    scenario("SCENARIO 2 : Monitoring -> Fault -> Alarm -> Log -> Dashboard");

    clearAll();
    becomeAdmin();
    remove(LOG_FILE);
    remove(WEB_FILE);
    remove(ALARM_FILE);

    addDeviceViaUI(201, "Router-Pipeline", "router");
    idx = findDeviceIndex(201);
    check(idx != -1, "device registered and locatable before polling");

    /* a full poll must move the counters in Module 5 */
    mute(); pollDevices(); unmute();
    check(devices[idx].totalPolls == 1,
          "Monitoring updates the performance counters (Module 2 -> 5)");

    /* force a guaranteed breach, then run fault detection */
    alarmsBefore = alarmCount;
    forceBreach(idx);
    mute(); checkThresholds(idx); unmute();

    check(alarmCount == alarmsBefore + 4,
          "Fault Detection raises one alarm per breached threshold "
          "(Module 3 -> 4)");
    check(strcmp(devices[idx].status, "FAULTY") == 0,
          "breaching device is marked FAULTY by Fault Detection");
    check(devices[idx].faultyPolls > 0,
          "faulty poll counter incremented for the performance report");

    /* the alarm must have reached the audit log (Module 4 -> 7) */
    check(fileExists(LOG_FILE) && fileContains(LOG_FILE, "ALARM"),
          "raised alarms are written to the audit log (Module 4 -> 7)");

    /* the dashboard export must reflect the same state (-> Module 6) */
    mute(); exportDashboardData(); unmute();
    check(fileExists(WEB_FILE),
          "Dashboard export file is produced (Module 6)");
    check(fileContains(WEB_FILE, "FAULTY"),
          "Dashboard data reflects the FAULTY status set by Fault Detection");

    /* acknowledge one alarm - lifecycle across Alarm + Log modules */
    check(countActiveAlarms() == 4, "all four alarms start ACTIVE");

    resetScript();
    queueInt(alarms[0].alarmId);
    mute(); acknowledgeAlarm(); unmute();

    check(countActiveAlarms() == 3,
          "acknowledgeAlarm() moves exactly one alarm out of ACTIVE");
    check(fileContains(LOG_FILE, "acknowledged"),
          "acknowledgement is recorded in the audit log");

    /* alarms survive a save/load cycle with their status intact */
    mute();
    saveAlarms();
    alarmCount = 0;
    memset(alarms, 0, sizeof(alarms));
    loadAlarms();
    unmute();

    check(alarmCount == 4 && countActiveAlarms() == 3,
          "alarm history and ACK state survive persistence round-trip");
}

/* =================================================================
 *  SCENARIO 3 : MULTITHREADED POLLING
 *  Several threads poll disjoint slices while sharing the alarm list,
 *  the log file and the console.
 * ================================================================= */
static void scenarioParallelPolling(void)
{
    int i, allPolled = 1, totalBefore;

    scenario("SCENARIO 3 : Multithreaded Polling (pthreads)");

    clearAll();
    becomeAdmin();
    remove(ALARM_FILE);

    /* enough devices that all POLL_THREADS get real work */
    for (i = 0; i < 12; i++)
    {
        char nm[NAME_LEN];
        snprintf(nm, sizeof(nm), "Dev-%d", 300 + i);
        addDeviceViaUI(300 + i, nm, "router");
    }
    check(deviceCount == 12, "twelve devices registered for the thread test");

    /* ---- one parallel cycle: every device must be polled exactly once ---- */
    mute(); pollDevicesParallel(); unmute();

    for (i = 0; i < deviceCount; i++)
    {
        if (devices[i].totalPolls != 1) { allPolled = 0; }
    }
    check(allPolled == 1,
          "every device polled exactly once - no device skipped or "
          "double-polled across threads");

    /* ---- readings must stay inside their valid ranges ---- */
    allPolled = 1;
    for (i = 0; i < deviceCount; i++)
    {
        if (devices[i].cpuUsage    < 0 || devices[i].cpuUsage    > 100 ||
            devices[i].memoryUsage < 0 || devices[i].memoryUsage > 100 ||
            devices[i].signalStrength >  -50 ||
            devices[i].signalStrength < -120)
        {
            allPolled = 0;
        }
    }
    check(allPolled == 1,
          "all readings produced by worker threads are within valid ranges");

    /* ---- repeated cycles keep the counters exact ---- */
    totalBefore = 1;
    mute();
    pollDevicesParallel();
    pollDevicesParallel();
    unmute();

    allPolled = 1;
    for (i = 0; i < deviceCount; i++)
    {
        if (devices[i].totalPolls != totalBefore + 2) { allPolled = 0; }
    }
    check(allPolled == 1,
          "poll counters stay exact over three parallel cycles "
          "(no lost updates)");

    /* ---- the shared alarm list must never exceed its bound ---- */
    check(alarmCount >= 0 && alarmCount <= MAX_ALARMS,
          "shared alarm list stays within MAX_ALARMS under concurrency");

    /* ---- alarm IDs must be unique: proves the alarm mutex works ---- */
    {
        int j, dup = 0;
        for (i = 0; i < alarmCount && !dup; i++)
        {
            for (j = i + 1; j < alarmCount; j++)
            {
                if (alarms[i].alarmId == alarms[j].alarmId) { dup = 1; break; }
            }
        }
        check(dup == 0,
              "no duplicate alarm IDs - the alarm mutex prevented a race");
    }
}

/* =================================================================
 *  SCENARIO 4 : CONCURRENT LOGGING
 *  Many threads writing to one file is the classic corruption case.
 * ================================================================= */
#define LOG_THREADS      4
#define LINES_PER_THREAD 25

static void *logSpammer(void *arg)
{
    int  id = *(int *)arg;
    int  i;
    char msg[MSG_LEN];

    for (i = 0; i < LINES_PER_THREAD; i++)
    {
        snprintf(msg, sizeof(msg),
                 "INTEGRATION-LOG thread=%d line=%d", id, i);
        logEvent(msg);
    }
    return NULL;
}

static void scenarioConcurrentLogging(void)
{
    pthread_t th[LOG_THREADS];
    int       ids[LOG_THREADS];
    int       t, lines = 0, wellFormed = 1;
    char      line[512];
    FILE     *fp;

    scenario("SCENARIO 4 : Concurrent Logging (thread-safe audit trail)");

    remove(LOG_FILE);

    for (t = 0; t < LOG_THREADS; t++)
    {
        ids[t] = t;
        pthread_create(&th[t], NULL, logSpammer, &ids[t]);
    }
    for (t = 0; t < LOG_THREADS; t++)
    {
        pthread_join(th[t], NULL);
    }

    /* every single line must have arrived - none lost to a race */
    fp = fopen(LOG_FILE, "r");
    if (fp != NULL)
    {
        while (fgets(line, sizeof(line), fp) != NULL)
        {
            char *first = strstr(line, "INTEGRATION-LOG");
            if (first != NULL)
            {
                lines++;
                /* A well-formed entry starts with a '[' timestamp and
                 * carries exactly ONE marker. If two threads had
                 * interleaved, a line would hold two markers. Search
                 * past the first match to detect that. */
                if (line[0] != '[')
                {
                    wellFormed = 0;
                }
                if (strstr(first + 1, "INTEGRATION-LOG") != NULL)
                {
                    wellFormed = 0;     /* two entries merged into one */
                }
            }
        }
        fclose(fp);
    }

    check(lines == LOG_THREADS * LINES_PER_THREAD,
          "every concurrent log entry was written - none lost");
    check(wellFormed == 1,
          "no interleaved or corrupted log lines - the log mutex works");
}

/* =================================================================
 *  SCENARIO 5 : BACKGROUND THREADS start and stop cleanly
 * ================================================================= */
static void scenarioBackgroundThreads(void)
{
    int started;

    scenario("SCENARIO 5 : Background Monitor & Dashboard Threads");

    clearAll();
    becomeAdmin();
    addDeviceViaUI(401, "Bg-Device", "router");

    mute();
    started = startBackgroundMonitoring(1);
    unmute();
    check(started == 1, "background monitoring thread starts");
    check(isBackgroundMonitoringRunning() == 1,
          "background monitor reports itself as running");

    mute();
    started = startBackgroundMonitoring(1);   /* second attempt */
    unmute();
    check(started == 0,
          "a second background monitor is refused - only one may run");

    sleep(2);                                  /* let it do a cycle */

    mute(); stopBackgroundMonitoring(); unmute();
    check(isBackgroundMonitoringRunning() == 0,
          "background monitor stops and joins cleanly");

    check(devices[findDeviceIndex(401)].totalPolls > 0,
          "background thread actually polled the device while running");

    /* dashboard refresh thread */
    remove(WEB_FILE);
    mute();
    started = startDashboardRefresh(1);
    unmute();
    check(started == 1, "dashboard refresh thread starts");

    sleep(2);
    mute(); stopDashboardRefresh(); unmute();

    check(fileExists(WEB_FILE),
          "dashboard refresh thread wrote the web data file on its timer");
}

/* =================================================================
 *  SCENARIO 6 : ROLE-BASED ACCESS ACROSS MODULES
 *  RBAC must hold at the module boundary, not just in the menus.
 * ================================================================= */
static void scenarioRoleBasedAccess(void)
{
    int before;

    scenario("SCENARIO 6 : Role-Based Access Control Across Modules");

    clearAll();
    becomeAdmin();
    addDeviceViaUI(501, "Rbac-Device", "router");
    check(deviceCount == 1, "ADMIN can register a device");

    /* switch role mid-session - the modules must react immediately */
    becomeOperator();

    before = deviceCount;
    addDeviceViaUI(502, "Operator-Device", "router");
    check(deviceCount == before,
          "OPERATOR is blocked from addDevice() at the module level");

    resetScript();
    queueInt(501);
    queueString("Renamed-By-Operator");
    queueString("router");
    mute(); updateDevice(); unmute();
    check(strcmp(devices[0].name, "Rbac-Device") == 0,
          "OPERATOR is blocked from updateDevice()");

    resetScript();
    queueInt(501);
    mute(); deleteDevice(); unmute();
    check(deviceCount == 1,
          "OPERATOR is blocked from deleteDevice()");

    /* the operator MAY still monitor and view */
    mute(); pollDevices(); unmute();
    check(devices[0].totalPolls > 0,
          "OPERATOR is still allowed to run monitoring");

    check(findDeviceIndex(501) != -1,
          "OPERATOR is still allowed to search devices");

    /* every denial must be recorded for the audit trail */
    check(fileContains(LOG_FILE, "ACCESS DENIED"),
          "denied operations are written to the audit log");

    becomeAdmin();
    before = deviceCount;
    addDeviceViaUI(503, "Admin-Again", "switch");
    check(deviceCount == before + 1,
          "switching back to ADMIN restores full access");
}

/* =================================================================
 *  SCENARIO 7 : REPORTING READS THE STATE EVERY OTHER MODULE BUILT
 * ================================================================= */
static void scenarioReporting(void)
{
    int idx;

    scenario("SCENARIO 7 : Reporting & Performance Over Live Data");

    clearAll();
    becomeAdmin();
    remove(REPORT_FILE);

    addDeviceViaUI(601, "Report-Device", "router");
    idx = findDeviceIndex(601);

    mute();
    pollDevices();
    pollDevices();
    forceBreach(idx);
    checkThresholds(idx);
    unmute();

    check(devices[idx].totalPolls == 2,
          "performance counters accumulated over two polling cycles");

    mute(); performanceAnalysis(); unmute();
    check(devices[idx].cpuSum >= 0 && devices[idx].peakCpu <= 100,
          "performance analysis runs over the accumulated counters");

    mute(); generateReport(); unmute();
    check(fileExists(REPORT_FILE),
          "report generation produces a report file");
    check(fileContains(REPORT_FILE, "601"),
          "report contains the device registered earlier in the session");
}

/* =================================================================
 *  CLEAN-UP
 * ================================================================= */
static void cleanUp(void)
{
    remove(DEVICE_FILE);
    remove(ALARM_FILE);
    remove(USER_FILE);
    remove(LOG_FILE);
    remove(REPORT_FILE);
    remove(WEB_FILE);
}

/* =================================================================
 *  MAIN
 * ================================================================= */
int main(void)
{
    srand(4242U);                     /* fixed seed = repeatable runs */

    /* The threading layer must be initialised before any module runs,
     * exactly as main.c does it in the real program. */
    nmsThreadInit();
    hashInit();

    printf("\n========================================================\n");
    printf("   ENTERPRISE TELECOM NMS  -  INTEGRATION TEST SUITE\n");
    printf("========================================================\n");
    printf("   Verifying modules work together as a complete system\n");

    scenarioDeviceHashPersistence();
    scenarioMonitoringPipeline();
    scenarioParallelPolling();
    scenarioConcurrentLogging();
    scenarioBackgroundThreads();
    scenarioRoleBasedAccess();
    scenarioReporting();

    cleanUp();
    nmsThreadShutdown();

    printf("\n========================================================\n");
    printf("   INTEGRATION TEST SUMMARY\n");
    printf("========================================================\n");
    printf("   Scenarios run   : 7\n");
    printf("   Total checks    : %d\n", testsRun);
    printf("   Passed          : %d\n", testsPassed);
    printf("   Failed          : %d\n", testsFailed);
    if (testsRun > 0)
    {
        printf("   Pass rate       : %.1f %%\n",
               (100.0 * (double)testsPassed) / (double)testsRun);
    }
    printf("========================================================\n");

    if (testsFailed == 0)
    {
        printf("   RESULT: ALL INTEGRATION TESTS PASSED\n\n");
        return 0;
    }
    printf("   RESULT: %d CHECK(S) FAILED\n\n", testsFailed);
    return 1;
}
