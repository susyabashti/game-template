// The one door between a game and the machine it runs on. A platform opens a window, draws what scene(), camera() and
// painter() hold, passes on keys and sound, and knows nothing else. So a new game never changes a platform, and a new
// platform never changes a game. It also lets a whole game run in a test, without any screen.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "input/controls.h"
#include "input/jolts.h"
#include "net/link.h"
#include "render/view.h"
#include "scene/scene.h"
#include "ui/atlas.h"
#include "ui/draw.h"
#include "ui/settings.h"
#include "ui/spoken.h"

namespace ge {

// What the platform knows about the machine.
struct Machine {
    std::string chip = "computer";       // "M3 Max"
    std::string player = "Player";       // The first name of whoever is signed in.
    int displays_hz = 60;
    int frames_a_second = 0;             // Drawn just now. 0 until it is known.
    bool display_is_bright = false;      // It can show more than white.
    bool can_make_frames = false;        // It can make pictures in between those that are drawn.
    bool reads_aloud = false;            // A voice is reading something just now, so music makes room.
};

// How to reach players on other machines. Without one of these the game plays on its own.
struct Online {
    // Opens this machine to so many guests. `code` is what they have to enter.
    std::function<std::unique_ptr<ServerLink>(int guests, std::string& code, std::string& error)> host;
    std::function<std::unique_ptr<ClientLink>(const std::string& code, std::string& error)> join;
};

class Game {
public:
    virtual ~Game() = default;

    // --- What to draw. Apart from render(), everything is called on the main thread.
    // The world of this moment. Another object, such as the next map, needs a renderer of its own. That takes a while,
    // and until it is there the old one stays on screen. on_show() tells the game when it is there. Until then the game
    // leaves the new one as it is, because another thread is reading it.
    virtual std::shared_ptr<Scene> scene() = 0;
    virtual void on_show(const Scene&) {}
    // Every place of the game as it is at first. The build works out the light of each, so that nobody waits for it later.
    virtual std::vector<std::shared_ptr<Scene>> places() { return {scene()}; }
    virtual const CameraPose& camera() const = 0;
    virtual const Painter& painter() const = 0;                  // The interface, on top of it.
    virtual std::vector<std::string> pictures() const { return {}; }  // Files in the content folder for Painter::picture(1), (2) and so on.

    // --- What happens.
    virtual void handle(const InputEvent& e) = 0;
    virtual void enter_text(std::string_view text) = 0;          // Letters as the player's own keyboard makes them, or pasted text.
    virtual void set_pad_brand(PadBrand brand) = 0;
    virtual void update(float seconds, float2 pixels) = 0;       // Once a frame, before it is drawn.
    virtual bool wants_pointer() const = 0;                      // If not, the mouse turns the camera.
    virtual bool playing() const = 0;                            // A round is going on, so the machine must not fall asleep.
    virtual bool covered() const { return false; }               // The interface hides the world, so it can be drawn with less.

    // --- What it has for the machine.
    virtual Settings& settings() = 0;
    virtual Machine& machine() = 0;
    virtual void go_online(Online online) = 0;
    enum class Ask { kSaveSettings, kQuit, kCopy, kPaste };
    virtual std::vector<Ask> take_asks() = 0;                    // Since the last time.
    virtual std::string to_copy() const { return {}; }           // For kCopy.
    virtual SpokenLine take_line() = 0;                          // For the voice that reads menus aloud.
    virtual Motors motors() const = 0;                           // How a controller vibrates.
    // Fills `frames` pairs of left and right samples, 48,000 a second. Called from the system's own sound thread.
    virtual void render(float* out, int frames) = 0;
    virtual std::string problem() const { return {}; }           // Something is missing that the game can do without, such as sounds.

    // --- For looking at it. Each name is a moment of the game with made-up players, for pictures and for approval.
    virtual std::vector<std::string> screens() const = 0;
    virtual bool show_screen(std::string_view name) = 0;
};

// Every game has one of these, in game/. Can be called on any thread. Null on failure, and `error` says why.
std::unique_ptr<Game> make_game(const std::string& content, const Atlas& atlas, std::string& error);

}  // namespace ge
