#include <memory>
#include <signal.h>
#include <csignal>
#include "shared_core/common/util/log.h"
#include "dbus/NLUAgentService.h"

static std::unique_ptr<com::jivi::NLUAgentService> g_nlu_service;

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    LOG("Starting NLUAgent...");

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigprocmask(SIG_BLOCK, &mask, nullptr);

    try {
        g_nlu_service = std::make_unique<com::jivi::NLUAgentService>();

        LOG("NLUAgent 실행 중... (Ctrl+C로 종료)");

        int sig;
        sigwait(&mask, &sig);
        if (sig == SIGINT) {
            LOG("Ctrl+C 감지됨. 프로그램을 종료합니다...");
        }
    } catch (const std::exception& e) {
        ERROR("NLUAgent 시작 실패: %s", e.what());
        return 1;
    }

    LOG("NLUAgent 종료 중...");
    g_nlu_service.reset();
    LOG("NLUAgent 종료 완료");
    return 0;
}
