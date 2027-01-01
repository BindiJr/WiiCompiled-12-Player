// A UDP socket between two games on this PC (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK). It only ever
// listens and sends on 127.0.0.1.
#pragma once
#include <cstddef>
#include <cstdint>

namespace race_link_socket {
bool Open(uint16_t port, uint16_t peerPort);
void Send(const uint8_t* bytes, size_t size);
// One message's size, 0 when there is none. Messages from anyone but the peer's port are dropped.
size_t Receive(uint8_t* bytes, size_t room);
} // namespace race_link_socket
