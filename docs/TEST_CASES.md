# TASKGUARD IT — Test Cases & Verification Record

| Field | Value |
| :--- | :--- |
| **Project** | TASKGUARD IT — Intelligent Process Monitoring, Fault Detection and Recovery System |
| **Toolchain Verified** | MinGW-w64 GCC 13.1.0 + Ninja + CMake (CLion 2025.1.1 bundle) on Windows |
| **Build Warnings / Errors** | 0 errors, 0 warnings (`-std=c++17 -Wall -Wextra -Wpedantic`) |
| **Automated Test Suite** | `ctest --test-dir build --output-on-failure` → **100% Passed (102 / 102 assertions, 0 failures)** — see [tests/test_results.md](../tests/test_results.md) |
| **Executables Produced** | `build/bin/taskguard.exe`, `build/bin/taskguard_dummy.exe`, `build/bin/taskguard_tests.exe` |

---

## Proposal Test-Case Results (`TG-01` – `TG-07`)

| Test ID | Scenario | Input / Action | Expected Result | Actual Result | Status |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **TG-01** | Process listing | Open Module 1, refresh & list, search `taskguard`, inspect PID `4` (`System`) | Available process details displayed; restricted processes handled gracefully | Listed `taskguard.exe` (`PID 22344`, `3` threads, `4.42 MB`, `OK`). Inspected PID `4` (`System`, `245` threads) cleanly showing `ACCESS_DENIED (partial metadata)`. | **Pass** |
| **TG-02** | Resource display | Open Module 2, take CPU & RAM snapshot | Live CPU %, physical RAM total/used/available/load %, cores, uptime displayed | Snapshot reported `CPU Usage: 94.5%`, `Physical RAM: 88%`, `Total: 15.69 GB`, `Used: 13.88 GB`, `Available: 1.81 GB`, `8` logical cores, uptime `01:25:23`. | **Pass** |
| **TG-03** | Task scheduling | Schedule one-shot & periodic tasks, view status, cancel periodic task, clear finished, shutdown with future pending task | Tasks queued, executed on background thread, tracked (`COMPLETED`/`CANCELLED`), clean shutdown | CLI showed `CheckDemo` queued & transitioned to `RUNNING`. Automated tests verified one-shot `COMPLETED` (`runCount=1`), periodic execution (`>=2` ticks in 1.35s), cancellation preventing further runs, `clearFinishedTasks()`, and clean `stop()`. | **Pass** |
| **TG-04** | File integrity | Hash NIST `"abc"` vector via CNG SHA-256; register baseline, reload DB, tamper file, delete file; CLI baseline/verify/remove `CMakeLists.txt` | Exact SHA-256 hash, persisted baseline, detects `INTACT`, `MODIFIED`, `MISSING` | `Win32CryptoAdapter` matched exact NIST vector `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad`. Automated tests confirmed DB reload, `INTACT`, `MODIFIED`, `MISSING`, removal. CLI verified `CMakeLists.txt` (`INTACT`) and removed baseline cleanly. | **Pass** |
| **TG-05** | Recovery confirmation | Trigger fault in `taskguard_dummy.exe` (`--mode=crash --after=0`) and approve recovery (`userConfirmed=true`) | Fault detected with recommendation; approved recovery executes & restarts replacement process | Live `taskguard_dummy.exe` crashed, `FaultDetector` emitted `UNEXPECTED_EXIT` report, `RecoveryManager` executed approved restart and returned valid new PID (cleanly terminated afterward). | **Pass** |
| **TG-06** | Recovery declined & safety guard | Decline recovery (`userConfirmed=false`); also attempt approved recovery on critical OS process (`lsass.exe`, PID `0`, PID `4`, self PID) | Declined recovery runs zero terminate/launch calls; critical OS & self PID blocked even if confirmed | Mock provider verified `terminateCalls == 0` and `launchCalls == 0` when declined. `SafeTargetGuard` blocked PID `0`, PID `4`, self PID, `lsass.exe`, and `CSRSS.EXE` (case-insensitive) even with `userConfirmed=true`. | **Pass** |
| **TG-07** | Resource analysis (Banker's Algorithm) | Run Safe preset, Unsafe preset, granted request `P1 (1,0,2)`, unsafe request `P0 (0,3,0)`, invalid request `P1 (5,0,0)`, invalid matrix (`Allocation > Max`) | Safe preset prints sequence; unsafe preset explains conflicts & holders; unsafe request rolled back | CLI printed safe sequence `< P1 -> P3 -> P4 -> P0 -> P2 >` with full `Work` trace. Unsafe preset identified all `4/4` blocked processes and exact resource holders (`CPU_Slot`, `DB_Lock`, `Disk_IO`). Unit tests confirmed grant, rollback on unsafe request, and invalid input rejection. | **Pass** |

---

## Automated Unit Test Suite (`taskguard_tests.exe`)

| Test Group | File | Checks Covered | Result |
| :--- | :--- | :--- | :---: |
| `TaskScheduler (TG-03)` | `tests/test_scheduler.cpp` | One-shot completion, periodic ticking, cancellation, clear finished, clean shutdown with pending future task | Pass |
| `Win32CryptoAdapter + FileIntegrityMonitor (TG-04)` | `tests/test_integrity.cpp` | NIST SHA-256 `"abc"` vector, baseline registration, `INTACT`, disk reload, `MODIFIED`, `MISSING`, baseline removal | Pass |
| `SafeTargetGuard + RecoveryManager (TG-05/TG-06)` | `tests/test_recovery_guard.cpp` | PID 0/4/self/`lsass.exe`/`CSRSS.EXE` blocking, declined zero-call gate, approved mock recovery, live `taskguard_dummy.exe` crash & restart | Pass |
| `DeadlockAnalyzer (TG-07)` | `tests/test_deadlock.cpp` | Silberschatz safe sequence, safe request grant, unsafe request denial & rollback, invalid request, deadlock conflict attribution, `Allocation > Max` rejection | Pass |
| `Integration & Edge Cases (INT-01, EDGE-02..06)` | `tests/test_integration.cpp` | Live `TG-01`–`TG-07` OS checks, 12-task rapid create/cancel stress test, missing file, `PID 4` `ACCESS_DENIED`, mid-run crash, live highmem decline/approve, hang heartbeat timeout, full controller cross-module tasks | Pass |
| **Total** | **`tests/test_main.cpp`** | **102 assertions** | **102 / 102 Passed (0 Failures)** |

---

## Notes on Input & Safety Verification

- Verified malformed main-menu input (`abc`, `9`) is rejected cleanly without crashing or looping infinitely.
- Verified UTF-8 BOM stripping in `ConsoleUI::promptLine()` for clean PowerShell piped input handling.
- Verified zero lingering `taskguard_dummy.exe` processes remain after test execution.

