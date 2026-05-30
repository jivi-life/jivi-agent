#pragma once

#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/client/automationservice/AutomationServiceClient.h"
#include "llm/LLMClient.h"

struct AgentDependencies {
    dm_client::DeviceManagerClient*          dmClient  = nullptr;
    as_client::AutomationServiceClient*      asClient  = nullptr;
    LLMClient*                               llmClient = nullptr;  // optional: nullptr이면 키워드 룰만 사용
};
