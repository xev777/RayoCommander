cmake_minimum_required(VERSION 3.24)
project(rayocommander VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Test LinguistTools)

option(RAYOCOMMANDER_BUILD_TESTS "Build unit tests" ON)

add_subdirectory(src/core)
add_subdirectory(src/filesystem)
add_subdirectory(src/input)
add_subdirectory(src/operations)
add_subdirectory(src/i18n)
add_subdirectory(src/settings)
add_subdirectory(src/share)
add_subdirectory(src/ui)

if(RAYOCOMMANDER_BUILD_TESTS)
    include(CTest)
    add_subdirectory(tests)
endif()
