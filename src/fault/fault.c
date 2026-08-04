/*********************************************************************
 *  fault.c - MODULE 3 : FAULT DETECTION MODULE
 *
 *  Responsibilities:
 *    - Compare each device reading against configured thresholds
 *    - Classify the severity of every breach
 *    - Mark the device FAULTY / ONLINE
 *    - Forward faults to the Alarm Management module (Module 4)
 *
 *  Thresholds (nms.h):
 *    CPU    > 90 %      -> CRITICAL
 *    Memory > 85 %      -> WARNING
 *    Temp   > 75 C      -> CRITICAL
 *    Signal < -110 dBm  -> WARNING
 *********************************************************************/

#include "fault.h"
#include "alarm.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <string.h>  /* strcmp, strncpy, memset */

void checkThresholds(int deviceIndex)
{
    Device *d;
    int     faulty = 0;
    char    msg[MSG_LEN];

    if ((deviceIndex < 0) || (deviceIndex >= deviceCount))
    {
        return;                        /* defensive bounds check */
    }
    d = &devices[deviceIndex];

    if (d->cpuUsage > CPU_THRESHOLD)
    {
        (void)snprintf(msg, sizeof(msg), "CPU usage %d%% exceeded threshold %d%%",
                 d->cpuUsage, CPU_THRESHOLD);
        raiseAlarm(d->deviceId, "CRITICAL", msg);
        faulty = 1;
    }

    if (d->memoryUsage > MEM_THRESHOLD)
    {
        (void)snprintf(msg, sizeof(msg), "Memory usage %d%% exceeded threshold %d%%",
                 d->memoryUsage, MEM_THRESHOLD);
        raiseAlarm(d->deviceId, "WARNING", msg);
        faulty = 1;
    }

    if (d->temperature > TEMP_THRESHOLD)
    {
        (void)snprintf(msg, sizeof(msg),
                 "Temperature %.1fC exceeded threshold %.1fC",
                 d->temperature, TEMP_THRESHOLD);
        raiseAlarm(d->deviceId, "CRITICAL", msg);
        faulty = 1;
    }

    if (d->signalStrength < SIGNAL_THRESHOLD)
    {
        (void)snprintf(msg, sizeof(msg), "Signal %d dBm below threshold %d dBm",
                 d->signalStrength, SIGNAL_THRESHOLD);
        raiseAlarm(d->deviceId, "WARNING", msg);
        faulty = 1;
    }

    if (faulty != 0)
    {
        (void)strncpy(d->status, "FAULTY", STATUS_LEN - 1);
        d->faultyPolls++;
    }
    else
    {
        (void)strncpy(d->status, "ONLINE", STATUS_LEN - 1);
    }
}
