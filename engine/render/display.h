// From light to what a display shows. Used by the shaders and by the tests.
#pragma once
#include "render/shading.h"

GE_SHARED_BEGIN

#define GE_MOST_HEADROOM 4.f  // Times as bright as white. More than that would only dazzle.

struct GpuDisplay {
    float4 how;  // x how many times brighter than white it can go, y how to scale what is kept for later, z 1 if that has to be made larger
};

GE_FN float3 encode_srgb(float3 c) {
    return float3(c.x <= 0.0031308f ? c.x * 12.92f : 1.055f * pow(c.x, 1.f / 2.4f) - 0.055f,
                  c.y <= 0.0031308f ? c.y * 12.92f : 1.055f * pow(c.y, 1.f / 2.4f) - 0.055f,
                  c.z <= 0.0031308f ? c.z * 12.92f : 1.055f * pow(c.z, 1.f / 2.4f) - 0.055f);
}

// How much brighter than usual a display with `headroom` shows this light, after exposure. Only what is far brighter
// than sunlit white gains: the sun, glints, flames and lamps. Everything else looks as on any other display.
GE_FN float highlight_gain(float3 light, float headroom) {
    const float most = max(light.x, max(light.y, light.z));
    return 1.f + (headroom - 1.f) * smoothstep(2.f, 6.f, log2(max(most, 1.f)));
}

// Linear, with white at 1.
GE_FN float3 display_colour(float3 light, float headroom) { return aces_filmic(light) * highlight_gain(light, headroom); }

// The style's last touch on a finished colour: linear, with white at 1. `grade` holds the saturation and the contrast. With
// both at 1 and a white tint nothing changes.
GE_FN float3 graded(float3 c, float4 grade, float3 tint) {
    const float grey = c.x * 0.2126f + c.y * 0.7152f + c.z * 0.0722f;
    c = max(float3(grey) + (c - float3(grey)) * grade.x, float3(0.f)) * tint;
    if (grade.y == 1.f) return c;
    return float3(0.18f * pow(c.x / 0.18f, grade.y), 0.18f * pow(c.y / 0.18f, grade.y), 0.18f * pow(c.z / 0.18f, grade.y));
}

// Light that falls off in flat steps, as in a drawing: how much brighter or darker than usual a surface is that faces the
// light this much, from 0 to 1. The edges between two steps are a little soft, so that they do not flicker.
GE_FN float stepped_light(float facing, float steps) {
    if (steps < 1.f || facing <= 0.f) return 1.f;
    const float at = facing * steps, low = floor(at), part = smoothstep(0.42f, 0.58f, at - low);
    return max(low + part, 0.15f) / steps / max(facing, 0.02f);
}

GE_SHARED_END
