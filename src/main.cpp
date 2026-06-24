#include <iostream>
#include <memory>
#include "jivi_core/common/util/log.h"
#include "JiviAgentService.h"
#include "agent/Orchestrator.h"

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    LOG("Starting JiviAgent...");

    try {
        auto service = std::make_unique<jivi::agent::JiviAgentService>();

        if (!service->isInferenceReady()) {
            std::cerr << "[agent] Inference not available — start llama-server and restart jivi-agent.\n";
            return 1;
        }

        jivi::agent::Orchestrator orchestrator(
            service->inference(), service->deviceManager(), service->publicTools());
        orchestrator.RunRepl();
    } catch (const std::exception& e) {
        ERROR("JiviAgent failed: %s", e.what());
        return 1;
    }

    LOG("JiviAgent shutdown complete");
    return 0;
}
