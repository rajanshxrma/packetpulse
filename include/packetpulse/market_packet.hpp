#pragma once

#include <cstdint>
#include <cstring>

namespace packetpulse {

// Fixed-size, trivially-copyable market-data packet: fits in one UDP datagram, no allocation
// on the receive path. Real feeds (ITCH, OUCH-style binary protocols) look like this - fixed
// offsets, no parsing beyond a memcpy and some byte-order fixups.
#pragma pack(push, 1)
struct MarketPacket {
    uint64_t sequence;      // monotonic per-feed sequence number, used to detect gaps/drops
    uint64_t exchange_ts_ns;  // exchange-side send timestamp, nanoseconds since epoch
    uint32_t symbol_id;
    int64_t price;           // fixed-point, scaled by 1e4
    uint32_t quantity;
    uint8_t side;             // 0 = bid, 1 = ask
};
#pragma pack(pop)

static_assert(sizeof(MarketPacket) == 33, "MarketPacket layout drifted - update the feed encoder too");

}  // namespace packetpulse
