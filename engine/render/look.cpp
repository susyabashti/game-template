#include "render/look.h"

#include <cmath>
#include <fstream>
#include <iterator>

#include "core/json.h"
#include "render/shading.h"

namespace ge {
namespace {

// The files use the numbers of the art book, which draws with three.js. Its tone curve divides by 0.6 first, and its
// exposure is 1.0 where ours is 0.5, so its light values are this much larger here.
constexpr float kFromArtBook = 1.f / (0.6f * 0.5f);
constexpr float kArtBookFill = 0.85f;  // The art book's strength for light from all around.

// The art book writes its fill colours as screen values raised to 2.2.
float3 gamma(float r, float g, float b) { return {pow(r, 2.2f), pow(g, 2.2f), pow(b, 2.2f)}; }

// A moment as the files write it.
struct TimeOfDay {
    float3 sun, haze, sky_top, sky_low, rim;
    float elevation, intensity, sky, lamps, rim_strength;
    float3 zenith, middle, horizon, low_horizon, ground;  // The light from all around, as screen values.
};

float channel(uint32_t v) {
    float c = float(v & 255) / 255.f;
    return c <= 0.04045f ? c / 12.92f : pow((c + 0.055f) / 1.055f, 2.4f);
}

}  // namespace

float3 hex(uint32_t rgb) { return {channel(rgb >> 16), channel(rgb >> 8), channel(rgb)}; }

namespace {

TimeOfDay standard(Phase phase) {
    TimeOfDay t;
    const int i = int(phase);
    static constexpr uint32_t suns[] = {0xFFE8D5, 0xFFE0C5, 0xFFD5AD}, hazes[] = {0xDCCDB4, 0xDCC4A0, 0xD8A878};
    static constexpr float elevations[] = {42, 34, 18}, powers[] = {3.0f, 3.4f, 4.0f}, skies[] = {1.00f, 0.90f, 0.75f}, lamps[] = {0.5f, 1.0f, 2.6f};
    t.sun = hex(suns[i]), t.haze = hex(hazes[i]), t.sky_top = hex(0x4A6FA5), t.sky_low = hex(0x6E7FA8), t.rim = hex(0xFFD9A0);
    t.elevation = elevations[i], t.intensity = powers[i], t.sky = skies[i], t.lamps = lamps[i], t.rim_strength = 1.6f;
    t.zenith = {0.43f, 0.53f, 0.74f}, t.middle = {0.62f, 0.70f, 0.84f}, t.horizon = {0.96f, 0.86f, 0.72f}, t.low_horizon = {1.f, 0.74f, 0.48f}, t.ground = {0.75f, 0.60f, 0.45f};
    return t;
}

// Turns a moment into what the renderer needs. `look` already has its air, its finish and its style.
void work_out(const TimeOfDay& t, Look& look) {
    look.sun_colour = t.sun * (t.intensity * kFromArtBook);
    look.sun_elevation = t.elevation;
    const auto fill_of = [](float3 c) { return gamma(c.x, c.y, c.z); };
    const float fill = t.sky * kArtBookFill * kFromArtBook;
    const float low = saturate(1 - (t.elevation - 18) / 24);  // A lower sun turns the horizon more orange.
    look.fill_zenith = fill_of(t.zenith) * (1.55f * fill);
    look.fill_middle = fill_of(t.middle) * (1.5f * fill);
    look.fill_horizon = mix(fill_of(t.horizon), fill_of(t.low_horizon), low) * (1.7f * fill);
    look.fill_ground = fill_of(t.ground) * (0.62f * fill);
    look.fill_glow = t.sun * fill;
    look.sky_top = t.sky_top;
    look.sky_low = t.sky_low;
    look.sky_haze = aces_filmic(t.haze * (1.05f * kFromArtBook * look.exposure));  // As the art book's backdrop appears.
    look.rim_colour = t.rim * (t.rim_strength * kFromArtBook);
    look.lamp_strength = t.lamps;
}

// Reads one value after another and remembers the first that is wrong.
struct LookReader {
    std::string& error;
    bool number(const Json& j, const char* name, float lowest, float highest, float& out) {
        const Json& v = j[name];
        if (!v) return true;
        const float n = v.as_float(NAN);
        if (!(n >= lowest && n <= highest)) return wrong(name, "has to be a number from " + std::to_string(int(lowest)) + " to " + std::to_string(int(highest)));
        out = n;
        return true;
    }
    // As on the design pages, such as "#ffb45e". `as_seen` keeps the screen value.
    bool colour(const Json& j, const char* name, float3& out, bool as_seen = false) {
        const Json& v = j[name];
        if (!v) return true;
        uint32_t n = 0;
        if (v.text.size() != 7 || v.text[0] != '#') return wrong(name, "has to look like #ffb45e");
        for (size_t i = 1; i < 7; ++i) {
            const char c = v.text[i];
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return wrong(name, "has to look like #ffb45e");
            n = n * 16 + uint32_t(digit);
        }
        out = as_seen ? float3(float(n >> 16 & 255), float(n >> 8 & 255), float(n & 255)) / 255.f : hex(n);
        return true;
    }
    bool wrong(const std::string& name, const std::string& why) {
        if (error.empty()) error = name + " " + why;
        return false;
    }
    bool moment(const Json& j, TimeOfDay& t) {
        return colour(j, "sun", t.sun) && colour(j, "haze", t.haze) && colour(j, "skyTop", t.sky_top) && colour(j, "skyLow", t.sky_low) && colour(j, "edgeLight", t.rim) &&
               colour(j, "fromAbove", t.zenith, true) && colour(j, "fromAround", t.middle, true) && colour(j, "fromHorizon", t.horizon, true) && colour(j, "fromGround", t.ground, true) &&
               (!j["fromHorizon"] || (t.low_horizon = t.horizon, true)) && number(j, "sunHeight", 5, 85, t.elevation) && number(j, "sunPower", 0, 20, t.intensity) &&
               number(j, "skyPower", 0, 5, t.sky) && number(j, "lamps", 0, 20, t.lamps) && number(j, "edgePower", 0, 10, t.rim_strength);
    }
    bool rest(const Json& j, Look& l) {
        return number(j, "shadowSoftness", 0, 1, l.sun_softness) && number(j, "airDensity", 0, 1, l.air_density) && number(j, "airFalloff", 0, 5, l.air_height_falloff) &&
               number(j, "airGlow", 0, 0.95f, l.air_forward_scatter) && number(j, "airDistance", 5, 200, l.air_distance) && number(j, "exposure", 0.01f, 5, l.exposure) &&
               number(j, "bloom", 0, 1, l.bloom) && number(j, "cornerShadow", 0, 4, l.occlusion_strength) && number(j, "cornerReach", 0.05f, 5, l.occlusion_radius) &&
               number(j, "saturation", 0, 3, l.saturation) && number(j, "contrast", 0.5f, 2, l.contrast) && colour(j, "tint", l.tint) && number(j, "lightSteps", 0, 8, l.steps) &&
               number(j, "outline", 0, 8, l.outline) && colour(j, "outlineColor", l.outline_colour);
    }
};

}  // namespace

std::shared_ptr<const LookBook> standard_looks() {
    static const auto looks = [] {
        auto all = std::make_shared<LookBook>();
        all->name = "Standard";
        for (int i = 0; i < kPhaseCount; ++i) work_out(standard(Phase(i)), all->moments[i]);
        return std::shared_ptr<const LookBook>(all);
    }();
    return looks;
}

std::shared_ptr<const LookBook> read_looks(std::string_view text, std::string& error) {
    error.clear();
    Json j;
    if (!Json::parse(text, j, error)) return nullptr;
    auto all = std::make_shared<LookBook>();
    all->name = j["name"].text;
    LookReader reader{error};
    static const char* const names[kPhaseCount] = {"morning", "day", "evening"};
    for (int i = 0; i < kPhaseCount; ++i) {
        TimeOfDay t = standard(Phase(i));
        // First what all three share, then what only this one has.
        if (!reader.moment(j["always"], t) || !reader.rest(j["always"], all->moments[i]) || !reader.moment(j[names[i]], t) || !reader.rest(j[names[i]], all->moments[i])) return nullptr;
        work_out(t, all->moments[i]);
    }
    return all;
}

std::shared_ptr<const LookBook> load_looks(const std::string& file, std::string& error) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return error = "Could not open " + file, nullptr;
    const std::string text((std::istreambuf_iterator<char>(in)), {});
    auto looks = read_looks(text, error);
    if (!looks) error = file + ": " + error;
    return looks;
}

void Daylight::set(Phase phase) {
    target_ = phase;
    for (int i = 0; i < kPhaseCount; ++i) {
        weight_[i] = i == int(phase) ? 1.f : 0.f;
        speed_[i] = 0;
    }
}

// A spring with no bounce. It gives the same result at any frame rate, and the light can change
// direction part way without a jump.
void Daylight::advance(float seconds) {
    const float stiffness = 1.7f, kept = exp(-stiffness * seconds);
    bool settled = true;
    for (int i = 0; i < kPhaseCount; ++i) {
        const float goal = i == int(target_) ? 1.f : 0.f, away = weight_[i] - goal;
        const float push = (speed_[i] + stiffness * away) * seconds;
        weight_[i] = goal + (away + push) * kept;
        speed_[i] = (speed_[i] - stiffness * push) * kept;
        settled = settled && abs(weight_[i] - goal) < 5e-4f && abs(speed_[i]) < 5e-4f;
    }
    if (settled) set(target_);
}

Look Daylight::look() const {
    Look out = looks_->at(target_);
    if (weight(target_) == 1) return out;
    const Look* const all = looks_->moments;
    auto blend = [&](auto Look::*part) {
        auto sum = all[0].*part * weight_[0];
        for (int i = 1; i < kPhaseCount; ++i) sum = sum + all[i].*part * weight_[i];
        out.*part = sum;
    };
    for (auto part : {&Look::sun_colour, &Look::fill_zenith, &Look::fill_middle, &Look::fill_horizon, &Look::fill_ground,
                      &Look::fill_glow, &Look::sky_top, &Look::sky_low, &Look::sky_haze, &Look::rim_colour, &Look::tint, &Look::outline_colour})
        blend(part);
    for (auto part : {&Look::sun_elevation, &Look::lamp_strength, &Look::sun_softness, &Look::air_density, &Look::air_height_falloff, &Look::air_forward_scatter, &Look::air_distance,
                      &Look::exposure, &Look::bloom, &Look::occlusion_radius, &Look::occlusion_strength, &Look::saturation, &Look::contrast, &Look::outline})
        blend(part);
    return out;
}

float3 sun_direction(float elevation, float heading) {
    float e = radians(elevation), h = radians(heading);
    return normalize({sin(h) * cos(e), sin(e), -cos(h) * cos(e)});
}

float3 light_for_screen_colour(float3 screen, float exposure) {
    // Undo aces_filmic one step at a time: the last matrix, the curve, then the first matrix.
    float4x4 out;
    out.c[0] = {1.60475f, -0.10208f, -0.00327f, 0};
    out.c[1] = {-0.53108f, 1.10813f, -0.07276f, 0};
    out.c[2] = {-0.07367f, -0.00605f, 1.07602f, 0};
    float4x4 in;
    in.c[0] = {0.59719f, 0.07600f, 0.02840f, 0};
    in.c[1] = {0.35458f, 0.90834f, 0.13383f, 0};
    in.c[2] = {0.04823f, 0.01566f, 0.83777f, 0};
    float3 y = (inverse(out) * float4(screen, 0)).xyz();
    auto undo = [](float v) {
        v = clamp(v, 0.f, 0.98f);
        float a = 1 - 0.983729f * v, b = 0.0245786f - 0.4329510f * v, c = -0.000090537f - 0.238081f * v;
        return (-b + sqrt(b * b - 4 * a * c)) / (2 * a);
    };
    float3 light = (inverse(in) * float4(undo(y.x), undo(y.y), undo(y.z), 0)).xyz();
    return max(light, float3(0.f)) / exposure;
}

}  // namespace ge
