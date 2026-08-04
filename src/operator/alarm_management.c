/*********************************************************************
 *  alarm_management.c - OPERATOR ROLE : ALARM HANDLING SCREEN
 *
 *  Lets the operator work the alarm queue:
 *      - view every alarm with severity and timestamp
 *      - view only the alarms still ACTIVE (not yet acknowledged)
 *      - acknowledge an alarm (ACTIVE -> ACK)
 *
 *  Acknowledging tells the rest of the team that somebody has taken
 *  ownership of the fault; the action is written to the audit log.
 *********************************************************************/

#include "operator.h"
#include "common.h"
#include "alarm.h"
#include "nms_thread.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <string.h>  /* strcmp, strncpy, memset */
#include <time.h>    /* time_t, strftime */

static void viewActiveAlarms(void)
{
    int  i;
    int       shown = 0;
    char      timeStr[30];
    struct tm tmBuf;      /* our own buffer - see nmsLocalTime() */

    (void)printf("\n%-5s %-6s %-9s %-17s %s\n",
           "ID", "DEV", "SEVERITY", "TIME", "MESSAGE");
    (void)printf("--------------------------------------------------------------\n");

    for (i = 0; i < alarmCount; i++)
    {
        if (strcmp(alarms[i].status, "ACTIVE") == 0)
        {
            (void)strftime(timeStr, sizeof(timeStr), "%d-%m-%Y %H:%M",
                     nmsLocalTime(&alarms[i].raisedTime, &tmBuf));
            (void)printf("%-5d %-6d %-9s %-17s %s\n",
                   alarms[i].alarmId, alarms[i].deviceId,
                   alarms[i].severity, timeStr, alarms[i].message);
            shown++;
        }
    }

    if (shown == 0)
    {
        (void)printf("No active alarms - the network is healthy.\n");
    }
    else
    {
        (void)printf("Active alarms: %d\n", shown);
    }
}

void operatorAlarmMenu(void)
{
    int choice;

    do
    {
        (void)printf("\n--------- ALARM MANAGEMENT ---------\n");
        (void)printf("1. View All Alarms\n");
        (void)printf("2. View Active Alarms Only\n");
        (void)printf("3. Acknowledge an Alarm\n");
        (void)printf("0. Back\n");

        choice = readInt("Enter choice: ", 0, 3);

        switch (choice)
        {
            case 1:  viewAlarms();       break;
            case 2:  viewActiveAlarms(); break;
            case 3:  acknowledgeAlarm(); break;
            default:                     break;
        }

    } while (choice != 0);
}
