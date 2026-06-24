#pragma once

#include <string>
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"

namespace jivi::agent {

/**
 * 오케스트레이터 라우팅 분류기.
 *
 * 발화를 LLM 1콜(tool 없음, temperature=0)로 분류해 라벨 문자열을 반환한다.
 * 지원 라벨: DEVICE_CONTROL · PUBLIC · DIRECT_ANSWER. 파싱 실패 시 DIRECT_ANSWER.
 */
class IntentClassifier {
public:
    explicit IntentClassifier(inference_client::InferenceServiceClient* inference);

    std::string Classify(const std::string& userText);

private:
    inference_client::InferenceServiceClient* _inference;
};

} // namespace jivi::agent
