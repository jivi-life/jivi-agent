# jivi-agent 멀티에이전트 아키텍처

브랜치: `feature/multi-agent-architecture`  
최종 업데이트: 2026-05-30

---

## 1. 개요

음성 명령을 LLM 기반 도메인 에이전트로 처리하는 멀티에이전트 구조.  
MainAgent가 발화를 도메인 분류한 뒤 전문 sub-agent에게 위임하고, 각 sub-agent가 자신의 툴로 ReAct 루프를 실행한다.

---

## 2. 구조도

```
JiviAgentService
  ├── VoiceInputServiceClient     ← D-Bus: STT 시그널 수신
  ├── DeviceManagerClient         ← D-Bus: 기기 제어
  ├── AutomationServiceClient     ← D-Bus: 자동화 관리
  ├── LLMClient                   ← HTTP: Jetson LLM 추론
  └── MainAgent                   ← 도메인 라우팅
        ├── DeviceAgent           ← 기기 명령 처리
        │     ├── DeviceQueryTool
        │     ├── DeviceControlTool
        │     ├── DeviceRenameTool
        │     ├── DeviceDeleteTool
        │     └── DevicePairingTool
        ├── AutomationAgent       ← 자동화 명령 처리
        │     ├── AutomationListTool
        │     ├── AutomationUpsertTool
        │     └── AutomationDeleteTool
        └── UIAgent               ← GUI 명령 처리
              └── GuiCreateTool
```

---

## 3. 처리 흐름

```
[음성 버튼] → VoiceInputService → STT → TranscriptionResult 시그널
                                              │
                                    JiviAgentService (D-Bus 콜백, T3 스레드)
                                              │
                              std::thread::detach()  ← D-Bus 이벤트 루프 차단 방지
                                              │
                                    MainAgent::ProcessSTT(text)
                                              │
                                    Route(text)  ← 키워드 기반 sub-agent 선택
                                              │
                            ┌────────────────┼────────────────┐
                       DeviceAgent       AutomationAgent     UIAgent
                        (기본값)         자동화|규칙|루틴    화면|UI|보여줘
                            │
                       ReAct 루프 (MAX_ROUNDS=6)
                            │
                      LLMClient::Chat(messages, toolDefs)
                            ├── ToolCalls → ITool::Execute() → 결과 추가 → 반복
                            └── Text      → 최종 응답 (TTS용 텍스트)
```

---

## 4. 주요 설계 결정

### 4.1 D-Bus 데드락 방지
STT 콜백은 D-Bus 이벤트 루프 스레드(T3)에서 호출된다.  
이 스레드를 블로킹하면 DeviceQueryTool의 D-Bus 응답을 받을 수 없어 데드락이 발생한다.  
→ `std::thread([...]).detach()`로 ProcessSTT를 별도 스레드에서 실행한다.

### 4.2 AgentDependencies 값 복사 (중요)
`_deps`는 모든 agent/tool에서 **값(value)** 으로 저장해야 한다.  
`const AgentDependencies&`(레퍼런스)로 선언하면 JiviAgentService 생성자의  
지역변수 `deps`가 스택에서 사라진 후 dangling reference가 되어 메모리 오염이 발생한다.

### 4.3 LLMClient — cpp-httplib 직접 사용
`jivi::http::HttpClient`는 `{ "result_code", "data" }` Jivi 내부 응답 포맷 전용이므로  
OpenAI Chat Completions API와 호환되지 않는다. `cpp-httplib`를 직접 사용한다.

### 4.4 max_tokens — reasoning 모델 대응
`Gemma4-E2B`는 reasoning 모델로, 응답 생성 전 내부 추론을 `reasoning_content`에 먼저 기록한다.  
`max_tokens`가 작으면 (`finish_reason=length`) 추론 도중 잘려 tool_call이 생성되지 않는다.  
`max_tokens = 8192`로 설정해야 한다. (기본값 256은 reasoning 모델에 부족)

### 4.5 assistant 메시지의 tool_calls 직렬화
tool call 응답 후 `messages`에 assistant 메시지를 추가할 때 반드시 `tool_calls` 배열을 포함해야 한다.

```json
// 잘못된 예 — tool_calls 누락
{"role": "assistant", "content": ""}

// 올바른 예
{"role": "assistant", "content": null, "tool_calls": [{"id": "...", "type": "function", "function": {...}}]}
```

누락 시 LLM이 이전 컨텍스트를 인식하지 못해 같은 tool을 반복 호출하는 무한 루프가 발생한다.

### 4.6 툴 분리 이유 (9개 → 3개 도메인)
2B 소형 모델에게 9개 툴을 동시에 주면 선택 정확도가 떨어진다.  
도메인별 sub-agent가 관련 툴 3~5개만 제공하므로 응답 품질이 높아진다.

---

## 5. 인터페이스 정의

```cpp
// ITool.h
class ITool {
    virtual std::string    Name()            const = 0;
    virtual std::string    Description()     const = 0;
    virtual nlohmann::json ParameterSchema() const = 0;  // OpenAI function schema
    virtual std::string    Execute(const nlohmann::json& args) = 0;
};

// ISubAgent.h
class ISubAgent {
    virtual bool        CanHandle(const std::string& text) const = 0;
    virtual std::string Run(const std::string& text)             = 0;
    virtual std::string Name()                                   const = 0;
};

// AgentDependencies.h — 값으로 복사해야 함 (레퍼런스 금지)
struct AgentDependencies {
    dm_client::DeviceManagerClient*      dmClient  = nullptr;
    as_client::AutomationServiceClient*  asClient  = nullptr;
    LLMClient*                           llmClient = nullptr;
};
```

---

## 6. LLMClient 설정

```cpp
struct LLMConfig {
    std::string baseUrl              = "http://jivi-life.com:8094";
    std::string apiKey               = "jivi-infer";
    std::string model                = "Gemma4-E2B";
    int         connectionTimeoutMs  = 5000;
    int         readTimeoutMs        = 90000;  // 온디바이스 LLM 추론 대기
};

// Chat() 기본값
int maxTokens = 8192;  // reasoning 모델은 내부 추론에 토큰을 먼저 소비하므로 충분히 크게 설정
```

---

## 7. ReAct 루프 패턴

```
messages = [system_prompt, user_message]

loop (최대 MAX_ROUNDS=6회):
    response = llmClient->Chat(messages, toolDefs)

    if response.type == ToolCalls:
        for each toolCall:
            result = tool->Execute(args)
            messages += {role="tool", content=result, toolCallId=id}
        continue

    if response.type == Text:
        return response.text   ← TTS로 전달
```

---

## 8. 툴 목록

### DeviceAgent

| 툴 | 함수명 | 설명 |
|----|--------|------|
| `DeviceQueryTool` | `query_devices` | 위치·이름으로 기기 목록 조회 |
| `DeviceControlTool` | `control_device` | 기기 상태 설정 (D-Bus SetState) |
| `DeviceRenameTool` | `rename_device` | 기기 이름 변경 |
| `DeviceDeleteTool` | `delete_device` | 기기 삭제 |
| `DevicePairingTool` | `pair_device` | Zigbee/Matter 페어링 시작·중지 |

### AutomationAgent

| 툴 | 함수명 | 설명 |
|----|--------|------|
| `AutomationListTool` | `list_automations` | 자동화 규칙 목록 조회 |
| `AutomationUpsertTool` | `upsert_automation` | 자동화 생성/수정 |
| `AutomationDeleteTool` | `delete_automation` | 자동화 삭제 |

### UIAgent

| 툴 | 함수명 | 설명 |
|----|--------|------|
| `GuiCreateTool` | `create_gui` | GUI 화면 생성 |

---

## 9. 파일 구조

```
src/
  main.cpp
  JiviAgentService.h/cpp        STT 수신 → detach 스레드 → MainAgent 연결
  JiviAgent.h/cpp               (구 구현, 제거 예정)
  agent/
    ITool.h
    ISubAgent.h
    AgentDependencies.h
    MainAgent.h/cpp             키워드 기반 라우팅
    llm/
      LLMClient.h/cpp           cpp-httplib 기반 OpenAI 호환 클라이언트
    sub/
      DeviceAgent.h/cpp
      AutomationAgent.h/cpp
      UIAgent.h/cpp
    tools/
      device/                   5개 툴
      automation/               3개 툴
      ui/                       1개 툴
docs/
  agent_architecture_design.md  본 파일
```

---

## 10. 확장 포인트

- **새 툴**: `ITool` 구현 → 해당 sub-agent 생성자에 `_tools.push_back(...)` 추가
- **새 sub-agent**: `ISubAgent` 구현 → `MainAgent` 생성자에 push (CanHandle 항상 true인 것은 마지막)
- **라우팅 고도화**: `MainAgent::Route()`를 LLM 분류 기반으로 교체 가능
- **TTS 연결**: `JiviAgentService`에서 `ProcessSTT()` 반환값을 TTS 서비스로 전달
