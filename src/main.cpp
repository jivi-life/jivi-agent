#include <iostream>
#include <memory>
#include "jivi_core/common/util/log.h"
#include "JiviAgentService.h"
#include "AgentLoop.h"

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    LOG("Starting JiviAgent...");

    try {
        auto service = std::make_unique<jivi::agent::JiviAgentService>();

        for (const auto& t : service->tools())
            LOG("  tool: %s", t.at("function").at("name").get<std::string>().c_str());

        jivi::agent::RunAgentLoop(*service);
    } catch (const std::exception& e) {
        ERROR("JiviAgent failed: %s", e.what());
        return 1;
    }

    LOG("JiviAgent shutdown complete");
    return 0;
}
