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
#include <charconv>
#include <algorithm>

static std::array<uint16_t, 7> parseEntityType(const std::string& value) {
    std::array<uint16_t, 7> fields{};
    const char* next = value.data();
    const char* end = next + value.size();
    for (size_t i = 0; i < fields.size(); ++i) {
        const auto [ptr, error] = std::from_chars(next, end, fields[i]);
        const bool last = i + 1 == fields.size();
        if (error != std::errc{} || (last ? ptr != end : ptr == end || *ptr != '.'))
            throw std::invalid_argument("--dis-type requires seven dot-separated unsigned integers");
        if (i != 2 && fields[i] > 255)
            throw std::invalid_argument("--dis-type fields must fit in 0..255 (country 0..65535)");
        if (!last) next = ptr + 1;
    }
    return fields;
}

int main(int argc, char** argv) {
    argparse::ArgumentParser args("BridgeRunner", "1.0", argparse::default_arguments::help);
    args.add_argument("--port").help("Local dashboard and REST API port")
        .default_value(8080).scan<'d', int>();
    args.add_argument("--dis-ip").help("DIS destination IPv4 address (unicast, broadcast or multicast)")
        .default_value(std::string("127.0.0.1"));
    args.add_argument("--dis-port").help("DIS destination UDP port")
        .default_value(3000).scan<'d', int>();
    DisIdentity identity;
    args.add_argument("--dis-exercise").help("Exercise ID")
        .default_value(int(identity.exercise)).scan<'d', int>();
    args.add_argument("--dis-site").help("Site ID")
        .default_value(int(identity.site)).scan<'d', int>();
    args.add_argument("--dis-application").help("Application ID")
        .default_value(int(identity.application)).scan<'d', int>();
    args.add_argument("--dis-entity").help("Base entity number (plus SimConnect configuration index)")
        .default_value(int(identity.entity)).scan<'d', int>();
    args.add_argument("--dis-force").help("Force ID")
        .default_value(int(identity.force)).scan<'d', int>();
    std::string defaultType;
    for (const auto field : identity.type) {
        if (!defaultType.empty()) defaultType += '.';
        defaultType += std::to_string(field);
    }
    args.add_argument("--dis-type").help("Kind.Domain.Country.Category.Subcategory.Specific.Extra")
        .default_value(defaultType);
    args.add_argument("--dis-marking").help("Entity marking (1 to 11 printable ASCII characters)")
        .default_value(identity.marking);

    try {
        args.parse_args(argc, argv);
        auto number = [&](const char* option, int low, int high) {
            const int value = args.get<int>(option);
            if (value < low || value > high)
                throw std::invalid_argument(std::string(option) + " must be between " +
                    std::to_string(low) + " and " + std::to_string(high));
            return value;
        };
        number("--port", 1, 65535);
        number("--dis-port", 1, 65535);
        identity.exercise = number("--dis-exercise", 1, 255);
        identity.site = number("--dis-site", 1, 65535);
        identity.application = number("--dis-application", 1, 65535);
        identity.entity = number("--dis-entity", 1, 65535);
        identity.force = number("--dis-force", 0, 255);
        identity.type = parseEntityType(args.get<std::string>("--dis-type"));
        identity.marking = args.get<std::string>("--dis-marking");
        if (identity.marking.empty() || identity.marking.size() > 11 ||
            !std::all_of(identity.marking.begin(), identity.marking.end(),
                         [](unsigned char c) { return c >= 32 && c <= 126; }))
            throw std::invalid_argument("--dis-marking requires 1 to 11 printable ASCII characters");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n' << args;
        return 1;
    }
    SessionManager mgr(identity);
    std::cout << "DIS 6 exercise " << int(identity.exercise) << ", base ID "
              << identity.site << '/' << identity.application << '/' << identity.entity
              << ", type " << args.get<std::string>("--dis-type") << '\n';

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
