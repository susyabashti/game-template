// Puts the yard on screen: the place itself, flames in the lamps, the other players, and the camera.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "effects/effects.h"
#include "input/jolts.h"
#include "play/session.h"
#include "scene/map_file.h"
#include "scene/slots.h"

namespace yard {

class YardShow {
public:
    // Fills an empty scene with everything that can ever be in it. What comes and goes has its place from the start, because a
    // renderer only learns about shapes when it is made.
    static std::unique_ptr<YardShow> create(const std::string& content, const MapFile& map, Scene& scene, std::string& error);

    // Once a frame: in the menus, or while playing.
    void menus(Scene& scene, float seconds, const Settings& settings);
    void play(Scene& scene, const Session& session, const std::vector<Event>& events, float yaw, float pitch, float seconds, const Settings& settings);
    const CameraPose& camera() const { return camera_; }
    // A lit share of the lamps for the menus and for pictures.
    void light_up(float share) { menu_share_ = share; }
    void look_from(const CameraPose& pose) { camera_ = pose, fixed_ = true; }

private:
    void flames(Scene& scene, const std::vector<Lamp>& lamps, float seconds, const Settings& settings);
    void people(Scene& scene, const Session& session, float seconds);

    std::vector<float3> lamps_;
    std::vector<float> glow_;                    // How far each lamp has come on.
    size_t first_lamp_ = 0;                      // In Scene::lights. The map may have others of its own.
    Effects effects_;
    Slots figures_, embers_;
    std::vector<Piece> figure_[kMostPlayers];    // Coat, head and hat, in each player's own colour.
    Piece ember_;
    CameraPose camera_;
    CameraShake shake_;
    float menu_share_ = 0.5f, clock_ = 0, step_ = 0;
    bool fixed_ = false;
};

// What time of day it is with so much of the day left, 1 to 0.
Phase phase_of(float left);

}  // namespace yard
