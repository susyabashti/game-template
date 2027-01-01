// The screens of this game. They show what they are told and say what the player wants. They know nothing of rules or
// drawing in 3D, so each can be looked at with made-up numbers.
#pragma once
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "rules/yard.h"
#include "ui/settings_screen.h"
#include "ui/ui.h"

namespace yard {

enum class Screen : uint8_t { kMain, kTogether, kWaiting, kSettings, kPlay, kPause, kOver };

// What the screens show of a round.
struct Hud {
    Stage stage = Stage::kPlaying;
    float left = 90, day = 90;                   // Seconds until dark, and how long all of it is.
    int burning = 0, lamps = 8;
    bool in_reach = false;                       // A lamp that can be lit is right ahead,
    float progress = 0;                          // and so much of it is done.
    struct Person {
        std::string name;
        int lit = 0;
        bool you = false;
    };
    std::vector<Person> people;
    std::string code;                            // For friends. Empty while nobody can join.
    bool best = false;                           // This was the quickest so far.
};

enum class Request : uint8_t { kPlay, kHost, kJoin, kResume, kAgain, kLeave, kSaveSettings, kCopyCode, kPaste, kQuit };

class Interface {
public:
    Interface(const Atlas& atlas, const Machine& machine, std::vector<Credit> credits);

    Settings settings;

    void handle(const InputEvent& e) { ui_.handle(e); }
    bool keeps_keys() const { return screen_ != Screen::kPlay || pages_.keeps_keys(); }  // They are for a screen, and not for walking.
    void enter_text(std::string_view text);
    void update(float seconds, float2 pixels, const Hud& hud, bool online);

    Screen screen() const { return screen_; }
    void show(Screen s);
    void notify(std::string what);
    bool wants_pointer() const { return screen_ != Screen::kPlay; }
    const Painter& painter() const { return ui_.paint; }
    Ui& ui() { return ui_; }
    std::vector<Request> take_requests() { return std::exchange(requests_, {}); }
    SpokenLine take_line();
    std::string typed;                           // The code of a friend.

private:
    static constexpr float kPanel = 520;
    void main_menu();
    void together(bool online);
    void waiting();
    void play(const Hud& hud);
    void people(const Hud& hud, Rect r);
    void pause(const Hud& hud);
    void over(const Hud& hud);
    void notices();
    bool menu_row(std::string_view icon, std::string_view label, float y, bool first = false);
    Rect dialog(float width, float height, std::string_view title, std::string_view under);
    void ask(Request r) { requests_.push_back(r); }

    Ui ui_;
    SettingsScreen pages_;
    Screen screen_ = Screen::kMain, before_settings_ = Screen::kMain;
    float since_ = 0;                            // Seconds this screen has been open.
    bool online_ = false;
    struct Notice {
        std::string what;
        float age = 0;
    };
    std::deque<Notice> notices_;
    std::vector<Request> requests_;
    std::deque<SpokenLine> lines_;
};

std::string clock_text(float seconds);           // "1:05"

}  // namespace yard
