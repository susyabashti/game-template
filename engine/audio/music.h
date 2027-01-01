// Which music plays, and how one piece leads into the next. Pieces are named as in content/audio/sounds.json.
#pragma once
#include <string>
#include <string_view>

#include "audio/mixer.h"
#include "audio/sound_bank.h"

namespace ge {

class Music {
public:
    Music(Mixer& mixer, const SoundBank& bank) : mixer_(mixer), bank_(bank) {}

    // Call every frame with the piece that belongs to this moment, or nothing for silence. A new one begins while the old one
    // fades away over `fade` seconds. `age` is how long this moment has lasted: a piece made to end with its moment, such as
    // a countdown, then starts in its middle for a player who comes in late. 0 for the others.
    void update(std::string_view piece, float fade = 0.6f, float age = 0);
    // Lays a second piece over the first for a while, such as drums while somebody is chased. It comes in on the beat: both
    // pieces need the same number of beats a minute. Call again to make it last.
    void over(std::string_view piece, float seconds = 7, float beats_a_minute = 120);

    bool is_over() const { return over_.voice != 0; }
    const std::string& piece() const { return piece_; }
    int64_t began() const { return main_.began; }          // On the mixer's clock. For tests.
    int64_t over_began() const { return over_.began; }

private:
    struct Track {
        int sound = -1;
        uint32_t voice = 0;
        int64_t began = 0;    // Where the piece would have started, had it played from its first note.
    };
    // Starts a piece `from` seconds in, at `when` on the mixer's clock.
    Track start(std::string_view id, float from, float fade_in, int64_t when);
    void fade(Track& track, float seconds);

    Mixer& mixer_;
    const SoundBank& bank_;
    std::string piece_;
    bool waiting_ = false;    // The piece is not loaded yet.
    Track main_, over_;
    int64_t over_until_ = 0;
};

}  // namespace ge
