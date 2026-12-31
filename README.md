# TASKGUARD IT

**Intelligent Process Monitoring, Fault Detection and Recovery System**
*MONITOR • MANAGE • RECOVER*

TASKGUARD IT is a modular, zero-dependency **C++17** native **Windows 10/11** console application built with **CMake**, **Win32 APIs**, and **Windows CNG (`bcrypt.dll`)** for the **Operating Systems Lab (B) / SCIT** course. It brings together real-time process monitoring, CPU/RAM telemetry, in-application task scheduling, SHA-256 file integrity verification, confirmation-gated fault detection and recovery, and Banker's Algorithm deadlock analysis in a single executable codebase.

> **Documentation:** [Architecture Specification](docs/ARCHITECTURE.md) · [Integration & Functional Test Results](tests/test_results.md) · [Proposal Test Matrix](docs/TEST_CASES.md) · [License](LICENSE)

---

## Team Members

**Course:** Operating Systems Lab (B) / SCIT
**Supervisor:** Sir Nauman Abdul Rauf

| # | Name | Student ID |
| :- | :--- | :--- |
| 1 | Mehboob Ahmad Sadiq | `F2024-0614` |
| 2 | Asaad Sidiqqui | `F2024-0939` |
| 3 | Hadiya Farrukh | `F2024-0423` |
| 4 | Momin Ali | `F2024-0944` |

---

## Problem Statement

Operating-system tasks such as inspecting running processes, tracking CPU and physical memory load, scheduling recurring checks, verifying file integrity, responding safely to failing processes, and analyzing resource deadlocks are typically scattered across separate tools—or buried inside heavy enterprise agents unsuitable for lightweight diagnostics and academic demonstration. Users need a **single, safe, modular, transparent Windows application** that interacts directly with supported OS APIs, prevents accidental termination of critical system processes, and explains detected faults and resource conflicts clearly.

---

## Project Objectives

1. **Process Visibility:** Enumerate live Windows processes with PID, PPID, name, thread count, memory usage, sorting, filtering, and single-PID inspection while handling restricted permissions gracefully.
2. **Resource Telemetry:** Measure system-wide CPU utilization (accurate `GetSystemTimes` delta calculation) and physical memory usage (total, used, available, load %) alongside logical core count and uptime.
3. **Reliable In-Application Scheduling:** Run one-shot and periodic diagnostic tasks inside a thread-safe C++17 background scheduler with cancellation and completion tracking.
4. **Cryptographic File Integrity:** Compute streaming SHA-256 digests using native Windows CNG (`bcrypt.dll`), persist baselines locally, and detect `INTACT`, `MODIFIED`, `MISSING`, or `READ_ERROR` states.
5. **Safe Fault Detection & Recovery:** Monitor selected processes (including a controlled standalone test worker `taskguard_dummy.exe`), recommend recovery actions, enforce a critical-process denylist (`SafeTargetGuard`), and **require explicit user confirmation (`[y/N]`)** before any disruptive action.
6. **Deadlock & Resource Analysis:** Implement Banker's Algorithm safety checks, resource-request simulation with rollback on unsafe states, and plain-English conflict explanations identifying blocked processes and resource holders.
7. **Clean Software Engineering:** Separate Presentation, Controller, Core Modules, and Win32 Platform layers with zero unnecessary third-party dependencies, CMake builds, and automated CTest verification.

---

## Technology Stack

| Component | Technology |
| :--- | :--- |
| **Language** | C++17 (`CMAKE_CXX_STANDARD 17`, extensions disabled) |
| **Target OS** | Native Windows 10 / 11 (x64) |
| **System APIs** | Win32 API (`kernel32`, `psapi`, Toolhelp32) & Windows CNG (`bcrypt.dll` SHA-256) |
| **Build System** | CMake 3.20+ (Ninja generator recommended) |
| **Compilers** | MinGW-w64 GCC 13.1.0 (verified) · MSVC / Visual Studio 2022 flags configured |
| **IDE** | JetBrains CLion 2025.1 |
| **Testing** | Zero-dependency CTest suite (`taskguard_tests.exe`, 102 assertions) |
| **Version Control** | Git & GitHub |
| **External Libraries** | **None** (C++17 STL + native Windows OS libraries only) |

---

## System Architecture

TASKGUARD IT enforces a strict **4-layer directed acyclic architecture**:

- **Presentation Layer** (`include/presentation/`, `src/presentation/`): `ConsoleUI`, `TableFormatter` — interactive menus, validated `std::getline` input parsing, ANSI/VT color formatting, and mandatory `[y/N]` confirmation prompts.
- **Application Controller Layer** (`include/controller/`, `src/controller/`): `TaskGuardController` — central facade coordinating all 6 modules, scheduled callbacks, confirmation gates, and audit logging.
- **Core Modules Layer** (`include/modules/`, `src/modules/`): Pure C++17 domain logic (`ProcessMonitor`, `ResourceMonitor`, `TaskScheduler`, `FileIntegrityMonitor`, `FaultDetector`, `RecoveryManager`, `DeadlockAnalyzer`) with **zero `<windows.h>` includes**.
- **Windows System Interaction Layer** (`include/platform/`, `src/platform/`): Abstract interfaces (`ISystemProcessProvider`, `ISystemResourceProvider`, `ICryptoProvider`), RAII handle wrappers (`Win32Handle.h`), and concrete Win32/CNG adapters (`Win32ProcessAdapter`, `Win32ResourceAdapter`, `Win32CryptoAdapter`).
- **Common Infrastructure** (`include/common/`, `src/common/`): `Models.h`, `StringUtils`, `AuditLogger`, `SafeTargetGuard`.
- **Controlled Test Harness** (`tools/dummy_worker/main.cpp`): `taskguard_dummy.exe` (`--mode=normal|crash|hang|highmem`).

```mermaid
flowchart TD
    User["User (Operator / Evaluator)"]
    UI["Presentation Layer (ConsoleUI & TableFormatter)"]
    CTRL["Application Controller (TaskGuardController)"]
    CM["Core Modules (Process, Resource, Scheduler, Integrity, Fault/Recovery, Deadlock)"]
    INF["Common Infrastructure (Models, AuditLogger, SafeTargetGuard, StringUtils)"]
    WL["Windows System Interaction Layer (Win32Process, Win32Resource, Win32Crypto, RAII)"]
    OS["Windows 10/11 APIs (Toolhelp32, PSAPI, CNG bcrypt) & taskguard_dummy.exe"]

    User --> UI
    UI --> CTRL
    CTRL --> CM
    CTRL --> INF
    CM --> INF
    CM --> WL
    WL --> OS
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the complete architecture diagram, module sequence diagrams, folder tree, class responsibilities, Win32 API table, dependency matrix, and risk mitigations.

---

## Six Implemented Modules

| # | Module | Key Capabilities | Verification ID |
| :- | :--- | :--- | :---: |
| **1** | **Process Monitoring** | Live process enumeration (PID, PPID, name, threads, working-set memory, access status); sort by Memory / PID / Name; case-insensitive name or PID search; detailed single-PID inspection (full path, kernel/user time, exit state). | `TG-01` |
| **2** | **CPU & Memory Resource Monitoring** | Two-sample `GetSystemTimes` delta CPU % (subtracting idle from kernel time); physical RAM total/used/available/load % (`GlobalMemoryStatusEx`); logical core count; monotonic uptime; single snapshot and configurable live auto-refresh loop. | `TG-02` |
| **3** | **In-Application Task Scheduling** | Background `std::thread` scheduler using `std::mutex` + `std::condition_variable::wait_until`; one-shot or periodic tasks bound to real actions (*Resource Snapshot*, *Process Count Check*, *File Integrity Check*, *Fault Watchdog Sweep*, *Custom Notification*); cancel pending/periodic tasks; completion tracking; clear finished tasks. | `TG-03` |
| **4** | **SHA-256 File Integrity Monitoring** | Native Windows CNG (`bcrypt.dll`) streaming 64 KB SHA-256 hashing; persists baseline digests & metadata to `data/integrity_baselines.db`; verifies single file or all baselines; reports `INTACT`, `MODIFIED`, `MISSING`, or `READ_ERROR`; supports confirmed baseline removal. | `TG-04` |
| **5** | **Fault Detection & Controlled Recovery** | Watchlist for selected PIDs and managed `taskguard_dummy.exe` workers; detects `UNEXPECTED_EXIT`, `MEMORY_THRESHOLD`, and `HEARTBEAT_TIMEOUT`; generates severity and recovery recommendations; blocks critical OS processes & self-PID via `SafeTargetGuard`; requires explicit `[y/N]` user confirmation (default `N`) before any termination or restart. | `TG-05` / `TG-06` |
| **6** | **Deadlock & Resource Management** | Full **Banker's Algorithm**: validates dimensions/non-negativity/`Allocation <= Max`, computes `Need = Max - Allocation`, outputs safe sequence and `Work` execution trace, detects `UNSAFE` states with per-process resource shortage & holder attribution, simulates resource requests with automatic rollback when unsafe, provides built-in Safe/Unsafe presets and custom matrix input. | `TG-07` |

**Additional Built-in Utilities:**
- **Audit Log Viewer (Main Menu `[7]`):** Displays recent timestamped operational events persisted to `data/taskguard.log` (task executions, integrity alerts, fault detections, approved/declined/blocked recoveries, Banker's analyses).
- **Controlled Dummy Worker (`taskguard_dummy.exe`):** Standalone test process supporting `--mode=normal|crash|hang|highmem`, `--after=<sec>`, `--mb=<size>`, and `--heartbeat=<file>` for safe live recovery demonstrations.

---

## Features and Limitations

### Key Features
- Zero third-party dependencies; standalone statically linked MinGW-w64 binaries import only native Windows OS DLLs (`KERNEL32.dll`, `msvcrt.dll`, `bcrypt.dll`).
- Strict RAII wrappers (`UniqueHandle`, `UniqueBCryptAlg`, `UniqueBCryptHash`) prevent handle leaks.
- All console inputs read via `std::getline` with validated parsing and exception safety.
- Safety-by-design: no silent termination of arbitrary or critical Windows processes.
- UTF-8 console output and UTF-16 (`*W`) Win32 API calls throughout.
- 102 automated unit, integration, and edge-case assertions runnable via CTest.

### Honest Limitations
- **Windows-Only:** Relies directly on native Win32 and Windows CNG APIs (Windows 10/11).
- **Console Interface:** Provides an interactive CLI interface rather than a GUI window.
- **Standard-User Privileges:** Protected or elevated OS processes (e.g., `PID 4 System`) report `ACCESS_DENIED (partial metadata)` unless run with elevated privileges.
- **In-Application Scheduler Scope:** Scheduled tasks run inside the active `taskguard.exe` process and do not register with Windows Task Scheduler or persist across app restarts.
- **Exit Code After Process Exit:** If a watched process fully terminates with no open handle held before the next scan, Windows discards its numeric exit code; TASKGUARD IT still detects `UNEXPECTED_EXIT` and recommends `RESTART`, reporting `"Watched process is no longer running."`
- **Banker's Algorithm Scope:** Deadlock analysis is an interactive resource-allocation simulation using matrices (presets or custom input), not kernel-level deadlock interception.
- **Compiler Verification Note:** MinGW-w64 GCC 13.1.0 (Debug/Default and Release `-O3`) was compiled and verified directly. `CMakeLists.txt` includes full MSVC flags (`/W4 /permissive- /utf-8 /EHsc`), though MSVC compilation was not executed in this environment because CMake was not installed inside Visual Studio Build Tools.

---

## Installation Instructions

### Prerequisites
- **Windows 10 or Windows 11 (x64)**
- **Git**
- **CMake 3.20+**
- **C++17 Compiler:** Either **CLion** (bundled MinGW-w64 GCC + CMake + Ninja, recommended) **or** **Visual Studio 2022 Build Tools** with the *Desktop development with C++* workload.

### Clone the Repository
```powershell
git clone <repository-url>
cd Project.OSL
```

*(Replace `<repository-url>` with your actual GitHub repository URL after publishing.)*

---

## CLion Configuration Instructions

1. Launch **JetBrains CLion** (`2025.1` or newer).
2. Choose **File → Open...** and select the project root directory containing `CMakeLists.txt`.
3. Confirm the toolchain under **Settings → Build, Execution, Deployment → Toolchains** (*MinGW* bundled with CLion, or *Visual Studio*).
4. Under **Settings → Build, Execution, Deployment → CMake**, keep/add profiles:
   - **Debug** (default)
   - **Release** (`Build type: Release`)
5. Wait for CMake reload to finish. Three executable targets appear:
   - `taskguard` — main application
   - `taskguard_dummy` — controlled fault-demo worker (placed in the same `bin/` directory as `taskguard.exe`)
   - `taskguard_tests` — CTest automated test suite
6. Build **All Targets** (`Ctrl+F9`) so `taskguard_dummy.exe` is built beside `taskguard.exe`.
7. Run `taskguard` from the Run dropdown (recommended working directory: project root so runtime files are stored under `data/`).

---

## CMake Build Instructions

Portable presets are defined in [CMakePresets.json](CMakePresets.json) (`debug`, `release`, and `msvc`):

```powershell
# Using presets (with Ninja/MinGW on PATH)
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

cmake --preset release
cmake --build --preset release
ctest --preset release

# Visual Studio 2022 (MSVC) preset
cmake --preset msvc
cmake --build --preset msvc-release
ctest --preset msvc-release
```

### Option A: MinGW-w64 + Ninja (Command Line)
```powershell
# Add your CLion/MinGW toolchain bin directories to PATH
$clion = "<CLION_INSTALL_DIR>\bin"
$env:PATH = "$clion\mingw\bin;$clion\ninja\win\x64;$clion\cmake\win\x64\bin;$env:PATH"

# Configure & build Debug/Default
cmake -S . -B build -G Ninja
cmake --build build --parallel 2

# Configure & build Release (-O3 -DNDEBUG)
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 2
```

*(Using `--parallel 2` avoids high compiler RAM usage on memory-constrained systems.)*

### Option B: Visual Studio 2022 Developer Prompt (MSVC)
```powershell
cmake -S . -B build
cmake --build build --config Release
```

### Run Automated Tests (CTest)
```powershell
ctest --test-dir build --output-on-failure --verbose
# Or for Release:
ctest --test-dir build-release --output-on-failure --verbose
```

---

## Execution Instructions

### Run the Application
```powershell
# Debug/Default standalone build
.\build\bin\taskguard.exe

# Release standalone build (verified to run without MinGW on PATH)
.\build-release\bin\taskguard.exe
```

*(For MSVC multi-config generators, run `.\build\bin\Release\taskguard.exe`.)*

### Quick Demo Walkthrough (`TG-01`–`TG-07`)
1. **Main Menu `[1]` (`TG-01`):** Refresh & list processes sorted by memory; search `taskguard`; inspect PID `4` to observe graceful `ACCESS_DENIED` handling.
2. **Main Menu `[2]` (`TG-02`):** Take a single CPU & RAM snapshot or start a multi-sample live refresh.
3. **Main Menu `[3]` (`TG-03`):** Create a one-shot task (`delay=0s`, `repeat=0s`), view status (`COMPLETED`), create a delayed task (`delay=60s`), cancel it (`CANCELLED`), and clear finished tasks.
4. **Main Menu `[4]` (`TG-04`):** Register a baseline for a sample text file → verify (`INTACT`) → edit the file externally → verify (`MODIFIED`) → delete the file → verify (`MISSING`) → remove baseline.
5. **Main Menu `[5]` (`TG-05` / `TG-06`):** Launch `taskguard_dummy.exe` in mode `[2] crash` (`after=0s`) → scan for faults:
   - Enter `N` first to verify no disruptive action runs (`[DECLINED]`).
   - Scan again and enter `y` to restart a healthy worker (`[RECOVERED]`, replacement PID shown in watchlist).
   - Clean up the test worker when finished.
6. **Main Menu `[6]` (`TG-07`):** Run `[1]` Safe preset (`< P1 -> P3 -> P4 -> P0 -> P2 >`), `[2]` Unsafe preset (blocked processes + exact resource holders), and `[4]` Request simulation (`P1: 1, 0, 2` granted; `P0: 0, 3, 0` denied & rolled back).
7. **Main Menu `[7]`:** Inspect timestamped entries recorded in `data/taskguard.log`.

---

## Testing Results

Full observed results, metrics, SHA-256 digests, defect resolution details, and Release verification are documented in [tests/test_results.md](tests/test_results.md).

| Test Scope | Result | Notes |
| :--- | :---: | :--- |
| **`TG-01` Process Listing** | **PASS** | Enumerated `378` live processes; search & PID `4` `ACCESS_DENIED` verified |
| **`TG-02` CPU & Memory Monitoring** | **PASS** | Verified single snapshot & live 2-sample auto-refresh (`15.69 GB` RAM, `8` cores) |
| **`TG-03` Task Scheduling** | **PASS** | One-shot, periodic, cancel, clear finished & clean thread shutdown verified |
| **`TG-04` File Integrity (SHA-256)** | **PASS** | Exact NIST `"abc"` vector via CNG; `INTACT` → `MODIFIED` → `MISSING` verified |
| **`TG-05` Recovery Confirmation** | **PASS** | Live `taskguard_dummy.exe` crash & highmem faults recovered after explicit `y` |
| **`TG-06` Recovery Declined & Guard** | **PASS** | Declined live dummy stayed running; critical OS & self PIDs always blocked |
| **`TG-07` Deadlock Analysis (Banker's)** | **PASS** | Safe sequence, conflict holder attribution, request grant & unsafe rollback verified |
| **`INT-01` Cross-Module Integration** | **PASS** | All 4 scheduled cross-module actions + `AuditLogger` verified live |
| **`EDGE-01`–`EDGE-06` Edge Cases** | **PASS** | Invalid inputs, missing files, inaccessible PIDs, mid-run exit/hang, invalid matrices, bulk cancel |
| **Automated CTest (`taskguard_tests.exe`)** | **102 / 102 PASS** | `0` failures in both Default (`build/`) and Release (`build-release/`) |
| **Release Build (`REL-01`)** | **PASS** | Standalone `3.60 MB` `taskguard.exe`; runs without MinGW on `PATH`, exit code `0` |

### Defect Caught & Fixed During Testing
- **Standalone DLL Dependency:** Initial dynamic linking pulled in `libwinpthread-1.dll`, causing exit code `-1073741515` (`0xC0000135`) when run without MinGW on `PATH`. Fixed by switching MinGW targets in `CMakeLists.txt` to `-static` and verified via `objdump -p` and standalone Release launch.

---

## Screenshots

Captured terminal screenshots can be placed in `docs/screenshots/` and linked below before final presentation:

| View | Recommended Image Path | Description |
| :--- | :--- | :--- |
| Main Menu & Banner | `docs/screenshots/main-menu.png` | Interactive menu displaying all 6 modules + Audit Log |
| Process & Resource Monitors | `docs/screenshots/process-resource.png` | Live process table (`TG-01`) and CPU/RAM bars (`TG-02`) |
| Task Scheduler | `docs/screenshots/task-scheduler.png` | One-shot `COMPLETED` and `CANCELLED` task list (`TG-03`) |
| File Integrity Check | `docs/screenshots/file-integrity.png` | SHA-256 `INTACT` vs. `MODIFIED` hash comparison (`TG-04`) |
| Fault Detection & Recovery | `docs/screenshots/fault-recovery.png` | `[DECLINED]` (`TG-06`) and `[RECOVERED]` (`TG-05`) prompts |
| Banker's Algorithm | `docs/screenshots/deadlock-banker.png` | `SAFE` trace and `UNSAFE` conflict explanation (`TG-07`) |

### Sample Verified Terminal Output Excerpt (`build-release\bin\taskguard.exe`)
```text
  TASKGUARD IT  -  Intelligent Process Monitoring, Fault Detection & Recovery System
  CPU Usage      : [###############...............]   49.2%
  Physical RAM   : [#########################.....]     84%
  Total RAM      : 15.69 GB
  Available RAM  : 2.41 GB
  [SAFE] SAFE STATE: All 5 processes can complete without deadlock. Safe sequence: < P1 -> P3 -> P4 -> P0 -> P2 >.
```

---

## License

This project is released under the [MIT License](LICENSE).
