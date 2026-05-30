#include "AutomationAgent.h"
#include "agent/llm/LLMClient.h"
#include "agent/tools/automation/AutomationListTool.h"
#include "agent/tools/automation/AutomationUpsertTool.h"
#include "agent/tools/automation/AutomationDeleteTool.h"
#include "jivi_core/common/util/log.h"

static const int MAX_ROUNDS = 6;

static const std::string SYSTEM_PROMPT =
    "당신은 스마트홈 자동화 AI 어시스턴트입니다. "
    "사용자의 요청에 따라 자동화 규칙을 조회하거나 생성/수정/삭제하세요. "
    "작업 완료 후 자연스러운 한국어로 결과를 알려주세요.";

AutomationAgent::AutomationAgent(const AgentDependencies& deps) : _deps(deps) {
    _tools.push_back(std::make_unique<AutomationListTool>(deps));
    _tools.push_back(std::make_unique<AutomationUpsertTool>(deps));
    _tools.push_back(std::make_unique<AutomationDeleteTool>(deps));
}

// "자동화|규칙|루틴|스케줄" 키워드가 있으면 이 에이전트가 처리
bool AutomationAgent::CanHandle(const std::string& text) const {
    static const std::vector<std::string> keywords = { "자동화", "규칙", "루틴", "스케줄" };
    for (auto& kw : keywords) {
        if (text.find(kw) != std::string::npos) return true;
    }
    return false;
}

std::string AutomationAgent::Run(const std::string& text) {
    if (!_deps.llmClient) return "LLM 서비스에 연결할 수 없습니다.";

    std::vector<LLMClient::ToolDef> toolDefs;
    for (auto& tool : _tools) {
        toolDefs.push_back({ tool->Name(), tool->Description(), tool->ParameterSchema() });
    }

    std::vector<LLMClient::Message> messages = {
        { "system", SYSTEM_PROMPT, "" },
        { "user",   text,          "" },
    };

    for (int round = 1; round <= MAX_ROUNDS; ++round) {
        auto resp = _deps.llmClient->Chat(messages, toolDefs);
        if (!resp) return "요청을 처리하는 중 오류가 발생했습니다.";

        if (resp->type == LLMClient::Response::Type::Text) return resp->text;

        messages.push_back({ "assistant", "", "", resp->toolCalls });
        for (auto& tc : resp->toolCalls) {
            LOG("AutomationAgent: Tool 호출 — %s", tc.name.c_str());
            std::string result;
            for (auto& tool : _tools) {
                if (tool->Name() == tc.name) { result = tool->Execute(tc.arguments); break; }
            }
            if (result.empty()) result = R"({"error":"unknown tool"})";
            messages.push_back({ "tool", result, tc.id });
        }
    }
    return "요청 처리 중 응답 횟수를 초과했습니다.";
}
