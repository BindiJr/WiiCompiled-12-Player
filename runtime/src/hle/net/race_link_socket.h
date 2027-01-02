// A UDP socket between two games (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK): both on this PC (it then only
// listens and sends on 127.0.0.1), or the other one on a PC of the same home or private network (race_link_line.h).
#pragma once
#include <cstddef>
#include <cstdint>

namespace race_link_socket {
// peerHost: the other PC's address as four numbers; null or "": the other game is on this PC. "any": whoever calls first from
// such a network (this game is called; the other one has this PC's address); "anyhere": the same, on this PC only (tests).
bool Open(uint16_t port, uint16_t peerPort, const char* peerHost);
void Send(const uint8_t* bytes, size_t size);
// One message's size, 0 when there is none. Messages from anyone but the peer's address and port are dropped.
size_t Receive(uint8_t* bytes, size_t room);
void Close(); // and Open again
// This PC's own address to tell the other one: its private network's (Tailscale) if it has one, else the home network's; 0 none.
// (Asked of the system's routes; nothing is sent.)
uint32_t OwnAddress();
bool Unreachable();               // within the last few seconds the PC called said that nobody listens there
bool SameHome(uint32_t address); // the address this PC would call it from begins with the same three numbers
void Forget(); // "any": the other game has gone, and the next one to call may be another PC
} // namespace race_link_socket
