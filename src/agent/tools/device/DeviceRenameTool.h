#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class DeviceRenameTool : public ITool {
public:
    explicit DeviceRenameTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "rename_device"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
