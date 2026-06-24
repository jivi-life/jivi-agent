#pragma once

#include <nlohmann/json.hpp>
#include "agent/ISubAgent.h"
#include "agent/public/PublicTools.h"
#include "jivi_core/client/inferenceservice/InferenceServiceClient.h"

namespace jivi::agent {

/**
 * 외부정보(날씨·공휴일) 서브에이전트.
 *
 * PublicTools가 노출하는 get_weather / get_holiday로 scoped tool 루프를 돌려 답한다.
 */
class PublicAgent : public ISubAgent {
public:
    PublicAgent(PublicTools*                              tools,
                inference_client::InferenceServiceClient* inference);

    std::string Label() const override { return "PUBLIC"; }
    std::string Handle(const std::string& userText) override;

private:
    PublicTools*                              _tools;
    inference_client::InferenceServiceClient* _inference;
    nlohmann::json                            _toolSpecs;
};

} // namespace jivi::agent
