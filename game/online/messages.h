// What a player's machine and the server say to each other, packed into bits. Both sides read packets from strangers, so
// every read function returns false for anything that does not fit.
#pragma once
#include <string>
#include <vector>

#include "net/link.h"
#include "rules/yard.h"

namespace yard {

constexpr uint32_t kVersion = 1;                 // Raise it whenever anything in this file or in the rules changes.

enum class Message : uint8_t { kHello, kWelcome, kNames, kInputs, kState, kAgain };

struct Hello {
    uint32_t version = kVersion, map = 0;        // The map's fingerprint().
    std::string name;
};
struct Welcome {
    int you = 0;
    std::string refused;                         // Why not, if they cannot join.
};
// All of the yard, as it goes to everyone thirty times a second.
struct State {
    uint32_t step = 0, used[kMostPlayers] = {};  // The last input of each player that is in it.
    Stage stage = Stage::kWaiting;
    float left = 0;
    std::vector<Lamp> lamps;
    Player players[kMostPlayers];                // Without their names. Those go separately, when they change.
};

Bytes pack(const Hello& m);
Bytes pack(const Welcome& m);
Bytes pack(const std::vector<std::string>& names);
Bytes pack(const std::vector<Input>& latest);    // The last few, so that a lost packet does no harm.
Bytes pack(const State& m);
Bytes pack_again();

// Which one it is. The functions below read what follows.
bool read(BitReader& in, Message& kind);
bool read(BitReader& in, Hello& m);
bool read(BitReader& in, Welcome& m);
bool read(BitReader& in, std::vector<std::string>& names);
bool read(BitReader& in, std::vector<Input>& latest);
bool read(BitReader& in, State& m, const std::vector<Lamp>& lamps);

}  // namespace yard
