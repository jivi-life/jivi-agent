#pragma once

#include "ServiceConfig.h"
#include "agent/public/PublicTools.h"
#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/client/automationservice/AutomationServiceClient.h"
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"

namespace jivi::agent {

class JiviAgentService {
public:
    explicit JiviAgentService(ServiceConfig config = ServiceConfig::FromEnvironment());
    ~JiviAgentService();

    JiviAgentService(const JiviAgentService&) = delete;
    JiviAgentService& operator=(const JiviAgentService&) = delete;

    inference_client::InferenceServiceClient* inference() {
        return _inferenceReady ? &_inference : nullptr;
    }
    bool isInferenceReady() const { return _inferenceReady; }

    // 오케스트레이터가 서브에이전트를 구성할 때 쓰는 provider 접근자.
    dm_client::DeviceManagerClient* deviceManager() { return &_dm; }
    PublicTools*                    publicTools()   { return &_public; }

private:
    void registerCallbacks();

    ServiceConfig _config;
    dm_client::DeviceManagerClient _dm;
    as_client::AutomationServiceClient _as;
    inference_client::InferenceServiceClient _inference;
    PublicTools _public;
    bool _inferenceReady = false;
};

} // namespace jivi::agent
