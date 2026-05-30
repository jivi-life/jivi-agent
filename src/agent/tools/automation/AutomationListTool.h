#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class AutomationListTool : public ITool {
public:
    explicit AutomationListTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "list_automations"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
