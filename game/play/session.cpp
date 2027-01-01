#include "play/session.h"

#include <random>

namespace yard {

std::unique_ptr<Session> Session::start(const Map& map, const std::string& name, std::unique_ptr<ServerLink> friends) {
    std::unique_ptr<Session> s(new Session);
    s->near_ = std::make_unique<LocalNetwork>();
    ServerLink* link = &s->near_->server();
    if ((s->friends_ = std::move(friends))) s->both_ = std::make_unique<JoinedLinks>(*link, *s->friends_), link = s->both_.get();
    s->server_ = std::make_unique<Server>(map, *link, Rules(), std::random_device()());
    s->client_ = std::make_unique<Client>(map, s->near_->join(), name);
    return s;
}

std::unique_ptr<Session> Session::join(const Map& map, const std::string& name, std::unique_ptr<ClientLink> there) {
    std::unique_ptr<Session> s(new Session);
    s->client_ = std::make_unique<Client>(map, std::move(there), name);
    return s;
}

void Session::update(float seconds, const Input& input) {
    jump_ |= input.jump;
    owed_ += min(seconds, 0.25f);                // After a long stop the time that was missed stays missed.
    while (owed_ >= kStepSeconds) {
        owed_ -= kStepSeconds;
        Input now = input;
        now.jump = jump_, jump_ = false;
        client_->step(now);
        if (near_) near_->advance(kStepSeconds);
        if (server_) server_->step();
    }
}

float3 Session::eye() const {
    return mix(client_->me_before().motion.position, client_->me().motion.position, saturate(between())) + float3(0, kEye, 0);
}

}  // namespace yard
