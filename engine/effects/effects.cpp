#include "effects/effects.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "render/look.h"
#include "render/reach.h"

namespace ge {
namespace {

constexpr float kGravity = 9.8f;
constexpr size_t kMostMotes = 900;

const float3 kFire(1.f, 0.62f, 0.26f);

// The dust a surface gives off.
float3 dust_of(Material m) {
    switch (m) {
        case Material::kWood: return hex(0xC9A67C);
        case Material::kMetal: return hex(0xB8B2AA);
        case Material::kCeramic: return hex(0xD49A78);
        case Material::kGlass: return hex(0xE4EFEA);
        case Material::kFabric: return hex(0xE3D3AC);
        case Material::kPlaster: return hex(0xF0E4CE);
        case Material::kWater: return hex(0xE8F4F4);
        case Material::kSnow: return hex(0xF1F5FA);
        case Material::kIce: return hex(0xD6EAF2);
        case Material::kRubber: return hex(0x8A8580);
        default: return hex(0xD2C5AF);
    }
}

float3 aside(float3 way) { return normalize(cross(way, abs(way.y) < 0.9f ? float3(0, 1, 0) : float3(1, 0, 0))); }

// Quickly to nearly full size, then slowly on.
float growth(float t, float grown) {
    if (t >= grown) return 1 + 0.12f * (t - grown);
    const float left = 1 - t / grown;
    return 1 - left * left * left;
}

}  // namespace

Effects::Effects() { motes_.reserve(kMostMotes + 64); }

float Effects::random(float from, float to) {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return from + (to - from) * float(state_ >> 8) / 16777216.f;
}
float3 Effects::random_direction() {
    const float y = random(-1, 1), a = random(0, 2 * kPi), r = sqrt(1 - y * y);
    return {r * ge::cos(a), y, r * ge::sin(a)};
}
float3 Effects::random_colour_near(float3 colour, float by) { return colour * random(1 - by, 1 + by); }

void Effects::add(Mote m) {
    m.seed = random(0, 1);
    if (motes_.size() >= kMostMotes) motes_.erase(motes_.begin());
    motes_.push_back(m);
}

void Effects::light(float3 at, float3 from, float3 colour, float reach, float life, float most) { lights_.push_back({at, from, colour, reach, 0, life, most}); }

// --- Ready to use ---

void Effects::sparkle(float3 middle, float3 reach, float3 colour, int count, float size, float speed, float life) {
    const float turn = random(0, 2 * kPi);
    for (int i = 0; i < count; ++i) {
        const float y = random(-0.25f, 0.95f), r = sqrt(1 - y * y), a = turn + 2 * kPi * (float(i) + random(-0.25f, 0.25f)) / float(count);
        const float3 way(r * ge::cos(a), y, r * ge::sin(a));
        Mote m;
        m.kind = GE_SPRITE_GLINT;
        m.at = middle + way * reach;
        m.velocity = way * (speed * random(0.7f, 1.25f));
        m.drag = 5.5f;
        m.fall = 0.6f;
        m.glow = i % 3 == 0 ? mix(colour, float3(1.f), 0.7f) * 9.f : colour * 5.f;
        m.from = size * 0.3f;
        m.to = size * random(0.6f, 1.25f);
        m.grown = 0.25f;
        m.wears_from = 0.55f;
        m.twinkle = random(5, 9);
        m.life = life * random(0.7f, 1.2f);
        m.turn = random(-0.25f, 0.25f);
        add(m);
    }
}

void Effects::drops(float3 at, float3 way, float spread, int count, float size, float speed, float3 colour, float floor) {
    for (int i = 0; i < count; ++i) {
        Mote m;
        m.kind = GE_SPRITE_DROP;
        m.at = at + random_direction() * (size * 2);
        m.velocity = (way + random_direction() * spread) * (speed * random(0.45f, 1.15f));
        m.fall = kGravity;
        m.drag = 0.6f;
        m.colour = colour;
        m.opacity = 0.92f;
        m.from = m.to = size * random(0.5f, 1.2f);
        m.life = random(0.5f, 1.0f);
        m.wears_from = 1;
        m.floor = floor;
        add(m);
    }
}

// A flat wet spot that dries up.
void Effects::spill(float3 at, float size, float3 colour, float life) {
    Mote m;
    m.kind = GE_SPRITE_SPOT;
    m.at = at + float3(0, 0.005f, 0);
    m.colour = colour;
    m.opacity = 0.85f;
    m.from = size * 0.45f;
    m.to = size;
    m.grown = 0.12f;
    m.life = life;
    m.wears_from = 0.45f;
    m.turn = random(0, 2 * kPi);
    born_.push_back(m);
}

void Effects::puff(float3 at, float size, float3 colour, int count) {
    for (int i = 0; i < count; ++i) {
        const float3 way = random_direction();
        Mote m;
        m.to = size * random(0.6f, 1.1f);
        m.from = m.to * 0.4f;
        m.at = at + way * (size * 0.3f);
        m.velocity = way * (size * random(0.5f, 1.5f)) + float3(0, size * 0.6f, 0);
        m.drag = 4;
        m.curl = 0.3f;
        m.colour = random_colour_near(colour, 0.06f);
        m.opacity = 0.7f;
        m.softness = 0.8f;
        m.grown = 0.5f;
        m.wears_from = 0.1f;
        m.life = random(0.5f, 1.1f);
        m.turn = random(0, 2 * kPi);
        m.spin = random(-1, 1);
        add(m);
    }
}

void Effects::flame(float3 at, float size, float3 colour, float seconds) {
    owed_ += seconds * 26;
    for (; owed_ > 0; --owed_) {
        Mote m;
        m.kind = GE_SPRITE_GLOW;
        m.at = at + random_direction() * (size * 0.25f);
        m.velocity = float3(random(-0.2f, 0.2f), random(1.2f, 2.4f), random(-0.2f, 0.2f)) * size;
        m.glow = mix(colour, float3(1.f), random(0, 0.35f)) * 7.f;
        m.from = size * random(0.5f, 0.9f);
        m.to = size * 0.15f;
        m.grown = 1;
        m.wears_from = 0.3f;
        m.life = random(0.22f, 0.45f);
        add(m);
    }
}

void Effects::strike(float3 at, float3 normal, Material material) {
    if (material == Material::kWater) {
        splash(at, 0.05f, 0.35f);
        return;
    }
    const float3 dust = dust_of(material), across = aside(normal);
    const bool sparks = material == Material::kMetal || material == Material::kStone;
    // One plume straight out, and a low ring of dust along the surface.
    for (int i = 0; i < 6; ++i) {
        const bool plume = i < 3;
        const float a = 2 * kPi * float(i) / 3 + random(0, 1);
        const float3 ring = across * ge::cos(a) + cross(normal, across) * ge::sin(a);
        Mote m;
        m.at = at + normal * 0.02f;
        m.velocity = plume ? (normal + random_direction() * 0.25f) * random(0.8f, 2.2f) : (ring + normal * 0.35f) * random(0.35f, 0.8f);
        m.drag = 6;
        m.curl = 0.3f;
        m.colour = random_colour_near(dust, 0.06f);
        m.opacity = plume ? 0.85f : 0.6f;
        m.softness = 0.8f;
        m.from = 0.02f;
        m.to = plume ? random(0.07f, 0.12f) : random(0.06f, 0.10f);
        m.grown = 0.4f;
        m.wears_from = 0.12f;
        m.life = random(0.32f, 0.55f);
        m.turn = random(0, 2 * kPi);
        m.spin = random(-1.5f, 1.5f);
        add(m);
    }
    if (sparks) {
        const int count = material == Material::kMetal ? 9 : 3;
        for (int i = 0; i < count; ++i) {
            Mote m;
            m.kind = GE_SPRITE_STREAK;
            m.at = at;
            m.velocity = (normal + random_direction() * 0.85f) * random(2.5f, 8);
            m.drag = 3;
            m.fall = 7;
            m.glow = kFire * 16.f;
            m.from = m.to = 0.0045f;
            m.life = random(0.10f, 0.28f);
            m.wears_from = 0.45f;
            add(m);
        }
        if (material == Material::kMetal) light(at + normal * 0.05f, at + normal * 0.05f, kFire * 0.8f, 1.5f, 0.05f);
    }
}

void Effects::bang(float3 at, float floor, bool softened) {
    const float bright = softened ? 0.1f : 1;  // Of the white in the middle, which can fill the whole view.
    Mote m;
    m.kind = GE_SPRITE_GLOW;
    m.at = at;
    m.glow = float3(1, 0.96f, 0.90f) * (60 * bright);
    m.from = 1.6f;
    m.to = 2.8f;
    m.life = 0.16f;
    m.wears_from = 0;
    add(m);
    m.kind = GE_SPRITE_FLARE;
    m.glow = float3(1, 0.97f, 0.92f) * (40 * bright);
    m.colour = float3(9.f);
    m.from = 0.5f;
    m.to = 1.15f;
    m.life = 0.10f;
    m.turn = random(0, 2 * kPi);
    add(m);
    light(at + float3(0, 0.3f, 0), at, float3(1, 0.95f, 0.86f) * 70.f, 12, 0.26f, softened ? 1.f : 6.f);  // It blinds, so it may wash out what is close.
    for (int i = 0; i < 22; ++i) {
        const float3 way = normalize(random_direction() + float3(0, 0.35f, 0));
        m = {};
        m.kind = GE_SPRITE_STREAK;
        m.at = at + way * 0.2f;
        m.velocity = way * random(9, 20);
        m.drag = 6;
        m.fall = 5;
        m.glow = float3(1, 0.88f, 0.62f) * 18.f;
        m.from = m.to = random(0.007f, 0.014f);
        m.life = random(0.18f, 0.50f);
        m.wears_from = 0.4f;
        add(m);
    }
    m = {};
    m.kind = GE_SPRITE_SHOCK;
    m.at = float3(at.x, floor + 0.02f, at.z);
    m.glow = float3(1, 0.95f, 0.86f) * 6.f;
    m.opacity = 0.9f;
    m.from = 0.3f;
    m.to = 3.0f;
    m.grown = 1;
    m.life = 0.32f;
    m.wears_from = 0;
    add(m);
    // The smoke rolls outwards along the ground and leaves a gap to slip through.
    SmokeBurst b;
    b.half = {0.70f, 0.45f, 0.70f};
    b.middle = {at.x, max(floor + b.half.y, at.y), at.z};
    b.colour = hex(0xE6DED3);
    b.room = 2;
    b.force = 6.5f;
    b.swells = 3.5f;
    b.along_ground = 0.75f;
    b.thick = 9;
    b.billow = 1.5f;
    b.folds = 1.7f;
    b.carried = 0.25f;
    b.thins_from = 0.45f, b.gone_at = 1.6f;
    bursts_.push_back(b);
}

void Effects::land(float3 at, float radius, float strength, Material ground, float room) {
    if (ground == Material::kWater) return splash(at, radius, strength, room);
    const float3 dust = dust_of(ground);
    radius = clamp(radius, 0.08f, 1.1f);
    const int count = int(clamp(12 + radius * 22, 14, 28));
    const float turn = random(0, 2 * kPi);
    for (int i = 0; i < count; ++i) {
        const float a = turn + 2 * kPi * (float(i) + random(-0.3f, 0.3f)) / float(count);
        const float3 way(ge::cos(a), 0, ge::sin(a));
        Mote m;
        m.to = (0.10f + radius * 0.62f) * random(0.6f, 1.35f) * (0.55f + 0.45f * strength);
        m.from = m.to * 0.55f;
        m.at = at + way * (radius * random(0.6f, 1.0f)) + float3(0, m.to * 0.15f, 0);
        m.velocity = (way + float3(0, random(0.05f, 0.25f), 0)) * ((0.7f + 1.9f * strength) * (0.6f + radius) * random(0.6f, 1.3f));
        m.drag = 5.5f;
        m.fall = -0.15f;
        m.colour = random_colour_near(dust, 0.06f);
        m.opacity = 0.40f + 0.30f * strength;
        m.softness = 0.80f;
        m.grown = 0.6f;
        m.wears_from = -0.6f;  // Thin and torn from the start.
        m.life = random(0.40f, 0.70f) * (0.75f + 0.4f * radius);
        m.turn = random(0, 2 * kPi);
        m.spin = random(-1, 1);
        add(m);
    }
}

void Effects::scrape(float3 at, float3 velocity, Material ground) {
    const float speed = length(velocity);
    if (speed < 0.5f) return;
    const float3 way = velocity / speed, side = normalize(cross(way, {0, 1, 0})), dust = dust_of(ground);
    const float strength = saturate(speed / 7);
    for (int i = 0; i < 2; ++i) {
        const float out = random(-1, 1);
        Mote m;
        m.to = random(0.20f, 0.44f) * (0.5f + 0.5f * strength);
        m.from = m.to * 0.50f;
        m.at = at + side * (0.24f * out) + way * random(-0.35f, 0.45f) + float3(0, m.to * 0.15f, 0);
        // Dragged along for a moment, then it hangs in the air behind.
        m.velocity = velocity * random(0.12f, 0.38f) + side * (0.9f * out * strength) + float3(0, random(0.15f, 0.55f) * strength, 0);
        m.drag = 5;
        m.fall = -0.12f;
        m.colour = random_colour_near(dust, 0.06f);
        m.opacity = 0.26f + 0.26f * strength;
        m.softness = 0.80f;
        m.grown = 0.6f;
        m.wears_from = -0.6f;  // Thin and torn from the start.
        m.life = random(0.45f, 0.95f);
        m.turn = random(0, 2 * kPi);
        m.spin = random(-1, 1);
        add(m);
    }
}

void Effects::splash(float3 at, float radius, float strength, float room) {
    radius = clamp(radius, 0.04f, 1.1f);
    for (int i = 0; i < 2; ++i) {
        Mote m;
        m.kind = GE_SPRITE_RIPPLE;
        m.at = at + float3(0, 0.006f + 0.002f * float(i), 0);
        m.colour = hex(0xEAF6F6);
        m.opacity = i ? 0.6f : 0.9f;
        m.from = radius * (i ? 0.2f : 0.7f);
        m.to = min((0.16f + radius * 2.7f) * (0.6f + 0.6f * strength) * (i ? 0.7f : 1.f), max(room * 1.1f, 0.12f));
        m.from = min(m.from, m.to * 0.8f);
        m.grown = 0.95f;
        m.wears_from = 0.08f;
        m.life = (0.6f + 0.5f * strength) * (i ? 1.25f : 1.f);
        add(m);
    }
    const int crown = int(8 + 44 * strength * (0.4f + min(radius, 0.8f)));
    const float turn = random(0, 2 * kPi);
    for (int i = 0; i < crown; ++i) {
        const float a = turn + 2 * kPi * float(i) / float(crown);
        const float3 way(ge::cos(a), 0, ge::sin(a));
        Mote m;
        m.kind = GE_SPRITE_DROP;
        m.at = at + way * (radius * 0.8f) + float3(0, 0.02f, 0);
        m.velocity = (way * random(0.35f, 0.75f) + float3(0, random(0.7f, 1.5f), 0)) * (1.1f + 2.2f * strength);
        m.fall = kGravity;
        m.drag = 0.5f;
        m.colour = hex(0xC4E2E4);
        m.opacity = 0.9f;
        m.from = m.to = (0.009f + 0.026f * strength * (0.4f + min(radius, 0.8f))) * random(0.5f, 1.4f);
        m.life = 0.9f;
        m.wears_from = 1;
        m.floor = at.y;
        const float lands_at = radius * 0.8f + length(float2(m.velocity.x, m.velocity.z)) * (2 * m.velocity.y / kGravity);
        m.lands = lands_at < room && random(0, 1) < 0.5f ? Mote::kInARing : Mote::kInNothing;
        add(m);
    }
    for (int i = 0; i < int(3 + 7 * strength); ++i) {  // Spray.
        const float3 way = random_direction();
        Mote m;
        m.to = (0.03f + 0.13f * radius) * random(0.7f, 1.2f);
        m.from = m.to * 0.4f;
        m.at = at + float3(way.x * radius * 0.7f, 0.02f, way.z * radius * 0.7f);
        m.velocity = float3(way.x * 0.5f, 0.6f + abs(way.y), way.z * 0.5f) * (0.5f + 1.2f * strength);
        m.drag = 5;
        m.fall = 2;
        m.colour = hex(0xF4FBFB);
        m.opacity = 0.5f;
        m.softness = 0.5f;
        m.wears_from = 0.05f;
        m.life = random(0.22f, 0.42f);
        m.turn = random(0, 2 * kPi);
        add(m);
    }
}

// --- Motion ---

void Effects::clear() {
    motes_.clear();
    born_.clear();
    lights_.clear();
    bursts_.clear();
    smoke_.clear();
}

void Effects::move(Mote& m, float seconds) {
    if (m.curl > 0) {
        // Slow eddies, the same for everything in one place, so that neighbours drift together.
        const float3 q = m.at * 3.1f;
        const float3 air(ge::sin(q.y * 1.7f + clock_ * 1.3f) + ge::sin(q.z * 1.1f - clock_ * 0.9f), 0.5f * ge::sin(q.x * 1.3f + clock_ * 1.1f), ge::sin(q.x * 1.5f - clock_ * 1.2f) + ge::cos(q.y * 1.9f + clock_ * 0.8f));
        m.velocity += air * (m.curl * seconds);
    }
    m.velocity.y -= m.fall * seconds;
    m.velocity *= ge::exp(-m.drag * seconds);
    m.at += m.velocity * seconds;
    m.turn += m.spin * seconds;
}

// Where the light of a flash is stopped. Without this, a bang would light the room next door, and give away who is there.
void Effects::find_walls(Light& l, const Walls& walls) {
    if (!walls || l.reach < 2) return;  // The smallest do not get anywhere.
    // A muzzle that pokes into a wall shines from in front of it. One that is all in the wall gives no light.
    if (const float far = length(l.at - l.from); far > 0.01f) {
        const float3 way = (l.at - l.from) / far;
        float3 normal;
        const float free = walls(l.from, way, far + 0.08f, normal);
        if (free > 0.001f && free < far + 0.08f) l.at = l.from + way * max(free - 0.08f, 0.f);
    }
    struct Met {
        float3 at, into;
        float far = -1;  // Less than 0 for nothing in the way.
    };
    Met met[GE_REACH_SIDE][GE_REACH_SIDE];
    for (int y = 0; y < GE_REACH_SIDE; ++y)
        for (int x = 0; x < GE_REACH_SIDE; ++x) {
            const float3 way = reach_direction({float(x), float(y)});
            float3 normal;
            const float far = walls(l.at, way, l.reach + 0.5f, normal);
            if (far > l.reach) continue;
            met[y][x] = {way * far, dot(normal, way) < -0.01f ? normal * -1.f : way, far};
        }
    for (int y = 0; y < GE_REACH_SIDE; ++y)
        for (int x = 0; x < GE_REACH_SIDE; ++x) {
            const Met& m = met[y][x];
            if (m.far < 0) continue;
            // A surface goes on past its edges here. Where it would cut off something nearer that the ray beside it
            // met, it is tilted just enough to miss that.
            float3 into = m.into;
            for (int v = max(y - 1, 0); v <= min(y + 1, GE_REACH_SIDE - 1); ++v)
                for (int u = max(x - 1, 0); u <= min(x + 1, GE_REACH_SIDE - 1); ++u) {
                    const float3 beside = met[v][u].at - m.at;
                    const float behind = dot(beside, into);
                    if (met[v][u].far >= 0 && met[v][u].far < m.far && behind > 0.02f) into = normalize(into - beside * (behind / dot(beside, beside)));
                }
            l.flash.reach[y * GE_REACH_SIDE + x] = pack_half4(float4(into, dot(m.at, into)));
        }
}

// The same rays tell where a cloud has to stop.
void Effects::begin(const SmokeBurst& b, const Walls& walls) {
    if (!walls) return smoke_.burst(b, [&](float3 at) { return at.y < b.middle.y - b.half.y; });
    Light l;
    l.at = l.from = b.middle;
    l.reach = max(length(b.half) + b.room * 1.8f, 2.f);
    find_walls(l, walls);
    std::array<float4, size_t(GE_REACH_SIDE * GE_REACH_SIDE)> met;
    for (size_t i = 0; i < met.size(); ++i) met[i] = unpack_half4(l.flash.reach[i]);
    smoke_.burst(b, [&](float3 at) {
        const float3 way = at - b.middle;
        if (dot(way, way) < 1e-6f) return false;
        const float2 p = reach_place(way);
        const int x = min(int(p.x), GE_REACH_SIDE - 2), y = min(int(p.y), GE_REACH_SIDE - 2);
        const float u = p.x - float(x), v = p.y - float(y);
        const auto behind = [&](int i, int j) {
            const float4& m = met[size_t((y + j) * GE_REACH_SIDE + x + i)];
            return clamp(dot(way, m.xyz()) - m.w, -0.1f, 0.1f);
        };
        return mix(mix(behind(0, 0), behind(1, 0), u), mix(behind(0, 1), behind(1, 1), u), v) > 0.02f;
    });
}

void Effects::update(Scene& scene, float seconds, const Walls& walls) {
    clock_ = std::fmod(clock_ + seconds, 1000.f);
    // Quick things need small steps, or they would bounce differently at another frame rate.
    const int steps = std::clamp(int(std::ceil(seconds / 0.0085f)), 1, 12);
    const float step = seconds / float(steps);

    size_t kept = 0;
    for (size_t i = 0; i < motes_.size(); ++i) {
        Mote& m = motes_[i];
        m.age += seconds;
        bool gone = m.age >= m.life;
        for (int s = 0; s < steps && !gone; ++s) move(m, step);
        if (!gone && m.kind == GE_SPRITE_DROP && m.at.y < m.floor) {
            gone = true;
            if (m.lands == Mote::kInASpot) {
                spill(float3(m.at.x, m.floor, m.at.z), m.to * 2.6f, m.colour, 1.6f);
            } else if (m.lands == Mote::kInARing) {
                Mote ring;
                ring.kind = GE_SPRITE_RIPPLE;
                ring.at = float3(m.at.x, m.floor + 0.008f, m.at.z);
                ring.colour = mix(m.colour, float3(1.f), 0.3f);
                ring.opacity = 0.7f;
                ring.from = m.to;
                ring.to = m.to * 5;
                ring.grown = 0.9f;
                ring.life = 0.32f;
                ring.wears_from = 0.05f;
                born_.push_back(ring);
            }
        }
        if (!gone) motes_[kept++] = m;
    }
    motes_.resize(kept);

    for (const Mote& m : born_) add(m);
    born_.clear();

    for (const SmokeBurst& b : bursts_) begin(b, walls);
    bursts_.clear();

    // --- What the renderer gets.
    scene.clouds = smoke_.update(seconds, sun_direction(scene.daylight.look().sun_elevation, scene.sun_heading));
    scene.sprites.clear();
    for (const Mote& m : motes_) {
        if (m.age < 0) continue;  // Not to be seen yet.
        const float t = saturate(m.age / m.life);
        float half = mix(m.from, m.to, growth(t, m.grown));
        if (m.twinkle > 0) half *= 0.35f + 0.65f * abs(ge::sin((m.age * m.twinkle + m.seed * 7) * kPi));
        if (m.kind == GE_SPRITE_DROP) half *= saturate((1 - t) * 4);  // Drops shrink away, because they cannot fade.
        float3 along = m.along;
        float reach = m.length;
        if (sprite_follows(m.kind) && m.kind != GE_SPRITE_TONGUE) {
            const float speed = length(m.velocity);
            if (speed > 1e-3f) along = m.velocity / speed;
            // Drawn out by their own speed, as if a camera had caught them moving.
            if (reach <= 0) reach = max(half * (m.kind == GE_SPRITE_DROP ? 1.15f : 2.f), speed * (m.kind == GE_SPRITE_DROP ? 0.007f : 0.012f));
            if (m.kind == GE_SPRITE_WISP) reach *= 1 + 1.5f * t;
        }
        const float wear = m.wears_from >= 1 ? 0 : smoothstep(m.wears_from, 1, t);
        scene.sprites.push_back({float4(m.at, half), float4(along, reach), float4(m.colour, m.opacity), float4(m.glow, m.softness), {float(m.kind), wear, m.seed, m.turn}});
    }
    scene.flashes.clear();
    kept = 0;
    for (Light& l : lights_) {
        const float left = 1 - l.age / l.life;
        if (l.age == 0) find_walls(l, walls);
        l.age += seconds;  // After, so that even the shortest is seen for a frame.
        if (left <= 0) continue;
        l.flash.position_radius = float4(l.at, l.reach);
        l.flash.colour = float4(l.colour * (left * left), l.most);
        scene.flashes.push_back(l.flash);
        lights_[kept++] = l;
    }
    lights_.resize(kept);
    // Only the strongest few are drawn.
    std::sort(scene.flashes.begin(), scene.flashes.end(), [](const GpuFlash& a, const GpuFlash& b) { return a.colour.x * a.position_radius.w > b.colour.x * b.position_radius.w; });
    // Those close together, with no wall in between, light the scene as one. That looks the same and costs far less.
    const auto beside = [](const GpuFlash& a, const GpuFlash& b) {
        const float3 way = b.position_radius.xyz() - a.position_radius.xyz();
        const float away = length(way);
        return away < 0.01f || (away < 1.6f && flash_passes(a, way) > 0.5f);
    };
    size_t apart = 0;
    for (size_t i = 0; i < scene.flashes.size(); ++i) {
        const GpuFlash l = scene.flashes[i];
        size_t near = 0;
        while (near < apart && !beside(scene.flashes[near], l)) ++near;
        if (near < apart) {
            GpuFlash& to = scene.flashes[near];
            to.position_radius.w = max(to.position_radius.w, l.position_radius.w);
            to.colour = float4(to.colour.xyz() + l.colour.xyz(), max(to.colour.w, l.colour.w));
        } else if (apart < GE_MAX_FLASHES) {
            scene.flashes[apart++] = l;
        }
    }
    scene.flashes.resize(apart);
}

}  // namespace ge
