cmake_minimum_required(VERSION 4.5)

project(taskmgr
    VERSION 0.1.0
    DESCRIPTION "Task manager"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(TASKMGR_BUILD_TESTS "Build unit tests" ON)
option(TASKMGR_SANITIZE "Enable ASan + UBSan in Debug builds" ON)
option(TASKMGR_WERROR "Treat warnings as errors (useful in CI)" OFF)

add_library(taskmgr_warnings INTERFACE)
target_compile_options(taskmgr_warnings INTERFACE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
    -Wnon-virtual-dtor
    -Wold-style-cast
    -Woverloaded-virtual
    -Wnull-dereference
    $<$<BOOL:${TASKMGR_WERROR}>:-Werror>)

if(TASKMGR_SANITIZE)
    add_compile_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>
                        $<$<CONFIG:Debug>:-fno-omit-frame-pointer>)
    add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
endif()

add_subdirectory(core)
add_subdirectory(cli)
add_subdirectory(tui)

if(TASKMGR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()