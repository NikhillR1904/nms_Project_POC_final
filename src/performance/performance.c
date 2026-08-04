/*********************************************************************
 *  performance.c - MODULE 5 : PERFORMANCE ANALYSIS MODULE
 *
 *  Responsibilities:
 *    - Compute per-device statistics from monitoring history:
 *        average CPU / memory usage
 *        peak    CPU / memory usage
 *        uptime percentage  = healthy polls / total polls
 *    - Present a consolidated performance table
 *********************************************************************/

#include "performance.h"
#include "logger.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

void performanceAnalysis(void)
{
    int i;

    if (deviceCount == 0)
    {
        (void)printf("No devices available.\n");
        return;
    }

    (void)printf("\n=================== PERFORMANCE ANALYSIS ===================\n");
    (void)printf("%-6s %-15s %-8s %-8s %-9s %-9s %-8s\n",
           "ID", "NAME", "AVG_CPU", "AVG_MEM", "PEAK_CPU", "PEAK_MEM",
           "UPTIME%");
    (void)printf("------------------------------------------------------------\n");

    for (i = 0; i < deviceCount; i++)
    {
        Device *d      = &devices[i];
        long    avgCpu = 0;
        long    avgMem = 0;
        float   uptime = 100.0f;

        if (d->totalPolls > 0)
        {
            avgCpu = d->cpuSum / d->totalPolls;
            avgMem = d->memSum / d->totalPolls;

            /* MISRA 10.8: convert each operand to float first, then do
             * the arithmetic - never cast the composite expression. */
            const float goodPolls = (float)d->totalPolls
                                  - (float)d->faultyPolls;
            uptime    = (100.0f * goodPolls) / (float)d->totalPolls;
        }

        (void)printf("%-6d %-15s %-8ld %-8ld %-9d %-9d %-8.1f\n",
               d->deviceId, d->name, avgCpu, avgMem,
               d->peakCpu, d->peakMem, uptime);
    }
    (void)printf("============================================================\n");
    logEvent("Performance analysis viewed");
}
