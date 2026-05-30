#pragma once

namespace jivi::agent {

class JiviAgentService;

/**
 * stdin 기반 tool-calling 에이전트 REPL.
 *
 * 사용자 입력마다 LM에 tool 목록과 함께 질의하고, 모델이 tool_call을 요청하면
 * 해당 tool을 실행한 뒤 결과를 다시 모델에 피드백하는 루프를 돈다.
 */
void RunAgentLoop(JiviAgentService& service);

} // namespace jivi::agent
