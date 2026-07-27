// Publishes synthetic MarketPacket datagrams to a multicast group at a fixed rate, so the
// receiver's latency histogram and gap-detection logic can be exercised without a real
// exchange feed. Not optimized - this is a load generator, not the thing being measured.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "packetpulse/market_packet.hpp"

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
    int rate_hz = argc > 3 ? std::stoi(argv[3]) : 1000;

    int sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = ::inet_addr(group.c_str());

    std::printf("synthetic_feed: sending to %s:%u at %d Hz\n", group.c_str(), port, rate_hz);

    packetpulse::MarketPacket packet{};
    packet.symbol_id = 1;
    packet.price = 1'234'5600;  // scaled by 1e4 -> 1234.56
    packet.quantity = 100;
    packet.side = 0;

    const auto period = std::chrono::nanoseconds(1'000'000'000LL / rate_hz);
    uint64_t seq = 0;
    for (;;) {
        packet.sequence = ++seq;
        packet.exchange_ts_ns = now_ns();
        ::sendto(sock, &packet, sizeof(packet), 0, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
        std::this_thread::sleep_for(period);
    }
}
