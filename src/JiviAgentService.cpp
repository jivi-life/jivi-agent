#include "JiviAgentService.h"
#include "jivi_core/common/util/log.h"

namespace jivi::agent {

JiviAgentService::JiviAgentService(ServiceConfig config)
    : _config(std::move(config))
    , _dm(_config.deviceManagerHost, _config.deviceManagerPort)
    , _as(_config.automationHost, _config.automationPort)
    , _inference(_config.inferenceHost, _config.inferencePort)
{
    LOG("Connecting DeviceManager at %s:%d", _config.deviceManagerHost.c_str(), _config.deviceManagerPort);
    _dm.Connect();

    LOG("Connecting AutomationService at %s:%d", _config.automationHost.c_str(), _config.automationPort);
    _as.Connect();

    try {
        LOG("Connecting InferenceService at %s:%d", _config.inferenceHost.c_str(), _config.inferencePort);
        _inference.Connect();
        _inferenceReady = true;
    } catch (const std::exception& e) {
        WARN("InferenceService connect failed (REPL will be skipped): %s", e.what());
        _inferenceReady = false;
    }

    registerCallbacks();
}

JiviAgentService::~JiviAgentService() {
    if (_inferenceReady) {
        _inference.Disconnect();
    }
    _as.Disconnect();
    _dm.Disconnect();
}

void JiviAgentService::registerCallbacks() {
    _dm.SetOnDeviceAdded([](const std::string& deviceId) {
        LOG("Device added: %s", deviceId.c_str());
    });
    _dm.SetOnDeviceRemoved([](const std::string& deviceId) {
        LOG("Device removed: %s", deviceId.c_str());
    });
    _dm.SetOnStateChanged([](const std::string& deviceId, const nlohmann::json& /*state*/) {
        LOG("State changed: device=%s", deviceId.c_str());
    });

    _as.SetOnRuleAdded([](const std::string& txId, const jivi::model::Rule& rule) {
        LOG("Rule added: tx=%s id=%d name='%s'", txId.c_str(), rule.rule_id, rule.name.c_str());
    });
    _as.SetOnRuleUpdated([](const std::string& txId, const jivi::model::Rule& rule) {
        LOG("Rule updated: tx=%s id=%d name='%s'", txId.c_str(), rule.rule_id, rule.name.c_str());
    });
    _as.SetOnRuleDeleted([](const std::string& txId, int32_t ruleId) {
        LOG("Rule deleted: tx=%s id=%d", txId.c_str(), ruleId);
    });
    _as.SetOnRuleExecuted([](int32_t ruleId, const std::string& info) {
        LOG("Rule executed: id=%d info=%s", ruleId, info.c_str());
    });

    // InferenceServiceClient는 동기 Infer()만 제공한다.
    // 비동기 콜백(SetOnInferenceCompleted 등)은 제거됨.
}

} // namespace jivi::agent
