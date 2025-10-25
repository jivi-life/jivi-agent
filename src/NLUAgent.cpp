#include "NLUAgent.h"
#include "dbus/DBusClient.h"

NLUAgent::NLUAgent() : _initialized(false) {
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
    
    // TODO: NLU 엔진 초기화
    InitializeNLUEngine();
    
    _initialized = true;
    LOG("NLUAgent initialized successfully");
    return true;
}

void NLUAgent::Shutdown() {
    if (!_initialized) {
        return;
    }
    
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
    
    // 테스트: DeviceManager의 GetDeviceIdNameList 호출
    LOG("Testing DeviceManager call...");
    std::map<std::string, std::string> deviceList = GetDeviceIdNameList();
    
    LOG("Device list received:");
    for (const auto& pair : deviceList) {
        LOG("  Device ID: %s, Name: %s", pair.first.c_str(), pair.second.c_str());
    }
    
    // TODO: 실제 NLU 분석 수행
    int32_t result = AnalyzeText(text);
    
    return result;
}

void NLUAgent::InitializeNLUEngine() {
    // TODO: NLU 엔진 초기화 로직
    // - 모델 로딩
    // - 설정 파일 읽기
    // - 필요한 리소스 준비
    LOG("TODO: Initialize NLU Engine");
}

int32_t NLUAgent::AnalyzeText(const std::string& text) {
    // TODO: 실제 NLU 분석 로직 구현
    // - 의도(intent) 분석
    // - 엔티티(entity) 추출
    // - 신뢰도 계산
    
    LOG("TODO: Analyze text: %s", text.c_str());
    
    // 임시로 성공 반환
    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}

int32_t NLUAgent::CallDeviceManagerMethod(const std::string& method, const std::string& parameters) {
    // TODO: DeviceManager DBus 메서드 호출 구현
    // - DBus 프록시 생성
    // - 메서드 호출
    // - 결과 처리
    
    LOG("TODO: Call DeviceManager method: %s with params: %s", method.c_str(), parameters.c_str());
    
    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}

std::map<std::string, std::string> NLUAgent::GetDeviceIdNameList() {
    std::map<std::string, std::string> result;
    
    DBusClient* dbusClient = DBusClient::GetInstance();
    if (!dbusClient) {
        ERROR("DBusClient not available");
        return result;
    }
    
    std::vector<std::pair<std::string, std::string>> deviceList;
    if (dbusClient->GetDeviceIdNameList(deviceList)) {
        for (const auto& pair : deviceList) {
            result[pair.first] = pair.second;
        }
        LOG("Successfully retrieved %zu devices from DeviceManager", result.size());
    } else {
        ERROR("Failed to get device list from DeviceManager");
    }
    
    return result;
}

int32_t NLUAgent::ExecuteAction(const std::string& intent, const std::string& entities) {
    // TODO: 분석 결과에 따른 액션 실행
    // - 의도별 분기 처리
    // - DeviceManager 호출
    // - 다른 프로그램 호출
    
    LOG("TODO: Execute action for intent: %s, entities: %s", intent.c_str(), entities.c_str());
    
    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}
