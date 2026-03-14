#include "JiviAgent.h"
#include "DeviceClient.h"
#include "EndpointClient.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

// ─── 내부 유틸리티 ────────────────────────────────────────────────────────────

namespace {

// ASCII 범위만 소문자 변환 (한국어 UTF-8 바이트는 그대로 통과)
std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

// str에서 token을 제거하고 앞뒤 공백 trim
// 예: RemoveToken("플러그 켜줘", "켜줘") → "플러그"
std::string RemoveToken(std::string str, const std::string& token) {
    auto pos = str.find(token);
    if (pos != std::string::npos) str.erase(pos, token.size());
    auto start = str.find_first_not_of(" \t");
    auto end   = str.find_last_not_of(" \t");
    if (start == std::string::npos) return "";
    return str.substr(start, end - start + 1);
}

// src 안에 needle이 포함되는지 대소문자 무시 검사 (ASCII only)
bool ContainsIgnoreCase(const std::string& src, const std::string& needle) {
    if (needle.empty()) return false;
    return ToLower(src).find(ToLower(needle)) != std::string::npos;
}

// ─── intent 키워드 테이블 ─────────────────────────────────────────────────────

struct IntentKeyword {
    NLUIntent   intent;
    std::string keyword;  // UTF-8
};

// 긴 키워드를 앞에 배치 → 짧은 키워드("켜")가 "켜줘" 안에서 오매칭되지 않도록
const std::vector<IntentKeyword> kIntentKeywords = {
    { NLUIntent::TURN_ON,     "켜줘"    },
    { NLUIntent::TURN_ON,     "켜봐"    },
    { NLUIntent::TURN_ON,     "켜라"    },
    { NLUIntent::TURN_ON,     "켜주세요" },
    { NLUIntent::TURN_ON,     "틀어줘"  },
    { NLUIntent::TURN_ON,     "틀어"    },
    { NLUIntent::TURN_ON,     "켜"      },
    { NLUIntent::TURN_ON,     "on"      },
    { NLUIntent::TURN_OFF,    "꺼줘"    },
    { NLUIntent::TURN_OFF,    "꺼봐"    },
    { NLUIntent::TURN_OFF,    "꺼라"    },
    { NLUIntent::TURN_OFF,    "꺼주세요" },
    { NLUIntent::TURN_OFF,    "꺼버려"  },
    { NLUIntent::TURN_OFF,    "꺼"      },
    { NLUIntent::TURN_OFF,    "off"     },
    { NLUIntent::TURN_TOGGLE, "토글"    },
    { NLUIntent::TURN_TOGGLE, "toggle"  },
    { NLUIntent::QUERY_STATE, "상태"    },
    { NLUIntent::QUERY_STATE, "알려줘"  },
    { NLUIntent::QUERY_STATE, "조회"    },
    { NLUIntent::QUERY_STATE, "status"  },
};

// lowerText에서 첫 매칭 intent를 반환하고 matchedKeyword에 해당 키워드를 저장
// matchedKeyword는 이후 발화에서 기기 이름 후보를 추출할 때 사용
NLUIntent DetectIntent(const std::string& lowerText, std::string& matchedKeyword) {
    for (const auto& ik : kIntentKeywords) {
        if (lowerText.find(ToLower(ik.keyword)) != std::string::npos) {
            matchedKeyword = ik.keyword;
            return ik.intent;
        }
    }
    matchedKeyword.clear();
    return NLUIntent::UNKNOWN;
}

} // namespace

// ─── JiviAgent ─────────────────────────────────────────────────────────────────

JiviAgent::JiviAgent(dm_client::DeviceManagerClient* deviceManagerClient)
    : _initialized(false)
    , _deviceManagerClient(deviceManagerClient)
{
    LOG("JiviAgent constructor called");
}

JiviAgent::~JiviAgent() {
    Shutdown();
    LOG("JiviAgent destructor called");
}

bool JiviAgent::Initialize() {
    if (_initialized) {
        LOG("JiviAgent already initialized");
        return true;
    }

    LOG("Initializing JiviAgent...");
    InitializeNLUEngine();

    _initialized = true;
    LOG("JiviAgent initialized successfully");
    DumpDeviceInfo();

    return true;
}

// 기기/endpoint/expose 전체 정보 출력 (C++ D-Bus client 검증용)
void JiviAgent::DumpDeviceInfo() {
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

void JiviAgent::Shutdown() {
    if (!_initialized) return;
    LOG("Shutting down JiviAgent...");
    _initialized = false;
    LOG("JiviAgent shutdown completed");
}

// STT 결과 텍스트 수신 → NLU 분석 → 기기 제어 (D-Bus 메서드 핸들러)
int32_t JiviAgent::ProcessSTT(const std::string& text) {
    // Whisper STT 출력 앞뒤 공백 제거
    auto trimmed = text;
    auto start = trimmed.find_first_not_of(" \t\r\n");
    auto end   = trimmed.find_last_not_of(" \t\r\n");
    trimmed = (start == std::string::npos) ? "" : trimmed.substr(start, end - start + 1);

    LOG("Processing utterance: '%s'", trimmed.c_str());

    if (!_initialized) {
        ERROR("JiviAgent not initialized");
        return static_cast<int32_t>(core::ResultCode::INVALID_STATE);
    }

    if (trimmed.empty()) {
        ERROR("Empty text provided");
        return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
    }

    NLUResult nluResult = AnalyzeText(trimmed);

    if (nluResult.intent == NLUIntent::UNKNOWN) {
        WARN("Could not determine intent from utterance: %s", text.c_str());
        return static_cast<int32_t>(core::ResultCode::INVALID_ARGUMENT);
    }

    return ExecuteAction(nluResult);
}

// ─── NLU 엔진 ─────────────────────────────────────────────────────────────────

void JiviAgent::InitializeNLUEngine() {
    // TODO: 외부 NLU 엔진(ML 모델 등) 초기화 로직
    LOG("NLU engine ready (rule-based)");
}

// 룰 기반 intent/entity 추출:
//   1. 키워드 테이블로 intent 탐지
//   2. 매칭된 키워드를 제거한 나머지 텍스트 → device name 후보
NLUResult JiviAgent::AnalyzeText(const std::string& text) {
    NLUResult result;
    const std::string lowerText = ToLower(text);

    // intent 탐지: 키워드 테이블에서 첫 매칭
    // 예) "플러그 켜줘" → matchedKeyword="켜줘", intent=TURN_ON(1)
    //     "불 꺼줘"    → matchedKeyword="꺼줘", intent=TURN_OFF(2)
    std::string matchedKeyword;
    result.intent = DetectIntent(lowerText, matchedKeyword);

    if (result.intent == NLUIntent::UNKNOWN) {
        LOG("AnalyzeText: no intent found in '%s'", text.c_str());
        return result;
    }

    // intent 키워드를 제거한 나머지 → 기기 이름 후보
    // 예) "플러그 켜줘" - "켜줘" → deviceName="플러그"
    //     "켜줘"       - "켜줘" → deviceName="" (단일 기기 폴백)
    result.entity.deviceName = RemoveToken(text, matchedKeyword);
    result.entity.property   = "state";  // 현재 모든 제어는 state property 대상
    result.confidence        = 1.0f;

    LOG("AnalyzeText: intent=%d deviceName='%s'",
        static_cast<int>(result.intent),
        result.entity.deviceName.c_str());

    return result;
}

// ─── 기기 제어 ────────────────────────────────────────────────────────────────

// NLUResult → expose 매핑 → EndpointClient::SetState() 호출
int32_t JiviAgent::ExecuteAction(const NLUResult& nluResult) {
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

    // 2. 발화에서 추출한 기기 이름으로 DeviceClient 탐색
    auto matched = FindDevicesByName(devices, nluResult.entity.deviceName);

    if (matched.empty()) {
        WARN("Device not found for name query: '%s'", nluResult.entity.deviceName.c_str());
        return static_cast<int32_t>(core::ResultCode::NOT_FOUND);
    }

    if (matched.size() > 1) {
        WARN("Ambiguous device name '%s': %zu devices matched — please be more specific.",
             nluResult.entity.deviceName.c_str(), matched.size());
        for (const auto& c : matched) {
            dm_client::DeviceInfo info = c->GetInfo();
            WARN("  candidate: id=%s name='%s'", info.deviceId.c_str(), info.name.c_str());
        }
        return static_cast<int32_t>(core::ResultCode::MISSING_ARGUMENT);
    }

    auto deviceClient = matched[0];
    {
        dm_client::DeviceInfo info = deviceClient->GetInfo();
        LOG("Matched device: id=%s name='%s'", info.deviceId.c_str(), info.name.c_str());
    }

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

    // 6. SetState 호출 → 기기 제어 실행
    {
        dm_client::DeviceInfo info = deviceClient->GetInfo();
        LOG("SetState → device='%s' endpoint=%s property=%s value=%s",
            info.name.c_str(),
            targetEndpoint->GetEndpointId().c_str(),
            targetProperty.c_str(),
            std::get<std::string>(stateMap.at(targetProperty)).c_str());
    }

    core::ResultCode rc = targetEndpoint->SetState(stateMap);
    LOG("SetState result: %d (%s)", static_cast<int>(rc),
        rc == core::ResultCode::SUCCESS ? "SUCCESS" : "FAILED");

    return static_cast<int32_t>(rc);
}

// 기기 이름 후보(nameQuery)로 DeviceClient 목록 탐색 (부분 일치, 대소문자 무시)
// 반환값: 매칭된 기기 목록 (0=없음 / 1=유일 / 2+=중복)
std::vector<std::shared_ptr<dm_client::DeviceClient>> JiviAgent::FindDevicesByName(
    const std::map<std::string, std::shared_ptr<dm_client::DeviceClient>>& devices,
    const std::string& nameQuery)
{
    std::vector<std::shared_ptr<dm_client::DeviceClient>> result;

    // 이름 미지정: 기기가 하나면 그것을 반환, 여러 개면 전부 반환 (→ AMBIGUOUS)
    if (nameQuery.empty()) {
        for (const auto& [id, client] : devices) {
            result.push_back(client);
        }
        return result;
    }

    // 1차: DeviceInfo.name 부분 일치
    for (const auto& [id, client] : devices) {
        dm_client::DeviceInfo info = client->GetInfo();
        if (ContainsIgnoreCase(info.name, nameQuery) ||
            ContainsIgnoreCase(nameQuery, info.name)) {
            result.push_back(client);
        }
    }
    if (!result.empty()) return result;

    // 2차: deviceId 부분 일치 (ID로 직접 지정하는 경우)
    for (const auto& [id, client] : devices) {
        if (ContainsIgnoreCase(id, nameQuery)) {
            result.push_back(client);
        }
    }
    return result;
}
