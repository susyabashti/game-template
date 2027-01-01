#include "rules/yard.h"

#include <algorithm>

namespace yard {

Gait gait() { return {}; }

const std::vector<SolidShape>& shapes() {
    static const std::vector<SolidShape> all = {{SolidShape::Kind::kCylinder, {0.56f, 1.76f, 0.56f}}};
    return all;
}

MotionEvents move(Player& p, const Input& in, const Solids& solids) {
    MotionEvents events;
    const Gait g = gait();
    float2 stick = in.move;
    if (const float far = length(stick); far > 1) stick = stick * (1 / far);
    const float speed = in.run && stick.y > 0 ? g.sprint : g.walk;
    const float s = sin(in.yaw), c = cos(in.yaw);
    const float3 wanted = float3(c * stick.x - s * stick.y, 0, -s * stick.x - c * stick.y) * speed;
    Skip skip;
    skip.all_bodies = true;
    p.motion = walk(solids, 0, {}, skip, p.motion, wanted, in.jump, g, &events);
    p.yaw = in.yaw, p.pitch = in.pitch;
    return events;
}

int lamp_in_reach(const Player& p, const std::vector<Lamp>& lamps, const Solids& solids, float reach) {
    const float3 eye = p.motion.position + float3(0, kEye, 0);
    const float3 ahead(-sin(p.yaw) * cos(p.pitch), sin(p.pitch), -cos(p.yaw) * cos(p.pitch));
    Skip skip;
    skip.all_bodies = true;
    int best = -1;
    float closest = 0.75f;                       // How directly they look at it. This is about 40 degrees off.
    for (size_t i = 0; i < lamps.size(); ++i) {
        const float3 way = lamps[i].at - eye;
        const float far = length(way);
        if (lamps[i].burns || far > reach || far < 0.01f) continue;
        const float facing = dot(way / far, ahead);
        // The last few centimetres belong to the lamp itself.
        if (facing > closest && solids.clear(eye, way / far, max(far - 0.3f, 0.f), skip)) best = int(i), closest = facing;
    }
    return best;
}

Yard::Yard(const Map& map, const Rules& rules, uint32_t seed) : rules_(rules), solids_(map.solids, shapes(), map.waters), spawns_(map.spawns), random_(seed | 1) {
    for (const Spot& s : map.spots)
        if (s.tag == "lamp") lamps_.push_back({s.at});
}

int Yard::join(const std::string& name) {
    for (int i = 0; i < kMostPlayers; ++i) {
        if (players_[i].here) continue;
        players_[i] = {.here = true, .name = name.substr(0, 20)};
        put_at_start(i);
        return i;
    }
    return -1;
}

void Yard::put_at_start(int n) {
    const Spawn& s = spawns_[size_t(n) % spawns_.size()];
    Player& p = players_[n];
    p.motion = {.position = s.at, .grounded = true};
    p.yaw = s.yaw, p.pitch = 0, p.lit = 0, p.lighting = -1;
}

void Yard::begin() {
    for (int i = 0; i < kMostPlayers; ++i)
        if (players_[i].here) put_at_start(i);
    for (Lamp& l : lamps_) l = {l.at};
    stage_ = Stage::kPlaying;
    left_ = rules_.day;
    next_gust_ = rules_.day - rules_.first_gust;
}

int Yard::burning() const {
    return int(std::count_if(lamps_.begin(), lamps_.end(), [](const Lamp& l) { return l.burns; }));
}

void Yard::step(const Input (&inputs)[kMostPlayers]) {
    for (int i = 0; i < kMostPlayers; ++i)
        if (players_[i].here) move(players_[i], inputs[i], solids_);
    if (stage_ != Stage::kPlaying) return;
    left_ = max(left_ - kStepSeconds, 0.f);
    light(inputs);
    if (left_ <= next_gust_) blow(), next_gust_ -= rules_.gusts_apart;
    if (burning() == int(lamps_.size())) stage_ = Stage::kWon;
    else if (left_ <= 0) stage_ = Stage::kLost;
}

void Yard::light(const Input (&inputs)[kMostPlayers]) {
    std::vector<float> faster(lamps_.size(), 0.f);
    for (int i = 0; i < kMostPlayers; ++i) {
        Player& p = players_[i];
        p.lighting = p.here && inputs[i].use ? lamp_in_reach(p, lamps_, solids_, rules_.reach) : -1;
        if (p.lighting >= 0) faster[size_t(p.lighting)] += kStepSeconds / rules_.to_light;  // Two are twice as fast.
    }
    for (size_t l = 0; l < lamps_.size(); ++l) {
        Lamp& lamp = lamps_[l];
        if (lamp.burns) {
            lamp.age += kStepSeconds;
            continue;
        }
        lamp.progress = faster[l] > 0 ? lamp.progress + faster[l] : 0;
        if (lamp.progress < 1) continue;
        lamp = {lamp.at, true};
        for (Player& p : players_)
            if (p.lighting == int(l)) ++p.lit, p.lighting = -1;
    }
}

void Yard::blow() {
    std::vector<Lamp*> open;
    for (Lamp& l : lamps_)
        if (l.burns && l.age > rules_.calm) open.push_back(&l);
    if (open.empty()) return;
    random_ ^= random_ << 13, random_ ^= random_ >> 17, random_ ^= random_ << 5;
    Lamp& out = *open[random_ % open.size()];
    out = {out.at};
}

}  // namespace yard
