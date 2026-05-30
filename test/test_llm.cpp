#include <iostream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <httplib.h>

using json = nlohmann::json;

static const std::string HOST    = "jivi-life.com";
static const int         PORT    = 8094;
static const std::string API_KEY = "jivi-infer";
static const std::string MODEL   = "Gemma4-E2B";

static void ok  (const std::string& msg) { std::cout << "  [OK]   " << msg << "\n"; }
static void fail(const std::string& msg) { std::cout << "  [FAIL] " << msg << "\n"; }
static void step(const std::string& msg) {
    std::cout << "\n==================================================\n"
              << msg << "\n"
              << "==================================================\n";
}

static httplib::Headers makeHeaders() {
    return {
        {"Authorization", "Bearer " + API_KEY},
        {"Content-Type",  "application/json"},
    };
}

// ─── Test 1: Health Check ─────────────────────────────────────────────────────

static void testHealth(httplib::Client& cli) {
    step("Test 1: Health Check");
    auto res = cli.Get("/health");
    if (!res)          { fail("연결 실패: " + httplib::to_string(res.error())); return; }
    if (res->status == 200) ok("status=200  body=" + res->body);
    else                    fail("status=" + std::to_string(res->status));
}

// ─── Test 2: 기본 한국어 채팅 ─────────────────────────────────────────────────

static void testChat(httplib::Client& cli) {
    step("Test 2: 기본 한국어 채팅");
    json body = {
        {"model",      MODEL},
        {"messages",   json::array({{ {"role","user"}, {"content","안녕, 넌 뭘 할 수 있어?"} }})},
        {"max_tokens", 128},
    };
    auto res = cli.Post("/v1/chat/completions", makeHeaders(), body.dump(), "application/json");
    if (!res) { fail("연결 실패"); return; }
    try {
        auto content = json::parse(res->body)["choices"][0]["message"]["content"].get<std::string>();
        ok("응답: " + content.substr(0, 100) + "...");
    } catch (const std::exception& e) {
        fail(std::string("파싱 오류: ") + e.what() + "  body=" + res->body.substr(0, 200));
    }
}

// ─── Test 3: Tool Calling ─────────────────────────────────────────────────────

static void testToolCalling(httplib::Client& cli) {
    step("Test 3: Tool Calling — '거실에 있는 조명을 꺼줘'");

    json tools = json::array({
        { {"type","function"}, {"function", {
            {"name",        "query_devices"},
            {"description", "위치나 이름으로 스마트홈 디바이스 목록을 조회합니다."},
            {"parameters",  {
                {"type","object"},
                {"properties", {
                    {"location", {{"type","string"}, {"description","조회할 위치 이름 (예: 거실, 침실)"}}},
                    {"name",     {{"type","string"}, {"description","디바이스 이름 검색어"}}},
                }},
            }},
        }}},
        { {"type","function"}, {"function", {
            {"name",        "control_device"},
            {"description", "스마트홈 디바이스를 제어합니다 (켜기/끄기/값 설정)."},
            {"parameters",  {
                {"type","object"},
                {"required", {"device_id", "endpoint_id", "state"}},
                {"properties", {
                    {"device_id",   {{"type","string"}, {"description","디바이스 ID"}}},
                    {"endpoint_id", {{"type","string"}, {"description","엔드포인트 ID"}}},
                    {"state",       {{"type","object"}, {"description","설정할 상태 (예: {\"state\":\"OFF\"})"}}},
                }},
            }},
        }}},
    });

    json messages = json::array({
        { {"role","system"}, {"content",
            "당신은 스마트홈 AI 어시스턴트입니다. "
            "사용자의 요청을 이해하고 적절한 도구를 사용하여 디바이스를 제어하세요. "
            "도구 호출 결과를 바탕으로 자연스럽게 답변하세요."
        }},
        { {"role","user"}, {"content","거실에 있는 조명을 꺼줘"} },
    });

    for (int round = 1; round <= 5; ++round) {
        std::cout << "\n  [Round " << round << "] LLM 호출 중...\n";

        json body = {
            {"model",      MODEL},
            {"messages",   messages},
            {"tools",      tools},
            {"max_tokens", 512},
        };
        auto res = cli.Post("/v1/chat/completions", makeHeaders(), body.dump(), "application/json");
        if (!res) { fail("연결 실패"); return; }

        json resp;
        try { resp = json::parse(res->body); }
        catch (...) { fail("JSON 파싱 실패: " + res->body.substr(0, 200)); return; }

        auto& choice  = resp["choices"][0];
        auto  message = choice["message"];
        auto  reason  = choice["finish_reason"].get<std::string>();

        // 디버그 출력 (앞 200자)
        std::cout << "  [Raw] finish_reason=" << reason
                  << "  message=" << message.dump().substr(0, 200) << "\n";

        messages.push_back(message);

        // tool_calls 응답
        if (reason == "tool_calls" || message.contains("tool_calls")) {
            for (auto& tc : message["tool_calls"]) {
                std::string fn   = tc["function"]["name"].get<std::string>();
                json        args = json::parse(tc["function"]["arguments"].get<std::string>());
                std::cout << "  [Tool] " << fn << "(" << args.dump() << ")\n";

                // 모의 툴 실행 결과
                json result;
                if (fn == "query_devices") {
                    result = json::array({{
                        {"device_id","dev_001"}, {"name","거실 조명"},
                        {"endpoint_id","_global"}, {"location","거실"},
                        {"state",{{"state","ON"}}},
                    }});
                } else if (fn == "control_device") {
                    result = { {"success",true}, {"message","상태가 변경되었습니다."} };
                } else {
                    result = { {"error","unknown tool"} };
                }

                std::cout << "  [Tool Result] " << result.dump() << "\n";
                messages.push_back({
                    {"role",         "tool"},
                    {"tool_call_id", tc["id"]},
                    {"content",      result.dump()},
                });
            }
            continue;
        }

        // 최종 텍스트 응답
        if (message.contains("content") && !message["content"].is_null()) {
            ok("최종 응답: " + message["content"].get<std::string>());
            return;
        }

        fail("예상치 못한 응답: " + reason);
        return;
    }
    fail("루프 5회 초과");
}

// ─── main ─────────────────────────────────────────────────────────────────────

int main() {
    httplib::Client cli(HOST, PORT);
    cli.set_connection_timeout(5);
    cli.set_read_timeout(30);

    testHealth(cli);
    testChat(cli);
    testToolCalling(cli);

    std::cout << "\n완료\n";
    return 0;
}
