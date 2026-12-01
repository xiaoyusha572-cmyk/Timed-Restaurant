#include "net.hpp"

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;
    try {
        if (argc > 2) throw std::runtime_error("Usage: host [port]");
        const auto port = net::parse_port(argc == 2 ? argv[1] : "45678");
        net::Runtime runtime;
        auto listener = net::tcp_socket();
#ifdef _WIN32
        const int enabled = 1;
        if (setsockopt(listener.get(), SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                       reinterpret_cast<const char*>(&enabled), sizeof(enabled)) != 0) {
            throw net::error("Exclusive address setup failed");
        }
#else
        const int enabled = 1;
        if (setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR,
                       reinterpret_cast<const char*>(&enabled), sizeof(enabled)) != 0) {
            throw net::error("Address reuse setup failed");
        }
#endif
        const auto addr = net::address("0.0.0.0", port);
        if (::bind(listener.get(), reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
            throw net::error("Bind failed; check whether the port is already in use");
        }
        if (::listen(listener.get(), 4) != 0) throw net::error("Listen failed");
        std::cout << "HOST listening on 0.0.0.0:" << port << "\n"
                  << "Local test IP: 127.0.0.1; LAN test: use this computer's LAN IPv4.\n"
                  << "One client at a time. Press Ctrl+C to stop.\n";
        while (true) {
            std::cout << "Waiting for client...\n";
            sockaddr_in peer{};
#ifdef _WIN32
            int peer_size = sizeof(peer);
#else
            socklen_t peer_size = sizeof(peer);
#endif
            net::Socket client(::accept(listener.get(), reinterpret_cast<sockaddr*>(&peer),
                                        &peer_size));
            if (client.get() == net::kInvalid) {
                if (net::interrupted(net::last_error())) continue;
                throw net::error("Accept failed");
            }
            try {
                net::configure(client.get());
                char ip[INET_ADDRSTRLEN]{};
                inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip));
                std::cout << "Client connected: " << ip << ':' << ntohs(peer.sin_port) << '\n';
                net::LineReader reader;
                std::string message;
                while (reader.receive(client.get(), message)) {
                    std::cout << "Received: " << message << '\n';
                    // Keep the response within the same protocol size limit.
                    const std::string reply = message.size() <= net::kMaxMessageBytes - 15
                        ? "host received: " + message : "host received a long message";
                    net::send_line(client.get(), reply);
                    std::cout << "Replied: " << reply << '\n';
                }
                std::cout << "Client disconnected.\n";
            } catch (const std::exception& ex) {
                std::cerr << "Client session ended: " << ex.what() << '\n';
            }
        }
    } catch (const std::exception& ex) {
        std::cerr << "ERROR: " << ex.what() << '\n';
        return 1;
    }
}
