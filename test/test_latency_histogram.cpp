#include <gtest/gtest.h>

#include <thread>
#include <vector>

#include "packetpulse/latency_histogram.hpp"

using packetpulse::LatencyHistogram;

TEST(LatencyHistogram, EmptyHistogramReturnsZero) {
    LatencyHistogram h;
    EXPECT_EQ(h.count(), 0u);
    EXPECT_EQ(h.p50(), 0u);
    EXPECT_EQ(h.p99(), 0u);
}

TEST(LatencyHistogram, BucketForIsLog2Floor) {
    EXPECT_EQ(LatencyHistogram::bucket_for(1), 0);
    EXPECT_EQ(LatencyHistogram::bucket_for(2), 1);
    EXPECT_EQ(LatencyHistogram::bucket_for(3), 1);
    EXPECT_EQ(LatencyHistogram::bucket_for(4), 2);
    EXPECT_EQ(LatencyHistogram::bucket_for(1024), 10);
}

TEST(LatencyHistogram, SingleValuePercentilesMatchItsBucket) {
    LatencyHistogram h;
    h.record(1000);  // bucket 9: [512, 1024)
    EXPECT_EQ(h.count(), 1u);
    EXPECT_EQ(h.p50(), 512u);
    EXPECT_EQ(h.p99(), 512u);
    EXPECT_EQ(h.p999(), 512u);
}

TEST(LatencyHistogram, PercentilesOrderCorrectlyUnderSkewedLoad) {
    LatencyHistogram h;
    // 900 fast readings, 100 slow outliers - p50 stays in the fast bucket, but the top 10%
    // (which p99 falls inside) is entirely outliers, so p99 must land in the slow bucket.
    for (int i = 0; i < 900; ++i) h.record(100);     // bucket 6: [64, 128)
    for (int i = 0; i < 100; ++i) h.record(1'000'000);  // bucket 19: [524288, 1048576)

    EXPECT_EQ(h.p50(), 64u);
    EXPECT_EQ(h.p99(), 1u << 19);
    EXPECT_LT(h.p50(), h.p99());
}

TEST(LatencyHistogram, ResetClearsState) {
    LatencyHistogram h;
    h.record(500);
    h.record(9000);
    ASSERT_GT(h.count(), 0u);
    h.reset();
    EXPECT_EQ(h.count(), 0u);
    EXPECT_EQ(h.p50(), 0u);
}

TEST(LatencyHistogram, ClampsToMaxBucketForHugeValues) {
    LatencyHistogram h;
    h.record(~0ull);  // largest possible uint64_t
    EXPECT_EQ(h.count(), 1u);
    EXPECT_GT(h.p50(), 0u);
}

TEST(LatencyHistogram, OneSecondIsBucket29) {
    EXPECT_EQ(LatencyHistogram::bucket_for(1'000'000'000), 29);
}

TEST(LatencyHistogram, NoSampleIsLostWhenThreadsShareIt) {
    LatencyHistogram h;
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&h] {
            for (uint64_t i = 1; i <= 100'000; ++i) h.record(i);
        });
    }
    for (auto& t : threads) t.join();
    EXPECT_EQ(h.count(), 400'000u);
}
