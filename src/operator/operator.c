/*********************************************************************
 *  operator.c - OPERATOR ROLE : MAIN MENU
 *
 *  The operator works the NOC shift. Responsibilities:
 *      - Login (handled before this menu is reached)
 *      - Monitor devices               -> monitoring_menu.c
 *      - View CPU / memory / network    -> device_status.c
 *      - Acknowledge alarms             -> alarm_management.c
 *      - Generate reports               -> report.c
 *      - View the dashboard             -> dashboard.c
 *
 *  Device add / update / delete, user management and system logs
 *  are deliberately absent - those belong to the administrator.
 *********************************************************************/

#include "operator.h"
#include "common.h"
#include "login.h"
#include "monitoring.h"
#include "alarm.h"
#include "dashboard.h"
#include "device.h"
#include "report.h"
#include "performance.h"
#include "logger.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

void operatorMenu(void)
{
    int choice;

    do
    {
        (void)printf("\n============= OPERATOR MENU =============\n");
        (void)printf("  Signed in as : %s   Role : %s\n",
               currentUser.username, currentUser.role);
        (void)printf("-----------------------------------------\n");
        (void)printf("1. Monitoring          (start polling)\n");
        (void)printf("2. Device Status       (CPU / memory / signal)\n");
        (void)printf("3. Alarm Management    (view / acknowledge)\n");
        (void)printf("4. Performance Analysis\n");
        (void)printf("5. Dashboard\n");
        (void)printf("6. Generate Report\n");
        (void)printf("7. Change My Password\n");
        (void)printf("0. Logout & Exit\n");

        choice = readInt("Enter choice: ", 0, 7);

        switch (choice)
        {
            case 1:  operatorMonitoringMenu(); break;
            case 2:  operatorDeviceStatus();   break;
            case 3:  operatorAlarmMenu();      break;
            case 4:  performanceAnalysis();    break;
            case 5:  showDashboard();          break;
            case 6:  generateReport();         break;
            case 7:  resetPassword();          break;   /* own only */
            default:                           break;
        }

    } while (choice != 0);

    logEvent("Operator session ended");
}
