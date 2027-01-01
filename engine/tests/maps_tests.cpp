// Checks on reading maps, and on the finished ones.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#include "check.h"
#include "render/ray_tree.h"
#include "render/view.h"
#include "scene/map_scene.h"
#include "scene/map_file.h"

using namespace ge;

namespace {

const std::string kSmallMap = R"({"format":1,"id":"harbor","name":"Test yard","bounds":{"lo":[-10,-1,-10],"hi":[10,6,10]},"sunHeading":90,"sky":{"top":"#0000ff","low":"#ff00ff","haze":"#ff0000"},
 "solids":[{"shape":"box","size":[20,1,20],"at":[0,-1,0],"material":"stone"},
           {"shape":"cylinder","size":[1,2,1],"at":[3,0,0],"turn":[0,0.7071,0,0.7071],"material":"wood","seeThrough":true},
           {"shape":"hull","size":[2,1,2],"at":[-3,0,0],"material":"metal","corners":"-1 0 -1  1 0 -1  0 0 1  0 1 0"}],
 "lamps":[{"at":[0,2,0],"radius":5,"colour":"#ff8000","strength":2,"flicker":true}],
 "spots":[{"at":[1,0,1],"tag":"prize","yaw":45},{"at":[2,0,1]}],
 "spawns":[{"at":[0,0,0],"yaw":90,"side":"red"},{"at":[1,0,0]},{"at":[2,0,0]}],
 "zones":[{"name":"Yard","sound":"plaza","lo":[-10,-1,-10],"hi":[10,6,10]}],
 "sounds":[{"sound":"fountain","at":[2,1,-3]}]})";

std::string with(const std::string& from, const std::string& to) {
    std::string text = kSmallMap;
    const size_t at = text.find(from);
    CHECK(at != std::string::npos, "the test map has no %s", from.c_str());
    return at == std::string::npos ? text : text.replace(at, from.size(), to);
}

void a_map_reads_as_it_was_written() {
    MapFile m;
    std::string error;
    CHECK(read_map(kSmallMap, "harbor", m, error), "%s", error.c_str());
    if (!error.empty()) return;
    const Map& r = m.rules;
    CHECK(r.id == "harbor" && r.name == "Test yard" && r.lo.y == -1 && r.hi.x == 10 && m.sun_heading == 90 && m.sky && m.sky->top.z == 1 && m.sky->haze.x == 1, "the first lines differ");
    CHECK(r.solids.size() == 3 && r.solids[0].material == Material::kStone && !r.solids[0].see_through && r.solids[1].see_through && r.solids[1].shape.kind == SolidShape::Kind::kCylinder, "the solids differ");
    CHECK(r.solids[2].shape.kind == SolidShape::Kind::kHull && !r.solids[0].hull && r.solids[2].hull && r.solids[2].hull->corners.size() == 4 && r.solids[2].hull->corners.back().y == 1, "the shape made of corners differs");
    Map moved = r;
    auto corners = r.solids[2].hull->corners;
    corners[3].y = 0.9f;
    moved.solids[2].hull = std::make_shared<const Hull>(corners);
    CHECK(fingerprint(moved) != fingerprint(r), "nobody notices a moved corner");
    CHECK(length(rotate(r.solids[1].pose.turn, {1, 0, 0}) - float3(0, 0, -1)) < 1e-3f, "a quarter turn went the wrong way");
    CHECK(r.spots.size() == 2 && r.spots[0].tag == "prize" && std::fabs(r.spots[0].yaw - kPi / 4) < 1e-5f && r.spots[1].tag.empty(), "the spots differ");
    CHECK(r.spawns.size() == 3 && r.spawns[0].side == "red" && r.spawns[1].side.empty() && std::fabs(r.spawns[0].yaw - kPi / 2) < 1e-5f, "the starting places differ");
    CHECK(m.lamps.size() == 1 && m.lamps[0].flicker && m.lamps[0].colour.x == 1 && std::fabs(m.lamps[0].colour.y - 0.2159f) < 1e-3f && m.lamps[0].colour.z == 0, "the lamp differs");
    CHECK(m.sounds.size() == 1 && m.sounds[0].sound == "fountain" && m.sounds[0].at.z == -3, "the sound differs");
    CHECK(m.zones.size() == 1 && m.zones[0].sound == "plaza" && m.reflection_at.y > 0 && m.reflection_hi.x == 10, "the zones or the reflection differ");
}

void broken_maps_give_a_reason() {
    const struct {
        const char *what, *from, *to, *reason;
    } cases[] = {
        {"not JSON", "\"solids\":[", "\"solids\":", ""},
        {"a newer version", "\"format\":1", "\"format\":2", "newer"},
        {"another map's file", "\"id\":\"harbor\"", "\"id\":\"village\"", "another map"},
        {"no name", "\"name\":\"Test yard\"", "\"name\":\"\"", "name"},
        {"bounds inside out", "\"lo\":[-10,-1,-10]", "\"lo\":[-10,7,-10]", "bounds"},
        {"a size of nothing", "\"size\":[20,1,20]", "\"size\":[20,0,20]", "solids[0].size"},
        {"a size too large", "\"size\":[20,1,20]", "\"size\":[20,1,1e30]", "solids[0].size"},
        {"text for a number", "\"at\":[0,-1,0]", "\"at\":[0,\"x\",0]", "solids[0].at"},
        {"too few numbers", "\"at\":[0,-1,0]", "\"at\":[0,-1]", "solids[0].at"},
        {"an unknown shape", "\"cylinder\"", "\"cone\"", "cone"},
        {"an unknown material", "\"wood\"", "\"jelly\"", "jelly"},
        {"a turn that also stretches", "0.7071,0,0.7071", "0.9,0,0.9", "not a rotation"},
        {"a corner that is cut off", "  0 1 0\"}]", "  0 1\"}]", "solids[2].corners"},
        {"too few corners", "  0 0 1  0 1 0\"", "  0 0 1\"", "solids[2].corners"},
        {"a corner that is no number", "  0 1 0\"", "  0 x 0\"", "solids[2].corners"},
        {"a corner outside its size", "  0 1 0\"", "  0 3 0\"", "solids[2].corners"},
        {"no corners", "\"corners\"", "\"points\"", "solids[2].corners"},
        {"a colour by name", "\"#ff8000\"", "\"orange\"", "lamps[0].colour"},
        {"a colour with a wrong letter", "\"#ff8000\"", "\"#ff80g0\"", "lamps[0].colour"},
        {"a spot outside the map", "\"at\":[2,0,1]", "\"at\":[20,0,1]", "spots[1]"},
        {"a starting place outside", "{\"at\":[2,0,0]}", "{\"at\":[2,0,99]}", "spawns[2]"},
        {"a sound without a name", "\"sound\":\"fountain\"", "\"sound\":\"\"", "sounds[0]"},
        {"a sound that is nowhere", "\"at\":[2,1,-3]", "\"at\":[2,1]", "sounds[0].at"},
        {"a silent zone", "\"sound\":\"plaza\"", "\"sound\":\"\"", "zones[0]"},
    };
    for (const auto& c : cases) {
        MapFile m;
        std::string error;
        const bool read = read_map(with(c.from, c.to), "harbor", m, error);
        CHECK(!read && !error.empty() && error.find(c.reason) != std::string::npos, "%s: %s", c.what, read ? "was accepted" : error.c_str());
    }
    // Cut off anywhere, the file is refused and nothing crashes.
    for (size_t cut = 0; cut < kSmallMap.size(); cut += 7) {
        MapFile m;
        std::string error;
        CHECK(!read_map(std::string_view(kSmallMap).substr(0, cut), "harbor", m, error) && !error.empty(), "a file cut off after %zu letters was accepted", cut);
    }
}

// The rules, the picture and the sound each load the map. The shapes made of corners take most room, so they share them.
void all_who_load_a_map_share_its_hulls() {
    const std::filesystem::path content = std::filesystem::temp_directory_path() / "ge-maps-test";
    std::filesystem::create_directories(content / "maps/harbor");
    std::ofstream(content / "maps/harbor/map.json") << kSmallMap;
    std::string error;
    MapFile a, b;
    CHECK(load_map(content.string(), "harbor", a, error) && load_map(content.string(), "harbor", b, error), "%s", error.c_str());
    CHECK(fingerprint(a.rules) == fingerprint(b.rules) && a.rules.solids.size() == 3 && a.rules.solids[2].hull == b.rules.solids[2].hull, "the second one to load a map gets another");
    CHECK(list_maps(content.string()) == std::vector<std::string>{"harbor"}, "the list of maps is wrong");
    std::filesystem::remove_all(content);
}

void finished_maps_keep_the_rules() {
    const std::vector<std::string> all = list_maps(GE_CONTENT);
    CHECK(!all.empty(), "there are no maps in content/maps");
    for (const std::string& id : all) {
        MapFile m;
        std::string error;
        const bool read = load_map(GE_CONTENT, id, m, error);
        CHECK(read, "%s", error.c_str());
        if (!read) continue;
        Scene scene;
        CHECK(load_map_scene(GE_CONTENT, m, scene, error), "%s: %s", id.c_str(), error.c_str());
        CHECK(!scene.instances.empty() && scene.lights.size() == m.lamps.size(), "%s draws nothing", id.c_str());
        CHECK(scene.still_count() + scene.wheels.size() == scene.instances.size(), "%s has still things after its wheels", id.c_str());
    }
}

// Shadows are drawn from the faces that look at the sun, so a wall without an outer side casts none, and the sun shines
// into the room behind it. Looks around from every spot.
void the_sun_stays_outside() {
    for (const std::string& id : list_maps(GE_CONTENT)) {
        MapFile m;
        Scene scene;
        std::string error;
        if (!load_map(GE_CONTENT, id, m, error) || !load_map_scene(GE_CONTENT, m, scene, error)) {
            CHECK(false, "%s", error.c_str());
            continue;
        }
        const LongList<RayEntry> tree = make_ray_tree(still_triangles(scene));
        const auto facing = [&](const TreeHit& hit) {
            const Instance& object = scene.instances[hit.object];
            const GpuMesh& mesh = scene.meshes[object.mesh].gpu;
            float3 c[3];
            for (uint32_t k = 0; k < 3; ++k) {
                const GpuVertex& v = scene.vertices[mesh.base_vertex + scene.indices[mesh.first_index + hit.triangle * 3 + k]];
                c[k] = (object.transform * float4(v.px, v.py, v.pz, 1)).xyz();
            }
            return cross(c[1] - c[0], c[2] - c[0]);
        };
        const float3 sun = make_frame(scene, scene.daylight.look(), {}, 1600, 1000, 0, 0, nullptr).sun_direction.xyz();
        int seen = 0, wrong = 0;
        float3 where;
        constexpr int kLooks = 400;
        for (const Spot& spot : m.rules.spots) {
            const float3 eye = spot.at + float3(0, 1.5f, 0);
            for (int k = 0; k < kLooks; ++k) {
                const float y = 1 - (2 * float(k) + 1) / kLooks, flat = std::sqrt(1 - y * y), turn = 2.399963f * float(k);
                const float3 way(flat * ge::cos(turn), y, flat * ge::sin(turn));
                const TreeHit hit = follow_ray(tree.data(), eye, way, 0.001f, 60, false);
                if (hit.distance >= GE_RAY_MISSED) continue;
                const float3 out = normalize(facing(hit)), at = eye + way * hit.distance + out * 0.001f;
                if (at.x < m.rules.lo.x || at.x > m.rules.hi.x || at.z < m.rules.lo.z || at.z > m.rules.hi.z || dot(out, way) > 0) continue;
                ++seen;
                if (dot(out, sun) < 0.08f) continue;
                bool shaded = false, shadow = false;
                float3 from = at;
                for (TreeHit way_out; !shadow && (way_out = follow_ray(tree.data(), from, sun, 0.0005f, 200, false)).distance < GE_RAY_MISSED;) {
                    shaded = true;
                    shadow = scene.instances[way_out.object].cutout || dot(facing(way_out), sun) > 0;
                    from = from + sun * (way_out.distance + 0.0005f);
                }
                if (shaded && !shadow) ++wrong, where = at;
            }
        }
        CHECK(seen > 1000 && wrong < seen / 1000, "%s: the sun shines through walls onto %d of %d places, such as %.1f %.1f %.1f", id.c_str(), wrong, seen, where.x,
              where.y, where.z);
    }
}

}  // namespace

int main() {
    a_map_reads_as_it_was_written();
    broken_maps_give_a_reason();
    all_who_load_a_map_share_its_hulls();
    finished_maps_keep_the_rules();
    the_sun_stays_outside();
    return report();
}
