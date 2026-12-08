cmake_minimum_required(VERSION 3.21)
project(HomeGuardUiValidation LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON)
set(LV_CONF_BUILD_DISABLE_DEMOS ON)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON)

set(SHARED_SIM "${CMAKE_CURRENT_SOURCE_DIR}/../../stm32/Projects/HomeGuard_F429/PcSimulator")
find_package(SDL2 CONFIG REQUIRED HINTS "${SHARED_SIM}/deps/SDL2-2.32.10/cmake")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_subdirectory("${SHARED_SIM}/upstream/lvgl" lvgl)
target_include_directories(lvgl PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(lvgl PUBLIC SDL2::SDL2)
if(MSVC)
    target_compile_options(lvgl PRIVATE /MP /utf-8)
endif()

set(ART_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/home_art.c")
add_custom_command(OUTPUT "${ART_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/prepare_art.py" "${ART_SOURCE}"
    DEPENDS prepare_art.py ../DoorAnimation/entryway-background.png
            ../DoorAnimation/build_preview.py ../DoorAnimation/build_system_preview.py
    VERBATIM)
add_executable(HomeGuard_UI_Validation WIN32 main.c "${ART_SOURCE}")
target_link_libraries(HomeGuard_UI_Validation PRIVATE SDL2::SDL2main lvgl::lvgl)
if(MSVC)
    target_compile_options(HomeGuard_UI_Validation PRIVATE /utf-8 /W3)
endif()
add_custom_command(TARGET HomeGuard_UI_Validation POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:HomeGuard_UI_Validation>")

