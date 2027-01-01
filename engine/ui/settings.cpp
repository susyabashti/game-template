#include "ui/settings.h"

#include <cstdio>
#include <cstdlib>
#include <type_traits>

namespace ge {
namespace {

// Calls `use(name, value, low, high)` for every saved value, so reading and writing cannot drift apart.
template <class Use>
void each_value(Settings& s, Use use) {
    use("quality", s.quality, 0, 3);
    use("frame-rate", s.frame_rate, 0, 3);
    use("upscaling", s.upscaling, 0, 2);
    use("frames-between", s.frames_between, 0, 1);
    use("hdr", s.hdr, 0, 1);
    use("field-of-view", s.field_of_view, 80, 110);
    use("motion-blur", s.motion_blur, 0, 1);
    use("camera-shake", s.camera_shake, 0, 1);
    use("mouse-speed", s.tuning.mouse_speed, 1, 10);
    use("stick-speed", s.tuning.stick_speed, 1, 10);
    use("aim-speed", s.tuning.aim_speed, 0.2f, 1.5f);
    use("flip-vertical", s.tuning.flip_vertical, 0, 1);
    use("press-once", s.tuning.press_once, 0, 1);
    use("vibration", s.vibration, 0, 1);
    use("volume", s.volume, 0, 1);
    use("volume-effects", s.effects, 0, 1);
    use("volume-music", s.music, 0, 1);
    use("speakers", s.speakers, 0, 1);
    use("spatial-sound", s.spatial, 0, 1);
    use("text-size", s.text_size, 0, 2);
    use("soften-flashes", s.soften_flashes, 0, 1);
    use("reduce-motion", s.reduce_motion, 0, 1);
    use("solid-panels", s.solid_panels, 0, 1);
    use("read-aloud", s.read_aloud, 0, 1);
}

std::string_view next(std::string_view& text, char until) {
    const size_t end = text.find(until);
    std::string_view part = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    return part;
}

}  // namespace

std::string to_text(const Settings& settings) {
    Settings s = settings;
    std::string out = "# Settings\n";
    char line[128];
    each_value(s, [&](const char* name, auto& value, float, float) {
        std::snprintf(line, sizeof line, "%s %g\n", name, double(value));
        out += line;
    });
    const auto& all = actions();
    for (size_t a = 0; a < all.size() && a < s.bindings.size(); ++a) {
        const KeyPair &k = s.bindings[a], &was = all[a].keys;
        if (k.keyboard == was.keyboard && k.second == was.second && k.pad == was.pad) continue;  // Only what the player changed.
        std::snprintf(line, sizeof line, "key %s %d %d %d\n", all[a].id, int(k.keyboard), int(k.second), int(k.pad));
        out += line;
    }
    for (const auto& [name, value] : s.of_game) out += "game " + name + " " + value + "\n";
    return out;
}

void read_text(std::string_view text, Settings& s) {
    const auto& all = actions();
    s.bindings.resize(all.size());
    while (!text.empty()) {
        std::string_view line = next(text, '\n');
        const std::string_view name = next(line, ' ');
        if (name.empty() || name[0] == '#') continue;
        if (name == "key") {
            const std::string_view id = next(line, ' ');
            int keys[3];
            bool good = true;
            for (int& k : keys) k = std::atoi(std::string(next(line, ' ')).c_str()), good = good && k >= 0 && k < int(kKeyCount);
            for (size_t a = 0; a < all.size(); ++a)
                if (good && id == all[a].id && !all[a].fixed) s.bindings[a] = {Key(keys[0]), Key(keys[1]), Key(keys[2])};
        } else if (name == "game") {
            const std::string_view id = next(line, ' ');
            if (!id.empty()) s.of_game[std::string(id)] = line;
        } else {
            const double number = std::atof(std::string(line).c_str());
            each_value(s, [&](const char* known, auto& value, float low, float high) {
                if (name == known) value = std::remove_reference_t<decltype(value)>(clamp(float(number), low, high));
            });
        }
    }
}

}  // namespace ge
