cmake_minimum_required(VERSION 3.24)

project(serial_atmega_json_tests
    DESCRIPTION "Separate host build for unit tests and static checks"
    LANGUAGES C
)

include(CTest)

option(ENABLE_GCC_ANALYZER "Enable GCC -fanalyzer static analysis check" ON)
option(ENABLE_CPPCHECK "Enable cppcheck static analysis check when a working installation is found" ON)
option(ENABLE_HOST_APP_CHECKS "Enable Python host-app tests and syntax checks in CTest" ON)
option(STRICT_TEST_WARNINGS "Treat compiler warnings in test files as errors" ON)

get_filename_component(FW_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(MOCKS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/mocks")

# Match ATmega/XC8 char signedness (-funsigned-char in cmake/.../rule.cmake).
set(FW_HOST_COMPILE_OPTIONS "")
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    list(APPEND FW_HOST_COMPILE_OPTIONS
        -funsigned-char
        -fno-common
        -Wall
        -Wextra
        -g
        -O0
    )
elseif(MSVC)
    list(APPEND FW_HOST_COMPILE_OPTIONS /J /W4)
endif()

set(FW_CHECK_SOURCES
    "${FW_ROOT}/controller.c"
    "${FW_ROOT}/model.c"
    "${FW_ROOT}/view.c"
    "${FW_ROOT}/usart.c"
    "${FW_ROOT}/main.c"
)

function(add_firmware_test target_name labels test_source)
    set(extra_sources ${ARGN})
    add_executable(${target_name} "${test_source}" ${extra_sources})
    target_include_directories(${target_name}
        BEFORE PRIVATE
            "${MOCKS_DIR}"
    )
    target_include_directories(${target_name}
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}"
            "${FW_ROOT}"
    )
    target_compile_options(${target_name} PRIVATE ${FW_HOST_COMPILE_OPTIONS})
    target_compile_definitions(${target_name} PRIVATE UNIT_TEST=1)

    if(STRICT_TEST_WARNINGS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        set_source_files_properties("${test_source}" PROPERTIES COMPILE_OPTIONS "-Werror")
    endif()

    add_test(NAME ${target_name} COMMAND $<TARGET_FILE:${target_name}>)
    set_tests_properties(${target_name} PROPERTIES LABELS "${labels}")
endfunction()

# --- Firmware C unit tests ---------------------------------------------------

add_firmware_test(test_model "unit;firmware"
    unit/test_model.c
    "${FW_ROOT}/model.c"
    "${MOCKS_DIR}/avr_mocks.c"
)

add_firmware_test(test_view "unit;firmware"
    unit/test_view.c
    "${FW_ROOT}/view.c"
    "${MOCKS_DIR}/avr_mocks.c"
)

add_firmware_test(test_usart "unit;firmware"
    unit/test_usart.c
    "${FW_ROOT}/usart.c"
    "${MOCKS_DIR}/avr_mocks.c"
)

add_firmware_test(test_controller "unit;firmware"
    unit/test_controller.c
    "${FW_ROOT}/controller.c"
    "${FW_ROOT}/model.c"
    "${MOCKS_DIR}/avr_mocks.c"
    "${MOCKS_DIR}/usart_mock.c"
)

# --- Firmware MVC integration test (controller -> model -> view registers) ---

add_firmware_test(test_integration "integration;firmware"
    unit/test_integration.c
    "${FW_ROOT}/controller.c"
    "${FW_ROOT}/model.c"
    "${FW_ROOT}/view.c"
    "${MOCKS_DIR}/avr_mocks.c"
    "${MOCKS_DIR}/usart_mock.c"
)

# --- Static analysis check (GCC -fanalyzer) ----------------------------------

if(ENABLE_GCC_ANALYZER AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
    set(GCC_ANALYZER_ARGS
        -fsyntax-only
        -fanalyzer
        -funsigned-char
        -fno-common
        -Wall
        -Wextra
        -Werror=implicit-function-declaration
        -Werror=return-type
        -I "${MOCKS_DIR}"
        -I "${FW_ROOT}"
        ${FW_CHECK_SOURCES}
    )

    add_custom_target(check-analyzer
        COMMAND "${CMAKE_C_COMPILER}" ${GCC_ANALYZER_ARGS}
        WORKING_DIRECTORY "${FW_ROOT}"
        COMMENT "Running GCC static analyzer (-fanalyzer) on firmware sources"
        USES_TERMINAL
    )

    add_test(
        NAME check_gcc_analyzer
        COMMAND "${CMAKE_C_COMPILER}" ${GCC_ANALYZER_ARGS}
        WORKING_DIRECTORY "${FW_ROOT}"
    )
    set_tests_properties(check_gcc_analyzer PROPERTIES LABELS "check;static-analysis")
endif()

# --- Optional static analysis check (cppcheck) -------------------------------

if(ENABLE_CPPCHECK)
    find_program(CPPCHECK_EXECUTABLE NAMES cppcheck)
    if(CPPCHECK_EXECUTABLE)
        # Verify cppcheck can locate its std.cfg library before registering it.
        # (Some bundled MinGW/Strawberry builds hardcode an unavailable FILESDIR.)
        execute_process(
            COMMAND "${CPPCHECK_EXECUTABLE}" --quiet --suppress=missingIncludeSystem "${MOCKS_DIR}/xc.h"
            RESULT_VARIABLE CPPCHECK_PROBE_RESULT
            OUTPUT_QUIET
            ERROR_VARIABLE CPPCHECK_PROBE_ERR
        )
        if(CPPCHECK_PROBE_RESULT EQUAL 0)
            set(CPPCHECK_ARGS
                --enable=warning,performance,portability
                --inline-suppr
                --suppress=missingIncludeSystem
                --std=c11
                -I "${MOCKS_DIR}"
                -I "${FW_ROOT}"
                --error-exitcode=1
                ${FW_CHECK_SOURCES}
            )

            add_custom_target(check-cppcheck
                COMMAND "${CPPCHECK_EXECUTABLE}" ${CPPCHECK_ARGS}
                WORKING_DIRECTORY "${FW_ROOT}"
                COMMENT "Running cppcheck static analysis on firmware sources"
                USES_TERMINAL
            )

            add_test(
                NAME check_cppcheck
                COMMAND "${CPPCHECK_EXECUTABLE}" ${CPPCHECK_ARGS}
                WORKING_DIRECTORY "${FW_ROOT}"
            )
            set_tests_properties(check_cppcheck PROPERTIES LABELS "check;static-analysis")
        else()
            message(STATUS "Found cppcheck (${CPPCHECK_EXECUTABLE}), but its library configuration failed to load; skipping check_cppcheck.")
        endif()
    else()
        message(STATUS "cppcheck not found; skipping check_cppcheck target")
    endif()
endif()

# --- Python host-app checks --------------------------------------------------

if(ENABLE_HOST_APP_CHECKS AND EXISTS "${FW_ROOT}/host-app")
    set(HOST_APP_DIR "${FW_ROOT}/host-app")
    set(HOST_APP_PYTHON "")

    if(EXISTS "${HOST_APP_DIR}/.venv/Scripts/python.exe")
        set(HOST_APP_PYTHON "${HOST_APP_DIR}/.venv/Scripts/python.exe")
    elseif(EXISTS "${HOST_APP_DIR}/.venv/bin/python")
        set(HOST_APP_PYTHON "${HOST_APP_DIR}/.venv/bin/python")
    else()
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(Python3_FOUND)
            set(HOST_APP_PYTHON "${Python3_EXECUTABLE}")
        endif()
    endif()

    if(HOST_APP_PYTHON)
        add_test(
            NAME check_host_app_syntax
            COMMAND "${HOST_APP_PYTHON}" -m compileall -q app tests
            WORKING_DIRECTORY "${HOST_APP_DIR}"
        )
        set_tests_properties(check_host_app_syntax PROPERTIES LABELS "check;host-app")

        add_test(
            NAME test_host_app
            COMMAND "${HOST_APP_PYTHON}" -m unittest discover -s tests -v
            WORKING_DIRECTORY "${HOST_APP_DIR}"
        )
        set_tests_properties(test_host_app PROPERTIES LABELS "unit;host-app")
    else()
        message(STATUS "Python interpreter not found; skipping host-app checks")
    endif()
endif()

# Convenience target to run all tests and checks from any generator/IDE
add_custom_target(run-checks
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure
    DEPENDS
        test_model
        test_view
        test_usart
        test_controller
        test_integration
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Running all unit tests and checks via CTest"
    USES_TERMINAL
)
