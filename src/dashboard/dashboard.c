/*********************************************************************
 *  dashboard.c - MODULE 6 : DASHBOARD MODULE
 *
 *  Responsibilities:
 *    - Console dashboard: summary counters + live device table
 *    - Web dashboard bridge: exports data.js which dashboard.html
 *      reads in the browser (auto-refreshing frontend)
 *********************************************************************/

#include "dashboard.h"
#include "logger.h"
#include "nms_thread.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>    /* printf, FILE, fopen */
#include <string.h>   /* strcmp, strncpy, memset */
#include <time.h>     /* time_t, strftime */
#include <pthread.h>  /* pthread_mutex_lock */

/* ---------------- console dashboard ---------------- */
void showDashboard(void)
{
    int i;
    int online = 0;
    int faulty = 0;
    int active = 0;

    for (i = 0; i < deviceCount; i++)
    {
        if (strcmp(devices[i].status, "ONLINE") == 0) { online++; }
        else                                          { faulty++; }
    }
    for (i = 0; i < alarmCount; i++)
    {
        if (strcmp(alarms[i].status, "ACTIVE") == 0)  { active++; }
    }

    (void)printf("\n+===================== NMS DASHBOARD =====================+\n");
    (void)printf("|  User: %-10s Role: %-9s                        |\n",
           currentUser.username, currentUser.role);
    (void)printf("|  Total Devices : %-4d  Online: %-4d  Faulty: %-4d       |\n",
           deviceCount, online, faulty);
    (void)printf("|  Total Alarms  : %-4d  Active: %-4d                     |\n",
           alarmCount, active);
    (void)printf("+---------------------------------------------------------+\n");
    (void)printf("| %-5s %-15s %-8s %-4s %-4s %-6s %-6s  |\n",
           "ID", "NAME", "STATUS", "CPU", "MEM", "SIG", "TEMP");
    (void)printf("+---------------------------------------------------------+\n");
    for (i = 0; i < deviceCount; i++)
    {
        (void)printf("| %-5d %-15s %-8s %-4d %-4d %-6d %-6.1f  |\n",
               devices[i].deviceId, devices[i].name, devices[i].status,
               devices[i].cpuUsage, devices[i].memoryUsage,
               devices[i].signalStrength, devices[i].temperature);
    }
    (void)printf("+=========================================================+\n");
}

/* ---------------- web dashboard export ---------------- */
void exportDashboardData(void)
{
    FILE     *fp;
    int       i;
    int       online = 0;
    int       faulty = 0;
    int       active = 0;
    time_t    now;
    char      timeStr[30];
    struct tm tmBuf;      /* our own buffer - see nmsLocalTime() */

    /* The dashboard refresh thread and the polling threads can both
     * reach this function, so the file write is serialised. */
    (void)pthread_mutex_lock(&nmsDashLock);

    fp = fopen(WEB_FILE, "w");
    if (fp == NULL)
    {
        (void)pthread_mutex_unlock(&nmsDashLock);
        return;                       /* frontend simply keeps old data */
    }

    for (i = 0; i < deviceCount; i++)
    {
        if (strcmp(devices[i].status, "ONLINE") == 0) { online++; }
        else                                          { faulty++; }
    }
    for (i = 0; i < alarmCount; i++)
    {
        if (strcmp(alarms[i].status, "ACTIVE") == 0)  { active++; }
    }

    now = time(NULL);
    (void)strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S",
             nmsLocalTime(&now, &tmBuf));

    (void)fprintf(fp, "const nmsData = {\n");
    (void)fprintf(fp, "  updated: \"%s\",\n", timeStr);
    (void)fprintf(fp, "  summary: { total: %d, online: %d, faulty: %d, "
                "alarms: %d, active: %d },\n",
            deviceCount, online, faulty, alarmCount, active);

    (void)fprintf(fp, "  devices: [\n");
    for (i = 0; i < deviceCount; i++)
    {
        Device *d      = &devices[i];
        float   uptime = 100.0f;
        if (d->totalPolls > 0)
        {
            /* MISRA 10.8: convert each operand first, then compute. */
            const float goodPolls = (float)d->totalPolls
                                  - (float)d->faultyPolls;
            uptime    = (100.0f * goodPolls) / (float)d->totalPolls;
        }
        (void)fprintf(fp, "    { id: %d, name: \"%s\", type: \"%s\", "
                    "status: \"%s\", cpu: %d, mem: %d, sig: %d, "
                    "temp: %.1f, uptime: %.1f }%s\n",
                d->deviceId, d->name, d->type, d->status,
                d->cpuUsage, d->memoryUsage, d->signalStrength,
                d->temperature, uptime,
                ((i < (deviceCount - 1)) ? "," : ""));
    }
    (void)fprintf(fp, "  ],\n");

    (void)fprintf(fp, "  alarms: [\n");
    for (i = 0; i < alarmCount; i++)
    {
        char      at[30];
        struct tm aBuf;
        (void)strftime(at, sizeof(at), "%d-%m %H:%M",
                 nmsLocalTime(&alarms[i].raisedTime, &aBuf));
        (void)fprintf(fp, "    { id: %d, dev: %d, sev: \"%s\", "
                    "status: \"%s\", time: \"%s\", msg: \"%s\" }%s\n",
                alarms[i].alarmId, alarms[i].deviceId, alarms[i].severity,
                alarms[i].status, at, alarms[i].message,
                ((i < (alarmCount - 1)) ? "," : ""));
    }
    (void)fprintf(fp, "  ]\n};\n");

    (void)fclose(fp);
    (void)pthread_mutex_unlock(&nmsDashLock);
}