// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/discord_presence.h"

#include <array>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__linux__) || defined(__APPLE__)
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace reluva::discord {
namespace {
using namespace std::chrono_literals;
constexpr size_t kMaxPayload = 65536;
std::atomic<Status> sessionStatus{Status::kIdle};
std::atomic<uint64_t> requestCounter{0};

std::string quote(std::string_view text) {
    std::string result = "\"";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\')
            result += '\\';
        if (c < 32)
            result += ' ';
        else
            result += static_cast<char>(c);
    }
    return result + '"';
}

void appendWord(std::string &frame, uint32_t word) {
    for (unsigned i = 0; i < 4; ++i)
        frame += static_cast<char>((word >> (8 * i)) & 255);
}

uint32_t wordAt(const char *bytes) {
    uint32_t result = 0;
    for (unsigned i = 0; i < 4; ++i)
        result |= static_cast<uint32_t>(static_cast<unsigned char>(bytes[i])) << (8 * i);
    return result;
}

#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
class Connection {
public:
    Connection() = default;
    ~Connection() { close(); }
    Connection(const Connection &) = delete;
    Connection &operator=(const Connection &) = delete;

    bool open() {
        close();
#ifdef _WIN32
        for (int i = 0; i < 10; ++i) {
            const auto name = "\\\\.\\pipe\\discord-ipc-" + std::to_string(i);
            _pipe = CreateFileA(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                FILE_FLAG_OVERLAPPED, nullptr);
            if (_pipe != INVALID_HANDLE_VALUE)
                return true;
        }
#else
        for (const auto *variable : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP", ""}) {
            const char *root = *variable ? std::getenv(variable) : "/tmp";
            if (!root || root[0] != '/')
                continue;
            for (const auto *suffix : {"", "/app/com.discordapp.Discord", "/snap.discord"}) {
                for (int i = 0; i < 10; ++i) {
                    const std::string path = std::string(root) + suffix + "/discord-ipc-" + std::to_string(i);
                    sockaddr_un address{};
                    if (path.size() >= sizeof(address.sun_path))
                        continue;
                    address.sun_family = AF_UNIX;
                    std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
                    _fd = socket(AF_UNIX, SOCK_STREAM, 0);
                    if (_fd < 0)
                        continue;
                    if (fcntl(_fd, F_SETFL, O_NONBLOCK) < 0 || fcntl(_fd, F_SETFD, FD_CLOEXEC) < 0) {
                        close();
                        continue;
                    }
#ifdef SO_NOSIGPIPE
                    int one = 1;
                    if (setsockopt(_fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one)) < 0) {
                        close();
                        continue;
                    }
#endif
                    if (connect(_fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0)
                        return true;
                    // Retry on the next worker interval rather than block gameplay.
                    close();
                }
            }
        }
#endif
        return false;
    }

    void close() {
#ifdef _WIN32
        if (_pipe != INVALID_HANDLE_VALUE)
            CloseHandle(_pipe);
        _pipe = INVALID_HANDLE_VALUE;
#else
        if (_fd >= 0)
            ::close(_fd);
        _fd = -1;
#endif
    }

    bool sendFrame(uint32_t opcode, const std::string &payload) {
        auto frame = encodeFrame(opcode, payload);
        return !frame.empty() && transfer(frame.data(), frame.size(), true, 500ms);
    }

    bool receiveFrame(uint32_t &opcode, std::string &payload, std::chrono::milliseconds timeout) {
        std::array<char, 8> header{};
        if (!transfer(header.data(), header.size(), false, timeout))
            return false;
        uint32_t length = 0;
        if (!decodeHeader(std::string(header.data(), header.size()), opcode, length))
            return false;
        payload.resize(length);
        return payload.empty() || transfer(payload.data(), payload.size(), false, 500ms);
    }

    // Wait for the first byte without consuming a partial frame on idle timeout.
    // A readable but incomplete frame is a protocol/transport failure.
    enum class Readiness { kIdle, kReady, kClosed };

    Readiness readable() {
#ifdef _WIN32
        DWORD count = 0;
        if (!PeekNamedPipe(_pipe, nullptr, 0, nullptr, &count, nullptr))
            return Readiness::kClosed;
        if (count)
            return Readiness::kReady;
        std::this_thread::sleep_for(50ms);
        return Readiness::kIdle;
#else
        pollfd descriptor{_fd, POLLIN, 0};
        const int ready = poll(&descriptor, 1, 50);
        if (ready == 0 || (ready < 0 && errno == EINTR))
            return Readiness::kIdle;
        if (ready > 0 && (descriptor.revents & POLLIN))
            return Readiness::kReady;
        return Readiness::kClosed;
#endif
    }

private:
    bool transfer(char *data, size_t length, bool writing, std::chrono::milliseconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (length) {
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                deadline - std::chrono::steady_clock::now());
            if (remaining.count() <= 0)
                return false;
#ifdef _WIN32
            OVERLAPPED operation{};
            operation.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (!operation.hEvent)
                return false;
            DWORD count = 0;
            BOOL ok = writing ? WriteFile(_pipe, data, static_cast<DWORD>(length), &count, &operation)
                              : ReadFile(_pipe, data, static_cast<DWORD>(length), &count, &operation);
            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                if (WaitForSingleObject(operation.hEvent, static_cast<DWORD>(remaining.count())) == WAIT_OBJECT_0)
                    ok = GetOverlappedResult(_pipe, &operation, &count, FALSE);
                else {
                    CancelIoEx(_pipe, &operation);
                    GetOverlappedResult(_pipe, &operation, &count, TRUE);
                }
            }
            CloseHandle(operation.hEvent);
            if (!ok || !count)
                return false;
#else
            pollfd descriptor{_fd, static_cast<short>(writing ? POLLOUT : POLLIN), 0};
            const int ready = poll(&descriptor, 1, static_cast<int>(remaining.count()));
            if (ready < 0 && errno == EINTR)
                continue;
            if (ready <= 0 || !(descriptor.revents & (writing ? POLLOUT : POLLIN)))
                return false;
#ifdef MSG_NOSIGNAL
            constexpr int flags = MSG_NOSIGNAL;
#else
            constexpr int flags = 0;
#endif
            const auto count = writing ? send(_fd, data, length, flags) : recv(_fd, data, length, 0);
            if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
                continue;
            if (count <= 0)
                return false;
#endif
            data += count;
            length -= static_cast<size_t>(count);
        }
        return true;
    }

#ifdef _WIN32
    HANDLE _pipe = INVALID_HANDLE_VALUE;
#else
    int _fd = -1;
#endif
};

std::atomic<bool> stopping{false};
std::thread worker;

uint32_t processId() {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<uint32_t>(getpid());
#endif
}

void pauseWorker(std::chrono::milliseconds duration) {
    const auto until = std::chrono::steady_clock::now() + duration;
    while (!stopping && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(100ms);
}

void run(const std::string &game, int64_t started) {
    while (!stopping) {
        sessionStatus = Status::kConnecting;
        Connection connection;
        if (!connection.open() ||
            !connection.sendFrame(0, "{\"v\":1,\"client_id\":" + quote(applicationId()) + "}")) {
            sessionStatus = Status::kUnavailable;
            pauseWorker(5s);
            continue;
        }
        bool ready = false;
        const auto deadline = std::chrono::steady_clock::now() + 3s;
        while (!stopping && std::chrono::steady_clock::now() < deadline) {
            const auto state = connection.readable();
            if (state == Connection::Readiness::kIdle)
                continue;
            uint32_t opcode = 0;
            std::string response;
            if (state == Connection::Readiness::kClosed || !connection.receiveFrame(opcode, response, 500ms))
                break;
            if (opcode == 3) {
                if (!connection.sendFrame(4, response))
                    break;
            } else if (opcode == 1 && eventField(response) == "READY") {
                ready = true;
                break;
            } else {
                break;
            }
        }
        const auto nonce = std::to_string(++requestCounter);
        if (!ready || stopping || !connection.sendFrame(1, activityPayload(processId(), game, started, false, nonce))) {
            sessionStatus = Status::kUnavailable;
            connection.close();
            pauseWorker(5s);
            continue;
        }
        bool connected = true;
        bool acknowledged = false;
        const auto ackDeadline = std::chrono::steady_clock::now() + 3s;
        sessionStatus = Status::kAwaitingActivity;
        while (!stopping && connected) {
            if (!acknowledged && std::chrono::steady_clock::now() >= ackDeadline) {
                sessionStatus = Status::kRejected;
                break;
            }
            const auto state = connection.readable();
            if (state == Connection::Readiness::kIdle)
                continue;
            uint32_t opcode = 0;
            std::string response;
            if (state == Connection::Readiness::kClosed || !connection.receiveFrame(opcode, response, 500ms)) {
                connected = false;
            } else if (opcode == 3) {
                connected = connection.sendFrame(4, response);
            } else if (opcode == 1) {
                const auto reply = activityReply(response, nonce);
                if (reply == Reply::kAccepted) {
                    acknowledged = true;
                    sessionStatus = Status::kActive;
                } else if (reply == Reply::kRejected) {
                    sessionStatus = Status::kRejected;
                    connected = false;
                }
            } else if (opcode != 4) {
                connected = false;
            }
        }
        if (stopping && connected)
            connection.sendFrame(1, activityPayload(processId(), "", 0, true));
        connection.close();
        if (!stopping && sessionStatus != Status::kRejected)
            sessionStatus = Status::kUnavailable;
        pauseWorker(5s);
    }
}
#endif
} // namespace

static std::string envelopeField(const std::string &body, std::string_view field) {
    // The IPC envelope uses a top-level evt string. Ignore strings inside data.
    unsigned depth = 0;
    bool keyExpected = false;
    for (size_t i = 0; i < body.size(); ++i) {
        const char c = body[i];
        if (c == '{' || c == '[') {
            if (++depth > 32)
                return {};
            if (depth == 1)
                keyExpected = c == '{';
        } else if (c == '}' || c == ']') {
            if (!depth)
                return {};
            --depth;
        } else if (c == ',' && depth == 1) {
            keyExpected = true;
        } else if (c == '"') {
            const auto start = ++i;
            bool escaped = false;
            while (i < body.size() && body[i] != '"') {
                if (body[i] == '\\') {
                    escaped = true;
                    ++i;
                }
                ++i;
            }
            if (i >= body.size())
                return {};
            if (depth != 1 || !keyExpected)
                continue;
            keyExpected = false;
            if (escaped || body.substr(start, i - start) != field)
                continue;
            auto pos = body.find_first_not_of(" \t\r\n", i + 1);
            if (pos == std::string::npos || body[pos] != ':')
                return {};
            pos = body.find_first_not_of(" \t\r\n", pos + 1);
            if (pos == std::string::npos || body[pos] != '"')
                return {};
            const auto end = body.find('"', pos + 1);
            if (end == std::string::npos)
                return {};
            const auto value = body.substr(pos + 1, end - pos - 1);
            return value;
        }
    }
    return {};
}

std::string eventField(const std::string &body) {
    const auto value = envelopeField(body, "evt");
    return value == "READY" || value == "ERROR" ? value : std::string{};
}

Reply activityReply(const std::string &body, const std::string &nonce) {
    if (nonce.empty() || envelopeField(body, "nonce") != nonce)
        return Reply::kUnrelated;
    if (eventField(body) == "ERROR")
        return Reply::kRejected;
    return envelopeField(body, "cmd") == "SET_ACTIVITY" ? Reply::kAccepted : Reply::kUnrelated;
}

Status status() {
    return sessionStatus.load();
}

const char *statusText() {
    switch (status()) {
    case Status::kIdle: return "No game activity sent.";
    case Status::kConnecting: return "Connecting to Discord.";
    case Status::kUnavailable: return "Discord unavailable; retrying during gameplay.";
    case Status::kAwaitingActivity: return "Waiting for Discord activity acknowledgement.";
    case Status::kActive: return "Discord acknowledged game activity.";
    case Status::kRejected: return "Discord rejected or did not acknowledge activity.";
    case Status::kEnded: return "Game activity ended.";
    }
    return "Unknown status.";
}

bool decodeHeader(const std::string &header, uint32_t &opcode, uint32_t &length) {
    if (header.size() != 8)
        return false;
    const auto op = wordAt(header.data());
    const auto size = wordAt(header.data() + 4);
    if (op > 4 || size > kMaxPayload)
        return false;
    opcode = op;
    length = size;
    return true;
}

std::string encodeFrame(uint32_t opcode, const std::string &payload) {
    if (opcode > 4 || payload.size() > kMaxPayload)
        return {};
    std::string frame;
    frame.reserve(8 + payload.size());
    appendWord(frame, opcode);
    appendWord(frame, static_cast<uint32_t>(payload.size()));
    return frame + payload;
}

std::string activityPayload(uint32_t pid, const std::string &game, int64_t started, bool clear,
                            const std::string &nonce) {
    std::string activity = "null";
    if (!clear) {
        activity = "{\"details\":" + quote(game.empty() ? "Playing a game" : game);
        if (started > 0)
            activity += ",\"timestamps\":{\"start\":" + std::to_string(started) + "}";
        activity += '}';
    }
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(pid) + ",\"activity\":" + activity +
           "},\"nonce\":" + quote(nonce.empty() ? std::to_string(++requestCounter) : nonce) + "}";
}

bool available() {
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    return *applicationId() != '\0';
#else
    return false;
#endif
}

const char *applicationId() {
#ifdef RELUVA_DISCORD_APP_ID
    return RELUVA_DISCORD_APP_ID;
#else
    return "";
#endif
}

void begin(const std::string &game, bool elapsedTime) {
    end();
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    if (!available())
        return;
    const auto started = elapsedTime ? std::chrono::duration_cast<std::chrono::seconds>(
                                           std::chrono::system_clock::now().time_since_epoch()).count()
                                     : 0;
    stopping = false;
    try {
        worker = std::thread([game, started] {
            try {
                run(game, started);
            } catch (...) {
                // Optional integration must never terminate the game.
                sessionStatus = Status::kUnavailable;
            }
        });
    } catch (...) {
        sessionStatus = Status::kUnavailable;
        stopping = true;
    }
#else
    (void)game;
    (void)elapsedTime;
#endif
}

void end() {
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    stopping = true;
    if (worker.joinable()) {
        worker.join();
        if (sessionStatus == Status::kActive || sessionStatus == Status::kAwaitingActivity)
            sessionStatus = Status::kEnded;
    }
#endif
}

} // namespace reluva::discord
