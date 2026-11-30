cmake_minimum_required(VERSION 3.18)
project(hack CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(hack SHARED hack.cpp)

target_link_libraries(hack PRIVATE log android)

set_target_properties(hack PROPERTIES PREFIX "lib" OUTPUT_NAME "hack")
