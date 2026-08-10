# SPDX-License-Identifier: GPL-2.0-only

if(NOT DEFINED TOOL OR NOT DEFINED TOOL_NAME)
    message(FATAL_ERROR "TOOL and TOOL_NAME are required")
endif()

execute_process(
    COMMAND "${TOOL}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)

if(NOT result EQUAL 2)
    message(FATAL_ERROR "${TOOL_NAME} returned ${result}, expected 2")
endif()

string(STRIP "${output}" output)
string(JSON reportedTool GET "${output}" tool)
string(JSON status GET "${output}" status)
string(JSON hardwareAccess GET "${output}" hardware_access)

if(NOT reportedTool STREQUAL TOOL_NAME)
    message(FATAL_ERROR "${TOOL_NAME} reported tool name ${reportedTool}")
endif()
if(NOT status STREQUAL "deferred")
    message(FATAL_ERROR "${TOOL_NAME} reported status ${status}")
endif()
if(hardwareAccess)
    message(FATAL_ERROR "${TOOL_NAME} reported hardware access")
endif()
if(NOT error MATCHES "deferred")
    message(FATAL_ERROR "${TOOL_NAME} did not explain its deferred status")
endif()

execute_process(
    COMMAND "${TOOL}" --help
    RESULT_VARIABLE help_result
    OUTPUT_VARIABLE help_output
    ERROR_VARIABLE help_error
)

if(NOT help_result EQUAL 0)
    message(FATAL_ERROR "${TOOL_NAME} --help returned ${help_result}, expected 0")
endif()

if(NOT help_output MATCHES "Usage:")
    message(FATAL_ERROR "${TOOL_NAME} --help did not print usage")
endif()
