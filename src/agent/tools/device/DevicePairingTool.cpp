#include "DevicePairingTool.h"
#include <nlohmann/json.hpp>
#include "jivi_core/client/devicemanager/ControllerClient.h"
#include "jivi_core/common/result_code.h"

using json = nlohmann::json;

DevicePairingTool::DevicePairingTool(const AgentDependencies& deps) : _deps(deps) {}

std::string DevicePairingTool::Description() const {
    return "Zigbee 디바이스 페어링을 시작하거나 중지합니다. "
           "action: \"start\" 또는 \"stop\", protocol: \"Zigbee\"(기본값) 또는 \"Matter\".";
}

nlohmann::json DevicePairingTool::ParameterSchema() const {
    return {
        {"type", "object"},
        {"required", {"action"}},
        {"properties", {
            {"action",      {{"type","string"}, {"description","\"start\" 또는 \"stop\""}}},
            {"protocol",    {{"type","string"}, {"description","\"Zigbee\"(기본) 또는 \"Matter\""}}},
            {"duration_sec",{{"type","integer"},{"description","페어링 지속 시간 (초, 기본 120)"}}},
        }},
    };
}

std::string DevicePairingTool::Execute(const json& args) {
    if (!_deps.dmClient) return R"({"error":"DeviceManagerClient 없음"})";
    if (!args.contains("action")) return R"({"error":"action 필수"})";

    std::string action   = args["action"].get<std::string>();
    std::string protocol = args.value("protocol", "Zigbee");
    int         duration = args.value("duration_sec", 120);

    std::shared_ptr<dm_client::ControllerClient> ctrl;
    if (protocol == "Matter")
        ctrl = _deps.dmClient->GetMatterController();
    else
        ctrl = _deps.dmClient->GetZigbeeController();

    if (!ctrl) return json({{"error","컨트롤러를 찾을 수 없음"}, {"protocol",protocol}}).dump();

    core::ResultCode rc;
    if (action == "start") {
        rc = ctrl->StartPairing(duration);
        if (rc == core::ResultCode::SUCCESS)
            return json({{"success",true}, {"message","페어링을 시작했습니다."}, {"duration_sec",duration}}).dump();
    } else if (action == "stop") {
        rc = ctrl->StopPairing();
        if (rc == core::ResultCode::SUCCESS)
            return json({{"success",true}, {"message","페어링을 중지했습니다."}}).dump();
    } else {
        return R"({"error":"action은 start 또는 stop 이어야 합니다"})";
    }

    return json({{"success",false}, {"result_code",static_cast<int>(rc)}}).dump();
}
