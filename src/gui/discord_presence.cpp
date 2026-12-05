// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/discord_presence.h"

#include <array>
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
            for (int i = 0; i < 10; ++i) {
                const std::string path = std::string(root) + "/discord-ipc-" + std::to_string(i);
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
        opcode = wordAt(header.data());
        const auto length = wordAt(header.data() + 4);
        if (length > kMaxPayload)
            return false;
        payload.resize(length);
        return payload.empty() || transfer(payload.data(), payload.size(), false, 500ms);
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
        Connection connection;
        if (!connection.open() ||
            !connection.sendFrame(0, "{\"v\":1,\"client_id\":" + quote(applicationId()) + "}")) {
            pauseWorker(5s);
            continue;
        }
        uint32_t opcode = 0;
        std::string response;
        if (!connection.receiveFrame(opcode, response, 1000ms) || opcode != 1 || stopping) {
            pauseWorker(5s);
            continue;
        }
        if (!connection.sendFrame(1, activityPayload(processId(), game, started, false))) {
            pauseWorker(5s);
            continue;
        }
        while (!stopping) {
            // Periodically read server events; silence is normal. Reconnect on the next failed write.
            pauseWorker(15s);
            if (!stopping && !connection.sendFrame(1, activityPayload(processId(), game, started, false)))
                break;
        }
        if (stopping)
            connection.sendFrame(1, activityPayload(processId(), "", 0, true));
        connection.close();
        pauseWorker(5s);
    }
}
#endif
} // namespace

std::string encodeFrame(uint32_t opcode, const std::string &payload) {
    if (payload.size() > kMaxPayload)
        return {};
    std::string frame;
    frame.reserve(8 + payload.size());
    appendWord(frame, opcode);
    appendWord(frame, static_cast<uint32_t>(payload.size()));
    return frame + payload;
}

std::string activityPayload(uint32_t pid, const std::string &game, int64_t started, bool clear) {
    std::string activity = "null";
    if (!clear) {
        activity = "{\"details\":" + quote(game.empty() ? "Playing a game" : game);
        if (started > 0)
            activity += ",\"timestamps\":{\"start\":" + std::to_string(started) + "}";
        activity += '}';
    }
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(pid) + ",\"activity\":" + activity +
           "},\"nonce\":\"" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "\"}";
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
            }
        });
    } catch (...) {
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
    if (worker.joinable())
        worker.join();
#endif
}

} // namespace reluva::discord
