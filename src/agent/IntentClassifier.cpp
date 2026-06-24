#include "agent/IntentClassifier.h"
#include "jivi_core/common/util/log.h"

#include <array>

namespace jivi::agent {

namespace {

// jivi-agent/test/prompts.py의 with_examples 변형을 이번 범위(3 라벨)로 축약 포팅.
const char* kRoutingPrompt =
    "당신은 스마트홈 비서 Jivi의 오케스트레이터입니다.\n"
    "사용자 발화를 읽고, 아래 3개 에이전트 중 처리를 맡길 한 곳을 고르세요.\n\n"
    "- DEVICE_CONTROL: 집 안 기기를 조회하거나 조작 (목록, 상태 확인, 켜기/끄기, 값 설정 등)\n"
    "- PUBLIC: 집 밖의 외부 데이터가 필요한 질문 (날씨, 미세먼지, 공휴일, 날짜)\n"
    "- DIRECT_ANSWER: 인사·감사·잡담, 또는 비서가 바로 답할 수 있는 일반 상식 질문\n\n"
    "예시:\n"
    "- \"거실 불 꺼줘\"        → DEVICE_CONTROL\n"
    "- \"플러그 켜져 있어?\"   → DEVICE_CONTROL\n"
    "- \"오늘 날씨 어때?\"     → PUBLIC\n"
    "- \"올해 공휴일 알려줘\"  → PUBLIC\n"
    "- \"고마워\"             → DIRECT_ANSWER\n\n"
    "반드시 아래 JSON 한 줄로만 답하세요. 다른 말은 쓰지 마세요.\n"
    "{\"label\": \"<위 3개 중 하나>\", \"reason\": \"<한 줄 근거>\"}";

constexpr std::array<const char*, 3> kLabels = {
    "DEVICE_CONTROL", "PUBLIC", "DIRECT_ANSWER"};

// 모델 응답 본문에서 첫 '{'..마지막 '}' 구간의 "label" 값을 방어적으로 추출한다.
std::string parseLabel(const std::string& content) {
    auto begin = content.find('{');
    auto end   = content.rfind('}');
    if (begin == std::string::npos || end == std::string::npos || end <= begin)
        return "DIRECT_ANSWER";

    try {
        auto j = nlohmann::json::parse(content.substr(begin, end - begin + 1));
        std::string label = j.value("label", "");
        for (const char* valid : kLabels)
            if (label == valid)
                return label;
    } catch (const std::exception& e) {
        WARN("[route] label parse failed: %s", e.what());
    }
    return "DIRECT_ANSWER";
}

} // namespace

IntentClassifier::IntentClassifier(inference_client::InferenceServiceClient* inference)
    : _inference(inference) {}

std::string IntentClassifier::Classify(const std::string& userText) {
    inference_client::InferRequest req;
    req.messages = nlohmann::json::array({
        {{"role", "system"}, {"content", kRoutingPrompt}},
        {{"role", "user"}, {"content", userText}},
    });
    // tools 미전달 — 분류는 순수 텍스트 응답.

    inference_client::GenerationSettings gs;
    gs.temperature = 0.0f;  // 결정성
    gs.seed        = 0;
    gs.max_tokens  = 128;
    req.options.generation_settings_override = gs;

    try {
        inference_client::InferenceResult result = _inference->Infer(req);
        std::string label = parseLabel(result.content);
        LOG("[route] '%s' -> %s", userText.c_str(), label.c_str());
        return label;
    } catch (const std::exception& e) {
        WARN("[route] classify failed (fallback DIRECT_ANSWER): %s", e.what());
        return "DIRECT_ANSWER";
    }
}

} // namespace jivi::agent
