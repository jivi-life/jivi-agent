#include "JiviAgentService.h"
#include "jivi_core/common/util/log.h"

namespace com {
namespace jivi {

JiviAgentService::JiviAgentService() {
    // MainAgent에 주입할 의존성
    // 서비스 포인터를 값으로 주입 — 레퍼런스 전달 금지 (생성자 종료 후 dangling)
    AgentDependencies deps;
    deps.dmClient  = &_dmClient;
    deps.asClient  = &_asClient;
    deps.llmClient = &_llmClient;

    // MainAgent 생성 (내부에서 D-Bus Connect 호출)
    _mainAgent = std::make_unique<MainAgent>(deps);
    if (!_mainAgent->Initialize()) {
        throw std::runtime_error("MainAgent initialization failed");
    }

    // STT 결과를 별도 스레드에서 처리
    // D-Bus 이벤트 루프 스레드에서 직접 LLM을 호출하면 DeviceQueryTool의 D-Bus 응답 대기 중
    // 이벤트 루프가 막혀 데드락이 발생한다 → detach로 분리
    _voiceInputServiceClient.SetOnTranscriptionResult([this](const std::string& text) {
        LOG("[STT] \"%s\"", text.c_str());
        std::thread([this, text]() {
            try {
                std::string result = _mainAgent->ProcessSTT(text);
                if (!result.empty()) {
                    LOG("[TTS] \"%s\"", result.c_str());
                    // TODO: TTS 서비스 연결
                }
            } catch (const std::exception& e) {
                ERROR("[Agent] 처리 중 예외 발생: %s", e.what());
            } catch (...) {
                ERROR("[Agent] 알 수 없는 예외 발생");
            }
        }).detach();
    });

    _voiceInputServiceClient.Connect();
}

JiviAgentService::~JiviAgentService() {
    _voiceInputServiceClient.Disconnect();
    if (_mainAgent) _mainAgent->Shutdown();
}

}} // namespaces
