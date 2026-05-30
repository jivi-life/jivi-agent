#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class AutomationUpsertTool : public ITool {
public:
    explicit AutomationUpsertTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "upsert_automation"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;  // rule_id 있으면 수정, 없으면 생성
private:
    AgentDependencies _deps;
};
