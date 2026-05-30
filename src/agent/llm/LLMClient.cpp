#include "LLMClient.h"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include "jivi_core/common/util/log.h"

using json = nlohmann::json;

LLMClient::LLMClient(Config config) : _config(std::move(config)) {}

bool LLMClient::HealthCheck() const {
    httplib::Client cli(_config.baseUrl);
    cli.set_connection_timeout(_config.connectionTimeoutMs / 1000);
    auto res = cli.Get("/health");
    return res && res->status == 200;
}

std::optional<LLMClient::Response> LLMClient::Chat(
    const std::vector<Message>& messages,
    const std::vector<ToolDef>& tools,
    int maxTokens) const
{
    // "http://host:port" 형태에서 host, port 분리 (httplib::Client 생성자에 필요)
    std::string url = _config.baseUrl;
    std::string host;
    int port = 80;
    if (url.rfind("http://", 0) == 0) url = url.substr(7);
    auto colon = url.find(':');
    if (colon != std::string::npos) {
        host = url.substr(0, colon);
        port = std::stoi(url.substr(colon + 1));
    } else {
        host = url;
    }

    httplib::Client cli(host, port);
    cli.set_connection_timeout(_config.connectionTimeoutMs / 1000);
    cli.set_read_timeout(_config.readTimeoutMs / 1000);   // 온디바이스 LLM은 응답이 느릴 수 있음
    cli.set_write_timeout(_config.connectionTimeoutMs / 1000);

    // OpenAI Chat Completions 요청 본문 직렬화
    json jMessages = json::array();
    for (auto& m : messages) {
        // assistant + tool_calls: content는 null, tool_calls 배열 포함
        json msg = { {"role", m.role}, {"content", m.content.empty() ? json(nullptr) : json(m.content)} };
        if (!m.toolCallId.empty()) msg["tool_call_id"] = m.toolCallId;
        if (!m.toolCalls.empty()) {
            json jTc = json::array();
            for (auto& tc : m.toolCalls) {
                jTc.push_back({
                    {"id",   tc.id},
                    {"type", "function"},
                    {"function", {{"name", tc.name}, {"arguments", tc.arguments.dump()}}},
                });
            }
            msg["tool_calls"] = std::move(jTc);
        }
        jMessages.push_back(std::move(msg));
    }

    json body = {
        {"model",      _config.model},
        {"messages",   jMessages},
        {"max_tokens", maxTokens},
    };

    // tool calling: OpenAI function schema 형태로 직렬화
    if (!tools.empty()) {
        json jTools = json::array();
        for (auto& t : tools) {
            jTools.push_back({
                {"type", "function"},
                {"function", {
                    {"name",        t.name},
                    {"description", t.description},
                    {"parameters",  t.parameters},
                }},
            });
        }
        body["tools"] = std::move(jTools);
    }

    httplib::Headers headers = {
        {"Authorization", "Bearer " + _config.apiKey},
        {"Content-Type",  "application/json"},
    };

    auto res = cli.Post("/v1/chat/completions", headers, body.dump(), "application/json");
    if (!res) {
        ERROR("LLMClient: 연결 실패 (%d)", static_cast<int>(res.error()));
        return std::nullopt;
    }
    if (res->status != 200) {
        ERROR("LLMClient: HTTP %d — %s", res->status, res->body.c_str());
        return std::nullopt;
    }

    json resp;
    try { resp = json::parse(res->body); }
    catch (const std::exception& e) {
        ERROR("LLMClient: JSON 파싱 실패 — %s", e.what());
        return std::nullopt;
    }

    auto& message = resp["choices"][0]["message"];
    std::string reason = resp["choices"][0]["finish_reason"].get<std::string>();

    Response out;

    // finish_reason 또는 message에 tool_calls 필드가 있으면 ToolCalls 타입
    if ((reason == "tool_calls" || message.contains("tool_calls")) && !message["tool_calls"].is_null()) {
        out.type = Response::Type::ToolCalls;
        for (auto& tc : message["tool_calls"]) {
            ToolCall call;
            call.id   = tc["id"].get<std::string>();
            call.name = tc["function"]["name"].get<std::string>();
            try {
                call.arguments = json::parse(tc["function"]["arguments"].get<std::string>());
            } catch (...) {
                call.arguments = json::object();
            }
            out.toolCalls.push_back(std::move(call));
        }
    } else {
        out.type = Response::Type::Text;
        out.text = message.value("content", "");
    }

    return out;
}
