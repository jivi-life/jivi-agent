#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class AutomationDeleteTool : public ITool {
public:
    explicit AutomationDeleteTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "delete_automation"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
