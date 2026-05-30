#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class DeviceControlTool : public ITool {
public:
    explicit DeviceControlTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "control_device"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
