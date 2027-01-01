// Checks the parts of every interface without a screen: keys, settings, letters, widgets and the words for reading aloud.
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "check.h"
#include "input/controls.h"
#include "ui/credits.h"
#include "ui/settings.h"
#include "ui/spoken.h"
#include "ui/theme.h"
#include "ui/ui.h"

using namespace ge;

namespace {

constexpr float kFrame = 1.f / 60;
Atlas atlas;

// What a game would add. The first two can share a key, because no player is both.
enum : Action { kFire = action::kFirstOfGame, kHide, kDraw };
void add_some_actions() {
    add_actions({{"fire", "Fire", {Key::kMouseLeft, Key::kNone, Key::kPadR2}, "Seeker", 0b01},
                 {"hide", "Hide", {Key::kMouseLeft, Key::kNone, Key::kPadR2}, "Hider", 0b10, true},
                 {"draw", "Draw", {Key::kF, Key::kNone, Key::kPadTop}}});
}

void settings_survive_saving() {
    Settings s, back;
    s.field_of_view = 104, s.quality = Settings::kUltra, s.text_size = 2, s.tuning.mouse_speed = 7.5f, s.tuning.flip_vertical = true, s.solid_panels = true, s.volume = 0.35f;
    s.of_game["best-time"] = "82.5 seconds";
    rebind(s.bindings, kDraw, Key::kT);
    read_text(to_text(s), back);
    CHECK(to_text(s) == to_text(back), "%s", to_text(back).c_str());
    CHECK(back.field_of_view == 104 && back.bindings[size_t(kDraw)].keyboard == Key::kT && back.of_game["best-time"] == "82.5 seconds", "read back");
    // A damaged file never breaks the game.
    const std::string whole = to_text(s);
    for (size_t cut = 0; cut < whole.size(); cut += 7) read_text(whole.substr(cut), back);
    read_text("field-of-view 9999\nkey nobody 1 2 3\nkey draw 99999 0 0\nnonsense\n\xFF\xFE", back);
    CHECK(back.field_of_view <= 110 && back.bindings[size_t(kDraw)].keyboard == Key::kT, "kept within limits");
}

void keys_never_clash() {
    Bindings b = standard_bindings();
    const Key use = b[action::kUse].keyboard;
    CHECK(rebind(b, kDraw, use) == action::kUse, "Draw takes the key from Use");
    CHECK(b[size_t(kDraw)].keyboard == use && b[action::kUse].keyboard != use, "only one has it");
    CHECK(rebind(b, kDraw, Key::kEscape) == action::kPause && b[size_t(kDraw)].keyboard == use, "Escape always pauses");
    const Key left = b[size_t(kFire)].keyboard;
    CHECK(rebind(b, kHide, left) == -1 && b[size_t(kFire)].keyboard == left, "two roles can share a key");
    const auto& all = actions();
    for (size_t i = 0; i < all.size(); ++i)
        for (size_t j = i + 1; j < all.size(); ++j) {
            if (!(all[i].roles & all[j].roles)) continue;
            for (Key a : {all[i].keys.keyboard, all[i].keys.second})
                for (Key c : {all[j].keys.keyboard, all[j].keys.second}) CHECK(a == Key::kNone || a != c, "%s and %s", all[i].name, all[j].name);
        }
}

void a_role_only_does_what_it_can() {
    ControlReader r;
    r.handle({.what = InputEvent::What::kPress, .key = Key::kMouseLeft});
    const ControlState seeker = r.take(kFrame, 0b01);
    CHECK(seeker.is_pressed(kFire) && !seeker.is_held(kHide), "a seeker hides");
    CHECK(r.take(kFrame, 0b10).is_held(kHide), "a hider does not hide");
    r.let_go();
    r.tuning.press_once = true;
    r.handle({.what = InputEvent::What::kPress, .key = Key::kMouseLeft}), r.handle({.what = InputEvent::What::kRelease, .key = Key::kMouseLeft});
    r.take(kFrame, 0b10);
    CHECK(r.take(kFrame, 0b10).is_held(kHide), "pressing once does not last");
}

// A key pressed and let go between two frames still counts, once.
void quick_presses_count() {
    ControlReader r;
    const Key jump = r.bindings[size_t(action::kJump)].keyboard;
    r.handle({.what = InputEvent::What::kPress, .key = jump});
    r.handle({.what = InputEvent::What::kRelease, .key = jump});
    CHECK(r.take(kFrame).is_pressed(action::kJump), "seen");
    CHECK(!r.take(kFrame).is_pressed(action::kJump), "only once");
    r.handle({.what = InputEvent::What::kPress, .key = r.bindings[size_t(action::kForward)].keyboard});
    CHECK(r.take(kFrame).move.y == 1, "walking");
    r.handle({.what = InputEvent::What::kLoseFocus});
    CHECK(r.take(kFrame).move.y == 0, "stops when another app comes to the front");
}

// Sprint runs while it is held. Pressed twice in a row it goes on by itself until the next press.
void pressing_run_twice_keeps_running() {
    ControlReader r;
    const Key run = r.bindings[size_t(action::kSprint)].keyboard, pad = r.bindings[size_t(action::kSprint)].pad, ahead = r.bindings[size_t(action::kForward)].keyboard;
    const auto down = [&](Key k) { r.handle({.what = InputEvent::What::kPress, .key = k}); };
    const auto up = [&](Key k) { r.handle({.what = InputEvent::What::kRelease, .key = k}); };
    const auto runs = [&](int frames = 1) {
        bool all = true;
        for (int i = 0; i < frames; ++i) all = r.take(kFrame).is_held(action::kSprint) && all;
        return all;
    };
    const int soon = int(0.1f / kFrame), later = int(1 / kFrame);
    down(ahead);
    down(run);
    CHECK(runs(later), "runs while it is held");
    up(run);
    CHECK(!runs(), "and stops with the key");
    r.take(1);
    down(run), runs(soon), up(run), runs(soon), down(run);
    CHECK(runs(soon), "runs from the second press on");
    up(run);
    CHECK(runs(later), "and goes on without the key");
    up(ahead), runs(later), down(ahead);
    CHECK(runs(later), "also after standing still");
    down(run);
    CHECK(!runs(later), "stops with the next press, even if that is held");
    up(run), r.take(1);
    down(run), runs(soon), up(run), runs(later), down(run), runs(soon), up(run);
    CHECK(!runs(), "two slow presses are only two presses");
    r.take(1);
    for (int i = 0; i < 2; ++i) down(run), runs(soon), up(run), runs(soon);
    CHECK(runs(), "running on again");
    r.crouches(true);
    CHECK(!runs(), "crouching ends it");
    for (int i = 0; i < 2; ++i) down(run), runs(soon), up(run), runs(soon);
    CHECK(runs(), "but does not keep it from starting again");
    r.let_go();
    CHECK(!runs(), "a menu ends it");
    // On a controller one press is enough, and it ends when the stick is let go.
    up(ahead), r.take(1);
    r.handle({.what = InputEvent::What::kSticks, .at = {0, 1}});
    down(pad), runs(), up(pad);
    CHECK(runs(later), "one press of the stick runs on");
    r.handle({.what = InputEvent::What::kSticks});
    runs(2);
    r.handle({.what = InputEvent::What::kSticks, .at = {0, 1}});
    CHECK(!runs(), "it does not end with the stick");
}

void signs_become_words() {
    const std::pair<const char*, const char*> lines[] = {
        {"6 v 6, first to 4", "6 versus 6, first to 4"}, {"3 – 2", "3 to 2"}, {"85%", "85 percent"}, {"95°", "95 degrees"}, {"Hidden for 9:58", "Hidden for 9 minutes 58 seconds"}, {"in 1:00", "in 1 minute"}, {"“Hello”", "Hello"}, {"MP5: 30 rounds", "MP5: 30 rounds"}};
    for (const auto& [shown, spoken] : lines) CHECK(for_the_ear(shown) == spoken, "'%s' sounds like '%s'", shown, for_the_ear(shown).c_str());
    const std::pair<const char*, const char*> keys[] = {{"↑ ↓", "up and down"}, {"1 2 3", "1, 2 and 3"}, {"Esc", "Escape"}, {"Right stick", "Right stick"}, {"pad-cross", "Cross"}, {"/", "slash"}, {"L1 R1", "L1 and R1"}};
    for (const auto& [shown, spoken] : keys) CHECK(spoken_key(shown) == spoken, "the key '%s' sounds like '%s'", shown, spoken_key(shown).c_str());
}

// Whatever others made comes with its licence, and all of it can be written on the screen.
void licences_are_complete() {
    std::string error;
    const std::vector<Credit> credits = read_credits(GE_CONTENT, error);
    CHECK(error.empty(), "%s", error.c_str());
    std::set<std::string> names;
    for (const Credit& c : credits) {
        CHECK(names.insert(c.name).second && !c.group.empty() && !c.by.empty() && !c.use.empty() && !c.licence.empty() && !c.url.empty(), "something is missing or double for %s", c.name.c_str());
        // Only what is in the public domain may do without a text.
        const bool free = c.licence.find("ublic domain") != std::string::npos;
        std::string text;
        for (const std::string& paragraph : c.text) text += paragraph + "\n";
        CHECK(free ? c.text.size() == 2 && !c.text[0].empty() : text.size() > 500, "the licence of %s has %zu letters", c.name.c_str(), text.size());
        for (const std::string& t : {c.name, c.by, c.use, c.licence, c.in_short, c.url, text})
            for (size_t at = 0; at < t.size();) {
                const uint32_t letter = next_character(t, at);
                CHECK(letter == ' ' || letter == '\n' || atlas.has(Font::kBody, letter), "%s needs character %u", c.name.c_str(), letter);
            }
    }
    CHECK(!credits.empty(), "nobody is named");
}

void every_letter_is_there() {
    const auto check = [](std::string_view s) {
        for (size_t at = 0; at < s.size();) {
            const uint32_t c = next_character(s, at);
            for (size_t f = 0; f < kFontCount; ++f) CHECK(c == ' ' || atlas.has(Font(f), c), "'%.*s' needs character %u in font %zu", int(s.size()), s.data(), c, f);
        }
    };
    for (const ActionInfo& a : actions()) check(a.name), check(a.group);
}

// Three buttons and a slider, used with the pointer, the keys and a controller.
void widgets_can_be_used_in_every_way() {
    Ui ui(atlas);
    float value = 5;
    int used = -1;
    const auto frame = [&] {
        used = -1;
        ui.begin(kFrame, {1440, 900});
        ui.focus_first(Ui::id("button", 0));
        for (int i = 0; i < 3; ++i)
            if (ui.button(Ui::id("button", i), {100, 100 + 100 * float(i), 300, 64}, "Play")) used = i;
        value = ui.slider(Ui::id("slider"), {100, 420, 300, 20}, value, 0, 10, 1);
        ui.end();
    };
    const auto press = [&](Key k) {
        ui.handle({.what = InputEvent::What::kPress, .key = k}), ui.handle({.what = InputEvent::What::kRelease, .key = k});
        int hit = -1;
        for (int i = 0; i < 3; ++i) frame(), hit = max(hit, used);
        return hit;
    };
    frame();
    ui.handle({.what = InputEvent::What::kPointer, .at = {200, 230}});
    frame();
    CHECK(press(Key::kMouseLeft) == 1, "a click does not press the second button");
    press(Key::kDown);
    CHECK(press(Key::kReturn) >= 0, "the keys do not reach a button");
    for (int i = 0; i < 4; ++i) press(Key::kDown);
    const float before = value;
    press(Key::kRight);
    CHECK(value == before + 1, "the slider went from %g to %g", before, value);
    for (int i = 0; i < 5; ++i) press(Key::kPadUp);
    CHECK(press(Key::kPadBottom) == 0, "a controller does not reach the first button");
    ui.reads = true;
    press(Key::kDown);
    std::string words;
    for (int i = 0; i < 60 && words.empty(); ++i) frame(), words = ui.take_words();
    CHECK(words.find("Play") != std::string::npos, "a button is read aloud as '%s'", words.c_str());
}

}  // namespace

int main() {
    std::string error;
    std::ifstream in(GE_UI_ATLAS, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
    if (!atlas.read(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), error)) return std::printf("%s\n", error.c_str()), 1;
    add_some_actions();
    settings_survive_saving();
    keys_never_clash();
    a_role_only_does_what_it_can();
    quick_presses_count();
    pressing_run_twice_keeps_running();
    signs_become_words();
    licences_are_complete();
    every_letter_is_there();
    widgets_can_be_used_in_every_way();
    return report();
}
