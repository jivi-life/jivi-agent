#include "NLUAgent.h"
#include "shared_core/client/devicemanager/DeviceClient.h"

NLUAgent::NLUAgent(dm_client::DeviceManagerClient* deviceManagerClient)
    : _initialized(false)
    , _deviceManagerClient(deviceManagerClient)
{
    LOG("NLUAgent constructor called");
}

NLUAgent::~NLUAgent() {
    Shutdown();
    LOG("NLUAgent destructor called");
}

// NLU 엔진 초기화 및 서비스 준비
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

// 리소스 정리 및 서비스 종료
void NLUAgent::Shutdown() {
    if (!_initialized) {
        return;
    }

    LOG("Shutting down NLUAgent...");

    _initialized = false;
    LOG("NLUAgent shutdown completed");
}

// STT 결과 텍스트를 받아 NLU 분석 후 액션 수행 (D-Bus 메서드 핸들러)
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

    // 테스트: DeviceManager의 GetDeviceIdPathList 호출
    LOG("Testing DeviceManager call...");
    std::map<std::string, std::string> deviceList = GetDeviceIdPathList();

    LOG("Device list received:");
    for (const auto& pair : deviceList) {
        LOG("  Device ID: %s, Path: %s", pair.first.c_str(), pair.second.c_str());
    }

    // TODO: 실제 NLU 분석 수행
    int32_t result = AnalyzeText(text);

    return result;
}

// NLU 엔진 초기화 (모델 로딩, 설정 파일 읽기 등)
void NLUAgent::InitializeNLUEngine() {
    // TODO: NLU 엔진 초기화 로직
    // - 모델 로딩
    // - 설정 파일 읽기
    // - 필요한 리소스 준비
    LOG("TODO: Initialize NLU Engine");
}

// 발화 텍스트에서 의도(intent)와 엔티티(entity) 추출
int32_t NLUAgent::AnalyzeText(const std::string& text) {
    // TODO: 실제 NLU 분석 로직 구현
    // - 의도(intent) 분석
    // - 엔티티(entity) 추출
    // - 신뢰도 계산

    LOG("TODO: Analyze text: %s", text.c_str());

    // 임시로 성공 반환
    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}

// DeviceManager D-Bus 메서드 범용 호출
int32_t NLUAgent::CallDeviceManagerMethod(const std::string& method, const std::string& parameters) {
    // TODO: DeviceManager DBus 메서드 호출 구현
    // - 메서드 호출
    // - 결과 처리

    LOG("TODO: Call DeviceManager method: %s with params: %s", method.c_str(), parameters.c_str());

    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}

// DeviceManager로부터 deviceId → D-Bus 경로 맵 조회
std::map<std::string, std::string> NLUAgent::GetDeviceIdPathList() {
    std::map<std::string, std::string> result;

    if (!_deviceManagerClient) {
        ERROR("DeviceManagerClient not available");
        return result;
    }

    auto devices = _deviceManagerClient->GetDevices();
    for (const auto& [deviceId, deviceClient] : devices) {
        result[deviceId] = deviceClient->GetObjectPath();
    }
    LOG("Successfully retrieved %zu devices from DeviceManager", result.size());

    return result;
}

// 분석 결과(intent, entities)에 따라 기기 제어 액션 수행
int32_t NLUAgent::ExecuteAction(const std::string& intent, const std::string& entities) {
    // TODO: 분석 결과에 따른 액션 실행
    // - 의도별 분기 처리
    // - DeviceManager 호출
    // - 다른 서비스 호출

    LOG("TODO: Execute action for intent: %s, entities: %s", intent.c_str(), entities.c_str());

    return static_cast<int32_t>(dbus::ResultCode::SUCCESS);
}
