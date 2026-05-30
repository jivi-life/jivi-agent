#pragma once

#include <string>
#include <nlohmann/json.hpp>

class ITool {
public:
    virtual ~ITool() = default;
    virtual std::string    Name()            const = 0;
    virtual std::string    Description()     const = 0;
    virtual nlohmann::json ParameterSchema() const = 0;  // OpenAI function parameters schema
    virtual std::string    Execute(const nlohmann::json& args) = 0;
};
