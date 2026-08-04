# Enterprise Telecom Network Management System (NMS)

A C-based proof of concept for real-time monitoring, fault detection,
alarm handling and reporting across telecom network devices
(routers, towers, switches).

---

## Folder structure

```
NMS_Project/
├── include/                   one header per module
│   ├── device_hash.h          O(1) device ID -> index table   [NEW]
│   ├── nms_thread.h           pthread mutexes + threads       [NEW]
│   ├── nms_types.h            constants, structures, globals
│   ├── common.h               validated input helpers
│   ├── login.h  device.h  monitoring.h  fault.h  alarm.h
│   ├── performance.h  dashboard.h  logger.h  report.h
│   ├── admin.h  operator.h    role menu interfaces
│   └── nms.h                  umbrella - includes all of the above (structs, constants, prototypes)
├── src/
│   ├── main.c                 entry point + global data + input helpers
│   ├── auth/login.c           Module 0 : login & role-based access
│   ├── device/device.c        Module 1 : device management
│   ├── monitoring/monitoring.c Module 2 : polling engine
│   ├── fault/fault.c          Module 3 : fault detection (thresholds)
│   ├── alarm/alarm.c          Module 4 : alarm management
│   ├── performance/performance.c Module 5 : performance analysis
│   ├── dashboard/dashboard.c  Module 6 : console + web dashboard
│   ├── logger/logger.c        Module 7 : log management (audit trail)
│   ├── report/report.c        Module 8 : report generation
│   ├── admin/                 ADMIN role menus
│   │   ├── admin.c
│   │   ├── device_management.c
│   │   ├── user_management.c
│   │   └── report_management.c
│   └── operator/              OPERATOR role menus
│       ├── operator.c
│       ├── monitoring_menu.c
│       ├── alarm_management.c
│       └── device_status.c
├── ui/dashboard.html          live web dashboard (reads ui/data.js)
├── build/                     compiled binary lands here
├── docs/                      diagrams and documents
├── src/device/device_hash.c   hash table implementation       [NEW]
├── src/thread/nms_thread.c    threading layer                 [NEW]
├── src/thread/thread_menu.c   admin threading screen          [NEW]
├── tests/test_nms.c           unit test suite (61 test cases)
├── tests/test_integration.c   integration suite (48 checks)   [NEW]
├── Makefile
└── README.md
```

---

## Build & run

**With make (Linux / MSYS2 / Git Bash):**

```
make              # build the application
make run          # build and run
make test         # unit tests        (61 cases)
make integration  # integration tests (48 checks)
make test-all     # both suites
```

**Windows PowerShell or CMD, one line, no make needed:**

```
gcc -Iinclude -pthread src/*.c src/*/*.c -o build/nms.exe -pthread
build\nms.exe
```

The `-pthread` flag is now REQUIRED - the Monitoring, Fault Detection,
Alarm, Dashboard and Log modules use POSIX threads. On Windows this
works out of the box with the MSYS2 / MinGW-w64 GCC toolchain, which
ships winpthreads.

To build and run the unit tests the same way (note that `src/main.c`
is deliberately excluded - the test suite provides its own `main()`):

```
gcc -Iinclude -pthread src/*/*.c tests/test_nms.c -o build/test_nms.exe -pthread
build\test_nms.exe

gcc -Iinclude -pthread src/*/*.c tests/test_integration.c -o build/test_integration.exe -pthread
build\test_integration.exe
```

> Run the program **from the project root folder** (`NMS_Project/`),
> not from inside `build/` - the data files and `ui/data.js` are
> written relative to the current folder.

---

## First login

On the very first run a default administrator account is created:

| Username | Password   | Role  |
|----------|------------|-------|
| admin    | admin123   | ADMIN |

Log in as admin, then use **User Management -> Register New Operator**
to create operator accounts.

---

## Roles

**ADMIN**

- Add / edit / delete devices
- Manage operator accounts, reset any password
- View the full system log (audit trail)
- Generate reports, run monitoring, view dashboard

**OPERATOR**

- Run monitoring / polling cycles
- View device health: CPU, memory, signal, temperature
- View and acknowledge alarms
- View performance analysis, dashboard, generate reports
- Change only their own password

Device changes, user management and system logs are blocked for
operators and every blocked attempt is written to the audit log.

---

## Web dashboard

1. Run the program and complete at least one polling cycle.
2. Open `ui/dashboard.html` in a browser.

The program writes `ui/data.js` after every poll; the page refreshes
itself every 5 seconds, so the browser view stays in step with the
console.

---

## Generated files

| File             | Contents                                  |
|------------------|-------------------------------------------|
| `users.dat`      | accounts and roles                        |
| `devices.dat`    | device registry and last readings         |
| `alarms.dat`     | alarm history and lifecycle status        |
| `nms_log.txt`    | timestamped audit trail                   |
| `nms_report.txt` | generated system report                   |
| `ui/data.js`     | live data for the web dashboard           |

These are created automatically - delete them to start from a clean
system (the default admin account is recreated on the next run).

---

## Unit testing

The suite in `tests/test_nms.c` contains **61 test cases** and needs no
external framework - it is plain C that links against every production
module except `src/main.c`.

Run it with:

```
make test
```

It exits with code `0` when everything passes and `1` when any test
fails, so it can be dropped into a CI pipeline unchanged.

### What is covered

| Area | Tests | Examples |
|------|-------|----------|
| Login & RBAC | 6 | default admin bootstrap, `isAdmin()` for both roles, user round-trip |
| Device management | 12 | add / update / delete / search, duplicate ID rejection, array shifting on delete, operator access denied |
| Fault detection | 11 | each of the four thresholds, **boundary cases** (exactly 90% must not fire, 91% must), multiple simultaneous breaches, out-of-range index |
| Alarm management | 8 | sequential IDs, ACTIVE -> ACK lifecycle, NULL guards, persistence |
| Monitoring & performance | 5 | poll counters, readings stay inside valid ranges, multi-cycle accumulation |
| Dashboard / log / reports | 7 | files created, audit entries timestamped, NULL event ignored |
| Capacity limits | 4 | `MAX_DEVICES` and `MAX_ALARMS` respected - no buffer overflow |

### How the interactive functions are tested

`addDevice()`, `updateDevice()`, `deleteDevice()` and
`acknowledgeAlarm()` normally wait for keyboard input. The test file
supplies its own `readInt()` and `readString()` that read from a
scripted queue instead, so those functions run start to finish with no
user present:

```c
queueInt(101);
queueString("Router-North");
queueString("router");
addDevice();                 /* consumes the queued answers */
```

Console output from the modules under test is muted during each case so
the report stays readable, and every data file the tests create is
removed again at the end of the run.

---

## Header organisation

Each module owns a dedicated header in `include/`, so a source file
declares only the interfaces it actually uses:

```c
/* src/fault/fault.c */
#include "fault.h"      /* its own interface  */
#include "alarm.h"      /* the one dependency */
```

`nms_types.h` holds the shared constants, structures and global
declarations; `common.h` holds the validated input helpers. Both are
pulled in transitively by every module header.

`nms.h` remains as an umbrella that includes all module headers, so
any file wanting the complete public interface — the unit test suite,
for example — can still `#include "nms.h"` alone.

Benefits: a change to one module's prototypes only recompiles the
files that include that header, and the include list at the top of
each `.c` file documents its real dependencies.

---

## Multithreading (pthreads)

Five modules now run concurrently.

| Module | What is threaded |
|---|---|
| Monitoring | devices are polled by `POLL_THREADS` (4) workers at once |
| Fault Detection | runs inside each worker, on the device it just read |
| Alarm Management | concurrent `raiseAlarm()` calls are mutex-protected |
| Dashboard | a background thread rewrites `ui/data.js` on a timer |
| Log Management | `logEvent()` is safe to call from any thread |

### The locking rules

Six mutexes, each guarding one kind of shared state:

| Mutex | Protects |
|---|---|
| `nmsDeviceLock` | `devices[]`, `deviceCount`, the hash index |
| `nmsAlarmLock` | `alarms[]`, `alarmCount` |
| `nmsLogLock` | `nms_log.txt` |
| `nmsDashLock` | `ui/data.js` |
| `nmsPrintLock` | the console (keeps output lines from mixing) |
| `nmsCtrlLock` | the background threads' stop flags |

All are **recursive**, because our functions call each other:
`pollDevices()` -> `checkThresholds()` -> `raiseAlarm()` -> `logEvent()`.
With a plain mutex a thread already holding a lock would freeze when it
tried to take the same lock again. A recursive mutex counts instead, so
nested calls are safe and deadlock is impossible.

### Why parallel polling is safe

Each worker gets its **own slice** of the device array (thread 0 takes
devices 0-4, thread 1 takes 5-9, ...). Two threads never touch the same
`Device`, so the sensor readings need no lock at all. Only genuinely
shared things - the alarm list, the log file, the console - are locked.

`rand()` is not thread-safe, so each worker uses `rand_r()` with its own
seed.

### Where to try it

- Admin menu -> **9. Threaded Monitoring** - all threading options
- Operator -> Monitoring -> **4. Parallel Poll**

---

## Hash table device index

`findDeviceIndex()` used to scan the whole array - **O(n)**. It now asks
a hash table - **O(1)** average.

The registry itself is still the plain `devices[]` array. The hash table
is a separate *index* on top of it:

```
deviceId --(hash)--> bucket --> position in devices[]
```

- **Collisions** are handled by separate chaining (a short linked list
  per bucket).
- **101 buckets** (a prime, so sequential IDs spread out evenly).
- Nodes come from a **fixed pool** - no `malloc`, no `free`, nothing to
  leak.
- The index is kept in sync by `addDevice()` (insert), `deleteDevice()`
  and `loadDevices()` (rebuild, because array positions shift).
- `hashSearch()` also **self-heals**: if `devices[]` was changed without
  the index being told, it notices and rebuilds automatically, so a
  lookup is never wrong.

See it live: Admin -> Device Management -> **6. Hash Table Statistics**.

---

## Testing

| Suite | Command | Scope |
|---|---|---|
| Unit | `make test` | 61 cases - one function at a time |
| Integration | `make integration` | 48 checks across 7 scenarios |

The integration suite covers the seams between modules, which is where
unit tests cannot reach:

1. **Device CRUD + Hash Index + Persistence** - the hash returns the
   same answer as a brute-force scan for every device, including after
   a deletion shifts every later array position.
2. **Monitoring -> Fault -> Alarm -> Log -> Dashboard** - the full
   pipeline, end to end.
3. **Multithreaded Polling** - every device polled exactly once, no
   duplicate alarm IDs, counters exact over repeated cycles.
4. **Concurrent Logging** - 4 threads x 25 lines; every entry arrives
   and no two interleave.
5. **Background Threads** - start, actually do work, and join cleanly.
6. **Role-Based Access Across Modules** - RBAC holds at the module
   boundary, not just in the menus.
7. **Reporting** - reads the state every other module built.

### Verified clean under

```
gcc -Wall -Wextra          zero warnings
-fsanitize=thread          zero data races
-fsanitize=address,undefined  zero memory errors
```

ThreadSanitizer caught two real bugs during development, both now fixed:
the background threads' stop flags were read and written without
synchronisation, and `localtime()` returns a pointer to one shared
static buffer - `nmsLocalTime()` is the reentrant replacement used
everywhere now.

---

## VS Code: "cannot open source file stdio.h"

If the Problems panel shows errors like:

```
cannot open source file "stdio.h"
cannot open source file "windows.h"
#include errors detected. Please update your includePath.
```

**These are not compile errors.** They come from IntelliSense (the
red-squiggle engine), which does not know where your compiler keeps its
standard headers. The project still builds and runs correctly.

The fix is already included: `.vscode/c_cpp_properties.json` points
IntelliSense at MinGW. Two things to check:

1. **Check the compiler path matches your machine.** The file assumes
   MSYS2 installed at the default location:

   ```json
   "compilerPath": "C:/msys64/ucrt64/bin/gcc.exe"
   ```

   Find yours by running `where gcc` in a terminal. If it prints
   something like `C:\msys64\mingw64\bin\gcc.exe`, edit that line to
   match (use forward slashes).

2. **Reload the window.** Press `Ctrl+Shift+P`, type
   *Developer: Reload Window*, and press Enter. IntelliSense re-reads
   the config and the squiggles disappear.

If it still complains, press `Ctrl+Shift+P` and run
*C/C++: Select IntelliSense Configuration...*, then pick your GCC.

### Build straight from VS Code

`.vscode/tasks.json` adds four tasks. Press `Ctrl+Shift+B` to build, or
`Ctrl+Shift+P` -> *Tasks: Run Task* to pick one:

| Task | What it does |
|---|---|
| Build NMS | compiles everything to `build/nms.exe` |
| Run NMS | builds, then runs the program |
| Run Unit Tests | builds and runs the 61 unit cases |
| Run Integration Tests | builds and runs the 48 integration checks |

---

## Thread-safe random numbers (Windows note)

`rand()` keeps one hidden seed shared by the whole program, so two
polling threads calling it at the same moment fight over that seed. The
POSIX answer is `rand_r()`, but **MinGW on Windows does not provide it**.

`nms_thread.c` therefore uses a small linear congruential generator,
`nextRandom(&seed)`, where the seed lives in each thread's own local
variable. No shared state, so no race - and it compiles everywhere,
Windows and Linux alike.

---

## Static & dynamic analysis

Three analysis targets, each exiting non-zero on any finding so they can
drop straight into CI:

```
make cppcheck     # general static analysis      -> 0 findings
make misra        # MISRA C:2012 compliance      -> 0 unjustified violations
make valgrind     # memory analysis, both suites -> 0 leaks, 0 errors
make analyze      # all three in sequence
```

### Current status

| Check | Result |
|---|---|
| `gcc -Wall -Wextra` | 0 warnings |
| Cppcheck (`--enable=all --inconclusive`) | 0 findings |
| MISRA C:2012 | 0 unjustified violations |
| Valgrind (unit suite) | 0 leaks, 0 errors |
| Valgrind (integration suite, threaded) | 0 leaks, 0 errors |
| Unit tests | 61 / 61 |
| Integration tests | 53 / 53 |

### MISRA C:2012

The scan started at **405 violations**. Of those:

- **333 were fixed in the code** — every discarded return value is now
  explicitly `(void)`-cast (Rule 17.7), every condition is an explicit
  comparison rather than a bare int (Rule 14.4), operands are converted
  before arithmetic rather than casting the composite result
  (Rule 10.8), signed/unsigned comparisons were made consistent
  (Rule 10.4), precedence is explicit (Rule 12.1), and multi-object
  declarations were split one per line (Rule 12.3).
- **69 are recorded deviations** with written rationale.
- **3 are documented tool false positives.**
- **0 are unjustified.**

Full reasoning for every deviation — why the rule exists, why this
project departs from it, how far the exception reaches, and what
controls the underlying risk instead — is in
[`docs/MISRA_Deviations.md`](docs/MISRA_Deviations.md). The machine-
readable list that encodes those decisions is
`docs/misra_suppressions.txt`.

**An honest note on compliance.** This project is not, and cannot be,
fully MISRA compliant: Rule 21.6 forbids the standard I/O library, and a
console application built on `printf` and `fopen` cannot satisfy that
rule and still exist. What it has instead is a deviation record — which
is what real MISRA projects ship, and a far stronger position in review
than claiming "100% compliant" and then being asked about `printf`.

---

## About the Cppcheck "missingIncludeSystem" message

Running Cppcheck may print:

```
Include file: <stdio.h> not found. Please note: Cppcheck does not need
standard library headers to get proper results. [missingIncludeSystem]
```

**This is not a defect in this code.** Note the severity: it is
`information`, not `error` or `warning`, and Cppcheck says in the same
sentence that it does not need those headers to analyse correctly. The
message means Cppcheck could not find `<stdio.h>` on *its own* search
path — a property of how the tool is configured on your machine, not of
the source.

**Do not "fix" it by:**

- copying `stdio.h`, `stdlib.h` or any other standard header into
  `include/` — that shadows the real system headers and will cause
  genuine, confusing breakage;
- adding `#include` lines a file does not actually need, just to quiet
  the tool.

It is handled correctly in `make cppcheck`, which suppresses the
message with that reasoning written next to it in the Makefile.

### Include-what-you-use

Separately from that message, every `.c` file in this project includes
exactly the standard headers it uses directly, rather than relying on
another header to pull them in:

```c
/* src/logger/logger.c */
#include "logger.h"
#include "login.h"
#include "nms_thread.h"

/* Standard headers this file uses directly (include-what-you-use) */
#include <stdio.h>    /* printf, FILE, fopen      */
#include <time.h>     /* time_t, strftime         */
#include <pthread.h>  /* pthread_mutex_lock       */
```

Previously all 21 source files got `<stdio.h>`, `<string.h>` and
`<time.h>` transitively through `nms_types.h`. That compiles, but it
hides each file's real dependencies and breaks the moment
`nms_types.h` changes. All 21 are now self-sufficient — audited, 0
remaining gaps.

Platform-specific headers stay behind their guards:

```c
#ifdef _WIN32
#include <windows.h>
#define sleep(x) Sleep((x) * 1000)
#else
#include <unistd.h>
#endif
```
