#include "NLUAgentService.h"
#include "util/log.h"

namespace com {
namespace jivi {

NLUAgentService::NLUAgentService()
{
    // 1. DeviceManager 연결 → 기기 목록 로드
    _dmClient.Connect();

    // 2. NLUAgent 초기화 (DeviceManagerClient 주입)
    _nluAgent = std::make_unique<NLUAgent>(&_dmClient);
    if (!_nluAgent->Initialize()) {
        _dmClient.Disconnect();
        throw std::runtime_error("NLUAgent initialization failed");
    }

    // 3. STT 시그널 콜백 등록 → TranscriptionResult 수신 시 NLU 처리
    _sttClient.SetOnTranscriptionResult([this](const std::string& text) {
        LOG("[STT] TranscriptionResult -> ProcessSTT: %s", text.c_str());
        _nluAgent->ProcessSTT(text);
    });

    // 4. STT D-Bus 구독 시작 (이후 시그널은 백그라운드 스레드에서 수신)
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
