// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/networking/sockets/socket_net.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
using SocketHandle = SOCKET;
constexpr SocketHandle kNoSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
constexpr SocketHandle kNoSocket = -1;
#endif

namespace reluva::net {

namespace {

#ifdef _WIN32
// Winsock is started once, the first time a socket is wanted.
bool startSockets() {
    static const bool started = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}
void closeSocket(SocketHandle s) {
    closesocket(s);
}
std::string lastError() {
    return "Winsock error " + std::to_string(WSAGetLastError());
}
#else
bool startSockets() {
    return true;
}
void closeSocket(SocketHandle s) {
    close(s);
}
std::string lastError() {
    return std::strerror(errno);
}
#endif

// If an fd_set has room for it: on Windows it's a list, elsewhere a bit for
// each number up to FD_SETSIZE.
bool selectable(SocketHandle s) {
#ifdef _WIN32
    return s != kNoSocket;
#else
    return s >= 0 && s < FD_SETSIZE;
#endif
}

#ifdef _WIN32
constexpr int kNoSignal = 0;
#else
constexpr int kNoSignal = MSG_NOSIGNAL;
#endif

class SystemSocket : public UdpSocket {
public:
    SystemSocket(SocketHandle s, uint16_t port) : _s(s), _port(port) {}
    ~SystemSocket() override { closeSocket(_s); }
    SystemSocket(const SystemSocket &) = delete;
    SystemSocket &operator=(const SystemSocket &) = delete;

    uint16_t port() const override { return _port; }

    bool send(const Address &to, const std::vector<uint8_t> &data) override {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(to.ip);
        a.sin_port = htons(to.port);
        const auto sent = sendto(_s, reinterpret_cast<const char *>(data.data()), int(data.size()), 0,
                                 reinterpret_cast<const sockaddr *>(&a), sizeof a);
        return sent >= 0 && size_t(sent) == data.size();
    }

    bool receive(Address &from, std::vector<uint8_t> &data) override {
        // Datagrams that can't be read (a port that refused an earlier
        // one, on Windows) are skipped.
        for (int tries = 0; tries < 16; ++tries) {
            sockaddr_in a{};
            socklen_t length = sizeof a;
            data.resize(65536);
            const auto got = recvfrom(_s, reinterpret_cast<char *>(data.data()), int(data.size()), 0,
                                      reinterpret_cast<sockaddr *>(&a), &length);
            if (got < 0) {
#ifdef _WIN32
                if (WSAGetLastError() == WSAECONNRESET || WSAGetLastError() == WSAEMSGSIZE)
                    continue;
#endif
                data.clear();
                return false;
            }
            data.resize(size_t(got));
            from = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
            return true;
        }
        data.clear();
        return false;
    }

private:
    SocketHandle _s;
    uint16_t _port;
};

// The system's sockets by number (Sockets): all non-blocking.
class SystemSockets : public Sockets {
public:
    ~SystemSockets() override {
        for (const auto &[n, s] : _sockets)
            closeSocket(s);
    }

    int open(Type type) override {
        if (!startSockets())
            return -1;
        const SocketHandle s =
            socket(AF_INET, type == kStream ? SOCK_STREAM : SOCK_DGRAM, type == kStream ? IPPROTO_TCP : IPPROTO_UDP);
        if (s == kNoSocket)
            return -1;
        return add(s);
    }

    void close(int n) override {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _sockets.find(n);
        if (it == _sockets.end())
            return;
        closeSocket(it->second);
        _sockets.erase(it);
    }

    Result bind(int n, const Address &at) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        const sockaddr_in a = address(at);
        return ::bind(s, reinterpret_cast<const sockaddr *>(&a), sizeof a) == 0 ? kOk : error();
    }

    Result listen(int n, int backlog) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        return ::listen(s, backlog) == 0 ? kOk : error();
    }

    Result accept(int n, int &accepted, Address &from) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        sockaddr_in a{};
        socklen_t length = sizeof a;
        const SocketHandle got = ::accept(s, reinterpret_cast<sockaddr *>(&a), &length);
        if (got == kNoSocket)
            return error();
        from = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
        accepted = add(got);
        return kOk;
    }

    Result connect(int n, const Address &to) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        const sockaddr_in a = address(to);
        if (::connect(s, reinterpret_cast<const sockaddr *>(&a), sizeof a) == 0)
            return kOk;
        const Result r = error();
        return r == kWouldBlock ? kInProgress : r;
    }

    Result send(int n, const uint8_t *data, size_t size, size_t &done) override {
        done = 0;
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        const auto sent = ::send(s, reinterpret_cast<const char *>(data), int(size), kNoSignal);
        if (sent < 0)
            return error();
        done = size_t(sent);
        return kOk;
    }

    Result receive(int n, uint8_t *data, size_t size, size_t &done, bool peek) override {
        done = 0;
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        const auto got = ::recv(s, reinterpret_cast<char *>(data), int(size), peek ? MSG_PEEK : 0);
        if (got < 0)
            return error();
        done = size_t(got);
        return kOk;
    }

    Result sendTo(int n, const Address &to, const uint8_t *data, size_t size) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        const sockaddr_in a = address(to);
        const auto sent = ::sendto(s, reinterpret_cast<const char *>(data), int(size), kNoSignal,
                                   reinterpret_cast<const sockaddr *>(&a), sizeof a);
        return sent >= 0 ? kOk : error();
    }

    Result receiveFrom(int n, uint8_t *data, size_t size, size_t &done, Address &from, bool peek) override {
        done = 0;
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        sockaddr_in a{};
        socklen_t length = sizeof a;
        const auto got = ::recvfrom(s, reinterpret_cast<char *>(data), int(size), peek ? MSG_PEEK : 0,
                                    reinterpret_cast<sockaddr *>(&a), &length);
        if (got < 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEMSGSIZE) { // cut short, as Winsock does it
                done = size;
                from = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
                return kOk;
            }
#endif
            return error();
        }
        done = size_t(got);
        from = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
        return kOk;
    }

    Result setOption(int n, Option option, int value) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        int level = SOL_SOCKET;
        int name = 0;
        switch (option) {
        case kBroadcast:
            name = SO_BROADCAST;
            break;
        case kNoDelay:
            level = IPPROTO_TCP, name = TCP_NODELAY;
            break;
        case kReuseAddress:
            name = SO_REUSEADDR;
            break;
        case kKeepAlive:
            name = SO_KEEPALIVE;
            break;
        case kReceiveBuffer:
            name = SO_RCVBUF;
            break;
        case kSendBuffer:
            name = SO_SNDBUF;
            break;
        case kLinger: {
            linger l{};
            l.l_onoff = value >= 0;
            l.l_linger = decltype(l.l_linger)(std::max(value, 0));
            return setsockopt(s, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char *>(&l), sizeof l) == 0 ? kOk
                                                                                                           : error();
        }
        }
        return setsockopt(s, level, name, reinterpret_cast<const char *>(&value), sizeof value) == 0 ? kOk : error();
    }

    Result shutdown(int n, int how) override {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        return ::shutdown(s, how) == 0 ? kOk : error();
    }

    Result localAddress(int n, Address &out) override { return name(n, out, false); }
    Result peerAddress(int n, Address &out) override { return name(n, out, true); }

    Result pending(int n, uint32_t &bytes) override {
        bytes = 0;
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
#ifdef _WIN32
        u_long count = 0;
        if (ioctlsocket(s, FIONREAD, &count) != 0)
            return error();
#else
        int count = 0;
        if (ioctl(s, FIONREAD, &count) != 0)
            return error();
#endif
        bytes = uint32_t(count);
        return kOk;
    }

    Ready ready(int n, int timeoutMs) override {
        Ready r;
        SocketHandle s;
        if (!find(n, s)) {
            r.failed = true;
            r.why = kInvalid;
            return r;
        }
        if (!selectable(s))
            return r;
        fd_set read;
        fd_set write;
        fd_set failed;
        FD_ZERO(&read);
        FD_ZERO(&write);
        FD_ZERO(&failed);
        FD_SET(s, &read);
        FD_SET(s, &write);
        FD_SET(s, &failed);
        timeval t{};
        t.tv_sec = timeoutMs / 1000;
        t.tv_usec = (timeoutMs % 1000) * 1000;
        if (::select(int(s) + 1, &read, &write, &failed, &t) <= 0)
            return r;
        r.read = FD_ISSET(s, &read);
        r.write = FD_ISSET(s, &write);
        r.failed = FD_ISSET(s, &failed);
        // A connect that failed shows as writable with an error waiting.
        int pendingError = 0;
        socklen_t length = sizeof pendingError;
        if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&pendingError), &length) == 0 &&
            pendingError) {
            r.failed = true;
            r.write = false;
            r.why = result(pendingError);
        } else if (r.failed) {
            r.why = kFailed;
        }
        return r;
    }

    std::string hostName() override {
        if (!startSockets())
            return "localhost";
        char name[256] = {};
        if (gethostname(name, sizeof name - 1) != 0)
            return "localhost";
        return name;
    }

    bool resolve(const std::string &host, uint32_t &ip) override { return resolveSystemHost(host, ip); }

private:
    std::mutex _mutex;
    std::map<int, SocketHandle> _sockets;
    int _next = 1;

    int add(SocketHandle s) {
#ifdef _WIN32
        u_long nonBlocking = 1;
        ioctlsocket(s, FIONBIO, &nonBlocking);
#else
        fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
        std::lock_guard<std::mutex> lock(_mutex);
        _sockets[_next] = s;
        return _next++;
    }

    bool find(int n, SocketHandle &s) {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _sockets.find(n);
        if (it == _sockets.end())
            return false;
        s = it->second;
        return true;
    }

    static sockaddr_in address(const Address &at) {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(at.ip);
        a.sin_port = htons(at.port);
        return a;
    }

    Result name(int n, Address &out, bool peer) {
        SocketHandle s;
        if (!find(n, s))
            return kInvalid;
        sockaddr_in a{};
        socklen_t length = sizeof a;
        const int r = peer ? getpeername(s, reinterpret_cast<sockaddr *>(&a), &length)
                           : getsockname(s, reinterpret_cast<sockaddr *>(&a), &length);
        if (r != 0)
            return error();
        out = {ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)};
        return kOk;
    }

    // The last call's error, as a Result.
    static Result error() {
#ifdef _WIN32
        return result(WSAGetLastError());
#else
        return result(errno);
#endif
    }

    // One of the system's error numbers, as a Result.
    static Result result(int code) {
#ifdef _WIN32
        switch (code) {
        case WSAEWOULDBLOCK:
            return kWouldBlock;
        case WSAEINPROGRESS:
        case WSAEALREADY:
            return kInProgress;
        case WSAECONNREFUSED:
            return kRefused;
        case WSAECONNRESET:
        case WSAECONNABORTED:
        case WSAENETRESET:
            return kReset;
        case WSAENOTCONN:
            return kNotConnected;
        case WSAEADDRINUSE:
            return kAddressInUse;
        case WSAEADDRNOTAVAIL:
            return kAddressNotAvailable;
        case WSAENETUNREACH:
        case WSAEHOSTUNREACH:
            return kUnreachable;
        case WSAETIMEDOUT:
            return kTimedOut;
        case WSAEINVAL:
        case WSAENOTSOCK:
        case WSAEISCONN:
            return kInvalid;
        default:
            return kFailed;
        }
#else
        switch (code) {
        case EAGAIN:
#if EWOULDBLOCK != EAGAIN
        case EWOULDBLOCK:
#endif
            return kWouldBlock;
        case EINPROGRESS:
        case EALREADY:
            return kInProgress;
        case ECONNREFUSED:
            return kRefused;
        case ECONNRESET:
        case ECONNABORTED:
        case EPIPE:
            return kReset;
        case ENOTCONN:
            return kNotConnected;
        case EADDRINUSE:
            return kAddressInUse;
        case EADDRNOTAVAIL:
            return kAddressNotAvailable;
        case ENETUNREACH:
        case EHOSTUNREACH:
            return kUnreachable;
        case ETIMEDOUT:
            return kTimedOut;
        case EINVAL:
        case ENOTSOCK:
        case EISCONN:
        case EBADF:
            return kInvalid;
        default:
            return kFailed;
        }
#endif
    }
};

} // namespace

std::shared_ptr<Sockets> systemSockets() {
    return std::make_shared<SystemSockets>();
}

std::unique_ptr<UdpSocket> openSystemUdp(uint16_t port, std::string &error) {
    if (!startSockets()) {
        error = "Cannot start the network";
        return nullptr;
    }
    const SocketHandle s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kNoSocket) {
        error = "Cannot open a socket: " + lastError();
        return nullptr;
    }
#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket(s, FIONBIO, &nonBlocking);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    const int on = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char *>(&on), sizeof on);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(port);
    if (bind(s, reinterpret_cast<const sockaddr *>(&a), sizeof a) != 0) {
        error = "Cannot use port " + std::to_string(port) + ": " + lastError();
        closeSocket(s);
        return nullptr;
    }
    socklen_t length = sizeof a;
    getsockname(s, reinterpret_cast<sockaddr *>(&a), &length);
    return std::make_unique<SystemSocket>(s, ntohs(a.sin_port));
}

bool resolveSystemHost(const std::string &host, uint32_t &ip) {
    Address parsed;
    if (parseAddress(host, 0, parsed)) {
        ip = parsed.ip;
        return true;
    }
    if (!startSockets())
        return false;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo *found = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found)
        return false;
    ip = ntohl(reinterpret_cast<const sockaddr_in *>(found->ai_addr)->sin_addr.s_addr);
    freeaddrinfo(found);
    return true;
}

namespace {

// The machine's address on a network it's on, and that network's broadcast address.
struct OwnAddress {
    uint32_t ip = 0;
    uint32_t broadcast = 0;
};

std::vector<OwnAddress> ownAddresses() {
    std::vector<OwnAddress> out;
#ifdef _WIN32
    if (!startSockets())
        return out;
    ULONG size = 16384;
    std::vector<uint8_t> buffer;
    ULONG result = ERROR_BUFFER_OVERFLOW;
    for (int tries = 0; tries < 3 && result == ERROR_BUFFER_OVERFLOW; ++tries) {
        buffer.resize(size);
        result =
            GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                                 nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data()), &size);
    }
    if (result != NO_ERROR)
        return out;
    for (auto *a = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data()); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
            continue;
        for (auto *u = a->FirstUnicastAddress; u; u = u->Next) {
            if (u->Address.lpSockaddr->sa_family != AF_INET || u->OnLinkPrefixLength == 0 ||
                u->OnLinkPrefixLength >= 32)
                continue;
            const uint32_t ip = ntohl(reinterpret_cast<const sockaddr_in *>(u->Address.lpSockaddr)->sin_addr.s_addr);
            const uint32_t mask = 0xffffffffu << (32 - u->OnLinkPrefixLength);
            out.push_back({ip, ip | ~mask});
        }
    }
#else
    ifaddrs *list = nullptr;
    if (getifaddrs(&list) != 0)
        return out;
    for (ifaddrs *i = list; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_BROADCAST) &&
            (i->ifa_flags & IFF_UP) && i->ifa_broadaddr)
            out.push_back({ntohl(reinterpret_cast<const sockaddr_in *>(i->ifa_addr)->sin_addr.s_addr),
                           ntohl(reinterpret_cast<const sockaddr_in *>(i->ifa_broadaddr)->sin_addr.s_addr)});
    freeifaddrs(list);
#endif
    return out;
}

} // namespace

std::vector<uint32_t> systemBroadcastAddresses() {
    std::vector<uint32_t> out;
    for (const OwnAddress &each : ownAddresses())
        if (each.broadcast && each.broadcast != 0xffffffffu &&
            std::find(out.begin(), out.end(), each.broadcast) == out.end())
            out.push_back(each.broadcast);
    return out;
}

std::vector<uint32_t> systemLocalAddresses() {
    std::vector<uint32_t> out;
    for (const OwnAddress &each : ownAddresses())
        out.push_back(each.ip);
    return out;
}

bool systemHttpExchange(const Address &to, const std::string &request, std::string &response, uint32_t &localIp,
                        int timeoutMs) {
    response.clear();
    if (!startSockets())
        return false;
    const SocketHandle s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kNoSocket)
        return false;
#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket(s, FIONBIO, &nonBlocking);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(to.ip);
    a.sin_port = htons(to.port);
    connect(s, reinterpret_cast<const sockaddr *>(&a), sizeof a);
    const auto start = std::chrono::steady_clock::now();
    auto left = [&] {
        const auto spent =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        return std::max<long long>(0, timeoutMs - spent);
    };
    // Waits until it can write (connected) or read.
    auto wait = [&](bool writing) {
        if (!selectable(s))
            return false;
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        timeval tv{};
        const long long ms = left();
        tv.tv_sec = long(ms / 1000);
        tv.tv_usec = long(ms % 1000 * 1000);
        return select(int(s) + 1, writing ? nullptr : &set, writing ? &set : nullptr, nullptr, &tv) > 0;
    };
    bool ok = wait(true);
    if (ok) {
        int err = 0;
        socklen_t length = sizeof err;
        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&err), &length);
        ok = err == 0;
    }
    for (size_t sent = 0; ok && sent < request.size();) {
        // Waits for room first: a send that then fails means it's closed.
        const auto n = wait(true) ? ::send(s, request.data() + sent, int(request.size() - sent), kNoSignal) : 0;
        if (n > 0)
            sent += size_t(n);
        else
            ok = false;
    }
    if (ok) {
        sockaddr_in local{};
        socklen_t length = sizeof local;
        getsockname(s, reinterpret_cast<sockaddr *>(&local), &length);
        localIp = ntohl(local.sin_addr.s_addr);
    }
    char buffer[4096];
    while (ok && response.size() < (1u << 20) && left() > 0) {
        if (!wait(false))
            break;
        const auto n = recv(s, buffer, int(sizeof buffer), 0);
        if (n <= 0)
            break; // closed (or failed)
        response.append(buffer, size_t(n));
    }
    closeSocket(s);
    return ok && !response.empty();
}

std::vector<uint32_t> systemGateways() {
    std::vector<uint32_t> out;
#ifdef _WIN32
    if (!startSockets())
        return out;
    ULONG size = 16384;
    std::vector<uint8_t> buffer;
    ULONG result = ERROR_BUFFER_OVERFLOW;
    for (int tries = 0; tries < 3 && result == ERROR_BUFFER_OVERFLOW; ++tries) {
        buffer.resize(size);
        result = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr,
                                      reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data()), &size);
    }
    if (result != NO_ERROR)
        return out;
    for (auto *a = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data()); a; a = a->Next)
        for (auto *g = a->FirstGatewayAddress; g && a->OperStatus == IfOperStatusUp; g = g->Next)
            if (g->Address.lpSockaddr->sa_family == AF_INET)
                out.push_back(ntohl(reinterpret_cast<const sockaddr_in *>(g->Address.lpSockaddr)->sin_addr.s_addr));
#elif defined(__linux__)
    // Each route: interface, destination, gateway (hex, in the machine's
    // byte order), flags...; the default route's destination is 0.
    if (FILE *f = std::fopen("/proc/net/route", "r")) {
        char line[256];
        bool heading = true;
        while (std::fgets(line, sizeof line, f)) {
            if (std::exchange(heading, false))
                continue;
            char name[64];
            unsigned destination = 0;
            unsigned gateway = 0;
            unsigned flags = 0;
            if (std::sscanf(line, "%63s %x %x %x", name, &destination, &gateway, &flags) == 4 && destination == 0 &&
                gateway && (flags & 2))
                out.push_back(ntohl(gateway));
        }
        std::fclose(f);
    }
#endif
    return out;
}

} // namespace reluva::net
