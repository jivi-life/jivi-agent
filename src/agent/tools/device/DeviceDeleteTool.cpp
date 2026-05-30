#include "DeviceDeleteTool.h"
#include <nlohmann/json.hpp>
#include "jivi_core/common/result_code.h"

using json = nlohmann::json;

DeviceDeleteTool::DeviceDeleteTool(const AgentDependencies& deps) : _deps(deps) {}

std::string DeviceDeleteTool::Description() const {
    return "디바이스를 시스템에서 삭제합니다.";
}

nlohmann::json DeviceDeleteTool::ParameterSchema() const {
    return {
        {"type", "object"},
        {"required", {"device_id"}},
        {"properties", {
            {"device_id", {{"type","string"}, {"description","삭제할 디바이스 ID"}}},
        }},
    };
}

std::string DeviceDeleteTool::Execute(const json& args) {
    if (!_deps.dmClient) return R"({"error":"DeviceManagerClient 없음"})";
    if (!args.contains("device_id")) return R"({"error":"device_id 필수"})";

    auto rc = _deps.dmClient->RemoveDevice(args["device_id"].get<std::string>());
    if (rc == core::ResultCode::SUCCESS)
        return json({{"success",true}, {"message","디바이스가 삭제되었습니다."}}).dump();
    return json({{"success",false}, {"result_code",static_cast<int>(rc)}}).dump();
}
