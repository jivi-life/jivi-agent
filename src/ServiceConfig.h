#pragma once

#include <cstdlib>
#include <stdexcept>
#include <string>

namespace jivi::agent {

struct ServiceConfig {
    std::string deviceManagerHost   = "localhost";
    int         deviceManagerPort   = 8095;

    std::string automationHost      = "localhost";
    int         automationPort      = 8096;

    std::string inferenceHost       = "localhost";
    int         inferencePort       = 8094;

    static ServiceConfig FromEnvironment() {
        ServiceConfig cfg;
        if (const char* h = std::getenv("DEVICE_MANAGER_HOST"))
            cfg.deviceManagerHost = h;
        if (const char* p = std::getenv("DEVICE_MANAGER_PORT"))
            cfg.deviceManagerPort = parsePort(p, cfg.deviceManagerPort);

        if (const char* h = std::getenv("AUTOMATION_SERVICE_HOST"))
            cfg.automationHost = h;
        if (const char* p = std::getenv("AUTOMATION_SERVICE_PORT"))
            cfg.automationPort = parsePort(p, cfg.automationPort);

        if (const char* h = std::getenv("INFERENCE_SERVICE_HOST"))
            cfg.inferenceHost = h;
        if (const char* p = std::getenv("INFERENCE_SERVICE_PORT"))
            cfg.inferencePort = parsePort(p, cfg.inferencePort);

        return cfg;
    }

private:
    static int parsePort(const char* value, int fallback) {
        try {
            return std::stoi(value);
        } catch (...) {
            return fallback;
        }
    }
};

} // namespace jivi::agent
