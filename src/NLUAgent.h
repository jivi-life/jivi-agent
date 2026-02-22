#pragma once

#include <string>
#include <memory>
#include <map>
#include "shared_core/common/util/log.h"
#include "shared_core/common/dbus_defs.h"
#include "shared_core/client/devicemanager/DeviceManagerClient.h"

class NLUAgent
{
public:
    explicit NLUAgent(dm_client::DeviceManagerClient* deviceManagerClient);
    ~NLUAgent();

    bool Initialize();
    void Shutdown();

    // DBus 메서드 핸들러
    int32_t ProcessUtterance(const std::string& text);

private:
    bool _initialized = false;
    dm_client::DeviceManagerClient* _deviceManagerClient = nullptr;

    // TODO: NLU 분석 엔진 초기화 및 설정
    void InitializeNLUEngine();

    // TODO: 실제 NLU 분석 로직
    int32_t AnalyzeText(const std::string& text);

    // DeviceManager 메서드 호출
    int32_t CallDeviceManagerMethod(const std::string& method, const std::string& parameters);
    std::map<std::string, std::string> GetDeviceIdPathList();

    // TODO: 분석 결과에 따른 적절한 액션 수행
    int32_t ExecuteAction(const std::string& intent, const std::string& entities);
};
