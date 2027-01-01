// The rules: light every lamp in the yard before night falls. The wind blows some of them out again.
//
// This is everything that decides who wins. It runs on the server, sixty times a second, and it is all there is to test:
// no pictures, no sounds, no network.
#pragma once
#include <string>
#include <vector>

#include "physics/walker.h"
#include "scene/map.h"

namespace yard {

using namespace ge;
// The engine's own, which give the same on every machine, and not the system's of the same name.
using ge::acos, ge::asin, ge::atan2, ge::cos, ge::exp, ge::sin, ge::tan;

constexpr int kMostPlayers = 4;
constexpr float kEye = 1.62f;                    // Above the feet.

struct Rules {
    float day = 90;                              // Seconds until it is dark.
    float to_light = 0.7f;                       // Seconds of holding the key.
    float reach = 2.3f;                          // Metres from the eyes to the flame.
    float first_gust = 30, gusts_apart = 13;     // When the wind blows out a lamp, in seconds from the start.
    float calm = 4;                              // For so long after it was lit, no gust finds a lamp.
};

// What a player asks for in one step.
struct Input {
    uint32_t number = 0;                         // Counts up, so that the server can say which ones it has used.
    float2 move;                                 // To the right and forward, each -1 to 1.
    float yaw = 0, pitch = 0;
    bool jump = false, run = false, use = false;
};

struct Player {
    bool here = false;
    std::string name;
    Motion motion;
    float yaw = 0, pitch = 0;
    int lit = 0;                                 // How many lamps they have lit.
    int lighting = -1;                           // The lamp they are busy with.
};

struct Lamp {
    float3 at;                                   // Where its flame is.
    bool burns = false;
    float progress = 0;                          // 0 to 1, while somebody lights it.
    float age = 0;                               // Seconds since it was lit.
};

enum class Stage : uint8_t { kWaiting, kPlaying, kWon, kLost };

Gait gait();
// The shape of a player for the physics. Both the server and every player's own machine have to use the same.
const std::vector<SolidShape>& shapes();
// One step of walking. The player's own machine calls this too, so that walking never waits for the network.
MotionEvents move(Player& p, const Input& in, const Solids& solids);

class Yard {
public:
    explicit Yard(const Map& map, const Rules& rules = {}, uint32_t seed = 1);

    int join(const std::string& name);           // Their number, or -1 if all places are taken.
    void leave(int player) { players_[size_t(player)] = {}; }
    void begin();                                // A new round, for everyone who is here.
    void step(const Input (&inputs)[kMostPlayers]);

    Stage stage() const { return stage_; }
    float left() const { return left_; }         // Seconds until dark.
    const Rules& rules() const { return rules_; }
    const std::vector<Lamp>& lamps() const { return lamps_; }
    const Player& player(int n) const { return players_[size_t(n)]; }
    const Solids& solids() const { return solids_; }
    int burning() const;

private:
    void put_at_start(int player);
    void light(const Input (&inputs)[kMostPlayers]);
    void blow();

    Rules rules_;
    Solids solids_;
    std::vector<Spawn> spawns_;
    std::vector<Lamp> lamps_;
    Player players_[kMostPlayers];
    Stage stage_ = Stage::kWaiting;
    float left_ = 0, next_gust_ = 0;
    uint32_t random_;
};

// The lamp that a player would light from here, or -1. They have to be close, look at it, and have nothing in the way.
int lamp_in_reach(const Player& p, const std::vector<Lamp>& lamps, const Solids& solids, float reach);

}  // namespace yard
