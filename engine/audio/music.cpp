#include "audio/music.h"

#include <algorithm>
#include <cmath>

namespace ge {
namespace {

constexpr float kUnder = 0.7f;      // The first piece steps back a little while another lies over it.

}  // namespace

Music::Track Music::start(std::string_view id, float from, float fade_in, int64_t when) {
    Track t;
    t.sound = bank_.find(std::string(id).c_str());
    if (t.sound < 0) return t;
    const Sound& s = bank_.sounds()[size_t(t.sound)];
    Start o;
    o.clip = bank_.clip(t.sound, 0);
    if (!o.clip) return t;
    if (s.loop) from = std::fmod(from, o.clip->seconds());
    else if (from >= o.clip->seconds() - 0.1f) return t;
    o.bus = Bus::kMusic;
    o.gain = s.gain;
    o.from = from;
    o.fade_in = fade_in;
    o.when = uint64_t(std::max<int64_t>(when, 0));
    o.loop = s.loop;
    o.importance = 100;
    t.voice = mixer_.play(o);
    t.began = when - std::llround(double(from) * kSampleRate);
    return t;
}

void Music::fade(Track& track, float seconds) {
    mixer_.stop(track.voice, seconds);
    track = {};
}

void Music::update(std::string_view piece, float seconds, float age) {
    const int64_t now = int64_t(mixer_.clock());
    const bool another = piece != piece_;
    if (another) {
        fade(main_, seconds);
        fade(over_, seconds);
        piece_ = piece;
        waiting_ = !piece_.empty();
    }
    if (waiting_) {
        const int sound = bank_.find(piece_.c_str());
        if (sound >= 0 && bank_.clip(sound, 0)) {
            main_ = start(piece_, age > 0.1f ? age : 0, age > 0.1f ? 0.6f : 0, now);
            waiting_ = !main_.voice;  // While nothing listens, such as before the speakers start, the mixer may have no room. Then it asks again.
        }
    }
    if (over_.voice && now > over_until_) {
        fade(over_, 1.8f);
        if (main_.voice) mixer_.set_gain(main_.voice, bank_.sounds()[size_t(main_.sound)].gain, 1.8f);
    }
}

void Music::over(std::string_view piece, float seconds, float beats_a_minute) {
    if (!main_.voice) return;
    const int64_t now = int64_t(mixer_.clock()), beat = std::llround(kSampleRate * 60.0 / double(beats_a_minute));
    over_until_ = now + int64_t(seconds * kSampleRate);
    if (over_.voice) return;
    // Comes in on the next beat, at the same beat of its first bar.
    const int64_t beats = std::max<int64_t>((now + kSampleRate / 50 - main_.began + beat - 1) / beat, 0);
    over_ = start(piece, float(beats % 4) * 60 / beats_a_minute, 0.5f, main_.began + beats * beat);
    if (over_.voice) mixer_.set_gain(main_.voice, bank_.sounds()[size_t(main_.sound)].gain * kUnder, 0.5f);
}

}  // namespace ge
