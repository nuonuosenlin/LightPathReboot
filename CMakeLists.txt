cmake_minimum_required(VERSION 3.15)
project(LightPathReboot LANGUAGES C CXX)

find_package(OpenGL REQUIRED)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "")
set(GLFW_BUILD_TESTS OFF CACHE BOOL "")
set(GLFW_BUILD_DOCS OFF CACHE BOOL "")
set(GLFW_INSTALL OFF CACHE BOOL "")
add_subdirectory(vendor/glfw EXCLUDE_FROM_ALL)

add_executable(LightPathReboot
    src/filter_room.cpp
    src/geometry.cpp
    src/laboratory.cpp
    src/main.cpp
    src/renderer.cpp
    src/scene.cpp
    vendor/glfw/deps/glad_gl.c
)
target_compile_features(LightPathReboot PRIVATE cxx_std_17)
target_compile_definitions(LightPathReboot PRIVATE GLFW_INCLUDE_NONE)
target_include_directories(LightPathReboot SYSTEM PRIVATE vendor vendor/glfw/deps)
target_link_libraries(LightPathReboot PRIVATE glfw OpenGL::GL)

if(MSVC)
    target_compile_options(LightPathReboot PRIVATE /utf-8)
endif()

if(MINGW AND NOT BUILD_SHARED_LIBS)
    target_link_options(LightPathReboot PRIVATE -static)
endif()
