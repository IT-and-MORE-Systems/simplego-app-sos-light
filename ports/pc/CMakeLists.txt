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
    set_tests_properties(ui_scenario PROPERTIES FIXTURES_SETUP shots)

    # the mock Dock measured against the Dock reference, if Python with numpy
    # and Pillow is there (tools/check_dock.py)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy, PIL"
            RESULT_VARIABLE SOS_PY_IMPORT OUTPUT_QUIET ERROR_QUIET)
        if(SOS_PY_IMPORT EQUAL 0)
            add_test(NAME dock_values
                COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_dock.py
                        ${CMAKE_BINARY_DIR}/shots ${CMAKE_BINARY_DIR}/dockcheck)
            set_tests_properties(dock_values PROPERTIES FIXTURES_REQUIRED shots)
        else()
            message(STATUS "numpy or Pillow missing: the dock_values test is not added")
        endif()
    endif()
endif()
