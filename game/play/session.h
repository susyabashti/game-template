// One visit to the yard, from Play until the player leaves. Alone, with a server in the same app; hosting, where that server
// also lets friends in; or as a guest in somebody else's.
#pragma once
#include <memory>
#include <string>

#include "app/game.h"
#include "net/local_link.h"
#include "online/client.h"
#include "online/server.h"

namespace yard {

class Session {
public:
    // Without `friends` it is for one player.
    static std::unique_ptr<Session> start(const Map& map, const std::string& name, std::unique_ptr<ServerLink> friends = nullptr);
    static std::unique_ptr<Session> join(const Map& map, const std::string& name, std::unique_ptr<ClientLink> there);

    // `input` holds for all steps that fit into these seconds. A jump counts once.
    void update(float seconds, const Input& input);
    // How far the time is between the last step and the next, 0 to 1.
    float between() const { return float(owed_ / kStepSeconds); }
    float3 eye() const;                          // Where the player looks from just now.

    Client& client() { return *client_; }
    const Client& client() const { return *client_; }
    bool alone() const { return server_ && !friends_; }  // Then Pause stops the time.
    std::string code;                            // For friends, if it is open to them.

private:
    Session() = default;
    std::unique_ptr<LocalNetwork> near_;
    std::unique_ptr<ServerLink> friends_, both_;
    std::unique_ptr<Server> server_;
    std::unique_ptr<Client> client_;
    double owed_ = 0;
    bool jump_ = false;
};

}  // namespace yard
