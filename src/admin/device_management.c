/*********************************************************************
 *  device_management.c - ADMIN ROLE : DEVICE MANAGEMENT SCREEN
 *
 *  Wraps the Device Management module (src/device/device.c) in an
 *  administrator-only menu. The underlying functions still perform
 *  their own isAdmin() checks, so access control cannot be bypassed
 *  even if this menu were reached another way (defence in depth).
 *********************************************************************/

#include "admin.h"
#include "common.h"
#include "device.h"
#include "login.h"
#include "device_hash.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

void adminDeviceMenu(void)
{
    int choice;

    do
    {
        (void)printf("\n--------- DEVICE MANAGEMENT (ADMIN) ---------\n");
        (void)printf("1. Add Device\n");
        (void)printf("2. View All Devices\n");
        (void)printf("3. Update Device\n");
        (void)printf("4. Delete Device\n");
        (void)printf("5. Search Device by ID     (O(1) hash lookup)\n");
        (void)printf("6. Hash Table Statistics\n");
        (void)printf("0. Back to Admin Menu\n");

        choice = readInt("Enter choice: ", 0, 6);

        switch (choice)
        {
            case 1:  addDevice();    break;
            case 2:  viewDevices();  break;
            case 3:  updateDevice(); break;
            case 4:  deleteDevice(); break;
            case 5:  searchDevice(); break;
            case 6:  hashStats();    break;
            default:                 break;
        }

    } while (choice != 0);
}
