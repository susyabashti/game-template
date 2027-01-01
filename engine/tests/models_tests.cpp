// Checks on loading models, playing their animations, and the models in content/.
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

#include "assets/model.h"
#include "assets/painting.h"
#include "assets/simplify.h"
#include "check.h"
#include "core/json.h"
#include "render/pack.h"
#include "render/view.h"
#include "scene/puppet.h"

using namespace ge;

namespace {

// Builds a small .glb in memory: a strip of cloth held by two bones, one above the other.
struct GlbMaker {
    std::string views, accessors, buffer;
    int count = 0;

    template <typename T>
    int list(const std::vector<T>& values, int component, const char* type, int width, bool fraction = false) {
        while (buffer.size() % 4) buffer += '\0';
        const size_t start = buffer.size(), bytes = values.size() * sizeof(T);
        buffer.append(reinterpret_cast<const char*>(values.data()), bytes);
        const std::string comma = count ? "," : "";
        views += comma + "{\"buffer\":0,\"byteOffset\":" + std::to_string(start) + ",\"byteLength\":" + std::to_string(bytes) + "}";
        accessors += comma + "{\"bufferView\":" + std::to_string(count) + ",\"componentType\":" + std::to_string(component) + ",\"count\":" + std::to_string(values.size() / size_t(width)) +
                     ",\"type\":\"" + type + "\"" + (fraction ? ",\"normalized\":true" : "") + "}";
        return count++;
    }
    std::vector<uint8_t> file(const std::string& rest) {
        std::string text = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(buffer.size()) + "}],\"bufferViews\":[" + views + "],\"accessors\":[" + accessors + "]," + rest + "}";
        while (text.size() % 4) text += ' ';
        while (buffer.size() % 4) buffer += '\0';
        std::vector<uint8_t> out;
        auto word = [&](size_t v) {
            for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i)));
        };
        word(0x46546C67), word(2), word(28 + text.size() + buffer.size());
        word(text.size()), word(0x4E4F534A);
        out.insert(out.end(), text.begin(), text.end());
        word(buffer.size()), word(0x004E4942);
        out.insert(out.end(), buffer.begin(), buffer.end());
        return out;
    }
};

struct Changes {
    std::string node_extra, image, triangles_type = "5123";
    int bones = 2;
    uint16_t last_corner = 5;
    float view = 50;
    bool loose = false;
};

std::vector<uint8_t> strip(const Changes& c = {}) {
    GlbMaker g;
    // Six points at heights 0, 1 and 2. The picture is mirrored about the middle row.
    const int position = g.list<float>({-0.5f, 0, 0, 0.5f, 0, 0, -0.5f, 1, 0, 0.5f, 1, 0, -0.5f, 2, 0, 0.5f, 2, 0}, 5126, "VEC3", 3);
    const int normal = g.list<int8_t>({0, 0, 127, 0, 0, 127, 0, 0, 127, 0, 0, 127, 0, 0, 127, 0, 0, 127}, 5120, "VEC3", 3, true);
    const int uv = g.list<uint16_t>({0, 65535, 65535, 65535, 0, 0, 65535, 0, 0, 65535, 65535, 65535}, 5123, "VEC2", 2, true);
    const int joints = g.list<uint8_t>({0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, 5121, "VEC4", 4);
    const int weights = g.list<float>({1, 0, 0, 0, 1, 0, 0, 0, 0.5f, 0.5f, 0, 0, 0.5f, 0.5f, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, 5126, "VEC4", 4);
    const int corners = g.list<uint16_t>({0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, c.last_corner}, 5123, "SCALAR", 1);
    const int smile = g.list<float>({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.25f, 0, 0, 0.25f}, 5126, "VEC3", 3);
    std::vector<float> back;
    for (int b = 0; b < c.bones; ++b)
        for (int i = 0; i < 16; ++i) back.push_back(i % 5 == 0 ? 1.f : i == 13 && b == 1 ? -1.f : 0.f);  // The second bone rests 1 m up.
    const int to_bone = g.list(back, 5126, "MAT4", 16);
    const int times = g.list<float>({0, 1}, 5126, "SCALAR", 1);
    const float h = std::sqrt(0.5f);
    const int turns = g.list<float>({0, 0, 0, 1, 0, 0, -h, -h}, 5126, "VEC4", 4);  // A quarter turn, written the long way round.
    const int smiles = g.list<float>({0, 1}, 5126, "SCALAR", 1);
    const int curve = g.list<float>({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0}, 5126, "VEC3", 3);
    auto n = [](int v) { return std::to_string(v); };
    const std::string slack = c.loose ? ",\"_SLACK\":" + n(g.list<float>({1.9f, 1.9f, 0.4f, -0.4f, 0, 0}, 5126, "SCALAR", 1)) : "";
    std::string bones = "1,2", more_nodes;
    for (int b = 2; b < c.bones; ++b) bones += ",2";
    const std::string clip = "\"channels\":[{\"sampler\":0,\"target\":{\"node\":2,\"path\":\"rotation\"}},{\"sampler\":1,\"target\":{\"node\":0,\"path\":\"weights\"}},{\"sampler\":2,\"target\":{\"node\":1,\"path\":\"translation\"}}],"
                             "\"samplers\":[{\"input\":" + n(times) + ",\"output\":" + n(turns) + "},{\"input\":" + n(times) + ",\"output\":" + n(smiles) + ",\"interpolation\":\"STEP\"},"
                             "{\"input\":" + n(times) + ",\"output\":" + n(curve) + ",\"interpolation\":\"CUBICSPLINE\"}]";
    return g.file("\"scenes\":[{\"nodes\":[0,1],\"extras\":{\"fov\":" + std::to_string(c.view) + "}}],\"nodes\":[{\"name\":\"cloth\",\"mesh\":0,\"skin\":0},{\"name\":\"low\",\"children\":[2]},{\"name\":\"high\",\"translation\":[0,1,0]" + c.node_extra + "}],"
                  "\"skins\":[{\"joints\":[" + bones + "],\"inverseBindMatrices\":" + n(to_bone) + "}],"
                  "\"materials\":[{\"name\":\"linen\",\"pbrMetallicRoughness\":{\"metallicFactor\":0" + (c.image.empty() ? "" : ",\"baseColorTexture\":{\"index\":0}") + "}}],"
                  + (c.image.empty() ? "" : "\"textures\":[{\"source\":0}],\"images\":[" + c.image + "],") +
                  "\"meshes\":[{\"name\":\"cloth\",\"extras\":{\"targetNames\":[\"smile\"]},\"primitives\":[{\"material\":0,\"indices\":" + n(corners) + ",\"targets\":[{\"POSITION\":" + n(smile) + "}],"
                  "\"attributes\":{\"POSITION\":" + n(position) + ",\"NORMAL\":" + n(normal) + ",\"TEXCOORD_0\":" + n(uv) + ",\"JOINTS_0\":" + n(joints) + ",\"WEIGHTS_0\":" + n(weights) + slack + "}}]}],"
                  "\"animations\":[{\"name\":\"reload\"," + clip + ",\"extras\":{\"length\":1,\"events\":[{\"time\":0.8,\"name\":\"ready\"},{\"time\":0,\"name\":\"start\"}]}},{\"name\":\"fire\"," + clip + "}]");
}

bool near(float3 a, float3 b, float by = 1e-3f) { return length(a - b) < by; }

// The same sums the GPU does in bend.metal.
float3 bent(const Scene& scene, const GpuBend& b, uint32_t i) {
    const GpuVertex& v = scene.vertices[b.first_vertex + i];
    float3 p(v.px, v.py, v.pz);
    for (uint32_t k = 0; k < b.expressions; ++k) {
        const GpuMorph& m = scene.morphs[b.first_morph + b.which[k] * b.vertex_count + i];
        p += float3(m.mx, m.my, m.mz) * (b.amount[k] * b.morph_size.x / 32767);
    }
    if (b.first_influence == GE_NOTHING) return p;
    const GpuInfluence f = scene.influences[b.first_influence + i];
    float3 out(0.f);
    for (int k = 0; k < 4; ++k) out += (scene.bones[b.first_bone + (f.bones >> (8 * k) & 255)] * float4(p, 1)).xyz() * (float(f.weights >> (8 * k) & 255) / 255);
    return out;
}

void a_model_loads_as_it_was_made() {
    Model m;
    std::string error;
    CHECK(load_glb(strip(), m, error), "%s", error.c_str());
    if (m.parts.empty()) return;
    const ModelPart& p = m.parts[0];
    CHECK(m.parts.size() == 1 && p.mesh.index_count == 12 && p.expressions.size() == 1 && p.expressions[0] == "smile", "%zu parts, %u corners", m.parts.size(), p.mesh.index_count);
    CHECK(m.materials.size() == 1 && m.materials[0].values.rough_coat.x == 1 && m.materials[0].values.base_metallic.w == 0, "the material differs");
    // Both points of the middle row are used by the mirrored half too, so they become two each.
    CHECK(p.mesh.vertex_count == 8 && m.vertices.size() == 8 && m.influences.size() == 8, "%u vertices", p.mesh.vertex_count);
    int wrong = 0;
    for (uint32_t i = 0; i < p.mesh.index_count; ++i) {
        const GpuVertex& v = m.vertices[m.indices[i]];
        const float3 along = unpack_direction(v.tangent), up = cross(unpack_direction(v.normal), along) * tangent_side(v.tangent);
        const bool upper = i >= 6;  // The lower half shows the picture upright and the upper half upside down.
        if (!near(unpack_direction(v.normal), {0, 0, 1}) || !near(along, {1, 0, 0}) || !near(up, {0, upper ? -1.f : 1.f, 0})) ++wrong;
    }
    CHECK(wrong == 0, "%d corners have the picture running the wrong way", wrong);
}

void loose_cloth_says_so() {
    Model m, tied;
    std::string error;
    CHECK(load_glb(strip({.loose = true}), m, error) && load_glb(strip(), tied, error), "%s", error.c_str());
    if (m.parts.empty() || tied.parts.empty()) return;
    CHECK(m.parts[0].cloth && !tied.parts[0].cloth, "the mark of loose cloth is lost");
    const float expected[] = {1.9f, 1.9f, 0.4f, -0.4f, 0, 0};
    for (int i = 0; i < 6; ++i) {
        const GpuVertex &v = m.vertices[size_t(i)], &plain = tied.vertices[size_t(i)];
        CHECK(abs(unpack_slack(v.tangent) - expected[i]) < 0.005f, "corner %d hangs %g m loose and not %g", i, unpack_slack(v.tangent), expected[i]);
        CHECK(near(unpack_direction(v.tangent), unpack_direction(plain.tangent), 2e-3f) && tangent_side(v.tangent) == tangent_side(plain.tangent), "corner %d has another tangent", i);
    }
    CHECK(m.parts[0].bounds.hi.z > 1 && m.parts[0].bounds.lo.z < -1 && tied.parts[0].bounds.hi.z == 0, "the bounds have no room for the wind");
}

void broken_files_give_a_reason() {
    auto refused = [](const char* what, std::vector<uint8_t> file) {
        Model m;
        std::string error;
        CHECK(!load_glb(file, m, error) && !error.empty() && m.parts.empty(), "%s was accepted", what);
    };
    std::vector<uint8_t> whole = strip(), half(whole.begin(), whole.begin() + long(whole.size() / 2));
    refused("half a file", half);
    refused("nothing", {});
    Changes c;
    c.last_corner = 6;
    refused("a corner that does not exist", strip(c));
    c = {};
    c.bones = kMaxBones + 1;
    refused("too many bones", strip(c));
    c = {};
    c.image = "{\"uri\":\"https://example.com/picture.png\"}";
    refused("a picture outside the file", strip(c));
    c = {};
    c.node_extra = ",\"children\":[1]";
    refused("nodes in a circle", strip(c));
    c = {};
    c.node_extra = ",\"scale\":[-1,1,1]";
    refused("a mirrored node", strip(c));
    c = {};
    c.view = 0;
    refused("a weapon posed for no view at all", strip(c));
    Json j;
    std::string error;
    CHECK(Json::parse("{\"a\":[1,-2.5e1,true,null],\"b\":\"\\u00e9\\ud83d\\ude00\"}", j, error) && j["a"][1].number == -25 && j["b"].text == "\xc3\xa9\xf0\x9f\x98\x80" && !j["c"]["d"][3], "%s", error.c_str());
    for (const char* bad : {"", "{", "[1,]", "{\"a\" 1}", "[1] 2", "\"\\ud83d\"", "nul", "1e999"}) CHECK(!Json::parse(bad, j, error), "accepted %s", bad);
}

void directions_survive_packing() {
    float worst = 0;
    for (int i = 0; i < 2000; ++i) {
        const float y = 1 - 2 * (float(i) + 0.5f) / 2000, a = float(i) * 2.39996f, r = sqrt(1 - y * y);
        const float3 d(r * ge::cos(a), y, r * ge::sin(a));
        worst = max(worst, length(d - unpack_direction(pack_direction(d))));
        worst = max(worst, length(d - unpack_direction(pack_tangent(d, -1))));
    }
    CHECK(worst < 1.75e-4f, "off by %.4f degrees", worst * 180 / kPi);
    CHECK(tangent_side(pack_tangent({1, 0, 0}, -1)) == -1 && tangent_side(pack_tangent({-0.3f, 0.2f, 0.9f}, 1)) == 1, "the side is lost");
}

std::shared_ptr<Model> cloth() {
    auto m = std::make_shared<Model>();
    std::string error;
    CHECK(load_glb(strip(), *m, error), "%s", error.c_str());
    return m;
}

void clips_move_bones_and_faces() {
    auto m = cloth();
    const Clip* clip = m->find_clip("reload");
    const int low = m->find_node("low"), high = m->find_node("high"), face = m->find_node("cloth");
    CHECK(clip && clip->length == 1 && clip->events.size() == 2 && clip->events[0].name == "start", "the clip or its events differ");
    if (!clip) return;
    auto at = [&](float time) {
        Stance p = Stance::rest(m->nodes);
        p.mix_in(*clip, time, 1, m->nodes);
        return p;
    };
    const Stance half = at(0.5f), end = at(5);
    // Halfway through a quarter turn is an eighth of a turn, the short way round.
    const float3 turned = (half.joints[size_t(high)].matrix() * float4(0, 1, 0, 0)).xyz();
    CHECK(near(turned, {-ge::sin(kPi / 4), ge::cos(kPi / 4), 0}), "%.3f %.3f %.3f", turned.x, turned.y, turned.z);
    CHECK(near(half.joints[size_t(low)].move, {1, 0, 0}) && near(at(0.25f).joints[size_t(low)].move, {0.3125f, 0, 0}), "the curve gave %.4f", at(0.25f).joints[size_t(low)].move.x);
    CHECK(half.expressions[size_t(half.first_expression[size_t(face)])] == 0 && end.expressions[0] == 1, "the expression did not step");
    // Half of one pose and half of another.
    Stance mixed = Stance::rest(m->nodes);
    mixed.mix_in(*clip, 5, 0.5f, m->nodes);
    CHECK(near(mixed.joints[size_t(low)].move, {1, 0, 0}) && abs(mixed.expressions[0] - 0.5f) < 1e-6f, "blending gave %.3f", mixed.joints[size_t(low)].move.x);

    // Each event comes once a lap, at any frame rate.
    for (float step : {1 / 240.f, 1 / 60.f, 0.37f}) {
        ClipPlayer p;
        p.play(*clip, true);
        std::vector<const ClipEvent*> events;
        const int steps = int(std::lround(3.7f / step));
        for (int i = 0; i < steps; ++i) p.advance(step, &events);
        const auto starts = std::count_if(events.begin(), events.end(), [](const ClipEvent* e) { return e->name == "start"; });
        CHECK(starts == 4 && events.size() == 7, "in 3.7 laps, %d starts and %zu events with steps of %.3f s", int(starts), events.size(), step);
    }
}

void puppets_stay_inside_their_bounds() {
    Scene scene;
    const uint32_t model = add_model(scene, cloth());
    const uint32_t a = add_puppet(scene, model, translation({5, 0, 0}), PuppetKind::kFigure), b = add_puppet(scene, model, translation({9, 0, 0}), PuppetKind::kObject);
    CHECK(scene.bends.size() == 2 && scene.bent_vertices == 16 && scene.bends[1].first_out == 8 && scene.meshes[1].gpu.base_vertex == 8, "two puppets share a shape");
    CHECK(scene.instances[0].edge_lit && !scene.instances[1].edge_lit && scene.instances[0].moves, "the edge light is on the wrong puppet");
    const Model& m = *scene.models[model].model;
    size_t outside = 0;
    for (int step = 0; step <= 10; ++step) {
        const float time = float(step) / 10;
        scene.puppets[a].pose = Stance::rest(m.nodes);
        scene.puppets[a].pose.mix_in(m.clips[0], time, 1, m.nodes);
        update_puppet(scene, a);
        const Aabb& box = scene.meshes[0].bounds;
        for (uint32_t i = 0; i < 8; ++i) {
            const float3 p = bent(scene, scene.bends[0], i), slack(1e-3f);
            const float3 below = min(p - box.lo + slack, float3(0.f)), above = min(box.hi - p + slack, float3(0.f));
            outside += length(below) + length(above) > 0;
        }
    }
    CHECK(outside == 0, "%zu vertices left the box that culling uses", outside);
    // At the end the lower bone is 2 m along, the upper one lies on its side, and the smile pushes the tip out.
    const float3 tip = bent(scene, scene.bends[0], 4), resting = bent(scene, scene.bends[1], 4);
    CHECK(near(tip, {1, 0.5f, 0.25f}, 2e-3f), "the tip is at %.3f %.3f %.3f", tip.x, tip.y, tip.z);
    CHECK(near(resting, {-0.5f, 2, 0}), "animating one puppet moved the other");
    // Two that are never on show together can use the same room.
    const BendRoom room = add_bend_room(scene, bend_size(m));
    const uint32_t before = scene.bent_vertices;
    add_puppet(scene, model, float4x4(), PuppetKind::kObject, &room), add_puppet(scene, model, float4x4(), PuppetKind::kObject, &room);
    CHECK(room.size == 8 && scene.bent_vertices == before && scene.bends[2].first_out == room.first && scene.bends[3].first_out == room.first, "the room was not shared");
    (void)b;
}

// The arms come along in the file of every weapon, and their pictures are large.
void models_share_their_pictures() {
    const auto painted = [](uint8_t own, bool colour) {
        auto m = std::make_shared<Model>();
        m->images = {{"glove", {1, 2, 3}, colour}, {"paint", {own, 9}, true}};
        for (uint32_t i = 1; i <= 2; ++i) {
            ModelMaterial material;
            material.values.colour_image = i;
            m->materials.push_back(material);
        }
        return m;
    };
    Scene scene;
    const auto shows = [&](uint32_t model, uint32_t material) { return scene.materials[scene.models[model].first_material + material].colour_image; };
    const uint32_t a = add_model(scene, painted(4, true)), b = add_model(scene, painted(5, true)), c = add_model(scene, painted(4, false));
    CHECK(scene.images.size() == 4, "%zu pictures", scene.images.size());
    CHECK(shows(a, 0) == 1 && shows(a, 1) == 2 && shows(b, 0) == 1 && shows(b, 1) == 3 && shows(c, 0) == 4 && shows(c, 1) == 2, "a model shows the wrong picture");

    // Pictures that the game paints itself have no file to compare. The same painting is the same picture.
    const auto one = std::make_shared<const Painting>(), other = std::make_shared<const Painting>();
    const auto weapon = [](const std::shared_ptr<const Painting>& painting) {
        auto m = std::make_shared<Model>();
        for (int sheet = 0; sheet < 3; ++sheet) m->images.push_back({"", {}, sheet == 0, painting, sheet});
        return m;
    };
    add_model(scene, weapon(one)), add_model(scene, weapon(other)), add_model(scene, weapon(one));
    CHECK(scene.images.size() == 10, "%zu pictures with the painted ones", scene.images.size());
    for (size_t i = 4; i < 10; ++i) CHECK(scene.images[i].painting == (i < 7 ? one : other) && scene.images[i].sheet == int(i - 4) % 3, "the painted pictures are out of order");

    // A picture is kept in full for as long as one model that uses it is awake.
    const auto users = [&](uint32_t model) { return std::pair(scene.images[scene.models[model].images[0]].users, scene.images[scene.models[model].images[1]].users); };
    const uint32_t before = scene.repainted;
    CHECK(users(a) == std::pair(2, 2), "%d and %d models use the first two pictures", users(a).first, users(a).second);
    rest_model(scene, a, true), rest_model(scene, a, true);
    CHECK(users(a) == std::pair(1, 1) && scene.repainted == before + 1, "resting twice counts twice");
    rest_model(scene, b, true);
    CHECK(users(a) == std::pair(0, 1) && users(b) == std::pair(0, 0) && users(c) == std::pair(1, 1), "the wrong pictures rest");
    rest_model(scene, a, false);
    CHECK(users(a) == std::pair(1, 2) && scene.repainted == before + 3, "it did not wake");

    // Another set of materials changes only what is painted.
    const uint32_t set = add_materials(scene, uint32_t(scene.models.size() - 1), 7);
    CHECK(scene.materials.size() == set + 1, "%zu materials for a model without any", scene.materials.size() - set);
    const uint32_t copy = add_materials(scene, a, 7);
    CHECK(scene.materials[copy].colour_image == 1 && scene.materials[copy + 1].colour_image == 2, "a picture from a file was replaced");
}

void only_the_strongest_expressions_show() {
    auto m = std::make_shared<Model>();
    m->nodes.push_back({"face", -1, {}, 12});
    ModelPart p;
    p.mesh = {0, 3, 0, 3};
    for (int i = 0; i < 12; ++i) p.expressions.push_back("e" + std::to_string(i));
    m->parts.push_back(p);
    m->vertices.resize(3);
    m->indices = {0, 1, 2};
    m->morphs.resize(36);
    Scene scene;
    const uint32_t a = add_puppet(scene, add_model(scene, m), float4x4(), PuppetKind::kObject);
    for (int i = 0; i < 12; ++i) scene.puppets[a].pose.expressions[size_t(i)] = float(i) / 12;
    update_puppet(scene, a);
    const GpuBend& b = scene.bends[0];
    uint32_t weakest = 99;
    for (uint32_t i = 0; i < b.expressions; ++i) weakest = std::min(weakest, b.which[i]);
    CHECK(b.expressions == GE_ACTIVE_EXPRESSIONS && weakest == 4, "%u show, the weakest is %u", b.expressions, weakest);
}

// Simpler versions of one part sit between it and the next, and must not get the next one's face or size.
void parts_with_simpler_versions_bend_on_their_own() {
    auto m = std::make_shared<Model>();
    m->nodes.push_back({"body", -1, {}, 0});
    m->nodes.push_back({"face", -1, {}, 1});
    m->vertices.resize(6);
    m->indices = {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2};
    m->morphs.resize(3);
    ModelPart body, face;
    body.mesh = {0, 6, 0, 3};
    body.bounds = {{-1, 0, -1}, {1, 2, 1}};
    body.simpler = {{{6, 3, 0, 3}, 0.01f}};
    body.shadow = {{{6, 3, 0, 3}, 0.01f}};
    face.node = 1;
    face.mesh = {9, 3, 3, 3};
    face.bounds = {{-0.1f, 1.5f, -0.1f}, {0.1f, 1.8f, 0.1f}};
    face.expressions = {"laugh"};
    face.morph_move = 0.01f;
    m->parts = {body, face};
    Scene scene;
    const uint32_t a = add_puppet(scene, add_model(scene, m), float4x4(), PuppetKind::kFigure);
    scene.puppets[a].pose.expressions[0] = 1;
    update_puppet(scene, a);
    CHECK(scene.bends.size() == 1 && scene.bends[0].expressions == 1 && scene.bends[0].amount[0] == 1, "the face does not laugh");
    const Mesh &whole = scene.meshes[scene.instances[0].mesh], &laughing = scene.meshes[scene.instances[1].mesh];
    CHECK(whole.radius > 1.7f && laughing.radius > 0.2f && laughing.radius < 0.25f, "the body reaches %.2f m and the face %.2f m", whole.radius, laughing.radius);
}

float3 place(const GpuVertex& v) { return {v.px, v.py, v.pz}; }

// A flat sheet whose picture is cut down the middle, so the cut has two vertices in each place.
void a_simpler_sheet_keeps_its_rim_and_its_picture() {
    std::vector<GpuVertex> vertices;
    std::vector<uint32_t> indices;
    const int n = 16;
    for (int half = 0; half < 2; ++half)
        for (int y = 0; y <= n; ++y)
            for (int x = 0; x <= n; ++x) {
                const float px = float(x + half * n) / n, pz = float(y) / n;
                vertices.push_back({px, 0, pz, pack_direction({0, 1, 0}), pack_tangent({1, 0, 0}, 1), half ? 5 - px : px, pz});
                const uint32_t v = uint32_t(vertices.size() - 1), row = uint32_t(n + 1);
                if (x < n && y < n) indices.insert(indices.end(), {v, v + row, v + 1, v + 1, v + row, v + row + 1});
            }
    const size_t targets[] = {100, 2};
    const std::vector<Simplified> levels = simplify(vertices, indices, targets, 0.01f, true);
    CHECK(!levels.empty() && levels.back().indices.size() / 3 <= 12, "a flat sheet keeps %zu triangles", levels.empty() ? 0 : levels.back().indices.size() / 3);
    for (const Simplified& s : levels) {
        float area = 0;
        int torn = 0;
        for (size_t i = 0; i < s.indices.size(); i += 3) {
            const GpuVertex *a = &vertices[s.indices[i]], *b = &vertices[s.indices[i + 1]], *c = &vertices[s.indices[i + 2]];
            area += cross(place(*b) - place(*a), place(*c) - place(*a)).y / 2;
            const bool right = a->u > 2 || b->u > 2 || c->u > 2;
            for (const GpuVertex* v : {a, b, c}) torn += std::fabs(v->u - (right ? 5 - v->px : v->px)) > 1e-5f;
        }
        CHECK(std::fabs(area - 2) < 1e-4f && s.error < 1e-3f, "the sheet became %.4f square metres, %.5f m off", area, s.error);
        CHECK(torn == 0, "%d corners have another part of the picture", torn);
    }
}

void a_simpler_ball_stays_whole_and_round() {
    std::vector<GpuVertex> vertices;
    std::vector<uint32_t> indices;
    const int around = 48, up = 24;
    for (int y = 0; y <= up; ++y)
        for (int x = 0; x < around; ++x) {
            const float a = 2 * kPi * float(x) / around, h = kPi * float(y) / up;
            const float3 p = y == 0 ? float3(0, 1, 0) : y == up ? float3(0, -1, 0) : float3(std::sin(h) * std::cos(a), std::cos(h), std::sin(h) * std::sin(a));
            vertices.push_back({p.x, p.y, p.z, pack_direction(p), pack_tangent({1, 0, 0}, 1), 0, 0});
            const uint32_t v = uint32_t(y * around + x), next = uint32_t(y * around + (x + 1) % around), row = uint32_t(around);
            if (y < up) indices.insert(indices.end(), {v, next, v + row, next, next + row, v + row});
        }
    const size_t targets[] = {800, 300, 100};
    for (const bool keep_picture : {false, true}) {
        const std::vector<Simplified> levels = simplify(vertices, indices, targets, 0.2f, keep_picture);
        CHECK(levels.size() == 3, "a ball has %zu simpler versions", levels.size());
        float before = 0;
        for (size_t l = 0; l < levels.size(); ++l) {
            const Simplified& s = levels[l];
            CHECK(s.indices.size() / 3 <= targets[l] && s.error >= before, "version %zu has %zu triangles and is %.4f off", l, s.indices.size() / 3, s.error);
            before = s.error;
            std::map<std::array<float, 6>, int> edges;
            float deepest = 0;
            for (size_t i = 0; i < s.indices.size(); i += 3) {
                float3 middle(0.f);
                for (size_t c = 0; c < 3; ++c) {
                    const float3 p = place(vertices[s.indices[i + c]]), q = place(vertices[s.indices[i + (c + 1) % 3]]);
                    ++edges[{p.x, p.y, p.z, q.x, q.y, q.z}];
                    middle += p / 3;
                }
                deepest = std::max(deepest, 1 - length(middle));
            }
            int open = 0;
            for (const auto& [e, count] : edges) open += count != 1 || !edges.count({e[3], e[4], e[5], e[0], e[1], e[2]});
            CHECK(open == 0, "version %zu has %d open or doubled edges", l, open);
            CHECK(deepest < 5 * s.error + 0.01f, "version %zu dips %.4f but says %.4f", l, deepest, s.error);
        }
    }
}

}  // namespace

int main() {
    directions_survive_packing();
    a_model_loads_as_it_was_made();
    loose_cloth_says_so();
    broken_files_give_a_reason();
    clips_move_bones_and_faces();
    puppets_stay_inside_their_bounds();
    models_share_their_pictures();
    only_the_strongest_expressions_show();
    parts_with_simpler_versions_bend_on_their_own();
    a_simpler_sheet_keeps_its_rim_and_its_picture();
    a_simpler_ball_stays_whole_and_round();
    return report();
}
