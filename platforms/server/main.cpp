// The rules on their own, for a machine without a screen. It prints the code that players enter.
// Usage: [--content FOLDER] [--map ID] [--address a.b.c.d] [--port N] [--code CODE]
// A code that was given before keeps working after a restart.
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "network/socket_link.h"
#include "online/server.h"
#include "scene/map_file.h"

namespace {
volatile std::sig_atomic_t stopping = 0;
}

int main(int argc, char** argv) {
    using namespace yard;
    Invite invite;
    invite.address = own_address().value_or(invite.address);
    invite.port = 40100;
    invite.secret = new_secret();
    std::string content = GE_CONTENT, map = "lantern-yard", error;
    for (int i = 1; i < argc; i += 2) {
        const std::string arg = argv[i], value = i + 1 < argc ? argv[i + 1] : "";
        unsigned a, b, c, d;
        if (arg == "--content" && !value.empty()) content = value;
        else if (arg == "--map" && !value.empty()) map = value;
        else if (arg == "--address" && std::sscanf(value.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d) == 4 && a < 256 && b < 256 && c < 256 && d < 256) invite.address = {uint8_t(a), uint8_t(b), uint8_t(c), uint8_t(d)};
        else if (arg == "--port" && std::atoi(value.c_str()) > 0 && std::atoi(value.c_str()) < 65536) invite.port = uint16_t(std::atoi(value.c_str()));
        else if (arg == "--code" && read_invite(value)) invite = *read_invite(value);
        else return std::fprintf(stderr, "Usage: %s [--content FOLDER] [--map ID] [--address a.b.c.d] [--port N] [--code CODE]\n", argv[0]), 2;
    }
    MapFile file;
    if (!load_map(content, map, file, error)) return std::fprintf(stderr, "%s\n", error.c_str()), 1;
    const std::unique_ptr<SocketServer> link = SocketServer::open(invite, kMostPlayers);
    if (!link) return std::fprintf(stderr, "Could not listen on port %d.\n", invite.port), 1;
    Server server(file.rules, *link, {}, uint32_t(new_secret()));
    std::printf("Listening at %s\nCode: %s\n", invite.address_text().c_str(), invite.code().c_str());
    std::fflush(stdout);
    std::signal(SIGINT, [](int) { stopping = 1; });
    std::signal(SIGTERM, [](int) { stopping = 1; });

    using Clock = std::chrono::steady_clock;
    const auto step = std::chrono::nanoseconds(1'000'000'000 / kStepsPerSecond);
    auto next = Clock::now();
    int people = 0;
    while (!stopping) {
        server.step();
        if (server.people() != people) std::printf("%d here\n", people = server.people()), std::fflush(stdout);
        next += step;
        // After a long pause, carry on from here instead of rushing to catch up.
        if (Clock::now() - next > std::chrono::milliseconds(250)) next = Clock::now();
        std::this_thread::sleep_until(next);
    }
}
