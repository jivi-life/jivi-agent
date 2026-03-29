#include "JiviAgentService.h"
#include "jivi_core/common/util/log.h"

namespace com {
namespace jivi {

JiviAgentService::JiviAgentService()
{
    // 1. DeviceManager 연결 → 기기 목록 로드
    _dmClient.Connect();

    // 2. JiviAgent 초기화 (DeviceManagerClient 주입)
    _jiviAgent = std::make_unique<JiviAgent>(&_dmClient);
    if (!_jiviAgent->Initialize()) {
        _dmClient.Disconnect();
        throw std::runtime_error("JiviAgent initialization failed");
    }

    // 3. STT 시그널 콜백 등록 → TranscriptionResult 수신 시 NLU 처리
    _voiceInputServiceClient.SetOnTranscriptionResult([this](const std::string& text) {
        LOG("[STT] TranscriptionResult -> ProcessSTT: %s", text.c_str());
        _jiviAgent->ProcessSTT(text);
    });

    // 4. STT D-Bus 구독 시작 (이후 시그널은 백그라운드 스레드에서 수신)
    _voiceInputServiceClient.Connect();
}

JiviAgentService::~JiviAgentService()
{
    if (_jiviAgent) {
        _jiviAgent->Shutdown();
    }
    _voiceInputServiceClient.Disconnect();
    _dmClient.Disconnect();
}

}} // namespaces
