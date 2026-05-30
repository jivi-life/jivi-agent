#include "DeviceControlTool.h"
#include <nlohmann/json.hpp>
#include "jivi_core/client/devicemanager/DeviceClient.h"
#include "jivi_core/client/devicemanager/EndpointClient.h"
#include "jivi_core/common/client/devicemanager/dm_types.h"
#include "jivi_core/common/result_code.h"
#include "jivi_core/common/util/log.h"

using json = nlohmann::json;

DeviceControlTool::DeviceControlTool(const AgentDependencies& deps) : _deps(deps) {}

std::string DeviceControlTool::Description() const {
    return "스마트홈 디바이스를 제어합니다 (켜기/끄기/값 설정). "
           "device_id와 endpoint_id는 query_devices 결과에서 가져오세요.";
}

nlohmann::json DeviceControlTool::ParameterSchema() const {
    return {
        {"type", "object"},
        {"required", {"device_id", "endpoint_id", "state"}},
        {"properties", {
            {"device_id",   {{"type","string"}, {"description","디바이스 ID"}}},
            {"endpoint_id", {{"type","string"}, {"description","엔드포인트 ID"}}},
            {"state",       {{"type","object"}, {"description","설정할 상태 (예: {\"state\":\"OFF\"}, {\"brightness\":80})"}}},
        }},
    };
}

std::string DeviceControlTool::Execute(const json& args) {
    if (!_deps.dmClient) return R"({"error":"DeviceManagerClient 없음"})";

    if (!args.contains("device_id") || !args.contains("endpoint_id") || !args.contains("state")) {
        return R"({"error":"device_id, endpoint_id, state 필수"})";
    }

    std::string deviceId   = args["device_id"].get<std::string>();
    std::string endpointId = args["endpoint_id"].get<std::string>();
    auto        stateJson  = args["state"];

    // JSON → StateMap (variant) 변환
    dm_client::StateMap stateMap;
    for (auto& [key, val] : stateJson.items()) {
        if      (val.is_boolean())        stateMap[key] = val.get<bool>();
        else if (val.is_number_integer()) stateMap[key] = val.get<int32_t>();
        else if (val.is_number_float())   stateMap[key] = val.get<double>();
        else if (val.is_string())         stateMap[key] = val.get<std::string>();
        else {
            LOG("DeviceControlTool: '%s' 값 타입 무시 (bool/int/float/string만 지원)", key.c_str());
        }
    }

    auto device = _deps.dmClient->GetDevice(deviceId);
    if (!device) {
        return json({{"error","디바이스를 찾을 수 없음"}, {"device_id",deviceId}}).dump();
    }

    auto endpoint = device->GetEndpoint(endpointId);
    if (!endpoint) {
        return json({{"error","엔드포인트를 찾을 수 없음"}, {"endpoint_id",endpointId}}).dump();
    }

    auto rc = endpoint->SetState(stateMap);
    if (rc == core::ResultCode::SUCCESS) {
        return json({{"success",true}, {"message","상태가 변경되었습니다."}}).dump();
    }
    return json({{"success",false}, {"error","SetState 실패"}, {"result_code",static_cast<int>(rc)}}).dump();
}
