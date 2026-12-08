cmake_minimum_required(VERSION 3.20)

project(Frontline1944 VERSION 0.1.0 LANGUAGES C CXX)

# C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Required libraries
find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

# GLAD 2
add_library(glad STATIC
    third_party/glad/src/gl.c
)

target_include_directories(glad PUBLIC
    third_party/glad/include
)

# Game executable
add_executable(frontline_1944
    src/main.cpp
    src/shader.cpp
    src/texture.cpp
    src/ground.cpp
    src/camera.cpp
    src/house.cpp
    src/landmark.cpp
    src/props.cpp
    src/scenery.cpp
    src/maple_model.cpp
    src/world_models.cpp
)

# Project headers
target_include_directories(frontline_1944 PRIVATE
    include
)

# Link libraries
target_link_libraries(frontline_1944 PRIVATE
    glad
    glfw
    glm::glm
    OpenGL::GL
    ${CMAKE_DL_LIBS}
)
target_link_libraries(frontline_1944 PRIVATE assimp::assimp)
