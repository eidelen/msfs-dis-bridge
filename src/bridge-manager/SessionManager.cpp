#include "SessionManager.hpp"
#include <iostream>

SessionManager::~SessionManager() {
    stopAll();
}

bool SessionManager::hasSession(const std::string& name) const {
    for (const auto& session : sessions_)
        if (session->getName() == name) return true;
    return false;
}

bool SessionManager::addSession(uint32_t cfgIndex, const std::string& name) {
    if (hasSession(name)) return false;
    // Each SimConnect configuration represents a different aircraft.
    auto identity = identity_;
    if (cfgIndex > 65535u - identity.entity) {
        std::cerr << "DIS entity number exceeds 65535 for configuration " << cfgIndex << '\n';
        return false;
    }
    identity.entity += cfgIndex;
    auto s = std::make_unique<SimSession>(cfgIndex, name, identity);
    if (!s->start()) {
        std::cerr << "Failed to start " << name << "\n";
        return false;
    }
    sessions_.push_back(std::move(s));
    return true;
}

bool SessionManager::stopSessionByIp(const std::string& ip) {
    // For simplicity, assume session name is "MSFS_<ip>"
    std::string targetName = "MSFS_" + ip;
    for (auto it = sessions_.begin(); it != sessions_.end(); ++it) {
        if ((*it)->getName() == targetName) {
            (*it)->stop();
            sessions_.erase(it);
            return true;
        }
    }
    return false;
}

void SessionManager::stopAll() {
    for (auto& s : sessions_) {
        if (s) s->stop();
    }
    sessions_.clear();
}
