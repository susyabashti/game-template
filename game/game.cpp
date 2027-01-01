// Where everything of this game comes together. app/game.h in the engine says what each function is for.
#include <algorithm>
#include <cmath>
#include <map>

#include "app/game.h"
#include "play/yard_show.h"
#include "sound/sounds.h"
#include "ui/interface.h"

namespace yard {
namespace {

class LanternYard : public Game {
public:
    explicit LanternYard(const Atlas& atlas, std::vector<Credit> credits) : screens_(atlas, machine_, std::move(credits)) {}

    bool load(const std::string& content, std::string& error) {
        if (!theme::load(content + "/ui/theme.json", error) || !load_map(content, "lantern-yard", map_, error)) return false;
        show_ = YardShow::create(content, map_, *scene_, error);
        const auto looks = load_looks(content + "/looks/lantern-yard.json", error);
        if (!show_ || !looks) return false;
        scene_->daylight.use(looks);
        scene_->daylight.set(Phase::kEvening);
        if (!sounds_.open(content, problem_)) problem_ = "There are no sounds: " + problem_;
        return true;
    }

    std::shared_ptr<Scene> scene() override { return scene_; }
    const CameraPose& camera() const override { return show_->camera(); }
    const Painter& painter() const override { return screens_.painter(); }

    void handle(const InputEvent& e) override {
        screens_.handle(e);
        if (!screens_.keeps_keys()) controls_.handle(e);
        if (e.what == InputEvent::What::kLoseFocus) {
            controls_.let_go(), rumble_.stop();
            if (screens_.screen() == Screen::kPlay && !sample_) screens_.show(Screen::kPause);
        }
    }
    void enter_text(std::string_view text) override { screens_.enter_text(text); }
    void set_pad_brand(PadBrand brand) override { screens_.ui().brand = brand; }
    bool wants_pointer() const override { return screens_.wants_pointer(); }
    bool playing() const override { return session_ != nullptr; }

    Settings& settings() override { return screens_.settings; }
    Machine& machine() override { return machine_; }
    void go_online(Online online) override { online_ = std::move(online); }
    std::vector<Ask> take_asks() override { return std::exchange(asks_, {}); }
    std::string to_copy() const override { return session_ ? session_->code : ""; }
    SpokenLine take_line() override {
        SpokenLine line = screens_.take_line();
        return line;
    }
    Motors motors() const override { return motors_; }
    void render(float* out, int frames) override { sounds_.render(out, frames); }
    std::string problem() const override { return problem_; }

    std::vector<std::string> screens() const override { return {"main", "together", "settings", "play", "lighting", "hurry", "pause", "won", "lost"}; }
    bool show_screen(std::string_view name) override;
    void update(float seconds, float2 pixels) override;

private:
    void begin(std::unique_ptr<Session> session, std::string why_not);
    void answer(Request r);
    void follow(float seconds);
    Hud hud() const;

    Machine machine_;
    std::shared_ptr<Scene> scene_ = std::make_shared<Scene>();
    MapFile map_;
    std::unique_ptr<YardShow> show_;
    Interface screens_;
    Sounds sounds_;
    ControlReader controls_;
    Online online_;
    std::unique_ptr<Session> session_;
    std::unique_ptr<Hud> sample_;                // Made-up numbers, for looking at a screen.
    float yaw_ = 0, pitch_ = 0, clock_ = 0;
    bool best_ = false;
    Rumble rumble_;
    Motors motors_;
    std::vector<Ask> asks_;
    std::string problem_;
};

void LanternYard::begin(std::unique_ptr<Session> session, std::string why_not) {
    if (!session) return screens_.notify(why_not.empty() ? "That did not work" : std::move(why_not));
    session_ = std::move(session);
    yaw_ = map_.rules.spawns[0].yaw, pitch_ = 0;
    controls_.let_go();
    screens_.show(Screen::kWaiting);
}

void LanternYard::answer(Request r) {
    std::string error;
    switch (r) {
        case Request::kPlay: begin(Session::start(map_.rules, machine_.player), ""); break;
        case Request::kHost: {
            std::string code;
            auto link = online_.host ? online_.host(kMostPlayers - 1, code, error) : nullptr;
            if (!link) return begin(nullptr, error);
            begin(Session::start(map_.rules, machine_.player, std::move(link)), "");
            session_->code = code;
            break;
        }
        case Request::kJoin: {
            auto link = online_.join ? online_.join(screens_.typed, error) : nullptr;
            begin(link ? Session::join(map_.rules, machine_.player, std::move(link)) : nullptr, error);
            break;
        }
        case Request::kResume: controls_.let_go(), screens_.show(Screen::kPlay); break;
        case Request::kAgain:
            if (session_) session_->client().again();
            break;
        case Request::kLeave:
            session_.reset(), sample_.reset();
            scene_->daylight.change_to(Phase::kEvening);
            screens_.show(Screen::kMain);
            break;
        case Request::kSaveSettings: asks_.push_back(Ask::kSaveSettings); break;
        case Request::kCopyCode: asks_.push_back(Ask::kCopy), screens_.notify("Copied. Send it to your friends"); break;
        case Request::kPaste: asks_.push_back(Ask::kPaste); break;
        case Request::kQuit: asks_.push_back(Ask::kQuit); break;
    }
}

Hud LanternYard::hud() const {
    if (sample_) return *sample_;
    Hud h;
    h.day = Rules().day;
    if (!session_) return h;
    const Client& c = session_->client();
    const State& s = c.state();
    h.stage = s.stage, h.left = s.stage == Stage::kPlaying ? c.left() : s.left, h.lamps = int(s.lamps.size()), h.code = session_->code, h.best = best_;
    for (const Lamp& l : s.lamps) h.burning += l.burns;
    if (const int ahead = c.lamp_ahead(); ahead >= 0) h.in_reach = true, h.progress = s.lamps[size_t(ahead)].progress;
    for (int i = 0; i < kMostPlayers; ++i)
        if (s.players[i].here) h.people.push_back({c.name_of(i), s.players[i].lit, i == c.you()});
    return h;
}

// One frame of a round.
void LanternYard::follow(float seconds) {
    const Settings& s = screens_.settings;
    controls_.bindings = s.bindings, controls_.tuning = s.tuning;
    Input input;
    if (screens_.screen() == Screen::kPlay) {
        const ControlState c = controls_.take(seconds);
        yaw_ += c.turn.x, pitch_ = clamp(pitch_ + c.turn.y, radians(-85), radians(85));
        input.move = c.move, input.jump = c.is_pressed(action::kJump), input.run = c.is_held(action::kSprint), input.use = c.is_held(action::kUse);
    }
    input.yaw = yaw_, input.pitch = pitch_;
    Client& client = session_->client();
    const bool still = session_->alone() && screens_.screen() != Screen::kPlay && screens_.screen() != Screen::kWaiting && screens_.screen() != Screen::kOver;
    if (!still) session_->update(seconds, input);

    if (const std::string why = client.problem(); !why.empty()) {
        answer(Request::kLeave);
        return screens_.notify(why);
    }
    const std::vector<Event> events = client.take_events();
    for (const Event& e : events) {
        if (e.what == Event::What::kJoined) screens_.notify(client.name_of(e.who) + " is here");
        if (e.what == Event::What::kLeft) screens_.notify(client.name_of(e.who) + " has left");
        if (e.what == Event::What::kLampLit) rumble_.feel({.heavy = 0.3f, .light = 0.6f, .lasts = 0.18f});
        if (e.what != Event::What::kStage) continue;
        const State& state = client.state();
        if (state.stage == Stage::kPlaying) yaw_ = state.players[client.you()].yaw, pitch_ = 0, controls_.let_go(), screens_.show(Screen::kPlay);
        if (state.stage != Stage::kWon && state.stage != Stage::kLost) continue;
        std::string& kept = screens_.settings.of_game["most-to-spare"];
        if ((best_ = state.stage == Stage::kWon && state.left > float(std::atof(kept.c_str())))) kept = std::to_string(state.left), asks_.push_back(Ask::kSaveSettings);
        screens_.show(Screen::kOver);
    }
    show_->play(*scene_, *session_, events, yaw_, pitch_, seconds, s);
    sounds_.play(s, *session_, events, map_, show_->camera(), seconds);
}

void LanternYard::update(float seconds, float2 pixels) {
    clock_ += seconds;
    sounds_.reading = machine_.reads_aloud;
    if (session_) {
        follow(seconds);
    } else {
        show_->menus(*scene_, seconds, screens_.settings);
        sounds_.menus(screens_.settings, seconds);
    }
    scene_->daylight.advance(seconds);
    animate(*scene_, clock_);
    screens_.update(seconds, pixels, hud(), bool(online_.host));
    sounds_.cue(screens_.ui().take_cue());
    for (const Request r : screens_.take_requests())
        if (!sample_ || r == Request::kLeave) answer(r);
    motors_ = rumble_.update(seconds, screens_.settings.vibration);
}

bool LanternYard::show_screen(std::string_view name) {
    const auto all = screens();
    if (std::find(all.begin(), all.end(), name) == all.end()) return false;
    session_.reset();
    sample_ = std::make_unique<Hud>(Hud{.left = 52, .burning = 5, .lamps = int(std::count_if(map_.rules.spots.begin(), map_.rules.spots.end(), [](const Spot& s) { return s.tag == "lamp"; }))});
    sample_->people = {{"Mia", 3, true}, {"Oskar", 2}};
    static const std::map<std::string_view, Screen> screens = {{"main", Screen::kMain}, {"together", Screen::kTogether}, {"settings", Screen::kSettings}, {"pause", Screen::kPause}, {"won", Screen::kOver}, {"lost", Screen::kOver}};
    const auto at = screens.find(name);
    if (name == "lighting") sample_->in_reach = true, sample_->progress = 0.6f;
    if (name == "hurry") sample_->left = 11, sample_->burning = 7;
    if (name == "won") sample_->stage = Stage::kWon, sample_->burning = sample_->lamps, sample_->left = 23, sample_->best = true;
    if (name == "lost") sample_->stage = Stage::kLost, sample_->left = 0;
    show_->light_up(float(sample_->burning) / float(sample_->lamps));
    scene_->daylight.set(at != screens.end() && at->second != Screen::kOver && at->second != Screen::kPause ? Phase::kEvening : phase_of(sample_->left / sample_->day));
    screens_.show(at == screens.end() ? Screen::kPlay : at->second);
    return true;
}

}  // namespace
}  // namespace yard

std::unique_ptr<ge::Game> ge::make_game(const std::string& content, const Atlas& atlas, std::string& error) {
    std::string no_credits;                      // Settings says so by itself.
    auto game = std::make_unique<yard::LanternYard>(atlas, read_credits(content, no_credits));
    if (!game->load(content, error)) return nullptr;
    return game;
}
