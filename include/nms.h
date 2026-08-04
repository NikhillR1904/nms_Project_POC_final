/*********************************************************************
 *  nms.h - Umbrella header for Enterprise Telecom NMS (POC)
 *
 *  Every module now owns a dedicated header. This file simply pulls
 *  them all in, so any translation unit can `#include "nms.h"` and
 *  see the complete public interface of the system.
 *
 *  Project layout:
 *    include/nms_types.h           - constants, structures, globals
 *    include/common.h              - validated input helpers
 *    include/login.h               - Module 0 : Login / Auth
 *    include/device.h              - Module 1 : Device Management
 *    include/monitoring.h          - Module 2 : Monitoring
 *    include/fault.h               - Module 3 : Fault Detection
 *    include/alarm.h               - Module 4 : Alarm Management
 *    include/performance.h         - Module 5 : Performance
 *    include/dashboard.h           - Module 6 : Dashboard
 *    include/logger.h              - Module 7 : Log Management
 *    include/report.h              - Module 8 : Reports
 *    include/admin.h               - ADMIN role menus
 *    include/operator.h            - OPERATOR role menus
 *    include/device_hash.h         - O(1) device ID -> index table
 *    include/nms_thread.h          - pthread mutexes + worker threads
 *
 *    src/main.c                    - entry point + global data
 *    src/<module>/<module>.c       - one .c per header above
 *
 *  Build:  make        (or see README.md for the gcc one-liner)
 *  Test :  make test
 *********************************************************************/

#ifndef NMS_H
#define NMS_H

#include "nms_types.h"
#include "common.h"

#include "login.h"
#include "device.h"
#include "monitoring.h"
#include "fault.h"
#include "alarm.h"
#include "performance.h"
#include "dashboard.h"
#include "logger.h"
#include "report.h"

#include "admin.h"
#include "operator.h"

#include "device_hash.h"   /* hash-table device index */
#include "nms_thread.h"    /* pthread mutexes/threads */

#endif /* NMS_H */
