#include "online/server.h"

#include <algorithm>

#include "scene/map_file.h"

namespace yard {

uint32_t Server::fingerprint_of(const Map& map) { return fingerprint(map); }

int Server::seat_of(PeerId peer) const {
    for (int i = 0; i < kMostPlayers; ++i)
        if (seats_[i].taken && seats_[i].peer == peer) return i;
    return -1;
}

int Server::people() const {
    return int(std::count_if(std::begin(seats_), std::end(seats_), [](const Seat& s) { return s.taken; }));
}

void Server::tell_names() {
    std::vector<std::string> names;
    for (int i = 0; i < kMostPlayers; ++i) names.push_back(yard_.player(i).name);
    for (const Seat& s : seats_)
        if (s.taken) link_.send(s.peer, pack(names), Delivery::kInOrder);
}

void Server::hear(PeerId peer, const Bytes& bytes) {
    BitReader in(bytes);
    Message kind;
    if (!read(in, kind)) return;
    const int seat = seat_of(peer);
    if (kind == Message::kHello && seat < 0) {
        Hello hello;
        if (!read(in, hello)) return;
        Welcome welcome;
        if (hello.version != kVersion) welcome.refused = "You have different versions of the game";
        else if (hello.map != map_) welcome.refused = "You have different versions of the map";
        else if ((welcome.you = yard_.join(hello.name)) < 0) welcome.you = 0, welcome.refused = "The yard is full";
        link_.send(peer, pack(welcome), Delivery::kInOrder);
        if (!welcome.refused.empty()) return;
        seats_[welcome.you] = {.peer = peer, .taken = true};
        if (yard_.stage() == Stage::kWaiting) yard_.begin();
        tell_names();
    } else if (kind == Message::kInputs && seat >= 0) {
        std::vector<Input> latest;
        if (!read(in, latest)) return;
        Seat& s = seats_[seat];
        for (const Input& i : latest)
            if (i.number > (s.waiting.empty() ? s.last.number : s.waiting.back().number)) s.waiting.push_back(i);
        while (s.waiting.size() > 12) s.waiting.pop_front();  // Nobody saves up steps to use all at once.
    } else if (kind == Message::kAgain && seat >= 0 && (yard_.stage() == Stage::kWon || yard_.stage() == Stage::kLost)) {
        yard_.begin();
    }
}

void Server::step() {
    heard_.clear();
    link_.receive(heard_);
    for (const auto& h : heard_) {
        if (h.kind == ServerLink::Happening::Kind::kMessage) hear(h.peer, h.bytes);
        const int seat = seat_of(h.peer);
        if (h.kind == ServerLink::Happening::Kind::kLeft && seat >= 0) yard_.leave(seat), seats_[seat] = {}, tell_names();
    }
    Input inputs[kMostPlayers];
    for (int i = 0; i < kMostPlayers; ++i) {
        Seat& s = seats_[i];
        if (!s.taken) continue;
        if (!s.waiting.empty()) s.last = s.waiting.front(), s.waiting.pop_front();
        else s.last.jump = false;                // Nothing came in time. They go on as they were, but don't jump again.
        inputs[i] = s.last;
    }
    yard_.step(inputs);
    if (++step_ % 2 == 0) {
        State state{.step = step_, .stage = yard_.stage(), .left = yard_.left(), .lamps = yard_.lamps()};
        for (int i = 0; i < kMostPlayers; ++i) state.players[i] = yard_.player(i), state.used[i] = seats_[i].last.number;
        const Bytes bytes = pack(state);
        for (const Seat& s : seats_)
            if (s.taken) link_.send(s.peer, bytes, Delivery::kNewest);
    }
    link_.flush();
}

}  // namespace yard
