include(FetchContent)

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
)
FetchContent_MakeAvailable(googletest)

function(packetpulse_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE packetpulse GTest::gtest_main)
    packetpulse_set_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_latency_histogram.cpp)
    packetpulse_add_test(test_latency_histogram)
endif()
