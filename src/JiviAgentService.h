#pragma once

#include <memory>
#include "jivi_core/client/devicemanager/DeviceManagerClient.h"
#include "jivi_core/client/voiceinputservice/VoiceInputServiceClient.h"
#include "JiviAgent.h"

namespace com {
namespace jivi {

class JiviAgentService {
public:
    JiviAgentService();
    ~JiviAgentService();

    JiviAgent* getJiviAgent() { return _jiviAgent.get(); }
    const JiviAgent* getJiviAgent() const { return _jiviAgent.get(); }

private:
    dm_client::DeviceManagerClient _dmClient;
    voiceinputservice_client::VoiceInputServiceClient _voiceInputServiceClient;
    std::unique_ptr<JiviAgent> _jiviAgent;
};

}} // namespaces
