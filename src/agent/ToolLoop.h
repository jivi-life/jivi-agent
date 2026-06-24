#pragma once

#include <functional>
#include <string>
#include <nlohmann/json.hpp>
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"

namespace jivi::agent {

// tool 이름과 인자를 받아 실행 결과 JSON을 반환한다. 실패 시 throw하면 루프가
// {"error": ...}로 감싸 LLM에게 되먹인다.
using ToolDispatch = std::function<nlohmann::json(const std::string& name, const nlohmann::json& args)>;

struct ToolLoopDeps {
    inference_client::InferenceServiceClient* inference = nullptr;
    std::string    systemPrompt;
    nlohmann::json tools = nlohmann::json::array();  // 이 에이전트의 tool 서브셋
    ToolDispatch   dispatch;
};

/**
 * 한 발화에 대한 tool-calling 루프.
 *
 * system + user로 대화를 시작해, 모델이 tool을 호출하면 dispatch로 실행하고 결과를
 * 되먹이길 반복한다(최대 kMaxToolIterations). 모델이 더 이상 tool을 호출하지 않으면
 * 그 응답 텍스트를 반환한다. Infer 실패는 std::runtime_error로 전파된다.
 */
std::string RunToolLoop(const ToolLoopDeps& deps, const std::string& userText);

} // namespace jivi::agent
