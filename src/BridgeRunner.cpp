#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "SessionManager.hpp"
#include "bridge-multicast/UDPMulticaster.hpp"
#include "rest-api/RestServer.hpp"
#include <unordered_map>
#include <argparse/argparse.hpp>
#include <iostream>

int main(int argc, char** argv) {
    argparse::ArgumentParser args("BridgeRunner", "1.0", argparse::default_arguments::help);
    args.add_argument("--port").help("Local dashboard and REST API port")
        .default_value(8080).scan<'d', int>();
    args.add_argument("--dis-ip").help("DIS destination IPv4 address (unicast, broadcast or multicast)")
        .default_value(std::string("127.0.0.1"));
    args.add_argument("--dis-port").help("DIS destination UDP port")
        .default_value(3000).scan<'d', int>();

    try {
        args.parse_args(argc, argv);
        for (const auto* option : {"--port", "--dis-port"}) {
            const int value = args.get<int>(option);
            if (value < 1 || value > 65535)
                throw std::invalid_argument(std::string(option) + " must be between 1 and 65535");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n' << args;
        return 1;
    }
    SessionManager mgr;

    if (!UDPMulticaster::getInstance().start(args.get<std::string>("--dis-ip"),
            static_cast<uint16_t>(args.get<int>("--dis-port"))))
        return 1;

    // simple mapping: 192.168.0.100 -> 0, 192.168.0.101 -> 1
    std::unordered_map<std::string,int> map {
        {"127.0.0.1", 0},
        {"192.168.0.101", 1},
    };
    IpToIndexFn ip2idx = [map](const std::string& ip) -> std::optional<int> {
        if (auto it = map.find(ip); it != map.end()) return it->second;
        return std::nullopt;
    };

    RestServer server(mgr, ip2idx, "127.0.0.1", args.get<int>("--port"));
    server.run();  // POST /api/start and /api/stop control the session.
    return 0;
}
