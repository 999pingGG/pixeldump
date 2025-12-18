cmake_minimum_required(VERSION 3.17)

project(tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(TESTS_SOURCES
        include/pixeldump.h
        libs/cvkm/cvkm.h
        src/pixeldump.c
        src/tests.c)

if(ANDROID)
    add_library(tests SHARED ${TESTS_SOURCES})
else()
    add_executable(tests ${TESTS_SOURCES})
endif()

find_package(SDL3 REQUIRED CONFIG REQUIRED COMPONENTS SDL3-shared)
target_link_libraries(tests PRIVATE SDL3::SDL3)

if(MSVC)
    target_compile_options(tests PRIVATE /W4 /WX)
else()
    target_compile_options(tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

target_include_directories(tests PRIVATE include libs/cvkm)
