#include "agent/ToolLoop.h"
#include "jivi_core/common/result_code.h"
#include "jivi_core/common/util/log.h"

#include <iostream>

namespace jivi::agent {

namespace {
constexpr int kMaxToolIterations = 8;
} // namespace

std::string RunToolLoop(const ToolLoopDeps& deps, const std::string& userText) {
    nlohmann::json messages = nlohmann::json::array();
    messages.push_back({{"role", "system"}, {"content", deps.systemPrompt}});
    messages.push_back({{"role", "user"}, {"content", userText}});

    for (int iter = 0; iter < kMaxToolIterations; ++iter) {
        LOG("[flow] infer iter=%d messages=%zu tools=%zu",
            iter, messages.size(), deps.tools.size());

        inference_client::InferRequest req;
        req.messages = messages;
        req.tools    = deps.tools;
        // 이 모델은 reasoning 모델 — thinking을 켜야 도구 호출을 텍스트로 흘리지 않고
        // 실제 tool_call로 emit한다(검증됨). 끄면 "list_devices"를 본문에 적고 만다.
        req.options.reasoning_enabled = true;

        inference_client::InferenceResult result = deps.inference->Infer(req);

        LOG("[flow] infer result: content=%s tool_calls=%zu",
            result.content.c_str(), result.tool_calls.size());

        if (result.tool_calls.empty())
            return result.content;

        // 모델의 tool_call 의도를 대화에 누적한다.
        nlohmann::json toolCallsJson = nlohmann::json::array();
        for (const auto& call : result.tool_calls) {
            toolCallsJson.push_back({
                {"id", call.id},
                {"type", "function"},
                {"function", {{"name", call.name}, {"arguments", call.arguments.dump()}}}
            });
        }
        messages.push_back({
            {"role", "assistant"},
            {"content", result.content},
            {"tool_calls", toolCallsJson}
        });

        // 각 tool 실행 결과를 tool 메시지로 피드백한다.
        for (const auto& call : result.tool_calls) {
            LOG("[flow] tool call: %s args=%s",
                call.name.c_str(), call.arguments.dump().c_str());

            nlohmann::json content;
            try {
                content = deps.dispatch(call.name, call.arguments);
            } catch (const core::ResultCode& rc) {
                content = {{"error", core::GetResultCodeString(rc)}};
            } catch (const std::exception& e) {
                content = {{"error", e.what()}};
            }
            LOG("[flow] tool result: %s -> %s",
                call.name.c_str(), content.dump().c_str());
            std::cout << "[tool] " << call.name << " -> " << content.dump() << "\n";
            messages.push_back({
                {"role", "tool"},
                {"tool_call_id", call.id},
                {"content", content.dump()}
            });
        }

        if (iter == kMaxToolIterations - 1)
            WARN("[flow] max tool iterations reached");
    }

    return "(요청을 완료하지 못했습니다 — 도구 호출 한도를 초과했습니다.)";
}

} // namespace jivi::agent
