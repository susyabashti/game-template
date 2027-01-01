// Checks on water: how it looks, and how pools are put together.
#include <vector>

#include "check.h"
#include "render/water.h"
#include "scene/map_scene.h"
#include "scene/map.h"

using namespace ge;

namespace {

StaticSolid block(float3 lo, float3 hi) { return {{SolidShape::Kind::kBox, hi - lo}, {{(lo.x + hi.x) / 2, lo.y, (lo.z + hi.z) / 2}, {}}, Material::kStone}; }

// The formulas in render/water.h, which the shaders share.
void it_looks_like_water() {
    const float3 lo(0, -3, 0), hi(4, 0, 4);
    CHECK(std::fabs(water_between({2, 2, 2}, {2, -3, 2}, lo, hi) - 3) < 1e-3f, "from above, straight down");
    CHECK(std::fabs(water_between({1, -1, 2}, {3, -1, 2}, lo, hi) - 2) < 1e-3f, "both ends in it");
    CHECK(std::fabs(water_between({-5, -1, 2}, {9, -1, 2}, lo, hi) - 4) < 1e-3f, "through a porthole and out again");
    CHECK(water_between({-5, 1, 2}, {9, 1, 2}, lo, hi) == 0 && water_between({2, 5, 2}, {2, 1, 2}, lo, hi) == 0, "past it");
    CHECK(water_mirrors(1, false) < 0.03f && water_mirrors(0.05f, false) > 0.7f, "a mirror only at a slant");
    CHECK(water_mirrors(1, true) < 0.03f && water_mirrors(0.6f, true) == 1, "from below there is a round window");
    // The sun is drawn into lines, but there is no more of it than before.
    for (float deep : {0.3f, 1.2f, 2.8f}) {
        float sum = 0, most = 0;
        constexpr int kSide = 150;
        for (int i = 0; i < kSide * kSide; ++i) {
            const float net = water_net({float(i % kSide) * 0.08f, float(i / kSide) * 0.08f}, 3, deep);
            sum += net, most = max(most, net);
        }
        CHECK(sum / (kSide * kSide) > 0.75f && sum / (kSide * kSide) < 1.2f, "%.1f m down it is %.2f times as bright", double(deep), double(sum / (kSide * kSide)));
        CHECK(deep < 1 || most > 2.5f, "%.1f m down the brightest line is only %.2f", double(deep), double(most));
    }
}

// Pools whose boxes lie half inside each other are drawn without any water twice.
void pools_are_put_together() {
    MapFile map;
    map.rules.lo = {-10, -4, -10}, map.rules.hi = {10, 4, 10};
    map.rules.solids = {block({-10, -4, -10}, {10, -3, 10})};
    map.rules.spawns = {{}};
    map.rules.waters = {{{-9, -3, -7}, {1.5f, 0, 2}}, {{-1.5f, -3, -2}, {9, 0, 7}}};
    Scene scene;
    std::string error;
    CHECK(load_map_scene("nowhere", map, scene, error), "%s", error.c_str());
    float much = 0;
    for (const Aabb& a : scene.waters) {
        much += (a.hi.x - a.lo.x) * (a.hi.z - a.lo.z) * (a.hi.y - a.lo.y);
        for (const Aabb& b : scene.waters)
            CHECK(&a == &b || a.hi.x <= b.lo.x || b.hi.x <= a.lo.x || a.hi.z <= b.lo.z || b.hi.z <= a.lo.z, "two boxes share water");
    }
    CHECK(std::fabs(much - 3 * (2 * 10.5f * 9 - 3 * 4)) < 0.01f, "together they hold %.2f", double(much));
    CHECK(scene.waters.size() <= GE_MAX_WATERS, "%zu boxes", scene.waters.size());
}

}  // namespace

int main() {
    it_looks_like_water();
    pools_are_put_together();
    return report();
}
