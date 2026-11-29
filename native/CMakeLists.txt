cmake_minimum_required(VERSION 3.18)
project(hack CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Скачиваем ShadowHook прямо внутри CMake
include(FetchContent)
FetchContent_Declare(
  shadowhook
  GIT_REPOSITORY https://github.com/bytedance/android-inline-hook.git
  GIT_TAG        main
)
set(SHADOWHOOK_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(SHADOWHOOK_BUILD_SHARED OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(shadowhook)

# Собираем наш чит
add_library(hack SHARED hack.cpp)

target_link_libraries(hack PRIVATE
    shadowhook
    log
    android
)

target_include_directories(hack PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${shadowhook_SOURCE_DIR}/include
)

set_target_properties(hack PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "hack"
)
