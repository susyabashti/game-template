// Checks on maths, light and what the camera sees.
#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

#include "check.h"
#include "render/arrange.h"
#include "render/display.h"
#include "render/eye.h"
#include "render/pack.h"
#include "render/ray_tree.h"
#include "render/shading.h"
#include "render/view.h"
#include "scene/greybox.h"
#include "scene/light_card.h"

using namespace ge;

static void maths_is_right() {
    float worst[7] = {};
    const auto off = [&](int which, float got, double right) { worst[which] = max(worst[which], float(std::fabs(double(got) - right) / std::max(std::fabs(right), 0.01))); };
    for (int i = -20000; i <= 20000; ++i) {
        const float v = float(i) * 0.00047f, share = float(i) / 20000;
        off(0, ge::sin(v), std::sin(double(v)));
        off(1, ge::cos(v), std::cos(double(v)));
        if (abs(v) < 1.5f) off(2, ge::tan(v), std::tan(double(v)));
        off(3, ge::exp(v), std::exp(double(v)));
        off(4, ge::asin(share), std::asin(double(share)));
        off(5, ge::acos(share), std::acos(double(share)));
        const float x = float(i % 97) - 48, y = float(i % 89) - 44;
        off(6, ge::atan2(y, x), std::atan2(double(y), double(x)));
    }
    static const char* const names[] = {"sin", "cos", "tan", "exp", "asin", "acos", "atan2"};
    for (int i = 0; i < 7; ++i) CHECK(worst[i] < 1.3e-7f, "%s is off by %g", names[i], double(worst[i]));
    CHECK(ge::exp(-200.f) == 0 && std::isinf(ge::exp(200.f)) && ge::atan2(0.f, 0.f) == 0 && ge::atan2(0.f, -1.f) == kPi && ge::atan2(1.f, 0.f) == kPi / 2, "the edges are wrong");
}

static Surface plain(float roughness, float metallic) {
    Surface s = {};
    s.normal = s.coat_normal = {0, 1, 0};
    s.tangent = {1, 0, 0};
    s.view = normalize({0.4f, 1, 0});
    s.diffuse = float3(1.f - metallic);
    s.f0 = float3(metallic > 0 ? 1.f : 0.04f);
    s.roughness = roughness;
    s.coat_roughness = 0.1f;
    s.sheen_roughness = 0.5f;
    return s;
}

// Adds up the light leaving a surface that is lit equally from every direction. More than went in
// means the material would glow by itself.
static float returned_light(Surface s) {
    double sum = 0;
    const int rings = 400, around = 800;
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < around; ++j) {
            float y = (i + 0.5f) / rings, a = 2 * kPi * (j + 0.5f) / around, r = sqrt(1 - y * y);
            sum += shade_light(s, {r * ge::cos(a), y, r * ge::sin(a)}, float3(1.f), 1).y;
        }
    return float(sum * 2 * kPi / (rings * around));
}

static void materials_do_not_create_light() {
    for (float roughness : {0.2f, 0.4f, 0.6f, 0.9f}) {
        for (float metallic : {0.f, 1.f}) {
            float e = returned_light(plain(roughness, metallic));
            CHECK(e > 0.4f && e < 1.06f, "roughness %.1f metal %.0f returned %.3f", roughness, metallic, e);
        }
        Surface glazed = plain(roughness, 0);
        glazed.coat = 1;
        float e = returned_light(glazed);
        CHECK(e < 1.06f, "glaze over roughness %.1f returned %.3f", roughness, e);
        Surface cloth = plain(roughness, 0);
        cloth.sheen = float3(0.5f);
        e = returned_light(cloth);
        CHECK(e < 1.2f, "cloth over roughness %.1f returned %.3f", roughness, e);
        Surface skin = plain(roughness, 0);
        skin.subsurface = {1.f, 0.32f, 0.18f};
        skin.subsurface_strength = 0.8f;
        e = returned_light(skin);
        CHECK(e < 1.2f, "skin over roughness %.1f returned %.3f", roughness, e);
    }
}

static void tone_curve_is_well_behaved() {
    float last = -1;
    for (float x = 0; x < 60; x += 0.05f) {
        float y = aces_filmic(float3(x)).y;
        CHECK(y >= last - 1e-5f && y >= 0 && y <= 1, "at %.2f got %.4f after %.4f", x, y, last);
        last = y;
    }
}

static void matrices_agree() {
    float4x4 m = translation({1, 2, 3}) * rotation({0.3f, 1, 0.2f}, 0.7f) * scaling(1.4f);
    float4 p = inverse(m) * (m * float4(0.5f, -2, 4, 1));
    CHECK(length(p.xyz() - float3(0.5f, -2, 4)) < 1e-4f, "%f %f %f", p.x, p.y, p.z);
    float4x4 proj = perspective_reverse_z(1, 1.6f, 0.05f);
    float4 near_point = proj * float4(0, 0, -0.05f, 1), far_point = proj * float4(0, 0, -1e6f, 1);
    CHECK(abs(near_point.z / near_point.w - 1) < 1e-4f, "near depth %f", near_point.z / near_point.w);
    CHECK(far_point.z / far_point.w < 1e-4f, "far depth %f", far_point.z / far_point.w);
}

static void scene_is_sound() {
    Scene s = make_greybox(GreyboxLoad::kNormal);
    for (const Mesh& m : s.meshes) {
        size_t wrong = 0, counted = 0;
        for (uint32_t i = 0; i < m.gpu.index_count; i += 3) {
            float3 p[3], n(0.f);
            for (int k = 0; k < 3; ++k) {
                uint32_t index = s.indices[m.gpu.first_index + i + uint32_t(k)];
                CHECK(index < m.gpu.vertex_count, "index %u of %u", index, m.gpu.vertex_count);
                const GpuVertex& v = s.vertices[m.gpu.base_vertex + index];
                p[k] = {v.px, v.py, v.pz};
                n += unpack_direction(v.normal);
            }
            float3 face = cross(p[1] - p[0], p[2] - p[0]);
            if (length(face) < 1e-9f) continue;
            ++counted;
            if (dot(face, n) < 0) ++wrong;
        }
        CHECK(wrong == 0, "%zu of %zu triangles face the wrong way in mesh %zu", wrong, counted, size_t(&m - s.meshes.data()));
    }
    for (const Instance& i : s.instances) CHECK(i.mesh < s.meshes.size() && i.material < s.materials.size(), "bad instance");
    CHECK(s.lights.size() <= GE_MAX_LIGHTS, "%zu lamps", s.lights.size());
    Scene again = make_greybox(GreyboxLoad::kNormal);
    CHECK(again.instances.size() == s.instances.size() && length(again.instances[40].transform.c[3].xyz() - s.instances[40].transform.c[3].xyz()) == 0, "scene differs between runs");
}

// The values of the first approved art book, in the units of the renderer.
static void standard_light_is_the_approved_one() {
    auto near = [](float3 a, float3 b) { return length(a - b) <= 0.02f * length(b); };
    const Look morning = standard_looks()->at(Phase::kMorning), day = standard_looks()->at(Phase::kDay), evening = standard_looks()->at(Phase::kEvening);
    CHECK(near(morning.sun_colour, float3(1.f, 0.807f, 0.665f) * 10.f) && morning.sun_elevation == 42, "morning sun %.2f %.2f %.2f", morning.sun_colour.x, morning.sun_colour.y, morning.sun_colour.z);
    CHECK(near(day.sun_colour, float3(1.f, 0.745f, 0.558f) * 11.33f) && day.sun_elevation == 34, "day sun %.2f %.2f %.2f", day.sun_colour.x, day.sun_colour.y, day.sun_colour.z);
    CHECK(near(evening.sun_colour, float3(1.f, 0.665f, 0.418f) * 13.33f) && evening.sun_elevation == 18, "evening sun %.2f %.2f %.2f", evening.sun_colour.x, evening.sun_colour.y, evening.sun_colour.z);
    CHECK(near(day.fill_zenith, {0.62f, 0.98f, 2.04f}), "day zenith %.2f %.2f %.2f", day.fill_zenith.x, day.fill_zenith.y, day.fill_zenith.z);
    CHECK(near(day.fill_horizon, {4.1f, 2.8f, 1.7f}), "day horizon %.2f %.2f %.2f", day.fill_horizon.x, day.fill_horizon.y, day.fill_horizon.z);
    CHECK(near(day.fill_ground, {0.84f, 0.51f, 0.27f}), "day ground %.2f %.2f %.2f", day.fill_ground.x, day.fill_ground.y, day.fill_ground.z);
}

static void sky_reaches_the_screen_as_specified() {
    for (Phase phase : {Phase::kMorning, Phase::kDay, Phase::kEvening}) {
        const Look look = standard_looks()->at(phase);
        for (float3 wanted : {look.sky_top, look.sky_low, look.sky_haze}) {
            float3 shown = aces_filmic(light_for_screen_colour(wanted, look.exposure) * look.exposure);
            CHECK(length(shown - wanted) < 2e-3f, "wanted %.3f %.3f %.3f, shown %.3f %.3f %.3f", wanted.x, wanted.y, wanted.z, shown.x, shown.y, shown.z);
        }
    }
}

static void daylight_changes_smoothly() {
    Daylight slow(Phase::kMorning), fast(Phase::kMorning);
    auto total = [](const Daylight& d) { return d.weight(Phase::kMorning) + d.weight(Phase::kDay) + d.weight(Phase::kEvening); };
    slow.change_to(Phase::kDay);
    fast.change_to(Phase::kDay);
    for (int i = 0; i < 30; ++i) slow.advance(1 / 30.f);
    for (int i = 0; i < 240; ++i) fast.advance(1 / 240.f);
    CHECK(abs(slow.look().sun_elevation - fast.look().sun_elevation) < 0.01f, "%.3f at 30 fps, %.3f at 240 fps", slow.look().sun_elevation, fast.look().sun_elevation);
    // Change again part way. The sun must not jump.
    float last = fast.look().sun_elevation, biggest = 0;
    fast.change_to(Phase::kEvening);
    for (int i = 0; i < 8 * 240; ++i) {
        fast.advance(1 / 240.f);
        const float now = fast.look().sun_elevation;
        biggest = max(biggest, abs(now - last));
        last = now;
        CHECK(abs(total(fast) - 1) < 1e-3f, "weights add up to %.4f", total(fast));
    }
    CHECK(biggest < 0.08f, "the sun moved %.3f degrees in one frame", biggest);
    CHECK(fast.weight(Phase::kEvening) == 1 && last == 18, "ended at %.3f degrees", last);
}

static void eyes_adjust_to_the_dark() {
    BrightnessMap map{{-1, 0, 2}, 0.5f, 3, 2, 2, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
    CHECK(map.at({-1, 0, 2}) == 0 && map.at({0, 0.5f, 2.5f}) == 11 && abs(map.at({-0.75f, 0.25f, 2.25f}) - 5) < 1e-5f && map.at({9, 9, 9}) == 11,
          "%.3f between points, %.3f beyond the edge", map.at({-0.75f, 0.25f, 2.25f}), map.at({9, 9, 9}));

    // The open air and light shade keep the approved look exactly.
    EyeAdjustment eye;
    CHECK(eye.adjust(1.4f, 1, {}, 0) == 1 && eye.adjust(0.5f, 1, {}, 1) == 1, "the open air changed");
    // Walking into a dark room brightens it bit by bit, the same at any frame rate.
    EyeAdjustment slow = eye, fast = eye;
    float before = 1, largest = 0, half = 0;
    for (int i = 0; i < 480; ++i) {
        const float now = fast.adjust(0.02f, 1, {}, 1 / 240.f);
        largest = max(largest, now / before), before = now;
        if (i < 120) half = now;
    }
    float at_30 = 0;
    for (int i = 0; i < 15; ++i) at_30 = slow.adjust(0.02f, 1, {}, 1 / 30.f);
    CHECK(largest < 1.03f && abs(at_30 / half - 1) < 1e-3f, "one frame made it %.3f times brighter, and half a second %.3f against %.3f times", largest, at_30, half);
    CHECK(before > 4 && before < 6, "a dark room is %.2f times brighter", before);
    // Darker rooms still look darker.
    EyeAdjustment kitchen, cellar;
    CHECK(0.3f * kitchen.adjust(0.3f, 1, {}, 0) > 0.05f * cellar.adjust(0.05f, 1, {}, 0), "a cellar looks brighter than a kitchen");
    // A new life somewhere else, or a cut to another camera, does not start blinded.
    CHECK(fast.adjust(1, 1, {20, 0, 0}, 1 / 240.f) == 1, "a jump took time to adjust");

    // A dim hall brightens at any time of day, also when the whole map is indoors. The village's plaza never does.
    const float plaza[kPhaseCount] = {1.12f, 1.0f, 0.78f}, hall[kPhaseCount] = {0.12f, 0.12f, 0.08f};
    Scene s = make_greybox(GreyboxLoad::kNormal);
    for (int i = 0; i < kPhaseCount; ++i) {
        s.daylight.set(Phase(i));
        const float open = make_frame(s, s.daylight.look(), {}, 1600, 1000, 0, 0, nullptr).open_average.w;
        CHECK(abs(open / plaza[i] - 1) < 0.1f, "phase %d is %.2f bright out of doors", i, open);
        EyeAdjustment outside, inside;
        CHECK(outside.adjust(plaza[i], open, {}, 0) == 1 && inside.adjust(hall[i], open, {}, 0) > 2.5f, "a hall in phase %d is %.2f times brighter", i,
              inside.adjust(hall[i], open, {}, 0));
    }
}

// Rooms show more of their bounced light than they really would, so that nobody has to play in the dark.
static void dim_rooms_are_lifted() {
    for (int i = 0; i < kPhaseCount; ++i) {
        Scene here, there;
        there.reflection_centre = {40, -3, 12};
        const Look look = standard_looks()->at(Phase(i));
        const float open = make_frame(here, look, {}, 1600, 900, 0, 0, nullptr).open_average.w;
        CHECK(open == make_frame(there, look, {}, 1600, 900, 0, 0, nullptr).open_average.w, "the middle of the map changed what counts as out of doors");
        CHECK(room_lift(open, open) == 1 && room_lift(open * 0.5f, open) == 1, "a street was brightened");
        // A darker room never looks brighter than a lighter one.
        for (float a = open, last = open; a > 1e-4f; a *= 0.9f) {
            const float now = a * room_lift(a, open);
            CHECK(now <= last * 1.0001f, "a room with %.4f of light looks brighter than one with more", a);
            last = now;
        }
    }
}

static void only_marked_things_get_the_edge_light() {
    Scene s = make_greybox(GreyboxLoad::kNormal);
    size_t marked = 0;
    for (const Instance& i : s.instances) {
        marked += i.edge_lit;
        CHECK(!i.edge_lit || i.moves, "a still object is marked");
    }
    CHECK(marked == s.instances.size() - s.still_count(), "%zu parts are marked", marked);
    CameraPose pose;
    pose.yaw = 0.7f;
    GpuFrame f = make_frame(s, s.daylight.look(), pose, 1600, 1000, 0, 0, nullptr);
    CHECK(dot(f.rim_direction.xyz(), look_direction(pose)) > 0.7f && abs(length(f.rim_direction.xyz()) - 1) < 1e-4f, "the edge light is not behind it");
}

// Skipping a lamp that does reach a surface would leave a hard edge in its light.
static void lamps_that_reach_a_surface_are_kept() {
    Scene s = make_greybox(GreyboxLoad::kFinalArtBudget);
    size_t missed = 0, kept = 0;
    for (const Instance& i : s.instances) {
        const uint32_t bits = lamps_reaching(s, i);
        const GpuMesh& m = s.meshes[i.mesh].gpu;
        for (uint32_t k = 0; k < m.vertex_count; k += 1 + m.vertex_count / 60) {
            const GpuVertex& v = s.vertices[m.base_vertex + k];
            const float3 p = (i.transform * float4(v.px, v.py, v.pz, 1)).xyz();
            for (size_t l = 0; l < s.lights.size(); ++l) {
                const float4& lamp = s.lights[l].position_radius;
                missed += length(lamp.xyz() - p) < lamp.w * 0.999f && !(bits >> l & 1);
            }
        }
        for (size_t l = 0; l < s.lights.size(); ++l) kept += bits >> l & 1;
    }
    CHECK(missed == 0, "%zu lit points lose a lamp", missed);
    CHECK(kept < s.instances.size() * s.lights.size() / 2, "%zu lamps kept, almost none skipped", kept);
}

static void view_skips_what_it_cannot_see() {
    Scene s = make_greybox(GreyboxLoad::kNormal);
    CameraPose pose;
    pose.position = {0, 1.6f, 0};
    GpuFrame f = make_frame(s, s.daylight.look(), pose, 1600, 1000, 0, 0, nullptr);
    Culler c = Culler::for_camera(f.view_projection);
    CHECK(c.sees({0, 1.6f, -5}, 0.1f), "missed something straight ahead");
    CHECK(!c.sees({0, 1.6f, 5}, 0.1f), "kept something behind the camera");
    CHECK(!c.sees({30, 1.6f, -5}, 0.1f), "kept something far to the side");
    float4 ahead = f.shadow_matrix[0] * float4(0, 1.6f, -2, 1);
    CHECK(abs(ahead.x) < 1 && abs(ahead.y) < 1 && ahead.z > 0 && ahead.z < 1, "near point is outside the first shadow");
}

// Kept shadow maps must cover everything the camera sees, however it moves, without being redrawn often.
static void kept_shadows_cover_the_view() {
    Scene s = make_greybox(GreyboxLoad::kNormal);
    StillShadows keeper;
    CameraPose pose;
    size_t drawn = 0, outside = 0, most = 0;
    const int frames = 1200;
    for (uint32_t i = 0; i < uint32_t(frames); ++i) {
        const float t = float(i) / 120;
        pose.position = {4.5f * t - 20, 1.6f, ge::sin(t) * 3};
        pose.yaw = 0.6f * ge::sin(t * 1.3f);
        if (i > 1000) pose.yaw += float(i - 1000) * 0.05f;  // A fast spin.
        GpuFrame f = make_frame(s, s.daylight.look(), pose, 1600, 1000, t, i, nullptr);
        const uint32_t redraw = keeper.update(f, i);
        const size_t count = size_t(__builtin_popcount(redraw));
        if (i > 0 && i <= 1000) drawn += count, most = std::max(most, count);
        float start = kNearPlane;
        for (int c = 0; c < GE_CASCADES; ++c) {
            const float end = (&f.cascade_far.x)[c];
            for (int k = 0; k < 8; ++k) {
                const float d = k & 4 ? end : start, x = k & 1 ? 1.f : -1.f, y = k & 2 ? 1.f : -1.f;
                const float3 eye(x * d / f.projection.c[0].x, y * d / f.projection.c[1].y, -d);
                const float3 q = (f.shadow_matrix[c] * (inverse(f.view) * float4(eye, 1))).xyz();
                outside += abs(q.x) > 1 || abs(q.y) > 1 || q.z > 1;
            }
            start = end;
        }
    }
    CHECK(outside == 0, "%zu corners of the view have no shadow map", outside);
    CHECK(drawn < 500, "%zu maps redrawn in 1000 frames", drawn);
    // Once around in a second, which is a quick look over the shoulder.
    size_t turning = 0, together = 0;
    for (uint32_t i = 0; i < 240; ++i) {
        pose.yaw += 2 * kPi / 120;
        GpuFrame f = make_frame(s, s.daylight.look(), pose, 1600, 1000, 10, uint32_t(frames) + i, nullptr);
        const size_t count = size_t(__builtin_popcount(keeper.update(f, uint32_t(frames) + i)));
        if (i >= 30) turning += count, together = std::max(together, count);
    }
    CHECK(turning < 300 && together <= 2, "a quick turn redraws %zu maps in 210 frames, up to %zu at once", turning, together);
    printf("Walking and looking around redraws %.2f of 4 still shadow maps a frame, at most %zu at once\n", double(drawn) / 1000, most);
}

// Something at rest has its shadow in the kept maps. When it moves, the old shadow must go within a few frames, and at
// no time may its shadow be missing or be drawn where it is not.
static void things_at_rest_keep_their_shadows() {
    Scene s = make_greybox(GreyboxLoad::kNormal);
    Instance prop = s.instances[0];
    prop.moves = prop.shown = true;
    prop.transform = translation({1, 0, -3});
    const size_t it = s.instances.size();
    s.instances.push_back(prop);
    StillShadows keeper;
    RestingShadows resting;
    CameraPose pose;
    pose.position = {0, 1.6f, 0};
    float3 in_map[GE_CASCADES];  // Where each kept map shows it.
    bool has[GE_CASCADES] = {};
    int redrawn = 0, wrong_for = 0, longest_wrong = 0, missing = 0, twice = 0;
    const auto frame = [&](uint32_t n) {
        resting.watch(s);
        GpuFrame f = make_frame(s, s.daylight.look(), pose, 1600, 1000, float(n) / 120, n, nullptr);
        const uint32_t redraw = keeper.update(f, n, resting.wrong(), resting.missing());
        const float3 at = s.instances[it].transform.c[3].xyz();
        bool wrong = false;
        for (int c = 0; c < GE_CASCADES; ++c) {
            if (redraw >> c & 1) {
                resting.redrawn(c);
                ++redrawn;
                has[c] = s.instances[it].shown && resting.at_rest(it);
                in_map[c] = at;
            }
            const bool right = has[c] && s.instances[it].shown && length(in_map[c] - at) < 1e-3f;
            wrong |= has[c] && !right;
            missing += resting.kept(it, c) && !right;  // Then nobody draws it where it is.
            twice += !resting.kept(it, c) && right && s.instances[it].shown && n > 200 && n < 300;
        }
        wrong_for = wrong ? wrong_for + 1 : 0;
        longest_wrong = std::max(longest_wrong, wrong_for);
    };
    uint32_t n = 0;
    for (; n < 600; ++n) frame(n);
    for (int c = 0; c < GE_CASCADES; ++c) CHECK(resting.kept(it, c), "map %d never took over an object at rest", c);
    CHECK(redrawn <= 2 * GE_CASCADES, "%d maps drawn while nothing moved", redrawn);
    for (; n < 700; ++n) {  // It rolls away.
        s.instances[it].transform = translation({1 + float(n - 599) * 0.02f, 0, -3});
        frame(n);
        for (int c = 0; c < GE_CASCADES; ++c) CHECK(!resting.kept(it, c), "map %d kept something that moves", c);
    }
    for (; n < 1300; ++n) frame(n);
    for (int c = 0; c < GE_CASCADES; ++c) CHECK(resting.kept(it, c), "map %d did not take it over again", c);
    s.instances[it].shown = false;  // Someone turned into something else, and this shape is gone.
    for (; n < 1310; ++n) frame(n);
    for (int c = 0; c < GE_CASCADES; ++c) CHECK(!has[c], "map %d still shows something that is gone", c);
    CHECK(longest_wrong <= GE_CASCADES, "an old shadow stayed for %d frames", longest_wrong);
    CHECK(missing == 0 && twice == 0, "the shadow was missing %d times and drawn twice %d times", missing, twice);
}

// Another order of its triangles must leave a shape as it was, and be worth the trouble.
static void arranging_keeps_every_triangle() {
    // A sheet of squares, with its triangles in no order at all, and one corner that nothing uses.
    constexpr uint32_t kAcross = 40;
    std::vector<uint32_t> sheet;
    for (uint32_t i = 0; i < kAcross * kAcross; ++i) {
        const uint32_t n = i * 1009 % (kAcross * kAcross), a = n / kAcross * (kAcross + 1) + n % kAcross + 1, b = a + 1, c = a + kAcross + 1, d = c + 1;
        sheet.insert(sheet.end(), {a, b, c, b, d, c});
    }
    const auto sorted = [](const auto& indices) {
        std::vector<std::array<uint32_t, 3>> out;
        for (size_t i = 0; i + 2 < indices.size(); i += 3) out.push_back({indices[i], indices[i + 1], indices[i + 2]});
        std::sort(out.begin(), out.end());
        return out;
    };
    std::vector<uint32_t> better = sheet;
    arrange_triangles(better);
    CHECK(sorted(better) == sorted(sheet), "a triangle was lost, changed or turned round");
    CHECK(corners_per_triangle(sheet) > 1.9f && corners_per_triangle(better) < 0.8f, "%.2f corners for each triangle, from %.2f", double(corners_per_triangle(better)), double(corners_per_triangle(sheet)));
    std::vector<uint32_t> none;
    arrange_triangles(none);

    Scene s = make_greybox(GreyboxLoad::kNormal);
    s.instances[0].transparent = true;
    const LongList<uint32_t> all = arranged_indices(s);
    CHECK(all.size() == s.indices.size(), "%zu indices of %zu", all.size(), s.indices.size());
    for (const Mesh& m : s.meshes) {
        const std::span<const uint32_t> was = std::span(s.indices).subspan(m.gpu.first_index, m.gpu.index_count), now = std::span(all).subspan(m.gpu.first_index, m.gpu.index_count);
        CHECK(sorted(was) == sorted(now), "a shape of the scene is another one");
        if (m.gpu.first_index == s.meshes[s.instances[0].mesh].gpu.first_index) CHECK(std::equal(was.begin(), was.end(), now.begin()), "glass was arranged");
    }
}

// Where a graphics chip cannot trace rays, the light of a map comes from this.
static void rays_find_what_is_there() {
    const Scene scene = make_greybox(GreyboxLoad::kNormal);
    const LongList<RayTriangle> triangles = still_triangles(scene);
    const LongList<RayEntry> tree = make_ray_tree(triangles);
    // The renderer looks up what a ray met in its own list, where the triangles are in another order.
    const LongList<uint32_t> arranged = arranged_indices(scene);
    size_t elsewhere = 0;
    for (const RayTriangle& r : still_triangles(scene, arranged.data())) {
        const Instance& s = scene.instances[r.object];
        const GpuMesh& m = scene.meshes[s.mesh].gpu;
        const GpuVertex& v = scene.vertices[m.base_vertex + arranged[m.first_index + r.triangle * 3]];
        elsewhere += length((s.transform * float4(v.px, v.py, v.pz, 1)).xyz() - r.a) > 1e-4f;
    }
    CHECK(elsewhere == 0, "%zu triangles have the number of another one", elsewhere);
    uint32_t state = 7;
    const auto random = [&] { return float((state = state * 747796405u + 2891336453u) >> 8) / 16777216.f; };
    int met = 0, wrong = 0;
    for (int i = 0; i < 400; ++i) {
        const float3 size = scene.bounds.hi - scene.bounds.lo;
        float3 from, way;
        from.x = scene.bounds.lo.x + size.x * random(), from.y = scene.bounds.lo.y + size.y * random(), from.z = scene.bounds.lo.z + size.z * random();
        way.x = random() * 2 - 1, way.y = random() * 2 - 1, way.z = random() * 2 - 1;
        if (i % 8 == 0) way.x = way.z = 0;  // Straight up or down, along the sides of the boxes.
        way = normalize(way);
        // Every triangle in turn, without the tree.
        float nearest = GE_RAY_MISSED;
        for (const RayTriangle& t : triangles) {
            const float3 b = t.b - t.a, c = t.c - t.a, n = cross(b, c);
            const float facing = dot(n, way);
            if (abs(facing) < 1e-12f) continue;
            const float away = dot(n, t.a - from) / facing;
            const float3 p = from + way * away - t.a;
            const float v = dot(cross(b, p), n) / dot(n, n), u = dot(cross(p, c), n) / dot(n, n);
            if (away > 0.001f && away < min(nearest, 200) && u >= 0 && v >= 0 && u + v <= 1) nearest = away;
        }
        const TreeHit hit = follow_ray(tree.data(), from, way, 0.001f, 200, false), any = follow_ray(tree.data(), from, way, 0.001f, 200, true);
        met += nearest < GE_RAY_MISSED;
        bool right = abs(hit.distance - nearest) < 1e-3f && (any.distance < GE_RAY_MISSED) == (nearest < GE_RAY_MISSED);
        if (right && nearest < GE_RAY_MISSED) {  // The corners' shares lead to the same place.
            const auto t = std::find_if(triangles.begin(), triangles.end(), [&](const RayTriangle& r) { return r.object == hit.object && r.triangle == hit.triangle; });
            right = length(t->a * (1 - hit.u - hit.v) + t->b * hit.u + t->c * hit.v - from - way * hit.distance) < 1e-3f;
            right = right && follow_ray(tree.data(), from, way, 0.001f, nearest * 0.99f, true).distance == GE_RAY_MISSED;
        }
        wrong += !right;
    }
    CHECK(wrong == 0 && met > 200, "%d of %d rays went wrong", wrong, met);
    CHECK(follow_ray(make_ray_tree({}).data(), {0, 1, 0}, {0, -1, 0}, 0.001f, 200, false).distance == GE_RAY_MISSED, "a ray met something in an empty scene");
}

// A game describes its looks in a file. What it leaves out is as in the standard looks.
static void looks_come_from_files() {
    std::string error;
    const auto same = read_looks("{}", error);
    CHECK(same && error.empty(), "%s", error.c_str());
    for (int i = 0; same && i < kPhaseCount; ++i) {
        const Look &a = same->at(Phase(i)), &b = standard_looks()->at(Phase(i));
        CHECK(length(a.sun_colour - b.sun_colour) == 0 && length(a.fill_horizon - b.fill_horizon) == 0 && length(a.sky_haze - b.sky_haze) == 0 && a.exposure == b.exposure && a.steps == 0 && a.outline == 0,
              "an empty file changes phase %d", i);
    }
    const auto night = read_looks(R"({"name":"Night","always":{"sun":"#8fb4ff","sunPower":0.6,"outline":2},"evening":{"sunHeight":60,"lightSteps":3}})", error);
    CHECK(night && night->name == "Night" && night->at(Phase::kMorning).sun_colour.z > night->at(Phase::kMorning).sun_colour.x && night->at(Phase::kDay).outline == 2 && night->at(Phase::kDay).steps == 0 &&
              night->at(Phase::kEvening).steps == 3 && night->at(Phase::kEvening).sun_elevation == 60,
          "a file is not read as it was written: %s", error.c_str());
    Daylight light(Phase::kMorning, night);
    light.change_to(Phase::kEvening);
    light.advance(1);
    const float part = light.look().sun_elevation;
    CHECK(part > 42 && part < 60, "on the way from 42 to 60 degrees the sun is at %.1f", part);
    for (const char* bad : {"{", R"({"always":{"sun":"orange"}})", R"({"day":{"sunHeight":120}})", R"({"day":{"sunPower":"much"}})"}) CHECK(!read_looks(bad, error) && !error.empty(), "%s was accepted", bad);
}

// The colours every look ends with, and light in steps.
static void styles_do_what_they_say() {
    const float3 c(0.5f, 0.2f, 0.1f);
    CHECK(length(graded(c, {1, 1, 0, 0}, float3(1.f)) - c) < 1e-6f, "a look without a style changes colours");
    const float3 grey = graded(c, {0, 1, 0, 0}, float3(1.f));
    CHECK(abs(grey.x - grey.y) < 1e-6f && abs(grey.y - grey.z) < 1e-6f && abs(luminance(grey) - luminance(c)) < 1e-4f, "without saturation %.3f %.3f %.3f is left", grey.x, grey.y, grey.z);
    CHECK(graded(float3(0.8f), {1, 1.3f, 0, 0}, float3(1.f)).x > 0.8f && graded(float3(0.05f), {1, 1.3f, 0, 0}, float3(1.f)).x < 0.05f, "contrast does not pull light and dark apart");
    int levels = 0;
    float last = -1;
    for (int i = 1; i <= 1000; ++i) {
        const float facing = float(i) / 1000, lit = facing * stepped_light(facing, 3);
        CHECK(stepped_light(facing, 0) == 1, "light is in steps without being asked");
        if (facing < 0.05f) continue;
        CHECK(lit >= last - 1e-4f, "turning towards the light makes it darker at %.3f", facing);
        if (i % 333 == 250) {
            ++levels;
            CHECK(abs(lit - (floor(facing * 3) + 1) / 3) < 0.35f, "at %.2f it is %.2f bright", facing, lit);
        }
        last = lit;
    }
    CHECK(levels == 3, "%d steps", levels);
}

int main() {
    looks_come_from_files();
    styles_do_what_they_say();
    maths_is_right();
    materials_do_not_create_light();
    tone_curve_is_well_behaved();
    matrices_agree();
    scene_is_sound();
    arranging_keeps_every_triangle();
    rays_find_what_is_there();
    standard_light_is_the_approved_one();
    sky_reaches_the_screen_as_specified();
    daylight_changes_smoothly();
    eyes_adjust_to_the_dark();
    dim_rooms_are_lifted();
    only_marked_things_get_the_edge_light();
    lamps_that_reach_a_surface_are_kept();
    view_skips_what_it_cannot_see();
    kept_shadows_cover_the_view();
    things_at_rest_keep_their_shadows();
    return report();
}
