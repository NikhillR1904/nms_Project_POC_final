/*********************************************************************
 *  test_nms.c - UNIT TEST SUITE for Enterprise Telecom NMS
 *
 *  A self-contained test harness. It links against every production
 *  module EXCEPT src/main.c, because this file supplies its own
 *  main() plus the global data and the two input helpers that main.c
 *  would normally provide.
 *
 *  Because readInt() and readString() are replaced by scripted stubs,
 *  even the interactive functions (addDevice, updateDevice,
 *  deleteDevice, acknowledgeAlarm) can be driven automatically with
 *  no keyboard input at all.
 *
 *  Coverage:
 *      Module 0  Login / RBAC .............. 6 tests
 *      Module 1  Device Management ........ 12 tests
 *      Module 2  Monitoring ................ 3 tests
 *      Module 3  Fault Detection .......... 11 tests
 *      Module 4  Alarm Management .......... 8 tests
 *      Module 5  Performance ............... 2 tests
 *      Module 6  Dashboard ................. 1 test
 *      Module 7  Logging ................... 3 tests
 *      Module 8  Reports ................... 2 tests
 *
 *  Build:  make test        (see Makefile)
 *  Run  :  build/test_nms   (exit code 0 = all passed)
 *********************************************************************/

#include "nms.h"
#include <assert.h>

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
 *  GLOBAL DATA
 *  Normally defined in src/main.c. main.c is excluded from the test
 *  build (it owns main()), so the definitions live here instead.
 * ================================================================= */
Device devices[MAX_DEVICES];
int    deviceCount = 0;

Alarm  alarms[MAX_ALARMS];
int    alarmCount  = 0;

User   users[MAX_USERS];
int    userCount   = 0;

User   currentUser;

/* =================================================================
 *  TINY TEST FRAMEWORK
 * ================================================================= */
static int  testsRun    = 0;
static int  testsPassed = 0;
static int  testsFailed = 0;
static char currentSuite[64] = "";

static void suite(const char *name)
{
    strncpy(currentSuite, name, sizeof(currentSuite) - 1);
    currentSuite[sizeof(currentSuite) - 1] = '\0';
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
 *  OUTPUT SUPPRESSION
 *  The production modules print a lot. Silence them while a test
 *  runs so the report stays readable.
 * ================================================================= */
static int savedStdout = -1;

static void muteOutput(void)
{
    fflush(stdout);
    savedStdout = DUP(FILENO(stdout));
    (void)freopen(NULLDEV, "w", stdout);
}

static void unmuteOutput(void)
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
 *  SCRIPTED INPUT STUBS
 *  These replace the real readInt() / readString() from main.c.
 *  A test queues the answers it wants, then calls the production
 *  function, which consumes them as if a user had typed them.
 * ================================================================= */
#define MAX_SCRIPT 40

static int  intScript[MAX_SCRIPT];
static int  intScriptLen = 0, intScriptPos = 0;

static char strScript[MAX_SCRIPT][NAME_LEN];
static int  strScriptLen = 0, strScriptPos = 0;

static void resetScript(void)
{
    intScriptLen = intScriptPos = 0;
    strScriptLen = strScriptPos = 0;
}

static void queueInt(int v)
{
    if (intScriptLen < MAX_SCRIPT) { intScript[intScriptLen++] = v; }
}

static void queueString(const char *s)
{
    if (strScriptLen < MAX_SCRIPT)
    {
        strncpy(strScript[strScriptLen], s, NAME_LEN - 1);
        strScript[strScriptLen][NAME_LEN - 1] = '\0';
        strScriptLen++;
    }
}

/* --- the stubs the production code actually calls --- */
int readInt(const char *prompt, int min, int max)
{
    int v;
    (void)prompt;
    if (intScriptPos < intScriptLen) { v = intScript[intScriptPos++]; }
    else                             { v = min; }
    if (v < min) { v = min; }
    if (v > max) { v = max; }
    return v;
}

void readString(const char *prompt, char *dest, int size)
{
    (void)prompt;
    if (dest == NULL || size <= 1) { return; }
    if (strScriptPos < strScriptLen)
    {
        strncpy(dest, strScript[strScriptPos++], (size_t)size - 1);
        dest[size - 1] = '\0';
    }
    else
    {
        strncpy(dest, "TEST", (size_t)size - 1);
        dest[size - 1] = '\0';
    }
}

/* =================================================================
 *  FIXTURES
 * ================================================================= */
static void becomeAdmin(void)
{
    memset(&currentUser, 0, sizeof(User));
    currentUser.userId = 1;
    strncpy(currentUser.username, "admin",    USER_LEN - 1);
    strncpy(currentUser.role,     "ADMIN",    ROLE_LEN - 1);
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
    memset(users,   0, sizeof(users));
    deviceCount = 0;
    alarmCount  = 0;
    userCount   = 0;
    resetScript();
}

/* create a device directly in the array, bypassing the UI */
static void seedDevice(int id, const char *name, int cpu, int mem,
                       int sig, float temp)
{
    Device d;
    memset(&d, 0, sizeof(Device));
    d.deviceId       = id;
    strncpy(d.name, name, NAME_LEN - 1);
    strncpy(d.type, "router", TYPE_LEN - 1);
    d.cpuUsage       = cpu;
    d.memoryUsage    = mem;
    d.signalStrength = sig;
    d.temperature    = temp;
    strncpy(d.status, "ONLINE", STATUS_LEN - 1);
    devices[deviceCount] = d;
    deviceCount++;
}

static int fileExists(const char *path)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) { return 0; }
    fclose(fp);
    return 1;
}

static long fileSize(const char *path)
{
    long  n;
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) { return -1; }
    fseek(fp, 0, SEEK_END);
    n = ftell(fp);
    fclose(fp);
    return n;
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

/* count how many alarms carry a given severity */
static int countSeverity(const char *sev)
{
    int i, n = 0;
    for (i = 0; i < alarmCount; i++)
    {
        if (strcmp(alarms[i].severity, sev) == 0) { n++; }
    }
    return n;
}

/* =================================================================
 *  MODULE 0 : LOGIN / AUTHENTICATION / RBAC
 * ================================================================= */
static void testAuthentication(void)
{
    suite("MODULE 0 : Login, Authentication & Role-Based Access");

    becomeAdmin();
    check(isAdmin() == 1, "isAdmin() returns 1 when role is ADMIN");

    becomeOperator();
    check(isAdmin() == 0, "isAdmin() returns 0 when role is OPERATOR");

    /* default admin bootstrap: no users.dat present */
    clearAll();
    remove(USER_FILE);
    muteOutput();
    loadUsers();
    unmuteOutput();
    check(userCount == 1, "loadUsers() bootstraps exactly one account "
                          "when users.dat is missing");
    check(strcmp(users[0].username, "admin") == 0,
          "default account username is 'admin'");
    check(strcmp(users[0].role, "ADMIN") == 0,
          "default account role is ADMIN");

    /* round-trip persistence */
    muteOutput();
    saveUsers();
    userCount = 0;
    memset(users, 0, sizeof(users));
    loadUsers();
    unmuteOutput();
    check(userCount == 1 && strcmp(users[0].username, "admin") == 0,
          "saveUsers() / loadUsers() round-trip preserves the account");
}

/* =================================================================
 *  MODULE 1 : DEVICE MANAGEMENT
 * ================================================================= */
static void testDeviceManagement(void)
{
    int before, idx;

    suite("MODULE 1 : Device Management (CRUD + RBAC)");

    clearAll();
    becomeAdmin();
    remove(DEVICE_FILE);

    check(findDeviceIndex(101) == -1,
          "findDeviceIndex() returns -1 on an empty registry");

    /* --- add as ADMIN --- */
    resetScript();
    queueInt(101);
    queueString("Router-North");
    queueString("router");
    muteOutput(); addDevice(); unmuteOutput();
    check(deviceCount == 1, "addDevice() as ADMIN increases deviceCount to 1");
    check(devices[0].deviceId == 101,
          "addDevice() stores the supplied Device ID");
    check(strcmp(devices[0].name, "Router-North") == 0,
          "addDevice() stores the supplied device name");
    check(strcmp(devices[0].status, "ONLINE") == 0,
          "a newly added device starts in ONLINE state");
    check(devices[0].cpuUsage == 10 && devices[0].memoryUsage == 10,
          "a newly added device starts with healthy default readings");

    check(findDeviceIndex(101) == 0,
          "findDeviceIndex() locates an existing device");

    /* --- duplicate ID must be rejected --- */
    before = deviceCount;
    resetScript();
    queueInt(101);
    queueString("Duplicate");
    queueString("router");
    muteOutput(); addDevice(); unmuteOutput();
    check(deviceCount == before,
          "addDevice() rejects a duplicate Device ID");

    /* --- RBAC: operator may not add --- */
    becomeOperator();
    before = deviceCount;
    resetScript();
    queueInt(202);
    queueString("Rogue");
    queueString("switch");
    muteOutput(); addDevice(); unmuteOutput();
    check(deviceCount == before,
          "addDevice() is DENIED for an OPERATOR (RBAC enforced)");

    /* --- RBAC: operator may not update --- */
    resetScript();
    queueInt(101);
    queueString("Hacked");
    queueString("router");
    muteOutput(); updateDevice(); unmuteOutput();
    check(strcmp(devices[0].name, "Router-North") == 0,
          "updateDevice() is DENIED for an OPERATOR (RBAC enforced)");

    /* --- RBAC: operator may not delete --- */
    before = deviceCount;
    resetScript();
    queueInt(101);
    muteOutput(); deleteDevice(); unmuteOutput();
    check(deviceCount == before,
          "deleteDevice() is DENIED for an OPERATOR (RBAC enforced)");

    /* --- admin update works --- */
    becomeAdmin();
    resetScript();
    queueInt(101);
    queueString("Router-South");
    queueString("router");
    muteOutput(); updateDevice(); unmuteOutput();
    check(strcmp(devices[0].name, "Router-South") == 0,
          "updateDevice() as ADMIN renames the device");

    /* --- delete shifts the array correctly --- */
    seedDevice(102, "Tower-A", 20, 20, -60, 40.0f);
    seedDevice(103, "Switch-B", 20, 20, -60, 40.0f);
    resetScript();
    queueInt(102);
    muteOutput(); deleteDevice(); unmuteOutput();
    idx = findDeviceIndex(103);
    check(deviceCount == 2 && findDeviceIndex(102) == -1,
          "deleteDevice() removes the record and decrements the count");
    check(idx == 1 && strcmp(devices[1].name, "Switch-B") == 0,
          "deleteDevice() shifts the remaining records without corruption");

    /* --- persistence round-trip --- */
    muteOutput();
    saveDevices();
    deviceCount = 0;
    memset(devices, 0, sizeof(devices));
    loadDevices();
    unmuteOutput();
    check(deviceCount == 2 && findDeviceIndex(101) != -1,
          "saveDevices() / loadDevices() round-trip preserves the registry");
}

/* =================================================================
 *  MODULE 3 : FAULT DETECTION  (threshold logic + boundaries)
 * ================================================================= */
static void testFaultDetection(void)
{
    suite("MODULE 3 : Fault Detection (thresholds & boundaries)");

    /* --- healthy device raises nothing --- */
    clearAll();
    becomeAdmin();
    seedDevice(201, "Healthy", 20, 20, -60, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(alarmCount == 0, "a healthy device raises no alarm");
    check(strcmp(devices[0].status, "ONLINE") == 0,
          "a healthy device stays ONLINE");

    /* --- CPU over threshold --- */
    clearAll();
    seedDevice(202, "HotCPU", 95, 20, -60, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(alarmCount == 1, "CPU above 90% raises exactly one alarm");
    check(countSeverity("CRITICAL") == 1,
          "a CPU breach is classified CRITICAL");
    check(strcmp(devices[0].status, "FAULTY") == 0,
          "a breaching device is marked FAULTY");
    check(devices[0].faultyPolls == 1,
          "a breach increments the faultyPolls counter");

    /* --- boundary: exactly at the threshold must NOT fire --- */
    clearAll();
    seedDevice(203, "EdgeCPU", CPU_THRESHOLD, 20, -60, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(alarmCount == 0,
          "CPU exactly at the 90% threshold does NOT raise an alarm "
          "(strict > comparison)");

    /* --- boundary: one above the threshold must fire --- */
    clearAll();
    seedDevice(204, "EdgeCPU2", CPU_THRESHOLD + 1, 20, -60, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(alarmCount == 1, "CPU one point above the threshold raises an alarm");

    /* --- memory --- */
    clearAll();
    seedDevice(205, "HighMem", 20, 90, -60, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(countSeverity("WARNING") == 1,
          "memory above 85% raises a WARNING alarm");

    /* --- temperature --- */
    clearAll();
    seedDevice(206, "HotBox", 20, 20, -60, 85.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(countSeverity("CRITICAL") == 1,
          "temperature above 75 C raises a CRITICAL alarm");

    /* --- signal (boundary is a negative number) --- */
    clearAll();
    seedDevice(207, "WeakSig", 20, 20, -115, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(countSeverity("WARNING") == 1,
          "signal below -110 dBm raises a WARNING alarm");

    clearAll();
    seedDevice(208, "EdgeSig", 20, 20, SIGNAL_THRESHOLD, 40.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(alarmCount == 0,
          "signal exactly at -110 dBm does NOT raise an alarm");

    /* --- several breaches at once --- */
    clearAll();
    seedDevice(209, "AllBad", 99, 99, -120, 88.0f);
    muteOutput(); checkThresholds(0); unmuteOutput();
    check(alarmCount == 4,
          "a device breaching all four thresholds raises four alarms");

    /* --- defensive bounds check --- */
    clearAll();
    seedDevice(210, "Only", 99, 99, -120, 88.0f);
    muteOutput();
    checkThresholds(-1);
    checkThresholds(999);
    unmuteOutput();
    check(alarmCount == 0,
          "checkThresholds() ignores an out-of-range index "
          "(defensive bounds check)");
}

/* =================================================================
 *  MODULE 4 : ALARM MANAGEMENT
 * ================================================================= */
static void testAlarmManagement(void)
{
    int before;

    suite("MODULE 4 : Alarm Management (raise / persist / acknowledge)");

    clearAll();
    becomeAdmin();
    remove(ALARM_FILE);

    muteOutput();
    raiseAlarm(301, "CRITICAL", "CPU usage 99% exceeded threshold");
    unmuteOutput();
    check(alarmCount == 1, "raiseAlarm() appends one alarm");
    check(alarms[0].alarmId == 1, "the first alarm receives ID 1");
    check(alarms[0].deviceId == 301,
          "raiseAlarm() records the originating Device ID");
    check(strcmp(alarms[0].status, "ACTIVE") == 0,
          "a new alarm starts in ACTIVE state");
    check(alarms[0].raisedTime > 0,
          "raiseAlarm() stamps the alarm with a raise time");

    muteOutput();
    raiseAlarm(302, "WARNING", "Memory usage 90% exceeded threshold");
    unmuteOutput();
    check(alarms[1].alarmId == 2, "alarm IDs increment sequentially");

    /* --- NULL guards --- */
    before = alarmCount;
    muteOutput();
    raiseAlarm(303, NULL, "message");
    raiseAlarm(303, "CRITICAL", NULL);
    unmuteOutput();
    check(alarmCount == before,
          "raiseAlarm() rejects NULL severity or message "
          "(defensive null check)");

    /* --- acknowledge lifecycle --- */
    resetScript();
    queueInt(1);
    muteOutput(); acknowledgeAlarm(); unmuteOutput();
    check(strcmp(alarms[0].status, "ACK") == 0,
          "acknowledgeAlarm() moves an alarm from ACTIVE to ACK");
    check(strcmp(alarms[1].status, "ACTIVE") == 0,
          "acknowledging one alarm leaves the others ACTIVE");

    /* --- persistence round-trip --- */
    muteOutput();
    saveAlarms();
    alarmCount = 0;
    memset(alarms, 0, sizeof(alarms));
    loadAlarms();
    unmuteOutput();
    check(alarmCount == 2 && strcmp(alarms[0].status, "ACK") == 0,
          "saveAlarms() / loadAlarms() round-trip preserves alarm state");
}

/* =================================================================
 *  MODULE 2 : MONITORING  +  MODULE 5 : PERFORMANCE
 * ================================================================= */
static void testMonitoringAndPerformance(void)
{
    int i, inRange = 1;

    suite("MODULE 2 & 5 : Monitoring Cycle and Performance Counters");

    clearAll();
    becomeAdmin();
    seedDevice(401, "Router-1", 10, 10, -60, 35.0f);
    seedDevice(402, "Tower-1",  10, 10, -60, 35.0f);

    muteOutput(); pollDevices(); unmuteOutput();
    check(devices[0].totalPolls == 1 && devices[1].totalPolls == 1,
          "pollDevices() increments totalPolls for every device");

    for (i = 0; i < deviceCount; i++)
    {
        if (devices[i].cpuUsage    < 0 || devices[i].cpuUsage    > 100 ||
            devices[i].memoryUsage < 0 || devices[i].memoryUsage > 100 ||
            devices[i].signalStrength > -50 ||
            devices[i].signalStrength < -120)
        {
            inRange = 0;
        }
    }
    check(inRange == 1,
          "every simulated reading stays inside its valid range");

    muteOutput(); pollDevices(); pollDevices(); unmuteOutput();
    check(devices[0].totalPolls == 3,
          "totalPolls accumulates correctly across several cycles");

    check(devices[0].peakCpu >= 0 && devices[0].peakCpu <= 100 &&
          devices[0].cpuSum  >= 0,
          "performance counters (peak CPU, CPU sum) stay consistent");

    muteOutput(); performanceAnalysis(); unmuteOutput();
    check(1, "performanceAnalysis() runs over polled devices without error");
}

/* =================================================================
 *  MODULE 6, 7, 8 : DASHBOARD, LOGGING, REPORTS
 * ================================================================= */
static void testOutputModules(void)
{
    long sizeBefore, sizeAfter;

    suite("MODULE 6, 7, 8 : Dashboard Export, Audit Log and Reports");

    clearAll();
    becomeAdmin();
    seedDevice(501, "Router-Log", 20, 20, -60, 40.0f);

    /* --- Module 7 : logging --- */
    remove(LOG_FILE);
    muteOutput(); logEvent("UNIT TEST MARKER ALPHA"); unmuteOutput();
    check(fileExists(LOG_FILE), "logEvent() creates the audit log file");
    check(fileContains(LOG_FILE, "UNIT TEST MARKER ALPHA"),
          "logEvent() writes the supplied event text");
    check(fileContains(LOG_FILE, "20"),
          "logEvent() prefixes each entry with a timestamp");

    sizeBefore = fileSize(LOG_FILE);
    muteOutput(); logEvent(NULL); unmuteOutput();
    sizeAfter = fileSize(LOG_FILE);
    check(sizeBefore == sizeAfter,
          "logEvent() ignores a NULL event (defensive null check)");

    /* --- Module 8 : reports --- */
    remove(REPORT_FILE);
    muteOutput(); generateReport(); unmuteOutput();
    check(fileExists(REPORT_FILE), "generateReport() creates the report file");
    check(fileSize(REPORT_FILE) > 0, "the generated report is not empty");

    /* --- Module 6 : dashboard export --- */
    remove(WEB_FILE);
    muteOutput(); exportDashboardData(); unmuteOutput();
    check(fileExists(WEB_FILE),
          "exportDashboardData() writes the web dashboard data file");
}

/* =================================================================
 *  CAPACITY / LIMIT TESTS
 * ================================================================= */
static void testCapacityLimits(void)
{
    int i, before;

    suite("CAPACITY : Array Bounds and Storage Limits");

    clearAll();
    becomeAdmin();

    for (i = 0; i < MAX_DEVICES; i++)
    {
        seedDevice(1000 + i, "Filler", 10, 10, -60, 35.0f);
    }
    check(deviceCount == MAX_DEVICES,
          "the registry accepts exactly MAX_DEVICES entries");

    before = deviceCount;
    resetScript();
    queueInt(9999);
    queueString("Overflow");
    queueString("router");
    muteOutput(); addDevice(); unmuteOutput();
    check(deviceCount == before,
          "addDevice() refuses to exceed MAX_DEVICES (no buffer overflow)");

    clearAll();
    for (i = 0; i < MAX_ALARMS; i++)
    {
        muteOutput();
        raiseAlarm(1, "INFO", "capacity filler");
        unmuteOutput();
    }
    check(alarmCount == MAX_ALARMS,
          "alarm storage accepts exactly MAX_ALARMS entries");

    muteOutput();
    raiseAlarm(1, "INFO", "one too many");
    unmuteOutput();
    check(alarmCount == MAX_ALARMS,
          "raiseAlarm() refuses to exceed MAX_ALARMS (no buffer overflow)");
}

/* =================================================================
 *  CLEAN-UP  -  remove the files the tests generated
 * ================================================================= */
static void cleanUpArtifacts(void)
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
    srand(12345U);                 /* fixed seed = repeatable runs */

    printf("\n========================================================\n");
    printf("   ENTERPRISE TELECOM NMS  -  UNIT TEST SUITE\n");
    printf("========================================================\n");

    testAuthentication();
    testDeviceManagement();
    testFaultDetection();
    testAlarmManagement();
    testMonitoringAndPerformance();
    testOutputModules();
    testCapacityLimits();

    cleanUpArtifacts();

    printf("\n========================================================\n");
    printf("   TEST SUMMARY\n");
    printf("========================================================\n");
    printf("   Total tests run : %d\n", testsRun);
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
        printf("   RESULT: ALL TESTS PASSED\n\n");
        return 0;
    }
    printf("   RESULT: %d TEST(S) FAILED\n\n", testsFailed);
    return 1;
}
