// The Settings of every game: graphics, controls with every key to choose, sound, accessibility, and who made what.
// A game shows it like one of its own screens. New actions from add_actions() turn up in Controls by themselves.
#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "app/game.h"
#include "ui/credits.h"
#include "ui/spoken.h"
#include "ui/ui.h"

namespace ge {

// The arrow back and the title at the top of a screen. Returns true when the player goes back. `keys`: also with Escape.
bool screen_header(Ui& ui, std::string_view title, bool keys = true);

class SettingsScreen {
public:
    enum class Page : uint8_t { kGraphics, kControls, kSound, kAccessibility, kCredits, kCount };

    SettingsScreen(Ui& ui, const Machine& machine, std::string game, std::string version, std::vector<Credit> credits)
        : ui_(ui), machine_(machine), game_(std::move(game)), version_(std::move(version)), credits_(std::move(credits)) {}

    void show(Page page) { page_ = page, waiting_ = -1, list_ = {}; }
    // Draws it, once a frame. Returns true when the player leaves, and then the settings are to be saved.
    bool frame(Settings& s);
    bool keeps_keys() const { return waiting_ >= 0; }  // The next key is a new one for an action.

    std::string message;                   // Something to tell the player, in the game's own way. The game empties it.
    std::vector<SpokenLine> lines;        // To be read aloud. The same.

private:
    void row(float x, float y, float width, std::string_view label, std::string_view note, bool line = true, float height = 78, float beside = 0);
    void toggle_row(float x, float y, float width, std::string_view label, std::string_view note, bool& value, bool line = true);
    void slider_row(float x, float y, float width, std::string_view label, std::string_view note, float& value, float low, float high, float step, float track, const char* format, float shown = 1,
                    bool line = true, float height = 78);
    int choice_row(float x, float y, float width, std::string_view label, std::string_view note, const std::vector<std::string_view>& options, int value, bool line = true, float text = 15, float height = 78);
    void list_button(WidgetId id, Rect r, std::string_view label, const std::vector<std::string>& options, int& value);
    void key_row(Settings& s, float y, std::string_view label, std::vector<Action> keys, std::string_view keyboard, std::string_view pad, bool line);
    void graphics_page(Settings& s);
    void controls_page(Settings& s);
    void sound_page(Settings& s);
    void accessibility_page(Settings& s);
    void credits_page();
    void licence(const Credit& c, Rect r, bool turn_page);
    void reset(Settings& s);
    void speak(std::string text, bool at_once = false) { lines.push_back({std::move(text), at_once}); }

    Ui& ui_;
    const Machine& machine_;
    std::string game_, version_;
    std::vector<Credit> credits_;
    Page page_ = Page::kGraphics;
    int tab_ = 0;
    Action waiting_ = -1;                 // The action that waits for a new key,
    bool waiting_second_ = false;         // and whether that is one of a controller.
    struct {                              // The list of choices that is open.
        WidgetId id = 0;
        Rect at;
        std::vector<std::string> options;
        int* value = nullptr;
        float opened = 0;
    } list_;
    struct Reading {                      // The Credits page.
        int credit = 0;
        float list = 0, list_to = 0, at = 0, to = 0;
        const Credit* laid_out = nullptr;
        float size = 0, height = 0;
        struct Line {
            float down;
            std::string_view text;
        };
        std::vector<Line> lines;
    } reading_;
};

}  // namespace ge
