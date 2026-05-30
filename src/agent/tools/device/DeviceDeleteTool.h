#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class DeviceDeleteTool : public ITool {
public:
    explicit DeviceDeleteTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "delete_device"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
