// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/discord_presence.h"

#include <array>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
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
std::atomic<Status> &sessionStatus() {
    static std::atomic<Status> value{Status::kIdle};
    return value;
}

std::atomic<uint64_t> &requestCounter() {
    static std::atomic<uint64_t> value{0};
    return value;
}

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
class Connection final : public SessionTransport {
public:
    Connection() = default;
    ~Connection() override { close(); }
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

    bool sendFrame(uint32_t opcode, const std::string &payload) override {
        auto frame = encodeFrame(opcode, payload);
        return !frame.empty() && transfer(frame.data(), frame.size(), true, 500ms);
    }

    bool receiveFrame(uint32_t &opcode, std::string &payload, std::chrono::milliseconds timeout) override {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        std::array<char, 8> header{};
        if (!transfer(header.data(), header.size(), false, timeout))
            return false;
        uint32_t length = 0;
        if (!decodeHeader(std::string(header.data(), header.size()), opcode, length))
            return false;
        payload.resize(length);
        const auto remaining =
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
        return payload.empty() || transfer(payload.data(), payload.size(), false, remaining);
    }

    // Wait for the first byte without consuming a partial frame on idle timeout.
    // A readable but incomplete frame is a protocol/transport failure.
    Readiness readable() override {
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
            const auto remaining =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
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
            constexpr int kFlags = MSG_NOSIGNAL;
#else
            constexpr int kFlags = 0;
#endif
            const auto count = writing ? send(_fd, data, length, kFlags) : recv(_fd, data, length, 0);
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

std::atomic<bool> &stopping() {
    static std::atomic<bool> value{false};
    return value;
}

struct WorkerLifetime {
    std::mutex mutex;
    std::thread thread;

    ~WorkerLifetime() {
        stopping() = true;
        if (thread.joinable())
            thread.join();
    }
};

WorkerLifetime &worker() {
    // These shared values must outlive the worker's shutdown at process exit.
    (void)stopping();
    (void)sessionStatus();
    (void)requestCounter();
    static WorkerLifetime value;
    return value;
}

void stopWorker(WorkerLifetime &state) {
    stopping() = true;
    if (state.thread.joinable()) {
        state.thread.join();
        if (sessionStatus() == Status::kActive || sessionStatus() == Status::kAwaitingActivity)
            sessionStatus() = Status::kClearUnconfirmed;
    }
}

uint32_t processId() {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<uint32_t>(getpid());
#endif
}

void pauseWorker(std::chrono::milliseconds duration) {
    const auto until = std::chrono::steady_clock::now() + duration;
    while (!stopping() && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(100ms);
}

void run(const std::string &game, int64_t started) {
    while (!stopping()) {
        sessionStatus() = Status::kConnecting;
        Connection connection;
        if (!connection.open()) {
            sessionStatus() = Status::kUnavailable;
        } else {
            sessionStatus() =
                exchange(connection, applicationId(), processId(), game, started, stopping(), sessionStatus());
        }
        connection.close();
        pauseWorker(5s);
    }
}
#endif
} // namespace

namespace {
class Envelope {
public:
    explicit Envelope(std::string_view body) : _body(body) {}

    bool read(std::string_view field, std::string &value, bool *isNull = nullptr) {
        value.clear();
        if (isNull)
            *isNull = false;
        if (!take('{'))
            return false;
        bool found = false;
        if (take('}'))
            return false;
        do {
            std::string key;
            if (!string(key) || !take(':'))
                return false;
            if (key == field) {
                if (found)
                    return false;
                found = true;
                if (peek() == '"') {
                    if (!string(value))
                        return false;
                } else {
                    const bool nullValue = peek() == 'n' && _body.substr(_pos).starts_with("null");
                    if (!skip(0))
                        return false;
                    if (isNull)
                        *isNull = nullValue;
                }
            } else if (!skip(0)) {
                return false;
            }
        } while (take(','));
        return take('}') && found && peek() == '\0' && _pos == _body.size();
    }

private:
    char peek() {
        while (_pos < _body.size() && std::string_view(" \t\r\n").find(_body[_pos]) != std::string_view::npos)
            ++_pos;
        return _pos < _body.size() ? _body[_pos] : '\0';
    }

    bool take(char c) {
        if (peek() != c || _pos == _body.size())
            return false;
        ++_pos;
        return true;
    }

    bool string(std::string &value) {
        if (!take('"'))
            return false;
        value.clear();
        while (_pos < _body.size()) {
            const char c = _body[_pos++];
            if (c == '"')
                return true;
            if (static_cast<unsigned char>(c) < 32)
                return false;
            if (c != '\\') {
                value += c;
                continue;
            }
            if (_pos == _body.size())
                return false;
            const char escape = _body[_pos++];
            if (escape == 'u') {
                unsigned code = 0;
                if (_body.size() - _pos < 4)
                    return false;
                for (int i = 0; i < 4; ++i) {
                    const char digit = _body[_pos++];
                    const auto index =
                        std::string_view("0123456789abcdef")
                            .find(digit >= 'A' && digit <= 'F' ? static_cast<char>(digit + 'a' - 'A') : digit);
                    if (index == std::string_view::npos)
                        return false;
                    code = code * 16 + static_cast<unsigned>(index);
                }
                // Non-ASCII escapes cannot form a numeric tag or its field name.
                value += code < 128 ? static_cast<char>(code) : '?';
            } else if (std::string_view("\"\\/bfnrt").find(escape) != std::string_view::npos) {
                value += escape == '"' || escape == '\\' || escape == '/' ? escape : '?';
            } else {
                return false;
            }
        }
        return false;
    }

    bool skip(unsigned depth) {
        if (depth >= 32)
            return false;
        std::string ignored;
        const char c = peek();
        if (c == '"')
            return string(ignored);
        if (c == '{' || c == '[') {
            ++_pos;
            const char end = c == '{' ? '}' : ']';
            if (take(end))
                return true;
            do {
                if (c == '{' && (!string(ignored) || !take(':')))
                    return false;
                if (!skip(depth + 1))
                    return false;
            } while (take(','));
            return take(end);
        }
        for (const auto literal : {std::string_view("true"), std::string_view("false"), std::string_view("null")}) {
            if (_body.substr(_pos).starts_with(literal)) {
                _pos += literal.size();
                return true;
            }
        }
        // JSON numbers have an optional sign, fraction and exponent.
        if (_pos < _body.size() && _body[_pos] == '-')
            ++_pos;
        auto digits = [&] {
            const auto start = _pos;
            while (_pos < _body.size() && _body[_pos] >= '0' && _body[_pos] <= '9')
                ++_pos;
            return _pos != start;
        };
        if (_pos < _body.size() && _body[_pos] == '0')
            ++_pos;
        else if (!digits())
            return false;
        if (_pos < _body.size() && _body[_pos] == '.') {
            ++_pos;
            if (!digits())
                return false;
        }
        if (_pos < _body.size() && (_body[_pos] == 'e' || _body[_pos] == 'E')) {
            ++_pos;
            if (_pos < _body.size() && (_body[_pos] == '+' || _body[_pos] == '-'))
                ++_pos;
            if (!digits())
                return false;
        }
        return true;
    }

    std::string_view _body;
    size_t _pos = 0;
};

std::string envelopeField(const std::string &body, std::string_view field) {
    std::string result;
    if (body.size() > kMaxPayload || !Envelope(body).read(field, result))
        return {};
    return result;
}
} // namespace

std::string eventField(const std::string &body) {
    const auto value = envelopeField(body, "evt");
    return value == "READY" || value == "ERROR" ? value : std::string{};
}

bool readyReply(const std::string &body) {
    return eventField(body) == "READY" && envelopeField(body, "cmd") == "DISPATCH";
}

Reply activityReply(const std::string &body, const std::string &nonce) {
    if (nonce.empty() || envelopeField(body, "nonce") != nonce)
        return Reply::kUnrelated;
    if (envelopeField(body, "cmd") != "SET_ACTIVITY")
        return Reply::kUnrelated;
    std::string event;
    bool isNull = false;
    if (!Envelope(body).read("evt", event, &isNull))
        return Reply::kUnrelated;
    if (event == "ERROR")
        return Reply::kRejected;
    return isNull ? Reply::kAccepted : Reply::kUnrelated;
}

Status exchange(SessionTransport &channel, const std::string &appId, uint32_t pid, const std::string &game,
                int64_t started, const std::atomic<bool> &stop, std::atomic<Status> &state) {
    using Readiness = SessionTransport::Readiness;
    state = Status::kConnecting;
    if (stop || !channel.sendFrame(0, "{\"v\":1,\"client_id\":" + quote(appId) + "}"))
        return Status::kUnavailable;
    bool ready = false;
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!stop && std::chrono::steady_clock::now() < deadline) {
        const auto input = channel.readable();
        if (input == Readiness::kIdle) {
            std::this_thread::sleep_for(5ms);
            continue;
        }
        uint32_t opcode = 0;
        std::string response;
        if (input == Readiness::kClosed || !channel.receiveFrame(opcode, response, 500ms))
            break;
        if (opcode == 3) {
            if (!channel.sendFrame(4, response))
                break;
        } else if (opcode == 1) {
            if (readyReply(response)) {
                ready = true;
                break;
            }
            if (eventField(response) == "ERROR")
                break;
        } else if (opcode != 4) {
            break;
        }
    }
    const auto nonce = std::to_string(++requestCounter());
    if (!ready || stop || std::chrono::steady_clock::now() >= deadline ||
        !channel.sendFrame(1, activityPayload(pid, game, started, false, nonce)))
        return Status::kUnavailable;

    bool acknowledged = false;
    const auto ackDeadline = std::chrono::steady_clock::now() + 3s;
    state = Status::kAwaitingActivity;
    while (!stop) {
        if (!acknowledged && std::chrono::steady_clock::now() >= ackDeadline)
            return Status::kRejected;
        const auto input = channel.readable();
        if (input == Readiness::kIdle) {
            std::this_thread::sleep_for(5ms);
            continue;
        }
        uint32_t opcode = 0;
        std::string response;
        if (input == Readiness::kClosed || !channel.receiveFrame(opcode, response, 500ms))
            return Status::kUnavailable;
        if (opcode == 3) {
            if (!channel.sendFrame(4, response))
                return Status::kUnavailable;
        } else if (opcode == 1) {
            const auto reply = activityReply(response, nonce);
            if (reply == Reply::kAccepted) {
                if (!acknowledged && std::chrono::steady_clock::now() >= ackDeadline)
                    return Status::kRejected;
                acknowledged = true;
                state = Status::kActive;
            } else if (reply == Reply::kRejected) {
                return Status::kRejected;
            }
        } else if (opcode != 4) {
            return Status::kUnavailable;
        }
    }
    const auto clearNonce = std::to_string(++requestCounter());
    if (!channel.sendFrame(1, activityPayload(pid, "", 0, true, clearNonce)))
        return Status::kClearUnconfirmed;
    const auto clearDeadline = std::chrono::steady_clock::now() + 500ms;
    while (std::chrono::steady_clock::now() < clearDeadline) {
        const auto input = channel.readable();
        if (input == Readiness::kIdle) {
            std::this_thread::sleep_for(5ms);
            continue;
        }
        uint32_t opcode = 0;
        std::string response;
        if (input == Readiness::kClosed || !channel.receiveFrame(opcode, response, 200ms))
            break;
        if (opcode == 3) {
            if (!channel.sendFrame(4, response))
                break;
        } else if (opcode == 1) {
            const auto reply = activityReply(response, clearNonce);
            if (reply != Reply::kUnrelated)
                return reply == Reply::kAccepted && std::chrono::steady_clock::now() < clearDeadline
                           ? Status::kEnded
                           : Status::kClearUnconfirmed;
        } else if (opcode != 4) {
            break;
        }
    }
    return Status::kClearUnconfirmed;
}

Status status() {
    return sessionStatus().load();
}

const char *statusText() {
    switch (status()) {
    case Status::kIdle:
        return "No game activity sent.";
    case Status::kConnecting:
        return "Connecting to Discord.";
    case Status::kUnavailable:
        return "Discord unavailable; retrying during gameplay.";
    case Status::kAwaitingActivity:
        return "Waiting for Discord activity acknowledgement.";
    case Status::kActive:
        return "Discord acknowledged game activity.";
    case Status::kRejected:
        return "Discord rejected or did not acknowledge activity.";
    case Status::kEnded:
        return "Discord acknowledged activity clearing.";
    case Status::kClearUnconfirmed:
        return "Game ended; Discord activity clearing was not confirmed.";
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
           "},\"nonce\":" + quote(nonce.empty() ? std::to_string(++requestCounter()) : nonce) + "}";
}

bool available() {
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    return *applicationId() != '\0';
#else
    return false;
#endif
}

const char *missing() {
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    if (*applicationId() != '\0')
        return "";
    return "This build has no Discord application id (RELUVA_DISCORD_APP_ID), which presence needs.";
#else
    return "Discord presence isn't supported on this system.";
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
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    auto &state = worker();
    std::lock_guard lock(state.mutex);
    stopWorker(state);
    if (!available())
        return;
    const auto started =
        elapsedTime
            ? std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
                  .count()
            : 0;
    stopping() = false;
    try {
        state.thread = std::thread([game, started] {
            try {
                run(game, started);
            } catch (...) {
                // Optional integration must never terminate the game.
                sessionStatus() = Status::kUnavailable;
            }
        });
    } catch (...) {
        sessionStatus() = Status::kUnavailable;
        stopping() = true;
    }
#else
    (void)game;
    (void)elapsedTime;
#endif
}

void end() {
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    auto &state = worker();
    std::lock_guard lock(state.mutex);
    stopWorker(state);
#endif
}

} // namespace reluva::discord
