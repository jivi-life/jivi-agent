#pragma once

#include <string>
#include "jivi_core/common/service/IToolHandler.h"

namespace jivi::agent {

/**
 * 외부 공개 데이터(날씨·공휴일)를 IToolHandler로 노출한다.
 *
 * MCP가 아닌 외부 REST API를 로컬 tool로 래핑한다(cpp-httplib, HTTPS).
 *   - get_weather(location) → wttr.in
 *   - get_holiday(year)     → date.nager.at (대한민국 공휴일)
 * 호스트는 생성자/환경설정으로 바꿀 수 있다.
 */
class PublicTools : public jivi::service::IToolHandler {
public:
    explicit PublicTools(std::string weatherHost = "wttr.in",
                         std::string holidayHost = "date.nager.at");

    nlohmann::json               GetToolList() override;
    core::Result<nlohmann::json> CallTool(const std::string& toolName,
                                          const nlohmann::json& args) override;

private:
    core::Result<nlohmann::json> getWeather(const nlohmann::json& args);
    core::Result<nlohmann::json> getHoliday(const nlohmann::json& args);

    std::string _weatherHost;
    std::string _holidayHost;
};

} // namespace jivi::agent
