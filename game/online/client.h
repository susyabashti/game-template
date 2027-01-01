// What one player's machine knows of the yard. Their own walking is worked out here at once and corrected when the server
// says otherwise. The others are shown a tenth of a second late, so that they move smoothly.
#pragma once
#include <deque>
#include <memory>
#include <utility>

#include "online/messages.h"

namespace yard {

// Something to see or hear.
struct Event {
    enum class What : uint8_t { kLampLit, kLampOut, kStage, kJumped, kLanded, kJoined, kLeft } what;
    int who = -1;                                // A lamp for the first two, a player for the others.
    float3 at;
    float hard = 0;                              // How hard they landed, in metres a second.
};

class Client {
public:
    Client(const Map& map, std::unique_ptr<ClientLink> link, const std::string& name);

    void step(Input input);                      // kStepsPerSecond times a second.
    void again() { link_->send(pack_again(), Delivery::kInOrder); }

    bool playing() const { return you_ >= 0 && known_; }
    std::string problem() const;                 // Why it is over, or empty.
    int you() const { return you_; }
    const Player& me() const { return me_; }
    const Player& me_before() const { return before_; }  // One step ago, to draw the moments in between.
    // Everyone else, as they were a moment ago. `here` says who is there.
    Player other(int n) const;
    const std::string& name_of(int n) const { return names_[size_t(n)]; }
    const State& state() const { return state_; }
    float left() const { return max(state_.left - float(steps_since_) * kStepSeconds, 0.f); }
    int lamp_ahead() const { return state_.stage == Stage::kPlaying ? lamp_in_reach(me_, state_.lamps, solids_, rules_.reach) : -1; }
    const Solids& solids() const { return solids_; }
    std::vector<Event> take_events() { return std::exchange(events_, {}); }
    int ping_ms() const { return link_->ping_ms(); }

private:
    void hear(const Bytes& bytes);
    void take_over(const State& now);

    Solids solids_;
    Rules rules_;
    std::unique_ptr<ClientLink> link_;
    Hello hello_;
    bool said_hello_ = false, known_ = false;
    std::string refused_;
    int you_ = -1, steps_since_ = 0;
    uint32_t number_ = 0;
    Player me_, before_;
    std::vector<Input> unanswered_;              // Inputs that are not in any state yet.
    State state_;
    std::deque<State> past_;
    double shown_ = 0;                           // The step at which the others are shown.
    std::vector<std::string> names_ = std::vector<std::string>(kMostPlayers);
    std::vector<Event> events_;
};

}  // namespace yard
