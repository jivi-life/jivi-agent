#include <atomic>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#include "jivi_core/common/util/log.h"
#include "DeviceManagerClient.h"
#include "DeviceClient.h"
#include "EndpointClient.h"
#include "ControllerClient.h"
#include "JiviAgent.h"

// ─── 결과 코드 → 텍스트 ───────────────────────────────────────────────────────

static const char* ResultStr(int32_t code) {
    switch (code) {
        case 1:   return "SUCCESS";
        case 101: return "INVALID_ARGUMENT";
        case 104: return "MISSING_ARGUMENT (기기 특정 불가 — 이름을 더 구체적으로)";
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

// ─── 페어링 ───────────────────────────────────────────────────────────────────

static void RunPairing(dm_client::DeviceManagerClient& dmClient) {
    auto controller = dmClient.GetZigbeeController();
    if (!controller) {
        std::cout << "[ERROR] ZigbeeController를 가져올 수 없습니다.\n";
        return;
    }

    std::cout << "  페어링 시간(초) 입력 [기본값 60]> ";
    std::string secStr;
    std::getline(std::cin, secStr);
    int32_t timeSec = 60;
    if (!secStr.empty()) {
        try { timeSec = std::stoi(secStr); } catch (...) { timeSec = 60; }
    }

    // 카운트다운 시그널 콜백 등록 (sdbus 이벤트루프 스레드에서 호출됨)
    std::atomic<int32_t> lastCountdown{timeSec};
    controller->SetOnPairingCountdown([&](int32_t remaining) {
        lastCountdown.store(remaining);
        std::cout << "\r  [페어링] 남은 시간: " << remaining << "초   " << std::flush;
        if (remaining == 0) std::cout << "\n  [페어링] 시간 종료\n";
    });

    controller->SetOnControllerStateChanged([](bool active) {
        std::cout << "\n  [컨트롤러] 상태 변경: " << (active ? "페어링 중" : "페어링 종료") << "\n";
    });

    core::ResultCode rc = controller->StartPairing(timeSec);
    if (rc != core::ResultCode::SUCCESS) {
        std::cout << "[ERROR] StartPairing 실패: " << static_cast<int>(rc) << "\n";
        return;
    }
    std::cout << "  [페어링] 시작 (" << timeSec << "초). 기기를 페어링 모드로 설정하세요.\n"
              << "  Enter 입력 시 중단합니다.\n";

    std::string dummy;
    std::getline(std::cin, dummy);

    rc = controller->StopPairing();
    std::cout << "\n  [페어링] 중단 요청 → " << (rc == core::ResultCode::SUCCESS ? "OK" : "FAIL") << "\n";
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

static void RunTest(JiviAgent& agent, const std::string& text) {
    std::cout << "\n[TEST] 입력: \"" << text << "\"\n";
    int32_t rc = agent.ProcessSTT(text);
    std::cout << "       결과: " << rc << " (" << ResultStr(rc) << ")\n";
}

// ─── main ─────────────────────────────────────────────────────────────────────

int main() {
    std::cout << "=== Jivi Agent 테스트 ===\n\n";

    // DeviceManager 연결
    dm_client::DeviceManagerClient dmClient;
    try {
        dmClient.Connect();
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] DeviceManager 연결 실패: " << e.what() << "\n";
        return 1;
    }
    std::cout << "[OK] DeviceManager 연결 성공\n";

    // JiviAgent 초기화
    JiviAgent agent(&dmClient);
    if (!agent.Initialize()) {
        std::cerr << "[ERROR] JiviAgent 초기화 실패\n";
        return 1;
    }
    std::cout << "[OK] JiviAgent 초기화 성공\n";

    // ── 자동 테스트 케이스 ──────────────────────────────────────────────────

    std::cout << "\n--- 자동 테스트 ---";

    const std::vector<std::string> testCases = {
        // ── 기본 제어 ──────────────────────────────────────────────────────
        "플러그 켜줘",
        "플러그 꺼줘",
        "플러그 켜",
        "on",
        "off",
        "플러그 토글",

        // ── 기기명 없는 발화 ────────────────────────────────────────────────
        // 기기 1개: 자동 매칭 / 기기 2개+: AMBIGUOUS (MISSING_ARGUMENT)
        "꺼",
        "켜줘",

        // ── 다중 기기 구분 (기기 이름 설정 후 테스트) ──────────────────────
        // 예) 기기 이름을 "거실 플러그" / "주방 플러그"로 설정했을 때
        "거실 플러그 켜줘",        // → "거실 플러그" 매칭 기대
        "주방 플러그 꺼줘",        // → "주방 플러그" 매칭 기대
        "플러그 켜줘",             // → 둘 다 "플러그" 포함 시 AMBIGUOUS

        // ── 비정상 케이스 ──────────────────────────────────────────────────
        "",                        // 빈 문자열 → INVALID_ARGUMENT
        "안녕하세요",              // 인식 불가 → INVALID_ARGUMENT
        "에어컨 켜줘",             // 없는 기기 → NOT_FOUND
    };

    for (const auto& text : testCases) {
        RunTest(agent, text);
    }

    // ── 대화형 테스트 ───────────────────────────────────────────────────────

    std::cout << "\n--- 대화형 테스트 (q: 종료, r: 이름 변경, i: 기기 정보, p: 페어링) ---\n";
    std::string input;
    while (true) {
        std::cout << "\n발화 입력> ";
        std::getline(std::cin, input);
        if (input == "q" || input == "quit" || input == "exit") break;
        if (input == "r" || input == "rename")  { RunRename(dmClient);   continue; }
        if (input == "i" || input == "info")    { RunDeviceInfo(dmClient); continue; }
        if (input == "p" || input == "pairing") { RunPairing(dmClient);  continue; }
        RunTest(agent, input);
    }

    std::cout << "\n=== 테스트 종료 ===\n";

    dmClient.Disconnect();
    return 0;
}
