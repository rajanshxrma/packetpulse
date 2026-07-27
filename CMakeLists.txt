cmake_minimum_required(VERSION 3.21)

project(packetpulse
    VERSION 0.1.0
    DESCRIPTION "Low-latency market-data handler: epoll-based UDP multicast receiver with a lock-free nanosecond latency histogram"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

option(PACKETPULSE_BUILD_TESTS "Build packetpulse tests" ON)
option(PACKETPULSE_BUILD_BENCH "Build packetpulse benchmarks" OFF)
set(PACKETPULSE_SANITIZE "" CACHE STRING "Sanitizer to build with: thread|address")

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(cmake/CompilerWarnings.cmake)
include(cmake/Sanitizers.cmake)
packetpulse_enable_sanitizers()

# ---------------------------------------------------------------------------
# packetpulse: header-only interface library (latency histogram, packet layout,
# multicast receiver). Portable except multicast_receiver.hpp, which is Linux-only
# (epoll + IP_ADD_MEMBERSHIP) by design - see README for why that's not a portability
# gap to fix, it's the whole point of the project.
# ---------------------------------------------------------------------------
add_library(packetpulse INTERFACE)
add_library(packetpulse::packetpulse ALIAS packetpulse)

target_include_directories(packetpulse INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(packetpulse INTERFACE cxx_std_20)

find_package(Threads REQUIRED)
target_link_libraries(packetpulse INTERFACE Threads::Threads)

# ---------------------------------------------------------------------------
# The receiver + synthetic feed generator use epoll/multicast APIs that only exist on
# Linux. The library, tests, and benchmarks (all portable) build everywhere; these two
# executables only get added when actually configuring on Linux.
# ---------------------------------------------------------------------------
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(packetpulse_receiver src/main.cpp)
    target_link_libraries(packetpulse_receiver PRIVATE packetpulse)
    packetpulse_set_warnings(packetpulse_receiver)

    add_executable(synthetic_feed examples/synthetic_feed.cpp)
    target_link_libraries(synthetic_feed PRIVATE packetpulse)
    packetpulse_set_warnings(synthetic_feed)
else()
    message(STATUS "packetpulse: skipping receiver/synthetic_feed executables (Linux-only, epoll)")
endif()

if(PACKETPULSE_BUILD_TESTS AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test/CMakeLists.txt)
    enable_testing()
    add_subdirectory(test)
endif()

if(PACKETPULSE_BUILD_BENCH AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bench/CMakeLists.txt)
    add_subdirectory(bench)
endif()
