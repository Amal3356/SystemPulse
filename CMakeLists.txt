cmake_minimum_required(VERSION 3.21)
project(SystemPulse VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SYSTEMPULSE_BUILD_APP "Build the Qt application" ON)

add_subdirectory(src/core)
add_subdirectory(src/platform)
if(SYSTEMPULSE_BUILD_APP)
    add_subdirectory(src/app)
endif()

enable_testing()
add_subdirectory(tests)
