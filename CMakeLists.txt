cmake_minimum_required(VERSION 3.28)
project(Project_6)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SFML 3 COMPONENTS Graphics REQUIRED)

include_directories(.)

add_executable(Project_6
        Particle.cpp
        Particle.h
        Main.cpp
        CSVWriter.h)

target_link_libraries(Project_6 PRIVATE SFML::Graphics)