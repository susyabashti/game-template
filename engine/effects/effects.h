// Everything that is only for show and never lasts: dust, sparks, sparkles, splashes, flames, smoke and short lights.
//
// The functions are ready-made effects. For one of your own, fill a Mote and add() it: every number of it is explained
// below, and the page of effects (art/effects) shows what each kind looks like.
#pragma once
#include <functional>
#include <vector>

#include "effects/smoke.h"
#include "physics/solids.h"
#include "render/sprites.h"
#include "scene/scene.h"

namespace ge {

class Effects {
public:
    // How far light gets in a direction before a wall, up to `length`, and which way that wall faces: Solids::light().
    // Without it, flashes shine through everything and smoke goes through walls.
    using Walls = std::function<float(float3 from, float3 direction, float length, float3& normal)>;

    Effects();

    // One see-through square on its way through its life.
    struct Mote {
        int kind = GE_SPRITE_PUFF;
        float3 at, velocity, along = {0, 1, 0};
        float3 colour = {1, 1, 1}, glow;
        float opacity = 1, softness = 0.2f;
        float from = 0.1f, to = 0.1f;   // Half its width, at birth and once grown.
        float grown = 0.3f;             // The part of its life it grows for.
        float length = 0;               // Half its length, for those that follow a direction. 0 follows its speed.
        float drag = 0, fall = 0;       // Air resistance, and metres per second squared downwards.
        float curl = 0;                 // How much the air carries it about.
        float wears_from = 0.3f;        // The part of its life when it starts to wear away.
        float twinkle = 0;              // Flickers this many times a second.
        float age = 0, life = 1, seed = 0, turn = 0, spin = 0, floor = -1000;
        enum Lands : uint8_t { kInASpot, kInARing, kInNothing } lands = kInASpot;  // What a drop leaves where it falls.
    };
    void add(Mote m);
    // A short light. `from` is a place that is surely not inside a wall, and the light stops where one is in between.
    // `most` is what it may give a surface right in front of it, see GpuFlash.
    void light(float3 at, float3 from, float3 colour, float reach, float life, float most = 1);
    void smoke(const SmokeBurst& b) { bursts_.push_back(b); }

    // --- Ready to use. `floor` is the height of the ground below.
    // Sparkles that fly outwards from a shape, `reach` from its middle on each side.
    void sparkle(float3 middle, float3 reach, float3 colour, int count = 14, float size = 0.08f, float speed = 1.5f, float life = 0.6f);
    void puff(float3 at, float size, float3 colour, int count = 6);
    // Call every frame for as long as it burns.
    void flame(float3 at, float size, float3 colour, float seconds);
    void drops(float3 at, float3 way, float spread, int count, float size, float speed, float3 colour, float floor);
    // Something hits this material hard: dust, and sparks from metal and stone.
    void strike(float3 at, float3 normal, Material material);
    // An explosion. `softened` is for players who chose "Soften flashes".
    void bang(float3 at, float floor, bool softened = false);
    // Somebody lands. `strength` runs from 0 to 1. `room` is how far the water reaches from there.
    void land(float3 at, float radius, float strength, Material ground, float room = 10);
    void splash(float3 at, float radius, float strength, float room = 10);
    // A little of the dust that a sliding body tears loose. Call it over and over on the way.
    void scrape(float3 at, float3 velocity, Material ground);
    // Someone walks through smoke and stirs it.
    void stir(float3 at, float radius, float3 velocity) { smoke_.stir(at, radius, velocity); }

    void clear();
    void update(Scene& scene, float seconds, const Walls& walls = {});
    int sprites() const { return int(motes_.size()); }

private:
    struct Light {
        float3 at, from, colour;
        float reach = 5, age = 0, life = 0.05f, most = 1;
        GpuFlash flash = {};  // What the shaders get.
    };

    float random(float from, float to);
    float3 random_direction();
    float3 random_colour_near(float3 colour, float by);
    void spill(float3 at, float size, float3 colour, float life);
    void find_walls(Light& l, const Walls& walls);
    void begin(const SmokeBurst& b, const Walls& walls);
    void move(Mote& m, float seconds);

    std::vector<Mote> motes_, born_;
    std::vector<Light> lights_;
    std::vector<SmokeBurst> bursts_;  // They begin with the next update.
    Smoke smoke_;
    float clock_ = 0, owed_ = 0;
    uint32_t state_ = 0x2545F491u;
};

}  // namespace ge
