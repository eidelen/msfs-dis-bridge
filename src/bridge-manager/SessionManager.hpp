#pragma once
#include "SimSession.hpp"
#include <vector>
#include <memory>

class SessionManager {
public:
    explicit SessionManager(const DisIdentity& identity = {}) : identity_(identity) {}
    ~SessionManager();

    bool addSession(uint32_t cfgIndex, const std::string& name);
    bool stopSessionByIp(const std::string& ip);
    void stopAll();
    bool hasSession(const std::string& name) const;

private:
    DisIdentity identity_;
    std::vector<std::unique_ptr<SimSession>> sessions_;
};
