#include "race_link_socket.h"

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
sockaddr_in g_peer{};

sockaddr_in Local(uint16_t port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons(port);
    return a;
}
} // namespace

bool Open(uint16_t port, uint16_t peerPort) {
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
    const sockaddr_in here = Local(port);
    g_peer = Local(peerPort);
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

void Send(const uint8_t* bytes, size_t size) {
    if (g_socket != kNone) {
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
                continue;
            }
#endif
            return 0;
        }
        if (n > 0 && from.sin_port == g_peer.sin_port && from.sin_addr.s_addr == g_peer.sin_addr.s_addr) {
            return static_cast<size_t>(n);
        }
    }
    return 0;
}
} // namespace race_link_socket
