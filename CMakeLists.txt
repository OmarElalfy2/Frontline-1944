cmake_minimum_required(VERSION 3.20)

# Use vcpkg toolchain automatically when VCPKG_ROOT is set and no toolchain was passed on the CLI.
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND NOT DEFINED ENV{CMAKE_TOOLCHAIN_FILE} AND DEFINED ENV{VCPKG_ROOT})
    set(_vcpkg_toolchain "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
    if(EXISTS "${_vcpkg_toolchain}")
        set(CMAKE_TOOLCHAIN_FILE "${_vcpkg_toolchain}" CACHE STRING "vcpkg toolchain file")
    endif()
    unset(_vcpkg_toolchain)
endif()

project(Frontline1944 VERSION 0.1.0 LANGUAGES CXX)

# Require C++17 across all platforms (Windows and Fedora Linux).
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find required graphics and math libraries using official imported targets.
find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

# Application target.
add_executable(frontline_1944
    src/main.cpp
    src/shader.cpp
)

target_include_directories(frontline_1944
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(frontline_1944
    PRIVATE
        OpenGL::GL
        glfw
        glad::glad
        glm::glm
)

# ---------------------------------------------------------------------------
# Platform-specific compiler and runtime configuration (kept separate from game code)
# ---------------------------------------------------------------------------
if(MSVC)
    # Match the x64-windows libraries: /MD in Release and /MDd in Debug.
    set_property(TARGET frontline_1944 PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    target_compile_options(frontline_1944 PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(frontline_1944 PRIVATE -Wall -Wextra -Wpedantic)
endif()

# A shader can change without triggering a C++ relink. Check both files on every build.
add_custom_target(copy_shaders
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:frontline_1944>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/basic.vert"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/basic.frag"
        "$<TARGET_FILE_DIR:frontline_1944>/shaders"
    VERBATIM
)
add_dependencies(frontline_1944 copy_shaders)
