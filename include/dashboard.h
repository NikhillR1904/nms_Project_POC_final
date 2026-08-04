/*********************************************************************
 *  dashboard.h - MODULE 6 : Dashboard  (src/dashboard/dashboard.c)
 *
 *  Console summary view, plus the data export that drives the
 *  browser-based dashboard (ui/dashboard.html reads ui/data.js).
 *********************************************************************/

#ifndef DASHBOARD_H
#define DASHBOARD_H

#include "nms_types.h"

void showDashboard(void);         /* console overview                    */
void exportDashboardData(void);   /* writes ui/data.js for the frontend  */

#endif /* DASHBOARD_H */
