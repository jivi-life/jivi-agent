#include "AgentLoop.h"
#include "JiviAgentService.h"
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"
#include "jivi_core/common/result_code.h"
#include "jivi_core/common/util/log.h"

#include <iostream>
#include <string>

namespace jivi::agent {

namespace {

constexpr int kMaxToolIterations = 8;

const char* kSystemPrompt =
    "You are Jivi, a smart-home assistant. Use the provided tools to inspect and "
    "control devices and automation rules. Call a tool when you need live data or "
    "to perform an action; otherwise answer directly.";

} // namespace

void RunAgentLoop(JiviAgentService& service) {
    auto* inference = service.inference();
    if (!inference) {
        std::cerr << "[agent] Inference not available — agent loop skipped. "
                  << "Start llama-server and restart jivi-agent.\n";
        return;
    }

    const nlohmann::json& tools = service.tools();
    std::cout << "[agent] tool-calling loop ready (" << tools.size()
              << " tools). Enter text, or quit/exit to stop.\n";

    for (;;) {
        std::cout << "> ";
        std::cout.flush();

        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n[agent] EOF — exiting.\n";
            break;
        }
        if (line == "quit" || line == "exit") {
            std::cout << "[agent] Exiting.\n";
            break;
        }
        if (line.empty())
            continue;

        LOG("[flow] user input: %s", line.c_str());

        nlohmann::json messages = nlohmann::json::array();
        messages.push_back({{"role", "system"}, {"content", kSystemPrompt}});
        messages.push_back({{"role", "user"}, {"content", line}});

        try {
            for (int iter = 0; iter < kMaxToolIterations; ++iter) {
                LOG("[flow] infer iter=%d messages=%zu tools=%zu",
                    iter, messages.size(), tools.size());

                inference_client::InferRequest req;
                req.messages = messages;
                req.tools    = tools;

                inference_client::InferenceResult result = inference->Infer(req);

                LOG("[flow] infer result: content=%s tool_calls=%zu",
                    result.content.c_str(), result.tool_calls.size());

                if (result.tool_calls.empty()) {
                    LOG("[flow] assistant reply (len=%zu)", result.content.size());
                    std::cout << "\n" << result.content << "\n\n";
                    break;
                }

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
                        content = service.callTool(call.name, call.arguments);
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
        } catch (const std::exception& e) {
            ERROR("[flow] inference failed: %s", e.what());
            std::cerr << "[agent] inference failed: " << e.what() << "\n";
        }
    }
}

} // namespace jivi::agent
