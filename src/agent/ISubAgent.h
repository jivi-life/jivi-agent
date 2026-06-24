#pragma once

#include <string>

namespace jivi::agent {

/**
 * 오케스트레이터가 라벨에 따라 위임하는 도메인 서브에이전트.
 *
 * 각 서브에이전트는 자신이 쓸 tool 서브셋과 전용 시스템 프롬프트를 들고,
 * Handle()에서 scoped tool-calling 루프(RunToolLoop)를 돌려 최종 응답을 반환한다.
 */
class ISubAgent {
public:
    virtual ~ISubAgent() = default;

    // 오케스트레이터 분류 라벨과 매칭되는 이름 (예: "DEVICE_CONTROL").
    virtual std::string Label() const = 0;

    // 한 발화를 처리하고 사용자에게 보여줄 최종 응답을 반환한다.
    virtual std::string Handle(const std::string& userText) = 0;
};

} // namespace jivi::agent
