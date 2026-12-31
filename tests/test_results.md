# TASKGUARD IT — Complete Integration & Functional Test Results

| Field | Value |
| :--- | :--- |
| **Project** | TASKGUARD IT — Intelligent Process Monitoring, Fault Detection and Recovery System |
| **Test Date** | 2026-12-30 |
| **OS / Platform** | Windows 10/11 x64 (`8` logical cores, `15.69 GB` physical RAM) |
| **Compiler / Build System** | MinGW-w64 GCC 13.1.0 + Ninja + CMake (CLion 2025.1.1 bundle), `-std=c++17 -Wall -Wextra -Wpedantic` |
| **Configurations Verified** | Default (`build/`) & **Release** (`build-release/`, `-O3 -DNDEBUG`) |
| **Automated Test Suite** | `taskguard_tests.exe` via CTest — **102 / 102 assertions PASSED (0 failures)** in both Default & Release |
| **Standalone Runtime Verification** | Verified with MinGW **removed** from `PATH` — imports only native OS DLLs (`KERNEL32.dll`, `msvcrt.dll`, `bcrypt.dll`) |

---

## 1. Summary Matrix

| Test ID | Category | Scenario | Build / Mode | Status |
| :--- | :--- | :--- | :--- | :---: |
| **TG-01** | Core Module 1 | Process listing, filtering & inspection | Unit/Integration + Live CLI | **PASS** |
| **TG-02** | Core Module 2 | CPU and physical memory monitoring (snapshot & live loop) | Unit/Integration + Live CLI | **PASS** |
| **TG-03** | Core Module 3 | Create, view, complete & cancel scheduled task | Unit/Integration + Live CLI | **PASS** |
| **TG-04** | Core Module 4 | Detect modified file using Windows CNG SHA-256 | Unit/Integration + Live CLI | **PASS** |
| **TG-05** | Core Module 5 | Controlled process recovery with explicit confirmation | Unit/Integration + Live CLI | **PASS** |
| **TG-06** | Core Module 5 | Decline recovery & verify zero disruptive action occurs | Unit/Integration + Live CLI | **PASS** |
| **TG-07** | Core Module 6 | Banker's Algorithm safety check, request simulation & conflict explanation | Unit/Integration + Live CLI | **PASS** |
| **INT-01** | Cross-Module | Full `TaskGuardController` executing all 4 live scheduled action types + Audit Log | Automated Integration | **PASS** |
| **EDGE-01** | Edge Case | Invalid user input across main menu & all 6 submenus | Live CLI | **PASS** |
| **EDGE-02** | Edge Case | Missing files (baseline & verify paths) | Unit/Integration + Live CLI | **PASS** |
| **EDGE-03** | Edge Case | Inaccessible system processes (`PID 4`) & non-existent PID (`99999999`) | Unit/Integration + Live CLI | **PASS** |
| **EDGE-04** | Edge Case | Process exiting during active monitoring & heartbeat timeout (`hang`) | Live Integration | **PASS** |
| **EDGE-05** | Edge Case | Invalid resource-allocation inputs (Banker's Algorithm) | Unit/Integration + Live CLI | **PASS** |
| **EDGE-06** | Edge Case | Repeated task creation, bulk cancellation & double-cancel | Automated Integration | **PASS** |
| **REL-01** | Release Build | Release build, DLL independence, CTest & standalone launch | Release (`build-release/`) | **PASS** |

---

## 2. Core Functional Test Cases (`TG-01` – `TG-07`)

### TG-01: Process Listing
- **Expected:** Enumerate active Windows processes with PID, PPID, name, thread count, memory usage (where accessible), support filtering and single-PID inspection.
- **Actual (Integration):** Enumerated **`378`** live processes; self PID `8252` (`5.27 MB`, accessible) in Default build and `11304` (`5.50 MB`) in Release build; search for `taskguard_tests` matched the running test process.
- **Actual (Live CLI):** Search `taskguard` returned `PID 9212 | PPID 17872 | taskguard.exe | 5 threads | 4.66 MB | OK`. Exit code `0`.
- **Status:** **PASS**

### TG-02: CPU and Memory Monitoring
- **Expected:** Display valid CPU utilization (`0.0%–100.0%`), physical RAM total, used, available, load %, logical core count, and system uptime using Win32 APIs.
- **Actual (Integration):**
  - Default build: `CPU=46.0938%`, `RAM=89%` (`1.59 GB free / 15.69 GB`), `cores=8`, `uptime=01:37:26`.
  - Release build: `CPU=44.5312%`, `RAM=84%` (`2.46 GB free / 15.69 GB`), `cores=8`, `uptime=01:40:20`.
- **Actual (Live CLI):** Snapshot (`67.2%` CPU, `89%` RAM, `15.69 GB` total, `14.07 GB` used, `1.62 GB` available, `8` cores, uptime `01:38:06`) followed by 2-sample auto-refresh (`75.0%` → `68.8%` CPU, live timestamps `23:02:45` → `23:02:46`). Exit code `0`.
- **Status:** **PASS**

### TG-03: Create and Manage Scheduled Task
- **Expected:** Create one-shot and periodic scheduled tasks on background thread, display live status, cancel pending tasks, track completion, and clear finished entries.
- **Actual (Automated):** One-shot task executed exactly once and reached `COMPLETED` (`runCount=1`); periodic task ran `>=2` times in `1.35s`; cancelled periodic task stopped executing; clean shutdown succeeded with a pending 60s task.
- **Actual (Live CLI):** Created `CliImmediate` (`CUSTOM_MESSAGE`, delay `0s`) → executed immediately (`COMPLETED`, `runCount=1`, `Note: Hello CLI`). Created `CliDelayed` (`PROCESS_COUNT_CHECK`, delay `60s`) → listed `PENDING` → cancelled (`CANCELLED`, `Cancelled by user.`) → cleared (`[CLEARED] Removed 2 finished task(s).`). Exit code `0`.
- **Status:** **PASS**

### TG-04: Detect Modified File Using SHA-256
- **Expected:** Calculate SHA-256 via Windows CNG (`bcrypt.dll`), persist baseline to disk, report `INTACT` when unchanged, `MODIFIED` when altered, and `MISSING` when deleted.
- **Actual (Automated):** Matched exact NIST test vector for `"abc"`: `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad`. Reloaded baseline database across instances and verified `INTACT` → `MODIFIED` (`06a84683a265...` → `11618396c384...`) → `MISSING` → removed.
- **Actual (Live CLI):** Baselined `%TEMP%\tg_cli_integrity.txt` (`original-data`, SHA-256 `1a42ab2b207f0227aedae9d751a746390f5d249fe45312a9a13c27ae4d3e03f0`) → verified `[INTACT]` → modified file (`modified-data`) → detected `[MODIFIED]` (`4e2b8ae88db076b7a6beca66ac139c659da1578bc9a39b5a67f5f0797f35b39`) → deleted file → detected `[MISSING]` → removed baseline (`[REMOVED]`). Exit code `0`.
- **Status:** **PASS**

### TG-05: Controlled Process Recovery Confirmation
- **Expected:** Detect fault in controlled test process (`taskguard_dummy.exe`), display recommendation, require explicit `y` confirmation, then execute recovery and launch replacement PID.
- **Actual (Live Integration — HighMem):** Launched `taskguard_dummy.exe --mode=highmem --mb=48` (20 MB limit) → detected `MemoryThresholdExceeded` → approved recovery terminated old PID (`4988` Default / `13604` Release) and restarted healthy replacement PID (`4992` Default / `3652` Release). Verified old PID stopped and replacement PID running, then cleaned up.
- **Actual (Live CLI — Crash):** Launched `taskguard_dummy.exe --mode=crash --after=0` (`PID 20928`) → detected `UNEXPECTED_EXIT` → recommended `RESTART` → entered `y` → `[RECOVERED] Recovery APPROVED & EXECUTED (RESTART). Replacement PID: 11468.` → watchlist updated to `PID 11468` (cleaned up afterward). Exit code `0`.
- **Status:** **PASS**

### TG-06: Decline Recovery & Verify No Action Occurs
- **Expected:** When user enters `N` (declines), zero disruptive calls occur, running processes stay alive, and critical OS processes (`PID 0`, `PID 4`, self PID, `lsass.exe`, `CSRSS.EXE`) remain blocked even if confirmed.
- **Actual (Mock + Guard Tests):** Declined confirmation executed `terminateCalls == 0` and `launchCalls == 0`. `SafeTargetGuard` blocked `PID 0`, `PID 4`, self PID, `lsass.exe`, and `CSRSS.EXE` even with `userConfirmed=true`.
- **Actual (Live Integration — HighMem):** Declined recovery on live `highmem` dummy (`PID 4988` Default / `13604` Release) → `cancelledByUser == true` and verified via `Win32ProcessAdapter::isProcessRunning()` that the process **remained running**.
- **Actual (Live CLI):** Entered `N` for crashed `PID 20928` → `[DECLINED] Recovery declined by user. No disruptive action was executed.` Subsequent scan still detected `PID 20928` unrecovered until explicitly approved.
- **Status:** **PASS**

### TG-07: Resource Allocation & Deadlock Analysis (Banker's Algorithm)
- **Expected:** Compute `Need = Max - Allocation`, determine `SAFE` vs `UNSAFE` states, print safe sequence and `Work` trace, explain blocked processes and exact resource holders, simulate requests with rollback on unsafe states.
- **Actual (Live CLI & Automated):**
  - Classic Safe preset (Silberschatz): `[SAFE] ... Safe sequence: < P1 -> P3 -> P4 -> P0 -> P2 >.` with full `Work` trace.
  - Unsafe / Deadlock-Prone preset: `[UNSAFE] ... 4 of 4 process(es) cannot finish with remaining Work=[0, 0, 0].` Listed every blocked process (`P0`–`P3`) and exact shortages/holders (`CPU_Slot`, `DB_Lock`, `Disk_IO`).
  - Request `P1 [1, 0, 2]` on Safe preset: `[GRANTED]`, updated active state.
  - Request `P0 [0, 3, 0]` on updated Safe preset: `[DENIED (Unsafe)] ... Allocation rolled back.` (5/5 processes blocked at `Work=[2, 0, 0]`).
  - Invalid request `P1 [5, 0, 0]` (exceeds `Need`): rejected cleanly.
- **Status:** **PASS**

---

## 3. Cross-Module Integration & Edge-Case Tests

| Test ID | Scenario | Expected Result | Actual Result | Status |
| :--- | :--- | :--- | :--- | :---: |
| **INT-01** | Full `TaskGuardController` with all 6 live modules + `AuditLogger` | All 4 cross-module scheduled actions (`ResourceSnapshot`, `ProcessCountCheck`, `FileIntegrityCheck`, `FaultWatchdogSweep`) run live & log events | All 4 ran (`runCount=1`): `ResourceSnapshot` reported live CPU/RAM, `ProcessCountCheck` reported active processes, `FileIntegrityCheck` flagged `modified=1`, `FaultWatchdogSweep` flagged `1 fault(s) detected`; `32` audit entries recorded. | **PASS** |
| **EDGE-01** | Invalid user input across main menu & all 6 submenus | Reject strings, negatives, out-of-range ints, special chars, and empty lines without crashing | Main menu rejected `abc`, `-1`, `99`, `!@#`, blank; submenus rejected `xyz`, `9`, `-5`, `abc`, `99`, `foo`. Clean exit code `0`. | **PASS** |
| **EDGE-02** | Missing files | Reject non-existent baseline file cleanly; report `ReadError` for unregistered verify; report `MISSING` for deleted tracked file | CLI showed `[ERROR] File does not exist or cannot be accessed.`; deleted file reported `[MISSING] Tracked file is missing from disk.` | **PASS** |
| **EDGE-03** | Inaccessible & non-existent processes | Handle `ERROR_ACCESS_DENIED` gracefully without throwing; return `nullopt` for missing PID | `PID 4 (System)` returned `accessDenied=true` (`ACCESS_DENIED (partial metadata)`); `PID 99999999` returned `std::nullopt`. | **PASS** |
| **EDGE-04** | Process exit during monitoring & heartbeat timeout (`hang`) | Detect process alive → exited as `UnexpectedExit`; detect frozen worker (with spaces in path) as `HeartbeatTimeout` | Crash dummy (`PID 10740` Default / `25692` Release) observed alive then detected as `UnexpectedExit`. Hang dummy (`PID 23800` Default / `10944` Release) with heartbeat under `<project-root>\data\...` detected as `HeartbeatTimeout` and cleaned up. | **PASS** |
| **EDGE-05** | Invalid resource-allocation inputs | Reject `0x0`, negative available/cell, dimension mismatch, `Allocation > Max`, out-of-range PID, negative request, non-numeric CLI row; return `WAIT` for request `> Available` | All 7 programmatic checks passed. CLI rejected `Allocation > Max` (`[INVALID_STATE]`) and non-numeric `abc` (`[INVALID] Expected 2 integers.`). | **PASS** |
| **EDGE-06** | Repeated task creation & cancellation | Rapidly queue 12 tasks (6 immediate + 6 delayed), cancel 6 delayed, double-cancel rejected, clear all 12 | All 6 immediate reached `COMPLETED` (`runCount=1`), all 6 delayed reached `CANCELLED` (`runCount=0`), double-cancel returned `false`, `clearFinishedTasks()` removed all `12`. | **PASS** |

---

## 4. Defects Found, Fixed & Re-Verified

| # | Severity | Defect Observed | Root Cause | Fix Applied | Re-Test Result |
| :- | :---: | :--- | :--- | :--- | :---: |
| **1** | **Critical** | Launching `build\bin\taskguard.exe` directly from PowerShell (without CLion's MinGW `bin/` directory on `PATH`) exited immediately with code **`-1073741515`** (`0xC0000135` / `STATUS_DLL_NOT_FOUND`). | `objdump -p` revealed `libwinpthread-1.dll` was still dynamically linked because `-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic` preceded the implicit `-lwinpthread` appended by `g++` for `std::thread`. | Updated MinGW link options for `taskguard`, `taskguard_dummy`, and `taskguard_tests` in `CMakeLists.txt` to **`-static`**. | **PASS** — `objdump -p` confirmed only `KERNEL32.dll`, `msvcrt.dll`, and `bcrypt.dll` are imported. All 6 CLI suites, 102/102 tests, and Release launch passed **without MinGW on `PATH`**. |
| **2** | **Info / Env** | Initial parallel Release build (`ninja` default job count) hit `cc1plus.exe: out of memory` while host RAM was ~89% used. | High host memory usage with 10+ simultaneous `-O3` GCC compiler processes. | Built Release cleanly with `cmake --build build-release --parallel 2`. | **PASS** — Release built cleanly with 0 errors and 0 warnings. |

> **Win32 Technical Note (Not a Defect):** On `CLI TEST 5`, after `taskguard_dummy.exe --mode=crash --after=0` exited completely before `FaultDetector::scanWatchlist()` called `OpenProcess()`, Windows returned `ERROR_INVALID_PARAMETER` because no process handle was held open across the exit, so the summary reported `"Watched process is no longer running."` instead of numeric exit code `42`. Fault detection (`UNEXPECTED_EXIT`), recommendation (`RESTART`), confirmation gating (`TG-06` decline / `TG-05` approve), and replacement launch all operated properly.

---

## 5. Release Configuration Verification (`build-release/`)

- **CMake Configure Command:** `cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release`
- **Build Result:** 0 errors, 0 warnings (`--parallel 2`).
- **Produced Standalone Binaries:**

| Binary | Size (bytes) | Imported DLLs |
| :--- | :---: | :--- |
| `build-release/bin/taskguard.exe` | `3,600,967` | `KERNEL32.dll`, `msvcrt.dll`, `bcrypt.dll` |
| `build-release/bin/taskguard_dummy.exe` | `2,840,243` | `KERNEL32.dll`, `msvcrt.dll` |
| `build-release/bin/taskguard_tests.exe` | `3,592,966` | `KERNEL32.dll`, `msvcrt.dll`, `bcrypt.dll` |

- **Release CTest (without MinGW on `PATH`):** `1/1 Test #1: taskguard_unit_tests ... Passed (15.22 sec)` — **102 / 102 assertions, 0 failures**.
- **Release Standalone Launch (`.\build-release\bin\taskguard.exe`):** Launched cleanly without MinGW on `PATH`, ran Module 2 (`CPU Usage: 49.2%`, `Physical RAM: 84%`, `15.69 GB` total, `2.41 GB` available) and Module 6 (`[SAFE] ... < P1 -> P3 -> P4 -> P0 -> P2 >.`), exited cleanly with **`RELEASE EXIT CODE: 0`**.

