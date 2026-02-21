#include "dbus/NLUAgentService.h"
#include "shared_core/common/util/log.h"

namespace com {
namespace jivi {

NLUAgentService::NLUAgentService()
{
    _dmClient.Connect();
    _nluAgent = std::make_unique<NLUAgent>(&_dmClient);
    if (!_nluAgent->Initialize()) {
        _dmClient.Disconnect();
        throw std::runtime_error("NLUAgent initialization failed");
    }

    _sttClient.SetOnTranscriptionResult([this](const std::string& text) {
        LOG("[STT] TranscriptionResult -> ProcessUtterance: %s", text.c_str());
        _nluAgent->ProcessUtterance(text);
    });
    _sttClient.Connect();
}

NLUAgentService::~NLUAgentService()
{
    if (_nluAgent) {
        _nluAgent->Shutdown();
    }
    _sttClient.Disconnect();
    _dmClient.Disconnect();
}

}} // namespaces
