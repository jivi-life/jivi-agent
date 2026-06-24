#include "agent/sub/DeviceControlAgent.h"
#include "agent/ToolLoop.h"
#include "jivi_core/common/util/log.h"

#include <array>
#include <stdexcept>
#include <string>

namespace jivi::agent {

namespace {

// 이 에이전트가 LLM에 노출할 device-manager tool 화이트리스트. (tool_list 관리)
constexpr std::array<const char*, 3> kAllowedTools = {
    "list_devices", "get_device", "set_device_state"};

const char* kSystemPrompt =
    "당신은 Jivi의 기기 제어 에이전트입니다. 사용자의 명령을 도구로 직접 실행합니다.\n"
    "규칙:\n"
    "1. 사용자에게 되묻지 마세요. 항상 먼저 list_devices를 호출해 등록된 기기 목록을 확인하세요.\n"
    "2. 사용자가 말한 기기를 목록에서 찾으세요. 한국어 명칭은 기기의 name 또는 description과\n"
    "   의미로 매칭합니다 (예: \"플러그\" → description이 \"Smart plug\"인 기기).\n"
    "3. set_device_state로 상태를 변경하세요. deviceId를 반드시 포함해야 합니다.\n"
    "   list_devices에서 찾은 기기의 deviceId를 그대로 쓰세요.\n"
    "   끄기 예시: {\"deviceId\": \"0x00158d0001abcdef\", \"state\": {\"state\": \"OFF\"}}\n"
    "   켜기는 state를 {\"state\": \"ON\"}으로 합니다.\n"
    "4. 실행을 마치면 수행 결과를 한국어로 간단히 보고하세요.";

bool isAllowed(const std::string& name) {
    for (const char* allowed : kAllowedTools)
        if (name == allowed)
            return true;
    return false;
}

} // namespace

DeviceControlAgent::DeviceControlAgent(dm_client::DeviceManagerClient*           dm,
                                       inference_client::InferenceServiceClient* inference)
    : _dm(dm), _inference(inference), _tools(nlohmann::json::array()) {
    for (const auto& tool : _dm->GetToolList()) {
        std::string name = tool.at("function").at("name").get<std::string>();
        if (isAllowed(name))
            _tools.push_back(tool);
    }
    LOG("DeviceControlAgent ready: %zu tools", _tools.size());
}

std::string DeviceControlAgent::Handle(const std::string& userText) {
    ToolLoopDeps deps;
    deps.inference    = _inference;
    deps.systemPrompt = kSystemPrompt;
    deps.tools        = _tools;
    deps.dispatch     = [this](const std::string& name, const nlohmann::json& args) -> nlohmann::json {
        auto result = _dm->CallTool(name, args);
        if (!result)
            throw std::runtime_error(result.error().message);
        return *result;
    };
    return RunToolLoop(deps, userText);
}

} // namespace jivi::agent
