cmake_minimum_required(VERSION 3.15)
project(LightPathReboot LANGUAGES C CXX)

option(LIGHTPATH_TESTS "Build the four-room gameplay regression test" OFF)
if(LIGHTPATH_TESTS)
    enable_testing()
    add_executable(BridgeTest tests/bridge.cpp src/architecture.cpp src/sound.cpp src/interiors.cpp src/core.cpp src/prism.cpp src/instruments.cpp src/scene.cpp src/geometry.cpp src/laboratory.cpp src/filter_room.cpp)
    target_compile_features(BridgeTest PRIVATE cxx_std_17)
    target_include_directories(BridgeTest PRIVATE src vendor vendor/glfw/deps)
    if(WIN32)
        target_link_libraries(BridgeTest PRIVATE winmm)
    endif()
    add_test(NAME bridge_and_puzzles COMMAND BridgeTest)
endif()

find_package(OpenGL REQUIRED)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "")
set(GLFW_BUILD_TESTS OFF CACHE BOOL "")
set(GLFW_BUILD_DOCS OFF CACHE BOOL "")
set(GLFW_INSTALL OFF CACHE BOOL "")
add_subdirectory(vendor/glfw EXCLUDE_FROM_ALL)

add_executable(LightPathReboot
    src/filter_room.cpp
    src/architecture.cpp
    src/geometry.cpp
    src/laboratory.cpp
    src/main.cpp
    src/hud.cpp
    src/sound.cpp
    src/renderer.cpp
    src/interiors.cpp src/core.cpp src/prism.cpp
    src/instruments.cpp
    src/scene.cpp
    vendor/glfw/deps/glad_gl.c
)
add_custom_command(TARGET LightPathReboot POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/Start-Prism.cmd" "$<TARGET_FILE_DIR:LightPathReboot>/Start-Prism.cmd"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/Start-Core.cmd" "$<TARGET_FILE_DIR:LightPathReboot>/Start-Core.cmd"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/Start-Experiment.cmd" "$<TARGET_FILE_DIR:LightPathReboot>/Start-Experiment.cmd"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:LightPathReboot>/assets"
    VERBATIM)
target_compile_features(LightPathReboot PRIVATE cxx_std_17)
target_compile_definitions(LightPathReboot PRIVATE GLFW_INCLUDE_NONE)
target_include_directories(LightPathReboot SYSTEM PRIVATE vendor vendor/glfw/deps)
target_link_libraries(LightPathReboot PRIVATE glfw OpenGL::GL)

if(WIN32)
    target_link_libraries(LightPathReboot PRIVATE winmm)
endif()

if(MSVC)
    target_compile_options(LightPathReboot PRIVATE /utf-8)
endif()

if(MINGW AND NOT BUILD_SHARED_LIBS)
    target_link_options(LightPathReboot PRIVATE -static)
endif()
