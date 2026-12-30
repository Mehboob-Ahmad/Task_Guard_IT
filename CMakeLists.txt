cmake_minimum_required(VERSION 3.20)

project(TASKGUARD_IT
    VERSION 1.0.0
    DESCRIPTION "Intelligent Process Monitoring, Fault Detection and Recovery System"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type (Debug or Release)" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(NOT WIN32)
    message(FATAL_ERROR "TASKGUARD IT targets native Windows 10/11 (Win32 API).")
endif()

# ----------------------------------------------------------------------------
# Core static library (reused by taskguard executable and unit tests)
# ----------------------------------------------------------------------------
add_library(taskguard_core STATIC
    src/common/StringUtils.cpp
    src/common/AuditLogger.cpp
    src/common/SafeTargetGuard.cpp
    src/platform/Win32ProcessAdapter.cpp
    src/platform/Win32ResourceAdapter.cpp
    src/platform/Win32CryptoAdapter.cpp
    src/modules/ProcessMonitor.cpp
    src/modules/ResourceMonitor.cpp
    src/modules/TaskScheduler.cpp
    src/modules/FileIntegrityMonitor.cpp
    src/modules/FaultDetector.cpp
    src/modules/RecoveryManager.cpp
    src/modules/DeadlockAnalyzer.cpp
    src/controller/TaskGuardController.cpp
)

target_include_directories(taskguard_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_definitions(taskguard_core
    PUBLIC
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        UNICODE
        _UNICODE
)

if(MSVC)
    target_compile_options(taskguard_core PUBLIC /W4 /permissive- /utf-8 /EHsc)
else()
    target_compile_options(taskguard_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(taskguard_core
    PUBLIC
        kernel32
        psapi
        bcrypt
)

# ----------------------------------------------------------------------------
# Main interactive application
# ----------------------------------------------------------------------------
add_executable(taskguard
    src/main.cpp
    src/presentation/TableFormatter.cpp
    src/presentation/ConsoleUI.cpp
)

target_link_libraries(taskguard
    PRIVATE
        taskguard_core
)

if(MINGW)
    target_link_options(taskguard PRIVATE -static)
endif()

# ----------------------------------------------------------------------------
# Controlled dummy test process (TG-05 & TG-06 live demo harness)
# ----------------------------------------------------------------------------
add_executable(taskguard_dummy
    tools/dummy_worker/main.cpp
)

if(MSVC)
    target_compile_options(taskguard_dummy PRIVATE /W4 /permissive- /utf-8 /EHsc)
else()
    target_compile_options(taskguard_dummy PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MINGW)
    target_link_options(taskguard_dummy PRIVATE -static)
endif()

# ----------------------------------------------------------------------------
# Unit tests (CTest)
# ----------------------------------------------------------------------------
enable_testing()

add_executable(taskguard_tests
    tests/test_main.cpp
    tests/test_scheduler.cpp
    tests/test_integrity.cpp
    tests/test_recovery_guard.cpp
    tests/test_deadlock.cpp
    tests/test_integration.cpp
)

target_link_libraries(taskguard_tests
    PRIVATE
        taskguard_core
)

if(MINGW)
    target_link_options(taskguard_tests PRIVATE -static)
endif()

add_test(NAME taskguard_unit_tests COMMAND taskguard_tests)

# Ensure the controlled test worker is always built beside taskguard & taskguard_tests
add_dependencies(taskguard taskguard_dummy)
add_dependencies(taskguard_tests taskguard_dummy)

