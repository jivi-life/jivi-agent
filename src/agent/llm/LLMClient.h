#pragma once

#include <optional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct LLMConfig {
    std::string baseUrl   = "http://jivi-life.com:8094";
    std::string apiKey    = "jivi-infer";
    std::string model     = "Gemma4-E2B";
    int         connectionTimeoutMs = 5000;
    int         readTimeoutMs       = 90000;  // LLM 추론은 오래 걸릴 수 있음
};

// cpp-httplib 직접 사용 (jivi::http::HttpClient는 { "result_code", "data" } 응답 포맷 전용)
class LLMClient {
public:
    using Config = LLMConfig;

    struct ToolCall {
        std::string    id;
        std::string    name;
        nlohmann::json arguments;
    };

    struct Message {
        std::string            role;        // "system" | "user" | "assistant" | "tool"
        std::string            content;
        std::string            toolCallId;  // role="tool" 일 때 대응하는 tool_call id
        std::vector<ToolCall>  toolCalls;   // role="assistant" + tool call 응답일 때
    };

    struct ToolDef {
        std::string    name;
        std::string    description;
        nlohmann::json parameters;
    };

    struct Response {
        enum class Type { Text, ToolCalls };
        Type                  type = Type::Text;
        std::string           text;
        std::vector<ToolCall> toolCalls;
    };

    explicit LLMClient(Config config = Config{});

    std::optional<Response> Chat(
        const std::vector<Message>& messages,
        const std::vector<ToolDef>& tools = {},
        int maxTokens = 8192) const;

    bool HealthCheck() const;

private:
    Config _config;
};
