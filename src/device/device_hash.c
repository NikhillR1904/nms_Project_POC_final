/*********************************************************************
 *  device_hash.c - HASH TABLE INDEX FOR DEVICE MANAGEMENT
 *
 *  Implements the ID -> array-index lookup described in
 *  include/device_hash.h, using separate chaining over a fixed
 *  node pool (no dynamic memory).
 *********************************************************************/

#include "device_hash.h"


/* Standard headers this file uses directly (include-what-you-use):
 * relying on another header to pull them in makes the real
 * dependency invisible and breaks if that header ever changes. */
#include <stdio.h>   /* printf, FILE, fopen */
#include <stdlib.h>  /* rand, srand, exit */

/* ================================================================
 *  INTERNAL STATE
 * ================================================================ */

/* One head pointer per bucket. NULL means the bucket is empty. */
static HashNode *buckets[HASH_SIZE];

/* How many nodes of the fixed pool have been handed out so far.
 * The pool itself lives inside nodeAlloc() - MISRA 8.9 asks that an
 * object used by only one function be defined in that function. */
static int       poolUsed = 0;

/* Recycled nodes go on this list so delete-then-add reuses memory
 * instead of exhausting the pool. */
static HashNode *freeList = NULL;

/* How many devices the index currently believes exist. Compared with
 * the real deviceCount to notice if devices[] was changed by code
 * that forgot to update the index (see hashIsStale). */
static int indexedCount = 0;

/* ---------------- small pool helpers ---------------- */

/* Takes a node from the free list, or from the untouched pool. */
static HashNode *nodeAlloc(void)
{
    /* Fixed pool of nodes. We never call malloc, so we never leak.
     * One device needs exactly one node, so MAX_DEVICES is enough.
     * 'static' keeps it alive between calls without dynamic memory. */
    static HashNode nodePool[MAX_DEVICES];

    HashNode *n;

    if (freeList != NULL)             /* reuse a recycled node */
    {
        n = freeList;
        freeList = freeList->next;
        n->next = NULL;
        return n;
    }
    if (poolUsed < MAX_DEVICES)       /* take a fresh one */
    {
        n = &nodePool[poolUsed];
        poolUsed++;
        n->next = NULL;
        return n;
    }
    return NULL;                      /* pool exhausted */
}

/* Puts a node back so it can be handed out again. */
static void nodeFree(HashNode *n)
{
    if (n == NULL)
    {
        return;
    }
    n->deviceId = 0;
    n->index    = -1;
    n->next     = freeList;
    freeList    = n;
}

/* ================================================================
 *  CORE OPERATIONS
 * ================================================================ */

void hashInit(void)
{
    int i;

    for (i = 0; i < HASH_SIZE; i++)
    {
        buckets[i] = NULL;
    }
    poolUsed     = 0;
    freeList     = NULL;
    indexedCount = 0;
}

int hashFunction(int deviceId)
{
    /* MISRA 17.8: parameters are read-only, so work on a local copy. */
    int key = deviceId;

    /* Modulo by a prime spreads sequential IDs (101, 102, 103 ...)
     * across different buckets. Folding a negative ID to positive
     * keeps the bucket number in range. */
    if (key < 0)
    {
        key = -key;
    }
    return key % HASH_SIZE;
}

int hashInsert(int deviceId, int index)
{
    int       b;
    HashNode *n;
    HashNode *cur;

    if ((index < 0) || (index >= MAX_DEVICES))
    {
        return 0;                     /* defensive bounds check */
    }

    b = hashFunction(deviceId);

    /* Reject duplicates - device IDs must be unique. */
    for (cur = buckets[b]; cur != NULL; cur = cur->next)
    {
        if (cur->deviceId == deviceId)
        {
            return 0;
        }
    }

    n = nodeAlloc();
    if (n == NULL)
    {
        return 0;                     /* pool full */
    }

    n->deviceId = deviceId;
    n->index    = index;

    /* Insert at the head of the chain - O(1). */
    n->next     = buckets[b];
    buckets[b]  = n;
    indexedCount++;
    return 1;
}

int hashIsStale(void)
{
    /* An O(1) consistency check: if the number of devices in the array
     * no longer matches the number the index knows about, some code
     * path changed devices[] without telling us. */
    return (indexedCount != deviceCount) ? 1 : 0;
}

int hashSearch(int deviceId)
{
    int       b;
    HashNode *cur;

    /* Self-healing: rebuild automatically if the array was modified
     * behind our back. Costs O(n) only in that rare case; a normal
     * lookup stays O(1). */
    if (hashIsStale() != 0)
    {
        hashRebuild();
    }

    b = hashFunction(deviceId);

    /* Walk this bucket's chain only - normally one or two steps,
     * never the whole array. */
    for (cur = buckets[b]; cur != NULL; cur = cur->next)
    {
        if (cur->deviceId == deviceId)
        {
            return cur->index;
        }
    }
    return -1;                        /* not registered */
}

int hashDelete(int deviceId)
{
    int       b = hashFunction(deviceId);
    HashNode *cur  = buckets[b];
    HashNode *prev = NULL;

    while (cur != NULL)
    {
        if (cur->deviceId == deviceId)
        {
            if (prev == NULL)
            {
                buckets[b] = cur->next;      /* removing the head */
            }
            else
            {
                prev->next = cur->next;      /* removing mid-chain */
            }
            nodeFree(cur);
            indexedCount--;
            return 1;
        }
        prev = cur;
        cur  = cur->next;
    }
    return 0;                         /* nothing to remove */
}

void hashRebuild(void)
{
    int i;

    /* Deleting a device shifts every later element of devices[] down
     * by one, so the stored indices are all stale. Rebuilding from
     * scratch is O(n) but happens only on delete / load - never on
     * the lookup path, which stays O(1). */
    hashInit();
    for (i = 0; i < deviceCount; i++)
    {
        (void)hashInsert(devices[i].deviceId, i);
    }
    indexedCount = deviceCount;
}

/* ================================================================
 *  DIAGNOSTICS
 * ================================================================ */

int hashCount(void)
{
    int       i;
    int       total = 0;
    HashNode *cur;

    for (i = 0; i < HASH_SIZE; i++)
    {
        for (cur = buckets[i]; cur != NULL; cur = cur->next)
        {
            total++;
        }
    }
    return total;
}

int hashLongestChain(void)
{
    int       i;
    int       longest = 0;
    HashNode *cur;

    for (i = 0; i < HASH_SIZE; i++)
    {
        int len = 0;
        for (cur = buckets[i]; cur != NULL; cur = cur->next)
        {
            len++;
        }
        if (len > longest)
        {
            longest = len;
        }
    }
    return longest;
}

void hashStats(void)
{
    int   i;
    int   used = 0;
    int   total   = hashCount();
    float load;

    for (i = 0; i < HASH_SIZE; i++)
    {
        if (buckets[i] != NULL)
        {
            used++;
        }
    }
    load = (float)total / (float)HASH_SIZE;

    (void)printf("\n+============ DEVICE HASH TABLE STATS ============+\n");
    (void)printf("|  Buckets available : %-4d                       |\n", HASH_SIZE);
    (void)printf("|  Buckets in use    : %-4d                       |\n", used);
    (void)printf("|  Devices indexed   : %-4d                       |\n", total);
    (void)printf("|  Load factor       : %-5.2f                      |\n", load);
    (void)printf("|  Longest chain     : %-4d                       |\n",
           hashLongestChain());
    (void)printf("+-------------------------------------------------+\n");
    (void)printf("|  Lookup cost: O(1) average via hashSearch()     |\n");
    (void)printf("+=================================================+\n");
}