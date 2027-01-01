// The rules, without pictures, sound or a network: who wins, what the wind does, and that the real yard can be played.
#include <cmath>

#include "check.h"
#include "rules/yard.h"
#include "scene/map_file.h"

using namespace yard;

namespace {

// A bare floor with three lamps in a row, and a wall behind the last one.
Map small_yard() {
    Map m;
    m.id = "small", m.lo = {-12, -1, -12}, m.hi = {12, 6, 12};
    m.solids.push_back({{SolidShape::Kind::kBox, {24, 0.4f, 24}}, {{0, -0.4f, 0}, {}}});
    m.solids.push_back({{SolidShape::Kind::kBox, {3, 3, 0.3f}}, {{0, 0, -7.0f}, {}}});
    for (const float z : {-2.f, -4.f, -6.5f}) m.spots.push_back({.tag = "lamp", .at = {0.5f, 1.6f, z}});
    for (const float x : {-2.f, 0.f, 2.f, 4.f}) m.spawns.push_back({.at = {x, 0, 2}, .yaw = 0});
    return m;
}

struct Round {
    Map map = small_yard();
    Yard yard;
    Input in[kMostPlayers];
    explicit Round(Rules r = {}, uint32_t seed = 1) : yard(map, r, seed) {}
    void steps(float seconds) {
        for (int i = 0; i < int(seconds * 60 + 0.5f); ++i) yard.step(in);
    }
    // One step towards a lamp, looking at it. Returns whether it is near enough to be lit.
    bool approach(int who, int lamp) {
        const float3 eye = yard.player(who).motion.position + float3(0, kEye, 0), way = yard.lamps()[size_t(lamp)].at - eye;
        const float flat = length(float2(way.x, way.z));
        in[who] = {.move = {0, flat > 1.2f ? 1.f : 0.f}, .yaw = std::atan2(-way.x, -way.z), .pitch = std::atan2(way.y, flat), .run = true};
        return flat < 1.9f;
    }
    // Walks to it, then holds the key until it burns.
    bool light(int who, int lamp, float patience = 12) {
        for (int i = 0; i < int(patience * 60); ++i) {
            if (yard.lamps()[size_t(lamp)].burns) return in[who] = {}, true;
            in[who].use = approach(who, lamp);
            yard.step(in);
        }
        in[who] = {};
        return false;
    }
};

void winning_and_losing() {
    Round r;
    const int you = r.yard.join("Ada");
    CHECK(you == 0 && r.yard.stage() == Stage::kWaiting, "the first player gets seat %d", you);
    r.yard.begin();
    CHECK(r.yard.stage() == Stage::kPlaying && r.yard.burning() == 0 && std::fabs(r.yard.left() - 90) < 0.1f, "a round begins dark, with all its time");
    for (int lamp = 0; lamp < 3; ++lamp) CHECK(r.light(you, lamp), "lamp %d was not lit", lamp);
    CHECK(r.yard.stage() == Stage::kWon && r.yard.player(you).lit == 3, "all three burn, and the round is won");

    r.yard.begin();
    CHECK(r.yard.burning() == 0 && r.yard.player(you).lit == 0, "a new round starts from nothing");
    r.steps(89);
    CHECK(r.yard.stage() == Stage::kPlaying, "there is still a second");
    r.steps(1.5f);
    CHECK(r.yard.stage() == Stage::kLost, "night has come");
}

void lighting() {
    Round r;
    const int you = r.yard.join("Ada");
    r.yard.begin();
    r.in[you].use = true;
    r.steps(2);
    CHECK(r.yard.burning() == 0, "no lamp is near enough from the start");
    CHECK(r.light(you, 0), "close by it works");
    // Letting go half way puts the match out.
    Round again;
    const int me = again.yard.join("Ada");
    again.yard.begin();
    while (!again.approach(me, 0) && again.yard.left() > 60) again.yard.step(again.in);
    again.in[me].use = true, again.in[me].move = {};
    again.steps(0.35f);
    const int busy = again.yard.player(me).lighting;
    CHECK(busy >= 0 && again.yard.lamps()[size_t(max(busy, 0))].progress > 0.3f, "it is half lit");
    again.in[me].use = false;
    again.steps(1);
    CHECK(again.yard.burning() == 0, "half is not enough");
    // From behind the wall nothing is in reach.
    Player behind;
    behind.motion.position = {0.5f, 0, -8.2f}, behind.yaw = kPi;
    CHECK(lamp_in_reach(behind, r.yard.lamps(), r.yard.solids(), 2.3f) < 0, "not through a wall");
}

void wind() {
    Round r({.day = 90, .first_gust = 12, .gusts_apart = 5}, 3);
    const int you = r.yard.join("Ada");
    r.yard.begin();
    CHECK(r.light(you, 0) && r.light(you, 1), "two lamps burn");
    r.steps(25);
    CHECK(r.yard.burning() < 2, "the wind has blown one of them out");
    CHECK(r.yard.stage() == Stage::kPlaying, "and the round goes on");
}

void seats() {
    Round r;
    for (int i = 0; i < kMostPlayers; ++i) CHECK(r.yard.join("Player") == i, "seat %d is free", i);
    CHECK(r.yard.join("One more") == -1, "the yard is full");
    r.yard.leave(2);
    CHECK(r.yard.join("One more") == 2, "the seat of whoever left is free again");
}

// Every lamp of the real yard can be lit from somewhere a player can stand, and the stair leads up.
void real_yard() {
    MapFile file;
    std::string error;
    CHECK(load_map(GE_CONTENT, "lantern-yard", file, error), "%s", error.c_str());
    if (!error.empty()) return;
    Yard yard(file.rules);
    const int you = yard.join("Ada");
    yard.begin();
    CHECK(yard.lamps().size() == 10, "%zu lamps", yard.lamps().size());
    for (size_t i = 0; i < yard.lamps().size(); ++i) {
        const float3 at = yard.lamps()[i].at;
        bool can = false;
        for (float a = 0; a < 2 * kPi && !can; a += 0.3f)
            for (const float floor : {0.f, 0.6f, 3.f}) {
                Player p;
                p.motion.position = {at.x + 1.1f * std::cos(a), floor + 0.02f, at.z + 1.1f * std::sin(a)};
                const Motion before = p.motion;
                for (int s = 0; s < 20; ++s) move(p, {}, yard.solids());  // They fall, or are pushed out of something, if this is no place to stand.
                if (length(p.motion.position - before.position) > 0.1f || !p.motion.grounded) continue;
                const float3 way = at - p.motion.position - float3(0, kEye, 0);
                p.yaw = std::atan2(-way.x, -way.z), p.pitch = std::atan2(way.y, length(float2(way.x, way.z)));
                can |= lamp_in_reach(p, yard.lamps(), yard.solids(), yard.rules().reach) == int(i);
            }
        CHECK(can, "lamp %zu at %.1f %.1f %.1f cannot be lit from anywhere", i, double(at.x), double(at.y), double(at.z));
    }
    Player p = yard.player(you);
    p.motion.position = {-7.95f, 0.05f, 4.2f};
    for (int s = 0; s < 60 * 4; ++s) move(p, {.move = {0, 1}}, yard.solids());
    CHECK(p.motion.position.y > 2.9f, "the stair was climbed to %.2f m", double(p.motion.position.y));
    for (const Spawn& s : file.rules.spawns) {
        Player q;
        q.motion.position = s.at;
        for (int k = 0; k < 30; ++k) move(q, {}, yard.solids());
        CHECK(length(q.motion.position - s.at) < 0.1f, "a start at %.1f %.1f is inside something", double(s.at.x), double(s.at.z));
    }
}

}  // namespace

int main() {
    winning_and_losing();
    lighting();
    wind();
    seats();
    real_yard();
    return report();
}
