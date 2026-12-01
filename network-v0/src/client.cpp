#include "net.hpp"

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;
    try {
        if (argc > 3) throw std::runtime_error("Usage: client [host-ip] [port]");
        std::string ip;
        std::string port_text;
        if (argc >= 2) ip = argv[1];
        else {
            std::cout << "Host IPv4 [127.0.0.1]: ";
            if (!std::getline(std::cin, ip)) return 0;
        }
        if (ip.empty()) ip = "127.0.0.1";
        if (argc >= 3) port_text = argv[2];
        else {
            std::cout << "Port [45678]: ";
            if (!std::getline(std::cin, port_text)) return 0;
        }
        if (port_text.empty()) port_text = "45678";
        net::Runtime runtime;
        const auto addr = net::address(ip, net::parse_port(port_text));
        auto socket = net::tcp_socket();
        std::cout << "Connecting to " << ip << ':' << port_text << "...\n";
        if (::connect(socket.get(), reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
            throw net::error("Connect failed; check host, IP, port and firewall");
        }
#ifdef _WIN32
        const DWORD timeout = 10000;
#else
        const timeval timeout{10, 0};
#endif
        if (setsockopt(socket.get(), SOL_SOCKET, SO_RCVTIMEO,
                       reinterpret_cast<const char*>(&timeout), sizeof(timeout)) != 0) {
            throw net::error("Reply timeout setup failed");
        }
        std::cout << "Connected. Enter a message; /quit exits.\n";
        net::LineReader reader;
        std::string message;
        while (std::cout << "> ", std::getline(std::cin, message)) {
            if (!message.empty() && message.back() == '\r') message.pop_back();
            if (message == "/quit") break;
            if (message.size() > net::kMaxMessageBytes || message.find('\r') != std::string::npos) {
                std::cout << "Use one line, at most 4096 bytes.\n";
                continue;
            }
            net::send_line(socket.get(), message);
            std::string reply;
            if (!reader.receive(socket.get(), reply)) {
                std::cout << "Host disconnected.\n";
                return 1;
            }
            std::cout << "Reply: " << reply << '\n';
        }
        std::cout << "Disconnected.\n";
    } catch (const std::exception& ex) {
        std::cerr << "ERROR: " << ex.what() << '\n';
        return 1;
    }
}
