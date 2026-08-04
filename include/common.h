/*********************************************************************
 *  common.h - Shared input helpers (implemented in src/main.c)
 *
 *  Validated console input used by every interactive module. Keeping
 *  these behind one header lets the unit-test suite substitute its
 *  own scripted versions without touching module code.
 *********************************************************************/

#ifndef COMMON_H
#define COMMON_H

#include "nms_types.h"

/* Reads an integer, re-prompting until it lies within [min, max]. */
int  readInt(const char *prompt, int min, int max);

/* Reads a line of text into dest, truncated safely to size-1 chars. */
void readString(const char *prompt, char *dest, int size);

#endif /* COMMON_H */
