// Runs the rules for everyone who is connected. The same code runs inside the app when you play alone or open your yard to
// friends, and as a program of its own on a rented machine (platforms/server).
#pragma once
#include <deque>

#include "online/messages.h"

namespace yard {

class Server {
public:
    Server(const Map& map, ServerLink& link, const Rules& rules = {}, uint32_t seed = 1) : yard_(map, rules, seed), link_(link), map_(fingerprint_of(map)) {}

    void step();                                 // kStepsPerSecond times a second.
    const Yard& yard() const { return yard_; }
    int people() const;

private:
    static uint32_t fingerprint_of(const Map& map);
    struct Seat {
        PeerId peer = 0;
        bool taken = false;
        std::deque<Input> waiting;               // Inputs that came, one for each step.
        Input last;
    };
    void hear(PeerId peer, const Bytes& bytes);
    void tell_names();
    int seat_of(PeerId peer) const;

    Yard yard_;
    ServerLink& link_;
    uint32_t map_, step_ = 0;
    Seat seats_[kMostPlayers];
    std::vector<ServerLink::Happening> heard_;
};

}  // namespace yard
