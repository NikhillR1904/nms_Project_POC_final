/*********************************************************************
 *  monitoring_menu.c - OPERATOR ROLE : MONITORING SCREEN
 *
 *  The operator's entry point into the Monitoring module:
 *      - run a single poll of every device
 *      - run several polling cycles in a row
 *      - review the live dashboard straight after polling
 *
 *  Each poll collects CPU, memory, signal and temperature, then the
 *  Fault Detection module compares the readings with the thresholds
 *  and raises alarms automatically.
 *********************************************************************/

#include "operator.h"
#include "common.h"
#include "monitoring.h"
#include "dashboard.h"
#include "nms_thread.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

void operatorMonitoringMenu(void)
{
    int choice;

    do
    {
        (void)printf("\n--------- MONITORING (OPERATOR) ---------\n");
        (void)printf("1. Run a Single Poll\n");
        (void)printf("2. Run Multiple Polling Cycles\n");
        (void)printf("3. Show Dashboard\n");
        (void)printf("4. Parallel Poll          (multithreaded)\n");
        (void)printf("0. Back to Operator Menu\n");

        choice = readInt("Enter choice: ", 0, 4);

        switch (choice)
        {
            case 1:  pollDevices();     break;
            case 2:  startMonitoring(); break;
            case 3:  showDashboard();       break;
            case 4:  pollDevicesParallel(); break;
            default:                    break;
        }

    } while (choice != 0);
}
