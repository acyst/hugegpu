# SPDX-License-Identifier: GPL-2.0-only
cmake_minimum_required(VERSION 3.20)

project(HugeGpuGateAB LANGUAGES C CXX)

option(HUGEGPU_BUILD_HOST_TESTS "Build Gate A/B host and mock tests" ON)
option(HUGEGPU_ENABLE_SANITIZERS "Enable ASan and UBSan for host verification" OFF)
option(HUGEGPU_BUILD_KEXT_SHIM
       "Compile real Kext IOKit-coupled sources against the mock-only IOKit shim"
       ON)

if(HUGEGPU_ENABLE_SANITIZERS)
    if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang|GNU" OR
       NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "HUGEGPU_ENABLE_SANITIZERS requires Clang or GCC")
    endif()
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

add_library(hugegpu_gate_ab STATIC
    kext/diagnostics/DiagnosticAbiValidation.cpp
    kext/diagnostics/DiagnosticEventState.cpp
    kext/diagnostics/DiagnosticProtocol.cpp
    kext/diagnostics/DiagnosticSnapshot.cpp
    kext/device/DeviceIdentity.cpp
    kext/device/IdentityRegisters.cpp
    kext/device/PciSnapshot.cpp
    kext/device/StartupController.cpp
    kext/device/StartupCleanup.cpp
    kext/device/SupportedDevices.cpp
)

target_include_directories(hugegpu_gate_ab PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(hugegpu_gate_ab PUBLIC cxx_std_17)
target_compile_options(hugegpu_gate_ab PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)

add_library(hugegpu_tools_common STATIC
    tools/common/ToolJson.cpp
    tools/common/ToolOptions.cpp
)

target_include_directories(hugegpu_tools_common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(hugegpu_tools_common PUBLIC cxx_std_17)
target_compile_options(hugegpu_tools_common PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)

# Mock-only build of the real Kext IOKit-coupled sources against the IOKit
# shim under kext/shim. This validates that the production service, adapter,
# and platform wrapper sources compile with warnings as errors and lets host
# mock tests run the real classes. It is NOT a KDK build: the shim is never
# part of the target Kext, and the KDK build uses the real headers. A result
# from this target is reported only as host-tested, never compiled.
if(HUGEGPU_BUILD_KEXT_SHIM)
    add_library(hugegpu_kext_shimmed STATIC
        kext/NvidiaGpuService.cpp
        kext/platform/KextStartupPlatform.cpp
        kext/platform/MmioRegion.cpp
        kext/platform/PciDevice.cpp
        kext/shim/Shim.cpp
    )
    target_include_directories(hugegpu_kext_shimmed PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/kext/shim
    )
    target_compile_features(hugegpu_kext_shimmed PUBLIC cxx_std_17)
    target_compile_options(hugegpu_kext_shimmed PRIVATE
        -Wall
        -Wextra
        -Werror
        -fno-exceptions
        -fno-rtti
    )
    target_link_libraries(hugegpu_kext_shimmed PUBLIC hugegpu_gate_ab)
endif()

if(HUGEGPU_BUILD_HOST_TESTS)
    enable_testing()

    foreach(test_name IN ITEMS
            DeviceStateTests
            DeviceIdentityTests
            DiagnosticAbiFuzzTests
            DiagnosticAbiTests
            DiagnosticSnapshotTests
            DiagnosticProtocolTests
            DiagnosticProtocolFuzzTests
            IdentityRegisterTests
            PciSnapshotFuzzTests
            PciSnapshotValidationTests
            StartupControllerTests
            StartupCleanupTests
            SupportedDeviceTests
            ToolJsonTests
            ToolOptionsTests)
        if(test_name MATCHES "^Startup.*Tests$")
            set(test_source tests/mock/${test_name}.cpp)
        else()
            set(test_source tests/host/${test_name}.cpp)
        endif()

        add_executable(${test_name} ${test_source})
        target_link_libraries(${test_name} PRIVATE hugegpu_gate_ab hugegpu_tools_common)
        target_compile_options(${test_name} PRIVATE
            -Wall
            -Wextra
            -Werror
            -fno-exceptions
            -fno-rtti
        )
        add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()

    add_executable(DiagnosticAbiCTests tests/host/DiagnosticAbiCTests.c)
    target_include_directories(DiagnosticAbiCTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(DiagnosticAbiCTests PRIVATE c_std_11)
    target_compile_options(DiagnosticAbiCTests PRIVATE
        -Wall
        -Wextra
        -Werror
        -pedantic-errors
    )
    add_test(NAME DiagnosticAbiCTests COMMAND DiagnosticAbiCTests)

    add_executable(ProtocolAbiCTests tests/host/ProtocolAbiCTests.c)
    target_include_directories(ProtocolAbiCTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(ProtocolAbiCTests PRIVATE c_std_11)
    target_compile_options(ProtocolAbiCTests PRIVATE
        -Wall
        -Wextra
        -Werror
        -pedantic-errors
    )
    add_test(NAME ProtocolAbiCTests COMMAND ProtocolAbiCTests)

    if(HUGEGPU_BUILD_KEXT_SHIM)
        foreach(kext_test IN ITEMS
                NvidiaGpuServiceTests
                PciDeviceTests
                MmioRegionTests)
            add_executable(${kext_test} tests/mock/${kext_test}.cpp)
            target_link_libraries(${kext_test} PRIVATE hugegpu_kext_shimmed)
            target_compile_options(${kext_test} PRIVATE
                -Wall
                -Wextra
                -Werror
                -fno-exceptions
                -fno-rtti
            )
            add_test(NAME ${kext_test} COMMAND ${kext_test})
        endforeach()
    endif()

    foreach(tool_name IN ITEMS
            gpu-lifecycle-test
            gpu-pci-snapshot
            gpu-bar0-identity)
        add_executable(${tool_name} tools/${tool_name}/main.cpp)
        target_link_libraries(${tool_name} PRIVATE hugegpu_tools_common)
        target_include_directories(${tool_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        target_compile_options(${tool_name} PRIVATE
            -Wall
            -Wextra
            -Werror
            -fno-exceptions
            -fno-rtti
        )
        add_test(
            NAME ${tool_name}-deferred
            COMMAND ${CMAKE_COMMAND}
                -DTOOL=$<TARGET_FILE:${tool_name}>
                -DTOOL_NAME=${tool_name}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/host/DeferredToolTests.cmake
        )
    endforeach()
endif()
