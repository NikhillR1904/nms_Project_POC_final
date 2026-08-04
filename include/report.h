/*********************************************************************
 *  report.h - MODULE 8 : Report Generation  (src/report/report.c)
 *
 *  Compiles device inventory, alarm history and uptime statistics
 *  into nms_report.txt.
 *********************************************************************/

#ifndef REPORT_H
#define REPORT_H

#include "nms_types.h"

void generateReport(void);

#endif /* REPORT_H */
