// Playing with friends, over a network that exists only here: good and bad lines, damaged packets, and people who come and go.
#include <cmath>
#include <random>

#include "check.h"
#include "net/local_link.h"
#include "online/client.h"
#include "online/server.h"
#include "scene/map_file.h"

using namespace yard;

namespace {

MapFile load() {
    MapFile file;
    std::string error;
    CHECK(load_map(GE_CONTENT, "lantern-yard", file, error), "%s", error.c_str());
    return file;
}

struct Friends {
    LocalNetwork net;
    Server server;
    std::vector<std::unique_ptr<Client>> clients;
    std::vector<Input> keys;
    Friends(const Map& map, const Weather& weather, int people) : net(weather), server(map, net.server()) {
        for (int i = 0; i < people; ++i) clients.push_back(std::make_unique<Client>(map, net.join(), "Player " + std::to_string(i + 1)));
        keys.resize(size_t(people));
    }
    void run(float seconds) {
        for (int n = 0; n < int(seconds * kStepsPerSecond); ++n) {
            net.advance(double(kStepSeconds));
            server.step();
            for (size_t i = 0; i < clients.size(); ++i)
                if (clients[i]) clients[i]->step(keys[i]);
        }
    }
};

void everyone_sees_the_same(const MapFile& map, const Weather& weather, const char* what) {
    Friends f(map.rules, weather, 3);
    f.run(1.5f);
    for (const auto& c : f.clients) CHECK(c->playing(), "%s: %s", what, c->problem().c_str());
    f.keys[0] = {.move = {0, 1}, .yaw = 0.3f}, f.keys[1] = {.move = {0.4f, 1}, .yaw = -0.6f}, f.keys[2] = {.move = {0, 1}, .yaw = 1.2f, .run = true};
    f.run(1.2f);
    for (Input& k : f.keys) k.move = {};
    f.run(1.5f);
    for (size_t i = 0; i < 3; ++i) {
        const int seat = f.clients[i]->you();
        const float3 there = f.server.yard().player(seat).motion.position;
        CHECK(length(there - map.rules.spawns[size_t(seat)].at) > 1, "%s: player %zu walked", what, i);
        CHECK(length(f.clients[i]->me().motion.position - there) < 0.02f, "%s: player %zu is %.3f m from where the server has them", what, i, double(length(f.clients[i]->me().motion.position - there)));
        for (size_t k = 0; k < 3; ++k)
            if (k != i) CHECK(length(f.clients[k]->other(seat).motion.position - there) < 0.05f, "%s: player %zu sees player %zu somewhere else", what, k, i);
        CHECK(f.clients[i]->name_of(seat) == "Player " + std::to_string(i + 1), "%s: a name got lost", what);
    }
}

// Whoever walks sees it at once, however slow the line is.
void own_steps_do_not_wait(const MapFile& map) {
    Friends f(map.rules, {.delay = 0.15f}, 1);
    f.run(1.5f);
    const float3 before = f.clients[0]->me().motion.position;
    f.keys[0].move = {0, 1};
    f.run(0.1f);
    CHECK(length(f.clients[0]->me().motion.position - before) > 0.1f, "a step has to show before the answer comes");
}

void coming_and_going(const MapFile& map) {
    Friends f(map.rules, {}, kMostPlayers + 1);
    f.run(1);
    int in = 0, out = 0;
    for (const auto& c : f.clients) (c->playing() ? in : out) += 1;
    CHECK(in == kMostPlayers && out == 1 && f.server.people() == kMostPlayers, "%d play and %d could not", in, out);
    for (const auto& c : f.clients)
        if (!c->playing()) CHECK(c->problem() == "The yard is full", "it says: %s", c->problem().c_str());
    for (auto& c : f.clients)
        if (c->playing()) {
            c.reset();
            break;
        }
    f.run(0.5f);
    CHECK(f.server.people() == kMostPlayers - 1, "%d are left", f.server.people());
}

// Packets from strangers. Nothing may crash, and nobody who plays may notice.
void damaged_packets(const MapFile& map) {
    Friends f(map.rules, {}, 1);
    f.run(0.5f);
    std::minstd_rand random(5);
    auto stranger = f.net.join();
    std::vector<Bytes> real = {pack(Hello{.map = fingerprint(map.rules), .name = "Eve"}), pack(std::vector<Input>(3)), pack_again(), pack(Welcome{})};
    for (int i = 0; i < 4000; ++i) {
        Bytes b = real[random() % real.size()];
        for (unsigned n = random() % 4; n-- > 0 && !b.empty();) b[random() % b.size()] = uint8_t(random());
        if (random() % 3 == 0) b.resize(random() % (b.size() + 1));
        stranger->send(b, random() % 2 ? Delivery::kInOrder : Delivery::kNewest);
        if (i % 20 == 0) f.run(0.02f);
    }
    f.run(0.5f);
    CHECK(f.clients[0]->playing() && f.clients[0]->problem().empty(), "the player who was there still plays");
    // The same the other way: a client that reads rubbish.
    State state{.lamps = f.server.yard().lamps()};
    const Bytes good = pack(state);
    for (int i = 0; i < 4000; ++i) {
        Bytes b = good;
        for (unsigned n = 1 + random() % 6; n-- > 0;) b[random() % b.size()] = uint8_t(random());
        b.resize(random() % (b.size() + 1));
        BitReader in(b);
        Message kind;
        State out;
        if (read(in, kind) && kind == Message::kState && read(in, out, state.lamps)) CHECK(out.lamps.size() == state.lamps.size(), "a damaged packet changed how many lamps there are");
    }
}

}  // namespace

int main() {
    const MapFile map = load();
    if (failures) return report();
    everyone_sees_the_same(map, {}, "a good line");
    everyone_sees_the_same(map, {.delay = 0.08f, .jitter = 0.03f, .loss = 0.08f}, "a bad line");
    own_steps_do_not_wait(map);
    coming_and_going(map);
    damaged_packets(map);
    return report();
}
