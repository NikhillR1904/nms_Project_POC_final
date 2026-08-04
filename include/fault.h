/*********************************************************************
 *  fault.h - MODULE 3 : Fault Detection  (src/fault/fault.c)
 *
 *  Compares one device's readings against the configured thresholds,
 *  raises an alarm per breach, and marks the device ONLINE or FAULTY.
 *
 *      CPU    > 90 %      -> CRITICAL
 *      Memory > 85 %      -> WARNING
 *      Temp   > 75 C      -> CRITICAL
 *      Signal < -110 dBm  -> WARNING
 *********************************************************************/

#ifndef FAULT_H
#define FAULT_H

#include "nms_types.h"

/* Out-of-range indices are ignored (defensive bounds check). */
void checkThresholds(int deviceIndex);

#endif /* FAULT_H */
