#include "AutomationUpsertTool.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

AutomationUpsertTool::AutomationUpsertTool(const AgentDependencies& deps) : _deps(deps) {}

std::string AutomationUpsertTool::Description() const {
    return "자동화 규칙을 생성하거나 수정합니다. rule_id가 있으면 수정, 없으면 생성합니다.";
}

nlohmann::json AutomationUpsertTool::ParameterSchema() const {
    return {
        {"type","object"},
        {"required", {"name"}},
        {"properties", {
            {"rule_id", {{"type","integer"}, {"description","수정할 규칙 ID (생성 시 생략)"}}},
            {"name",    {{"type","string"},  {"description","규칙 이름"}}},
            {"enabled", {{"type","boolean"}, {"description","활성화 여부 (기본 true)"}}},
        }},
    };
}

std::string AutomationUpsertTool::Execute(const json& /*args*/) {
    // TODO: AutomationServiceClient CRUD 구현
    return R"({"error":"not_implemented"})";
}
