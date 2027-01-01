#include "input/jolts.h"

namespace ge {
namespace {

constexpr float kTipSwings = 7, kTipCalm = 0.35f;     // Times a second, and how quickly it dies down: 1 swings only once.
constexpr float kDropSwings = 2.4f, kDropCalm = 0.6f;

}  // namespace

void CameraShake::Spring::push(float far, float swings, float calm) {
    const float rest = sqrt(1 - calm * calm);
    speed += far * 2 * kPi * swings * exp(calm / rest * ge::atan2(rest, calm));
}

void CameraShake::Spring::advance(float seconds, float swings, float calm) {
    const float w = 2 * kPi * swings, turns = w * sqrt(1 - calm * calm), fades = exp(-calm * w * seconds);
    const float c = cos(turns * seconds), s = sin(turns * seconds), pull = (speed + calm * w * at) / turns;
    const float next = fades * (at * c + pull * s);
    speed = fades * ((pull * turns) * c - at * turns * s) - calm * w * next;
    at = next;
}

void CameraShake::feel(const Jolt& jolt) {
    tip_.push(jolt.tip, kTipSwings, kTipCalm);
    drop_.push(jolt.drop, kDropSwings, kDropCalm);
}

void CameraShake::update(CameraPose& camera, float seconds, float strength) {
    tip_.advance(seconds, kTipSwings, kTipCalm);
    drop_.advance(seconds, kDropSwings, kDropCalm);
    // Many hits at once don't turn the picture over.
    camera.roll += radians(clamp(tip_.at, -5, 5)) * strength;
    camera.position.y -= clamp(drop_.at, -0.02f, 0.12f) * strength;
}

void Rumble::feel(const Jolt& jolt) {
    if (jolt.lasts > 0) running_.push_back({jolt});
}

Motors Rumble::update(float seconds, float strength) {
    // Together they get closer to the strongest there is, but never beyond.
    Motors calm{1, 1};
    for (Running& r : running_) {
        const float now = min(1.f, 1.6f * (1 - r.age / r.jolt.lasts)) * strength;
        calm.heavy *= 1 - saturate(r.jolt.heavy * now);
        calm.light *= 1 - saturate(r.jolt.light * now);
        r.age += seconds;
    }
    std::erase_if(running_, [](const Running& r) { return r.age >= r.jolt.lasts; });
    return {1 - calm.heavy, 1 - calm.light};
}

}  // namespace ge
