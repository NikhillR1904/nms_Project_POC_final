/*********************************************************************
 *  alarm.h - MODULE 4 : Alarm Management  (src/alarm/alarm.c)
 *
 *  Raises severity-classified alarms, persists the full history, and
 *  manages the alarm lifecycle:  ACTIVE -> ACK.
 *********************************************************************/

#ifndef ALARM_H
#define ALARM_H

#include "nms_types.h"

void loadAlarms(void);         /* load alarms.dat into memory            */
void saveAlarms(void);         /* persist the alarm history to disk      */
void raiseAlarm(int deviceId, const char *severity, const char *message);
void viewAlarms(void);         /* timestamped listing of all alarms      */
void acknowledgeAlarm(void);   /* moves one alarm from ACTIVE to ACK     */

#endif /* ALARM_H */
