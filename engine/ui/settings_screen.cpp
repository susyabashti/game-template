#include "ui/settings_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ui/spoken.h"

namespace ge {

using namespace theme;

bool screen_header(Ui& ui, std::string_view title, bool keys) {
    const bool pressed = ui.icon_button(Ui::id("back"), {40, 38, 52, 52}, "arrow-left", "Back");
    ui.paint.text(title, 112, 38, Ui::title(44));
    return pressed || (keys && ui.back());
}

// --- Rows ---

void SettingsScreen::row(float x, float y, float width, std::string_view label, std::string_view note, bool line, float height, float beside) {
    const float middle = y + (height - 2) * 0.5f, room = width - beside;
    ui_.text_within(label, x, middle - (note.empty() ? 12.2f : 22.1f), room, body(18));
    if (!note.empty()) ui_.text_within(note, x, middle + 2.2f, room, body(14, kMute, Font::kBody));
    if (line) ui_.rule(x, y + height - 2, width);
}

void SettingsScreen::toggle_row(float x, float y, float width, std::string_view label, std::string_view note, bool& value, bool line) {
    row(x, y, width, label, note, line, 78, 72 + 16);
    value = ui_.toggle(Ui::id(label), x + width - 72, y + 18, value);
    ui_.name(Ui::id(label), label, note);
}

void SettingsScreen::slider_row(float x, float y, float width, std::string_view label, std::string_view note, float& value, float low, float high, float step, float track, const char* format, float shown,
                           bool line, float height) {
    row(x, y, width, label, note, line, height, 74 + track + 15 + 4);
    const float middle = y + (height - 2) * 0.5f;
    value = ui_.slider(Ui::id(label), {x + width - 74 - track, middle - 7, track, 14}, value, low, high, step);
    char text[24];
    std::snprintf(text, sizeof text, format, double(value * shown));
    ui_.paint.text(text, x + width, middle - 11, display(20).at(Align::kRight));
    ui_.name(Ui::id(label), label, note), ui_.value(Ui::id(label), text);
}

int SettingsScreen::choice_row(float x, float y, float width, std::string_view label, std::string_view note, const std::vector<std::string_view>& options, int value, bool line, float text, float height) {
    // The words keep their size as long as the choices can move closer together.
    constexpr float kApart = 16;
    const float words = max(ui_.paint.measure(label, body(18)), ui_.paint.measure(note, body(14, kMute, Font::kBody))), room = width - words - kApart;
    row(x, y, width, label, note, line, height, ui_.choice_width(options, text, room) + kApart);
    const int now = ui_.choice(Ui::id(label), x + width, y + (height - 2) * 0.5f - 24, 48, options, value, text, Align::kRight, room);
    ui_.name(Ui::id(label), label, note);
    return now;
}

void SettingsScreen::list_button(WidgetId id, Rect r, std::string_view label, const std::vector<std::string>& options, int& value) {
    Painter& p = ui_.paint;
    const Press press = ui_.press(id, r);
    ui_.button_face(r, press, {.radius = 14, .lip = 3});
    const float y = r.y + press.raise * 0.6f;
    ui_.text_within(options[size_t(std::clamp(value, 0, int(options.size()) - 1))], r.x + 21, y + 13, r.w - 64, body(16));
    p.icon("arrow-down", {r.right() - 35, y + 15, 18, 18}, kInk);
    ui_.name(id, label), ui_.value(id, options[size_t(std::clamp(value, 0, int(options.size()) - 1))]), ui_.kind(id, "list");
    if (press.clicked) {
        list_ = {id, r, options, &value, 0};
        speak(count_of(int(options.size()), "choice", "choices") + ". Move up or down", true);
    }
}

void SettingsScreen::key_row(Settings& s, float y, std::string_view label, std::vector<Action> keys, std::string_view keyboard, std::string_view pad, bool line) {
    Painter& p = ui_.paint;
    const float height = 51;
    ui_.text_within(label, 326, y + 12, 250, body(17));
    if (line) ui_.rule(326, y + height - 2, 600);
    const float top = y + 9.5f;
    float x = 586;
    if (!keyboard.empty()) ui_.key_chip(x, top, keyboard, false, 30, 15);
    float px = 776;
    if (!pad.empty()) ui_.key_chip(px, top, pad, true, 30, 15);
    constexpr float kGap = 6;
    const auto says = [&](Action a, bool controller) {
        const Key key = controller ? s.bindings[size_t(a)].pad : s.bindings[size_t(a)].keyboard;
        return waiting_ == a && waiting_second_ == controller ? "Press a key" : key == Key::kNone ? "Not set" : label_of(key, ui_.brand);
    };
    // Several keys with long names get smaller letters, so that they stay in their column.
    const auto letters = [&](bool controller) {
        for (float size = 15;; size -= 0.5f) {
            float all = -kGap;
            for (Action a : keys) all += ui_.key_chip_width(says(a, controller), 30, size) + kGap;
            if (all <= (controller ? 150 : 180) || size <= 8) return size;
        }
    };
    const float sizes[2] = {letters(false), letters(true)};
    for (Action a : keys) {
        const KeyPair& k = s.bindings[size_t(a)];
        for (const bool controller : {false, true}) {
            if (controller && !pad.empty()) continue;  // A stick, which has only this one use.
            const Key key = controller ? k.pad : k.keyboard;
            const bool waiting = waiting_ == a && waiting_second_ == controller;
            const char* text = says(a, controller);
            const float letter = sizes[controller];
            float& at = controller ? px : x;
            const Rect r{at, top, ui_.key_chip_width(text, 30, letter), 30};
            const WidgetId id = Ui::id(controller ? "pad-key" : "key", int(a));
            const Press press = actions()[size_t(a)].fixed ? Press{} : ui_.press(id, {r.x - kGap * 0.5f, y + 2, r.w + kGap, height - 4});
            ui_.focus_ring(r, 8, press.focus);
            if (waiting || key == Key::kNone) {
                p.box(r, {.fill = waiting ? kSun : kWell, .radius = 8, .line = 2});
                const TextStyle t = body(letter, kInk, Font::kBodyBlack).at(Align::kCentre);
                p.text(text, r.centre().x, top + (30 - p.line_height(t)) * 0.5f, t);
                at += r.w;
            } else {
                p.push({0, ui_.calm ? 0 : max(press.raise, 0.f) * 0.4f}, 1);
                ui_.key_chip(at, top, text, controller, 30, letter);
                p.pop();
                if (press.hover > 0.01f) p.fill(r, (controller ? kPaper : kSun).with(0.35f * press.hover), 8);
            }
            if (ui_.wants_words(id)) {
                ui_.name(id, std::string(keys.size() > 1 ? std::string_view( actions()[size_t(a)].name) : label) + (controller ? ", on a controller" : ""));
                ui_.value(id, waiting ? "Press the new key now, or Escape to keep the old one" : spoken_key(text));
            }
            at += kGap;
            if (press.clicked) waiting_ = a, waiting_second_ = controller;
        }
    }
}

// --- Pages ---

void SettingsScreen::graphics_page(Settings& s) {
    Painter& p = ui_.paint;
    ui_.paper({296, 128, 660, 660});
    const std::string note = "Automatic suits your " + machine_.chip;
    s.quality = choice_row(326, 142, 600, "Quality", note, {"Automatic", "Balanced", "High", "Ultra"}, s.quality);
    row(326, 220, 600, "Frame rate", {});
    list_button(Ui::id("frame-rate"), {706, 234, 220, 48}, "Frame rate", {"Match display, " + std::to_string(machine_.displays_hz), "60", "90", "120"}, s.frame_rate);
    static constexpr const char* kUpscaling[] = {"Always draws every pixel", "Fewer pixels, only when it gets busy", "Always fewer pixels, then sharpened"};
    s.upscaling = choice_row(326, 298, 600, "Upscaling", kUpscaling[s.upscaling], {"Off", "Quality", "Speed"}, s.upscaling);
    const std::string cannot = "Your " + machine_.chip + " cannot make them";
    toggle_row(326, 376, 600, "In-between frames", machine_.can_make_frames ? "Smoother motion, slightly slower aim" : cannot, s.frames_between);
    toggle_row(326, 454, 600, "HDR", machine_.display_is_bright ? "Brighter sun and glints on displays that support it" : "This display cannot go brighter than white", s.hdr);
    slider_row(326, 532, 600, "Field of view", {}, s.field_of_view, 80, 110, 1, 230, "%.0f°");
    toggle_row(326, 610, 600, "Motion blur", {}, s.motion_blur);
    slider_row(326, 688, 600, "Camera shake", {}, s.camera_shake, 0, 1, 0.05f, 230, "%.0f%%", 100, false);

    constexpr std::string_view tuned = "Automatic holds a steady frame rate first, then adds shadow, shape and texture detail with whatever power is left.";
    const TextStyle small = body(16, kInk, Font::kBody);
    ui_.paper({980, 128, 420, 133.2f + 21.6f * float(p.lines(tuned, 368, small).size())});
    p.text("Tuned for your " + machine_.chip, 1006, 149, display(24));
    const float down = p.paragraph(tuned, 1006, 182.2f, 368, 21.6f, small);
    if (machine_.frames_a_second > 0) p.text(std::to_string(machine_.frames_a_second) + " frames a second now", 1006, 196 + down, body(16, kMute));
}

void SettingsScreen::controls_page(Settings& s) {
    Painter& p = ui_.paint;
    ui_.paper({296, 128, 660, 660});
    // One tab for each group of actions, or more when it is long, and the menus last.
    constexpr size_t kRows = 9;
    struct Tab {
        std::string name;
        std::vector<Action> keys;
    };
    std::vector<Tab> tabs;
    const auto& all = actions();
    for (Action a = action::kBack; a < Action(all.size()); ++a) {
        if (a == action::kLeft || a == action::kRight || a == action::kScores || a == action::kPause) continue;  // One row for walking, and two in the menus.
        const std::string group = *all[size_t(a)].group ? all[size_t(a)].group : "Playing";
        auto at = std::find_if(tabs.rbegin(), tabs.rend(), [&](const Tab& t) { return t.name == group; });
        if (at == tabs.rend() || at->keys.size() == kRows) tabs.push_back({group, {}}), at = tabs.rbegin();
        at->keys.push_back(a == action::kBack ? action::kForward : a);
    }
    std::vector<std::string_view> names;
    for (const Tab& t : tabs) names.push_back(t.name);
    names.push_back("Menus");
    tab_ = ui_.choice(Ui::id("controls-tab"), 326, 155, 50, names, std::clamp(tab_, 0, int(names.size()) - 1), 16, Align::kLeft, 600);
    ui_.name(Ui::id("controls-tab"), "Keys");
    p.text("Action", 326, 225.6f, body(14, kMute));
    p.text("Keyboard and mouse", 586, 225.6f, body(14, kMute));
    p.text("Controller", 776, 225.6f, body(14, kMute));
    ui_.rule(326, 254, 600);
    float y = 256;
    const auto next = [&](std::string_view label, std::vector<Action> keys, std::string_view keyboard = {}, std::string_view pad = {}, bool line = true) {
        key_row(s, y, label, std::move(keys), keyboard, pad, line);
        y += 51;
    };
    if (size_t(tab_) < tabs.size()) {
        const std::vector<Action>& keys = tabs[size_t(tab_)].keys;
        for (const Action a : keys) {
            if (a == action::kForward) next("Walk", {action::kForward, action::kLeft, action::kBack, action::kRight}, {}, "Left stick", keys.back() != a);
            else next(all[size_t(a)].name, {a}, {}, {}, keys.back() != a);
        }
    } else {
        const bool letters = ui_.brand == PadBrand::kLetters;
        next(all[action::kScores].name, {action::kScores});
        next(all[action::kPause].name, {action::kPause});
        next("Move in menus", {}, "↑ ↓ ← →", "Left stick");
        next("Select", {}, "Return", letters ? "A" : "pad-cross");
        next("Go back", {}, "Esc", letters ? "B" : "pad-circle");
        next("Switch page", {}, "Q E", letters ? "LB RB" : "L1 R1", false);
    }
    p.icon("keyboard", {326, 734, 22, 22}, kMute);
    p.text(waiting_ >= 0 ? "Press the new key now, or Esc to keep the old one." : "Click any key to change it. Press Run twice to keep running.", 358, 734.9f, body(15, kMute));

    ui_.paper({980, 128, 420, 660});
    p.text("Looking around", 1008, 163.9f, display(22));
    slider_row(1008, 194, 364, "Mouse speed", {}, s.tuning.mouse_speed, 1, 10, 0.1f, 150, "%.1f");
    slider_row(1008, 272, 364, "Stick speed", {}, s.tuning.stick_speed, 1, 10, 0.1f, 150, "%.1f");
    toggle_row(1008, 350, 364, "Flip up and down", {}, s.tuning.flip_vertical);
    p.text("Controller", 1008, 449.9f, display(22));
    slider_row(1008, 480, 364, "Vibration", {}, s.vibration, 0, 1, 0.05f, 150, "%.0f%%", 100, false);
}

void SettingsScreen::sound_page(Settings& s) {
    Painter& p = ui_.paint;
    ui_.paper({296, 128, 660, 360});
    p.text("Volume", 326, 163.9f, display(22));
    slider_row(326, 194, 600, "Everything", {}, s.volume, 0, 1, 0.01f, 300, "%.0f%%", 100);
    slider_row(326, 272, 600, "Effects", "What you and the others do", s.effects, 0, 1, 0.01f, 300, "%.0f%%", 100);
    slider_row(326, 350, 600, "Music", {}, s.music, 0, 1, 0.01f, 300, "%.0f%%", 100, false);

    ui_.paper({980, 128, 420, 360});
    p.text("Where sounds come from", 1008, 163.9f, display(22));
    row(1008, 194, 364, "Playing through", {});
    list_button(Ui::id("speakers"), {1202, 208, 170, 48}, "Playing through", {"Headphones", "Speakers"}, s.speakers);
    toggle_row(1008, 272, 364, "3D sound", "Hear above and behind", s.spatial, false);
}

void SettingsScreen::accessibility_page(Settings& s) {
    ui_.paper({296, 128, 660, 504});
    s.text_size = choice_row(326, 142, 600, "Text size", {}, {"Standard", "Large", "Largest"}, s.text_size);
    toggle_row(326, 220, 600, "Soften flashes", "Less bright bangs and lights", s.soften_flashes);
    toggle_row(326, 298, 600, "Reduce motion", "Calmer menus, no screen shake", s.reduce_motion);
    toggle_row(326, 376, 600, "Solid backgrounds", "No see-through panels", s.solid_panels);
    s.tuning.press_once = choice_row(326, 454, 600, "Hold or press once", "For running and the like", {"Hold", "Press once"}, s.tuning.press_once ? 1 : 0) == 1;
    toggle_row(326, 532, 600, "Read menus aloud", {}, s.read_aloud, false);
}

void SettingsScreen::credits_page() {
    Painter& p = ui_.paint;
    ui_.paper({296, 128, 600, 660});
    std::vector<std::string_view> groups;
    for (const Credit& c : credits_)
        if (groups.empty() || groups.back() != c.group) groups.push_back(c.group);
    if (credits_.empty()) {
        p.text("The list is missing", 326, 164, body(18));
        return;
    }
    int& now = reading_.credit;
    const int before = now;

    const int group = int(std::find(groups.begin(), groups.end(), credits_[size_t(now)].group) - groups.begin());
    int wanted = ui_.choice(Ui::id("credits-group"), 326, 155, 50, groups, group, 16);
    ui_.name(Ui::id("credits-group"), "Group");
    bool stepped = false, turn_page = false;

    // As many as fit are on show, between the groups and the line at the bottom. The others scroll.
    constexpr float kRow = 74, kStep = 86, kRoom = 14, kPeek = 34;  // Room for the lines around a row, and for a bit of the next one.
    const int rows = int(std::count_if(credits_.begin(), credits_.end(), [&](const Credit& c) { return c.group == groups[size_t(group)]; }));
    const Rect list{300, 210, 592, 518};
    const float all = kStep * float(rows) - (kStep - kRow) + 2 * kRoom, most = max(all - list.h, 0.f);
    const auto showing = [&](int row, float from) {  // As little scrolling as shows this one whole.
        const float top = kStep * float(row);
        return clamp(clamp(from, top + kRow + 2 * kRoom + kPeek - list.h, top - kPeek), 0.f, most);
    };
    Reading& at = reading_;
    at.list_to = clamp(at.list_to, 0.f, most), at.list = clamp(at.list, 0.f, most);
    if (const float wheel = ui_.wheel({296, 128, 600, 660}); wheel != 0) at.list = at.list_to = clamp(at.list - wheel, 0.f, most);

    p.push_clip(list);
    float y = list.y + kRoom - at.list;
    int row = 0, now_row = 0;
    for (int i = 0; i < int(credits_.size()); ++i) {
        const Credit& c = credits_[size_t(i)];
        if (c.group != groups[size_t(group)]) continue;
        const Rect r{326, y, 540, kRow};
        const Press press = ui_.press(Ui::id("credit", i), r, true, true, true);
        if (press.clicked) ui_.cue(Cue::kPress);
        if (press.clicked || press.focused) turn_page = press.clicked && press.focused, now = i;
        if (press.step) wanted = std::clamp(group + press.step, 0, int(groups.size()) - 1), stepped = wanted != group;
        const bool on = now == i;
        const float move = on ? press.raise * 0.8f : 0;
        if (on) {
            ui_.button_face(r, press, {.radius = 18, .lip = 4});
        } else {
            ui_.focus_ring(r, 18, press.focus);
            p.fill(r, mix(kWell, kChoice, press.hover), 18);
        }
        const TextStyle kind = body(15).at(Align::kRight);
        const float w = p.text(c.in_short, r.right() - 21, y + 27 + move, kind);
        ui_.text_within(c.name, r.x + 21, y + 14 + move, r.w - 58 - w, display(21));
        ui_.text_within(c.use, r.x + 21, y + 39 + move, r.w - 58 - w, body(15, kMute, Font::kBody));
        if (ui_.wants_words(Ui::id("credit", i))) {
            std::string more = c.use + ". By " + c.by;
            add_words(more, c.licence);
            ui_.name(Ui::id("credit", i), c.name, more);
        }
        if (now == i) now_row = row;
        y += kStep, ++row;
    }
    p.pop();
    if (most > 0) {
        // The last bit fades out while there is more below.
        const float more = saturate((most - at.list) / 40);
        p.box({list.x, list.bottom() - 40, list.w - 20, 40}, {.fill = kPaper.with(0), .fill_low = kPaper.with(more), .smooth = true});
        const Rect bar{878, list.y + kRoom, 8, list.h - 2 * kRoom};
        const float length = max(bar.h * list.h / all, 28.f), room = bar.h - length;
        const WidgetId id = Ui::id("credits-bar");
        const float pulled = ui_.drag(id, {bar.x - 8, bar.y, 26, bar.h}).y;
        if (ui_.dragging(id)) at.list = at.list_to = clamp(at.list + pulled * most / room, 0.f, most);
        p.fill(bar, kWell, 4);
        p.box({bar.x, bar.y + room * at.list / most, bar.w, length}, {.fill = kMute, .radius = 4, .smooth = true});
    }
    if (now != before) at.list_to = showing(now_row, at.list_to);
    at.list = ui_.calm ? at.list_to : at.list + (at.list_to - at.list) * (1 - ge::exp(-16 * ui_.seconds()));
    ui_.rule(326, 730, 540);
    p.text(game_, 326, 749, body(15));
    p.text("Version " + version_, 866, 749, body(15, kMute).at(Align::kRight));

    if (now != before) reading_.at = reading_.to = 0;
    licence(credits_[size_t(now)], {920, 128, 480, 660}, turn_page);
    ui_.hints(40, 842, {{"↑ ↓", "↑ ↓", "Move"}, {"← →", "← →", "Next group"}, {ui_.focus() == Ui::id("credit", now) ? "Return" : "Scroll", "Right stick", "Read on"}, {"Q E", "L1 R1", "Switch page"}, {"Esc", "pad-circle", "Go back"}});

    if (wanted == group) return;
    reading_.list = reading_.list_to = 0;
    now = int(std::find_if(credits_.begin(), credits_.end(), [&](const Credit& c) { return c.group == groups[size_t(wanted)]; }) - credits_.begin());
    reading_.at = reading_.to = 0;
    if (stepped) ui_.cue(Cue::kTab), ui_.set_focus(Ui::id("credit", now));
}

void SettingsScreen::licence(const Credit& c, Rect r, bool turn_page) {
    Painter& p = ui_.paint;
    Reading& t = reading_;
    ui_.paper(r);
    const float x = r.x + 28, wide = r.w - 56;
    ui_.text_within(c.name, x, r.y + 23, wide, display(30));
    float y = r.y + 63 + p.paragraph(c.by, x, r.y + 63, wide, 22, body(16));  // All of the names, on as many lines as it takes.
    p.text(c.licence, x, y + 3, body(15, kMute));
    std::string_view address = c.url;
    if (address.starts_with("https://")) address.remove_prefix(8);
    if (address.ends_with("/")) address.remove_suffix(1);
    ui_.text_within(address, x, y + 27, wide, body(15, kMute, Font::kBody));
    y += 63;
    const Rect page{x, y, 412, r.bottom() - y};
    ui_.rule(x, page.y - 2, r.w - 38);

    // A licence can be long, so its lines are only broken again when something changed.
    const TextStyle letters = body(15, kInk, Font::kBody);
    const float step = 22.5f, size = p.text_size(15);
    if (t.laid_out != &c || t.size != size) {
        t.laid_out = &c, t.size = size, t.lines.clear();
        float down = 16;
        for (const std::string& paragraph : c.text) {
            for (std::string_view line : p.lines(paragraph, page.w, letters)) t.lines.push_back({down, line}), down += step;
            down += 12;
        }
        t.height = down - 12 + 40;
    }

    const float most = max(t.height - page.h, 0.f);
    const Rect bar{r.right() - 18, page.y + 14, 8, page.h - 28};
    const float turned = ui_.wheel(r), was = t.to;
    t.to -= turned;
    // Dragging the bar covers all of the text. The stick moves the text itself.
    const float moved = ui_.drag(Ui::id("licence-bar"), {bar.x - 8, page.y, 26, page.h}).y;
    t.to += moved * (ui_.device() == Device::kController ? 1 : t.height / page.h);
    if (turn_page) t.to = t.to >= most - 1 ? 0 : t.to + page.h - 3 * step;  // From the top again after the last one.
    t.to = clamp(t.to, 0.f, most);
    if (turn_page) {  // The first press also reads it aloud, from the top. The next one ends that.
        speak("", true);
        if (was == 0)
            for (const std::string& paragraph : c.text) speak(paragraph);
    }
    if (ui_.calm || turned != 0 || moved != 0) t.at = t.to;
    else t.at += (t.to - t.at) * (1 - ge::exp(-18 * ui_.seconds()));

    p.push_clip({page.x, page.y, page.w + 8, page.h});
    for (const auto& [down, line] : t.lines) {
        const float at = page.y + down - t.at;
        if (at > page.y - step && at < page.bottom()) p.text(line, page.x, at, letters);
    }
    p.pop();
    if (most <= 0) return;
    p.box({page.x, page.bottom() - 44, page.w + 8, 44}, {.fill = kPaper.with(0), .fill_low = kPaper, .smooth = true});
    p.fill(bar, kWell, 4);
    const float length = max(bar.h * page.h / t.height, 28.f);
    p.box({bar.x, bar.y + (bar.h - length) * t.at / most, bar.w, length}, {.fill = kMute, .radius = 4, .smooth = true});
}

// --- The screen around them ---

bool SettingsScreen::frame(Settings& s) {
    Painter& p = ui_.paint;
    // Choosing a new key takes every press until it is done.
    const bool was_waiting = waiting_ >= 0;
    if (waiting_ >= 0 && !ui_.asleep) {
        for (const Key k : ui_.take_presses()) {
            if (k == Key::kEscape || k == Key::kPadMenu) {
                waiting_ = -1;
                break;
            }
            if (is_pad(k) != waiting_second_) continue;
            const Action lost = rebind(s.bindings, waiting_, k);
            if (lost >= 0) message = std::string(actions()[size_t(lost)].name) + " needs a new key now";
            waiting_ = -1;
            break;
        }
    }
    const bool leave = screen_header(ui_, "Settings", !list_.id && !was_waiting);
    if (page_ != Page::kCredits && ui_.link(Ui::id("reset"), {1230, 42, 180, 44}, "Reset this page", "", kPaper, true)) reset(s);

    static const std::pair<const char*, const char*> tabs[] = {{"graphics", "Graphics"}, {"keyboard", "Controls"}, {"sound", "Sound"}, {"accessibility", "Accessibility"}, {"credits", "Credits"}};
    constexpr int kPages = int(Page::kCount);
    int page = int(page_);
    for (int i = 0; i < kPages; ++i) {
        const Rect r{40, 128 + 70 * float(i), 232, 60};
        const bool on = i == page;
        const WidgetId id = Ui::id("settings-tab", i);
        const Press press = ui_.press(id, r);
        if (on) ui_.focus_first(id);
        const float move = on ? press.raise * 0.8f : 0;
        if (on) ui_.button_face(r, press, {.kind = ButtonKind::kMain, .lip = 4});
        else {
            ui_.focus_ring(r, 18, press.focus);
            ui_.smoke(r, 18, 0.5f);
            if (press.hover > 0.01f) p.fill(r, kPaper.with(0.14f * press.hover), 18);
        }
        const Colour c = on ? kInk : kPaper;
        p.icon(tabs[i].first, {r.x + 21, r.y + 18 + move, 24, 24}, c);
        p.text(tabs[i].second, r.x + 59, r.y + 17.5f + move, display(22, c));
        if (ui_.wants_words(id)) ui_.name(id, tabs[i].second), ui_.value(id, (on ? "open, " : "") + place_of(i, kPages));
        if (press.clicked) page = i;
    }
    if (waiting_ < 0 && !list_.id) {
        if (ui_.pressed(Key::kE) || ui_.pressed(Key::kPadR1)) page = (page + 1) % kPages;
        if (ui_.pressed(Key::kQ) || ui_.pressed(Key::kPadL1)) page = (page + kPages - 1) % kPages;
    }

    switch (page_) {
        case Page::kGraphics: graphics_page(s); break;
        case Page::kControls: controls_page(s); break;
        case Page::kSound: sound_page(s); break;
        case Page::kAccessibility: accessibility_page(s); break;
        case Page::kCredits: credits_page(); break;
        case Page::kCount: break;
    }
    if (page_ != Page::kCredits) ui_.hints(40, 842, {{"↑ ↓", "↑ ↓", "Move"}, {"← →", "← →", "Change"}, {"Q E", "L1 R1", "Switch page"}, {"Esc", "pad-circle", "Save and go back"}});

    if (list_.id && !ui_.asleep) {
        ui_.raise_layer();
        list_.opened += ui_.seconds();
        const float in = ease_out(list_.opened / 0.16f), row_h = 46;
        float wide = max(list_.at.w, 170.f);  // With room for the check.
        for (const std::string& o : list_.options) wide = max(wide, p.measure(o, body(16)) + 6 + 15 + 10 + 29 + 6);
        const Rect all{list_.at.right() - wide, list_.at.bottom() + 8, wide, row_h * float(list_.options.size()) + 12};
        const bool outside = ui_.press(Ui::id("list-outside"), Rect{-2000, -2000, 6000, 6000}, false).clicked;
        p.push_opacity(in);
        p.push({0, ui_.calm ? 0 : -8 * (1 - in)}, 1);
        p.box(all, {.fill = kPaper, .radius = 16, .line = 3, .lip = 3, .shadow = {14, 30, kInk.with(0.3f)}});
        bool done = ui_.back();
        ui_.focus_first(Ui::id("list", *list_.value));
        for (int i = 0; i < int(list_.options.size()); ++i) {
            const Rect r{all.x + 6, all.y + 6 + row_h * float(i), all.w - 12, row_h};
            const Press press = ui_.press(Ui::id("list", i), r);
            const bool on = *list_.value == i;
            if (press.hover > 0.01f || press.focused) p.fill(r, kSun.with(press.focused ? 1.f : press.hover), 11);
            p.text(list_.options[size_t(i)], r.x + 15, r.y + 12, body(16));
            if (on) p.icon("check", {r.right() - 29, r.y + 14, 18, 18}, kInk);
            if (const WidgetId id = Ui::id("list", i); ui_.wants_words(id)) ui_.name(id, list_.options[size_t(i)]), ui_.value(id, (on ? "chosen, " : "") + place_of(i, int(list_.options.size())));
            if (press.clicked) *list_.value = i, done = true;
        }
        p.pop();
        p.pop();
        ui_.lower_layer();
        if (done || outside) {
            ui_.set_focus(list_.id);
            list_ = {};
        }
    }

    if (page != int(page_)) {
        ui_.cue(Cue::kTab);
        show(Page(page));
        if (!ui_.focus() && !ui_.wants_words(Ui::id("settings-tab", page))) speak(tabs[page].second, true);
        ui_.set_focus(Ui::id("settings-tab", page));
    }
    return leave;
}

void SettingsScreen::reset(Settings& s) {
    const Settings fresh;
    speak("This page is as it was at first");
    switch (page_) {
        case Page::kGraphics:
            s.quality = fresh.quality, s.frame_rate = fresh.frame_rate, s.upscaling = fresh.upscaling, s.frames_between = fresh.frames_between, s.hdr = fresh.hdr;
            s.field_of_view = fresh.field_of_view, s.motion_blur = fresh.motion_blur, s.camera_shake = fresh.camera_shake;
            break;
        case Page::kControls: {
            const bool once = s.tuning.press_once;  // On the Accessibility page.
            s.bindings = fresh.bindings, s.tuning = fresh.tuning, s.vibration = fresh.vibration;
            s.tuning.press_once = once;
            break;
        }
        case Page::kSound: s.volume = fresh.volume, s.effects = fresh.effects, s.music = fresh.music, s.speakers = fresh.speakers, s.spatial = fresh.spatial; break;
        case Page::kAccessibility:
            s.text_size = fresh.text_size, s.soften_flashes = fresh.soften_flashes, s.reduce_motion = fresh.reduce_motion;
            s.solid_panels = fresh.solid_panels, s.read_aloud = fresh.read_aloud, s.tuning.press_once = fresh.tuning.press_once;
            break;
        case Page::kCredits:
        case Page::kCount: break;
    }
}

}  // namespace ge
