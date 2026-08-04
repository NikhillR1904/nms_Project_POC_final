/*********************************************************************
 *  report_management.c - ADMIN ROLE : REPORTING SCREEN
 *
 *  Gives the administrator a single place to:
 *      - generate the full system report file (nms_report.txt)
 *      - review the performance summary on screen
 *      - review the alarm history on screen
 *
 *  The heavy lifting stays in report.c / performance.c / alarm.c;
 *  this file only provides the admin-facing menu.
 *********************************************************************/

#include "admin.h"
#include "common.h"
#include "report.h"
#include "performance.h"
#include "logger.h"
#include "alarm.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

void adminReportMenu(void)
{
    int choice;

    do
    {
        (void)printf("\n--------- REPORT MANAGEMENT (ADMIN) ---------\n");
        (void)printf("1. Generate Full System Report (file)\n");
        (void)printf("2. View Performance Summary\n");
        (void)printf("3. View Alarm History\n");
        (void)printf("0. Back to Admin Menu\n");

        choice = readInt("Enter choice: ", 0, 3);

        switch (choice)
        {
            case 1:  generateReport();      break;
            case 2:  performanceAnalysis(); break;
            case 3:  viewAlarms();          break;
            default:                        break;
        }

    } while (choice != 0);
}
