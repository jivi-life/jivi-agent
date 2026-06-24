#include "agent/Orchestrator.h"
#include "agent/sub/DeviceControlAgent.h"
#include "agent/sub/PublicAgent.h"
#include "jivi_core/common/util/log.h"

#include <iostream>

namespace jivi::agent {

namespace {

const char* kDirectPrompt =
    "당신은 Jivi, 스마트홈 비서입니다. 사용자에게 한국어로 간단하고 친절하게 답하세요.";

} // namespace

Orchestrator::Orchestrator(inference_client::InferenceServiceClient* inference,
                           dm_client::DeviceManagerClient*           dm,
                           PublicTools*                              publicTools)
    : _inference(inference), _classifier(inference) {
    _agents.push_back(std::make_unique<DeviceControlAgent>(dm, inference));
    _agents.push_back(std::make_unique<PublicAgent>(publicTools, inference));
    LOG("Orchestrator ready: %zu sub-agents", _agents.size());
}

std::string Orchestrator::answerDirect(const std::string& userText) {
    inference_client::InferRequest req;
    req.messages = nlohmann::json::array({
        {{"role", "system"}, {"content", kDirectPrompt}},
        {{"role", "user"}, {"content", userText}},
    });
    return _inference->Infer(req).content;
}

void Orchestrator::RunRepl() {
    std::cout << "[agent] orchestrator ready (" << _agents.size()
              << " sub-agents). Enter text, or quit/exit to stop.\n";

    for (;;) {
        std::cout << "> ";
        std::cout.flush();

        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n[agent] EOF — exiting.\n";
            break;
        }
        if (line == "quit" || line == "exit") {
            std::cout << "[agent] Exiting.\n";
            break;
        }
        if (line.empty())
            continue;

        LOG("[flow] user input: %s", line.c_str());

        try {
            std::string label = _classifier.Classify(line);
            std::cout << "[route] " << label << "\n";

            std::string response;
            ISubAgent* chosen = nullptr;
            for (const auto& agent : _agents) {
                if (agent->Label() == label) {
                    chosen = agent.get();
                    break;
                }
            }

            response = chosen ? chosen->Handle(line) : answerDirect(line);
            std::cout << "\n" << response << "\n\n";
        } catch (const std::exception& e) {
            ERROR("[flow] processing failed: %s", e.what());
            std::cerr << "[agent] processing failed: " << e.what() << "\n";
        }
    }
}

} // namespace jivi::agent
