/*********************************************************************
 *  operator.h - OPERATOR ROLE MENUS  (src/operator/)
 *
 *  Menu routing for a user whose role is OPERATOR. Operators may
 *  monitor, view and acknowledge, but never modify the device
 *  registry, register users, or read the audit log.
 *
 *      operator.c           - top-level operator menu
 *      monitoring_menu.c    - run polling cycles, view dashboard
 *      alarm_management.c   - view and acknowledge alarms
 *      device_status.c      - read-only device health view
 *********************************************************************/

#ifndef OPERATOR_H
#define OPERATOR_H

#include "nms_types.h"

void operatorMenu(void);            /* operator.c           */
void operatorMonitoringMenu(void);  /* monitoring_menu.c    */
void operatorAlarmMenu(void);       /* alarm_management.c   */
void operatorDeviceStatus(void);    /* device_status.c      */

#endif /* OPERATOR_H */
