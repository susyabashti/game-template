// What the app does without a window: pictures, films, measuring, and the steps of a build. tools/pictures.sh and
// tools/benchmark.sh use it.
//
//   --screenshot FILE     draws one of these:
//       --screen NAME         a screen of the game with made-up players, or "all" into a folder. --bare leaves out the interface
//       --game --keys KEYS    the game as it starts, and what somebody presses: 1:Return,4:+W,6:-W
//       --map ID              a map on its own
//       (none of these)       the engine's own plaza of plain shapes. --light-card for the card that colours are checked on
//     and for all of them
//       --look NAME           another look from content/looks, or a file
//       --phase NAME          morning, day or evening
//       --from-point X,Y,Z,X,Y,Z   from there, towards there. --view DEGREES
//       --size 1920x1200, --quality balanced|high|ultra, --scale 0.25 to 1, --motion-blur
//       --seconds N           a film, as numbered pictures. --opening puts the studio's film in front
//   --benchmark           measures the same things. --frames N, --report FILE, --load budget for a place as full as the budget allows
//   --content FOLDER      takes maps, sounds and looks from there instead of from the app
#pragma once
#import <Metal/Metal.h>

#include <string>
#include <vector>

#include "render/view.h"

namespace ge {

// Returns true if the arguments asked for any of this. `code` is then the exit code.
bool run_offscreen(const std::vector<std::string>& arguments, int& code);

std::string option(const std::vector<std::string>& arguments, const std::string& name, const std::string& fallback);
bool has_option(const std::vector<std::string>& arguments, const std::string& name);
std::string content_folder(const std::vector<std::string>& arguments);

bool save_png(id<MTLDevice> device, id<MTLTexture> texture, NSString* path);

// A steady walk through the plaza and into the tavern, the same on every run.
CameraPose tour(float progress);

}  // namespace ge
