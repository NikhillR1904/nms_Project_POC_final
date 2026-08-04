/*********************************************************************
 *  user_management.c - ADMIN ROLE : OPERATOR ACCOUNT MANAGEMENT
 *
 *  Lets the administrator:
 *      - register new operator accounts
 *      - list every account and its role
 *      - reset any user's password
 *
 *  Passwords are never printed - only usernames and roles are shown.
 *********************************************************************/

#include "admin.h"
#include "common.h"
#include "login.h"
#include "logger.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>  /* printf, FILE, fopen */

static void listUsers(void)
{
    int i;

    (void)printf("\n%-5s %-20s %-10s\n", "ID", "USERNAME", "ROLE");
    (void)printf("-------------------------------------\n");
    for (i = 0; i < userCount; i++)
    {
        (void)printf("%-5d %-20s %-10s\n",
               users[i].userId, users[i].username, users[i].role);
    }
    (void)printf("Total accounts: %d\n", userCount);
}

void adminUserMenu(void)
{
    int choice;

    if (!isAdmin())
    {
        (void)printf("[ACCESS DENIED] Only ADMIN can manage user accounts.\n");
        logEvent("ACCESS DENIED: non-admin tried user management");
        return;
    }

    do
    {
        (void)printf("\n--------- USER MANAGEMENT (ADMIN) ---------\n");
        (void)printf("1. Register New Operator\n");
        (void)printf("2. View All Accounts\n");
        (void)printf("3. Reset a Password\n");
        (void)printf("0. Back to Admin Menu\n");

        choice = readInt("Enter choice: ", 0, 3);

        switch (choice)
        {
            case 1:  registerOperator(); break;
            case 2:  listUsers();        break;
            case 3:  resetPassword();    break;
            default:                     break;
        }

    } while (choice != 0);
}
