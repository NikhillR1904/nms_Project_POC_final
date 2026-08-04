# MISRA C:2012 Deviation Record

**Project:** Enterprise Telecom Network Management System (POC)
**Standard:** MISRA C:2012 (including Amendment 1)
**Tool:** Cppcheck 2.x with the `misra` addon
**Scope:** all production code under `src/` and `include/`

Run the scan yourself with:

```
make misra
```

---

## 1. Summary

| | Count |
|---|---|
| Violations before this work | **405** |
| Violations fixed in code | **333** |
| Deviations formally recorded below | **69** |
| False positives / tool limitations recorded below | **3** |
| **Unjustified violations remaining** | **0** |

A deviation is not a defect that was ignored. It is a rule the project
has consciously chosen not to follow, with a written reason, a record of
how far the exception reaches, and a note on how the underlying risk is
controlled instead. That is the process MISRA itself defines in
*MISRA Compliance:2020*.

---

## 2. Rules fixed in the code (333 violations)

These were genuine findings and the source was changed.

### Rule 17.7 (Required) — the value returned by a function shall be used
**276 violations — all fixed.**

Every discarded return value is now explicitly cast to `(void)`, which
is the documented way to say "I have considered this result and I am
deliberately dropping it":

```c
(void)printf("Device added successfully.\n");
(void)snprintf(msg, sizeof(msg), "Device added: ID=%d", d.deviceId);
(void)pthread_mutex_lock(&nmsDeviceLock);
(void)sleep(1);                 /* POSIX sleep() returns unsigned */
```

The last one was only detected after `--library=posix` was added to the
Cppcheck configuration, which teaches the tool the real signatures of
POSIX functions instead of guessing at them.

This matters beyond box-ticking: the cast makes an accidental omission
visible in review, because an un-cast call now stands out.

### Rule 15.6 / 14.4 (Required) — controlling expressions shall be essentially boolean
**14 violations — all fixed.**

C lets any non-zero integer act as "true". MISRA requires the intent be
written out, so implicit truthiness became an explicit comparison:

```c
if (mutexesReady)        ->  if (mutexesReady != 0)
if (faulty)              ->  if (faulty != 0)
if (isAdmin())           ->  if (isAdmin() != 0)
if (getBgStop())         ->  if (getBgStop() != 0)
```

### Rule 10.8 (Required) — no cast of a composite expression to a wider type
**7 violations — all fixed.**

Casting the *result* of arithmetic hides where the conversion happens
and can silently truncate. Each operand is now converted first:

```c
/* before */
uptime = 100.0f * (float)(d->totalPolls - d->faultyPolls)
                / (float)d->totalPolls;

/* after */
const float goodPolls = (float)d->totalPolls - (float)d->faultyPolls;
uptime = (100.0f * goodPolls) / (float)d->totalPolls;
```

Same treatment for the random-number path in `nms_thread.c`, where an
unsigned shift-and-mask is completed before a single conversion to
`int`.

### Rule 10.4 (Required) — operands shall have the same essential type category
**4 violations — all fixed.**

`fread()` returns `size_t` (unsigned), so comparing it against a signed
literal mixed categories:

```c
if (fread(&deviceCount, sizeof(int), 1, fp) != 1)     /* before */
if (fread(&deviceCount, sizeof(int), 1U, fp) != 1U)   /* after  */
```

Likewise `strlen(dest) > 0` became `strlen(dest) > 0U`.

### Rule 12.1 (Advisory) — make operator precedence explicit
**16 violations — all fixed.**

```c
if (alarmCount > 0 && alarmCount <= MAX_ALARMS)        /* before */
if ((alarmCount > 0) && (alarmCount <= MAX_ALARMS))    /* after  */

for (i = idx; i < deviceCount - 1; i++)                /* before */
for (i = idx; i < (deviceCount - 1); i++)              /* after  */
```

### Rule 12.3 (Advisory) — the comma operator shall not be used
**15 violations — all fixed.**

Multi-object declarations were split, one object per line:

```c
int  id, idx, i;      ->    int  id;
                            int  idx;
                            int  i;
```

### Rule 17.8 (Advisory) — a function parameter shall not be modified
**3 violations — all fixed.**

Parameters are now treated as read-only and clamped through a local:

```c
int hashFunction(int deviceId)
{
    int key = deviceId;      /* work on a copy */
    if (key < 0) { key = -key; }
    return key % HASH_SIZE;
}
```

### Rule 8.9 (Advisory) — define an object in the smallest possible scope
**1 violation — fixed.**

The hash table's node pool is used only by `nodeAlloc()`, so it moved
inside that function as a `static` local. It keeps its lifetime, but no
other function can now reach it.

---

## 3. Deviations (69 violations)

### D-01 — Rule 21.6 (Required): the standard I/O functions shall not be used
**2 violations. Deviation accepted.**

- **Why the rule exists:** `printf`/`scanf` have unbounded, format-driven
  behaviour and are a classic source of defects in embedded systems.
- **Why we deviate:** this is a *console* application. Its entire user
  interface is `printf`, its persistence layer is `fopen`/`fread`/
  `fwrite`, and its reports are text files. Removing standard I/O would
  remove the product.
- **How the risk is controlled instead:** all input goes through two
  validated helpers, `readInt()` (range-checked) and `readString()`
  (length-bounded via `fgets`). `scanf("%s")` and `gets()` appear
  nowhere. Every buffer is a fixed-size array written with `snprintf`
  or `strncpy` against `sizeof`.
- **Extent:** whole project, by nature.

### D-02 — Rule 21.10 (Required): the standard time functions shall not be used
**2 violations. Deviation accepted.**

- **Why we deviate:** every alarm and every audit-log line is
  timestamped. Timestamps are a functional requirement of the audit
  trail, not a convenience.
- **How the risk is controlled:** all time formatting goes through a
  single wrapper, `nmsLocalTime()`, which is thread-safe (see D-03).
  No module calls `localtime()` directly.
- **Extent:** `logger.c`, `dashboard.c`, `alarm.c`, `report.c`,
  `alarm_management.c` — all via the one wrapper.

### D-03 — Rule 1.4 (Required): no use of emergent language features
**1 violation. Deviation accepted, Windows builds only.**

- **What triggers it:** `localtime_s()`, the C11 Annex K bounds-checked
  function.
- **Why we deviate:** `localtime()` returns a pointer to one shared
  static buffer, so two threads calling it corrupt each other's result.
  This was a real race found by ThreadSanitizer, not a theoretical one.
  POSIX builds use `localtime_r()`; MinGW does not provide it, and
  `localtime_s()` is the only thread-safe option there.
- **Extent:** one function, `nmsLocalTime()` in `src/thread/nms_thread.c`,
  behind `#ifdef _WIN32`.

### D-04 — Rule 11.5 (Advisory): no conversion from pointer-to-void
**1 violation. Deviation accepted.**

- **Why we deviate:** forced by the pthreads API. A thread entry point
  must be `void *(*)(void *)`, so the argument has to be cast back to
  its real type.
- **How the risk is controlled:** the cast happens on the first line of
  `pollWorker()`, the pointer always points at a `PollJob` owned by the
  caller for the whole thread lifetime, and the caller `pthread_join`s
  before that storage goes out of scope.
- **Extent:** one line.

### D-05 — Rule 8.7 (Advisory): objects/functions used in one file should be static
**3 violations. Deviation accepted.**

- **What triggers it:** `hashIsStale()`, `hashCount()`,
  `hashLongestChain()`.
- **Why we deviate:** they are called from `tests/test_integration.c`,
  a separate translation unit. Making them `static` would make the hash
  table's internal state untestable — trading a real verification
  benefit for a nominal scope benefit.
- **Extent:** three functions in `src/device/device_hash.c`.

### D-06 — Rule 15.5 (Advisory): a function should have a single point of exit
**60 violations. Deviation accepted.**

- **Why the rule exists:** multiple returns can make it harder to see
  that cleanup code always runs.
- **Why we deviate:** the code uses *guard clauses* — invalid input,
  access denial and "not found" return immediately at the top of a
  function, before any resource is acquired:

  ```c
  void addDevice(void)
  {
      if (!isAdmin())          { ...; return; }   /* access denied */
      if (deviceCount >= MAX_DEVICES) { ...; return; }  /* full */
      /* ... the real work, at one indent level ... */
  }
  ```

  The single-exit alternative needs a result variable and several extra
  levels of nesting. In a codebase written to be read by people
  learning C, that is a net loss.
- **How the risk is controlled:** no early return in this project skips
  a cleanup step. Every early return happens *before* a file handle is
  opened or a mutex is taken; functions that do acquire a resource
  release it on every path. Verified by Valgrind (0 leaks) and by the
  53-check integration suite.
- **Note:** MISRA classifies this rule as **Advisory** precisely because
  the trade-off is a matter of engineering judgement.
- **Extent:** 60 functions across the project.

---

## 4. False positives and tool limitations (3 violations)

These are **not** deviations. The tool is wrong, and the evidence is
recorded so a reviewer does not have to re-derive it.

### F-01 — Rule 17.3 (Required): a function shall not be declared implicitly
**3 reports. False positive.**

Cppcheck does not parse the system `<pthread.h>`, so it believes
`pthread_create()` is undeclared. It is declared:
`include/nms_thread.h` includes `<pthread.h>` at line 52, and the file
compiles under

```
gcc -Wall -Wextra -Werror=implicit-function-declaration
```

with no diagnostic. If the declaration were genuinely missing, that
build would fail.

### F-02 — `misra-config`: "Variable 'Device' / 'Alarm' / 'User' is unknown"
**3 reports. Tool limitation, not a MISRA rule.**

The addon could not resolve a typedef name appearing inside `sizeof()`
while reading Cppcheck's dump file:

```c
fread(devices, sizeof(Device), (size_t)deviceCount, fp)
```

`Device`, `Alarm` and `User` are ordinary typedefs in
`include/nms_types.h`, which each of those files includes. GCC compiles
all three lines cleanly.

---

## 5. How to reproduce

```
make cppcheck     # general static analysis        -> 0 findings
make misra        # MISRA C:2012 compliance        -> 0 unjustified
make valgrind     # memory analysis, both suites   -> 0 leaks, 0 errors
make analyze      # all three in sequence
```

Each target exits non-zero on any finding, so it can drop straight into
a CI pipeline.

The suppression list that encodes every decision above lives in
`docs/misra_suppressions.txt`, and each entry carries its justification
inline.

---

## 6. Honest statement of compliance

This project is **not** fully MISRA C:2012 compliant, and could not be:
Rule 21.6 forbids the standard I/O library, and a console application
built on `printf` and `fopen` cannot satisfy that rule and still exist.

What the project *is*:

- **Zero unjustified violations.** Every remaining report is either a
  recorded deviation with a written rationale, or a documented tool
  false positive.
- **All Required rules satisfied** except D-01, D-02 and D-03, each of
  which is recorded with its rationale, its extent, and the control that
  replaces it.
- **333 real violations fixed**, not suppressed.

Claiming "100% MISRA compliant" would be false, and a reviewer who knows
the standard would ask about `printf` within a minute. A documented
deviation record is what real MISRA projects actually ship, and it is a
stronger position than an overclaim.
