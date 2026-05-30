#pragma once
#include "../../ITool.h"
#include "../../AgentDependencies.h"

class DevicePairingTool : public ITool {
public:
    explicit DevicePairingTool(const AgentDependencies& deps);
    std::string    Name()            const override { return "pair_device"; }
    std::string    Description()     const override;
    nlohmann::json ParameterSchema() const override;
    std::string    Execute(const nlohmann::json& args) override;  // action: "start"|"stop"
private:
    AgentDependencies _deps;
};
