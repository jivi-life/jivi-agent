#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#include "util/log.h"
#include "DeviceManagerClient.h"
#include "DeviceClient.h"
#include "EndpointClient.h"
#include "NLUAgent.h"

// ─── 결과 코드 → 텍스트 ───────────────────────────────────────────────────────

static const char* ResultStr(int32_t code) {
    switch (code) {
        case 1:   return "SUCCESS";
        case 101: return "INVALID_ARGUMENT";
        case 300: return "NOT_FOUND";
        case 502: return "INVALID_STATE";
        default:  return "UNKNOWN";
    }
}

// ─── 기기 정보 출력 ───────────────────────────────────────────────────────────

static void RunDeviceInfo(dm_client::DeviceManagerClient& dmClient) {
    auto devices = dmClient.GetDevices();
    if (devices.empty()) {
        std::cout << "[INFO] 등록된 기기가 없습니다.\n";
        return;
    }

    std::cout << "\n=== Device Info (" << devices.size() << "개) ===\n";
    for (const auto& [id, client] : devices) {
        dm_client::DeviceInfo info = client->GetInfo();
        std::cout << "\n[Device]\n"
                  << "  id      : " << info.deviceId << "\n"
                  << "  name    : " << info.name     << "\n"
                  << "  type    : " << info.type     << "\n"
                  << "  vendor  : " << info.vendor   << "\n"
                  << "  model   : " << info.model    << "\n"
                  << "  online  : " << (info.online ? "true" : "false") << "\n";

        auto endpoints = client->GetEndpoints();
        for (const auto& [epId, epClient] : endpoints) {
            dm_client::EndpointInfo epInfo = epClient->GetInfo();
            std::cout << "  [Endpoint] " << epId << "  exposes=" << epInfo.exposes.size() << "\n";
            for (const auto& expose : epInfo.exposes) {
                std::string access;
                if (expose.access & 0x01) access += "R";
                if (expose.access & 0x02) access += "W";
                if (expose.access & 0x04) access += "S";
                std::cout << "    " << std::left << std::setw(4) << access
                          << " " << std::setw(24) << expose.property
                          << " type=" << std::setw(10) << expose.type
                          << " '" << expose.label << "'\n";
            }
        }
    }
    std::cout << "===========================\n";
}

// ─── 기기 이름 변경 ───────────────────────────────────────────────────────────

static void RunRename(dm_client::DeviceManagerClient& dmClient) {
    auto devices = dmClient.GetDevices();
    if (devices.empty()) {
        std::cout << "[ERROR] 등록된 기기가 없습니다.\n";
        return;
    }

    // 기기 목록 출력 및 선택
    std::shared_ptr<dm_client::DeviceClient> target;
    if (devices.size() == 1) {
        target = devices.begin()->second;
        dm_client::DeviceInfo info = target->GetInfo();
        std::cout << "  대상 기기: " << info.deviceId << " (현재 이름: '" << info.name << "')\n";
    } else {
        std::cout << "  기기 목록:\n";
        int idx = 0;
        std::vector<std::shared_ptr<dm_client::DeviceClient>> list;
        for (const auto& [id, client] : devices) {
            dm_client::DeviceInfo info = client->GetInfo();
            std::cout << "  [" << idx++ << "] " << info.deviceId
                      << " (현재 이름: '" << info.name << "')\n";
            list.push_back(client);
        }
        std::cout << "  번호 선택> ";
        std::string sel;
        std::getline(std::cin, sel);
        int n = -1;
        try { n = std::stoi(sel); } catch (...) {}
        if (n < 0 || n >= static_cast<int>(list.size())) {
            std::cout << "[ERROR] 잘못된 선택입니다.\n";
            return;
        }
        target = list[n];
    }

    std::cout << "  새 이름 입력> ";
    std::string newName;
    std::getline(std::cin, newName);
    if (newName.empty()) {
        std::cout << "[ERROR] 이름을 입력해주세요.\n";
        return;
    }

    dm_client::DeviceInfo info = target->GetInfo();
    core::ResultCode rc = dmClient.SetDeviceName(info.deviceId, newName);
    if (rc == core::ResultCode::SUCCESS) {
        std::cout << "[OK] '" << info.deviceId << "' 이름을 '" << newName << "'(으)로 변경했습니다.\n";
    } else {
        std::cout << "[ERROR] 이름 변경 실패: " << static_cast<int>(rc) << "\n";
    }
}

// ─── 테스트 케이스 실행 ───────────────────────────────────────────────────────

static void RunTest(NLUAgent& agent, const std::string& text) {
    std::cout << "\n[TEST] 입력: \"" << text << "\"\n";
    int32_t rc = agent.ProcessUtterance(text);
    std::cout << "       결과: " << rc << " (" << ResultStr(rc) << ")\n";
}

// ─── main ─────────────────────────────────────────────────────────────────────

int main() {
    std::cout << "=== NLU Agent 테스트 ===\n\n";

    // DeviceManager 연결
    dm_client::DeviceManagerClient dmClient;
    try {
        dmClient.Connect();
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] DeviceManager 연결 실패: " << e.what() << "\n";
        return 1;
    }
    std::cout << "[OK] DeviceManager 연결 성공\n";

    // NLUAgent 초기화
    NLUAgent agent(&dmClient);
    if (!agent.Initialize()) {
        std::cerr << "[ERROR] NLUAgent 초기화 실패\n";
        return 1;
    }
    std::cout << "[OK] NLUAgent 초기화 성공\n";

    // ── 자동 테스트 케이스 ──────────────────────────────────────────────────

    std::cout << "\n--- 자동 테스트 ---";

    const std::vector<std::string> testCases = {
        // 정상 케이스
        "플러그 켜줘",
        "플러그 꺼줘",
        "플러그 켜",
        "꺼",                      // 기기명 없음 (단일 기기이므로 매칭 기대)
        "켜줘",
        "on",
        "off",
        "플러그 토글",
        // 비정상 케이스
        "",                        // 빈 문자열
        "안녕하세요",              // 인식 불가 발화
        "에어컨 켜줘",             // 없는 기기
    };

    for (const auto& text : testCases) {
        RunTest(agent, text);
    }

    // ── 대화형 테스트 ───────────────────────────────────────────────────────

    std::cout << "\n--- 대화형 테스트 (q: 종료, r: 이름 변경, i: 기기 정보) ---\n";
    std::string input;
    while (true) {
        std::cout << "\n발화 입력> ";
        std::getline(std::cin, input);
        if (input == "q" || input == "quit" || input == "exit") break;
        if (input == "r" || input == "rename") { RunRename(dmClient);     continue; }
        if (input == "i" || input == "info")   { RunDeviceInfo(dmClient); continue; }
        RunTest(agent, input);
    }

    std::cout << "\n=== 테스트 종료 ===\n";

    dmClient.Disconnect();
    return 0;
}
