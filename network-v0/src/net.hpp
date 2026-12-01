#pragma once

#include <cerrno>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace net {
#ifdef _WIN32
using Handle = SOCKET;
constexpr Handle kInvalid = INVALID_SOCKET;
inline int last_error() { return WSAGetLastError(); }
inline bool interrupted(int code) { return code == WSAEINTR; }
inline void close_handle(Handle fd) { closesocket(fd); }
#else
using Handle = int;
constexpr Handle kInvalid = -1;
inline int last_error() { return errno; }
inline bool interrupted(int code) { return code == EINTR; }
inline void close_handle(Handle fd) { close(fd); }
#endif

inline std::runtime_error error(const std::string& what) {
    return std::runtime_error(what + " (socket error " +
                              std::to_string(last_error()) + ")");
}

// Windows needs one startup/cleanup pair for the socket library.
class Runtime {
public:
    Runtime() {
#ifdef _WIN32
        WSADATA data{};
        const int result = WSAStartup(MAKEWORD(2, 2), &data);
        if (result != 0) {
            throw std::runtime_error("WSAStartup failed: " + std::to_string(result));
        }
#endif
    }
    ~Runtime() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
};

// A socket owns its handle; copies would accidentally close it twice.
class Socket {
public:
    explicit Socket(Handle fd = kInvalid) : fd_(fd) {}
    ~Socket() { if (fd_ != kInvalid) close_handle(fd_); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept : fd_(std::exchange(other.fd_, kInvalid)) {}
    Socket& operator=(Socket&& other) noexcept {
        if (this != &other) {
            if (fd_ != kInvalid) close_handle(fd_);
            fd_ = std::exchange(other.fd_, kInvalid);
        }
        return *this;
    }
    Handle get() const { return fd_; }
private:
    Handle fd_;
};

inline void configure(Handle fd) {
#ifdef SO_NOSIGPIPE
    // On macOS a peer disconnect must not terminate the host with SIGPIPE.
    const int enabled = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE,
                   reinterpret_cast<const char*>(&enabled), sizeof(enabled)) != 0) {
        throw error("SO_NOSIGPIPE failed");
    }
#endif
    // A stalled peer cannot block a send indefinitely.
#ifdef _WIN32
    const DWORD timeout = 10000;
#else
    const timeval timeout{10, 0};
#endif
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&timeout), sizeof(timeout)) != 0) {
        throw error("Send timeout setup failed");
    }
}

inline Socket tcp_socket() {
    Socket result(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (result.get() == kInvalid) throw error("Socket creation failed");
    configure(result.get());
    return result;
}

inline std::uint16_t parse_port(const std::string& text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos) {
        throw std::runtime_error("Port must be an integer from 1 to 65535");
    }
    unsigned long value = 0;
    try { value = std::stoul(text); }
    catch (...) { throw std::runtime_error("Port must be from 1 to 65535"); }
    if (value == 0 || value > 65535) {
        throw std::runtime_error("Port must be from 1 to 65535");
    }
    return static_cast<std::uint16_t>(value);
}

inline sockaddr_in address(const std::string& ip, std::uint16_t port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
        throw std::runtime_error("Invalid IPv4 address: " + ip);
    }
    return addr;
}

// TCP transports bytes, not messages. Newline is our V0 message delimiter.
// A payload is at most 4096 bytes (UTF-8 characters can occupy multiple bytes).
constexpr std::size_t kMaxMessageBytes = 4096;

inline void send_line(Handle fd, const std::string& message) {
    if (message.size() > kMaxMessageBytes ||
        message.find_first_of("\r\n") != std::string::npos) {
        throw std::runtime_error("Invalid outgoing message (limit: 4096 bytes, one line)");
    }
    const std::string data = message + '\n';
    std::size_t sent = 0;
    while (sent < data.size()) {
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags |= MSG_NOSIGNAL;
#endif
        const auto count = ::send(fd, data.data() + sent,
                                  static_cast<int>(data.size() - sent), flags);
        if (count < 0) {
            if (interrupted(last_error())) continue;
            throw error("Send failed");
        }
        if (count == 0) throw std::runtime_error("Connection closed during send");
        sent += static_cast<std::size_t>(count);
    }
}

class LineReader {
public:
    bool receive(Handle fd, std::string& message) {
        while (true) {
            const auto end = buffer_.find('\n');
            if (end != std::string::npos) {
                if (end > kMaxMessageBytes) throw std::runtime_error("Message too long");
                message = buffer_.substr(0, end);
                buffer_.erase(0, end + 1);
                if (!message.empty() && message.back() == '\r') message.pop_back();
                if (message.find('\r') != std::string::npos) {
                    throw std::runtime_error("Unexpected carriage return in message");
                }
                return true;
            }
            if (buffer_.size() > kMaxMessageBytes) {
                throw std::runtime_error("Message too long");
            }
            char chunk[1024];
            const auto count = ::recv(fd, chunk, sizeof(chunk), 0);
            if (count < 0) {
                if (interrupted(last_error())) continue;
                throw error("Receive failed");
            }
            if (count == 0) {
                if (!buffer_.empty()) throw std::runtime_error("Disconnected mid-message");
                return false;
            }
            buffer_.append(chunk, static_cast<std::size_t>(count));
        }
    }
private:
    std::string buffer_;
};
}  // namespace net
