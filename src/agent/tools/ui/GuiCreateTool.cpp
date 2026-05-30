#include "GuiCreateTool.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

GuiCreateTool::GuiCreateTool(const AgentDependencies& deps) : _deps(deps) {}

std::string GuiCreateTool::Description() const {
    return "사용자 요청에 맞는 GUI 화면을 생성합니다.";
}

nlohmann::json GuiCreateTool::ParameterSchema() const {
    return {
        {"type","object"},
        {"required", {"type"}},
        {"properties", {
            {"type", {{"type","string"}, {"description","화면 유형 (예: device_list, automation_list)"}}},
            {"data", {{"type","object"}, {"description","화면 구성 데이터"}}},
        }},
    };
}

std::string GuiCreateTool::Execute(const json& /*args*/) {
    // TODO: GUI 생성 구현
    return R"({"error":"not_implemented"})";
}
