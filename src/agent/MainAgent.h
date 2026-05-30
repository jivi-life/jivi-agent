#pragma once

#include <memory>
#include <string>
#include <vector>
#include "ISubAgent.h"
#include "AgentDependencies.h"

class MainAgent {
public:
    explicit MainAgent(const AgentDependencies& deps);
    bool        Initialize();
    void        Shutdown();
    std::string ProcessSTT(const std::string& text);  // TTS용 결과 텍스트 반환

private:
    ISubAgent* Route(const std::string& text) const;  // 키워드 기반 도메인 분류

    AgentDependencies                       _deps;
    std::vector<std::unique_ptr<ISubAgent>> _agents;
};
