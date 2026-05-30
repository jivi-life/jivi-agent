#include "DeviceAgent.h"
#include "agent/llm/LLMClient.h"
#include "agent/tools/device/DeviceQueryTool.h"
#include "agent/tools/device/DeviceControlTool.h"
#include "agent/tools/device/DeviceRenameTool.h"
#include "agent/tools/device/DeviceDeleteTool.h"
#include "agent/tools/device/DevicePairingTool.h"
#include "jivi_core/common/util/log.h"

static const int MAX_ROUNDS = 6;

// LLM에게 전달하는 역할 지침 — 제어 전 query_devices로 대상 확인을 강제
static const std::string SYSTEM_PROMPT =
    "당신은 스마트홈 AI 어시스턴트입니다. "
    "사용자의 요청을 이해하고 제공된 도구를 사용하여 디바이스를 제어하세요. "
    "디바이스를 제어하기 전에 먼저 query_devices 로 대상을 확인하세요. "
    "모든 작업이 완료되면 자연스러운 한국어로 결과를 알려주세요.";

DeviceAgent::DeviceAgent(const AgentDependencies& deps) : _deps(deps) {
    _tools.push_back(std::make_unique<DeviceQueryTool>(deps));
    _tools.push_back(std::make_unique<DeviceControlTool>(deps));
    _tools.push_back(std::make_unique<DeviceRenameTool>(deps));
    _tools.push_back(std::make_unique<DeviceDeleteTool>(deps));
    _tools.push_back(std::make_unique<DevicePairingTool>(deps));
}

// MainAgent에서 마지막 fallback으로 사용 — 기기 관련 모든 명령을 처리
bool DeviceAgent::CanHandle(const std::string& /*text*/) const {
    return true;
}

std::string DeviceAgent::Run(const std::string& text) {
    if (!_deps.llmClient) {
        LOG("DeviceAgent: LLMClient 없음");
        return "LLM 서비스에 연결할 수 없습니다.";
    }

    // 이번 대화에서 사용할 툴 정의 목록 빌드 (OpenAI function schema 형태)
    std::vector<LLMClient::ToolDef> toolDefs;
    for (auto& tool : _tools) {
        toolDefs.push_back({ tool->Name(), tool->Description(), tool->ParameterSchema() });
    }

    // 시스템 프롬프트 + 사용자 발화로 대화 시작
    std::vector<LLMClient::Message> messages = {
        { "system", SYSTEM_PROMPT, "" },
        { "user",   text,          "" },
    };

    // ReAct 루프: LLM이 Text를 반환할 때까지 ToolCall → Execute → 결과 추가를 반복
    for (int round = 1; round <= MAX_ROUNDS; ++round) {
        LOG("DeviceAgent: Round %d", round);
        auto resp = _deps.llmClient->Chat(messages, toolDefs);
        if (!resp) {
            LOG("DeviceAgent: LLM 호출 실패 (round %d)", round);
            return "요청을 처리하는 중 오류가 발생했습니다.";
        }

        // 텍스트 응답 = 루프 종료, TTS로 전달
        if (resp->type == LLMClient::Response::Type::Text) {
            return resp->text;
        }

        // ToolCalls: tool_calls 포함한 assistant 메시지 추가 후 각 툴 실행
        messages.push_back({ "assistant", "", "", resp->toolCalls });

        for (auto& tc : resp->toolCalls) {
            LOG("DeviceAgent: Tool 호출 — %s", tc.name.c_str());

            std::string result;
            bool found = false;
            for (auto& tool : _tools) {
                if (tool->Name() == tc.name) {
                    result = tool->Execute(tc.arguments);
                    found  = true;
                    break;
                }
            }
            if (!found) {
                result = R"({"error":"unknown tool"})";
                LOG("DeviceAgent: 알 수 없는 툴 — %s", tc.name.c_str());
            }

            LOG("DeviceAgent: Tool 결과 — %s", result.substr(0, 120).c_str());
            messages.push_back({ "tool", result, tc.id });
        }
    }

    LOG("DeviceAgent: MAX_ROUNDS(%d) 초과", MAX_ROUNDS);
    return "요청 처리 중 응답 횟수를 초과했습니다.";
}
