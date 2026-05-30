#pragma once

#include <string>

class ISubAgent {
public:
    virtual ~ISubAgent() = default;
    virtual bool        CanHandle(const std::string& text) const = 0;
    virtual std::string Run(const std::string& text)             = 0;  // TTS용 결과 텍스트 반환
    virtual std::string Name()                                   const = 0;
};
