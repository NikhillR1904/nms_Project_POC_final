/*********************************************************************
 *  main.c - ENTRY POINT + GLOBAL DATA + SHARED INPUT HELPERS
 *
 *  Enterprise Telecom Network Management System (NMS) - POC
 *
 *  Program flow:
 *      1. Load users, devices and alarms from the data files
 *      2. Login (src/auth/login.c) - 3 attempts, role is stored
 *         in the global currentUser
 *      3. Route to the correct role menu:
 *              ADMIN     -> adminMenu()      (src/admin/admin.c)
 *              OPERATOR  -> operatorMenu()   (src/operator/operator.c)
 *      4. On exit, save all data and log the shutdown
 *
 *  Build:  make          (see README.md)
 *********************************************************************/

#include "nms_types.h"
#include "common.h"
#include "login.h"
#include "device.h"
#include "alarm.h"
#include "dashboard.h"
#include "logger.h"
#include "admin.h"
#include "operator.h"

/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <stdlib.h>  /* rand, srand, exit */
#include <string.h>  /* strcmp, strncpy, memset */
#include <time.h>    /* time_t, strftime */

#include "nms_thread.h"     /* pthread mutexes + background threads */
#include "device_hash.h"    /* O(1) device lookup index             */

/* ================================================================
 *  GLOBAL DATA - declared 'extern' in nms.h, defined once here
 * ================================================================ */
Device devices[MAX_DEVICES];
int    deviceCount = 0;

Alarm  alarms[MAX_ALARMS];
int    alarmCount  = 0;

User   users[MAX_USERS];
int    userCount   = 0;

User   currentUser;               /* the user of the active session */

/* ================================================================
 *  SHARED INPUT HELPERS (secure coding - validated input)
 *  Used by every module, so they live here in main.c
 * ================================================================ */
int readInt(const char *prompt, int min, int max)
{
    char buf[50];
    int  value;

    while (1)
    {
        (void)printf("%s", prompt);

        if (fgets(buf, sizeof(buf), stdin) == NULL)
        {
            continue;
        }
        if ((sscanf(buf, "%d", &value) == 1) && (value >= min) && (value <= max))
        {
            return value;
        }
        (void)printf("  Invalid input. Enter a number between %d and %d.\n",
               min, max);
    }
}

void readString(const char *prompt, char *dest, int size)
{
    if ((dest == NULL) || (size <= 1))
    {
        return;                        /* defensive check */
    }

    while (1)
    {
        (void)printf("%s", prompt);

        if (fgets(dest, size, stdin) != NULL)
        {
            dest[strcspn(dest, "\n")] = '\0';     /* strip newline    */
            if (strlen(dest) > 0U)
            {
                return;
            }
        }
        (void)printf("  Input cannot be empty.\n");
    }
}

/* ================================================================
 *  MAIN
 * ================================================================ */
int main(void)
{
    srand((unsigned int)time(NULL));

    /* -------- start-up order matters --------
     * 1. mutexes first  - every module below may log, and logEvent()
     *                     takes a lock
     * 2. hash index     - emptied before loadDevices() fills it
     * 3. data files     - loadDevices() rebuilds the index itself   */
    nmsThreadInit();
    hashInit();

    loadUsers();
    loadDevices();
    loadAlarms();
    logEvent("NMS started");

    (void)printf("\n=====================================================\n");
    (void)printf("   ENTERPRISE TELECOM NETWORK MANAGEMENT SYSTEM\n");
    (void)printf("     Proof of Concept  -  C / pthreads / Hash Table\n");
    (void)printf("=====================================================\n");

    /* -------- Module 0 : authentication -------- */
    if (!loginUser())
    {
        logEvent("NMS stopped (login failed)");
        (void)printf("Session terminated.\n");
        return 1;
    }

    exportDashboardData();            /* refresh the web dashboard */

    /* -------- route to the menu for this user's role -------- */
    if (isAdmin() != 0)
    {
        adminMenu();
    }
    else
    {
        operatorMenu();
    }

    /* -------- clean shutdown --------
     * Stop the background threads BEFORE saving, so nothing is still
     * writing to devices[] or alarms[] while we persist them. */
    nmsThreadShutdown();

    saveDevices();
    saveAlarms();
    saveUsers();
    exportDashboardData();
    logEvent("NMS stopped");

    (void)printf("\nAll data saved. Session closed. Goodbye!\n");
    return 0;
}
