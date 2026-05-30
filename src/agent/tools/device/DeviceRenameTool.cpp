#include "DeviceRenameTool.h"
#include <nlohmann/json.hpp>
#include "jivi_core/common/result_code.h"

using json = nlohmann::json;

DeviceRenameTool::DeviceRenameTool(const AgentDependencies& deps) : _deps(deps) {}

std::string DeviceRenameTool::Description() const {
    return "디바이스의 이름을 변경합니다.";
}

nlohmann::json DeviceRenameTool::ParameterSchema() const {
    return {
        {"type", "object"},
        {"required", {"device_id", "new_name"}},
        {"properties", {
            {"device_id", {{"type","string"}, {"description","디바이스 ID"}}},
            {"new_name",  {{"type","string"}, {"description","변경할 이름"}}},
        }},
    };
}

std::string DeviceRenameTool::Execute(const json& args) {
    if (!_deps.dmClient) return R"({"error":"DeviceManagerClient 없음"})";
    if (!args.contains("device_id") || !args.contains("new_name"))
        return R"({"error":"device_id, new_name 필수"})";

    auto rc = _deps.dmClient->SetDeviceName(
        args["device_id"].get<std::string>(),
        args["new_name"].get<std::string>());

    if (rc == core::ResultCode::SUCCESS)
        return json({{"success",true}, {"message","이름이 변경되었습니다."}}).dump();
    return json({{"success",false}, {"result_code",static_cast<int>(rc)}}).dump();
}
