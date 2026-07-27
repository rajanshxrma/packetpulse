include(FetchContent)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    googlebenchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.9.1
)
FetchContent_MakeAvailable(googlebenchmark)

add_executable(bench_latency_histogram bench_latency_histogram.cpp)
target_link_libraries(bench_latency_histogram PRIVATE packetpulse benchmark::benchmark_main)
packetpulse_set_warnings(bench_latency_histogram)
