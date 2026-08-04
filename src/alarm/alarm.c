/*********************************************************************
 *  alarm.c - MODULE 4 : ALARM MANAGEMENT MODULE
 *
 *  Responsibilities:
 *    - Raise severity-classified alarms (CRITICAL / WARNING / INFO)
 *    - Persist the complete alarm history to alarms.dat
 *    - Display alarms with timestamps
 *    - Manage the alarm lifecycle:  ACTIVE -> ACK
 *********************************************************************/

#include "alarm.h"
#include "common.h"
#include "logger.h"
#include "dashboard.h"
#include "nms_thread.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <string.h>  /* strcmp, strncpy, memset */
#include <time.h>    /* time_t, strftime */

/* ---------------- persistence ---------------- */
void saveAlarms(void)
{
    FILE *fp = fopen(ALARM_FILE, "wb");
    if (fp == NULL)
    {
        (void)printf("[ERROR] Could not save alarms.\n");
        logEvent("ERROR: saving alarms.dat failed");
        return;
    }
    (void)fwrite(&alarmCount, sizeof(int), 1, fp);
    (void)fwrite(alarms, sizeof(Alarm), (size_t)alarmCount, fp);
    (void)fclose(fp);
}

void loadAlarms(void)
{
    FILE *fp = fopen(ALARM_FILE, "rb");
    if (fp == NULL)
    {
        return;
    }
    if (fread(&alarmCount, sizeof(int), 1U, fp) != 1U)
    {
        alarmCount = 0;
    }
    if ((alarmCount > 0) && (alarmCount <= MAX_ALARMS))
    {
        if (fread(alarms, sizeof(Alarm), (size_t)alarmCount, fp)
            != (size_t)alarmCount)
        {
            alarmCount = 0;
            logEvent("WARNING: alarms.dat corrupted, starting clean");
        }
    }
    else
    {
        alarmCount = 0;
    }
    (void)fclose(fp);
}

/* ---------------- raise ---------------- */
void raiseAlarm(int deviceId, const char *severity, const char *message)
{
    Alarm a;
    char  msg[MSG_LEN];

    /* defensive checks */
    if ((severity == NULL) || (message == NULL))
    {
        return;
    }
    /* Many polling threads can raise alarms at the same instant, so
     * everything that touches alarms[] / alarmCount is locked. */
    lockAlarms();

    if (alarmCount >= MAX_ALARMS)
    {
        unlockAlarms();
        (void)printf("[WARN] Alarm storage full - alarm dropped.\n");
        logEvent("WARN: alarm storage full");
        return;
    }

    (void)memset(&a, 0, sizeof(Alarm));
    a.alarmId  = alarmCount + 1;
    a.deviceId = deviceId;
    (void)strncpy(a.severity, severity, STATUS_LEN - 1);
    (void)strncpy(a.message,  message,  MSG_LEN - 1);
    (void)strncpy(a.status,   "ACTIVE", STATUS_LEN - 1);
    a.raisedTime = time(NULL);

    alarms[alarmCount] = a;
    alarmCount++;

    /* In batch mode (set during a parallel poll) the caller writes the
     * file once at the end instead of once per alarm. */
    if (!getAlarmBatchMode())
    {
        saveAlarms();
    }

    unlockAlarms();

    (void)snprintf(msg, sizeof(msg), "ALARM [%s] Device %d: %s",
             severity, deviceId, message);
    logEvent(msg);

    lockPrint();
    (void)printf("  >>> ALARM RAISED [%s] Device %d: %s\n",
           severity, deviceId, message);
    unlockPrint();
}

/* ---------------- view ---------------- */
void viewAlarms(void)
{
    int       i;
    char      timeStr[30];
    struct tm tmBuf;

    if (alarmCount == 0)
    {
        (void)printf("No alarms recorded.\n");
        return;
    }

    (void)printf("\n%-5s %-6s %-9s %-8s %-17s %s\n",
           "ID", "DEV", "SEVERITY", "STATUS", "TIME", "MESSAGE");
    (void)printf("--------------------------------------------------------------------------\n");
    for (i = 0; i < alarmCount; i++)
    {
        (void)strftime(timeStr, sizeof(timeStr), "%d-%m-%Y %H:%M",
                 nmsLocalTime(&alarms[i].raisedTime, &tmBuf));
        (void)printf("%-5d %-6d %-9s %-8s %-17s %s\n",
               alarms[i].alarmId, alarms[i].deviceId, alarms[i].severity,
               alarms[i].status, timeStr, alarms[i].message);
    }
}

/* ---------------- acknowledge (lifecycle) ---------------- */
void acknowledgeAlarm(void)
{
    int  id;
    int  i;
    char msg[MSG_LEN];

    id = readInt("Enter Alarm ID to acknowledge: ", 1, MAX_ALARMS);

    lockAlarms();
    for (i = 0; i < alarmCount; i++)
    {
        if (alarms[i].alarmId == id)
        {
            if (strcmp(alarms[i].status, "ACK") == 0)
            {
                unlockAlarms();
                (void)printf("Alarm %d is already acknowledged.\n", id);
                return;
            }
            (void)strncpy(alarms[i].status, "ACK", STATUS_LEN - 1);
            saveAlarms();
            unlockAlarms();

            exportDashboardData();

            (void)snprintf(msg, sizeof(msg), "Alarm %d acknowledged by %s",
                     id, currentUser.username);
            logEvent(msg);
            (void)printf("Alarm %d acknowledged.\n", id);
            return;
        }
    }
    unlockAlarms();
    (void)printf("Alarm not found.\n");
}
