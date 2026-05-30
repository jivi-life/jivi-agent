#include "MainAgent.h"
#include "sub/DeviceAgent.h"
#include "sub/AutomationAgent.h"
#include "sub/UIAgent.h"
#include "jivi_core/common/util/log.h"

MainAgent::MainAgent(const AgentDependencies& deps) : _deps(deps) {
    // Route()는 순서대로 CanHandle()을 탐색한다
    // DeviceAgent::CanHandle()은 항상 true이므로 반드시 마지막에 등록
    _agents.push_back(std::make_unique<AutomationAgent>(deps));
    _agents.push_back(std::make_unique<UIAgent>(deps));
    _agents.push_back(std::make_unique<DeviceAgent>(deps));
}

bool MainAgent::Initialize() {
    LOG("MainAgent: 초기화 중...");
    if (_deps.dmClient) _deps.dmClient->Connect();
    // AutomationService는 선택적 서비스 — 없어도 기기 제어는 동작
    if (_deps.asClient) {
        try {
            _deps.asClient->Connect();
        } catch (const std::exception& e) {
            LOG("MainAgent: AutomationService 연결 실패 (서비스 없음) — %s", e.what());
            _deps.asClient = nullptr;
        }
    }
    LOG("MainAgent: 초기화 완료 (sub-agent %zu개)", _agents.size());
    return true;
}

void MainAgent::Shutdown() {
    LOG("MainAgent: 종료 중...");
    if (_deps.dmClient) _deps.dmClient->Disconnect();
    if (_deps.asClient) _deps.asClient->Disconnect();
}

std::string MainAgent::ProcessSTT(const std::string& text) {
    if (text.empty()) return "";
    LOG("MainAgent: STT 수신 — \"%s\"", text.c_str());

    ISubAgent* agent = Route(text);
    LOG("MainAgent: %s 에 위임", agent->Name().c_str());

    std::string result = agent->Run(text);
    LOG("MainAgent: 완료 — \"%s\"", result.substr(0, 80).c_str());
    return result;
}

// 키워드 기반 도메인 분류: 자동화 → UI → 기기(기본값)
ISubAgent* MainAgent::Route(const std::string& text) const {
    for (auto& agent : _agents) {
        if (agent->CanHandle(text)) return agent.get();
    }
    return _agents.back().get();
}
