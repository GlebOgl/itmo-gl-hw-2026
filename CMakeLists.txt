cmake_minimum_required(VERSION 3.16)
project(itmo-gl-hw-2026 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

if(QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS OpenGLWidgets)
    set(QT_OPENGL_LIB Qt6::OpenGLWidgets)
else()
    find_package(Qt5 REQUIRED COMPONENTS OpenGL)
    set(QT_OPENGL_LIB Qt5::OpenGL)
endif()

set(PROJECT_SOURCES
        main.cpp
        window.cpp
        window.h
        textures/cat.jpg
)

add_executable(itmo-gl-hw-2026
    ${PROJECT_SOURCES}

    models/christmas_village.glb
    models/coliseum.glb
    models/portal_gun.glb
    models/danny_trejo.glb
    models/machete.glb
    models/room.glb

    shaders/template.fs
    shaders/template.vs
    shaders/screen.vs
    shaders/ssao.fs
    shaders/composite.fs

    resources.qrc
    openglwidget.h openglwidget.cpp
)

add_subdirectory(gltfloader)

target_link_libraries(itmo-gl-hw-2026 PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    ${QT_OPENGL_LIB}
    gltfloader
    tinygltf
)
