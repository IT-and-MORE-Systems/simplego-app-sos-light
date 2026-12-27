# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
include(FetchContent)

# LVGL 9.6.0: the version the Phone firmware locks (dependencies.lock).
set(LV_BUILD_CONF_PATH ${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h CACHE PATH "" FORCE)
set(LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG        v9.6.0
    GIT_SHALLOW    TRUE)
# a local copy can be used instead: -DFETCHCONTENT_SOURCE_DIR_LVGL=/path/to/lvgl
FetchContent_MakeAvailable(lvgl)

file(GLOB SOS_FONT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/fonts/*.c)
file(GLOB SOS_IMAGE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/images/*.c)

add_library(sos_ui STATIC
    sos_ui.c
    sos_panel.c
    sos_stage.c
    sos_lens.c
    sos_row.c
    sos_ruler.c
    sos_draw.c
    sos_dock_mock.c
    ${SOS_FONT_SOURCES}
    ${SOS_IMAGE_SOURCES})
target_include_directories(sos_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/fonts ${CMAKE_CURRENT_SOURCE_DIR}/images)
target_link_libraries(sos_ui PUBLIC sos_core lvgl ${SOS_MATH})
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # our own code is held to the core's rules; the generated fonts and images are not
    set_source_files_properties(sos_ui.c sos_panel.c sos_stage.c sos_lens.c sos_row.c sos_ruler.c sos_draw.c sos_dock_mock.c
        PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
endif()
set(SOS_LVGL_SRC ${lvgl_SOURCE_DIR} PARENT_SCOPE)
