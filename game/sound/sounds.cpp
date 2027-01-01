#include "sound/sounds.h"

#include "audio/hearing.h"
#include "audio/room.h"

namespace yard {
namespace {

std::string_view sound_of(Cue cue) {
    switch (cue) {
        case Cue::kNone: break;
        case Cue::kHover: return "interface/hover";
        case Cue::kMessage: return "interface/message";
        case Cue::kSlide: return "interface/slide";
        case Cue::kPress: return "interface/press";
        case Cue::kTab: return "interface/tab";
        case Cue::kOff: return "interface/off";
        case Cue::kOn: return "interface/on";
        case Cue::kOpen: return "interface/open";
        case Cue::kClose: return "interface/close";
        case Cue::kBack: return "interface/back";
    }
    return {};
}

std::string_view ground_sound(Material m) {
    switch (m) {
        case Material::kWood: return "wood";
        case Material::kMetal: return "metal";
        case Material::kFabric: case Material::kRubber: case Material::kFlesh: case Material::kSnow: return "soft";
        case Material::kWater: return "water";
        default: return "stone";
    }
}

Ears ears_of(const Settings& s, float3 at, float yaw, float pitch) { return {at, yaw, pitch, s.spatial, s.speakers == 1}; }

}  // namespace

Sounds::Sounds() : mixer_(std::make_unique<Mixer>()), voices_(*mixer_, bank_), music_(*mixer_, bank_) {}

void Sounds::set_levels(const Settings& s, float seconds) {
    static const Settings usual;
    // Down fast, up slowly, or the music would rise between any two lines.
    quiet_ += ((reading ? 0.35f : 1.f) - quiet_) * (1 - exp(-seconds * (reading ? 10.f : 1.5f)));
    const float all = loudness(s.volume, usual.volume), effects = all * loudness(s.effects, usual.effects);
    for (const Bus b : {Bus::kSteps, Bus::kActions, Bus::kImpacts, Bus::kWorld, Bus::kPlaces}) mixer_->set_bus(b, effects);
    mixer_->set_bus(Bus::kMusic, all * loudness(s.music, usual.music) * quiet_);
    mixer_->set_bus(Bus::kInterface, all);
}

void Sounds::cue(Cue cue) {
    if (cue == Cue::kHover || cue == Cue::kSlide) {  // A slider pulled quickly purrs instead of buzzing.
        if (since_tick_ < 0.045f) return;
        since_tick_ = 0;
    }
    if (const std::string_view id = sound_of(cue); !id.empty()) voices_.play(id);
}

void Sounds::menus(const Settings& settings, float seconds) {
    since_tick_ += seconds;
    set_levels(settings, seconds);
    voices_.listen(ears_of(settings, {}, 0, 0), nullptr, seconds);
    music_.update("music/menu");
}

void Sounds::steps(const Solids& solids, int who, const Player& p, bool own, float seconds) {
    const float speed = length(float2(p.motion.velocity.x, p.motion.velocity.z));
    float& walked = walked_[who];
    if (!p.motion.grounded || speed < 0.5f) return void(walked = min(walked, 0.9f));
    walked += speed * seconds;
    if (walked < (speed > 5.5f ? 1.5f : 1.15f)) return;
    walked = 0;
    const std::string id = "steps/" + std::string(ground_sound(ground_under(solids, p.motion.position)));
    const How how{.db = speed > 5.5f ? 2.f : 0.f};
    if (own) voices_.play(id, how);
    else voices_.play_at(id, p.motion.position, how);
}

void Sounds::play(const Settings& settings, const Session& session, const std::vector<Event>& events, const MapFile& map, const CameraPose& camera, float seconds) {
    since_tick_ += seconds;
    set_levels(settings, seconds);
    const Client& client = session.client();
    const Solids& solids = client.solids();
    voices_.listen(ears_of(settings, camera.position, camera.yaw, camera.pitch), &solids, seconds);
    std::string_view place = "yard";
    for (const MapZone& z : map.zones) {
        const float3 p = camera.position;
        if (p.x < z.lo.x || p.y < z.lo.y || p.z < z.lo.z || p.x > z.hi.x || p.y > z.hi.y || p.z > z.hi.z) continue;
        place = z.sound;
        break;
    }
    const RoomSound& room = room_sound(place);
    mixer_->set_room(room);
    voices_.go_on(-1, room.bed, {}, true);
    for (const MapSound& s : map.sounds) voices_.keep(s.sound, s.at);
    for (const Lamp& l : client.state().lamps)
        if (l.burns) voices_.keep("places/flame", l.at);

    for (const Event& e : events) {
        switch (e.what) {
            case Event::What::kLampLit: voices_.play_at("lamps/lit", e.at); break;
            case Event::What::kLampOut: voices_.play_at("lamps/out", e.at), voices_.play("places/gust"); break;
            case Event::What::kJumped: voices_.play("steps/jump"); break;
            case Event::What::kLanded: voices_.play("steps/land-" + std::string(ground_sound(ground_under(solids, e.at))), {.db = mix(-8.f, 2.f, saturate(e.hard / 10))}); break;
            case Event::What::kJoined: case Event::What::kLeft: voices_.play("interface/message"); break;
            case Event::What::kStage:
                if (client.state().stage == Stage::kWon) voices_.play("moments/won");
                if (client.state().stage == Stage::kLost) voices_.play("moments/lost");
                break;
        }
    }
    for (int i = 0; i < kMostPlayers; ++i)
        if (i == client.you()) steps(solids, i, client.me(), true, seconds);
        else if (const Player p = client.other(i); p.here) steps(solids, i, p, false, seconds);

    const bool on = client.state().stage == Stage::kPlaying;
    music_.update(on ? "music/yard" : "", 1.5f);
    if (on && client.left() < 20) music_.over("music/hurry", 3, 96);
}

}  // namespace yard
