#pragma once

#include <memory>
#include <vector>
#include "../ISubAgent.h"
#include "../ITool.h"
#include "../AgentDependencies.h"

class AutomationAgent : public ISubAgent {
public:
    explicit AutomationAgent(const AgentDependencies& deps);

    bool        CanHandle(const std::string& text) const override;
    std::string Run(const std::string& text)             override;
    std::string Name()                             const override { return "AutomationAgent"; }

private:
    AgentDependencies                    _deps;
    std::vector<std::unique_ptr<ITool>> _tools;
};
