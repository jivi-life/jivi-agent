# jivi-agent

음성 명령을 LLM 기반 멀티에이전트로 처리하는 스마트홈 에이전트 서비스.  
STT 텍스트를 수신해 도메인 sub-agent에 위임하고, 각 sub-agent가 ReAct 루프로 기기를 제어·자동화한다.

---

## 아키텍처

```
[음성 버튼]
    │
VoiceInputService ─(D-Bus TranscriptionResult)─▶ JiviAgentService
                                                       │ std::thread::detach
                                                  MainAgent::ProcessSTT(text)
                                                       │ 키워드 라우팅
                              ┌────────────────────────┼────────────────────────┐
                         DeviceAgent              AutomationAgent            UIAgent
                         (기본값)                 자동화|규칙|루틴          화면|UI
                              │
                         ReAct 루프 (LLM ↔ Tool)
                              ├─ query_devices   ─▶ DeviceManagerClient (D-Bus)
                              ├─ control_device  ─▶ DeviceManagerClient (D-Bus)
                              └─ ...
                              │
                         최종 텍스트 응답 (TTS용)
```

---

## 프로젝트 구조

```
jivi-agent/
├── src/
│   ├── main.cpp                   진입점 (SIGINT 대기)
│   ├── JiviAgentService.h/cpp     STT 수신 → detach 스레드 → MainAgent 연결
│   ├── agent/
│   │   ├── ITool.h                툴 인터페이스
│   │   ├── ISubAgent.h            sub-agent 인터페이스
│   │   ├── AgentDependencies.h    공유 의존성 (dmClient, asClient, llmClient)
│   │   ├── MainAgent.h/cpp        키워드 기반 도메인 라우팅
│   │   ├── llm/
│   │   │   └── LLMClient.h/cpp    OpenAI 호환 HTTP 클라이언트 (cpp-httplib)
│   │   ├── sub/
│   │   │   ├── DeviceAgent.h/cpp       기기 제어 ReAct 루프
│   │   │   ├── AutomationAgent.h/cpp   자동화 ReAct 루프
│   │   │   └── UIAgent.h/cpp           UI 명령 ReAct 루프
│   │   └── tools/
│   │       ├── device/            DeviceQueryTool, ControlTool, RenameTool, DeleteTool, PairingTool
│   │       ├── automation/        AutomationListTool, UpsertTool, DeleteTool
│   │       └── ui/                GuiCreateTool
├── docs/
│   └── agent_architecture_design.md
├── test/
│   ├── test_llm.cpp               LLM 서버 연결·tool calling 검증
│   └── test_llm.py                Python LLM 테스트
├── TODO.md
└── scripts/
    ├── build.sh
    └── run.sh
```

---

## 빌드 및 실행

```bash
./scripts/build.sh   # 빌드
./scripts/run.sh     # 실행
```

로그는 stderr로 출력된다. 파일로 저장하려면:

```bash
LD_LIBRARY_PATH=/opt/jivi/lib build/bin/jivi-agent 2>/tmp/jivi-agent.log &
```

---

## 의존성

| 의존성 | 경로 | 용도 |
|--------|------|------|
| `jivi-core` | `/opt/jivi` | D-Bus 클라이언트 SDK (DeviceManager, AutomationService, VoiceInput) |
| `cpp-httplib` | `jivi-core/third_party/` | LLM HTTP 요청 |
| `nlohmann/json` | `jivi-core/third_party/` | JSON 직렬화 |
| `sdbus-c++` | `/opt/jivi` | D-Bus IPC |

---

## LLM 서버

Jetson Orin Nano에서 실행 중인 온디바이스 추론 서버.

| 항목 | 값 |
|------|----|
| URL | `http://jivi-life.com:8094` |
| 모델 | `Gemma4-E2B` |
| API | OpenAI Chat Completions + Tool Calling |
| 인증 | `Authorization: Bearer jivi-infer` |

---

## 주의사항

- `AgentDependencies _deps`는 **값(value)** 으로 선언해야 한다. 레퍼런스로 선언하면 생성자 종료 후 dangling reference가 된다.
- STT 콜백에서 LLM을 직접 호출하면 D-Bus 데드락이 발생한다. `std::thread::detach`로 분리해야 한다.
- reasoning 모델(`Gemma4-E2B`)은 `max_tokens = 8192` 이상 필요. 부족하면 `finish_reason=length`로 tool_call 없이 잘린다.
- tool call 후 assistant 메시지에 `tool_calls` 배열을 반드시 포함해야 한다. 누락 시 LLM이 같은 tool을 반복 호출한다.
- `jivi-core` 변경 시 재빌드 후 `/opt/jivi` 재설치 필요.
- FlatBuffers: apt 버전(1.12) 금지 — 프로젝트 내 2.x 사용.

---

자세한 설계 → [`docs/agent_architecture_design.md`](docs/agent_architecture_design.md)  
작업 현황 → [`TODO.md`](TODO.md)
