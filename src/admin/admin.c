/*********************************************************************
 *  admin.c - ADMIN ROLE : MAIN MENU
 *
 *  The administrator owns the system. Responsibilities:
 *      - Login (handled before this menu is reached)
 *      - Add / Edit / Delete devices   -> device_management.c
 *      - Manage operator accounts      -> user_management.c
 *      - View all system logs          -> logger.c
 *      - Generate reports              -> report_management.c
 *      - Configure and run monitoring  -> monitoring.c
 *
 *  Every option an operator has is also available to the admin.
 *********************************************************************/

#include "admin.h"
#include "common.h"
#include "login.h"
#include "device.h"
#include "monitoring.h"
#include "alarm.h"
#include "performance.h"
#include "dashboard.h"
#include "logger.h"
#include "report.h"
#include "operator.h"
#include "nms_thread.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

void adminMenu(void)
{
    int choice;

    do
    {
        (void)printf("\n=============== ADMIN MENU ===============\n");
        (void)printf("  Signed in as : %s   Role : %s\n",
               currentUser.username, currentUser.role);
        (void)printf("------------------------------------------\n");
        (void)printf("1. Device Management      (add/edit/delete)\n");
        (void)printf("2. Start Monitoring       (single-threaded)\n");
        (void)printf("9. Threaded Monitoring    (pthread options)\n");
        (void)printf("3. Alarm Management       (view/acknowledge)\n");
        (void)printf("4. Performance Analysis\n");
        (void)printf("5. Dashboard\n");
        (void)printf("6. View System Logs       (admin only)\n");
        (void)printf("7. Report Management\n");
        (void)printf("8. User Management        (operators)\n");
        (void)printf("0. Logout & Exit\n");

        choice = readInt("Enter choice: ", 0, 9);

        switch (choice)
        {
            case 1:  adminDeviceMenu();     break;
            case 2:  startMonitoring();     break;   /* Modules 2 + 3 */
            case 3:  operatorAlarmMenu();   break;   /* shared screen */
            case 4:  performanceAnalysis(); break;
            case 5:  showDashboard();       break;
            case 6:  viewLogs();            break;
            case 7:  adminReportMenu();     break;
            case 8:  adminUserMenu();       break;
            case 9:  threadMenu();          break;   /* pthreads      */
            default:                        break;   /* 0 = logout    */
        }

    } while (choice != 0);

    logEvent("Admin session ended");
}
