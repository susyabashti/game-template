// What a game needs to let friends in, over the network that this machine is on.
#pragma once
#include "app/game.h"

namespace ge {

// For Game::go_online(). Hosting tries a few ports, in case one is taken.
Online friends_on_this_network();

}  // namespace ge
