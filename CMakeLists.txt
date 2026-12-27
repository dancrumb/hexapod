# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(hexapod C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(hexapod src/hexapod.c
    src/pins.h
    src/utils/clamp.c
    src/utils/clamp.h
    src/joints.c
    src/joints.h
    src/utils/stack.c
    src/utils/stack.h
    src/utils/queue.c
    src/utils/queue.h
    src/utils/double-link-list.c
    src/utils/double-link-list.h
    src/fiber_queue.c
    src/fiber_queue.h
    src/fibers/move_leg.c
    src/fibers/move_leg.h
    src/fibers/console.h
    src/fibers/console.c
    src/servo_pulses.c
    src/servo_pulses.h
    src/uart_dma.h
    src/uart_dma.c
    src/shift_register/shift_register.c
    src/shift_register/shift_register.h
    src/state_machine/uart_state_machine.c
    src/state_machine/uart_state_machine.h
    src/state_machine/uart_states.c
    src/state_machine/uart_states.h
    src/fibers/uart_input.c
    src/fibers/uart_input.h
    src/fibers/dump.c
    src/fibers/dump.h
    src/fibers/battery.c
    src/fibers/battery.h
    src/eeprom.c
    src/eeprom.h
    src/servo_config.c
    src/servo_config.h
    src/errors.c
    src/errors.h
    src/calibration.c
    src/calibration.h
    src/events/events.c
    src/events/events.h
    src/utils/reset_chip.h
    src/utils/reset_chip.c
    )

pico_generate_pio_header(hexapod ${CMAKE_CURRENT_LIST_DIR}/src/shift_register/shift_register.pio)

pico_set_program_name(hexapod "hexapod")
pico_set_program_version(hexapod "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(hexapod 1)
pico_enable_stdio_usb(hexapod 0)

# Add the standard library to the build
target_link_libraries(hexapod
        pico_stdlib hardware_dma hardware_i2c hardware_pio hardware_adc)

# Add the malloc library to the build
target_link_libraries(hexapod
        pico_malloc)
        
target_compile_definitions(hexapod PRIVATE
    PICO_BOOTSEL_VIA_DOUBLE_RESET_TIMEOUT_MS=500
)
target_link_libraries(hexapod
        pico_bootsel_via_double_reset)
        
        
# Headers are included by their path under src/
target_include_directories(hexapod PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src
)

pico_add_extra_outputs(hexapod)

# Host (PC) unit tests. The project in test/ is built with the host compiler
# (not the ARM toolchain) as a sub-build, and its tests are pulled into this
# project's CTest so CMake Tools' Test Explorer can run them.
option(HEXAPOD_HOST_TESTS "Build and register host unit tests" ON)
if(HEXAPOD_HOST_TESTS)
    include(ExternalProject)
    set(HOST_TEST_BINARY_DIR ${CMAKE_BINARY_DIR}/host-tests)
    ExternalProject_Add(host_tests
        SOURCE_DIR      ${CMAKE_CURRENT_LIST_DIR}/test
        BINARY_DIR      ${HOST_TEST_BINARY_DIR}
        CMAKE_ARGS      -DCMAKE_BUILD_TYPE=Debug
        INSTALL_COMMAND ""
        BUILD_ALWAYS    ON
    )

    enable_testing()
    # ctest -T (used by CMake Tools' Test Explorer) warns if this dashboard config is missing.
    file(TOUCH ${CMAKE_BINARY_DIR}/DartConfiguration.tcl)
    # Include the sub-build's test list (once it exists), so tests added in
    # test/CMakeLists.txt show up here without being listed twice.
    set(_host_ctest_include ${CMAKE_BINARY_DIR}/host-tests-include.cmake)
    file(WRITE ${_host_ctest_include}
        "if(EXISTS \"${HOST_TEST_BINARY_DIR}/CTestTestfile.cmake\")\n"
        "  include(\"${HOST_TEST_BINARY_DIR}/CTestTestfile.cmake\")\n"
        "endif()\n")
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES ${_host_ctest_include})

    # Test coverage (needs lcov). CMake Tools builds coverage_reset before "Run
    # Tests with Coverage" and coverage_report after it, then shows the report
    # in the editor. The target names and report path are in .vscode/settings.json.
    add_custom_target(coverage_reset
        COMMAND lcov --quiet --zerocounters --directory ${HOST_TEST_BINARY_DIR}
        VERBATIM)
    add_dependencies(coverage_reset host_tests)

    # The report also lists the files no test runs. To find out which lines they
    # have, compile the firmware's sources again with -ftest-coverage. It's a
    # separate target, built only for the report, as the flag can change the
    # generated code. hexapod is built first, for its generated PIO header.
    get_target_property(_firmware_sources hexapod SOURCES)
    list(FILTER _firmware_sources INCLUDE REGEX "^src/.*\\.c$")
    add_library(coverage_lines OBJECT EXCLUDE_FROM_ALL ${_firmware_sources})
    target_include_directories(coverage_lines PRIVATE $<TARGET_PROPERTY:hexapod,INCLUDE_DIRECTORIES>)
    target_compile_definitions(coverage_lines PRIVATE $<TARGET_PROPERTY:hexapod,COMPILE_DEFINITIONS>)
    target_compile_options(coverage_lines PRIVATE -ftest-coverage)
    set_target_properties(coverage_lines PROPERTIES EXPORT_COMPILE_COMMANDS OFF)
    add_dependencies(coverage_lines hexapod)

    string(REGEX REPLACE "gcc(\\.exe)?$" "gcov\\1" _firmware_gcov ${CMAKE_C_COMPILER})
    add_custom_target(coverage_report
        COMMAND bash ${CMAKE_CURRENT_LIST_DIR}/scripts/coverage.sh
                ${HOST_TEST_BINARY_DIR} ${CMAKE_BINARY_DIR}/CMakeFiles/coverage_lines.dir
                ${_firmware_gcov} ${CMAKE_BINARY_DIR}/coverage.info
        VERBATIM)
    add_dependencies(coverage_report coverage_lines)
endif()

