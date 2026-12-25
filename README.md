# packetpulse

![License](https://img.shields.io/badge/license-MIT-blue)
![C++](https://img.shields.io/badge/C%2B%2B-20-blue)
![Platform](https://img.shields.io/badge/platform-Linux-orange)

A low-latency market-data handler: an epoll-based UDP multicast receiver reading fixed-layout
binary packets, feeding a lock-free nanosecond-resolution latency histogram. The kind of
packet-level Linux depth that comes up directly in HFT/trading-systems junior interviews - not
a simulation of the concept, the actual kernel APIs a real feed handler uses.

## Why

Most "networking" portfolio projects stop at a TCP echo server. That's a real skill, but it's
not the skill a trading-systems interview actually screens for - the real questions are about
UDP multicast group membership, why you'd choose `epoll` over blocking sockets on a receive
path where every microsecond of jitter matters, and how you'd actually prove your fast path is
fast instead of just claiming it. This project answers all three: a real `IP_ADD_MEMBERSHIP`
join, a real single-fd `epoll` event loop, and a real histogram recording real
`recv_timestamp - exchange_timestamp` latency under synthetic load, with percentiles you can
measure yourself on any Linux machine.

It comes after [corecache](https://github.com/rajanshxrma/corecache), my concurrent cache. The
histogram here is lock-free: recording a sample is one relaxed atomic increment on the hot
path, nothing more.

## Architecture

```mermaid
flowchart LR
    A[synthetic_feed] -- UDP multicast --> B((239.1.1.1:30001))
    B -- IP_ADD_MEMBERSHIP + epoll --> C[packetpulse_receiver]
    C --> D[LatencyHistogram]
    D --> E[p50 / p99 / p999 printed every 1s]
```

- **`include/packetpulse/market_packet.hpp`** - the wire format: a fixed-size, trivially-copyable
  33-byte struct (sequence, exchange timestamp, symbol, price, quantity, side). No parsing
  beyond a `memcpy` off the socket, the same way a real binary feed protocol (ITCH/OUCH-style)
  is decoded.
- **`include/packetpulse/multicast_receiver.hpp`** - joins a UDP multicast group and registers
  the socket with a single-fd `epoll` instance. Linux-only, deliberately - this is the actual
  kernel-level fast path, not a portable abstraction that would hide it.
- **`include/packetpulse/latency_histogram.hpp`** - a log2-bucketed histogram (64 buckets, from
  1ns up past 1s). Recording a sample is one relaxed atomic increment - the measurement barely
  disturbs the thing it's measuring.
- **`src/main.cpp`** - the receiver binary: reads packets, records `recv_ts - exchange_ts` into
  the histogram, prints p50/p99/p999 and sequence-gap count once a second.
- **`examples/synthetic_feed.cpp`** - a load generator publishing the same packet layout at a
  configurable rate, so the whole pipeline is exercisable without a real exchange feed.

## Building

Tests and the histogram library build on any platform. The receiver and synthetic feed
generator (both use `epoll`/`IP_ADD_MEMBERSHIP`) only get built when configuring on Linux -
CMake skips them cleanly elsewhere rather than failing the whole configure.

```bash
cmake --preset default
cmake --build --preset default
ctest --preset default
```

On Linux, try the whole pipeline:

```bash
cmake --build --preset default --target packetpulse_receiver synthetic_feed
./build/packetpulse_receiver &
./build/examples/synthetic_feed 239.1.1.1 30001 5000   # 5000 packets/sec
```

Benchmarks (what recording/reading a percentile actually costs):

```bash
cmake --preset release
cmake --build --preset release --target bench_latency_histogram
./build-release/bench/bench_latency_histogram
```

## Status

Early - the histogram is real, tested, and benchmarked; the receiver and synthetic feed are
real and build on Linux. Next: swap `epoll` for `io_uring` on the receive path and compare the
two under the same synthetic load, which is the actual comparison the project's own name
promises and hasn't delivered yet.

If you found this useful, consider starring the repo. It helps other people find it.
