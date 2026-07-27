#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>

namespace packetpulse {

// Log2-bucketed latency histogram, nanosecond resolution. Each bucket i covers
// [2^i, 2^(i+1)) nanoseconds - about 1ns to ~1.1s of range across 64 buckets, which comfortably
// covers everything from a cache-hit fast path to a genuinely stalled packet. Recording is a
// single atomic increment on the bucket index (std::countl_zero on the value), so it's cheap
// enough to call on every packet on the hot path without visibly perturbing the number it's
// measuring.
class LatencyHistogram {
public:
    static constexpr int kBuckets = 64;

    void record(uint64_t nanoseconds) noexcept {
        const int bucket = bucket_for(nanoseconds);
        buckets_[static_cast<size_t>(bucket)].fetch_add(1, std::memory_order_relaxed);
        count_.fetch_add(1, std::memory_order_relaxed);
    }

    uint64_t count() const noexcept { return count_.load(std::memory_order_relaxed); }

    // Approximate percentile: returns the lower bound of the bucket containing the requested
    // percentile. Off by at most 2x (the bucket's own width) - fine for "is p99 in the hundreds
    // of nanoseconds or the tens of microseconds" style questions, which is what this is for.
    uint64_t percentile(double p) const noexcept {
        const uint64_t total = count();
        if (total == 0) return 0;

        // max(1, ...): truncating total*p to an integer rounds down to 0 whenever total is
        // small (e.g. total=1, p=0.5 -> 0), which would satisfy "cumulative >= target" at the
        // very first bucket even if it's empty, before any real sample has been counted. A
        // percentile query always means "after seeing at least one real sample", never zero.
        const uint64_t target = std::max<uint64_t>(1, static_cast<uint64_t>(static_cast<double>(total) * p));
        uint64_t cumulative = 0;
        for (int i = 0; i < kBuckets; ++i) {
            cumulative += buckets_[static_cast<size_t>(i)].load(std::memory_order_relaxed);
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
        count_.store(0, std::memory_order_relaxed);
    }

    static int bucket_for(uint64_t nanoseconds) noexcept {
        if (nanoseconds == 0) return 0;
        const int bit = 63 - std::countl_zero(nanoseconds);
        return std::min(bit, kBuckets - 1);
    }

private:
    std::array<std::atomic<uint64_t>, kBuckets> buckets_{};
    std::atomic<uint64_t> count_{0};
};

}  // namespace packetpulse
