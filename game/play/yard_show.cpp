#include "play/yard_show.h"

#include <cmath>

#include "scene/map_scene.h"
#include "scene/mesh_builder.h"
#include "scene/puppet.h"

namespace yard {
namespace {

const float3 kFlame = {1.0f, 0.48f, 0.15f};
constexpr float kLampReach = 7, kLampPower = 5;
constexpr uint32_t kCoats[kMostPlayers] = {0xC8553D, 0x3E7CB1, 0x5B8E4B, 0xB79336};

uint32_t add_material(Scene& scene, float3 colour, float roughness, float3 glow = {}) {
    GpuMaterial m = {};
    m.base_metallic = float4(colour, 0);
    m.rough_coat = {roughness, 0, 0, 0};
    m.emissive_alpha = float4(glow, 1);
    scene.materials.push_back(m);
    return uint32_t(scene.materials.size() - 1);
}

}  // namespace

Phase phase_of(float left) { return left > 0.72f ? Phase::kMorning : left > 0.34f ? Phase::kDay : Phase::kEvening; }

std::unique_ptr<YardShow> YardShow::create(const std::string& content, const MapFile& map, Scene& scene, std::string& error) {
    if (!load_map_scene(content, map, scene, error)) return nullptr;
    auto show = std::make_unique<YardShow>();
    for (const Spot& s : map.rules.spots)
        if (s.tag == "lamp") show->lamps_.push_back(s.at);
    show->glow_.resize(show->lamps_.size());
    show->first_lamp_ = scene.lights.size();
    if (show->first_lamp_ + show->lamps_.size() > GE_MAX_LIGHTS) return error = "The map has too many lamps", nullptr;
    scene.lit.assign(scene.lights.size(), 1.f);
    for (const float3& at : show->lamps_) {
        scene.lights.push_back({float4(at, kLampReach), float4(kFlame * kLampPower, 1)});
        scene.lit.push_back(0);                  // So the bounced light is that of a yard without lamps.
    }

    // The other players are simple shapes. For real characters, load a model and use add_puppet() and ClipPlayer.
    MeshBuilder build(scene, 1);
    const uint32_t coat = build.turned({{0, 0.02f, 0}, {0.27f, 0.02f, 0.05f}, {0.22f, 0.7f, 0.2f}, {0.24f, 1.28f, 0.16f}, {0.09f, 1.44f, 0.06f}, {0, 1.45f, 0}});
    const uint32_t head = build.sphere(0.15f, 28);
    const uint32_t hat = build.turned({{0, 0, 0}, {0.26f, 0, 0.02f}, {0.25f, 0.03f, 0.015f}, {0.14f, 0.05f, 0.03f}, {0.05f, 0.34f, 0.05f}, {0, 0.36f, 0}});
    const uint32_t skin = add_material(scene, hex(0xC98F6B), 0.55f);
    for (int i = 0; i < kMostPlayers; ++i) {
        const uint32_t cloth = add_material(scene, hex(kCoats[i]), 0.85f);
        show->figure_[i] = {{coat, cloth, translation({0, 0, 0})}, {head, skin, translation({0, 1.56f, 0})}, {hat, cloth, translation({0, 1.64f, 0})}};
    }
    show->ember_ = {build.sphere(0.055f, 16), add_material(scene, {0.9f, 0.5f, 0.2f}, 0.6f, kFlame * 18.f), {}};
    show->figures_ = Slots(scene, 3 * (kMostPlayers - 1), PuppetKind::kFigure, true);
    show->embers_ = Slots(scene, int(show->lamps_.size()), PuppetKind::kObject, false);
    return show;
}

void YardShow::flames(Scene& scene, const std::vector<Lamp>& lamps, float seconds, const Settings& settings) {
    clock_ += seconds;
    for (size_t i = 0; i < lamps_.size(); ++i) {
        const bool burns = i < lamps.size() && lamps[i].burns;
        const float wanted = burns ? 1 : i < lamps.size() ? 0.12f * lamps[i].progress : 0;
        glow_[i] += (wanted - glow_[i]) * (1 - exp(-seconds * (wanted > glow_[i] ? 9.f : 5.f)));
        scene.lit[first_lamp_ + i] = glow_[i];
        if (burns) effects_.flame(lamps_[i] - float3(0, 0.03f, 0), 0.085f, kFlame, seconds);
        else if (i < lamps.size() && lamps[i].progress > 0 && std::fmod(clock_, 0.08f) < seconds) effects_.sparkle(lamps_[i], float3(0.03f), {1, 0.75f, 0.4f}, 2, 0.02f, 0.6f, 0.25f);
        if (glow_[i] > 0.05f) embers_.add(scene, {ember_}, translation(lamps_[i]) * scaling(0.4f + 0.6f * glow_[i]));
    }
    embers_.finish(scene);
    (void)settings;
}

void YardShow::people(Scene& scene, const Session& session, float seconds) {
    step_ += seconds;
    for (int i = 0; i < kMostPlayers; ++i) {
        if (i == session.client().you()) continue;
        const Player p = session.client().other(i);
        if (!p.here) continue;
        const float speed = length(float2(p.motion.velocity.x, p.motion.velocity.z)), bob = 0.035f * min(speed / 4, 1.f) * abs(sin(step_ * 9 + float(i)));
        const float4x4 place = translation(p.motion.position + float3(0, bob, 0)) * rotation({0, 1, 0}, p.yaw) * rotation({1, 0, 0}, -0.02f * speed);
        figures_.add(scene, figure_[i], place);
        scene.pushes.push_back(float4(p.motion.position, 0.4f));
    }
    figures_.finish(scene);
}

void YardShow::menus(Scene& scene, float seconds, const Settings& settings) {
    std::vector<Lamp> lamps;
    for (size_t i = 0; i < lamps_.size(); ++i) lamps.push_back({lamps_[i], float(i) < menu_share_ * float(lamps_.size())});
    scene.pushes.clear();
    flames(scene, lamps, seconds, settings);
    figures_.finish(scene);
    effects_.update(scene, seconds);
    if (fixed_) return;
    // A slow walk of the camera along one side, back and forth.
    const float sway = settings.reduce_motion ? 0 : sin(clock_ * 0.09f);
    const float3 middle = (scene.bounds.lo + scene.bounds.hi) * 0.5f;
    camera_.position = scene.spawn + float3(1.8f * sway, 2.1f, 0);
    const float3 way = normalize(float3(middle.x + 1.5f * sway, scene.spawn.y + 1.5f, middle.z) - camera_.position);
    camera_.yaw = atan2(-way.x, -way.z), camera_.pitch = asin(way.y), camera_.roll = 0;
    camera_.field_of_view = 80;
}

void YardShow::play(Scene& scene, const Session& session, const std::vector<Event>& events, float yaw, float pitch, float seconds, const Settings& settings) {
    const Client& client = session.client();
    for (const Event& e : events) {
        if (e.what == Event::What::kLampLit) {
            effects_.sparkle(e.at, float3(0.08f), {1, 0.72f, 0.35f}, 26, 0.03f, 1.9f, 0.7f);
            effects_.light(e.at, e.at, kFlame, 6, settings.soften_flashes ? 0.5f : 0.3f, settings.soften_flashes ? 0.3f : 1);
        }
        if (e.what == Event::What::kLampOut) effects_.puff(e.at, 0.09f, {0.35f, 0.35f, 0.36f}, 7);
        if (e.what == Event::What::kLanded) {
            effects_.land(e.at, 0.25f, saturate(e.hard / 12), Material::kStone);
            shake_.feel({.drop = min(0.012f * e.hard, 0.1f)});
        }
    }
    scene.pushes.clear();
    flames(scene, client.state().lamps, seconds, settings);
    people(scene, session, seconds);
    effects_.update(scene, seconds, [&](float3 from, float3 way, float far, float3& normal) { return client.solids().light(from, way, far, normal); });
    scene.daylight.change_to(client.state().stage == Stage::kPlaying ? phase_of(client.left() / Rules().day) : Phase::kEvening);
    camera_ = {.position = session.eye(), .yaw = yaw, .pitch = pitch, .field_of_view = settings.field_of_view};
    shake_.update(camera_, seconds, settings.reduce_motion ? 0 : settings.camera_shake);
}

}  // namespace yard
