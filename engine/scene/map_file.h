// Reads a map's map.json: everything about a place that is not its shapes. The match server reads only
// this. docs/architecture/content-pipeline.md describes the file.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "scene/map.h"

namespace ge {

constexpr int kMostLamps = 32;       // In one map.

struct MapLamp {
    float3 at;
    float radius = 0;     // Metres. Nothing beyond it is lit.
    float3 colour;        // Linear.
    float strength = 1;   // 1 is a wall lantern.
    bool flicker = false; // Like a flame.
};

// A part of the map that sounds different, such as indoors. The first one that holds a point wins.
struct MapZone {
    std::string name, sound;
    float3 lo, hi;
};

// Something that can be heard all the time from one place, such as a fountain.
struct MapSound {
    std::string sound;
    float3 at;
};

// The colours of the sky as they reach the screen: overhead, low down, and at the horizon.
struct MapSky {
    float3 top, low, haze;
};

struct MapFile {
    Map rules;
    float sun_heading = 157;         // Degrees, clockwise from north (-Z) seen from above.
    std::optional<MapSky> sky;       // Without one, the blue sky that the maps share.
    std::vector<MapLamp> lamps;
    float3 reflection_at;            // Where the picture that shiny things reflect is taken. The middle of the map, unless the file says.
    float3 reflection_lo, reflection_hi;  // The open space around it.
    std::vector<MapZone> zones;
    std::vector<MapSound> sounds;
};

// On failure returns false, and `error` says which part of the file is wrong.
// `id` is the folder it is in.
bool read_map(std::string_view text, const std::string& id, MapFile& out, std::string& error);

// By the names that the files use, such as "wood".
bool find_material(std::string_view name, Material& out);

// The same from content/maps. `content` is the content folder.
bool load_map(const std::string& content, const std::string& id, MapFile& out, std::string& error);
// The ids of all maps there, in the order of the alphabet.
std::vector<std::string> list_maps(const std::string& content);

// A number that differs when anything the rules use differs, so that both ends of a connection can tell
// that they have the same map.
uint32_t fingerprint(const Map& map);

}  // namespace ge
