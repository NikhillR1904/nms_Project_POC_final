/*********************************************************************
 *  logger.c - MODULE 7 : LOG MANAGEMENT MODULE
 *
 *  Responsibilities:
 *    - Append every significant system event to nms_log.txt with a
 *      timestamp (audit trail / secure logging)
 *    - Display the complete log history on demand
 *
 *  Events logged: logins (success & failure), device changes,
 *  polling cycles, alarms, acknowledgements, reports, shutdown.
 *********************************************************************/

#include "logger.h"
#include "login.h"
#include "nms_thread.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>    /* printf, FILE, fopen */
#include <time.h>     /* time_t, strftime */
#include <pthread.h>  /* pthread_mutex_lock */

void logEvent(const char *event)
{
    FILE     *fp;
    time_t    now;
    char      timeStr[30];
    struct tm tmBuf;      /* our own buffer - see nmsLocalTime() */

    if (event == NULL)                /* defensive null check */
    {
        return;
    }

    /* Several threads can log at the same moment. Without this lock
     * two entries could interleave and corrupt a line in the file. */
    (void)pthread_mutex_lock(&nmsLogLock);

    fp = fopen(LOG_FILE, "a");
    if (fp == NULL)
    {
        (void)pthread_mutex_unlock(&nmsLogLock);
        (void)printf("[LOG ERROR] Unable to open log file.\n");
        return;
    }

    now = time(NULL);
    (void)strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S",
             nmsLocalTime(&now, &tmBuf));
    (void)fprintf(fp, "[%s] %s\n", timeStr, event);
    (void)fclose(fp);

    (void)pthread_mutex_unlock(&nmsLogLock);
}

void viewLogs(void)
{
    FILE *fp;
    char  line[300];

    fp = fopen(LOG_FILE, "r");
    if (fp == NULL)
    {
        (void)printf("No logs found.\n");
        return;
    }

    (void)printf("\n==================== SYSTEM LOGS ====================\n");
    while (fgets(line, sizeof(line), fp) != NULL)
    {
        (void)printf("%s", line);
    }
    (void)printf("=====================================================\n");
    (void)fclose(fp);
}
