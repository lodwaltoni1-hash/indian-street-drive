cmake_minimum_required(VERSION 3.18)
project(IndianStreetDrive LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ISD_ENGINE_SOURCES
    graphics/shader.cpp
    graphics/mesh.cpp
    graphics/textures.cpp
    graphics/renderer.cpp
    world/city.cpp
    world/traffic.cpp
    vehicle/vehicle_catalog.cpp
    vehicle/vehicle_mesh.cpp
    vehicle/physics.cpp
    camera/camera.cpp
    gameplay/game_modes.cpp
    audio/audio_synth.cpp
    game_engine.cpp
)

if(ANDROID)
    add_library(indianstreetdrive SHARED
        ${ISD_ENGINE_SOURCES}
        jni_bridge.cpp
    )
    target_include_directories(indianstreetdrive PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(indianstreetdrive PRIVATE -O3 -ffast-math -fno-exceptions -Wall -Wextra)
    target_link_libraries(indianstreetdrive
        GLESv3
        EGL
        android
        log
        m
    )
else()
    add_library(isd_engine STATIC ${ISD_ENGINE_SOURCES})
    target_include_directories(isd_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(isd_engine PRIVATE -O2 -Wall -Wextra)
    target_link_libraries(isd_engine PUBLIC GLESv2 EGL m pthread)
endif()
