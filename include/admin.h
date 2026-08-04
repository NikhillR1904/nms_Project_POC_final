/*********************************************************************
 *  admin.h - ADMIN ROLE MENUS  (src/admin/)
 *
 *  Menu routing available only to a user whose role is ADMIN. Each
 *  submenu re-checks isAdmin() rather than trusting the caller, so
 *  privilege cannot be bypassed by reaching a function directly.
 *
 *      admin.c              - top-level administrator menu
 *      device_management.c  - device CRUD screen
 *      user_management.c    - operator registration, password reset
 *      report_management.c  - report generation and review
 *********************************************************************/

#ifndef ADMIN_H
#define ADMIN_H

#include "nms_types.h"

void adminMenu(void);          /* admin.c              */
void adminDeviceMenu(void);    /* device_management.c  */
void adminUserMenu(void);      /* user_management.c    */
void adminReportMenu(void);    /* report_management.c  */
void threadMenu(void);         /* src/thread/thread_menu.c - pthreads */

#endif /* ADMIN_H */
