/*********************************************************************
 *  thread_menu.c - ADMIN ROLE : MULTITHREADING CONTROL SCREEN
 *
 *  A single place to drive every threaded feature, so the behaviour
 *  is easy to demonstrate:
 *
 *      1. Parallel poll        - one cycle split across POLL_THREADS
 *      2. Parallel cycles      - several parallel cycles, timed
 *      3. Background monitor   - keeps polling while you use the menu
 *      4. Stop background      - joins that thread cleanly
 *      5. Dashboard refresh    - rewrites ui/data.js on a timer
 *      6. Stop refresh         - joins that thread cleanly
 *      7. Thread status        - what is running right now
 *
 *  Comparing option 1 against the single-threaded poll on the
 *  Monitoring menu shows the speed difference directly.
 *********************************************************************/

#include "admin.h"
#include "common.h"
#include "nms_thread.h"
#include "monitoring.h"
#include "dashboard.h"
#include "logger.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */
#include <time.h>   /* time_t, strftime */

/* Prints which background threads are alive at the moment. */
static void showThreadStatus(void)
{
    (void)printf("\n+============== THREAD STATUS ==============+\n");
    (void)printf("|  Poll worker threads : %-4d (per cycle)   |\n", POLL_THREADS);
    (void)printf("|  Background monitor  : %-9s            |\n",
           isBackgroundMonitoringRunning() ? "RUNNING" : "stopped");
    (void)printf("|  Dashboard refresh   : %-9s            |\n",
           "see menu");
    (void)printf("+-------------------------------------------+\n");
    (void)printf("|  Mutexes: device, alarm, log, dash, print |\n");
    (void)printf("|  All recursive - nested calls are safe    |\n");
    (void)printf("+===========================================+\n");
}

void threadMenu(void)
{
    int choice;
    int seconds;

    do
    {
        (void)printf("\n--------- MULTITHREADING (ADMIN) ---------\n");
        (void)printf("1. Run One Parallel Poll        (%d threads)\n", POLL_THREADS);
        (void)printf("2. Run Multiple Parallel Cycles (timed)\n");
        (void)printf("3. Start Background Monitoring\n");
        (void)printf("4. Stop  Background Monitoring\n");
        (void)printf("5. Start Dashboard Auto-Refresh\n");
        (void)printf("6. Stop  Dashboard Auto-Refresh\n");
        (void)printf("7. Thread Status\n");
        (void)printf("0. Back to Admin Menu\n");

        choice = readInt("Enter choice: ", 0, 7);

        switch (choice)
        {
            case 1:
                pollDevicesParallel();
                break;

            case 2:
                startParallelMonitoring();
                break;

            case 3:
                seconds = readInt("Poll every how many seconds (1-60)? ",
                                  1, 60);
                (void)startBackgroundMonitoring(seconds);
                break;

            case 4:
                stopBackgroundMonitoring();
                break;

            case 5:
                seconds = readInt("Refresh every how many seconds (1-60)? ",
                                  1, 60);
                (void)startDashboardRefresh(seconds);
                break;

            case 6:
                stopDashboardRefresh();
                break;

            case 7:
                showThreadStatus();
                break;

            default:
                break;                 /* 0 = back */
        }

    } while (choice != 0);
}
