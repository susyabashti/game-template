// Everything that can be heard. What a sound is called and how loud it is stands in content/audio/sounds.json, which
// art/audio/build.py writes.
#pragma once
#include <memory>
#include <string>

#include "audio/mixer.h"
#include "audio/music.h"
#include "audio/sound_bank.h"
#include "audio/voices.h"
#include "play/session.h"
#include "scene/map_file.h"
#include "ui/ui.h"

namespace yard {

class Sounds {
public:
    Sounds();
    bool open(const std::string& content, std::string& error) { return bank_.open(content + "/audio", error); }

    // Once a frame, one of the first two, and then what the player did in the menus.
    void menus(const Settings& settings, float seconds);
    void play(const Settings& settings, const Session& session, const std::vector<Event>& events, const MapFile& map, const CameraPose& camera, float seconds);
    void cue(Cue cue);

    bool reading = false;                        // A voice reads the menus aloud, so the music makes room.
    void render(float* out, int frames) { mixer_->render(out, frames); }  // From the system's own sound thread.
    SoundBank& bank() { return bank_; }

private:
    void set_levels(const Settings& settings, float seconds);
    void steps(const Solids& solids, int who, const Player& p, bool own, float seconds);

    SoundBank bank_;
    std::unique_ptr<Mixer> mixer_;
    Voices voices_;
    Music music_;
    float walked_[kMostPlayers] = {};            // Metres since the last footstep.
    float quiet_ = 1, since_tick_ = 1;
};

}  // namespace yard
