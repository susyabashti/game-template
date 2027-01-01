#include "ui/interface.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#ifndef GAME_NAME
#define GAME_NAME "Game"
#define GAME_VERSION "0"
#endif

namespace yard {

using namespace theme;

namespace {

TextStyle big(float size, Colour c = kPaper) {
    TextStyle t = display(size, c);
    t.drop = 3;
    t.shadow = {0, 16, kInk.with(0.5f)};
    return t;
}

constexpr Rect kWhole{0, 0, kWidth, kHeight};

}  // namespace

std::string clock_text(float seconds) {
    const int s = int(std::ceil(max(seconds, 0.f)));
    char text[16];
    std::snprintf(text, sizeof text, "%d:%02d", s / 60, s % 60);
    return text;
}

Interface::Interface(const Atlas& atlas, const Machine& machine, std::vector<Credit> credits) : ui_(atlas), pages_(ui_, machine, GAME_NAME, GAME_VERSION, std::move(credits)) {}

void Interface::show(Screen s) {
    if (s == screen_) return;
    if (s == Screen::kSettings) before_settings_ = screen_, pages_.show(SettingsScreen::Page::kGraphics);
    screen_ = s, since_ = 0;
    ui_.forget_focus(), ui_.forget_words();
}

void Interface::notify(std::string what) {
    if (notices_.size() == 3) notices_.pop_front();
    lines_.push_back({what});
    notices_.push_back({std::move(what)});
    ui_.cue(Cue::kMessage);
}

void Interface::enter_text(std::string_view text) {
    if (screen_ != Screen::kTogether) return;
    for (const char c : text) {
        if ((c == '\b' || c == 127) && !typed.empty()) typed.pop_back();
        else if (std::isalnum(static_cast<unsigned char>(c)) && typed.size() < 24) typed.push_back(char(std::toupper(static_cast<unsigned char>(c))));
    }
}

SpokenLine Interface::take_line() {
    std::string words = ui_.take_words();
    if (!settings.read_aloud) return lines_.clear(), SpokenLine{};
    if (!words.empty()) return {for_the_ear(words), true};
    if (lines_.empty()) return {};
    SpokenLine line = std::move(lines_.front());
    lines_.pop_front();
    return line;
}

// --- Parts ---

bool Interface::menu_row(std::string_view icon, std::string_view label, float y, bool first) {
    Painter& p = ui_.paint;
    const TextStyle t = big(32);
    const WidgetId id = Ui::id(label);
    const Rect r{64, y, 66 + p.measure(label, t) + 20, 56};
    const Press press = ui_.press(id, r);
    if (first) ui_.focus_first(id);
    ui_.focus_ring(r.grown(-6), 14, press.focus);
    const float nudge = ui_.calm ? 0 : 4 * press.hover;
    p.fill({r.x + 6 + nudge, y + 6, 44, 44}, mix(kInk.with(0.55f), kSun, press.hover), 14);
    p.icon(icon, {r.x + 16 + nudge, y + 16, 24, 24}, mix(kPaper, kInk, press.hover));
    p.text(label, r.x + 66 + nudge, y + 9 + max(press.raise, 0.f) * 0.5f, t);
    ui_.name(id, label), ui_.kind(id, "button");
    return press.clicked;
}

Rect Interface::dialog(float width, float height, std::string_view title, std::string_view under) {
    Painter& p = ui_.paint;
    const float in = ease_out(since_ / kPanelIn);
    p.veil(kInk.with(0.38f * in), 14 * in);
    const Rect r = around({kWidth * 0.5f, kHeight * 0.5f + (ui_.calm ? 0 : 14 * (1 - in))}, width, height);
    ui_.paper(r);
    p.text(title, kWidth * 0.5f, r.y + 34, display(40).at(Align::kCentre));
    if (!under.empty()) p.text(under, kWidth * 0.5f, r.y + 88, body(18, kMute).at(Align::kCentre));
    return r;
}

void Interface::notices() {
    Painter& p = ui_.paint;
    float y = 780;
    for (size_t i = notices_.size(); i-- > 0;) {
        Notice& n = notices_[i];
        n.age += ui_.seconds();
        const float seen = min(ease_out(n.age / 0.2f), saturate((4.5f - n.age) / 0.4f));
        p.push_opacity(seen);
        const float w = p.measure(n.what, body(18, kPaper)) + 44;
        ui_.smoke({40, y, w, 46}, 15, 0.62f);
        p.text(n.what, 62, y + 11.5f, body(18, kPaper));
        p.pop();
        y -= 54;
    }
    while (!notices_.empty() && notices_.front().age > 4.5f) notices_.pop_front();
}

// --- Screens ---

void Interface::main_menu() {
    Painter& p = ui_.paint;
    p.box({0, 0, 760, kHeight}, {.fill = kInk.with(0.62f), .fill_low = kInk.with(0), .sideways = true, .smooth = true});
    p.text(GAME_NAME, 64, 118, big(92, kSun));
    p.text("Light every lamp before night falls.", 70, 226, Ui::on_scene(22));
    if (menu_row("play", "Play", 320, true)) ask(Request::kPlay);
    if (menu_row("party", "Play together", 388)) show(Screen::kTogether);
    if (menu_row("settings", "Settings", 456)) show(Screen::kSettings);
    if (menu_row("leave", "Quit", 524)) ask(Request::kQuit);
    ui_.hints(64, 842, {{"↑ ↓", "↑ ↓", "Move"}, {"Return", "pad-cross", "Select"}});
}

void Interface::together(bool online) {
    Painter& p = ui_.paint;
    const Rect r = dialog(620, 430, "Play together", "Up to four people can light one yard.");
    const float x = r.x + 50, w = r.w - 100;
    const WidgetId host = Ui::id("host");
    ui_.focus_first(host);
    if (ui_.button(host, {x, r.y + 138, w, 64}, "Open my yard to friends", {.kind = ButtonKind::kMain, .enabled = online})) ask(Request::kHost);
    p.text("Or enter the code of a friend", x, r.y + 234, body(16, kMute));
    const Rect field{x, r.y + 260, w - 136, 58};
    p.box(field, {.fill = kWell, .radius = 16, .line = 3});
    std::string shown;
    for (size_t i = 0; i < typed.size(); ++i) shown += (i && i % 4 == 0 ? "-" : "") + std::string(1, typed[i]);
    if (typed.empty()) ui_.text_within("K7QF-2MXA-…", field.x + 20, field.y + 18, field.w - 40, body(18, kMute.with(0.6f)));
    else ui_.text_within(shown, field.x + 20, field.y + 16, field.w - 40, body(20));
    if (ui_.button(Ui::id("paste"), {field.right() + 16, field.y, 120, 58}, "Paste", {.text = 20, .radius = 16})) ask(Request::kPaste);
    if (ui_.button(Ui::id("join"), {x, r.y + 342, w, 56}, "Join", {.text = 22, .enabled = online && typed.size() == 24})) ask(Request::kJoin);
    if (ui_.back()) ui_.cue(Cue::kBack), show(Screen::kMain);
    ui_.hints(40, 842, {{"Esc", "pad-circle", "Back"}});
}

void Interface::waiting() {
    const Rect r = dialog(460, 250, "Just a moment", "");
    ui_.spinner({kWidth * 0.5f, r.y + 128}, 22, 6, 0.7f);
    const WidgetId id = Ui::id("cancel");
    ui_.focus_first(id);
    if (ui_.button(id, {r.x + 130, r.y + 172, 200, 52}, "Cancel", {.text = 20, .radius = 16}) || ui_.back()) ask(Request::kLeave);
}

void Interface::people(const Hud& hud, Rect r) {
    Painter& p = ui_.paint;
    for (const Hud::Person& one : hud.people) {
        ui_.text_within(one.name + (one.you ? " (you)" : ""), r.x, r.y, r.w - 120, body(19));
        p.text(count_of(one.lit, "lamp", "lamps"), r.right(), r.y, body(19, kMute).at(Align::kRight));
        r.y += 36;
    }
}

void Interface::play(const Hud& hud) {
    Painter& p = ui_.paint;
    // The day as a bar, with one dot for each lamp below it.
    const Rect bar{kWidth * 0.5f - 190, 30, 380, 62};
    ui_.smoke(bar, 20, 0.58f);
    const bool hurry = hud.left < 20;
    const Colour c = hurry ? mix(kPaper, kDanger, 0.5f + 0.5f * sin(float(ui_.now()) * 6)) : kPaper;
    p.icon("time", {bar.x + 20, bar.y + 12, 22, 22}, c);
    p.digits(clock_text(hud.left), bar.x + 78, bar.y + 9, display(24, c));
    const Rect track{bar.x + 116, bar.y + 18, bar.w - 140, 10};
    p.fill(track, kPaper.with(0.22f), 5);
    p.fill({track.x, track.y, max(track.w * saturate(hud.left / hud.day), 10.f), track.h}, hurry ? kDanger : kSun, 5);
    for (int i = 0; i < hud.lamps; ++i) {
        const float2 at{kWidth * 0.5f + (float(i) - 0.5f * float(hud.lamps - 1)) * 22, bar.y + 47};
        p.fill(around(at, 11, 11), i < hud.burning ? kSun : kPaper.with(0.25f), 5.5f);
    }
    // The middle of the picture.
    const float2 middle{kWidth * 0.5f, kHeight * 0.5f};
    p.fill(around(middle, 9, 9), kInk.with(0.5f), 4.5f);
    p.fill(around(middle, 5, 5), kPaper, 2.5f);
    if (hud.in_reach) {
        if (hud.progress > 0) p.arc(middle, 24, 6, 0, 360 * hud.progress, kSun, 1.5f, kInk.with(0.5f));
        const bool pad = ui_.device() == Device::kController;
        const KeyPair& use = settings.bindings[size_t(action::kUse)];
        const TextStyle t = Ui::on_scene(20);
        const std::string_view key = label_of(pad ? use.pad : use.keyboard, ui_.brand);
        float x = middle.x - 0.5f * (ui_.key_chip_width(key, 34, 17) + 12 + p.measure("Hold to light", t));
        ui_.key_chip(x, middle.y + 54, key, pad, 34, 17);
        p.text("Hold to light", x + 12, middle.y + 58, t);
    }
    if (!hud.code.empty()) {
        ui_.smoke({40, 30, 400, 62}, 20, 0.58f);
        p.text("Friends can join with", 60, 38, body(14, kPaper.with(0.8f)));
        ui_.text_within(hud.code, 60, 58, 360, body(18, kPaper));
    }
    if (ui_.pressed(settings.bindings[size_t(action::kPause)].keyboard) || ui_.pressed(Key::kEscape) || ui_.pressed(Key::kPadMenu)) ui_.cue(Cue::kOpen), show(Screen::kPause);
}

void Interface::pause(const Hud& hud) {
    const Rect r = dialog(kPanel, 372 + (hud.code.empty() ? 0.f : 66.f), "Paused", hud.people.size() > 1 ? "The others play on." : "");
    float y = r.y + 126;
    const auto next = [&](std::string_view label, bool first) {
        const WidgetId id = Ui::id(label);
        if (first) ui_.focus_first(id);
        const bool used = ui_.button(id, {r.x + 80, y, r.w - 160, 56}, label, {.kind = first ? ButtonKind::kMain : ButtonKind::kSecond});
        y += 72;
        return used;
    };
    if (next("Go on", true) || ui_.back() || ui_.pressed(Key::kPadMenu)) ui_.cue(Cue::kClose), ask(Request::kResume);
    if (!hud.code.empty() && next("Copy the code for friends", false)) ask(Request::kCopyCode);
    if (next("Settings", false)) show(Screen::kSettings);
    if (next("Leave", false)) ask(Request::kLeave);
}

void Interface::over(const Hud& hud) {
    const bool won = hud.stage == Stage::kWon;
    const float list = 36 * float(hud.people.size());
    char text[80];
    if (won) std::snprintf(text, sizeof text, "%s to spare%s", clock_text(hud.left).c_str(), hud.best ? ". Your best yet!" : "");
    else std::snprintf(text, sizeof text, "%d of %d lamps were burning", hud.burning, hud.lamps);
    const Rect r = dialog(kPanel, 262 + list, won ? "The yard is bright" : "Night has fallen", text);
    people(hud, {r.x + 60, r.y + 136, r.w - 120, list});
    const float y = r.y + 156 + list;
    const WidgetId id = Ui::id("again");
    ui_.focus_first(id);
    if (ui_.button(id, {r.x + 50, y, 250, 60}, "Play again", {.kind = ButtonKind::kMain})) ask(Request::kAgain);
    if (ui_.button(Ui::id("leave"), {r.x + 316, y, 154, 60}, "Leave")) ask(Request::kLeave);
}

void Interface::update(float seconds, float2 pixels, const Hud& hud, bool online) {
    ui_.calm = settings.reduce_motion, ui_.solid = settings.solid_panels, ui_.reads = settings.read_aloud;
    ui_.paint.set_small_text(settings.text_scale());
    ui_.begin(seconds, pixels);
    since_ += seconds;
    if (online != online_) online_ = online;
    switch (screen_) {
        case Screen::kMain: main_menu(); break;
        case Screen::kTogether: together(online); break;
        case Screen::kWaiting: waiting(); break;
        case Screen::kSettings:
            ui_.paint.veil(kInk.with(0.45f), 18);
            if (pages_.frame(settings)) ui_.cue(Cue::kBack), ask(Request::kSaveSettings), show(before_settings_);
            if (!pages_.message.empty()) notify(std::exchange(pages_.message, {}));
            for (SpokenLine& l : pages_.lines) lines_.push_back(std::move(l));
            pages_.lines.clear();
            break;
        case Screen::kPlay: play(hud); break;
        case Screen::kPause: pause(hud); break;
        case Screen::kOver: over(hud); break;
    }
    notices();
    ui_.end();
}

}  // namespace yard
