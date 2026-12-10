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
    src/soldier_model.cpp
    src/soldier_animation.cpp
    src/field_hud.cpp
    src/game_menu.cpp
    src/house.cpp
    src/landmark.cpp
    src/props.cpp
    src/scenery.cpp
    src/maple_model.cpp
    src/world_models.cpp
    src/post_process.cpp
    src/particles.cpp
    src/screenshot_tour.cpp
)

find_path(MINIAUDIO_INCLUDE_DIR miniaudio.h REQUIRED)
find_package(Threads REQUIRED)
add_library(game_audio STATIC src/game_audio.cpp)
target_include_directories(game_audio PUBLIC include PRIVATE ${MINIAUDIO_INCLUDE_DIR})
target_link_libraries(game_audio PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(frontline_1944 PRIVATE game_audio)

find_path(ENET_INCLUDE_DIR enet/enet.h REQUIRED)
find_library(ENET_LIBRARY NAMES enet REQUIRED)
add_library(game_lan STATIC src/lan_match.cpp)
target_include_directories(game_lan PUBLIC include PRIVATE ${ENET_INCLUDE_DIR})
target_link_libraries(game_lan PUBLIC glm::glm PRIVATE ${ENET_LIBRARY})
if(WIN32)
    target_link_libraries(game_lan PRIVATE ws2_32 winmm)
endif()
target_link_libraries(frontline_1944 PRIVATE game_lan)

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

include(CTest)
if(BUILD_TESTING)
    add_executable(soldier_animation_test tests/soldier_animation_test.cpp src/soldier_animation.cpp)
    target_include_directories(soldier_animation_test PRIVATE include)
    target_link_libraries(soldier_animation_test PRIVATE glm::glm assimp::assimp)
    add_test(NAME soldier_animation COMMAND soldier_animation_test)
    set_tests_properties(soldier_animation PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" SKIP_RETURN_CODE 77)
    add_executable(combat_test tests/combat_test.cpp)
    target_include_directories(combat_test PRIVATE include)
    target_link_libraries(combat_test PRIVATE glm::glm)
    add_test(NAME combat COMMAND combat_test)
    add_executable(audio_test tests/audio_test.cpp)
    target_link_libraries(audio_test PRIVATE game_audio)
    add_test(NAME audio COMMAND audio_test)
    add_executable(lan_test tests/lan_test.cpp)
    target_link_libraries(lan_test PRIVATE game_lan Threads::Threads)
    add_test(NAME lan_loopback COMMAND lan_test)
endif()
