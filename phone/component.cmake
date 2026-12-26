# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (c) 2026 IT and More Systems (SimpleGo)
#
# SOS Light as a component of the SimpleGo Phone. The host says which of its
# own fonts the App may use in place of its copies (the same Inter, sizes and
# characters): build property SG_APP_HOST_FONTS, "inter_400_13;...".

set(_root "${CMAKE_CURRENT_LIST_DIR}/..")
get_filename_component(_root "${_root}" ABSOLUTE)

set(_srcs
    "${_root}/core/src/sos_morse.c"
    "${_root}/core/src/sos_player.c"
    "${_root}/core/src/sos_app.c"
    "${_root}/core/src/sos_film.c"
    "${_root}/core/src/sos_saved.c"
    "${_root}/core/src/sos_i18n.c"
    "${_root}/ui/sos_ui.c"
    "${_root}/ui/sos_panel.c"
    "${_root}/ui/sos_stage.c"
    "${_root}/ui/sos_lens.c"
    "${_root}/ui/sos_row.c"
    "${_root}/ui/sos_ruler.c"
    "${_root}/ui/sos_draw.c"
    "${_root}/phone/sos_phone.c")
idf_build_get_property(_target IDF_TARGET)
if(_target STREQUAL "esp32p4")
    list(APPEND _srcs "${_root}/phone/sos_pie.S")
endif()

# the App's own pictures; the Dock's are the PC's copy of the host's Dock
file(GLOB _images "${_root}/ui/images/sos_img_*.c" "${_root}/ui/images/sos_lens_data.c")
list(FILTER _images EXCLUDE REGEX "sos_img_dock_")
file(GLOB _fonts "${_root}/ui/fonts/sos_font_*.c")

set(_defs SOS_NO_DOCK_MOCK)
idf_build_get_property(_host_fonts SG_APP_HOST_FONTS)
foreach(_f IN LISTS _host_fonts)
    set(_own "${_root}/ui/fonts/sos_font_${_f}.c")
    if(_own IN_LIST _fonts)
        list(REMOVE_ITEM _fonts "${_own}")
        list(APPEND _defs "sos_font_${_f}=ui_font_${_f}")
    endif()
endforeach()

set(_all ${_srcs} ${_images} ${_fonts})
# the Phone may be built without this App (CONFIG_SIMPLEGO_APP_SOS_LIGHT)
if(NOT CMAKE_BUILD_EARLY_EXPANSION AND NOT CONFIG_SIMPLEGO_APP_SOS_LIGHT)
    set(_all)
endif()

idf_component_register(
    SRCS ${_all}
    INCLUDE_DIRS "${_root}/phone/include"
    PRIV_INCLUDE_DIRS "${_root}/core/include" "${_root}/ui/fonts" "${_root}/ui/images"
    REQUIRES sg_app_sdk
    PRIV_REQUIRES lvgl__lvgl heap)

if(_all)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ${_defs})
endif()
