// Colours, sizes and timings of the interface. The colours here are only where a game starts from: its own are in
// content/ui/theme.json. Points on a 1440 x 900 reference screen, and seconds.
#pragma once
#include <cstdint>
#include <string>

#include "core/math.h"

namespace ge {

// A colour as it looks in the finished picture, with an opacity.
struct Colour {
    float r = 0, g = 0, b = 0, a = 1;
    constexpr Colour with(float opacity) const { return {r, g, b, a * opacity}; }
    uint32_t packed() const {
        auto byte = [](float v) { return uint32_t(clamp(v, 0, 1) * 255.f + 0.5f); };
        return byte(r) | byte(g) << 8 | byte(b) << 16 | byte(a) << 24;
    }
};
constexpr Colour rgb(uint32_t hex) { return {float(hex >> 16 & 0xFF) / 255.f, float(hex >> 8 & 0xFF) / 255.f, float(hex & 0xFF) / 255.f, 1}; }
inline Colour mix(Colour a, Colour b, float t) { return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t), mix(a.a, b.a, t)}; }

namespace theme {

constexpr float kWidth = 1440, kHeight = 900, kMargin = 32;

// Text and panels.
inline Colour kInk = rgb(0x2b1d16), kPaper = rgb(0xfff4de), kWell = rgb(0xf4e3c1), kLine = rgb(0xe2cda4), kMute = rgb(0x7a5f4b);
// The colour of the main button, of whatever is chosen or switched on, and of danger. The deep ones are for large areas behind light text.
inline Colour kSun = rgb(0xffc23c), kFocus = rgb(0x22a699), kFocusDeep = rgb(0x0d5a54), kQuiet = rgb(0x7fe6da), kDanger = rgb(0xe4502b), kDangerDeep = rgb(0x8f2a12);
inline Colour kTrack = rgb(0xd9c5a0);
inline Colour kChoice = rgb(0xead5ab);             // Behind a row of choices, and empty bars on paper.
constexpr Colour kWhite = {1, 1, 1, 1}, kNone = {0, 0, 0, 0};
inline Colour kGloss = {1, 1, 1, 0.55f}, kWarmShade = {120 / 255.f, 60 / 255.f, 0, 0.18f};
inline Colour kSunHover = rgb(0xffd061), kPaperHover = rgb(0xfffaf0), kSunPressed = rgb(0xf3b02a), kPaperPressed = rgb(0xf4e3c1);
inline Colour kOffFill = rgb(0xe6d8bd), kOffLabel = rgb(0x756353), kOffLine = rgb(0xa8957d);
inline Colour kPadKey = rgb(0x4a3a30);

// Seconds.
constexpr float kPressDown = 0.09f, kPressUp = 0.22f, kPanelIn = 0.28f, kPanelOut = 0.14f;
constexpr float kSpringOvershoot = 0.1f;

// Reads colours such as {"ink": "#2b1d16"}. What the file leaves out stays as it is here. Call before the first frame.
bool load(const std::string& file, std::string& error);

}  // namespace theme
}  // namespace ge
