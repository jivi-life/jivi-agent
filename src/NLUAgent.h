#pragma once

#include <string>
#include <memory>
#include <map>
#include "common/util/log.h"
#include "common/dbus/dbus_defs.h"

// Forward declarations
class DBusClient;

class NLUAgent
{
public:
    NLUAgent();
    ~NLUAgent();

    bool Initialize();
    void Shutdown();

    // DBus 메서드 핸들러
    int32_t ProcessUtterance(const std::string& text);

private:
    bool _initialized;
    
    // TODO: NLU 분석 엔진 초기화 및 설정
    void InitializeNLUEngine();
    
    // TODO: 실제 NLU 분석 로직
    int32_t AnalyzeText(const std::string& text);
    
    // DeviceManager DBus 메서드 호출 (DBusClient 사용)
    int32_t CallDeviceManagerMethod(const std::string& method, const std::string& parameters);
    std::map<std::string, std::string> GetDeviceIdNameList();
    
    // TODO: 분석 결과에 따른 적절한 액션 수행
    int32_t ExecuteAction(const std::string& intent, const std::string& entities);
};
