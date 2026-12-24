// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Winsock's names and addresses: hosts, services and protocols looked up,
// addresses as text, and the protocols there are.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/winsock_state.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <string_view>

namespace reluva::x86 {

namespace {

constexpr uint32_t kFamilyInternet = 2;
constexpr uint32_t kResultSize = 512; // a thread's block for results
constexpr uint32_t kTextAt = kResultSize - 16;
constexpr size_t kMaxName = 255;

struct Service {
    const char *name;
    uint16_t port;
    bool tcp;
    bool udp;
};
// The assigned numbers (IANA) of those a game might ask for.
constexpr std::array kServices{
    Service{"echo", 7, true, true},     Service{"discard", 9, true, true},  Service{"daytime", 13, true, true},
    Service{"ftp", 21, true, false},    Service{"telnet", 23, true, false}, Service{"smtp", 25, true, false},
    Service{"time", 37, true, true},    Service{"domain", 53, true, true},  Service{"tftp", 69, false, true},
    Service{"finger", 79, true, false}, Service{"http", 80, true, false},   Service{"pop3", 110, true, false},
    Service{"nntp", 119, true, false},  Service{"ntp", 123, false, true},   Service{"imap", 143, true, false},
    Service{"https", 443, true, false},
};

struct Protocol {
    const char *name;
    uint32_t number;
};
constexpr std::array kProtocols{Protocol{"ip", 0}, Protocol{"icmp", 1}, Protocol{"tcp", 6}, Protocol{"udp", 17}};

bool same(std::string_view a, std::string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](char x, char y) { return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y)); });
}

const Service *serviceNamed(std::string_view name, std::string_view protocol) {
    for (const Service &s : kServices)
        if (same(s.name, name) &&
            (protocol.empty() || (same(protocol, "tcp") && s.tcp) || (same(protocol, "udp") && s.udp)))
            return &s;
    return nullptr;
}

const Service *serviceAt(uint32_t port, std::string_view protocol) {
    for (const Service &s : kServices)
        if (s.port == port &&
            (protocol.empty() || (same(protocol, "tcp") && s.tcp) || (same(protocol, "udp") && s.udp)))
            return &s;
    return nullptr;
}

const Protocol *protocolNamed(std::string_view name) {
    for (const Protocol &p : kProtocols)
        if (same(p.name, name))
            return &p;
    return nullptr;
}

const Protocol *protocolNumbered(uint32_t number) {
    for (const Protocol &p : kProtocols)
        if (p.number == number)
            return &p;
    return nullptr;
}

std::string dotted(uint32_t ip) {
    std::string text = net::Address{ip, 0}.toString();
    return text.substr(0, text.find(':'));
}

/**
 * An address as inet_addr reads it: one to four numbers, decimal, octal
 * (0...) or hexadecimal (0x...), the last filling the bytes that remain.
 */
std::optional<uint32_t> parseDotted(const std::string &text) {
    std::vector<uint32_t> parts;
    const char *p = text.c_str();
    while (true) {
        if (!std::isdigit(uint8_t(*p)) || parts.size() == 4)
            return std::nullopt;
        char *end = nullptr;
        const unsigned long long v = std::strtoull(p, &end, 0);
        if (v > 0xffffffffu)
            return std::nullopt;
        parts.push_back(uint32_t(v));
        p = end;
        if (*p != '.')
            break;
        ++p;
    }
    if (*p && *p != ' ')
        return std::nullopt;
    uint32_t ip = 0;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        if (parts[i] > 0xff)
            return std::nullopt;
        ip |= parts[i] << (24 - 8 * i);
    }
    const uint64_t room = uint64_t(1) << (8 * (5 - parts.size()));
    if (parts.back() >= room)
        return std::nullopt;
    return ip | parts.back();
}

/** A structure with pointers into itself, made for where it will be. */
class Image {
public:
    Image(uint32_t base, uint32_t size) : _base(base), _bytes(size) {}
    void word(uint32_t at, uint32_t v) {
        for (uint32_t i = 0; i < 4; ++i)
            _bytes[at + i] = uint8_t(v >> (8 * i));
    }
    /** Adds text, or a word, at the end: its address. */
    ///@{
    uint32_t text(std::string_view s) {
        const uint32_t at = _base + uint32_t(_bytes.size());
        _bytes.insert(_bytes.end(), s.begin(), s.end());
        _bytes.push_back(0);
        return at;
    }
    uint32_t word(uint32_t v) {
        const uint32_t at = uint32_t(_bytes.size());
        _bytes.resize(at + 4);
        word(at, v);
        return _base + at;
    }
    ///@}
    const std::vector<uint8_t> &bytes() const { return _bytes; }

private:
    uint32_t _base;
    std::vector<uint8_t> _bytes;
};

/** What a look-up found, laid out for a place in memory; nothing if it wasn't found. */
using Found = std::function<Image(uint32_t base)>;

Found hostFound(const std::string &name, uint32_t ip) {
    return [name = name.substr(0, kMaxName), ip](uint32_t base) { // a hostent
        Image i(base, 16);
        const uint32_t none = i.word(0);
        const uint32_t address = i.word(swapped32(ip));
        const uint32_t list = i.word(address);
        i.word(0u);
        i.word(0, i.text(name));
        i.word(4, none); // aliases
        i.word(8, kFamilyInternet | 4 << 16);
        i.word(12, list);
        return i;
    };
}

Found serviceFound(const Service *s, const std::string &protocol) {
    if (!s)
        return nullptr;
    return [s, protocol](uint32_t base) { // a servent
        Image i(base, 16);
        i.word(4, i.word(0u));
        i.word(0, i.text(s->name));
        i.word(8, swapped16(s->port));
        i.word(12, i.text(!protocol.empty() ? protocol : s->tcp ? "tcp" : "udp"));
        return i;
    };
}

Found protocolFound(const Protocol *p) {
    if (!p)
        return nullptr;
    return [p](uint32_t base) { // a protoent
        Image i(base, 12);
        i.word(4, i.word(0u));
        i.word(0, i.text(p->name));
        i.word(8, p->number);
        return i;
    };
}

std::string textAt(const Cpu &c, uint32_t at) {
    return at ? c.string(at, kMaxName + 1) : std::string();
}

void writeImage(Cpu &c, uint32_t at, const Image &image) {
    for (const uint8_t b : image.bytes())
        c.write8(at++, b);
}

} // namespace

uint32_t Winsock::State::ownAddress() const {
    if (owner.address)
        return owner.address;
    // Which of the machine's addresses it's reached by: the one the system
    // would send from. Connecting a datagram socket sends nothing, and the
    // address is one kept for examples (RFC 5737).
    constexpr net::Address kElsewhere{0xc0000201, 9};
    uint32_t ip = 0;
    if (const int s = net->open(net::Sockets::kDatagram); s >= 0) {
        net::Address own;
        if (net->connect(s, kElsewhere) == net::Sockets::kOk && net->localAddress(s, own) == net::Sockets::kOk)
            ip = own.ip;
        net->close(s);
    }
    if (!ip && !net->resolve(net->hostName(), ip))
        ip = kLoopbackAddress;
    return ip;
}

bool Winsock::State::lookUp(const std::string &name, uint32_t &ip) const {
    if (const auto given = parseDotted(name)) {
        ip = *given;
        return true;
    }
    if (same(name, "localhost")) {
        ip = kLoopbackAddress;
        return true;
    }
    if (name.empty() || same(name, net->hostName())) {
        ip = ownAddress();
        return true;
    }
    const bool found = !owner.ipxOnly && net->resolve(name, ip);
    say("look up " + name + ": " + (found ? dotted(ip) : "not found"));
    return found;
}

void Winsock::State::addNames() {
    // What gethostbyname and its like find, by a call's arguments from
    // `first` on, and the error if they find nothing.
    struct Lookup {
        const char *name; // the plain call
        uint32_t ordinal;
        const char *asyncName; // WSAAsync..., which takes a window and message first
        uint32_t asyncOrdinal;
        int args;
        uint32_t error;
        std::function<Found(Cpu &c, int first)> find;
    };
    const std::vector<Lookup> lookups = {
        {"gethostbyname", 52, "WSAAsyncGetHostByName", 103, 1, wsa::kHostNotFound,
         [this](Cpu &c, int first) -> Found {
             const std::string name = textAt(c, c.arg(first));
             uint32_t ip = 0;
             return lookUp(name, ip) ? hostFound(name.empty() ? net->hostName() : name, ip) : nullptr;
         }},
        // The network can't look up a name by its address, so only this
        // machine's is known.
        {"gethostbyaddr", 51, "WSAAsyncGetHostByAddr", 102, 3, wsa::kNoData,
         [this](Cpu &c, int first) -> Found {
             if (c.arg(first + 1) != 4 || c.arg(first + 2) != kFamilyInternet || !c.valid(c.arg(first), 4))
                 return nullptr;
             const uint32_t ip = swapped32(c.read32(c.arg(first)));
             if (ip == kLoopbackAddress)
                 return hostFound("localhost", ip);
             return ip == ownAddress() ? hostFound(net->hostName(), ip) : nullptr;
         }},
        {"getprotobyname", 53, "WSAAsyncGetProtoByName", 105, 1, wsa::kNoData,
         [](Cpu &c, int first) { return protocolFound(protocolNamed(textAt(c, c.arg(first)))); }},
        {"getprotobynumber", 54, "WSAAsyncGetProtoByNumber", 104, 1, wsa::kNoData,
         [](Cpu &c, int first) { return protocolFound(protocolNumbered(c.arg(first))); }},
        {"getservbyname", 55, "WSAAsyncGetServByName", 107, 2, wsa::kNoData,
         [](Cpu &c, int first) {
             const std::string protocol = textAt(c, c.arg(first + 1));
             return serviceFound(serviceNamed(textAt(c, c.arg(first)), protocol), protocol);
         }},
        {"getservbyport", 56, "WSAAsyncGetServByPort", 106, 2, wsa::kNoData,
         [](Cpu &c, int first) {
             const std::string protocol = textAt(c, c.arg(first + 1));
             return serviceFound(serviceAt(swapped16(c.arg(first)), protocol), protocol);
         }},
    };
    for (const Lookup &l : lookups) {
        provideStarted(l.ordinal, l.name, l.args, 0, [this, find = l.find, error = l.error](Cpu &c) {
            const Found found = find(c, 0);
            if (!found) {
                setError(error);
                return 0u;
            }
            const uint32_t at = resultBlock();
            writeImage(c, at, found(at));
            return at;
        });
        // (window, message, what to look up..., buffer, size): the message
        // comes with the handle, and the error and the size needed. It's
        // looked up at once, so there's never one to cancel.
        const int args = l.args + 4;
        provideStarted(l.asyncOrdinal, l.asyncName, args, 0, [this, find = l.find, error = l.error, args](Cpu &c) {
            const uint32_t window = c.arg(0);
            const uint32_t buffer = c.arg(args - 2);
            const uint32_t size = c.arg(args - 1);
            if (!process.window(window)) {
                setError(wsa::kInvalid);
                return 0u;
            }
            uint32_t result = error << 16;
            if (const Found found = find(c, 2)) {
                const Image image = found(buffer);
                const uint32_t needed = uint32_t(image.bytes().size());
                const bool fits = needed <= size && c.valid(buffer, needed);
                if (fits)
                    writeImage(c, buffer, image);
                result = needed | (fits ? 0 : wsa::kNoBuffers) << 16;
            }
            const uint32_t request = nextRequest++;
            process.postMessage(window, c.arg(1), request, result);
            return request;
        });
    }
    provideStarted(108, "WSACancelAsyncRequest", 1, kSocketError,
                   [this](Cpu &c) { return fail(c.arg(0) && c.arg(0) < nextRequest ? wsa::kAlready : wsa::kInvalid); });
    provideStarted(57, "gethostname", 2, kSocketError, [this](Cpu &c) {
        const std::string name = net->hostName().substr(0, kMaxName);
        if (name.size() >= c.arg(1) || !c.valid(c.arg(0), c.arg(1)))
            return fail(wsa::kFault);
        c.writeString(c.arg(0), name, c.arg(1));
        return 0u;
    });

    // getaddrinfo(name, service, hints, addrinfo**): one address, in one
    // block with its sockaddr and name.
    provideStarted(0, "getaddrinfo", 4, wsa::kNotStarted, [this](Cpu &c) {
        constexpr uint32_t kPassive = 1;
        constexpr uint32_t kCanonicalName = 2;
        constexpr uint32_t kNumericHost = 4;
        constexpr uint32_t kSize = 32;
        const std::string name = textAt(c, c.arg(0));
        const std::string service = textAt(c, c.arg(1));
        const uint32_t hints = c.arg(2);
        const uint32_t out = c.arg(3);
        if (!c.valid(out, 4) || (hints && !c.valid(hints, kSize)))
            return wsa::kInvalid;
        c.write32(out, 0);
        const auto hint = [&](uint32_t at) { return hints ? c.read32(hints + at) : 0; };
        const uint32_t flags = hint(0);
        const uint32_t type = hint(8);
        if (!c.arg(0) && !c.arg(1))
            return wsa::kHostNotFound;
        if (hint(4) && hint(4) != kFamilyInternet)
            return wsa::kFamilyNotSupported;
        if (type > 2)
            return wsa::kSocketTypeNotSupported;
        uint32_t port = 0;
        if (!service.empty()) {
            if (std::all_of(service.begin(), service.end(), [](char ch) { return std::isdigit(uint8_t(ch)); }))
                port = uint32_t(std::strtoul(service.c_str(), nullptr, 10)) & 0xffff;
            else if (const Service *s = serviceNamed(service, type == 1 ? "tcp" : type == 2 ? "udp" : ""))
                port = s->port;
            else
                return wsa::kTypeNotFound;
        }
        uint32_t ip = (flags & kPassive) ? 0 : kLoopbackAddress;
        if (c.arg(0) && (((flags & kNumericHost) && !parseDotted(name)) || !lookUp(name, ip)))
            return wsa::kHostNotFound;
        const uint32_t at = process.memory().alloc(kSize + kSocketAddressSize + uint32_t(kMaxName) + 1);
        Image i(at, kSize);
        i.word(4, kFamilyInternet);
        i.word(8, type);
        i.word(12, hint(12));
        i.word(16, kSocketAddressSize);
        i.word(24, i.word(kFamilyInternet | swapped16(port) << 16));
        i.word(swapped32(ip));
        i.word(0u);
        i.word(0u);
        if (flags & kCanonicalName)
            i.word(20, i.text(name));
        writeImage(c, at, i);
        c.write32(out, at);
        return 0u;
    });
    provide(0, "freeaddrinfo", 1, [this](Cpu &c) {
        process.memory().free(c.arg(0));
        return 0u;
    });
    // getnameinfo(sockaddr, length, host, size, service, size, flags)
    provideStarted(0, "getnameinfo", 7, wsa::kNotStarted, [this](Cpu &c) {
        constexpr uint32_t kNumericHost = 2;
        constexpr uint32_t kNameRequired = 4;
        constexpr uint32_t kNumericService = 8;
        constexpr uint32_t kDatagramService = 16;
        net::Address a;
        if (const uint32_t e = readSocketAddress(c, c.arg(0), c.arg(1), a))
            return e;
        const uint32_t flags = c.arg(6);
        const auto put = [&c](uint32_t at, uint32_t size, const std::string &text) {
            if (!at || !size)
                return true;
            if (text.size() >= size || !c.valid(at, size))
                return false;
            c.writeString(at, text, size);
            return true;
        };
        std::string host = dotted(a.ip);
        if (!(flags & kNumericHost)) {
            if (a.ip == kLoopbackAddress || a.ip == ownAddress())
                host = net->hostName();
            else if (flags & kNameRequired)
                return wsa::kHostNotFound;
        }
        const Service *s =
            (flags & kNumericService) ? nullptr : serviceAt(a.port, (flags & kDatagramService) ? "udp" : "tcp");
        return put(c.arg(2), c.arg(3), host) && put(c.arg(4), c.arg(5), s ? s->name : std::to_string(a.port))
                   ? 0u
                   : wsa::kFault;
    });
}

uint32_t Winsock::State::resultBlock() {
    uint32_t &at = results[thread()];
    if (!at)
        at = process.memory().alloc(kResultSize);
    return at;
}

void Winsock::State::addAddresses() {
    for (const auto &[ordinal, name] : {std::pair{9u, "htons"}, std::pair{15u, "ntohs"}})
        provide(ordinal, name, 1, [](Cpu &c) { return swapped16(c.arg(0)); });
    for (const auto &[ordinal, name] : {std::pair{8u, "htonl"}, std::pair{14u, "ntohl"}})
        provide(ordinal, name, 1, [](Cpu &c) { return swapped32(c.arg(0)); });
    // WSAHtons(socket, value, out*) and its like
    for (const auto &[name, wide] : {std::pair{"WSAHtons", false}, std::pair{"WSANtohs", false},
                                     std::pair{"WSAHtonl", true}, std::pair{"WSANtohl", true}})
        provideSocket(0, name, 3, [this, wide = wide](Cpu &c, uint32_t, Socket &) {
            if (!c.valid(c.arg(2), wide ? 4 : 2))
                return fail(wsa::kFault);
            if (wide)
                c.write32(c.arg(2), swapped32(c.arg(1)));
            else
                c.write16(c.arg(2), uint16_t(swapped16(c.arg(1))));
            return 0u;
        });
    provide(10, "inet_addr", 1, [](Cpu &c) {
        const auto ip = parseDotted(textAt(c, c.arg(0)));
        return ip ? swapped32(*ip) : 0xffffffffu; // INADDR_NONE
    });
    provide(11, "inet_ntoa", 1, [this](Cpu &c) {
        const uint32_t at = resultBlock() + kTextAt; // clear of gethostbyname's
        c.writeString(at, dotted(swapped32(c.arg(0))), 16);
        return at;
    });

    // WSAAddressToString(sockaddr, length, WSAPROTOCOL_INFO*, text, size*)
    // and WSAStringToAddress(text, family, WSAPROTOCOL_INFO*, sockaddr, length*)
    for (const bool wide : {false, true}) {
        const std::string suffix = wide ? "W" : "A";
        provideStarted(0, "WSAAddressToString" + suffix, 5, kSocketError, [this, wide](Cpu &c) {
            net::Address a;
            if (const uint32_t e = readSocketAddress(c, c.arg(0), c.arg(1), a))
                return fail(e);
            const std::string text = a.port ? a.toString() : dotted(a.ip);
            const uint32_t size = uint32_t(text.size()) + 1;
            if (!c.valid(c.arg(4), 4))
                return fail(wsa::kFault);
            const bool fits = c.read32(c.arg(4)) >= size && c.valid(c.arg(3), wide ? 2 * size : size);
            c.write32(c.arg(4), size);
            if (!fits)
                return fail(wsa::kFault);
            if (wide)
                writeWide(c, c.arg(3), text, size);
            else
                c.writeString(c.arg(3), text, size);
            return 0u;
        });
        provideStarted(0, "WSAStringToAddress" + suffix, 5, kSocketError, [this, wide](Cpu &c) {
            const std::string text = wide ? wideString(c, c.arg(0), kMaxName) : textAt(c, c.arg(0));
            const size_t colon = text.find(':');
            const auto ip = parseDotted(text.substr(0, colon));
            const uint32_t port =
                colon == std::string::npos ? 0 : uint32_t(std::strtoul(text.c_str() + colon + 1, nullptr, 10));
            if (c.arg(1) != kFamilyInternet || !ip || port > 0xffff)
                return fail(wsa::kInvalid);
            if (!c.valid(c.arg(4), 4) || !writeSocketAddress(c, c.arg(3), c.arg(4), {*ip, uint16_t(port)}))
                return fail(wsa::kFault);
            return 0u;
        });
        // WSAEnumProtocols(protocols wanted, WSAPROTOCOL_INFO*, size*): TCP and UDP
        provideStarted(0, "WSAEnumProtocols" + suffix, 3, kSocketError, [this, wide](Cpu &c) {
            // Guaranteed delivery and order, closing gracefully; connectionless,
            // keeping messages whole, able to broadcast.
            constexpr uint32_t kTcpFlags = 0x26;
            constexpr uint32_t kUdpFlags = 0x209;
            constexpr uint32_t kNameAt = 116;
            const uint32_t each = kNameAt + (wide ? 512 : 256);
            std::vector<bool> tcp;
            for (const bool stream : {true, false}) {
                bool wanted = !c.arg(0);
                for (uint32_t at = c.arg(0); at && c.valid(at, 4) && c.read32(at); at += 4)
                    wanted = wanted || c.read32(at) == (stream ? 6u : 17u);
                if (wanted)
                    tcp.push_back(stream);
            }
            const uint32_t size = each * uint32_t(tcp.size());
            if (!c.valid(c.arg(2), 4))
                return fail(wsa::kFault);
            const bool fits = c.read32(c.arg(2)) >= size && c.valid(c.arg(1), size);
            c.write32(c.arg(2), size);
            if (!fits)
                return fail(wsa::kNoBuffers);
            uint32_t at = c.arg(1);
            for (const bool stream : tcp) {
                Image i(at, each);
                i.word(0, stream ? kTcpFlags : kUdpFlags);
                i.word(16, 8);                    // answers for protocol 0 too
                i.word(36, stream ? 1001 : 1002); // its number in the catalogue: any
                i.word(40, 1);                    // a protocol of its own, not a layer on another
                i.word(72, 2);                    // Winsock 2's
                i.word(76, kFamilyInternet);
                i.word(80, kSocketAddressSize);
                i.word(84, kSocketAddressSize);
                i.word(88, stream ? 1 : 2);
                i.word(92, stream ? 6 : 17);
                i.word(108, stream ? 0 : 65507);
                writeImage(c, at, i);
                const std::string name = stream ? "TCP/IP" : "UDP/IP";
                if (wide)
                    writeWide(c, at + kNameAt, name, 256);
                else
                    c.writeString(at + kNameAt, name, 256);
                at += each;
            }
            return uint32_t(tcp.size());
        });
    }
}

} // namespace reluva::x86
