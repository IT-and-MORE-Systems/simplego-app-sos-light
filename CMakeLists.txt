# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
# On the SimpleGo Phone this folder is an ESP-IDF component (the Phone's
# component manager brings it in); on a PC it is a project of its own.
if(ESP_PLATFORM)
    include(${CMAKE_CURRENT_LIST_DIR}/phone/component.cmake)
    return()
endif()

cmake_minimum_required(VERSION 3.16)
project(simplego_app_sos_light VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(SOS_BUILD_TESTS "Build the PC tests of the core" ON)
option(SOS_BUILD_UI "Build the LVGL UI and the PNG renderer (fetches LVGL 9.6.0)" ON)

# the C library's maths, a library of its own on Unix
if(UNIX)
    set(SOS_MATH m)
endif()

# ---- core: portable C11, no allocation, no platform headers ---------------
add_library(sos_core STATIC
    core/src/sos_morse.c
    core/src/sos_player.c
    core/src/sos_app.c
    core/src/sos_film.c
    core/src/sos_saved.c
    core/src/sos_i18n.c)
target_include_directories(sos_core PUBLIC core/include)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(sos_core PRIVATE -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror)
endif()

if(SOS_BUILD_TESTS)
    enable_testing()
    add_executable(sos_tests
        tests/test_main.c tests/test_util.c tests/fake_host.c
        tests/test_morse.c tests/test_timing.c tests/test_flash.c
        tests/test_player.c tests/test_profiles.c tests/test_app.c tests/test_i18n.c tests/test_translit.c
        tests/test_end.c tests/test_film.c tests/test_saved.c tests/test_light.c)
    target_link_libraries(sos_tests PRIVATE sos_core ${SOS_MATH})
    target_compile_definitions(sos_tests PRIVATE __USE_MINGW_ANSI_STDIO=1
        SOS_VECTOR_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/vectors")
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(sos_tests PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME core COMMAND sos_tests --table ${CMAKE_BINARY_DIR}/test-table.md)
endif()

if(SOS_BUILD_UI)
    add_subdirectory(ui)
    add_subdirectory(ports/pc)
endif()
