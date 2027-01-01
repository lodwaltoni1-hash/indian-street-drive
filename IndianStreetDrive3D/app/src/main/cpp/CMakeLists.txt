cmake_minimum_required(VERSION 3.22.1)
project(indianstreetdrive LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(indianstreetdrive SHARED
    core/Catalog.cpp
    core/VehiclePhysics.cpp
    core/CityWorld.cpp
    core/MeshBuilder.cpp
    core/LivingAI.cpp
    core/AIRacing.cpp
    core/GameplayManager.cpp
    core/CameraController.cpp
    core/AudioSynth.cpp
    core/TextureGen.cpp
    core/GameEngine.cpp
    render/GLRenderer.cpp
    render/VulkanRenderer.cpp
    android/JniBridge.cpp
)

target_include_directories(indianstreetdrive PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/render
)

target_compile_options(indianstreetdrive PRIVATE
    -O3
    -ffast-math
    -fvisibility=hidden
    -Wall
    -Wno-unused-parameter
)

find_library(log-lib log)
find_library(android-lib android)
find_library(egl-lib EGL)
find_library(gles3-lib GLESv3)

target_link_libraries(indianstreetdrive
    ${gles3-lib}
    ${egl-lib}
    ${android-lib}
    ${log-lib}
    m
    dl
)
