#pragma once

#include <map>
#include <string>
#include <nlohmann/json.hpp>
#include "ServiceConfig.h"
#include "jivi_core/common/service/IToolHandler.h"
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

    // 모든 tool provider의 tool 스펙을 병합한 배열 (LM에 그대로 전달 가능)
    const nlohmann::json& tools() const { return _tools; }

    // tool 이름으로 담당 provider를 찾아 실행한다. 실패 시 throw.
    nlohmann::json callTool(const std::string& name, const nlohmann::json& args);

private:
    void registerCallbacks();
    void buildToolRouter();

    ServiceConfig _config;
    dm_client::DeviceManagerClient _dm;
    as_client::AutomationServiceClient _as;
    inference_client::InferenceServiceClient _inference;
    bool _inferenceReady = false;

    nlohmann::json _tools = nlohmann::json::array();
    std::map<std::string, jivi::service::IToolHandler*> _toolRouter;
};

} // namespace jivi::agent
