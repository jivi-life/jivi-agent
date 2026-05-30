#include "AutomationDeleteTool.h"
#include <nlohmann/json.hpp>
#include "jivi_core/common/result_code.h"

using json = nlohmann::json;

AutomationDeleteTool::AutomationDeleteTool(const AgentDependencies& deps) : _deps(deps) {}

std::string AutomationDeleteTool::Description() const {
    return "자동화 규칙을 삭제합니다.";
}

nlohmann::json AutomationDeleteTool::ParameterSchema() const {
    return {
        {"type","object"},
        {"required", {"rule_id"}},
        {"properties", {
            {"rule_id", {{"type","integer"}, {"description","삭제할 규칙 ID"}}},
        }},
    };
}

std::string AutomationDeleteTool::Execute(const json& args) {
    if (!_deps.asClient) return R"({"error":"AutomationServiceClient 없음"})";
    if (!args.contains("rule_id")) return R"({"error":"rule_id 필수"})";

    auto [rc, msg] = _deps.asClient->RequestDeleteRule("agent", args["rule_id"].get<int>());
    if (rc == core::ResultCode::SUCCESS)
        return json({{"success",true}, {"message","자동화가 삭제되었습니다."}}).dump();
    return json({{"success",false}, {"message",msg}, {"result_code",static_cast<int>(rc)}}).dump();
}
