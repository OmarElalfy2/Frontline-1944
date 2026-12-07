cmake_minimum_required(VERSION 3.20)

# Use vcpkg toolchain automatically when VCPKG_ROOT is set and no toolchain was passed on the CLI.
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT})
    set(_vcpkg_toolchain "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
    if(EXISTS "${_vcpkg_toolchain}")
        set(CMAKE_TOOLCHAIN_FILE "${_vcpkg_toolchain}" CACHE STRING "vcpkg toolchain file")
    endif()
    unset(_vcpkg_toolchain)
endif()

# Enforce consistent MSVC runtime library selection (/MD for Release, /MDd for Debug)
# to match vcpkg x64-windows libraries and prevent LNK4098 linker conflicts.
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

project(Frontline1944 VERSION 0.1.0 LANGUAGES C CXX)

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
    target_compile_options(frontline_1944 PRIVATE /W4 /permissive-)
else()
    target_compile_options(frontline_1944 PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copy the shaders directory next to the compiled executable so shaders can be
# loaded reliably regardless of whether the binary is launched from the build
# folder or the project root.
add_custom_command(TARGET frontline_1944 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        "$<TARGET_FILE_DIR:frontline_1944>/shaders"
    COMMENT "Copying shaders next to frontline_1944 executable"
)
