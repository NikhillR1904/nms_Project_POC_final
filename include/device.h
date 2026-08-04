/*********************************************************************
 *  device.h - MODULE 1 : Device Management  (src/device/device.c)
 *
 *  Device registry CRUD plus persistence. Add / update / delete are
 *  ADMIN-only; view and search are available to both roles.
 *********************************************************************/

#ifndef DEVICE_H
#define DEVICE_H

#include "nms_types.h"

void loadDevices(void);            /* load devices.dat into memory       */
void saveDevices(void);            /* persist the registry to disk       */
int  findDeviceIndex(int id);      /* O(1) hash lookup - index, or -1    */
int  findDeviceIndexLinear(int id);/* O(n) scan, kept for comparison     */
void addDevice(void);              /* ADMIN only                         */
void viewDevices(void);            /* tabular listing of all devices     */
void updateDevice(void);           /* ADMIN only                         */
void deleteDevice(void);           /* ADMIN only - shifts array down     */
void searchDevice(void);           /* full detail for a single device    */

#endif /* DEVICE_H */
