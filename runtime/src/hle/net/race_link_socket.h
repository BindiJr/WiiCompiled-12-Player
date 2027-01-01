// A UDP socket between two games (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK): both on this PC (it then only
// listens and sends on 127.0.0.1), or the other one on a PC of the same home network.
#pragma once
#include <cstddef>
#include <cstdint>

namespace race_link_socket {
// A home network's address (or this PC's), first byte highest: no other is ever spoken to.
constexpr bool HomeAddress(uint32_t a) {
    return a >> 24 == 127 || a >> 24 == 10 || a >> 20 == (172u << 4 | 1u) || a >> 16 == (192u << 8 | 168u) || a >> 16 == (169u << 8 | 254u);
}
static_assert(HomeAddress(0xC0A80105u) && HomeAddress(0xAC1F0001u) && !HomeAddress(0xAC200001u) && !HomeAddress(0x08080808u));
// peerHost: the other PC's address as four numbers; null or "": the other game is on this PC.
bool Open(uint16_t port, uint16_t peerPort, const char* peerHost);
void Send(const uint8_t* bytes, size_t size);
// One message's size, 0 when there is none. Messages from anyone but the peer's address and port are dropped.
size_t Receive(uint8_t* bytes, size_t room);
} // namespace race_link_socket
