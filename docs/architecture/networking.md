# Playing together

One machine runs the rules, and everybody else is a guest of it. That machine is the app of whoever plays alone or opens the game
to friends, or the program `platforms/server` on a rented computer. All three use the same code.

| Part | Does |
| :--- | :--- |
| `game/rules` | The round itself. Runs only where the server is |
| `game/online/server` | Takes what players press, runs the rules, tells everybody what they may know |
| `game/online/client` | Guesses ahead for the player's own movement, and shows others smoothly, a tenth of a second late |
| `game/online/messages` | What is sent. Every number is checked when it arrives |
| `engine/net` | The link both use, and a pretend network with delays and losses for the tests |
| `platforms/common/network` | Real connections, encrypted with [netcode](../decisions/0001-engine.md), and the codes that friends type |

- **A player only asks.** They send which keys they press, never where they are or what they did. So cheating by changing the app
  gets nobody far.
- **Nobody is told what they must not know.** If a game has secrets, such as who is hidden where, the server leaves them out.
- **Both sides have to be the same build.** The name of the game, the map and the messages go into a number that is compared first.

To change what is sent, change `messages.h` and `messages.cpp` together, and run `game-online`: it plays a round over a network
that loses one message in ten.

## Where it works today

Friends on the same network can join with a code. Over the internet it works with a server that everybody can reach:

```bash
cmake -S . -B build -G Ninja && cmake --build build --target LanternYardServer
build/platforms/server/LanternYardServer --address 203.0.113.7
```

It prints the code to enter. Ask the owner before renting anything. A service that brings friends in different homes together
without a server of their own exists in Prop Hunt: see [More in Prop Hunt](../more-in-prop-hunt.md).
