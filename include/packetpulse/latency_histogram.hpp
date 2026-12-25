#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <numeric>

namespace packetpulse {

// Log2-bucketed latency histogram, nanosecond resolution. Each bucket i covers
// [2^i, 2^(i+1)) nanoseconds, so 64 buckets cover every 64-bit value: 1ns is bucket 0 and one
// second falls in bucket 29. Recording is a single atomic increment on the bucket index
// (std::countl_zero on the value); the total is summed from the buckets when somebody asks, so
// the hot path never touches a counter that every thread shares.
class LatencyHistogram {
public:
    static constexpr int kBuckets = 64;

    void record(uint64_t nanoseconds) noexcept {
        const int bucket = bucket_for(nanoseconds);
        buckets_[static_cast<size_t>(bucket)].fetch_add(1, std::memory_order_relaxed);
    }

    uint64_t count() const noexcept { return total(snapshot()); }

    // Approximate percentile: returns the lower bound of the bucket containing the requested
    // percentile. Off by at most 2x (the bucket's own width) - fine for "is p99 in the hundreds
    // of nanoseconds or the tens of microseconds" style questions, which is what this is for.
    uint64_t percentile(double p) const noexcept {
        // one snapshot for both the total and the walk, so samples recorded meanwhile can't
        // push the target past the last bucket
        const auto counts = snapshot();
        const uint64_t samples = total(counts);
        if (samples == 0) return 0;

        // max(1, ...): truncating total*p to an integer rounds down to 0 whenever total is
        // small (e.g. total=1, p=0.5 -> 0), which would satisfy "cumulative >= target" at the
        // very first bucket even if it's empty, before any real sample has been counted. A
        // percentile query always means "after seeing at least one real sample", never zero.
        const uint64_t target = std::max<uint64_t>(1, static_cast<uint64_t>(static_cast<double>(samples) * p));
        uint64_t cumulative = 0;
        for (int i = 0; i < kBuckets; ++i) {
            cumulative += counts[static_cast<size_t>(i)];
            if (cumulative >= target) {
                return uint64_t{1} << i;
            }
        }
        return uint64_t{1} << (kBuckets - 1);
    }

    uint64_t p50() const noexcept { return percentile(0.50); }
    uint64_t p99() const noexcept { return percentile(0.99); }
    uint64_t p999() const noexcept { return percentile(0.999); }

    void reset() noexcept {
        for (auto& b : buckets_) b.store(0, std::memory_order_relaxed);
    }

    static int bucket_for(uint64_t nanoseconds) noexcept {
        if (nanoseconds == 0) return 0;
        const int bit = 63 - std::countl_zero(nanoseconds);
        return std::min(bit, kBuckets - 1);
    }

private:
    using Counts = std::array<uint64_t, kBuckets>;

    Counts snapshot() const noexcept {
        Counts counts;
        for (size_t i = 0; i < counts.size(); ++i) counts[i] = buckets_[i].load(std::memory_order_relaxed);
        return counts;
    }

    static uint64_t total(const Counts& counts) noexcept {
        return std::accumulate(counts.begin(), counts.end(), uint64_t{0});
    }

    std::array<std::atomic<uint64_t>, kBuckets> buckets_{};
};

}  // namespace packetpulse
