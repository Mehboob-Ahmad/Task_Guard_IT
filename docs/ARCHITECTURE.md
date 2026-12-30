# TASKGUARD IT — Software Architecture Document

> **Intelligent Process Monitoring, Fault Detection and Recovery System**
> *MONITOR • MANAGE • RECOVER*

| Field | Value |
| :--- | :--- |
| **Project** | TASKGUARD IT |
| **Course / Department** | Operating Systems Lab (B) / SCIT |
| **Supervisor** | Sir Nauman Abdul Rauf |
| **Team Members** | 1. Mehboob Ahmad Sadiq (`F2024-0614`)<br>2. Asaad Sidiqqui (`F2024-0939`)<br>3. Hadiya Farrukh (`F2024-0423`) |
| **Proposal Date** | 08-12-2026 |
| **Architecture Version** | 1.1 (Implemented & Verified Release) |
| **Technology Stack** | C++17 · Native Windows 10/11 · Win32 API · CMake 3.20+ · CLion 2025.1 (MinGW-w64) / MSVC 2022 · Git & GitHub |
| **Third-Party Dependencies** | None (Standard C++17 library + native Windows OS libraries only) |

---

## 1. Requirements Analysis

### 1.1 Project Objective

TASKGUARD IT is a genuinely executable, modular Windows console application that unifies operating-system process inspection, resource telemetry, in-application task scheduling, cryptographic file-integrity verification, confirmation-gated fault detection and recovery, and deadlock/resource-allocation simulation inside a single C++17 codebase. There are **no placeholder or stub modules**: every menu option executes real OS logic or deterministic algorithmic analysis suitable for live academic demonstration.

### 1.2 Functional Requirements by Module

| # | Module | Functional Requirements |
| :- | :--- | :--- |
| **1** | **Process Monitoring** | - Enumerate currently running Windows processes.<br>- Display PID, parent PID (PPID), process executable name, thread count, working-set memory (MB, where accessible), and access status (`OK` / `ACCESS_DENIED`).<br>- Support on-demand refresh, case-insensitive name/PID filtering, and detailed single-PID inspection (full image path, CPU kernel/user time, exit state). |
| **2** | **Resource Monitoring** | - Calculate and display system-wide CPU utilization (%) using two-sample `GetSystemTimes` delta arithmetic.<br>- Display physical RAM total, used, available (MB/GB), and memory load (%).<br>- Display logical processor count and system uptime.<br>- Support both one-shot snapshot view and timed live-refresh loop (user-interruptible). |
| **3** | **Task Scheduling** | - Allow users to create scheduled tasks with a label, target action type (e.g., *Resource Snapshot*, *Process Count Check*, *File Integrity Check*, *Fault Watchdog Sweep*, or *Echo Notification*), initial delay (seconds), and optional repeat interval (one-shot or periodic).<br>- Display all tasks with Task ID, name, action, schedule type, status (`PENDING`, `RUNNING`, `COMPLETED`, `CANCELLED`, `FAILED`), next run timestamp, run count, and last output summary.<br>- Allow cancellation of pending or periodic tasks.<br>- Run reliably inside a dedicated in-application C++17 scheduler thread synchronized with `std::mutex` and `std::condition_variable`. |
| **4** | **File Integrity Monitoring** | - Allow the user to select/enter a file path (validated for existence and readability).<br>- Compute a cryptographic **SHA-256** digest using Windows CNG (`bcrypt.dll`) with streaming chunk reads (64 KB buffer).<br>- Persist the baseline hash, file size, and last-modified timestamp in `data/integrity_baselines.db`.<br>- Re-check an individual tracked file or all baselines and clearly report integrity status: `INTACT`, `MODIFIED`, `MISSING`, or `READ_ERROR`.<br>- Support updating/removing baselines with user confirmation. |
| **5** | **Fault Detection and Recovery** | - Allow users to register selected/managed processes into a watch list (including launching the controlled test process directly from the menu).<br>- Detect three concrete fault conditions: **Unexpected Termination / Non-Zero Exit**, **Memory Threshold Breach** (configurable MB limit), and **Heartbeat / Responsiveness Timeout** (for managed test workers).<br>- Generate structured fault explanations and ranked recovery recommendations (e.g., *Restart Process*, *Terminate & Restart*, *Unwatch / Inspect Only*).<br>- **Safety Rule:** Never silently terminate arbitrary processes. Enforce an explicit user confirmation step (`[Y/N]`, defaulting to `N`) before executing any disruptive action (`TerminateProcess` / restart), and block critical Windows OS processes and TASKGUARD IT's own PID via `SafeTargetGuard`.<br>- Provide a standalone controlled test executable (`taskguard_dummy.exe`) supporting `--mode=normal | crash | hang | highmem` for safe, repeatable termination and recovery demonstrations. |
| **6** | **Deadlock and Resource Management** | - Provide an interactive resource-allocation simulator supporting arbitrary process (`P0..Pn`) and resource-type (`R0..Rm`) counts.<br>- Implement **Banker's Algorithm** for both **Safety Check** (computing a safe execution sequence `<P...>` when one exists) and **Resource-Request Simulation** (hypothetical allocation + rollback if unsafe).<br>- Clearly display `SAFE` vs. `UNSAFE` states along with matrices (`Available`, `Max`, `Allocation`, `Need`).<br>- Explain detected resource conflicts in plain English: identify blocked/unfinished processes, exact unmet resource deficits (`Need[i][j] > Work[j]`), and which other processes currently hold the contested resources.<br>- Include built-in demonstration presets (1 Safe, 1 Unsafe/Deadlock-prone, 1 Resource-Request denial) plus custom user input. |

### 1.3 Non-Functional Requirements

- **Zero Unnecessary Dependencies:** Strictly C++17 STL + native Win32/CNG APIs (`kernel32`, `psapi`, `bcrypt`). No Qt, Boost, OpenSSL, or nlohmann/json required.
- **Strict Modularity:** Clean separation between Presentation, Application Controller, Core Modules, and Windows System Interaction layers; headers (`include/`), implementations (`src/`), and entry point (`src/main.cpp`) live in distinct directories.
- **Safety by Design:** No disruptive OS action occurs without explicit user confirmation and `SafeTargetGuard` validation.
- **Resilience to Windows Privileges:** Standard non-admin users receive `ERROR_ACCESS_DENIED` on protected processes; the application must report `ACCESS_DENIED` gracefully and continue running without crashing.
- **Resource Safety (RAII):** Every Win32 `HANDLE` and CNG `BCRYPT_ALG_HANDLE` / `BCRYPT_HASH_HANDLE` is wrapped in an RAII smart wrapper so handles never leak on early returns or exceptions.
- **Toolchain Portability:** Clean compilation on **Windows 10/11** under both **CLion 2025.1 (MinGW-w64 GCC)** and **Visual Studio 2022 Build Tools (MSVC)** via CMake.
- **Auditability:** Significant events (task completions, integrity violations, detected faults, approved/declined recovery attempts) are appended to `data/taskguard.log` via a thread-safe `AuditLogger`.

### 1.4 Proposal Test-Case Traceability Matrix

Aligned directly with Section 11 of `TASKGUARD IT Project Proposal.docx`:

| Test ID | Scenario | Module(s) Involved | Input / Action | Expected Architectural Behavior |
| :--- | :--- | :--- | :--- | :--- |
| **TG-01** | Process listing | `ProcessMonitor`, `Win32ProcessAdapter`, `ConsoleUI` | Open Process Monitor and refresh | Active processes listed with PID, PPID, name, threads, memory (or `N/A` if denied). |
| **TG-02** | Resource display | `ResourceMonitor`, `Win32ResourceAdapter`, `ConsoleUI` | Open Resource Monitor | CPU %, physical RAM total/used/available/load %, core count, and uptime displayed. |
| **TG-03** | Task scheduling | `TaskScheduler`, `TaskGuardController`, `ConsoleUI` | Create a one-shot or periodic task | Task stored in memory, scheduled on worker thread, listed with status & next-run time, transitions to `COMPLETED` or `CANCELLED`. |
| **TG-04** | File integrity | `FileIntegrityMonitor`, `Win32CryptoAdapter` | Register baseline, modify file, re-check | Baseline SHA-256 saved to disk; re-check detects digest mismatch and reports `MODIFIED`. |
| **TG-05** | Recovery confirmation | `FaultDetector`, `RecoveryManager`, `SafeTargetGuard`, `ConsoleUI` | Trigger fault in `taskguard_dummy.exe` and choose `Y` | Fault reported with recommendation; prompt asks explicit confirmation; approved recovery executes and logs `APPROVED`. |
| **TG-06** | Recovery declined | `FaultDetector`, `RecoveryManager`, `ConsoleUI` | Trigger fault and choose `N` / Cancel | No `TerminateProcess` or restart is invoked; process remains untouched; logs `DECLINED`. |
| **TG-07** | Resource analysis | `DeadlockAnalyzer`, `ConsoleUI` | Run safe and unsafe Banker's presets / request | Safe preset outputs valid safe sequence; unsafe preset reports `UNSAFE` with detailed per-process deficit and holder explanation. |

---

## 2. Complete Software Architecture

TASKGUARD IT enforces a **4-layer strict top-down architecture** with an accompanying **Common Infrastructure** layer and a standalone **Controlled Test Harness**:

1. **Presentation Layer (`include/presentation/`, `src/presentation/`)**
   - `ConsoleUI` manages the interactive CLI menu loop, captures and validates user input, renders module outputs, and presents mandatory confirmation prompts for disruptive actions.
   - `TableFormatter` renders aligned ASCII tables, byte/duration formatting, and ANSI/Win32 color badges (`[SAFE]`, `[UNSAFE]`, `[INTACT]`, `[MODIFIED]`, `[FAULT]`, `[OK]`, `[ACCESS_DENIED]`).
   - Contains **zero business logic** and **zero Win32 process/crypto calls**.

2. **Application Controller Layer (`include/controller/`, `src/controller/`)**
   - `TaskGuardController` acts as the central **Facade and Orchestrator**.
   - Owns concrete Win32 adapters (instantiated at composition root `src/main.cpp` and injected into modules), owns all 6 core modules, validates user arguments before dispatching, enforces the confirmation gate between `FaultDetector` and `RecoveryManager`, registers scheduler action callbacks, and records audit entries via `AuditLogger`.

3. **Core Modules Layer (`include/modules/`, `src/modules/`)**
   - Pure C++17 domain logic (`ProcessMonitor`, `ResourceMonitor`, `TaskScheduler`, `FileIntegrityMonitor`, `FaultDetector`, `RecoveryManager`, `DeadlockAnalyzer`).
   - **Invariant:** No file in `include/modules/` or `src/modules/` includes `<windows.h>`, `<tlhelp32.h>`, `<psapi.h>`, or `<bcrypt.h>`. OS access happens strictly through abstract interfaces (`ISystemProcessProvider`, `ISystemResourceProvider`, `ICryptoProvider`).
   - This makes every core module deterministic, clean to reason about, and independently unit-testable with mock providers.

4. **Windows System Interaction Layer (`include/platform/`, `src/platform/`)**
   - Abstract interfaces (`ISystemProcessProvider`, `ISystemResourceProvider`, `ICryptoProvider`) define the contract between Core Modules and the OS.
   - Concrete Win32 adapters (`Win32ProcessAdapter`, `Win32ResourceAdapter`, `Win32CryptoAdapter`) encapsulate every Win32/CNG call, error code translation (`GetLastError()` / `NTSTATUS`), and UTF-16 ↔ UTF-8 conversion.
   - `Win32Handle` provides RAII ownership wrappers for `HANDLE`, `BCRYPT_ALG_HANDLE`, and `BCRYPT_HASH_HANDLE`.

5. **Common / Infrastructure Utilities (`include/common/`, `src/common/`)**
   - `Models.h` holds plain C++17 Data Transfer Objects (DTOs) and enums shared across layers.
   - `AuditLogger` provides thread-safe timestamped file logging (`data/taskguard.log`).
   - `SafeTargetGuard` maintains the immutable denylist of critical Windows system processes (e.g., `System`, `smss.exe`, `csrss.exe`, `wininit.exe`, `services.exe`, `lsass.exe`, `winlogon.exe`, `svchost.exe`, `explorer.exe`) plus TASKGUARD IT's own PID.
   - `StringUtils` provides UTF-8 ↔ UTF-16 conversion, trimming, case-insensitive comparison, hex encoding, and timestamp formatting.

6. **Controlled Test Harness (`tools/dummy_worker/`)**
   - `taskguard_dummy.exe` is a tiny, safe standalone executable built alongside the main app.
   - Modes:
     - `--mode=normal`: prints a periodic heartbeat timestamp and waits cleanly for termination.
     - `--mode=crash`: runs briefly, then exits with non-zero exit code (`42`) to simulate an unexpected crash.
     - `--mode=hang`: writes a heartbeat file, then stops updating it (simulating a frozen/unresponsive process) without consuming CPU.
     - `--mode=highmem`: allocates a bounded memory block (default 64 MB, configurable via `--mb=N`) to safely trigger a memory threshold fault.

---

## 3. System Architecture Diagram

```mermaid
flowchart TD
    User["User (Operator / Lab Evaluator)"]

    subgraph PL["Presentation Layer"]
        UI["ConsoleUI"]
        FMT["TableFormatter"]
    end

    subgraph CL["Application Controller Layer"]
        CTRL["TaskGuardController"]
    end

    subgraph CM["Core Modules Layer (Pure C++17)"]
        PM["ProcessMonitor"]
        RM["ResourceMonitor"]
        TS["TaskScheduler"]
        FIM["FileIntegrityMonitor"]
        FD["FaultDetector"]
        REC["RecoveryManager"]
        DA["DeadlockAnalyzer"]
    end

    subgraph INF["Common Infrastructure"]
        MOD["Models (Shared DTOs & Enums)"]
        LOG["AuditLogger"]
        STG["SafeTargetGuard"]
        STR["StringUtils"]
    end

    subgraph IFACE["Abstract Platform Interfaces"]
        IPP["ISystemProcessProvider"]
        IRP["ISystemResourceProvider"]
        ICP["ICryptoProvider"]
    end

    subgraph WL["Windows System Interaction Layer"]
        WPA["Win32ProcessAdapter"]
        WRA["Win32ResourceAdapter"]
        WCA["Win32CryptoAdapter"]
        WH["Win32Handle (RAII Wrappers)"]
    end

    subgraph OS["Target Environment (Windows 10/11)"]
        WIN["Win32 Kernel, Toolhelp32, PSAPI & CNG APIs"]
        FS["Local Filesystem (Baselines & Logs)"]
        DUMMY["taskguard_dummy.exe (Controlled Test Process)"]
    end

    User -->|"Menu Commands & Confirmations"| UI
    UI --> FMT
    UI -->|"Structured Requests"| CTRL

    CTRL --> PM
    CTRL --> RM
    CTRL --> TS
    CTRL --> FIM
    CTRL --> FD
    CTRL --> REC
    CTRL --> DA
    CTRL --> LOG

    TS -.->|"Dispatches Scheduled Callbacks"| CTRL
    REC --> STG
    REC --> LOG
    FD --> LOG
    FIM --> LOG

    PM --> IPP
    FD --> IPP
    REC --> IPP
    RM --> IRP
    FIM --> ICP

    PM -.-> MOD
    RM -.-> MOD
    TS -.-> MOD
    FIM -.-> MOD
    FD -.-> MOD
    REC -.-> MOD
    DA -.-> MOD

    WPA -.->|"implements"| IPP
    WRA -.->|"implements"| IRP
    WCA -.->|"implements"| ICP
    WPA --> WH
    WCA --> WH
    WPA --> STR

    WPA --> WIN
    WRA --> WIN
    WCA --> WIN
    WPA -->|"Launch / Inspect / Restart"| DUMMY
    FIM --> FS
    LOG --> FS
```

---

## 4. Detailed Module Interaction Diagrams

### 4.1 Confirmation-Gated Fault Detection and Recovery Flow (TG-05 & TG-06)

This sequence shows how TASKGUARD IT detects a fault on the controlled test process (`taskguard_dummy.exe`), enforces `SafeTargetGuard`, and guarantees that **no disruptive action occurs without explicit user approval**.

```mermaid
sequenceDiagram
    actor User
    participant UI as ConsoleUI
    participant Ctrl as TaskGuardController
    participant FD as FaultDetector
    participant REC as RecoveryManager
    participant Guard as SafeTargetGuard
    participant WPA as Win32ProcessAdapter
    participant Log as AuditLogger
    participant Dummy as taskguard_dummy.exe

    User->>UI: "Select Fault Detection -> Check Watchlist"
    UI->>Ctrl: "runFaultCheck()"
    Ctrl->>FD: "evaluateWatchlist()"
    FD->>WPA: "inspectProcess(pid)"
    WPA->>Dummy: "GetExitCodeProcess / GetProcessMemoryInfo"
    Dummy-->>WPA: "ExitCode=42 (or high memory / stale heartbeat)"
    WPA-->>FD: "ProcessInfo (status, memory, exitCode)"
    FD-->>Ctrl: "FaultReport (CRASHED / HIGH_MEM / UNRESPONSIVE)"
    Ctrl->>REC: "buildRecoveryPlan(faultReport)"
    REC->>Guard: "evaluateTarget(pid, processName)"
    Guard-->>REC: "SafetyCheckResult (ALLOWED or BLOCKED)"
    REC-->>Ctrl: "RecoveryPlan (action, riskLevel, explanation)"
    Ctrl-->>UI: "Display FaultReport & RecoveryPlan"

    alt Target is BLOCKED (Critical OS Process or Self PID)
        UI-->>User: "Display warning: Recovery blocked by SafeTargetGuard"
        Ctrl->>Log: "log('RECOVERY_BLOCKED', details)"
    else Target is ALLOWED (e.g. taskguard_dummy.exe)
        UI-->>User: "Prompt: Execute recovery action? [Y/N] (default N)"
        User->>UI: "Enter confirmation ('Y' or 'N')"
        alt User chooses 'Y' (TG-05 Approved)
            UI->>Ctrl: "executeRecovery(plan, confirmed=true)"
            Ctrl->>REC: "execute(plan, confirmed=true)"
            REC->>Guard: "evaluateTarget(pid, processName)"
            Guard-->>REC: "ALLOWED"
            REC->>WPA: "terminateProcess(pid) / launchProcess(exePath, args)"
            WPA->>Dummy: "TerminateProcess / CreateProcessW"
            Dummy-->>WPA: "New PID / Terminated OK"
            WPA-->>REC: "bool success, message"
            REC->>Log: "log('RECOVERY_APPROVED_EXECUTED', result)"
            REC-->>Ctrl: "RecoveryResult (EXECUTED)"
            Ctrl-->>UI: "Display recovery outcome & new PID"
        else User chooses 'N' or invalid input (TG-06 Declined)
            UI->>Ctrl: "executeRecovery(plan, confirmed=false)"
            Ctrl->>REC: "execute(plan, confirmed=false)"
            REC->>Log: "log('RECOVERY_DECLINED', plan)"
            REC-->>Ctrl: "RecoveryResult (CANCELLED_BY_USER)"
            Ctrl-->>UI: "Confirm: No disruptive action performed"
        end
    end
```

### 4.2 Background Task Scheduler and File Integrity Check Flow (TG-03 & TG-04)

This sequence shows how the in-application C++17 `TaskScheduler` worker thread executes a scheduled file-integrity check using `FileIntegrityMonitor` and Windows CNG (`Win32CryptoAdapter`).

```mermaid
sequenceDiagram
    actor User
    participant UI as ConsoleUI
    participant Ctrl as TaskGuardController
    participant FIM as FileIntegrityMonitor
    participant WCA as Win32CryptoAdapter
    participant TS as TaskScheduler
    participant Log as AuditLogger

    User->>UI: "1) Add File Integrity Baseline (path)"
    UI->>Ctrl: "addIntegrityBaseline(filePath)"
    Ctrl->>FIM: "registerBaseline(filePath)"
    FIM->>WCA: "computeSha256(filePath)"
    WCA-->>FIM: "sha256Hex (64 KB streaming CNG hash)"
    FIM->>FIM: "Persist baseline to data/integrity_baselines.db"
    FIM->>Log: "log('BASELINE_CREATED', filePath + hash)"
    FIM-->>Ctrl: "IntegrityRecord"
    Ctrl-->>UI: "Display saved baseline SHA-256"

    User->>UI: "2) Schedule Integrity Check (delay=5s, repeat=0s)"
    UI->>Ctrl: "scheduleTask(name, FILE_INTEGRITY_CHECK, delay=5, repeat=0)"
    Ctrl->>TS: "addTask(request, callback)"
    TS->>TS: "Lock mutex, store task (PENDING), notify_one()"
    TS-->>Ctrl: "taskId"
    Ctrl-->>UI: "Display Task ID & next run time"

    Note over TS: "Worker thread sleeps via condition_variable::wait_until"
    TS->>TS: "Wake up at scheduled time; mark task RUNNING"
    TS->>Ctrl: "Invoke callback (FILE_INTEGRITY_CHECK)"
    Ctrl->>FIM: "verifyAll()"
    FIM->>WCA: "computeSha256(filePath)"
    WCA-->>FIM: "currentSha256Hex"
    FIM->>FIM: "Compare baseline vs current hash"
    FIM->>Log: "log('INTEGRITY_RESULT', INTACT or MODIFIED)"
    FIM-->>Ctrl: "IntegrityCheckResult list"
    Ctrl-->>TS: "Execution summary string + success flag"
    TS->>TS: "Update runCount, lastResult, status=COMPLETED"

    User->>UI: "3) View Scheduled Tasks / Integrity Status"
    UI->>Ctrl: "getScheduledTasks() & getLastIntegrityResults()"
    Ctrl-->>UI: "Render updated task status (COMPLETED) & MODIFIED alert"
```

---

## 5. Proposed Folder Structure

Headers (`include/`), implementations (`src/`), entry point (`src/main.cpp`), controlled test worker (`tools/`), unit tests (`tests/`), documentation (`docs/`), and runtime artifacts (`data/`) are cleanly separated.

```text
Project.OSL/
├── CMakeLists.txt                       # Build configuration (C++17, MSVC + MinGW -static)
├── .gitignore                           # Ignores build/, build-*/, *.exe, *.log, *.db, IDE files
├── LICENSE                              # MIT License
├── README.md                            # Full project guide, build steps, demo walkthrough
│
├── docs/
│   ├── ARCHITECTURE.md                  # This architecture document
│   └── TEST_CASES.md                    # Proposal test-case traceability summary (TG-01..TG-07)
│
├── include/                             # Public headers ONLY (no implementations)
│   ├── common/
│   │   ├── Models.h                     # Shared DTOs, enums, result structs
│   │   ├── AuditLogger.h                # Thread-safe append-only log writer
│   │   ├── SafeTargetGuard.h            # Critical-process denylist & self-PID guard
│   │   └── StringUtils.h                # UTF-8/UTF-16, hex, time, trim helpers
│   ├── platform/
│   │   ├── ISystemProcessProvider.h     # Abstract OS interface: processes
│   │   ├── ISystemResourceProvider.h    # Abstract OS interface: CPU/RAM/system
│   │   ├── ICryptoProvider.h            # Abstract OS interface: SHA-256 hashing
│   │   ├── Win32Handle.h                # RAII wrappers for HANDLE & BCrypt handles
│   │   ├── Win32ProcessAdapter.h        # Toolhelp32 + PSAPI + process control
│   │   ├── Win32ResourceAdapter.h       # GetSystemTimes + GlobalMemoryStatusEx
│   │   └── Win32CryptoAdapter.h         # Windows CNG (bcrypt.dll) SHA-256
│   ├── modules/
│   │   ├── ProcessMonitor.h             # Process listing, filtering, inspection
│   │   ├── ResourceMonitor.h            # CPU delta calculation, RAM telemetry
│   │   ├── TaskScheduler.h              # Threaded in-app task scheduler
│   │   ├── FileIntegrityMonitor.h       # SHA-256 baseline store & verification
│   │   ├── FaultDetector.h              # Watchlist & fault condition detection
│   │   ├── RecoveryManager.h            # Confirmation-gated recovery execution
│   │   └── DeadlockAnalyzer.h           # Banker's Algorithm & conflict explainer
│   ├── controller/
│   │   └── TaskGuardController.h        # Central application facade/coordinator
│   └── presentation/
│       ├── ConsoleUI.h                  # Menu loop, input parsing, confirmations
│       └── TableFormatter.h             # Aligned tables, ANSI/Win32 colors
│
├── src/                                 # Implementation files (.cpp)
│   ├── main.cpp                         # Composition root & application entry point
│   ├── common/
│   │   ├── AuditLogger.cpp
│   │   ├── SafeTargetGuard.cpp
│   │   └── StringUtils.cpp
│   ├── platform/
│   │   ├── Win32ProcessAdapter.cpp
│   │   ├── Win32ResourceAdapter.cpp
│   │   └── Win32CryptoAdapter.cpp
│   ├── modules/
│   │   ├── ProcessMonitor.cpp
│   │   ├── ResourceMonitor.cpp
│   │   ├── TaskScheduler.cpp
│   │   ├── FileIntegrityMonitor.cpp
│   │   ├── FaultDetector.cpp
│   │   ├── RecoveryManager.cpp
│   │   └── DeadlockAnalyzer.cpp
│   ├── controller/
│   │   └── TaskGuardController.cpp
│   └── presentation/
│       ├── ConsoleUI.cpp
│       └── TableFormatter.cpp
│
├── tools/
│   └── dummy_worker/
│       └── main.cpp                     # taskguard_dummy.exe (normal/crash/hang/highmem)
│
├── tests/                               # Zero-dependency unit, integration & edge-case tests
│   ├── test_main.cpp                    # Minimal test runner (CTest-compatible)
│   ├── test_deadlock.cpp                # Safe/unsafe Banker's & request rollback tests
│   ├── test_integrity.cpp               # NIST SHA-256 vector & baseline persistence tests
│   ├── test_scheduler.cpp               # One-shot, periodic, cancellation tests
│   ├── test_recovery_guard.cpp          # Confirmation gate, denylist & live crash/restart tests
│   ├── test_integration.cpp             # Cross-module integration & edge-case tests (102 total)
│   └── test_results.md                  # Full verified integration, CLI & Release test report
│
└── data/                                # Runtime directory (generated files gitignored)
    └── .gitkeep
```

---

## 6. Class Responsibilities

### 6.1 Presentation Layer

| Class | File | Single Responsibility |
| :--- | :--- | :--- |
| `ConsoleUI` | `ConsoleUI.h/.cpp` | Drives the interactive menu loop, reads validated user input (integers, paths, matrices), dispatches actions to `TaskGuardController`, formats output using `TableFormatter`, and renders mandatory confirmation prompts (`[Y/N]`) before disruptive recovery actions. |
| `TableFormatter` | `TableFormatter.h/.cpp` | Formats tabular views (processes, tasks, baselines, Banker's matrices), converts bytes/seconds to readable units, and applies optional ANSI/Win32 console coloring with automatic fallback if Virtual Terminal processing is unavailable. |

### 6.2 Application Controller Layer

| Class | File | Single Responsibility |
| :--- | :--- | :--- |
| `TaskGuardController` | `TaskGuardController.h/.cpp` | Central coordinator/facade: holds non-owning or owning references to all 6 modules, validates cross-module requests, binds scheduled task action types to real module functions (`ResourceMonitor`, `ProcessMonitor`, `FileIntegrityMonitor`, `FaultDetector`), enforces confirmation forwarding to `RecoveryManager`, and exposes clean DTO-based methods to `ConsoleUI`. |

### 6.3 Core Modules Layer

| Class | File | Single Responsibility |
| :--- | :--- | :--- |
| `ProcessMonitor` | `ProcessMonitor.h/.cpp` | Queries `ISystemProcessProvider` to snapshot active processes, caches the latest snapshot, sorts/filters by PID, name, or memory usage, and provides single-PID detailed inspection. |
| `ResourceMonitor` | `ResourceMonitor.h/.cpp` | Queries `ISystemResourceProvider`, maintains previous CPU sample counters (`idle`, `kernel`, `user`), computes accurate CPU utilization % via delta formula (properly subtracting idle time from kernel time), and returns `SystemResourceSnapshot`. |
| `TaskScheduler` | `TaskScheduler.h/.cpp` | Manages a thread-safe queue/registry of scheduled tasks (`ScheduledTask`), runs a single background `std::thread` with `std::condition_variable::wait_until`, supports one-shot and periodic execution, cancellation, completion tracking, and deterministic shutdown in the destructor (`join()`). |
| `FileIntegrityMonitor` | `FileIntegrityMonitor.h/.cpp` | Uses `ICryptoProvider` to compute SHA-256 hashes, persists baselines (`path`, `hash`, `sizeBytes`, `lastWriteEpoch`) in a simple escaped line-based store (`data/integrity_baselines.db`), loads baselines on startup, detects `INTACT`/`MODIFIED`/`MISSING`/`READ_ERROR`, and logs status changes. |
| `FaultDetector` | `FaultDetector.h/.cpp` | Maintains a watchlist of selected/managed processes (`WatchEntry`), polls `ISystemProcessProvider` and optional heartbeat files, and detects `UNEXPECTED_EXIT`, `MEMORY_LIMIT_EXCEEDED`, and `HEARTBEAT_TIMEOUT`, emitting structured `FaultReport` records with severity and suggested recovery options. |
| `RecoveryManager` | `RecoveryManager.h/.cpp` | Converts a `FaultReport` into a `RecoveryPlan` after checking `SafeTargetGuard`. Executes `TERMINATE`, `RESTART`, or `TERMINATE_AND_RESTART` **only** when `userConfirmed == true` AND target safety check returns `ALLOWED`. Logs every blocked, declined, succeeded, or failed action. |
| `DeadlockAnalyzer` | `DeadlockAnalyzer.h/.cpp` | Implements Banker's Algorithm (`runSafetyCheck`, `simulateResourceRequest`), validates matrix dimensions and non-negativity, computes `Need = Max - Allocation`, determines `SAFE`/`UNSAFE` states, generates human-readable conflict diagnostics for blocked processes, and supplies built-in lab demonstration presets. |

### 6.4 Windows System Interaction Layer

| Class / Struct | File | Single Responsibility |
| :--- | :--- | :--- |
| `ISystemProcessProvider` | `ISystemProcessProvider.h` | Pure virtual contract for enumerating processes, inspecting a single PID, launching a controlled executable, checking liveness/exit code, and terminating a PID. |
| `ISystemResourceProvider` | `ISystemResourceProvider.h` | Pure virtual contract for sampling raw CPU time counters, physical memory stats, logical core count, and system uptime. |
| `ICryptoProvider` | `ICryptoProvider.h` | Pure virtual contract for computing lowercase hexadecimal SHA-256 digest of a file path. |
| `Win32Handle` | `Win32Handle.h` | Small move-only RAII wrappers (`UniqueHandle`, `UniqueBCryptAlg`, `UniqueBCryptHash`) guaranteeing deterministic handle cleanup via `CloseHandle`, `BCryptCloseAlgorithmProvider`, and `BCryptDestroyHash`. |
| `Win32ProcessAdapter` | `Win32ProcessAdapter.h/.cpp` | Implements `ISystemProcessProvider` using Toolhelp32, `OpenProcess`, `QueryFullProcessImageNameW`, `GetProcessMemoryInfo`, `GetProcessTimes`, `GetExitCodeProcess`, `CreateProcessW`, and `TerminateProcess`. Gracefully flags `ACCESS_DENIED` without throwing. |
| `Win32ResourceAdapter` | `Win32ResourceAdapter.h/.cpp` | Implements `ISystemResourceProvider` using `GetSystemTimes`, `GlobalMemoryStatusEx`, `GetSystemInfo`, and `GetTickCount64`. |
| `Win32CryptoAdapter` | `Win32CryptoAdapter.h/.cpp` | Implements `ICryptoProvider` using Windows CNG (`bcrypt.dll`) with streaming 64 KB buffer reads so large files never cause excessive RAM usage. |

### 6.5 Common Infrastructure & Test Harness

| Class / Tool | File | Single Responsibility |
| :--- | :--- | :--- |
| `Models.h` | `include/common/Models.h` | Strongly typed enums and plain DTO structs shared across all layers (no behavior, no Windows headers). |
| `AuditLogger` | `AuditLogger.h/.cpp` | Mutex-protected append-only logger writing timestamped entries (`[YYYY-MM-DD HH:MM:SS] [LEVEL] [SOURCE] message`) to `data/taskguard.log`. |
| `SafeTargetGuard` | `SafeTargetGuard.h/.cpp` | Case-insensitive denylist of critical Windows OS processes plus runtime `selfPid` check; prevents accidental termination of essential processes or TASKGUARD IT itself. |
| `StringUtils` | `StringUtils.h/.cpp` | UTF-8 ↔ UTF-16 conversion (`MultiByteToWideChar` / `WideCharToMultiByte` encapsulated inside `StringUtils.cpp`), lowercase/trim utilities, hex formatting, and timestamp formatting. |
| `taskguard_dummy` | `tools/dummy_worker/main.cpp` | Standalone controllable worker process for live Fault Detection & Recovery demos supporting `--mode=normal`, `--mode=crash`, `--mode=hang`, and `--mode=highmem` with optional `--heartbeat=<file>` and `--mb=<size>`. |

---

## 7. Required Windows APIs

| Subsystem / Adapter | Win32 / CNG API Functions | Header | Link Library | Purpose & Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Process Enumeration** (`Win32ProcessAdapter`) | `CreateToolhelp32Snapshot`, `Process32FirstW`, `Process32NextW` | `<tlhelp32.h>` | `kernel32` | Captures snapshot of all running processes (`TH32CS_SNAPPROCESS`) to read PID, PPID, thread count, and executable name. |
| **Process Inspection & Control** (`Win32ProcessAdapter`) | `OpenProcess`, `CloseHandle`, `QueryFullProcessImageNameW`, `GetProcessMemoryInfo`, `GetProcessTimes`, `GetExitCodeProcess`, `WaitForSingleObject`, `CreateProcessW`, `TerminateProcess`, `GetCurrentProcessId` | `<windows.h>`, `<psapi.h>` | `kernel32`, `psapi` | Opens processes with minimal required rights (`PROCESS_QUERY_LIMITED_INFORMATION \| PROCESS_VM_READ`; `PROCESS_TERMINATE` only inside confirmed recovery). Gracefully handles `ERROR_ACCESS_DENIED` (code `5`). |
| **System Resource Monitoring** (`Win32ResourceAdapter`) | `GetSystemTimes`, `GlobalMemoryStatusEx`, `GetSystemInfo`, `GetTickCount64` | `<windows.h>` | `kernel32` | Retrieves system-wide idle/kernel/user CPU time (`FILETIME`), physical RAM total/available/load %, logical core count, and monotonic uptime. |
| **File Integrity Hashing** (`Win32CryptoAdapter`) | `BCryptOpenAlgorithmProvider`, `BCryptCloseAlgorithmProvider`, `BCryptGetProperty`, `BCryptCreateHash`, `BCryptHashData`, `BCryptFinishHash`, `BCryptDestroyHash` | `<bcrypt.h>` | `bcrypt` | Native Windows CNG SHA-256 hashing (`BCRYPT_SHA256_ALGORITHM`). Zero third-party crypto dependencies. Requires checking `BCRYPT_SUCCESS(status)`. |
| **Console & Encoding** (`TableFormatter`, `StringUtils`) | `GetStdHandle`, `GetConsoleMode`, `SetConsoleMode`, `SetConsoleTextAttribute`, `SetConsoleOutputCP`, `MultiByteToWideChar`, `WideCharToMultiByte` | `<windows.h>` | `kernel32` | Enables UTF-8 output (`CP_UTF8`) and Virtual Terminal ANSI color sequences where supported, with Win32 attribute fallback. Converts Win32 UTF-16 strings to UTF-8 `std::string`. |
| **Error Reporting** (Adapters) | `GetLastError`, `FormatMessageW` | `<windows.h>` | `kernel32` | Translates Win32 failures into readable diagnostic messages. |

> **CMake Compile Definitions Enforced Globally:**
>
> - `WIN32_LEAN_AND_MEAN` — reduces header bloat and speeds up compilation.
> - `NOMINMAX` — prevents Win32 `min`/`max` macros from breaking `std::min` / `std::max`.
> - `UNICODE` and `_UNICODE` — guarantees explicit wide-character (`W`) Win32 APIs throughout.

---

## 8. Module Interfaces and Dependencies

### 8.1 Core Abstract Platform Interfaces

```cpp
// include/platform/ISystemProcessProvider.h
class ISystemProcessProvider {
public:
    virtual ~ISystemProcessProvider() = default;
    virtual std::vector<ProcessInfo> enumerateProcesses() = 0;
    virtual std::optional<ProcessInfo> inspectProcess(std::uint32_t pid) = 0;
    virtual bool isProcessRunning(std::uint32_t pid, std::uint32_t& exitCodeOut) = 0;
    virtual bool terminateProcess(std::uint32_t pid, std::string& errorOut) = 0;
    virtual std::optional<std::uint32_t> launchProcess(
        const std::string& executablePath,
        const std::string& arguments,
        std::string& errorOut) = 0;
    virtual std::uint32_t getCurrentPid() const = 0;
    virtual std::string getCurrentExecutableDirectory() const = 0;
};

// include/platform/ISystemResourceProvider.h
class ISystemResourceProvider {
public:
    virtual ~ISystemResourceProvider() = default;
    virtual bool sampleCpuTimes(CpuTimeSample& sampleOut) = 0;
    virtual bool sampleMemoryStatus(MemorySample& sampleOut) = 0;
    virtual std::uint32_t getLogicalProcessorCount() = 0;
    virtual std::uint64_t getSystemUptimeSeconds() = 0;
};

// include/platform/ICryptoProvider.h
class ICryptoProvider {
public:
    virtual ~ICryptoProvider() = default;
    virtual HashResult computeSha256File(const std::string& filePath) = 0;
};
```

### 8.2 Shared Data Transfer Objects (`include/common/Models.h`)

| DTO Struct | Key Fields |
| :--- | :--- |
| `ProcessInfo` | `pid`, `parentPid`, `name`, `fullPath`, `threadCount`, `workingSetBytes`, `kernelTime100ns`, `userTime100ns`, `accessDenied`, `running`, `exitCode` |
| `CpuTimeSample` | `idleTime100ns`, `kernelTime100ns`, `userTime100ns` |
| `MemorySample` | `totalPhysBytes`, `availablePhysBytes`, `memoryLoadPercent` |
| `SystemResourceSnapshot` | `cpuUsagePercent`, `totalRamBytes`, `usedRamBytes`, `availableRamBytes`, `ramLoadPercent`, `logicalCores`, `uptimeSeconds`, `timestamp` |
| `ScheduledTask` | `id`, `name`, `actionType`, `actionArgument`, `delaySeconds`, `repeatIntervalSeconds`, `status`, `runCount`, `nextRunEpoch`, `lastRunEpoch`, `lastResult` |
| `IntegrityRecord` | `filePath`, `baselineSha256`, `fileSizeBytes`, `lastWriteEpoch`, `registeredAt` |
| `IntegrityCheckResult` | `filePath`, `status` (`INTACT`/`MODIFIED`/`MISSING`/`READ_ERROR`), `baselineSha256`, `currentSha256`, `message` |
| `WatchEntry` | `pid`, `name`, `executablePath`, `launchArgs`, `memoryThresholdMB`, `heartbeatFilePath`, `heartbeatTimeoutSec`, `isManagedDummy`, `active` |
| `FaultReport` | `pid`, `processName`, `faultType` (`UNEXPECTED_EXIT`/`MEMORY_THRESHOLD`/`HEARTBEAT_TIMEOUT`), `severity`, `summary`, `recommendedAction` (`NONE`/`TERMINATE`/`RESTART`/`TERMINATE_AND_RESTART`) |
| `RecoveryPlan` | `fault`, `proposedAction`, `targetAllowed`, `guardReason`, `riskExplanation` |
| `RecoveryResult` | `executed`, `cancelledByUser`, `blockedByGuard`, `restartedPid`, `message` |
| `BankerState` | `processCount`, `resourceCount`, `available`, `max`, `allocation`, `processNames`, `resourceNames` |
| `BankerResult` | `isSafe`, `safeSequence`, `need`, `explanation`, `conflicts` (blocked PID index, unmet resource deficits, holding processes) |

### 8.3 Acyclic Dependency Matrix

| Module / Layer | `common/` | `platform/I*.h` | `platform/Win32*` | `modules/` | `controller/` | `presentation/` | `<windows.h>` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `common/` (except `StringUtils.cpp`) | — | ✗ | ✗ | ✗ | ✗ | ✗ | ✗ |
| `platform/I*.h` | ✓ (`Models.h`) | — | ✗ | ✗ | ✗ | ✗ | ✗ |
| `platform/Win32*` | ✓ | ✓ | — | ✗ | ✗ | ✗ | ✓ |
| `modules/` | ✓ | ✓ | ✗ | ✗* | ✗ | ✗ | ✗ |
| `controller/` | ✓ | ✓ | ✗ | ✓ | — | ✗ | ✗ |
| `presentation/` | ✓ | ✗ | ✗ | ✗ | ✓ | — | ✗** |
| `src/main.cpp` (composition root) | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✗ |

*\*`RecoveryManager` receives `FaultReport` DTOs rather than owning `FaultDetector`, keeping Core Modules completely independent of one another.*
*\*\*Only `TableFormatter.cpp` may optionally use minimal console VT-mode helpers from `Win32` or a helper function inside `platform/`.*

**Result:** Strictly directed acyclic dependency graph (DAG). Zero circular includes, zero platform leakage into business logic.

---

## 9. Build and Execution Strategy

### 9.1 CMake Targets

`CMakeLists.txt` (CMake 3.20+, `CMAKE_CXX_STANDARD 17`, `CMAKE_CXX_STANDARD_REQUIRED ON`, `CMAKE_CXX_EXTENSIONS OFF`) defines four targets:

| Target | Type | Links Against | Purpose |
| :--- | :--- | :--- | :--- |
| `taskguard_core` | Static Library | `kernel32`, `psapi`, `bcrypt` | Compiles `common/`, `platform/`, `modules/`, and `controller/` once for reuse by both app and tests. |
| `taskguard` | Executable | `taskguard_core` (+ `src/presentation/`, `src/main.cpp`) | Main interactive TASKGUARD IT application. |
| `taskguard_dummy` | Executable | STL only (`tools/dummy_worker/main.cpp`) | Safe controllable process for crash/hang/high-memory recovery demos. |
| `taskguard_tests` | Executable (CTest) | `taskguard_core` (+ `tests/*.cpp`) | Automated unit tests covering Banker's Algorithm, File Integrity, Task Scheduler, and Safety/Confirmation Guards. |

### 9.2 Compiler Flags & Definitions

- **Common:** `target_compile_definitions(taskguard_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)`
- **MSVC (`/W4`):** `/W4 /permissive- /utf-8 /EHsc`
- **MinGW-w64 GCC (`-Wall`):** `-Wall -Wextra -Wpedantic`
- **MinGW Standalone Linking:** All three executables (`taskguard`, `taskguard_dummy`, `taskguard_tests`) link with `-static` so no external GCC/pthread DLLs (such as `libwinpthread-1.dll`) are required at runtime—verified via `objdump -p` to import only `KERNEL32.dll`, `msvcrt.dll`, and `bcrypt.dll`.
- **Runtime Output Directory:** `CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"` places `taskguard.exe`, `taskguard_dummy.exe`, and `taskguard_tests.exe` side-by-side so Module 5 can locate the controlled test worker reliably.

### 9.3 Build & Run Workflows

#### Option A — CLion 2025.1 (Recommended for Team Demo)

1. Open the repository folder in CLion.
2. CLion automatically detects `CMakeLists.txt` and configures the default toolchain (bundled MinGW-w64 or Visual Studio 2022 Build Tools).
3. Select target `All` (or build `taskguard`, `taskguard_dummy`, `taskguard_tests`).
4. Run `taskguard_tests` via CTest / CLion test runner to verify core logic.
5. Run `taskguard` (binaries are placed together in `<build-dir>/bin/`).

#### Option B — Release Build (MinGW-w64 + Ninja)

```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 2
ctest --test-dir build-release --output-on-failure --verbose
.\build-release\bin\taskguard.exe
```

#### Option C — Visual Studio 2022 Developer PowerShell / Command Prompt

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure -C Release
.\build\bin\Release\taskguard.exe
```

### 9.4 MVP Delivery & Team Workflow (Ready for Tomorrow's Demo)

| Team Member | Suggested Primary Ownership | Verification Focus |
| :--- | :--- | :--- |
| **Mehboob Ahmad Sadiq** | `Win32ProcessAdapter`, `ProcessMonitor`, `FaultDetector`, `RecoveryManager`, `SafeTargetGuard`, `taskguard_dummy` | TG-01, TG-05, TG-06 |
| **Asaad Sidiqqui** | `Win32ResourceAdapter`, `ResourceMonitor`, `TaskScheduler`, `TaskGuardController`, `CMakeLists.txt` | TG-02, TG-03 |
| **Hadiya Farrukh** | `Win32CryptoAdapter`, `FileIntegrityMonitor`, `DeadlockAnalyzer`, `ConsoleUI`, `TableFormatter`, `TEST_CASES.md` | TG-04, TG-07 |

**Git Strategy:**

- Initialize Git repository (`main` branch stays buildable at all times).
- Commit vertical slices early: (1) Docs & CMake skeleton, (2) Win32 adapters + Process/Resource monitors, (3) Scheduler + File Integrity, (4) Fault/Recovery + Dummy worker, (5) Deadlock Analyzer + UI polish + Tests.
- Ignore build directories (`build/`, `cmake-build-*/`), runtime logs (`data/*.log`), and local baseline databases (`data/*.db`) in `.gitignore`.

---

## 10. Potential Technical Risks and Mitigations

| # | Risk | Severity | Impact | Mitigation Strategy |
| :- | :--- | :---: | :--- | :--- |
| **1** | **`ERROR_ACCESS_DENIED` on Protected/System Processes** | High | `OpenProcess()` returns `NULL` for elevated/SYSTEM processes when run without admin rights, potentially causing crashes or blank tables. | Use minimal access flags (`PROCESS_QUERY_LIMITED_INFORMATION \| PROCESS_VM_READ`); fall back to Toolhelp32 metadata (`PID`, `PPID`, `name`, `threads`) and explicitly display `ACCESS_DENIED` instead of throwing. |
| **2** | **`GetSystemTimes` Kernel Time Includes Idle Time** | Medium | Naive formula `(kernel + user) / total` reports ~100% CPU utilization constantly. | Correctly compute `busy = (kernelDelta - idleDelta) + userDelta` and `total = kernelDelta + userDelta`; handle first sample by taking a short 200 ms baseline wait or storing previous snapshot; clamp output to `[0.0, 100.0]`. |
| **3** | **Win32 Macro Pollution (`min`, `max`, `ERROR`)** | Medium | Breaks `std::min`, `std::max`, and enum names across C++ headers. | Define `NOMINMAX` and `WIN32_LEAN_AND_MEAN` globally in CMake; confine `<windows.h>` strictly to `src/platform/` and `StringUtils.cpp`. |
| **4** | **UTF-16 vs. UTF-8 Path & Process Name Encoding** | Medium | File paths with spaces or Unicode characters fail to open when narrowing `wchar_t` naively. | Compile with `UNICODE`/`_UNICODE`, use `*W` Win32 APIs exclusively, convert strictly through `StringUtils::wideToUtf8` / `utf8ToWide`, and set console output code page to `CP_UTF8`. |
| **5** | **Accidental Termination of Critical OS Processes** | Critical | Destabilizes or crashes the evaluator's Windows session during live demo. | Enforce two independent guards: `SafeTargetGuard` denylist + self-PID check, AND mandatory explicit `[Y/N]` user confirmation (defaulting to `N`). Demonstrate termination/recovery exclusively on `taskguard_dummy.exe`. |
| **6** | **Task Scheduler Race Conditions & Shutdown Hang** | High | Concurrent UI reads/writes or destructor hang when exiting while a task sleeps. | Guard task container with a single `std::mutex`, avoid invoking user callbacks while holding the mutex (copy task info first), wake worker via `stopRequested_` + `condition_variable::notify_all()`, and `join()` cleanly on shutdown. |
| **7** | **Memory Spike on Large File Hashing** | Low | Reading an entire multi-GB file into RAM before hashing causes `std::bad_alloc` or slowdown. | Stream file contents in fixed **64 KB** chunks into `BCryptHashData()` so memory usage stays constant regardless of file size. |
| **8** | **MinGW-w64 vs. MSVC Build Discrepancies** | Medium | Subtle header differences (`<psapi.h>` link order, `bcrypt.lib` vs `-lbcrypt`, UTF-8 string literals, stricter MSVC warnings). | Link using bare CMake library names (`kernel32`, `psapi`, `bcrypt`), include `<windows.h>` before `<psapi.h>`/`<tlhelp32.h>`/`<bcrypt.h>`, avoid compiler extensions (`CMAKE_CXX_EXTENSIONS OFF`), and test build under the active toolchain before demo. |
| **9** | **Tight MVP Timeline (Tomorrow's Demo)** | High | Over-engineering GUI/persistence or spending time on non-core features could risk an uncompilable build. | Target a crisp, polished Console UI first; use simple plain-text line persistence for baselines (zero JSON library); verify every module immediately with `taskguard_tests` and manual walkthrough of `TG-01`..`TG-07`. |

---

## 11. Implementation & Verification Status

All architectural layers and modules are **implemented, compiled, and verified** with zero placeholder stubs:

1. ✅ Folder structure (`include/`, `src/`, `tools/`, `tests/`, `docs/`, `data/`), `CMakeLists.txt`, `.gitignore`, and `LICENSE`.
2. ✅ Common utilities (`Models.h`, `StringUtils`, `AuditLogger`, `SafeTargetGuard`) and Win32/CNG adapters with RAII wrappers (`Win32Handle.h`).
3. ✅ All 6 core modules (`ProcessMonitor`, `ResourceMonitor`, `TaskScheduler`, `FileIntegrityMonitor`, `FaultDetector` + `RecoveryManager`, `DeadlockAnalyzer`).
4. ✅ `TaskGuardController`, `ConsoleUI`, `TableFormatter`, `src/main.cpp`, and `tools/dummy_worker/main.cpp`.
5. ✅ Standalone `-static` MinGW-w64 Default & Release builds (`build-release/bin/`), **102 / 102 automated CTest assertions passing**, live CLI verification of `TG-01`–`TG-07`, and full results documented in [tests/test_results.md](../tests/test_results.md) and [docs/TEST_CASES.md](TEST_CASES.md).
