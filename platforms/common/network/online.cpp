#include "network/online.h"

#include "network/socket_link.h"

namespace ge {

Online friends_on_this_network() {
    Online o;
    o.host = [](int guests, std::string& code, std::string& error) -> std::unique_ptr<ServerLink> {
        const auto address = own_address();
        if (!address) return error = "This machine is not on any network", nullptr;
        Invite invite{.address = *address, .secret = new_secret()};
        for (invite.port = 40100; invite.port < 40110; ++invite.port)
            if (auto link = SocketServer::open(invite, guests)) return code = invite.code(), std::move(link);
        return error = "Friends could not be let in", nullptr;
    };
    o.join = [](const std::string& code, std::string& error) -> std::unique_ptr<ClientLink> {
        const auto invite = read_invite(code);
        if (!invite) return error = "That is not a whole code", nullptr;
        auto link = SocketClient::open(*invite);
        if (!link) error = "There is no network";
        return link;
    };
    return o;
}

}  // namespace ge
