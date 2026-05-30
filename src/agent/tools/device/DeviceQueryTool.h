#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class DeviceQueryTool : public ITool {
public:
    explicit DeviceQueryTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "query_devices"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;
private:
    AgentDependencies _deps;
};
