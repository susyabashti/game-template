// Checks invite codes, and plays over real sockets on this machine.
#include <cmath>
#include <thread>

#include "check.h"
#include "net/local_link.h"
#include "network/online.h"
#include "network/socket_link.h"
#include "online/client.h"
#include "online/server.h"
#include "scene/map_file.h"

using namespace yard;

namespace {

void codes() {
    for (int i = 0; i < 200; ++i) {
        Invite a;
        const uint64_t r = new_secret();
        a.address = {uint8_t(r), uint8_t(r >> 8), uint8_t(r >> 16), uint8_t(r >> 24)};
        a.port = uint16_t(r >> 32 | 1);
        a.secret = new_secret();
        std::string code = a.code();
        CHECK(code.size() == 29, "the code is %s", code.c_str());
        CHECK(read_invite(code) == a, "%s does not come back", code.c_str());
        for (char& c : code) c = char(std::tolower(c));
        CHECK(read_invite(" " + code + "\n") == a, "small letters are not understood");
        // One wrong letter must be noticed.
        code[size_t(r % 4)] = code[size_t(r % 4)] == '7' ? '8' : '7';
        CHECK(!read_invite(code), "a wrong letter went unnoticed");
    }
    CHECK(!read_invite("") && !read_invite("hello") && !read_invite("7777-7777"), "nonsense is taken for a code");
}

void over_sockets() {
    MapFile map;
    std::string error, code;
    CHECK(load_map(GE_CONTENT, "lantern-yard", map, error), "%s", error.c_str());
    const Online online = friends_on_this_network();
    auto link = online.host(3, code, error);
    if (!link) return void(printf("No network here: %s\n", error.c_str()));
    Invite invite = *read_invite(code);
    CHECK(!SocketServer::open(invite, 4), "two servers share a port");
    CHECK(!online.join("7777", error), "half a code is enough");
    LocalNetwork here;
    JoinedLinks both(here.server(), *link);
    Server server(map.rules, both);
    std::vector<std::unique_ptr<Client>> clients;
    clients.push_back(std::make_unique<Client>(map.rules, here.join(), "Host"));
    for (const char* name : {"Mia", "Oskar"}) clients.push_back(std::make_unique<Client>(map.rules, online.join(code, error), name));
    ++invite.secret;
    Client stranger(map.rules, SocketClient::open(invite), "Nobody");
    const auto run = [&](int steps, const Input& keys) {
        for (int i = 0; i < steps; ++i) {
            here.advance(1.0 / 60);
            server.step();
            for (auto& c : clients) c->step(keys);
            stranger.step({});
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    };
    for (int i = 0; i < 40 && server.people() < 3; ++i) run(15, {});
    CHECK(server.people() == 3, "%d people joined", server.people());
    CHECK(!stranger.playing(), "someone without the code got in");
    run(60, {.move = {0, 1}, .yaw = 0.5f});
    run(60, {});
    for (auto& c : clients) {
        CHECK(c->playing(), "%s", c->problem().c_str());
        if (!c->playing()) continue;
        CHECK(length(c->me().motion.position - server.yard().player(c->you()).motion.position) < 0.5f, "a player is in the wrong place");
        CHECK(c->ping_ms() < 60, "the round trip was measured as %d ms", c->ping_ms());
    }
    clients.pop_back();
    run(60, {});
    CHECK(server.people() == 2, "nobody noticed that someone left");
}

}  // namespace

int main() {
    codes();
    over_sockets();
    return report();
}
