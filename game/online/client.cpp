#include "online/client.h"

#include <algorithm>

#include "scene/map_file.h"

namespace yard {
namespace {
constexpr double kBehind = 6;                    // Steps. Enough for two states to be lost on the way.
}

Client::Client(const Map& map, std::unique_ptr<ClientLink> link, const std::string& name)
    : solids_(map.solids, shapes(), map.waters), link_(std::move(link)), hello_{.map = fingerprint(map), .name = name} {
    for (const Spot& s : map.spots)
        if (s.tag == "lamp") state_.lamps.push_back({s.at});
    me_.motion.position = before_.motion.position = map.spawns[0].at;
    me_.yaw = before_.yaw = map.spawns[0].yaw;
}

std::string Client::problem() const {
    if (!refused_.empty()) return refused_;
    if (link_->state() != ClientLink::State::kClosed) return {};
    const std::string why = link_->why_closed();
    return why.empty() ? "The connection is gone" : why;
}

void Client::take_over(const State& now) {
    if (known_ && now.step <= state_.step) return;  // It was overtaken on the way.
    if (known_) {
        for (size_t i = 0; i < now.lamps.size(); ++i)
            if (now.lamps[i].burns != state_.lamps[i].burns) events_.push_back({now.lamps[i].burns ? Event::What::kLampLit : Event::What::kLampOut, int(i), now.lamps[i].at});
        for (int i = 0; i < kMostPlayers; ++i)
            if (now.players[i].here != state_.players[i].here && i != you_) events_.push_back({now.players[i].here ? Event::What::kJoined : Event::What::kLeft, i, now.players[i].motion.position});
    }
    if (!known_ || now.stage != state_.stage) events_.push_back({Event::What::kStage});
    state_ = now, known_ = true, steps_since_ = 0;
    past_.push_back(now);
    while (past_.size() > 20) past_.pop_front();

    // Back to what the server says, and from there again through everything it has not seen yet.
    std::erase_if(unanswered_, [&](const Input& i) { return i.number <= now.used[you_]; });
    Player p = now.players[you_];
    const float yaw = me_.yaw, pitch = me_.pitch;
    for (const Input& i : unanswered_) move(p, i, solids_);
    p.yaw = yaw, p.pitch = pitch;
    const float3 off = p.motion.position - me_.motion.position;
    me_ = p;
    if (length(off) > 1.5f) before_ = me_;       // A new place, such as the start of a round. Else the step in between hides it.
    else before_.motion.position = before_.motion.position + off;
}

void Client::hear(const Bytes& bytes) {
    BitReader in(bytes);
    Message kind;
    if (!read(in, kind)) return;
    if (kind == Message::kWelcome) {
        Welcome w;
        if (!read(in, w)) return;
        refused_ = w.refused;
        if (refused_.empty()) you_ = w.you;
    } else if (kind == Message::kNames) {
        std::vector<std::string> names;
        if (read(in, names)) names_ = names;
    } else if (kind == Message::kState && you_ >= 0) {
        State s;
        if (read(in, s, state_.lamps)) take_over(s);
    }
}

void Client::step(Input input) {
    std::vector<Bytes> messages;
    link_->receive(messages);
    for (const Bytes& b : messages) hear(b);
    if (link_->state() == ClientLink::State::kOpen && !said_hello_) said_hello_ = true, link_->send(pack(hello_), Delivery::kInOrder);
    if (playing()) {
        ++steps_since_;
        input.number = ++number_;
        unanswered_.push_back(input);
        if (unanswered_.size() > 120) unanswered_.erase(unanswered_.begin());
        before_ = me_;
        const bool stood = me_.motion.grounded;
        const MotionEvents did = move(me_, input, solids_);
        if (did.jumped) events_.push_back({Event::What::kJumped, you_, me_.motion.position});
        if (did.landed > 0 && !stood) events_.push_back({Event::What::kLanded, you_, me_.motion.position, did.landed});
        link_->send(pack(unanswered_), Delivery::kNewest);
        // The clock of the others. It drifts towards where it should be, so that no single late packet shows.
        const double wanted = double(state_.step) + steps_since_ - kBehind;
        shown_ = std::abs(wanted - shown_) > 30 ? wanted : shown_ + 1 + 0.05 * (wanted - shown_ - 1);
    }
    link_->flush();
}

Player Client::other(int n) const {
    if (past_.empty()) return {};
    const State *a = &past_.front(), *b = a;
    for (const State& s : past_) {
        b = &s;
        if (double(s.step) >= shown_) break;
        a = &s;
    }
    const Player &from = a->players[n], &to = b->players[n];
    if (!from.here || !to.here || a == b || length(to.motion.position - from.motion.position) > 1.5f) return to;
    const float k = saturate(float((shown_ - a->step) / double(b->step - a->step)));
    Player p = to;
    p.motion.position = mix(from.motion.position, to.motion.position, k);
    float turn = to.yaw - from.yaw;
    turn -= 2 * kPi * std::round(turn / (2 * kPi));
    p.yaw = from.yaw + turn * k;
    return p;
}

}  // namespace yard
