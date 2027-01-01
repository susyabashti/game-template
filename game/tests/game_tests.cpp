// The whole game without a screen: every picture it can show, a round from the menu to the end, and its sound.
#include <chrono>
#include <cmath>
#include <thread>
#include <fstream>
#include <iterator>

#include "app/game.h"
#include "check.h"
#include "ui/atlas.h"

using namespace ge;

namespace {

Atlas load_atlas() {
    std::ifstream file(GE_UI_ATLAS, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
    Atlas atlas;
    std::string error;
    CHECK(atlas.read(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), error), "%s", error.c_str());
    return atlas;
}

struct App {
    Atlas atlas = load_atlas();
    std::string error;
    std::unique_ptr<Game> game = make_game(GE_CONTENT, atlas, error);
    void run(float seconds) {
        for (int i = 0; i < int(seconds * 60); ++i) game->update(1 / 60.f, {1440, 900});
    }
    void press(Key key) {
        game->handle({.what = InputEvent::What::kPress, .key = key});
        run(0.05f);
        game->handle({.what = InputEvent::What::kRelease, .key = key});
        run(0.4f);
    }
};

void every_screen(App& app) {
    for (const std::string& name : app.game->screens()) {
        CHECK(app.game->show_screen(name), "there is no screen %s", name.c_str());
        app.run(1);
        CHECK(app.game->problem().empty(), "%s: %s", name.c_str(), app.game->problem().c_str());
        CHECK(app.game->scene() && !app.game->scene()->instances.empty(), "%s shows no place", name.c_str());
        CHECK(!app.game->painter().shapes().empty(), "%s draws nothing", name.c_str());
    }
    CHECK(!app.game->show_screen("no such screen"), "an unknown screen is refused");
}

void from_menu_to_end() {
    App app;
    if (!app.game) return;
    app.run(1);
    CHECK(app.game->wants_pointer() && !app.game->playing(), "it starts with the menu");
    app.press(Key::kReturn);                     // Play is the first button.
    app.run(1);
    CHECK(app.game->playing(), "a round has begun");
    const float3 start = app.game->camera().position;
    app.game->handle({.what = InputEvent::What::kPress, .key = Key::kW});
    app.run(1);
    app.game->handle({.what = InputEvent::What::kRelease, .key = Key::kW});
    CHECK(length(app.game->camera().position - start) > 1.5f, "W walks forward");
    app.press(Key::kEscape);
    CHECK(app.game->wants_pointer(), "Escape opens the pause screen");
    app.press(Key::kEscape);
    CHECK(!app.game->wants_pointer(), "and closes it");
    app.run(95);
    CHECK(app.game->wants_pointer(), "after the last second the end is shown");
    app.press(Key::kReturn);
    app.run(1);
    CHECK(app.game->playing() && !app.game->wants_pointer(), "and another round begins");
}

void sound(App& app) {
    std::vector<float> out(2 * 480);
    app.game->show_screen("main");
    float loudest = 0;
    for (int i = 0; i < 6000 && loudest < 0.01f; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));  // Sounds are read in the background.
        app.game->update(0.01f, {1440, 900});
        app.game->render(out.data(), 480);
        for (const float v : out) {
            CHECK(std::isfinite(v), "a broken sample");
            loudest = max(loudest, std::fabs(v));
        }
    }
    CHECK(loudest > 0.005f && loudest <= 1, "the menu's music peaks at %.3f", double(loudest));
}

}  // namespace

int main() {
    App app;
    CHECK(app.game, "%s", app.error.c_str());
    if (!app.game) return report();
    every_screen(app);
    sound(app);
    from_menu_to_end();
    return report();
}
