/*********************************************************************
 *  device_status.c - OPERATOR ROLE : DEVICE HEALTH SCREEN
 *
 *  Read-only health view for the operator:
 *      - health table of every device (CPU, memory, signal, temp)
 *      - list of only the devices currently FAULTY
 *      - detailed look-up of one device by ID
 *
 *  The operator can watch everything here but cannot add, edit or
 *  delete a device - those actions belong to the administrator.
 *********************************************************************/

#include "operator.h"
#include "common.h"
#include "device.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <string.h>  /* strcmp, strncpy, memset */

static void healthTable(void)
{
    int i;

    if (deviceCount == 0)
    {
        (void)printf("No devices registered. Ask the ADMIN to add devices.\n");
        return;
    }

    (void)printf("\n%-6s %-15s %-8s %-6s %-6s %-8s %-7s\n",
           "ID", "NAME", "STATUS", "CPU%", "MEM%", "SIG(dBm)", "TEMP C");
    (void)printf("---------------------------------------------------------------\n");

    for (i = 0; i < deviceCount; i++)
    {
        (void)printf("%-6d %-15s %-8s %-6d %-6d %-8d %-7.1f\n",
               devices[i].deviceId, devices[i].name, devices[i].status,
               devices[i].cpuUsage, devices[i].memoryUsage,
               devices[i].signalStrength, devices[i].temperature);
    }
}

static void faultyOnly(void)
{
    int i;
    int shown = 0;

    (void)printf("\n--- Devices currently FAULTY ---\n");
    for (i = 0; i < deviceCount; i++)
    {
        if (strcmp(devices[i].status, "ONLINE") != 0)
        {
            (void)printf("Device %d (%s): CPU=%d%% MEM=%d%% TEMP=%.1fC SIG=%d dBm\n",
                   devices[i].deviceId, devices[i].name,
                   devices[i].cpuUsage, devices[i].memoryUsage,
                   devices[i].temperature, devices[i].signalStrength);
            shown++;
        }
    }

    if (shown == 0)
    {
        (void)printf("All devices are ONLINE.\n");
    }
}

void operatorDeviceStatus(void)
{
    int choice;

    do
    {
        (void)printf("\n--------- DEVICE STATUS (OPERATOR) ---------\n");
        (void)printf("1. Health Table - All Devices\n");
        (void)printf("2. Faulty Devices Only\n");
        (void)printf("3. Look Up One Device by ID\n");
        (void)printf("0. Back to Operator Menu\n");

        choice = readInt("Enter choice: ", 0, 3);

        switch (choice)
        {
            case 1:  healthTable();  break;
            case 2:  faultyOnly();   break;
            case 3:  searchDevice(); break;
            default:                 break;
        }

    } while (choice != 0);
}
