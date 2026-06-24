#pragma once

#include <memory>
#include <string>
#include <vector>
#include "agent/ISubAgent.h"
#include "agent/IntentClassifier.h"
#include "agent/public/PublicTools.h"
#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"

namespace jivi::agent {

/**
 * 오케스트레이터.
 *
 * 사용자 발화를 IntentClassifier로 분류한 뒤, 라벨에 맞는 서브에이전트에 위임한다.
 * DIRECT_ANSWER이거나 매칭 에이전트가 없으면 오케스트레이터가 직접 답한다.
 * RunRepl()이 기존 단일 루프(AgentLoop)를 대체하는 진입점이다.
 */
class Orchestrator {
public:
    Orchestrator(inference_client::InferenceServiceClient* inference,
                 dm_client::DeviceManagerClient*           dm,
                 PublicTools*                              publicTools);

    void RunRepl();

private:
    std::string answerDirect(const std::string& userText);

    inference_client::InferenceServiceClient* _inference;
    IntentClassifier                          _classifier;
    std::vector<std::unique_ptr<ISubAgent>>   _agents;
};

} // namespace jivi::agent
