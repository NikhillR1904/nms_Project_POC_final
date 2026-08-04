/*********************************************************************
 *  login.c - MODULE 0 : LOGIN / AUTHENTICATION MODULE
 *
 *  Responsibilities:
 *    - Load / save user accounts (users.dat)
 *    - Authenticate users with 3-attempt limit
 *    - Role-based access:  ADMIN    -> full control
 *                          OPERATOR -> monitor, view, acknowledge
 *    - Register new operators (admin only)
 *    - Password reset
 *
 *  On the very first run a default administrator account is
 *  created automatically:   username: admin   password: admin123
 *********************************************************************/

#include "login.h"
#include "common.h"
#include "logger.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <string.h>  /* strcmp, strncpy, memset */

/* ---------------- persistence ---------------- */
void saveUsers(void)
{
    FILE *fp = fopen(USER_FILE, "wb");
    if (fp == NULL)
    {
        (void)printf("[ERROR] Could not save users.\n");
        logEvent("ERROR: saving users.dat failed");
        return;
    }
    (void)fwrite(&userCount, sizeof(int), 1, fp);
    (void)fwrite(users, sizeof(User), (size_t)userCount, fp);
    (void)fclose(fp);
}

void loadUsers(void)
{
    FILE *fp = fopen(USER_FILE, "rb");

    if (fp != NULL)
    {
        if (fread(&userCount, sizeof(int), 1U, fp) != 1U)
        {
            userCount = 0;
        }
        if ((userCount > 0) && (userCount <= MAX_USERS))
        {
            if (fread(users, sizeof(User), (size_t)userCount, fp)
                != (size_t)userCount)
            {
                userCount = 0;
            }
        }
        else
        {
            userCount = 0;
        }
        (void)fclose(fp);
    }

    /* first run: create the default administrator account */
    if (userCount == 0)
    {
        (void)memset(&users[0], 0, sizeof(User));
        users[0].userId = 1;
        (void)strncpy(users[0].username, "admin",    USER_LEN - 1);
        (void)strncpy(users[0].password, "admin123", PASS_LEN - 1);
        (void)strncpy(users[0].role,     "ADMIN",    ROLE_LEN - 1);
        userCount = 1;
        saveUsers();
        (void)printf("[INFO] Default admin created (admin / admin123).\n");
    }
}

/* ---------------- helpers ---------------- */
static int findUserIndex(const char *username)
{
    int i;
    if (username == NULL)
    {
        return -1;
    }
    for (i = 0; i < userCount; i++)
    {
        if (strcmp(users[i].username, username) == 0)
        {
            return i;
        }
    }
    return -1;
}

int isAdmin(void)
{
    return (strcmp(currentUser.role, "ADMIN") == 0) ? 1 : 0;
}

/* ---------------- authentication ---------------- */
int loginUser(void)
{
    char username[USER_LEN];
    char password[PASS_LEN];
    char msg[MSG_LEN];
    int  attempts;

    (void)printf("\n================ LOGIN ================\n");

    for (attempts = 1; attempts <= 3; attempts++)
    {
        readString("Username: ", username, USER_LEN);
        readString("Password: ", password, PASS_LEN);

        const int idx = findUserIndex(username);
        if ((idx != -1) && (strcmp(users[idx].password, password) == 0))
        {
            currentUser = users[idx];
            (void)snprintf(msg, sizeof(msg), "Login success: %s (%s)",
                     currentUser.username, currentUser.role);
            logEvent(msg);
            (void)printf("\nWelcome %s!  Role: %s\n",
                   currentUser.username, currentUser.role);
            return 1;
        }

        (void)printf("Invalid credentials. Attempt %d of 3.\n", attempts);
        (void)snprintf(msg, sizeof(msg), "Login failed for user: %s", username);
        logEvent(msg);
    }

    (void)printf("Too many failed attempts. Exiting for security.\n");
    logEvent("Login blocked after 3 failed attempts");
    return 0;
}

/* ---------------- registration (admin only) ---------------- */
void registerOperator(void)
{
    User u;
    char msg[MSG_LEN];

    if (!isAdmin())
    {
        (void)printf("[ACCESS DENIED] Only ADMIN can register new users.\n");
        return;
    }
    if (userCount >= MAX_USERS)
    {
        (void)printf("User limit reached (%d).\n", MAX_USERS);
        return;
    }

    (void)memset(&u, 0, sizeof(User));
    readString("New operator username: ", u.username, USER_LEN);

    if (findUserIndex(u.username) != -1)
    {
        (void)printf("Username already exists.\n");
        return;
    }

    readString("New operator password: ", u.password, PASS_LEN);
    u.userId = userCount + 1;
    (void)strncpy(u.role, "OPERATOR", ROLE_LEN - 1);

    users[userCount] = u;
    userCount++;
    saveUsers();

    (void)snprintf(msg, sizeof(msg), "Operator registered: %s", u.username);
    logEvent(msg);
    (void)printf("Operator '%s' registered successfully.\n", u.username);
}

/* ---------------- password reset ---------------- */
void resetPassword(void)
{
    char username[USER_LEN];
    char newPass[PASS_LEN];
    char msg[MSG_LEN];
    int  idx;

    readString("Enter username to reset password: ", username, USER_LEN);
    idx = findUserIndex(username);
    if (idx == -1)
    {
        (void)printf("User not found.\n");
        return;
    }

    /* an operator may reset only their own password */
    if (!isAdmin() && strcmp(currentUser.username, username) != 0)
    {
        (void)printf("[ACCESS DENIED] Operators can reset only their own password.\n");
        return;
    }

    readString("Enter new password: ", newPass, PASS_LEN);
    (void)strncpy(users[idx].password, newPass, PASS_LEN - 1);
    users[idx].password[PASS_LEN - 1] = '\0';

    /* keep the in-memory session consistent */
    if (strcmp(currentUser.username, username) == 0)
    {
        (void)strncpy(currentUser.password, newPass, PASS_LEN - 1);
    }

    saveUsers();
    (void)snprintf(msg, sizeof(msg), "Password reset for user: %s", username);
    logEvent(msg);
    (void)printf("Password updated successfully.\n");
}
