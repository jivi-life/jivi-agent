#include <memory>
#include <signal.h>
#include <csignal>
#include "jivi_core/common/util/log.h"
#include "JiviAgentService.h"

static std::unique_ptr<com::jivi::JiviAgentService> g_nlu_service;

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    LOG("Starting JiviAgent...");

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigprocmask(SIG_BLOCK, &mask, nullptr);

    try {
        g_nlu_service = std::make_unique<com::jivi::JiviAgentService>();

        LOG("JiviAgent 실행 중... (Ctrl+C로 종료)");

        int sig;
        sigwait(&mask, &sig);
        if (sig == SIGINT) {
            LOG("Ctrl+C 감지됨. 프로그램을 종료합니다...");
        }
    } catch (const std::exception& e) {
        ERROR("JiviAgent 시작 실패: %s", e.what());
        return 1;
    }

    LOG("JiviAgent 종료 중...");
    g_nlu_service.reset();
    LOG("JiviAgent 종료 완료");
    return 0;
}
