#include "AutomationListTool.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

AutomationListTool::AutomationListTool(const AgentDependencies& deps) : _deps(deps) {}

std::string AutomationListTool::Description() const {
    return "등록된 자동화 규칙 목록을 조회합니다.";
}

nlohmann::json AutomationListTool::ParameterSchema() const {
    return { {"type","object"}, {"properties", json::object()} };
}

std::string AutomationListTool::Execute(const json& /*args*/) {
    if (!_deps.asClient) return R"({"error":"AutomationServiceClient 없음"})";

    auto rules = _deps.asClient->GetRules();
    json result = json::array();
    for (auto& [id, rule] : rules) {
        result.push_back({ {"rule_id", id}, {"name", rule.name}, {"enabled", rule.enabled} });
    }
    return result.dump();
}
