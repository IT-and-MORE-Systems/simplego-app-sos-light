# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
add_executable(sos_render render_main.c ${CMAKE_SOURCE_DIR}/tests/fake_host.c)
target_link_libraries(sos_render PRIVATE sos_ui)
target_include_directories(sos_render PRIVATE ${CMAKE_SOURCE_DIR}/tests ${SOS_LVGL_SRC}/src/libs/lodepng)
target_compile_definitions(sos_render PRIVATE __USE_MINGW_ANSI_STDIO=1)

if(SOS_BUILD_TESTS)
    # renders every screen, drives the real UI with synthetic touches and
    # fails if a gesture does not do what the design says
    add_test(NAME ui_scenario
        COMMAND sos_render ${CMAKE_BINARY_DIR}/shots)
endif()
