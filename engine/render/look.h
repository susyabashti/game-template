// The look of a game, in numbers. Every platform reads these same values. A game keeps its own in
// content/looks/<name>.json, and the art book shows the same file. docs/architecture/looks.md explains each number.
// Colours are linear light, not sRGB, unless a comment says otherwise.
#pragma once
#include <memory>
#include <string>
#include <string_view>

#include "core/math.h"

namespace ge {

// The three moments a place can be seen in. A game decides what they stand for, such as the parts of a round.
enum class Phase { kMorning, kDay, kEvening };
constexpr int kPhaseCount = 3;

// The sky the player sees, given as the exact colours that should reach the screen.
struct SkyColours {
    float3 top, low, haze;
};

struct Look {
    // The sun. Its heading belongs to the map, so it is not here.
    float3 sun_colour;
    float sun_elevation = 0;     // Degrees above the horizon.
    float sun_softness = 0.022f; // Shadow edge width per metre of distance from the caster.

    // The light a surface gets from all around. Never drawn as a picture.
    float3 fill_zenith, fill_middle, fill_horizon, fill_ground;
    float3 fill_glow;  // Extra light from the part of the sky near the sun.

    // The sky the player sees, given as the exact colours that should reach the screen.
    float3 sky_top, sky_low, sky_haze;

    // An edge light from behind, only on what the game marks with Instance::edge_lit, such as characters.
    float3 rim_colour;

    float lamp_strength = 1;     // Lanterns matter more as the sun drops.

    // Sunlit air.
    float air_density = 0.004f;
    float air_height_falloff = 0.16f;
    float air_forward_scatter = 0.62f;
    float air_distance = 45.f;

    // Finishing.
    float exposure = 0.50f;
    float bloom = 0.055f;
    float occlusion_radius = 0.55f;  // Metres.
    float occlusion_strength = 1.15f;

    // Style. With these as they are, the picture looks like a photograph of small models.
    float saturation = 1, contrast = 1;
    float3 tint = float3(1.f);
    float steps = 0;             // Light falls off in this many flat steps, as in a drawing. 0 for smoothly.
    float outline = 0;           // Lines around things, in pixels on a screen 1080 high. 0 for none.
    float3 outline_colour = float3(0.f);
};

// The looks of one game's three moments.
struct LookBook {
    std::string name;
    Look moments[kPhaseCount];
    const Look& at(Phase p) const { return moments[int(p)]; }
};
std::shared_ptr<const LookBook> standard_looks();
// Whatever the text leaves out stays as in the standard looks. On failure returns null, and `error` says what is wrong.
std::shared_ptr<const LookBook> read_looks(std::string_view text, std::string& error);
std::shared_ptr<const LookBook> load_looks(const std::string& file, std::string& error);

// Moves the light smoothly from one phase to the next, over about four seconds. Holds how much of
// each phase is showing. The three always add up to 1.
class Daylight {
public:
    explicit Daylight(Phase phase = Phase::kDay, std::shared_ptr<const LookBook> looks = standard_looks()) : looks_(std::move(looks)) { set(phase); }
    void use(std::shared_ptr<const LookBook> looks) { looks_ = std::move(looks); }
    const LookBook& looks() const { return *looks_; }
    void set(Phase phase);     // Jumps straight there.
    void change_to(Phase phase) { target_ = phase; }
    void advance(float seconds);
    Phase target() const { return target_; }
    float weight(Phase phase) const { return weight_[int(phase)]; }
    Look look() const;

private:
    std::shared_ptr<const LookBook> looks_;
    Phase target_ = Phase::kDay;
    float weight_[kPhaseCount] = {}, speed_[kPhaseCount] = {};
};

// Towards the sun. `heading` is degrees clockwise from north (-Z), seen from above.
float3 sun_direction(float elevation, float heading);

// The scene light that ends up as `screen` (linear) after exposure and the tone curve.
float3 light_for_screen_colour(float3 screen, float exposure);

// An sRGB hex colour as linear light.
float3 hex(uint32_t rgb);

}  // namespace ge
