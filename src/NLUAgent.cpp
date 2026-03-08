#include "NLUAgent.h"
#include "DeviceClient.h"
#include "EndpointClient.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

// ─── 내부 유틸리티 ────────────────────────────────────────────────────────────

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

// str에서 token 제거 후 양쪽 공백 trim
std::string RemoveToken(std::string str, const std::string& token) {
    auto pos = str.find(token);
    if (pos != std::string::npos) {
        str.erase(pos, token.size());
    }
    // trim leading/trailing spaces
    auto start = str.find_first_not_of(" \t");
    auto end   = str.find_last_not_of(" \t");
    if (start == std::string::npos) return "";
    return str.substr(start, end - start + 1);
}

// src에 needle이 포함되는지 대소문자 무시 검사
bool ContainsIgnoreCase(const std::string& src, const std::string& needle) {
    if (needle.empty()) return false;
    return ToLower(src).find(ToLower(needle)) != std::string::npos;
}

// ─── intent 키워드 테이블 ─────────────────────────────────────────────────────

struct IntentKeyword {
    NLUIntent intent;
    std::string keyword;   // UTF-8
};

// 길이가 긴 키워드를 앞에 배치해 잘못된 부분 매칭 방지
const std::vector<IntentKeyword> kIntentKeywords = {
    // TURN_ON
    { NLUIntent::TURN_ON,     "켜줘"   },
    { NLUIntent::TURN_ON,     "켜봐"   },
    { NLUIntent::TURN_ON,     "켜라"   },
    { NLUIntent::TURN_ON,     "켜주세요"},
    { NLUIntent::TURN_ON,     "틀어줘"  },
    { NLUIntent::TURN_ON,     "틀어"   },
    { NLUIntent::TURN_ON,     "켜"     },
    { NLUIntent::TURN_ON,     "on"    },
    // TURN_OFF
    { NLUIntent::TURN_OFF,    "꺼줘"   },
    { NLUIntent::TURN_OFF,    "꺼봐"   },
    { NLUIntent::TURN_OFF,    "꺼라"   },
    { NLUIntent::TURN_OFF,    "꺼주세요"},
    { NLUIntent::TURN_OFF,    "꺼버려"  },
    { NLUIntent::TURN_OFF,    "꺼"     },
    { NLUIntent::TURN_OFF,    "off"   },
    // TURN_TOGGLE
    { NLUIntent::TURN_TOGGLE, "토글"   },
    { NLUIntent::TURN_TOGGLE, "toggle"},
    // QUERY_STATE
    { NLUIntent::QUERY_STATE, "상태"   },
    { NLUIntent::QUERY_STATE, "알려줘"  },
    { NLUIntent::QUERY_STATE, "조회"   },
    { NLUIntent::QUERY_STATE, "status" },
};

// 발화 텍스트에서 첫 번째로 매칭되는 intent 반환
// matched_keyword: 매칭된 키워드 (device name 추출용)
NLUIntent DetectIntent(const std::string& lowerText, std::string& matchedKeyword) {
    for (const auto& ik : kIntentKeywords) {
        const std::string lowerKw = ToLower(ik.keyword);
        if (lowerText.find(lowerKw) != std::string::npos) {
            matchedKeyword = ik.keyword;
            return ik.intent;
        }
    }
    matchedKeyword.clear();
    return NLUIntent::UNKNOWN;
}

} // namespace

// ─── NLUAgent ─────────────────────────────────────────────────────────────────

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

bool NLUAgent::Initialize() {
    if (_initialized) {
        LOG("NLUAgent already initialized");
        return true;
    }

    LOG("Initializing NLUAgent...");
    InitializeNLUEngine();

    _initialized = true;
    LOG("NLUAgent initialized successfully");

    DumpDeviceInfo();

    return true;
}

// 기기/endpoint/expose 전체 정보 출력 (C++ D-Bus client 검증용)
void NLUAgent::DumpDeviceInfo() {
    if (!_deviceManagerClient) return;

    auto devices = _deviceManagerClient->GetDevices();
    LOG("=== DumpDeviceInfo: %zu device(s) ===", devices.size());

    for (const auto& [deviceId, deviceClient] : devices) {
        dm_client::DeviceInfo info = deviceClient->GetInfo();
        LOG("[Device] id=%-20s name='%s' type=%s vendor=%s model=%s online=%s",
            info.deviceId.c_str(), info.name.c_str(), info.type.c_str(),
            info.vendor.c_str(), info.model.c_str(),
            info.online ? "true" : "false");

        auto endpoints = deviceClient->GetEndpoints();
        for (const auto& [epId, epClient] : endpoints) {
            dm_client::EndpointInfo epInfo = epClient->GetInfo();
            LOG("  [Endpoint] id=%s  exposes=%zu",
                epId.c_str(), epInfo.exposes.size());

            for (const auto& expose : epInfo.exposes) {
                const char* rw = (expose.access & 0x02) ? "W" : " ";
                const char* r  = (expose.access & 0x01) ? "R" : " ";
                const char* s  = (expose.access & 0x04) ? "S" : " ";
                LOG("    [Expose] %s%s%s  %-12s  type=%-10s  '%s'",
                    r, rw, s,
                    expose.property.c_str(),
                    expose.type.c_str(),
                    expose.label.c_str());
            }
        }
    }
    LOG("=== DumpDeviceInfo end ===");
}

void NLUAgent::Shutdown() {
    if (!_initialized) return;
    LOG("Shutting down NLUAgent...");
    _initialized = false;
    LOG("NLUAgent shutdown completed");
}

// STT 결과 텍스트 수신 → NLU 분석 → 기기 제어 (D-Bus 메서드 핸들러)
int32_t NLUAgent::ProcessUtterance(const std::string& text) {
    LOG("Processing utterance: %s", text.c_str());

    if (!_initialized) {
        ERROR("NLUAgent not initialized");
        return static_cast<int32_t>(core::ResultCode::INVALID_STATE);
    }

    if (text.empty()) {
        ERROR("Empty text provided");
        return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
    }

    NLUResult nluResult = AnalyzeText(text);

    if (nluResult.intent == NLUIntent::UNKNOWN) {
        WARN("Could not determine intent from utterance: %s", text.c_str());
        return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
    }

    return ExecuteAction(nluResult);
}

// ─── NLU 엔진 ─────────────────────────────────────────────────────────────────

void NLUAgent::InitializeNLUEngine() {
    // TODO: 외부 NLU 엔진(ML 모델 등) 초기화 로직
    LOG("NLU engine ready (rule-based)");
}

// 룰 기반 intent/entity 추출:
//   1. 키워드 테이블로 intent 탐지
//   2. 매칭된 키워드를 제거한 나머지 텍스트 → device name 후보
NLUResult NLUAgent::AnalyzeText(const std::string& text) {
    NLUResult result;
    const std::string lowerText = ToLower(text);

    std::string matchedKeyword;
    result.intent = DetectIntent(lowerText, matchedKeyword);

    if (result.intent == NLUIntent::UNKNOWN) {
        LOG("AnalyzeText: no intent found in '%s'", text.c_str());
        return result;
    }

    // 키워드를 제거한 나머지가 기기 이름 후보
    result.entity.deviceName = RemoveToken(text, matchedKeyword);
    result.entity.property   = "state";
    result.confidence        = 1.0f;

    LOG("AnalyzeText: intent=%d deviceName='%s'",
        static_cast<int>(result.intent),
        result.entity.deviceName.c_str());

    return result;
}

// ─── 기기 제어 ────────────────────────────────────────────────────────────────

// NLUResult → expose 매핑 → EndpointClient::SetState() 호출
int32_t NLUAgent::ExecuteAction(const NLUResult& nluResult) {
    if (!_deviceManagerClient) {
        ERROR("DeviceManagerClient not available");
        return static_cast<int32_t>(core::ResultCode::INVALID_STATE);
    }

    // 1. 기기 목록 조회
    auto devices = _deviceManagerClient->GetDevices();
    if (devices.empty()) {
        WARN("No devices registered in DeviceManager");
        return static_cast<int32_t>(core::ResultCode::NOT_FOUND);
    }

    // 2. 기기 이름으로 DeviceClient 탐색
    auto deviceClient = FindDeviceByName(devices, nluResult.entity.deviceName);
    if (!deviceClient) {
        WARN("Device not found for name query: '%s'", nluResult.entity.deviceName.c_str());
        return static_cast<int32_t>(core::ResultCode::NOT_FOUND);
    }
    LOG("Matched device: id=%s", deviceClient->GetDeviceId().c_str());

    // 3. Endpoint 목록 조회 (_global 우선, 없으면 첫 번째)
    auto endpoints = deviceClient->GetEndpoints();
    if (endpoints.empty()) {
        WARN("No endpoints for device %s", deviceClient->GetDeviceId().c_str());
        return static_cast<int32_t>(core::ResultCode::NOT_FOUND);
    }

    std::shared_ptr<dm_client::EndpointClient> targetEndpoint;
    auto it = endpoints.find("_global");
    if (it != endpoints.end()) {
        targetEndpoint = it->second;
    } else {
        targetEndpoint = endpoints.begin()->second;
    }
    LOG("Using endpoint: %s", targetEndpoint->GetEndpointId().c_str());

    // 4. expose 정보 조회 → 쓰기 가능(access & 0x02) 여부 확인
    const std::string& targetProperty = nluResult.entity.property;
    dm_client::EndpointInfo epInfo = targetEndpoint->GetInfo();

    bool exposeFound = false;
    for (const auto& expose : epInfo.exposes) {
        if (expose.property != targetProperty) continue;
        if (!(expose.access & 0x02)) {
            WARN("Expose '%s' is not writable (access=0x%x)", targetProperty.c_str(), expose.access);
            return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
        }
        exposeFound = true;
        break;
    }

    if (!exposeFound) {
        WARN("Expose property '%s' not found on endpoint %s",
             targetProperty.c_str(), targetEndpoint->GetEndpointId().c_str());
        return static_cast<int32_t>(core::ResultCode::NOT_FOUND);
    }

    // 5. intent → StateMap 변환
    dm_client::StateMap stateMap;
    switch (nluResult.intent) {
        case NLUIntent::TURN_ON:
            stateMap[targetProperty] = std::string("ON");
            break;
        case NLUIntent::TURN_OFF:
            stateMap[targetProperty] = std::string("OFF");
            break;
        case NLUIntent::TURN_TOGGLE:
            stateMap[targetProperty] = std::string("TOGGLE");
            break;
        case NLUIntent::SET_VALUE:
            if (!nluResult.entity.value.has_value()) {
                WARN("SET_VALUE intent but no value provided");
                return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
            }
            stateMap[targetProperty] = nluResult.entity.value.value();
            break;
        case NLUIntent::QUERY_STATE: {
            auto epState = targetEndpoint->GetState();
            auto stateIt = epState.state.find(targetProperty);
            if (stateIt != epState.state.end()) {
                // 상태 조회 결과 로그 (실제 서비스에서는 D-Bus 응답에 실어야 함)
                LOG("QueryState: property='%s' value=[variant]", targetProperty.c_str());
            } else {
                WARN("QueryState: property '%s' not found in endpoint state", targetProperty.c_str());
            }
            return static_cast<int32_t>(core::ResultCode::SUCCESS);
        }
        default:
            WARN("Unhandled intent: %d", static_cast<int>(nluResult.intent));
            return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
    }

    // 6. SetState 호출
    LOG("Calling SetState: device=%s endpoint=%s property=%s",
        deviceClient->GetDeviceId().c_str(),
        targetEndpoint->GetEndpointId().c_str(),
        targetProperty.c_str());

    core::ResultCode rc = targetEndpoint->SetState(stateMap);
    LOG("SetState result: %d", static_cast<int>(rc));

    return static_cast<int32_t>(rc);
}

// 기기 이름 후보(nameQuery)로 DeviceClient 탐색 (부분 일치, 대소문자 무시)
std::shared_ptr<dm_client::DeviceClient> NLUAgent::FindDeviceByName(
    const std::map<std::string, std::shared_ptr<dm_client::DeviceClient>>& devices,
    const std::string& nameQuery)
{
    if (nameQuery.empty()) {
        // 기기 이름 미지정 시 기기가 단 하나면 그것을 반환
        if (devices.size() == 1) {
            return devices.begin()->second;
        }
        WARN("FindDeviceByName: empty query and multiple devices (%zu)", devices.size());
        return nullptr;
    }

    // 1차: DeviceInfo.name 부분 일치
    for (const auto& [id, client] : devices) {
        dm_client::DeviceInfo info = client->GetInfo();
        if (ContainsIgnoreCase(info.name, nameQuery) ||
            ContainsIgnoreCase(nameQuery, info.name)) {
            return client;
        }
    }

    // 2차: deviceId 부분 일치 (ID로 직접 지정하는 경우)
    for (const auto& [id, client] : devices) {
        if (ContainsIgnoreCase(id, nameQuery)) {
            return client;
        }
    }

    return nullptr;
}
