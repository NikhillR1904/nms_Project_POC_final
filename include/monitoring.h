/*********************************************************************
 *  monitoring.h - MODULE 2 : Monitoring  (src/monitoring/monitoring.c)
 *
 *  Polls every registered device, simulates live sensor readings,
 *  updates performance counters, and hands each device to Module 3
 *  for threshold checking.
 *********************************************************************/

#ifndef MONITORING_H
#define MONITORING_H

#include "nms_types.h"

void pollDevices(void);        /* one complete polling cycle             */
void startMonitoring(void);    /* prompts for a cycle count, then polls  */

#endif /* MONITORING_H */
