#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include "shared_core/common/util/log.h"

namespace dm_client { class DeviceManagerClient; }

class NLUAgent {
public:
    explicit NLUAgent(dm_client::DeviceManagerClient* deviceManagerClient = nullptr);
    ~NLUAgent();

    bool Initialize();
    void Shutdown();

    int32_t ProcessUtterance(const std::string& text);

private:
    void InitializeNLUEngine();
    int32_t AnalyzeText(const std::string& text);
    std::map<std::string, std::string> GetDeviceIdPathList();
    int32_t ExecuteAction(const std::string& intent, const std::string& entities);

    bool _initialized = false;
    dm_client::DeviceManagerClient* _deviceManagerClient = nullptr;
};
