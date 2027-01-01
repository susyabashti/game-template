#include "online/messages.h"

#include <cmath>

namespace yard {
namespace {

constexpr size_t kInputsSent = 8;

BitWriter begin(Message kind) {
    BitWriter out;
    out.bits(uint32_t(kind), 3);
    return out;
}

void put(BitWriter& out, float3 v) { out.f32(v.x), out.f32(v.y), out.f32(v.z); }

// A number from the network, which could be anything.
bool take(BitReader& in, float& v, float most) {
    v = in.f32();
    return in.ok() && std::isfinite(v) && std::fabs(v) <= most;
}
bool take(BitReader& in, float3& v, float most) { return take(in, v.x, most) && take(in, v.y, most) && take(in, v.z, most); }

}  // namespace

Bytes pack(const Hello& m) {
    BitWriter out = begin(Message::kHello);
    out.number(m.version), out.u32(m.map), out.text(m.name);
    return out.bytes();
}
Bytes pack(const Welcome& m) {
    BitWriter out = begin(Message::kWelcome);
    out.bits(uint32_t(m.you), 3), out.text(m.refused);
    return out.bytes();
}
Bytes pack(const std::vector<std::string>& names) {
    BitWriter out = begin(Message::kNames);
    for (size_t i = 0; i < kMostPlayers; ++i) out.text(i < names.size() ? names[i] : "");
    return out.bytes();
}
Bytes pack(const std::vector<Input>& latest) {
    BitWriter out = begin(Message::kInputs);
    const size_t n = std::min(latest.size(), kInputsSent);
    out.bits(uint32_t(n), 4);
    for (size_t i = latest.size() - n; i < latest.size(); ++i) {
        const Input& m = latest[i];
        out.u32(m.number), out.f32(m.move.x), out.f32(m.move.y), out.f32(m.yaw), out.f32(m.pitch);
        out.flag(m.jump), out.flag(m.run), out.flag(m.use);
    }
    return out.bytes();
}
Bytes pack(const State& m) {
    BitWriter out = begin(Message::kState);
    out.u32(m.step), out.bits(uint32_t(m.stage), 2), out.f32(m.left);
    for (const Lamp& l : m.lamps) out.flag(l.burns), out.bits(uint32_t(saturate(l.progress) * 31), 5);
    for (int i = 0; i < kMostPlayers; ++i) {
        const Player& p = m.players[i];
        out.flag(p.here);
        if (!p.here) continue;
        out.u32(m.used[i]), put(out, p.motion.position), put(out, p.motion.velocity), out.flag(p.motion.grounded);
        out.f32(p.yaw), out.f32(p.pitch), out.number(uint32_t(p.lit)), out.bits(uint32_t(p.lighting + 1), 6);
    }
    return out.bytes();
}
Bytes pack_again() { return begin(Message::kAgain).bytes(); }

bool read(BitReader& in, Message& kind) {
    const uint32_t k = in.bits(3);
    kind = Message(k);
    return in.ok() && k <= uint32_t(Message::kAgain);
}
bool read(BitReader& in, Hello& m) {
    m.version = in.number(), m.map = in.u32(), m.name = in.text();
    return in.ok();
}
bool read(BitReader& in, Welcome& m) {
    m.you = int(in.bits(3)), m.refused = in.text();
    return in.ok() && m.you < kMostPlayers;
}
bool read(BitReader& in, std::vector<std::string>& names) {
    names.clear();
    for (int i = 0; i < kMostPlayers; ++i) names.push_back(in.text());
    return in.ok();
}
bool read(BitReader& in, std::vector<Input>& latest) {
    latest.resize(in.bits(4));
    if (latest.size() > kInputsSent) return false;
    for (Input& m : latest) {
        m.number = in.u32();
        if (!take(in, m.move.x, 1) || !take(in, m.move.y, 1) || !take(in, m.yaw, 1e4f) || !take(in, m.pitch, 2)) return false;
        m.jump = in.flag(), m.run = in.flag(), m.use = in.flag();
    }
    return in.ok();
}
bool read(BitReader& in, State& m, const std::vector<Lamp>& lamps) {
    m.step = in.u32(), m.stage = Stage(in.bits(2)), m.lamps = lamps;
    if (!take(in, m.left, 1e5f)) return false;
    for (Lamp& l : m.lamps) l.burns = in.flag(), l.progress = float(in.bits(5)) / 31;
    for (int i = 0; i < kMostPlayers; ++i) {
        Player& p = m.players[i];
        p = {.here = in.flag()};
        if (!p.here) continue;
        m.used[i] = in.u32();
        if (!take(in, p.motion.position, 1e4f) || !take(in, p.motion.velocity, 1e3f)) return false;
        p.motion.grounded = in.flag();
        if (!take(in, p.yaw, 1e4f) || !take(in, p.pitch, 2)) return false;
        p.lit = int(in.number()), p.lighting = int(in.bits(6)) - 1;
        if (p.lighting >= int(lamps.size())) return false;
    }
    return in.ok();
}

}  // namespace yard
