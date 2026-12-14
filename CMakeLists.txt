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

add_executable(hexapod hexapod.c 
    pins.h
    utils/clamp.c
    utils/clamp.h
    joints.c
    joints.h
    utils/stack.c
    utils/stack.h
    utils/queue.c
    utils/queue.h
    utils/double-link-list.c
    utils/double-link-list.h
    fiber_queue.c
    fiber_queue.h
    fibers/move_leg.c
    fibers/move_leg.h
    fibers/console.h
    fibers/console.c
    servo_pulses.c
    servo_pulses.h
    uart_dma.h
    uart_dma.c
    shift_register/shift_register.c
    shift_register/shift_register.h
    state_machine/uart_state_machine.c
    state_machine/uart_state_machine.h
    state_machine/uart_states.c
    state_machine/uart_states.h
    fibers/uart_input.c
    fibers/uart_input.h
    fibers/dump.c
    fibers/dump.h
    eeprom.c
    eeprom.h

    )

pico_generate_pio_header(hexapod ${CMAKE_CURRENT_LIST_DIR}/shift_register/shift_register.pio)

pico_set_program_name(hexapod "hexapod")
pico_set_program_version(hexapod "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(hexapod 1)
pico_enable_stdio_usb(hexapod 0)

# Add the standard library to the build
target_link_libraries(hexapod
        pico_stdlib hardware_dma hardware_i2c hardware_pio)

# Add the malloc library to the build
target_link_libraries(hexapod
        pico_malloc)
        
target_compile_definitions(hexapod PRIVATE
    PICO_BOOTSEL_VIA_DOUBLE_RESET_TIMEOUT_MS=500
)
target_link_libraries(hexapod
        pico_bootsel_via_double_reset)
        
        
# Add the standard include files to the build
target_include_directories(hexapod PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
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
endif()

