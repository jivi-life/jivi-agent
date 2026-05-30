#pragma once

#include <memory>
#include <thread>
#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/client/automationservice/AutomationServiceClient.h"
#include "jivi_core/client/voiceinputservice/VoiceInputServiceClient.h"
#include "agent/llm/LLMClient.h"
#include "agent/AgentDependencies.h"
#include "agent/MainAgent.h"

namespace com {
namespace jivi {

class JiviAgentService {
public:
    JiviAgentService();
    ~JiviAgentService();

private:
    dm_client::DeviceManagerClient              _dmClient;
    as_client::AutomationServiceClient          _asClient;
    LLMClient                                   _llmClient;
    voiceinputservice_client::VoiceInputServiceClient _voiceInputServiceClient;
    std::unique_ptr<MainAgent>                  _mainAgent;
};

}} // namespaces
