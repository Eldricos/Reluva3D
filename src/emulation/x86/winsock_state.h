// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/winsock.h"

#include <array>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

// Winsock's error numbers (winsock2.h).
namespace wsa {
constexpr uint32_t kInvalidHandle = 6;
constexpr uint32_t kInvalidParameter = 87;
constexpr uint32_t kOperationAborted = 995;
constexpr uint32_t kIoIncomplete = 996;
constexpr uint32_t kIoPending = 997;
constexpr uint32_t kInterrupted = 10004;
constexpr uint32_t kAccess = 10013;
constexpr uint32_t kFault = 10014;
constexpr uint32_t kInvalid = 10022;
constexpr uint32_t kTooManySockets = 10024;
constexpr uint32_t kWouldBlock = 10035;
constexpr uint32_t kAlready = 10037;
constexpr uint32_t kNotSocket = 10038;
constexpr uint32_t kMessageSize = 10040;
constexpr uint32_t kPrototype = 10041;
constexpr uint32_t kNoProtocolOption = 10042;
constexpr uint32_t kProtocolNotSupported = 10043;
constexpr uint32_t kSocketTypeNotSupported = 10044;
constexpr uint32_t kOperationNotSupported = 10045;
constexpr uint32_t kFamilyNotSupported = 10047;
constexpr uint32_t kAddressInUse = 10048;
constexpr uint32_t kAddressNotAvailable = 10049;
constexpr uint32_t kNetworkDown = 10050;
constexpr uint32_t kUnreachable = 10051;
constexpr uint32_t kReset = 10054;
constexpr uint32_t kNoBuffers = 10055;
constexpr uint32_t kIsConnected = 10056;
constexpr uint32_t kNotConnected = 10057;
constexpr uint32_t kShutdown = 10058;
constexpr uint32_t kTimedOut = 10060;
constexpr uint32_t kRefused = 10061;
constexpr uint32_t kSystemNotReady = 10091;
constexpr uint32_t kVersionNotSupported = 10092;
constexpr uint32_t kNotStarted = 10093;
constexpr uint32_t kTypeNotFound = 10109;
constexpr uint32_t kHostNotFound = 11001;
constexpr uint32_t kNoData = 11004;
} // namespace wsa

constexpr uint32_t kSocketError = 0xffffffffu; // INVALID_SOCKET too
constexpr uint32_t kForever = 0xffffffffu;
constexpr uint32_t kSocketAddressSize = 16; // sockaddr_in
constexpr uint32_t kIpxAddressSize = 14;    // SOCKADDR_IPX
constexpr uint32_t kLoopbackAddress = 0x7f000001;

/** A result of the network's as Winsock's error number; 0 for none. */
uint32_t winsockError(net::Sockets::Result r);
/** Reads a sockaddr_in; 0, or the error. */
uint32_t readSocketAddress(const Cpu &c, uint32_t at, uint32_t length, net::Address &out);
/** Writes a sockaddr_in, `lengthAt` its size in and out (0: there's room); false if there's no room. */
bool writeSocketAddress(Cpu &c, uint32_t at, uint32_t lengthAt, const net::Address &a);
/** Bytes swapped from the network's order, or to it. */
///@{
constexpr uint32_t swapped16(uint32_t v) {
    return ((v & 0xff) << 8) | ((v >> 8) & 0xff);
}
constexpr uint32_t swapped32(uint32_t v) {
    return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24);
}
///@}

struct Winsock::State {
    /** What a socket tells the program of (FD_READ to FD_CLOSE), by its bit. */
    enum Event { kRead, kWrite, kOutOfBand, kAccept, kConnect, kClose, kEvents = 10 };

    struct Socket {
        int number = -1; // the network's
        bool stream = false;
        bool ipx = false; // its datagrams carried over UDP
        bool nonBlocking = false;
        bool overlapped = true;
        bool bound = false;
        bool noReceive = false; // shut
        bool noSend = false;
        enum { kIdle, kListening, kConnecting, kConnected, kFailed } state = kIdle;
        bool connected = false; // by connect(): there's an FD_CONNECT to tell
        uint32_t failure = 0;   // why the connection failed or ended
        uint32_t error = 0;     // SO_ERROR
        uint32_t receiveTimeout = 0;
        uint32_t sendTimeout = 0;
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> options; // (level, name) as set
        // What the program asked to be told of (WSAAsyncSelect's window and
        // message, or WSAEventSelect's event), as bits; those that may be
        // told now; and those told by the event and not yet read.
        uint32_t window = 0;
        uint32_t message = 0;
        uint32_t event = 0;
        uint32_t wanted = 0;
        uint32_t armed = 0;
        uint32_t recorded = 0;
        std::array<uint32_t, kEvents> errors{};
    };

    /** A WSABUF. */
    struct Buffer {
        uint32_t address = 0;
        uint32_t size = 0;
    };
    /** Where a call sends from or receives to. */
    struct Transfer {
        bool receive = false;
        bool peek = false;
        std::vector<Buffer> buffers;    // to receive into
        std::vector<uint8_t> data;      // to send
        size_t sent = 0;                // of it, by a stream
        std::optional<net::Address> to; // sendto's
        uint32_t from = 0;              // recvfrom's
        uint32_t fromLength = 0;
        uint32_t bytes = 0; // the result
    };
    /** An overlapped call under way. */
    struct Operation {
        uint32_t handle = 0;
        uint32_t overlapped = 0;
        Transfer transfer;
    };

    Winsock &owner;
    Win32Process &process;
    Cpu &cpu;
    std::shared_ptr<net::Sockets> net;
    int started = 0;
    std::map<uint32_t, Socket> sockets;
    uint32_t nextSocket = 0x100;
    std::list<Operation> operations;
    std::map<uint32_t, uint32_t> lastErrors; // by thread
    std::map<uint32_t, uint32_t> results;    // each thread's block for gethostbyname's result and the like
    uint32_t nextRequest = 1;                // WSAAsyncGet...'s handles
    uint32_t blockingHook = 0;
    std::vector<uint8_t> datagram;

    State(Winsock &w, Win32Process &p, std::shared_ptr<net::Sockets> n);

    using Call = std::function<uint32_t(Cpu &)>;
    using SocketCall = std::function<uint32_t(Cpu &, uint32_t handle, Socket &)>;
    /** Supplies a call of both DLLs, by name and number (0: Winsock 2's alone, which have none). */
    void provide(uint32_t ordinal, const std::string &name, int args, Call fn);
    /** The same, for a call that fails with `failure` before WSAStartup. */
    void provideStarted(uint32_t ordinal, const std::string &name, int args, uint32_t failure, Call fn);
    /** The same, for a call whose first argument is a socket. */
    void provideSocket(uint32_t ordinal, const std::string &name, int args, SocketCall fn);
    void addStartUp();
    void addSockets();
    void addTransfers();
    void addOptions();
    void addEvents();
    void addNames();     // winsock_names.cpp
    void addAddresses(); // winsock_names.cpp

    void say(const std::string &line) const {
        if (owner.log)
            owner.log(line);
    }
    uint32_t thread() const { return process.currentThread() ? process.currentThread()->id : 0; }
    void setError(uint32_t e);
    /** Sets the error, for a call to return SOCKET_ERROR. */
    uint32_t fail(uint32_t e) {
        setError(e);
        return kSocketError;
    }
    Socket *find(uint32_t handle);
    /** An address of the socket's kind, as readSocketAddress and writeSocketAddress. */
    ///@{
    static uint32_t addressSize(const Socket &s) { return s.ipx ? kIpxAddressSize : kSocketAddressSize; }
    static uint32_t readAddress(const Cpu &c, const Socket &s, uint32_t at, uint32_t length, net::Address &out);
    static bool writeAddress(Cpu &c, const Socket &s, uint32_t at, uint32_t lengthAt, const net::Address &a);
    ///@}
    uint32_t add(Socket s);
    void close(uint32_t handle);
    /** Waits until `ready` holds; false if `timeoutMs` passed first, or the process is ending. */
    bool wait(const std::function<bool()> &ready, uint32_t timeoutMs);
    /** What the socket is ready for; a connection made or lost is noted. */
    net::Sockets::Ready poll(Socket &s) const;
    static uint32_t streamError(Socket &s, net::Sockets::Result r);
    /** Tells the program of what has happened to a socket. */
    void notify(uint32_t handle, Socket &s);
    void report(uint32_t handle, Socket &s, Event e, uint32_t error = 0);
    void select(Socket &s, uint32_t wanted);
    void update();

    /** One try at a transfer: 0, or the error (kWouldBlock: not yet). */
    ///@{
    uint32_t attempt(Socket &s, Transfer &t);
    uint32_t receive(Socket &s, Transfer &t);
    uint32_t send(Socket &s, Transfer &t);
    ///@}
    /** The whole transfer, waiting if the socket does; 0 or the error. */
    uint32_t transfer(uint32_t handle, Transfer &t);
    /** A WSASend's or WSARecv's: overlapped, or as transfer(). Returns the call's result. */
    uint32_t start(uint32_t handle, Transfer t, uint32_t bytesAt, uint32_t flagsAt, uint32_t overlapped,
                   uint32_t routine);
    void finish(const Operation &o, uint32_t error) const;
    bool pending(uint32_t handle, bool receive) const;

    uint32_t connect(uint32_t handle, const net::Address &to);
    uint32_t accept(Cpu &c, uint32_t handle);
    uint32_t openSocket(uint32_t family, uint32_t type, uint32_t protocol, bool overlapped);
    uint32_t setOption(Cpu &c, Socket &s);
    uint32_t getOption(Cpu &c, Socket &s);
    uint32_t getIpxOption(Cpu &c, uint32_t name, uint32_t at, uint32_t lengthAt);
    uint32_t control(Cpu &c, Socket &s, uint32_t code, uint32_t in, uint32_t out);
    uint32_t selectSets(Cpu &c);
    uint32_t waitForEvents(Cpu &c);

    /** Calls a stand-in of the process's; a failure ends the run. */
    uint32_t callSystem(const char *name, const std::vector<uint32_t> &args);
    uint32_t ownAddress() const;
    /** This thread's block for what gethostbyname and its like return. */
    uint32_t resultBlock();
    bool lookUp(const std::string &name, uint32_t &ip) const;
};

} // namespace reluva::x86
