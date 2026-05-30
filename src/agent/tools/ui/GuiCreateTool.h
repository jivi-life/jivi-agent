#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class GuiCreateTool : public ITool {
public:
    explicit GuiCreateTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "create_gui"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
