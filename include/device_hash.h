/*********************************************************************
 *  device_hash.h - HASH TABLE INDEX FOR DEVICE MANAGEMENT
 *
 *  WHY THIS EXISTS
 *  ---------------
 *  The device registry itself is still the plain array `devices[]`
 *  declared in nms_types.h. Nothing about that changed.
 *
 *  What this module adds is a *fast index* on top of that array:
 *
 *        deviceId  --(hash)-->  bucket  -->  array index
 *
 *  Before: findDeviceIndex() scanned the whole array   -> O(n)
 *  After : findDeviceIndex() asks the hash table       -> O(1) average
 *
 *  HOW IT WORKS  (separate chaining)
 *  ---------------------------------
 *  1. hashFunction(id) turns a device ID into a bucket number.
 *  2. Several IDs can land in the same bucket ("collision"), so each
 *     bucket holds a small linked list of entries.
 *  3. Each entry stores the device ID and its position in devices[].
 *
 *  Nodes come from a fixed pool (no malloc / no free), so there is
 *  nothing to leak - which keeps the Valgrind report clean and keeps
 *  the code easy to follow.
 *
 *  KEEPING THE INDEX IN SYNC
 *  -------------------------
 *  The index only stays correct if it is updated whenever devices[]
 *  changes. device.c does exactly that:
 *      addDevice()    -> hashInsert()
 *      deleteDevice() -> hashRebuild()   (indices shift after removal)
 *      loadDevices()  -> hashRebuild()   (whole array replaced)
 *********************************************************************/

#ifndef DEVICE_HASH_H
#define DEVICE_HASH_H

#include "nms_types.h"

/* Number of buckets. A prime number spreads IDs more evenly than a
 * round number, which keeps the chains short. 101 comfortably covers
 * MAX_DEVICES (100) at a load factor of about 1.0. */
#define HASH_SIZE 101

/* One entry in a bucket's chain. */
typedef struct HashNode
{
    int              deviceId;   /* the key   - device ID            */
    int              index;      /* the value - position in devices[] */
    struct HashNode *next;       /* next entry in this bucket         */
} HashNode;

/* ---------------- core operations ---------------- */

/* Empties the table. Call once at startup. */
void hashInit(void);

/* Turns a device ID into a bucket number (0 .. HASH_SIZE-1). */
int  hashFunction(int deviceId);

/* Adds one ID -> index mapping. Returns 1 on success, 0 if the table
 * is full or the ID is already present. */
int  hashInsert(int deviceId, int index);

/* Looks up a device ID. Returns its index in devices[], or -1.
 * This is the O(1) replacement for the old linear scan. */
int  hashSearch(int deviceId);

/* Removes one ID -> index mapping. Returns 1 if it was found. */
int  hashDelete(int deviceId);

/* Throws the index away and rebuilds it from devices[].
 * Needed after any operation that shifts array positions. */
void hashRebuild(void);

/* 1 if devices[] was changed without the index being updated.
 * hashSearch() calls this itself and repairs the index if needed,
 * so lookups are always correct even if a caller forgets. */
int  hashIsStale(void);

/* ---------------- diagnostics (used by the tests & demo) -------- */

/* How many mappings the table currently holds. */
int  hashCount(void);

/* Longest chain in any bucket - a quick collision health check. */
int  hashLongestChain(void);

/* Prints bucket usage, load factor and chain length to the console. */
void hashStats(void);

#endif /* DEVICE_HASH_H */
