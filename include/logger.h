/*********************************************************************
 *  logger.h - MODULE 7 : Log Management  (src/logger/logger.c)
 *
 *  Appends timestamped entries to nms_log.txt, giving a complete
 *  audit trail of user actions, alarms and access-denied events.
 *********************************************************************/

#ifndef LOGGER_H
#define LOGGER_H

#include "nms_types.h"

void logEvent(const char *event);  /* NULL events are ignored safely     */
void viewLogs(void);               /* ADMIN only - prints the log file   */

#endif /* LOGGER_H */
