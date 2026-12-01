cmake_minimum_required(VERSION 3.18)
project(hack CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(hack SHARED hack.cpp)
target_link_libraries(hack PRIVATE log android)
# Вшиваем стандартную библиотеку C++ внутрь
set_target_properties(hack PROPERTIES LINK_FLAGS "-static-libstdc++")

add_library(main SHARED loader.cpp)
target_link_libraries(main PRIVATE log android dl)
set_target_properties(main PROPERTIES LINK_FLAGS "-static-libstdc++")
