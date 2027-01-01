// Everything between the game and this Mac apart from the window: letters and pictures on the graphics chip, where settings
// are kept, sound, the voice that reads aloud, vibration and the clipboard. The window and the tools that take pictures
// both use it. docs/architecture/overview.md shows where it sits.
#pragma once
#import <Metal/Metal.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#import "app/pad_rumble.h"
#import "audio/sound_output.h"
#import "audio/system_voice.h"
#import "metal/ui_renderer.h"
#include "app/game.h"

namespace ge {

class Host {
public:
    // Makes the game and everything it is drawn with. Takes a while, and can be called on any thread.
    static std::unique_ptr<Host> create(id<MTLDevice> device, MTLPixelFormat output, const std::string& content, std::string& error);
    ~Host();

    Game& game() { return *game_; }
    Overlay* overlay() { return drawing_.get(); }

    // Settings are kept between launches from here on. New ones suit how the player likes the rest of their Mac.
    void keep_settings();
    void save_settings() const;
    static Settings saved_settings();

    // Lets the game be heard. Without `aloud` everything runs as usual and only silence reaches the speakers, for the
    // tests. The tools that take pictures never call this.
    void start_sound(bool aloud);
    std::atomic<bool> hushed{false};         // Something else has a sound of its own just now, such as the opening.
    bool can_be_heard() const { return output_ != nullptr; }
    float loudest_sound() { return loudest_.exchange(0); }  // Since the last time, 0 to 1.

    // One frame of the game, and then whatever it asked for.
    void update(float seconds, float2 pixels);
    std::function<void()> quit;              // Called when the player chooses Quit.

private:
    void answer(Game::Ask ask);

    NSData* atlas_bytes_;
    Atlas atlas_;
    std::unique_ptr<UiRenderer> drawing_;
    std::unique_ptr<Game> game_;
    PadRumble pad_rumble_;
    bool saves_ = false, aloud_ = false;
    std::atomic<float> loudest_{0};
    std::unique_ptr<SystemVoice> voice_;     // Once there is something to read aloud.
    std::unique_ptr<SoundOutput> output_;    // Last, so that it is gone before what it plays.
};

// The renderer for the world that the game shows, and the next one while that is being made.
class Stage {
public:
    Stage(id<MTLDevice> device, MTLPixelFormat output, Overlay* overlay) : device_(device), output_(output), overlay_(overlay) {}
    // Waits until the first world can be drawn. Can be called on any thread.
    bool open(std::shared_ptr<Scene> scene, std::string& error);
    // Once a frame. Begins on a renderer if this is another world. True when the one on show has just changed.
    bool want(const std::shared_ptr<Scene>& scene);

    Scene& scene() { return *now_->scene; }
    Renderer& renderer() { return *now_->renderer; }
    std::string take_problem() { return std::exchange(problem_, {}); }

private:
    struct World {
        std::shared_ptr<Scene> scene;
        std::unique_ptr<Renderer> renderer;
        std::string error;
    };
    static std::shared_ptr<World> make(id<MTLDevice> device, MTLPixelFormat output, std::shared_ptr<Scene> scene);

    id<MTLDevice> device_;
    MTLPixelFormat output_;
    Overlay* overlay_;
    std::shared_ptr<World> now_;
    std::shared_ptr<Scene> coming_;          // What a renderer is being made for.
    std::shared_ptr<std::atomic<bool>> done_;
    std::shared_ptr<std::shared_ptr<World>> made_;
    std::string problem_;
};

}  // namespace ge
