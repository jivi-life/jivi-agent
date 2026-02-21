#include "NLUAgent.h"
#include "shared_core/client/devicemanager/DeviceClient.h"
#include "shared_core/client/devicemanager/DeviceManagerClient.h"
#include "shared_core/common/dbus_defs.h"
#include "shared_core/common/util/log.h"

NLUAgent::NLUAgent(dm_client::DeviceManagerClient* deviceManagerClient)
    : _deviceManagerClient(deviceManagerClient)
{
    LOG("NLUAgent constructor called");
}

NLUAgent::~NLUAgent() {
    Shutdown();
    LOG("NLUAgent destructor called");
}

bool NLUAgent::Initialize() {
    if (_initialized) {
        LOG("NLUAgent already initialized");
        return true;
    }

    LOG("Initializing NLUAgent...");
    InitializeNLUEngine();
    _initialized = true;
    LOG("NLUAgent initialized successfully");
    return true;
}

void NLUAgent::Shutdown() {
    if (!_initialized) return;
    LOG("Shutting down NLUAgent...");
    _initialized = false;
    LOG("NLUAgent shutdown completed");
}

int32_t NLUAgent::ProcessUtterance(const std::string& text) {
    LOG("Processing utterance: %s", text.c_str());

    if (!_initialized) {
        ERROR("NLUAgent not initialized");
        return static_cast<int32_t>(dbus::ResultCode::INVALID_STATE);
    }

    if (text.empty()) {
        ERROR("Empty text provided");
        return static_cast<int32_t>(dbus::ResultCode::INVALID_ARGUMENT);
    }

    if (_deviceManagerClient) {
        std::map<std::string, std::string> deviceList = GetDeviceIdPathList();
        LOG("Device list: %zu devices", deviceList.size());
        for (const auto& [id, path] : deviceList) {
            LOG("  Device ID: %s, Path: %s", id.c_str(), path.c_str());
        }
    }

    int32_t result = AnalyzeText(text);
    return result;
}

void NLUAgent::InitializeNLUEngine() {
    LOG("TODO: Initialize NLU Engine");
}

int32_t NLUAgent::AnalyzeText(const std::string& text) {
    LOG("TODO: Analyze text: %s", text.c_str());
    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}

std::map<std::string, std::string> NLUAgent::GetDeviceIdPathList() {
    std::map<std::string, std::string> result;
    if (!_deviceManagerClient) {
        WARN("DeviceManagerClient not available");
        return result;
    }
    try {
        auto devices = _deviceManagerClient->GetDevices();
        for (const auto& [deviceId, client] : devices) {
            if (client) {
                result[deviceId] = client->GetObjectPath();
            }
        }
        LOG("Retrieved %zu devices from DeviceManager", result.size());
    } catch (const std::exception& e) {
        ERROR("Failed to get device list from DeviceManager: %s", e.what());
    }
    return result;
}

int32_t NLUAgent::ExecuteAction(const std::string& intent, const std::string& entities) {
    LOG("TODO: Execute action for intent: %s, entities: %s", intent.c_str(), entities.c_str());
    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}
