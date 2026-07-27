// packetpulse receiver: binds a UDP multicast group, reads MarketPacket datagrams, and tracks
// end-to-end latency (now - exchange_ts_ns) in a lock-free histogram, printing p50/p99/p999
// once a second. Point examples/synthetic_feed at the same group/port to generate load.

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

#include "packetpulse/latency_histogram.hpp"
#include "packetpulse/market_packet.hpp"
#include "packetpulse/multicast_receiver.hpp"

namespace {

uint64_t now_ns() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
}

}  // namespace

int main(int argc, char** argv) {
    std::string group = argc > 1 ? argv[1] : "239.1.1.1";
    uint16_t port = static_cast<uint16_t>(argc > 2 ? std::stoi(argv[2]) : 30001);

    std::printf("packetpulse: joining %s:%u\n", group.c_str(), port);
    packetpulse::MulticastReceiver receiver(group, port);
    packetpulse::LatencyHistogram histogram;

    uint64_t last_report_ns = now_ns();
    uint64_t dropped_gaps = 0;
    uint64_t last_sequence = 0;
    bool have_sequence = false;

    packetpulse::MarketPacket packet{};
    for (;;) {
        const ssize_t n = receiver.receive(&packet, sizeof(packet), /*timeout_ms=*/1000);
        const uint64_t recv_ts = now_ns();

        if (n == static_cast<ssize_t>(sizeof(packet))) {
            if (have_sequence && packet.sequence != last_sequence + 1) {
                dropped_gaps += packet.sequence - last_sequence - 1;
            }
            last_sequence = packet.sequence;
            have_sequence = true;

            if (recv_ts > packet.exchange_ts_ns) {
                histogram.record(recv_ts - packet.exchange_ts_ns);
            }
        }

        if (recv_ts - last_report_ns >= 1'000'000'000ULL) {
            std::printf(
                "count=%llu p50=%lluns p99=%lluns p999=%lluns gaps=%llu\n",
                static_cast<unsigned long long>(histogram.count()),
                static_cast<unsigned long long>(histogram.p50()),
                static_cast<unsigned long long>(histogram.p99()),
                static_cast<unsigned long long>(histogram.p999()),
                static_cast<unsigned long long>(dropped_gaps));
            last_report_ns = recv_ts;
        }
    }
}
