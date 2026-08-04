/*********************************************************************
 *  device.c - MODULE 1 : DEVICE MANAGEMENT MODULE
 *
 *  Responsibilities:
 *    - Register, view, update, delete and search network devices
 *    - Persist all device records to devices.dat
 *    - Enforce role-based access:
 *        ADMIN    -> add / update / delete devices
 *        OPERATOR -> view / search only
 *********************************************************************/

#include "device.h"
#include "common.h"
#include "login.h"
#include "logger.h"
#include "dashboard.h"

/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <string.h>  /* strcmp, strncpy, memset */

#include "device_hash.h"   /* O(1) ID -> index lookup */
#include "nms_thread.h"    /* mutexes for thread safety */

/* ---------------- persistence ---------------- */
void saveDevices(void)
{
    FILE *fp = fopen(DEVICE_FILE, "wb");
    if (fp == NULL)
    {
        (void)printf("[ERROR] Could not save devices.\n");
        logEvent("ERROR: saving devices.dat failed");
        return;
    }
    (void)fwrite(&deviceCount, sizeof(int), 1, fp);
    (void)fwrite(devices, sizeof(Device), (size_t)deviceCount, fp);
    (void)fclose(fp);
}

void loadDevices(void)
{
    FILE *fp = fopen(DEVICE_FILE, "rb");
    if (fp == NULL)
    {
        return;                       /* first run - nothing saved yet */
    }
    if (fread(&deviceCount, sizeof(int), 1U, fp) != 1U)
    {
        deviceCount = 0;
    }
    if ((deviceCount > 0) && (deviceCount <= MAX_DEVICES))
    {
        if (fread(devices, sizeof(Device), (size_t)deviceCount, fp)
            != (size_t)deviceCount)
        {
            deviceCount = 0;          /* corrupted file - start clean */
            logEvent("WARNING: devices.dat corrupted, starting clean");
        }
    }
    else
    {
        deviceCount = 0;
    }
    (void)fclose(fp);

    /* The whole array was just replaced, so the index must be
     * rebuilt from it before any lookup happens. */
    hashRebuild();
}

/* ---------------- lookup ---------------- */
/*  Was a linear scan of the whole array - O(n).
 *  Now a single hash-table probe          - O(1) average.
 *
 *  The array devices[] is unchanged; the hash table is just a fast
 *  index that remembers where each device ID lives in that array.  */
int findDeviceIndex(int id)
{
    int idx;

    lockDevices();
    idx = hashSearch(id);
    unlockDevices();

    return idx;
}

/*  Kept so the tests can compare the two approaches side by side and
 *  prove the hash returns exactly the same answer as a full scan.   */
int findDeviceIndexLinear(int id)
{
    int i;

    for (i = 0; i < deviceCount; i++)
    {
        if (devices[i].deviceId == id)
        {
            return i;
        }
    }
    return -1;
}

/* ---------------- operations ---------------- */
void addDevice(void)
{
    Device d;
    char   msg[MSG_LEN];

    if (!isAdmin())
    {
        (void)printf("[ACCESS DENIED] Only ADMIN can add devices.\n");
        logEvent("ACCESS DENIED: operator tried addDevice");
        return;
    }
    if (deviceCount >= MAX_DEVICES)
    {
        (void)printf("Device limit reached (%d).\n", MAX_DEVICES);
        return;
    }

    (void)memset(&d, 0, sizeof(Device));
    d.deviceId = readInt("Enter Device ID (1-9999): ", 1, 9999);

    if (findDeviceIndex(d.deviceId) != -1)
    {
        (void)printf("Device ID %d already exists.\n", d.deviceId);
        return;
    }

    readString("Enter Device Name: ", d.name, NAME_LEN);
    readString("Enter Device Type (router/tower/switch): ", d.type, TYPE_LEN);

    /* initial healthy values before first poll */
    d.cpuUsage       = 10;
    d.memoryUsage    = 10;
    d.signalStrength = -60;
    d.temperature    = 35.0f;
    (void)strncpy(d.status, "ONLINE", STATUS_LEN - 1);

    lockDevices();
    devices[deviceCount] = d;
    (void)hashInsert(d.deviceId, deviceCount);   /* keep the index in sync */
    deviceCount++;
    unlockDevices();

    saveDevices();
    exportDashboardData();

    (void)snprintf(msg, sizeof(msg), "Device added: ID=%d Name=%s by %s",
             d.deviceId, d.name, currentUser.username);
    logEvent(msg);
    (void)printf("Device added successfully.\n");
}

void viewDevices(void)
{
    int i;
    if (deviceCount == 0)
    {
        (void)printf("No devices registered.\n");
        return;
    }
    (void)printf("\n%-6s %-15s %-10s %-8s\n", "ID", "NAME", "TYPE", "STATUS");
    (void)printf("------------------------------------------------\n");
    for (i = 0; i < deviceCount; i++)
    {
        (void)printf("%-6d %-15s %-10s %-8s\n",
               devices[i].deviceId, devices[i].name,
               devices[i].type, devices[i].status);
    }
}

void updateDevice(void)
{
    int  id;
    int  idx;
    char msg[MSG_LEN];

    if (!isAdmin())
    {
        (void)printf("[ACCESS DENIED] Only ADMIN can update devices.\n");
        logEvent("ACCESS DENIED: operator tried updateDevice");
        return;
    }

    id  = readInt("Enter Device ID to update: ", 1, 9999);
    idx = findDeviceIndex(id);
    if (idx == -1)
    {
        (void)printf("Device not found.\n");
        return;
    }
    readString("Enter new Device Name: ", devices[idx].name, NAME_LEN);
    readString("Enter new Type (router/tower/switch): ",
               devices[idx].type, TYPE_LEN);
    saveDevices();
    exportDashboardData();

    (void)snprintf(msg, sizeof(msg), "Device updated: ID=%d by %s",
             id, currentUser.username);
    logEvent(msg);
    (void)printf("Device updated successfully.\n");
}

void deleteDevice(void)
{
    int  id;
    int  idx;
    int  i;
    char msg[MSG_LEN];

    if (!isAdmin())
    {
        (void)printf("[ACCESS DENIED] Only ADMIN can delete devices.\n");
        logEvent("ACCESS DENIED: operator tried deleteDevice");
        return;
    }

    id  = readInt("Enter Device ID to delete: ", 1, 9999);
    idx = findDeviceIndex(id);
    if (idx == -1)
    {
        (void)printf("Device not found.\n");
        return;
    }
    lockDevices();
    for (i = idx; i < (deviceCount - 1); i++)
    {
        devices[i] = devices[i + 1];
    }
    deviceCount--;

    /* Every device after idx just moved down one slot, so all the
     * stored indices are stale - rebuild the whole index. */
    hashRebuild();
    unlockDevices();

    saveDevices();
    exportDashboardData();

    (void)snprintf(msg, sizeof(msg), "Device deleted: ID=%d by %s",
             id, currentUser.username);
    logEvent(msg);
    (void)printf("Device deleted successfully.\n");
}

void searchDevice(void)
{
    int id;
    int idx;

    id  = readInt("Enter Device ID to search: ", 1, 9999);
    idx = findDeviceIndex(id);
    if (idx == -1)
    {
        (void)printf("Device not found.\n");
        return;
    }
    (void)printf("\nID: %d | Name: %s | Type: %s | Status: %s\n",
           devices[idx].deviceId, devices[idx].name,
           devices[idx].type, devices[idx].status);
    (void)printf("CPU: %d%% | Mem: %d%% | Signal: %d dBm | Temp: %.1f C\n",
           devices[idx].cpuUsage, devices[idx].memoryUsage,
           devices[idx].signalStrength, devices[idx].temperature);
    (void)printf("Polls: %ld | Faulty polls: %ld\n",
           devices[idx].totalPolls, devices[idx].faultyPolls);
}
