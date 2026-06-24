#include "agent/sub/PublicAgent.h"
#include "agent/ToolLoop.h"
#include "jivi_core/common/util/log.h"

#include <stdexcept>

namespace jivi::agent {

namespace {

const char* kSystemPrompt =
    "당신은 Jivi의 외부정보 에이전트입니다.\n"
    "날씨는 get_weather(location은 영문 도시명, 예: Seoul), 공휴일은 get_holiday(year)로 조회하세요.\n"
    "조회 결과를 바탕으로 한국어로 간단명료하게 답하세요.";

} // namespace

PublicAgent::PublicAgent(PublicTools*                              tools,
                         inference_client::InferenceServiceClient* inference)
    : _tools(tools), _inference(inference), _toolSpecs(tools->GetToolList()) {
    LOG("PublicAgent ready: %zu tools", _toolSpecs.size());
}

std::string PublicAgent::Handle(const std::string& userText) {
    ToolLoopDeps deps;
    deps.inference    = _inference;
    deps.systemPrompt = kSystemPrompt;
    deps.tools        = _toolSpecs;
    deps.dispatch     = [this](const std::string& name, const nlohmann::json& args) -> nlohmann::json {
        auto result = _tools->CallTool(name, args);
        if (!result)
            throw std::runtime_error(result.error().message);
        return *result;
    };
    return RunToolLoop(deps, userText);
}

} // namespace jivi::agent
