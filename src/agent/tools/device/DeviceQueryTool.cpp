#include "DeviceQueryTool.h"
#include <nlohmann/json.hpp>
#include "jivi_core/client/devicemanager/DeviceClient.h"
#include "jivi_core/client/devicemanager/EndpointClient.h"
#include "jivi_core/common/util/log.h"

using json = nlohmann::json;

DeviceQueryTool::DeviceQueryTool(const AgentDependencies& deps) : _deps(deps) {}

std::string DeviceQueryTool::Description() const {
    return "위치나 이름으로 스마트홈 디바이스 목록을 조회합니다. "
           "location(위치명)과 name(기기명 검색어)은 선택 인자입니다. "
           "둘 다 생략하면 전체 목록을 반환합니다.";
}

nlohmann::json DeviceQueryTool::ParameterSchema() const {
    return {
        {"type", "object"},
        {"properties", {
            {"location", {{"type","string"}, {"description","조회할 위치 이름 (예: 거실, 침실)"}}},
            {"name",     {{"type","string"}, {"description","디바이스 이름 검색어 (부분 일치)"}}},
        }},
    };
}

std::string DeviceQueryTool::Execute(const json& args) {
    if (!_deps.dmClient) return R"({"error":"DeviceManagerClient 없음"})";

    // 위치명 → locationId 매핑
    uint64_t filterLocationId = 0;
    if (args.contains("location") && args["location"].is_string()) {
        std::string locName = args["location"].get<std::string>();
        for (auto& loc : _deps.dmClient->GetLocationList()) {
            if (loc.value == locName) { filterLocationId = loc.id; break; }
        }
        if (filterLocationId == 0) {
            LOG("DeviceQueryTool: 위치 '%s' 를 찾지 못함 — 전체 조회로 폴백", locName.c_str());
        }
    }

    std::string nameFilter;
    if (args.contains("name") && args["name"].is_string()) {
        nameFilter = args["name"].get<std::string>();
    }

    auto devices = _deps.dmClient->GetDevices();
    json result  = json::array();

    for (auto& [id, deviceClient] : devices) {
        auto info = deviceClient->GetInfo();

        // 위치 필터
        if (filterLocationId != 0 && info.locationId != filterLocationId) continue;

        // 이름 필터 (부분 일치)
        if (!nameFilter.empty() && info.name.find(nameFilter) == std::string::npos) continue;

        // LLM에 전달할 endpoint + 제어 가능한 property 목록
        json endpoints = json::array();
        for (auto& epId : info.endpointIds) {
            auto ep = deviceClient->GetEndpoint(epId);
            if (!ep) continue;
            auto epInfo = ep->GetInfo();

            json controls = json::array();
            for (auto& expose : epInfo.exposes) {
                if (expose.access & 0x02) {  // 쓰기 가능
                    controls.push_back(expose.property);
                }
            }
            endpoints.push_back({
                {"endpoint_id", epId},
                {"controls",    controls},
            });
        }

        result.push_back({
            {"device_id",  info.deviceId},
            {"name",       info.name},
            {"type",       info.type},
            {"online",     info.online},
            {"location_id",info.locationId},
            {"endpoints",  endpoints},
        });
    }

    return result.dump();
}
