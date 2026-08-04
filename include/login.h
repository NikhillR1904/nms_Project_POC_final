/*********************************************************************
 *  login.h - MODULE 0 : Login / Authentication  (src/auth/login.c)
 *
 *  Credential validation, user persistence, and the role-based
 *  access-control check used by every privileged operation.
 *********************************************************************/

#ifndef LOGIN_H
#define LOGIN_H

#include "nms_types.h"

void loadUsers(void);          /* load users.dat, bootstrap default admin */
void saveUsers(void);          /* persist the user table to users.dat     */
int  loginUser(void);          /* returns 1 on success, 0 on failure      */
void registerOperator(void);   /* ADMIN only - create an operator account */
void resetPassword(void);      /* own password, or any account if ADMIN   */
int  isAdmin(void);            /* 1 if the current user's role is ADMIN   */

#endif /* LOGIN_H */
