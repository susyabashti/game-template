// Everything every game of ours lets the player change. What only one game has goes into `of_game`. Saved as plain text by
// the platform, wherever that platform keeps such things.
#pragma once
#include <map>
#include <string>
#include <string_view>

#include "input/controls.h"

namespace ge {

struct Settings {
    // Graphics
    enum Quality : int { kAutomatic, kBalanced, kHigh, kUltra };
    int quality = kAutomatic;
    int frame_rate = 0;              // 0 follows the display, then 60, 90, 120.
    int upscaling = 1;               // Off, quality, speed.
    bool frames_between = false;
    bool hdr = true;
    float field_of_view = 95;        // Degrees from left to right, 80 to 110.
    bool motion_blur = false;
    float camera_shake = 0.6f;
    // Controls
    Bindings bindings = standard_bindings();
    ControlTuning tuning;
    float vibration = 0.7f;
    // Sound
    float volume = 0.8f, effects = 0.9f, music = 0.45f;
    int speakers = 0;                // Headphones, speakers.
    bool spatial = true;
    // Accessibility
    int text_size = 0;               // Standard, large, largest.
    bool soften_flashes = false, reduce_motion = false, solid_panels = false;
    bool read_aloud = false;

    // What only this game keeps, such as the best time of each map. By name; names have no spaces.
    std::map<std::string, std::string> of_game;

    float text_scale() const { return text_size == 0 ? 1.f : text_size == 1 ? 1.12f : 1.25f; }
};

std::string to_text(const Settings& s);
// Reads what to_text wrote. Lines it does not know are skipped, and numbers are kept within limits.
void read_text(std::string_view text, Settings& s);

}  // namespace ge
