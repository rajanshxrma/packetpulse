#include <benchmark/benchmark.h>

#include <random>

#include "packetpulse/latency_histogram.hpp"

// The number this whole project exists to answer: what does recording a latency sample cost,
// in the histogram itself? If this isn't single-digit nanoseconds, the histogram is adding
// more overhead to the hot path than the thing it's trying to measure.
static void BM_Record(benchmark::State& state) {
    packetpulse::LatencyHistogram h;
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<uint64_t> dist(1, 1'000'000);
    for (auto _ : state) {
        h.record(dist(rng));
    }
}
BENCHMARK(BM_Record);

static void BM_Percentile(benchmark::State& state) {
    packetpulse::LatencyHistogram h;
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<uint64_t> dist(1, 1'000'000);
    for (int i = 0; i < 100'000; ++i) h.record(dist(rng));

    for (auto _ : state) {
        benchmark::DoNotOptimize(h.p99());
    }
}
BENCHMARK(BM_Percentile);

BENCHMARK_MAIN();
