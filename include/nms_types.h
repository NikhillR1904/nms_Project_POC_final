/*********************************************************************
 *  nms_types.h - Shared types, constants and global data
 *
 *  Included (directly or indirectly) by every module. Holds only
 *  declarations - no function prototypes, no logic.
 *
 *      Configuration limits      MAX_DEVICES, MAX_ALARMS, MAX_USERS
 *      Field lengths             NAME_LEN, TYPE_LEN, ...
 *      Fault thresholds          CPU / MEM / TEMP / SIGNAL
 *      Data file names           devices.dat, alarms.dat, ...
 *      Core structures           Device, Alarm, User
 *      Global data (extern)      defined in src/main.c
 *********************************************************************/

#ifndef NMS_TYPES_H
#define NMS_TYPES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---------------- Configuration / Limits ---------------- */
#define MAX_DEVICES     100
#define MAX_ALARMS      500
#define MAX_USERS       50

#define NAME_LEN        50
#define TYPE_LEN        20
#define STATUS_LEN      20
#define MSG_LEN         200
#define USER_LEN        30
#define PASS_LEN        30
#define ROLE_LEN        15

/* ---------------- Fault Detection Thresholds ---------------- */
#define CPU_THRESHOLD       90     /* percent            */
#define MEM_THRESHOLD       85     /* percent            */
#define TEMP_THRESHOLD      75.0   /* degrees Celsius    */
#define SIGNAL_THRESHOLD  (-110)   /* dBm                */

/* ---------------- Data Files ---------------- */
#define DEVICE_FILE  "devices.dat"
#define ALARM_FILE   "alarms.dat"
#define USER_FILE    "users.dat"
#define LOG_FILE     "nms_log.txt"
#define REPORT_FILE  "nms_report.txt"
#define WEB_FILE     "ui/data.js"

/* ---------------- Core Structures ---------------- */
typedef struct
{
    int    deviceId;
    char   name[NAME_LEN];
    char   type[TYPE_LEN];        /* router / tower / switch     */
    int    cpuUsage;              /* 0 - 100 %                   */
    int    memoryUsage;           /* 0 - 100 %                   */
    int    signalStrength;        /* dBm (negative)              */
    float  temperature;           /* Celsius                     */
    char   status[STATUS_LEN];    /* ONLINE / FAULTY / OFFLINE   */

    /* performance counters used by Module 5 */
    long   totalPolls;
    long   faultyPolls;
    long   cpuSum;
    long   memSum;
    int    peakCpu;
    int    peakMem;
} Device;

typedef struct
{
    int    alarmId;
    int    deviceId;
    char   severity[STATUS_LEN];  /* CRITICAL / WARNING / INFO   */
    char   message[MSG_LEN];
    char   status[STATUS_LEN];    /* ACTIVE / ACK / CLEARED      */
    time_t raisedTime;
} Alarm;

typedef struct
{
    int  userId;
    char username[USER_LEN];
    char password[PASS_LEN];
    char role[ROLE_LEN];          /* ADMIN / OPERATOR            */
} User;

/* ---------------- Global Data (defined in src/main.c) ---------------- */
extern Device devices[MAX_DEVICES];
extern int    deviceCount;

extern Alarm  alarms[MAX_ALARMS];
extern int    alarmCount;

extern User   users[MAX_USERS];
extern int    userCount;

extern User   currentUser;        /* the logged-in user           */

#endif /* NMS_TYPES_H */
