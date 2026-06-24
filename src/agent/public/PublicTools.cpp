#include "agent/public/PublicTools.h"
#include "jivi_core/common/util/log.h"

#include <httplib.h>

#include <ctime>
#include <string>

namespace jivi::agent {

namespace {

using nlohmann::json;

json FunctionSpec(std::string name, std::string description, json parameters) {
    return {
        {"type", "function"},
        {"function", {
            {"name", std::move(name)},
            {"description", std::move(description)},
            {"parameters", std::move(parameters)},
        }},
    };
}

int currentYear() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    return tm.tm_year + 1900;
}

// 경로 세그먼트의 공백만 '+'로 치환한다(영문 도시명 가정).
std::string pathSafe(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s)
        out += (c == ' ') ? '+' : c;
    return out;
}

} // namespace

PublicTools::PublicTools(std::string weatherHost, std::string holidayHost)
    : _weatherHost(std::move(weatherHost)), _holidayHost(std::move(holidayHost)) {}

nlohmann::json PublicTools::GetToolList() {
    return json::array({
        FunctionSpec("get_weather",
            "특정 지역의 현재 날씨를 조회한다. location은 영문 도시명(예: Seoul, Busan).",
            {{"type", "object"},
             {"properties", {
                 {"location", {{"type", "string"}, {"description", "영문 도시명 (예: Seoul)"}}},
             }},
             {"required", json::array({"location"})}}),
        FunctionSpec("get_holiday",
            "대한민국의 특정 연도 공휴일 목록을 조회한다. year 생략 시 올해.",
            {{"type", "object"},
             {"properties", {
                 {"year", {{"type", "integer"}, {"description", "조회할 연도 (예: 2026)"}}},
             }},
             {"required", json::array()}}),
    });
}

core::Result<nlohmann::json> PublicTools::CallTool(const std::string& toolName,
                                                   const nlohmann::json& args) {
    if (toolName == "get_weather") return getWeather(args);
    if (toolName == "get_holiday") return getHoliday(args);
    return core::Err(core::INVALID_ARGUMENT,
        "Unknown tool '" + toolName + "'. Available: get_weather, get_holiday");
}

core::Result<nlohmann::json> PublicTools::getWeather(const nlohmann::json& args) {
    if (!args.contains("location") || !args.at("location").is_string())
        return core::Err(core::MISSING_ARGUMENT, "get_weather requires string 'location'");

    std::string location = args.at("location").get<std::string>();

    httplib::Client cli("https://" + _weatherHost);
    cli.set_connection_timeout(5, 0);
    cli.set_read_timeout(10, 0);

    auto res = cli.Get("/" + pathSafe(location) + "?format=j1&lang=ko");
    if (!res)
        return core::Err(core::CONNECTION_FAILED, "weather request to " + _weatherHost + " failed");
    if (res->status != 200)
        return core::Err(core::FAILED, "weather http status " + std::to_string(res->status));

    try {
        auto j = json::parse(res->body);
        const auto& cur = j.at("current_condition").at(0);

        std::string desc;
        if (cur.contains("lang_ko") && cur.at("lang_ko").is_array() && !cur.at("lang_ko").empty())
            desc = cur.at("lang_ko").at(0).value("value", "");
        if (desc.empty() && cur.contains("weatherDesc") && cur.at("weatherDesc").is_array()
            && !cur.at("weatherDesc").empty())
            desc = cur.at("weatherDesc").at(0).value("value", "");

        return json{
            {"location", location},
            {"temp_C", cur.value("temp_C", "")},
            {"feelsLike_C", cur.value("FeelsLikeC", "")},
            {"humidity", cur.value("humidity", "")},
            {"description", desc},
        };
    } catch (const std::exception& e) {
        return core::Err(core::FAILED, std::string("weather parse failed: ") + e.what());
    }
}

core::Result<nlohmann::json> PublicTools::getHoliday(const nlohmann::json& args) {
    int year = currentYear();
    if (args.contains("year") && args.at("year").is_number_integer())
        year = args.at("year").get<int>();

    httplib::Client cli("https://" + _holidayHost);
    cli.set_connection_timeout(5, 0);
    cli.set_read_timeout(10, 0);

    auto res = cli.Get("/api/v3/PublicHolidays/" + std::to_string(year) + "/KR");
    if (!res)
        return core::Err(core::CONNECTION_FAILED, "holiday request to " + _holidayHost + " failed");
    if (res->status != 200)
        return core::Err(core::FAILED, "holiday http status " + std::to_string(res->status));

    try {
        auto j = json::parse(res->body);
        json holidays = json::array();
        for (const auto& h : j) {
            holidays.push_back({
                {"date", h.value("date", "")},
                {"name", h.value("localName", h.value("name", ""))},
            });
        }
        return json{{"year", year}, {"country", "KR"}, {"holidays", holidays}};
    } catch (const std::exception& e) {
        return core::Err(core::FAILED, std::string("holiday parse failed: ") + e.what());
    }
}

} // namespace jivi::agent
