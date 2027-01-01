#include "input/controls.h"

namespace ge {
namespace {

constexpr float kMouseTurn = 0.0022f;     // Radians for one point of mouse travel at the standard speed.
constexpr float kStandardMouse = 4.6f, kStandardStick = 5.0f;
constexpr float kStickTurn = 3.2f;        // Radians a second at the standard speed, stick fully over.
constexpr float kStickRest = 0.12f;       // Sticks rarely return to exactly the middle.
constexpr float kTwice = 0.35f;           // Seconds between two presses that count as one after the other.

std::vector<ActionInfo>& list() {
    static std::vector<ActionInfo> all = {
        {"forward", "Move forward", {Key::kW, Key::kUp, Key::kNone}},
        {"back", "Move back", {Key::kS, Key::kDown, Key::kNone}},
        {"left", "Move left", {Key::kA, Key::kLeft, Key::kNone}},
        {"right", "Move right", {Key::kD, Key::kRight, Key::kNone}},
        {"jump", "Jump", {Key::kSpace, Key::kNone, Key::kPadBottom}},
        {"sprint", "Sprint", {Key::kShift, Key::kNone, Key::kPadL3}, "", 0xFF, true},
        {"use", "Use", {Key::kE, Key::kNone, Key::kPadLeft}},
        {"scores", "See the scores", {Key::kTab, Key::kNone, Key::kPadOptions}},
        {"pause", "Pause", {Key::kEscape, Key::kNone, Key::kPadMenu}, "", 0xFF, false, true},
    };
    return all;
}

float2 stick(float2 v) {
    const float l = length(v);
    if (l < kStickRest) return {};
    return v * (min((l - kStickRest) / (1 - kStickRest), 1.f) / l);
}

}  // namespace

const std::vector<ActionInfo>& actions() { return list(); }

void add_actions(const std::vector<ActionInfo>& more) {
    for (const ActionInfo& a : more)
        if (list().size() < kMostActions) list().push_back(a);
}

Bindings standard_bindings() {
    Bindings b;
    for (const ActionInfo& a : actions()) b.push_back(a.keys);
    return b;
}

Action rebind(Bindings& b, Action a, Key key) {
    const auto& all = actions();
    if (key == Key::kNone || a < 0 || size_t(a) >= all.size() || all[size_t(a)].fixed) return -1;
    Action lost = -1;
    for (size_t i = 0; i < all.size(); ++i) {
        if (int(i) == a || !(all[i].roles & all[size_t(a)].roles)) continue;
        KeyPair& k = b[i];
        if (k.keyboard != key && k.second != key && k.pad != key) continue;
        if (all[i].fixed) return Action(i);  // Escape always pauses, so nothing else can have it.
        if (k.keyboard == key) k.keyboard = k.second, k.second = Key::kNone;
        if (k.second == key) k.second = Key::kNone;
        if (k.pad == key) k.pad = Key::kNone;
        lost = Action(i);
    }
    KeyPair& mine = b[size_t(a)];
    if (is_pad(key)) mine.pad = key;
    else mine.keyboard = key, mine.second = mine.second == key ? Key::kNone : mine.second;
    return lost;
}

const char* label_of(Key k, PadBrand brand) {
    static const char* const letters[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
                                          "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
    if (k >= Key::kA && k <= Key::k9) return letters[size_t(k) - size_t(Key::kA)];
    const bool shapes = brand == PadBrand::kPlayStation;
    switch (k) {
        case Key::kSpace: return "Space";
        case Key::kReturn: return "Return";
        case Key::kEscape: return "Esc";
        case Key::kTab: return "Tab";
        case Key::kDelete: return "Delete";
        case Key::kShift: return "Shift";
        case Key::kControl: return "Control";
        case Key::kOption: return "Option";
        case Key::kCommand: return "Command";
        case Key::kCapsLock: return "Caps Lock";
        case Key::kUp: case Key::kPadUp: return "↑";
        case Key::kDown: case Key::kPadDown: return "↓";
        case Key::kLeft: case Key::kPadWest: return "←";
        case Key::kRight: case Key::kPadEast: return "→";
        case Key::kMinus: return "-";
        case Key::kEqual: return "=";
        case Key::kLeftBracket: return "[";
        case Key::kRightBracket: return "]";
        case Key::kSemicolon: return ";";
        case Key::kQuote: return "'";
        case Key::kComma: return ",";
        case Key::kPeriod: return ".";
        case Key::kSlash: return "/";
        case Key::kBackslash: return "\\";
        case Key::kGrave: return "`";
        case Key::kMouseLeft: return "Click";
        case Key::kMouseRight: return "Right click";
        case Key::kMouseMiddle: return "Middle click";
        case Key::kMouse4: return "Mouse 4";
        case Key::kMouse5: return "Mouse 5";
        case Key::kWheelUp: return "Wheel up";
        case Key::kWheelDown: return "Wheel down";
        // The interface draws the four shapes as icons with these names.
        case Key::kPadBottom: return shapes ? "pad-cross" : "A";
        case Key::kPadRight: return shapes ? "pad-circle" : "B";
        case Key::kPadLeft: return shapes ? "pad-square" : "X";
        case Key::kPadTop: return shapes ? "pad-triangle" : "Y";
        case Key::kPadL1: return shapes ? "L1" : "LB";
        case Key::kPadR1: return shapes ? "R1" : "RB";
        case Key::kPadL2: return shapes ? "L2" : "LT";
        case Key::kPadR2: return shapes ? "R2" : "RT";
        case Key::kPadL3: return "L3";
        case Key::kPadR3: return "R3";
        case Key::kPadMenu: return "Menu";
        case Key::kPadOptions: return shapes ? "Create" : "View";
        default: return "None";
    }
}

void ControlReader::handle(const InputEvent& e) {
    switch (e.what) {
        case InputEvent::What::kPress:
            device_ = is_pad(e.key) ? Device::kController : Device::kKeyboard;
            if (e.repeat || down_[size_t(e.key)]) break;
            fresh_.set(size_t(e.key));
            if (e.key != Key::kWheelUp && e.key != Key::kWheelDown) down_.set(size_t(e.key));  // A wheel is never held.
            break;
        case InputEvent::What::kRelease: down_.reset(size_t(e.key)); break;
        case InputEvent::What::kLook:
            look_ = look_ + e.by;
            device_ = Device::kKeyboard;
            break;
        case InputEvent::What::kScroll:
            if (std::fabs(e.by.y) > 0.5f) fresh_.set(size_t(e.by.y > 0 ? Key::kWheelUp : Key::kWheelDown));
            break;
        case InputEvent::What::kSticks:
            left_ = stick(e.at);
            right_ = stick(e.by);
            if (length(left_) + length(right_) > 0) device_ = Device::kController;
            break;
        case InputEvent::What::kLoseFocus: let_go(); break;
        case InputEvent::What::kPointer: break;
    }
}

bool ControlReader::down(Action a) const {
    const KeyPair& k = bindings[size_t(a)];
    auto is = [&](Key key) { return key != Key::kNone && (down_[size_t(key)] || fresh_[size_t(key)]); };
    return is(k.keyboard) || is(k.second) || is(k.pad);
}

// Held down, Sprint lasts as long as the key is down. Pressed twice in a row it goes on until the next press. On a
// controller one press is enough, and letting go of the stick ends it too, because nobody can hold a stick down for long.
bool ControlReader::runs(bool pressed, bool by_pad, bool standing) {
    if (pressed && runs_on_) {
        runs_on_ = false;
        stopped_ = true;
        since_sprint_ = 10;
    } else if (pressed && (by_pad || since_sprint_ < kTwice)) {
        runs_on_ = true;
        until_still_ = by_pad;
        since_sprint_ = 10;
    } else if (pressed) {
        since_sprint_ = 0;
    }
    if (!down(action::kSprint)) stopped_ = false;
    if (until_still_ && standing && !pressed) runs_on_ = until_still_ = false;
    return runs_on_ || (down(action::kSprint) && !stopped_);
}

void ControlReader::crouches(bool now) {
    if (now && !crouched_) {
        runs_on_ = until_still_ = false;
        latched_.reset(size_t(action::kSprint));
    }
    crouched_ = now;
}

ControlState ControlReader::take(float seconds, uint8_t role, bool aiming, const StickHelp& help) {
    ControlState s;
    since_sprint_ = min(10.f, since_sprint_ + seconds);
    const auto& all = actions();
    for (size_t i = 0; i < all.size(); ++i) {
        const Action a = Action(i);
        if (!(all[i].roles & role)) {
            latched_.reset(i);
            continue;
        }
        const KeyPair& k = bindings[i];
        bool pressed = false;
        for (Key key : {k.keyboard, k.second, k.pad}) pressed = pressed || (key != Key::kNone && fresh_[size_t(key)]);
        s.pressed.set(i, pressed);
        const bool latches = tuning.press_once && all[i].latches;
        if (latches && pressed) latched_.flip(i);
        if (!latches) latched_.reset(i);
        s.held.set(i, latches ? latched_[i] : down(a));
    }
    auto pair = [&](Action a) { return s.is_held(a) ? 1.f : 0.f; };
    s.move = float2(pair(action::kRight) - pair(action::kLeft), pair(action::kForward) - pair(action::kBack)) + left_;
    if (length(s.move) > 1) s.move = s.move / length(s.move);
    const bool standing = length(s.move) < 0.1f;
    if (tuning.press_once) {
        if (standing) latched_.reset(size_t(action::kSprint));  // Standing still ends a sprint.
        runs_on_ = stopped_ = false;
    } else {
        const Key pad_key = bindings[size_t(action::kSprint)].pad;
        s.held.set(size_t(action::kSprint), runs(s.is_pressed(action::kSprint), pad_key != Key::kNone && fresh_[size_t(pad_key)], standing));
    }

    const float slow = aiming ? tuning.aim_speed : 1.f, mouse = kMouseTurn * tuning.mouse_speed / kStandardMouse;
    const float l = length(right_);  // Gentle near the middle, for fine aim.
    const float pad = kStickTurn * tuning.stick_speed / kStandardStick * seconds * mix(help.slow, 1.f, smoothstep(0.75f, 1.f, l));
    s.turn = {-look_.x * mouse - right_.x * l * pad, -look_.y * mouse + right_.y * l * pad * 0.7f};
    s.turn = s.turn * slow;
    if (tuning.flip_vertical) s.turn.y = -s.turn.y;
    if (l > 0.05f || length(left_) > 0.2f) s.turn = s.turn + help.follow;
    look_ = {};
    fresh_.reset();
    return s;
}

void ControlReader::let_go() {
    down_.reset();
    fresh_.reset();
    latched_.reset();
    runs_on_ = until_still_ = stopped_ = false;
    since_sprint_ = 10;
    look_ = left_ = right_ = {};
}

}  // namespace ge
