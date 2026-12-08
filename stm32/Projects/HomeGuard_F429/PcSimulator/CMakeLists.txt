cmake_minimum_required(VERSION 3.21)
project(HomeGuardLvglSimulator LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON)

option(HOMEGUARD_PERF_MONITOR "Enable LVGL SysMon and HomeGuard perf monitor" ON)
option(HOMEGUARD_MEM_MONITOR "Enable LVGL memory monitor overlay" ON)
option(HOMEGUARD_BUTTON_FEEDBACK_ANIM "Enable 120ms button release ease-out animation" ON)

if(HOMEGUARD_PERF_MONITOR)
    set(_hg_perf_def 1)
else()
    set(_hg_perf_def 0)
endif()
if(HOMEGUARD_MEM_MONITOR)
    set(_hg_mem_def 1)
else()
    set(_hg_mem_def 0)
endif()
if(HOMEGUARD_BUTTON_FEEDBACK_ANIM)
    set(_hg_anim_def 1)
else()
    set(_hg_anim_def 0)
endif()

find_package(SDL2 CONFIG REQUIRED
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/deps/SDL2-2.32.10/cmake")
add_subdirectory(upstream/lvgl)
target_include_directories(lvgl PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(lvgl PUBLIC
    HOMEGUARD_PERF_MONITOR=${_hg_perf_def}
    HOMEGUARD_MEM_MONITOR=${_hg_mem_def})
target_link_libraries(lvgl PUBLIC SDL2::SDL2)

if(MSVC)
    target_compile_options(lvgl PRIVATE /MP /utf-8)
    target_compile_options(lvgl_demos PRIVATE /MP /utf-8)
endif()

add_executable(HomeGuard_LVGL_SDL2 WIN32
    windows_widgets.c
    homeguard_ui.c
    homeguard_assets.c)
target_compile_definitions(HomeGuard_LVGL_SDL2 PRIVATE
    HOMEGUARD_BUTTON_FEEDBACK_ANIM=${_hg_anim_def})
if(MSVC)
    target_compile_options(HomeGuard_LVGL_SDL2 PRIVATE /utf-8 /W3)
endif()
target_link_libraries(HomeGuard_LVGL_SDL2 PRIVATE SDL2::SDL2main lvgl::demos)
add_custom_command(TARGET HomeGuard_LVGL_SDL2 POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:HomeGuard_LVGL_SDL2>")
