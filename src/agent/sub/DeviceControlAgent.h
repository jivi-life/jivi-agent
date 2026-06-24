#pragma once

#include <nlohmann/json.hpp>
#include "agent/ISubAgent.h"
#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"

namespace jivi::agent {

/**
 * 기기 제어 서브에이전트.
 *
 * device-manager의 tool 중 list_devices / get_device / set_device_state만 선별해
 * scoped tool 루프를 돌린다. "플러그 꺼줘" → list_devices로 대상 탐색 →
 * set_device_state({state:"OFF"}) → 결과 보고.
 */
class DeviceControlAgent : public ISubAgent {
public:
    DeviceControlAgent(dm_client::DeviceManagerClient*           dm,
                       inference_client::InferenceServiceClient* inference);

    std::string Label() const override { return "DEVICE_CONTROL"; }
    std::string Handle(const std::string& userText) override;

private:
    dm_client::DeviceManagerClient*           _dm;
    inference_client::InferenceServiceClient* _inference;
    nlohmann::json                            _tools;  // 선별된 서브셋
};

} // namespace jivi::agent
