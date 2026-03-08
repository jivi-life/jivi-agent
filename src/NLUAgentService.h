#pragma once

#include <memory>
#include "DeviceManagerClient.h"
#include "STTClient.h"
#include "NLUAgent.h"

namespace com {
namespace jivi {

class NLUAgentService {
public:
    NLUAgentService();
    ~NLUAgentService();

    NLUAgent* getNLUAgent() { return _nluAgent.get(); }
    const NLUAgent* getNLUAgent() const { return _nluAgent.get(); }

private:
    dm_client::DeviceManagerClient _dmClient;
    stt_client::STTClient _sttClient;
    std::unique_ptr<NLUAgent> _nluAgent;
};

}} // namespaces
