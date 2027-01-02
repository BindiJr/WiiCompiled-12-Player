#include "race_link_socket.h"

#include "race_link_line.h"

#include <chrono>
#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace race_link_socket {
namespace {
#if defined(_WIN32)
using Socket = SOCKET;
constexpr Socket kNone = INVALID_SOCKET;
#else
using Socket = int;
constexpr Socket kNone = -1;
#endif
Socket g_socket = kNone;
sockaddr_in g_peer{}; // (port 0: nobody yet)
bool g_any = false;
std::chrono::steady_clock::time_point g_unreachable{};

// The address this PC would call `to` from, 0 none. (Nothing is sent.)
uint32_t From(uint32_t to);

sockaddr_in Address(uint16_t port, uint32_t address) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(address);
    a.sin_port = htons(port);
    return a;
}
} // namespace

bool Open(uint16_t port, uint16_t peerPort, const char* peerHost) {
    uint32_t peer = INADDR_LOOPBACK;
    const bool anyHere = peerHost != nullptr && std::strcmp(peerHost, "anyhere") == 0;
    g_any = anyHere || (peerHost != nullptr && std::strcmp(peerHost, "any") == 0);
    if (!g_any && peerHost != nullptr && peerHost[0] != 0) {
        unsigned a = 256, b = 256, c = 256, d = 256;
        char more = 0;
        if (std::sscanf(peerHost, "%u.%u.%u.%u%c", &a, &b, &c, &d, &more) != 4 || a > 255 || b > 255 || c > 255 || d > 255) {
            return false;
        }
        peer = a << 24 | b << 16 | c << 8 | d;
        if (!race_link_line::PrivateAddress(peer)) {
            return false;
        }
    }
#if defined(_WIN32)
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return false;
    }
#endif
    g_socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_socket == kNone) {
        return false;
    }
#if defined(_WIN32)
    u_long on = 1;
    bool ok = ::ioctlsocket(g_socket, FIONBIO, &on) == 0;
#else
    bool ok = ::fcntl(g_socket, F_SETFL, O_NONBLOCK) == 0;
#endif
    const sockaddr_in here = Address(port, anyHere || (!g_any && peer >> 24 == 127) ? INADDR_LOOPBACK : INADDR_ANY);
    g_peer = g_any ? sockaddr_in{} : Address(peerPort, peer);
    ok = ok && ::bind(g_socket, reinterpret_cast<const sockaddr*>(&here), sizeof(here)) == 0;
    if (!ok) {
#if defined(_WIN32)
        ::closesocket(g_socket);
#else
        ::close(g_socket);
#endif
        g_socket = kNone;
    }
    return ok;
}

void Close() {
    if (g_socket != kNone) {
#if defined(_WIN32)
        ::closesocket(g_socket);
#else
        ::close(g_socket);
#endif
    }
    g_socket = kNone;
    g_peer = {};
    g_any = false;
    g_unreachable = {};
}

namespace {
uint32_t From(uint32_t to) {
#if defined(_WIN32)
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return 0;
    }
#endif
    const Socket s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kNone) {
        return 0;
    }
    const sockaddr_in there = Address(53, to);
    sockaddr_in here{};
    socklen_t size = sizeof(here);
    const bool ok = ::connect(s, reinterpret_cast<const sockaddr*>(&there), sizeof(there)) == 0 &&
                    ::getsockname(s, reinterpret_cast<sockaddr*>(&here), &size) == 0;
#if defined(_WIN32)
    ::closesocket(s);
#else
    ::close(s);
#endif
    return ok ? ntohl(here.sin_addr.s_addr) : 0;
}
} // namespace

uint32_t OwnAddress() {
    // (100.100.100.100 is in Tailscale's range; 192.0.2.1 is nobody's: the way out of here.)
    for (const uint32_t to : {100u << 24 | 100u << 16 | 100u << 8 | 100u, 192u << 24 | 2u << 8 | 1u}) {
        const uint32_t a = From(to);
        if (a != 0 && a >> 24 != 127 && race_link_line::PrivateAddress(a)) {
            return a;
        }
    }
    return 0;
}

void Send(const uint8_t* bytes, size_t size) {
    if (g_socket != kNone && g_peer.sin_port != 0) {
        ::sendto(g_socket, reinterpret_cast<const char*>(bytes), static_cast<int>(size), 0, reinterpret_cast<const sockaddr*>(&g_peer), sizeof(g_peer));
    }
}

size_t Receive(uint8_t* bytes, size_t room) {
    if (g_socket == kNone) {
        return 0;
    }
    for (int tries = 0; tries < 64; ++tries) {
        sockaddr_in from{};
        socklen_t size = sizeof(from);
        const auto n = ::recvfrom(g_socket, reinterpret_cast<char*>(bytes), static_cast<int>(room), 0, reinterpret_cast<sockaddr*>(&from), &size);
        if (n < 0) {
#if defined(_WIN32)
            if (WSAGetLastError() == WSAECONNRESET) { // (the peer isn't listening yet: Windows tells the next receive)
                g_unreachable = std::chrono::steady_clock::now();
                continue;
            }
#endif
            return 0;
        }
        if (n > 0 && g_any && g_peer.sin_port == 0 && race_link_line::PrivateAddress(ntohl(from.sin_addr.s_addr)) &&
            race_link_line::OurMessage(bytes, static_cast<size_t>(n))) {
            g_peer = from;
        }
        if (n > 0 && from.sin_port == g_peer.sin_port && from.sin_addr.s_addr == g_peer.sin_addr.s_addr) {
            return static_cast<size_t>(n);
        }
    }
    return 0;
}

bool Unreachable() { return g_unreachable.time_since_epoch().count() != 0 && std::chrono::steady_clock::now() - g_unreachable < std::chrono::seconds(3); }
bool SameHome(uint32_t address) { return From(address) >> 8 == address >> 8; }

void Forget() {
    if (g_any) {
        g_peer = {};
    }
}
} // namespace race_link_socket
