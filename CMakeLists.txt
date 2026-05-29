cmake_minimum_required(VERSION 3.16)
project(SandboxGame VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(SOURCES
    src/main.cpp
    src/Material.h
    src/Simulation.cpp
    src/Simulation.h
    src/SandboxWidget.cpp
    src/SandboxWidget.h
    src/MainWindow.cpp
    src/MainWindow.h
)

add_executable(SandboxGame ${SOURCES})
target_link_libraries(SandboxGame PRIVATE Qt6::Widgets)

if(WIN32)
    set_target_properties(SandboxGame PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
