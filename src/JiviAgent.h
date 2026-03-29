#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "jivi_core/common/util/log.h"
#include "jivi_core/common/result_code.h"
#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/common/client/devicemanager/dm_types.h"

// ─── NLU 분석 결과 타입 ───────────────────────────────────────────────────────

enum class NLUIntent {
    UNKNOWN,
    TURN_ON,     // 켜기
    TURN_OFF,    // 끄기
    TURN_TOGGLE, // 토글
    SET_VALUE,   // 값 설정 (e.g., countdown 30분)
    QUERY_STATE, // 상태 조회
};

struct NLUEntity {
    std::string deviceName;                       // 발화에서 추출한 기기 이름 후보
    std::string property = "state";               // 제어 대상 expose property (기본: state)
    std::optional<dm_client::StateValue> value;   // SET_VALUE 시 설정 값
};

struct NLUResult {
    NLUIntent intent  = NLUIntent::UNKNOWN;
    NLUEntity entity;
    float confidence  = 0.0f;
};

// ─────────────────────────────────────────────────────────────────────────────

class JiviAgent
{
public:
    explicit JiviAgent(dm_client::DeviceManagerClient* deviceManagerClient);
    ~JiviAgent();

    bool Initialize();
    void Shutdown();

    // D-Bus 메서드 핸들러
    int32_t ProcessSTT(const std::string& text);

private:
    bool _initialized = false;
    dm_client::DeviceManagerClient* _deviceManagerClient = nullptr;

    void InitializeNLUEngine();
    void DumpDeviceInfo();  // 기기/endpoint/expose 전체 출력 (검증용)

    // 발화 텍스트 → NLUResult (룰 기반 intent/entity 추출)
    NLUResult AnalyzeText(const std::string& text);

    // NLUResult → 기기 제어 (DeviceManager SetState 호출)
    int32_t ExecuteAction(const NLUResult& nluResult);

    // 기기 이름 후보로 DeviceClient 목록 조회 (부분 일치, 복수 반환)
    // - 반환값 0개 : NOT_FOUND
    // - 반환값 1개 : 정상 매칭
    // - 반환값 2개+: AMBIGUOUS (발화에서 기기를 특정할 수 없음)
    std::vector<std::shared_ptr<dm_client::DeviceClient>> FindDevicesByName(
        const std::map<std::string, std::shared_ptr<dm_client::DeviceClient>>& devices,
        const std::string& nameQuery);
};
