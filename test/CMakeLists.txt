# Host (PC) unit tests, using cmocka. Separate from the top-level Pico build,
# which cross-compiles with the ARM toolchain.
#
#   cmake -S test -B build-host
#   cmake --build build-host
#   ctest --test-dir build-host --output-on-failure

cmake_minimum_required(VERSION 3.14)
project(hexapod_host_tests C)

set(CMAKE_C_STANDARD 11)          # gnu11, matching the Pico build
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Use an installed cmocka 2.x if there is one (e.g. dnf install libcmocka-devel),
# otherwise download and build a pinned release.
find_package(cmocka 2.0 CONFIG QUIET)
if(cmocka_FOUND)
    message(STATUS "Using installed cmocka ${cmocka_VERSION}")
else()
    message(STATUS "cmocka not installed; fetching cmocka 2.0.2")
    include(FetchContent)
    FetchContent_Declare(cmocka
        URL      https://cmocka.org/files/2.0/cmocka-2.0.2.tar.xz
        URL_HASH SHA256=39f92f366bdf3f1a02af4da75b4a5c52df6c9f7e736c7d65de13283f9f0ef416
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(WITH_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(UNIT_TESTING OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(cmocka)
endif()

set(SRC_DIR "${CMAKE_CURRENT_LIST_DIR}/../src")

# add_host_test(<name> <test source> <sources...>)
# Each source is a path under src/, or under test/ if it starts with stubs/.
function(add_host_test name test_source)
    add_executable(${name} "${CMAKE_CURRENT_LIST_DIR}/${test_source}"
        "${CMAKE_CURRENT_LIST_DIR}/stubs/pico_host.c")   # clock and GPIO state for the stubs
    foreach(src IN LISTS ARGN)
        if(src MATCHES "^stubs/")
            target_sources(${name} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/${src}")
        else()
            target_sources(${name} PRIVATE "${SRC_DIR}/${src}")
        endif()
    endforeach()
    target_include_directories(${name} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/stubs"   # host stand-ins for pico/*.h
        "${SRC_DIR}"
    )
    target_link_libraries(${name} PRIVATE cmocka::cmocka m)
    # Route malloc/free through cmocka so each test fails if it leaks memory.
    # (Deprecated in cmocka 2.0 in favour of AddressSanitizer, which needs the
    # libasan package installed.)
    target_compile_definitions(${name} PRIVATE UNIT_TESTING ALLOCATION_TESTING)
    # Record which lines run, for the coverage targets in the top-level CMakeLists.txt
    target_compile_options(${name} PRIVATE --coverage)
    target_link_options(${name} PRIVATE --coverage)
endfunction()

add_host_test(test_joints test_joints.c joints.c)

add_host_test(test_double_link_list test_double_link_list.c utils/double-link-list.c)

add_host_test(test_fiber_queue test_fiber_queue.c fiber_queue.c utils/double-link-list.c)

add_host_test(test_stack test_stack.c utils/stack.c)

add_host_test(test_queue test_queue.c utils/queue.c)

add_host_test(test_move_leg test_move_leg.c fibers/move_leg.c fiber_queue.c utils/double-link-list.c servo_pulses.c stubs/shift_register_host.c)

add_host_test(test_servo_pulses test_servo_pulses.c servo_pulses.c stubs/shift_register_host.c)

add_host_test(test_dump test_dump.c fibers/dump.c fibers/battery.c fibers/move_leg.c fiber_queue.c utils/double-link-list.c utils/stack.c
    state_machine/uart_state_machine.c state_machine/uart_states.c servo_pulses.c stubs/shift_register_host.c
    calibration.c servo_config.c errors.c eeprom.c stubs/i2c_host.c stubs/reset_chip_host.c)

add_host_test(test_calibration test_calibration.c calibration.c servo_config.c errors.c eeprom.c stubs/i2c_host.c fibers/move_leg.c
    fiber_queue.c utils/double-link-list.c utils/stack.c fibers/dump.c fibers/battery.c
    state_machine/uart_state_machine.c state_machine/uart_states.c servo_pulses.c stubs/shift_register_host.c
    stubs/reset_chip_host.c)

add_host_test(test_clamp test_clamp.c utils/clamp.c)

add_host_test(test_eeprom test_eeprom.c eeprom.c stubs/i2c_host.c)

add_host_test(test_servo_config test_servo_config.c servo_config.c eeprom.c errors.c stubs/i2c_host.c)

add_host_test(test_errors test_errors.c errors.c)

add_host_test(test_battery test_battery.c fibers/battery.c errors.c fiber_queue.c utils/double-link-list.c)

add_host_test(test_events test_events.c events/events.c utils/double-link-list.c utils/queue.c)

enable_testing()
add_test(NAME joints COMMAND test_joints)
add_test(NAME double_link_list COMMAND test_double_link_list)
add_test(NAME fiber_queue COMMAND test_fiber_queue)
add_test(NAME stack COMMAND test_stack)
add_test(NAME queue COMMAND test_queue)
add_test(NAME move_leg COMMAND test_move_leg)
add_test(NAME dump COMMAND test_dump)
add_test(NAME clamp COMMAND test_clamp)
add_test(NAME servo_pulses COMMAND test_servo_pulses)
add_test(NAME eeprom COMMAND test_eeprom)
add_test(NAME servo_config COMMAND test_servo_config)
add_test(NAME errors COMMAND test_errors)
add_test(NAME calibration COMMAND test_calibration)
add_test(NAME events COMMAND test_events)
add_test(NAME battery COMMAND test_battery)
