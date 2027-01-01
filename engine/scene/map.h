// What the rules of a game need to know about a place. Nothing here is about looks.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "physics/solids.h"

namespace ge {

// Where a player starts.
struct Spawn {
    float3 at;
    float yaw = 0;
    std::string side;      // For games with teams.
};

// A place the game has a use for, such as where a lamp, a prize or an enemy may stand. What a tag means is up to the game.
struct Spot {
    std::string tag;
    float3 at;
    float yaw = 0;         // Radians.
};

struct Map {
    std::string id;            // The name of its folder in content/maps.
    std::string name;          // As players see it.
    std::vector<StaticSolid> solids;
    std::vector<int> undrawn;  // Solids the greybox scene does not already show, by index.
    std::vector<Water> waters;
    std::vector<Spot> spots;
    std::vector<Spawn> spawns;
    float3 lo, hi;             // Everything happens inside this box.
    std::shared_ptr<const void> original;  // What load_map() read. While somebody has it, all who load this map share its hulls.
};

}  // namespace ge
