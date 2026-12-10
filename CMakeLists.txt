cmake_minimum_required(VERSION 3.16)

project(OsakaSimulatorRecomp
    VERSION 1.0.1
    DESCRIPTION "Native Linux/Windows port of Osaka Simulator (tsu_han.exe)"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(OSAKA_BUILD_TOOLS "Build auxiliary inspection/extraction tools" ON)
option(OSAKA_BUILD_TESTS "Build automated tests" ON)
option(OSAKA_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

add_library(osaka_warnings INTERFACE)
if(MSVC)
    target_compile_options(osaka_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(osaka_warnings INTERFACE -Wall -Wextra -Wpedantic)
    if(OSAKA_ENABLE_SANITIZERS)
        target_compile_options(osaka_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(osaka_warnings INTERFACE -fsanitize=address,undefined)
    endif()
endif()

add_library(osaka_assets STATIC
    src/assets/bin_manifest.cpp
    src/assets/bin_archive.cpp
)

target_include_directories(osaka_assets
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(osaka_assets
    PRIVATE
        osaka_warnings
)

add_library(osaka_hg STATIC
    src/hg/hg_loader.cpp
)

target_include_directories(osaka_hg
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(osaka_hg
    PRIVATE
        osaka_warnings
)

add_library(osaka_render STATIC
    src/render/gl_loader.cpp
    src/render/tga_loader.cpp
    src/render/hg_shaders.cpp
    src/render/hg_renderer.cpp
)

target_include_directories(osaka_render
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(TARGET SDL2::SDL2)
    target_link_libraries(osaka_render PUBLIC SDL2::SDL2)
else()
    target_include_directories(osaka_render PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(osaka_render PUBLIC ${SDL2_LIBRARIES})
endif()

target_link_libraries(osaka_render
    PUBLIC
        osaka_assets
        osaka_hg
        OpenGL::GL
    PRIVATE
        osaka_warnings
)

add_library(osaka_platform STATIC
    src/platform/config.cpp
    src/platform/data_dir.cpp
    src/platform/save_data.cpp
    src/platform/clock.cpp
    src/platform/input.cpp
    src/platform/clipper.cpp
    src/platform/window.cpp
)

target_include_directories(osaka_platform
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(TARGET SDL2::SDL2)
    target_link_libraries(osaka_platform PUBLIC SDL2::SDL2)
else()
    target_include_directories(osaka_platform PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(osaka_platform PUBLIC ${SDL2_LIBRARIES})
endif()

target_link_libraries(osaka_platform
    PUBLIC
        osaka_assets
    PRIVATE
        osaka_warnings
)

add_library(osaka_audio STATIC
    src/audio/wav_decoder.cpp
    src/audio/sound_manager.cpp
)

target_include_directories(osaka_audio
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(TARGET SDL2::SDL2)
    target_link_libraries(osaka_audio PUBLIC SDL2::SDL2)
else()
    target_include_directories(osaka_audio PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(osaka_audio PUBLIC ${SDL2_LIBRARIES})
endif()

target_link_libraries(osaka_audio
    PUBLIC
        osaka_assets
        osaka_platform
    PRIVATE
        osaka_warnings
)

add_library(osaka_engine STATIC
    src/engine/cloth_dynamics.cpp
    src/engine/camera.cpp
    src/engine/raycast.cpp
)

target_include_directories(osaka_engine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(osaka_engine
    PUBLIC
        osaka_hg
        osaka_platform
        osaka_render
    PRIVATE
        osaka_warnings
)

add_library(osaka_ui STATIC
    src/ui/bitmap_font.cpp
    src/ui/config_menu.cpp
    src/ui/config_menu_en.cpp
    src/ui/screen_saver.cpp
)

target_include_directories(osaka_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(osaka_ui
    PUBLIC
        osaka_assets
        osaka_audio
        osaka_engine
        osaka_hg
        osaka_platform
        osaka_render
    PRIVATE
        osaka_warnings
)

add_library(osaka_game STATIC
    src/game/item_catalog.cpp
    src/game/osaka_fsm.cpp
    src/game/room_props.cpp
    src/game/tsuhan_tv.cpp
    src/game/ending_sequence.cpp
)

target_include_directories(osaka_game
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(osaka_game
    PUBLIC
        osaka_assets
        osaka_audio
        osaka_engine
        osaka_hg
        osaka_platform
        osaka_render
        osaka_ui
    PRIVATE
        osaka_warnings
)

add_executable(osaka-sim
    src/main.cpp
)

if(WIN32 AND TARGET SDL2::SDL2main)
    target_link_libraries(osaka-sim PRIVATE SDL2::SDL2main)
endif()

target_link_libraries(osaka-sim
    PRIVATE
        osaka_audio
        osaka_engine
        osaka_game
        osaka_platform
        osaka_render
        osaka_ui
        osaka_warnings
)

if(OSAKA_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if(OSAKA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Portable packaging (never bundles proprietary assets from "Osaka Simulator FINAL/").
include(GNUInstallDirs)
install(TARGETS osaka-sim
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES README.md
    DESTINATION .
)
install(DIRECTORY docs
    DESTINATION .
)

set(CPACK_PACKAGE_NAME "OsakaSimulatorRecomp")
set(CPACK_PACKAGE_VENDOR "OsakaSimulatorRecomp")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Native Linux/Windows port of Osaka Simulator (bring your own original game assets)")
if(WIN32)
    set(CPACK_GENERATOR "ZIP")
else()
    set(CPACK_GENERATOR "TGZ")
endif()
include(CPack)
