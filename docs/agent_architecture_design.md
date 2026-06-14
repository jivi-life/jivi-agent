# jivi-agent 아키텍처

브랜치: `feature/multi-agent-architecture` (2-http-rest-api 머지 후)
최종 업데이트: 2026-06-14

---

## 1. 개요

음성/텍스트 명령을 **단일 tool-calling 루프(AgentLoop)**로 처리하는 에이전트.
툴 정의·실행은 jivi-agent가 직접 구현하지 않고, **jivi-core 클라이언트가 HTTP로 제공**한다
(`IToolHandler::GetToolList()` / `CallTool()`). jivi-agent는 모든 서비스의 툴을 병합해 LLM에 넘기고,
모델이 요청한 tool_call을 해당 서비스로 디스패치하는 오케스트레이터 역할만 한다.

> 과거의 손으로 짠 멀티에이전트(MainAgent + sub-agent + ITool 클래스 + LLMClient)는 폐기됨.
> 새 jivi-core(HTTP REST / IToolHandler)와 호환되는 2-http-rest-api 구현을 채택했다. (git `3a099ad`에 구 설계 보존)
>
> **§1~§8은 현재 구현된 단일 루프, §10은 목표 아키텍처(오케스트레이터-서브)** — 트랙 0 라우팅 검증(94~95.5%) 후 전환 결정.

---

## 2. 구조도

```
[stdin/STT 텍스트]
       │
JiviAgentService                         ← 클라이언트 소유 + 툴 라우터
  ├── DeviceManagerClient      (HTTP localhost:8095)  ─┐ IToolHandler
  ├── AutomationServiceClient  (HTTP localhost:8096)  ─┘ (GetToolList/CallTool)
  ├── InferenceServiceClient   (HTTP, 기본 8094 → 원격 Jetson jivi-life.com:8094)
  ├── tools()      : 두 클라이언트의 GetToolList()를 병합한 JSON 배열 (현재 17개)
  └── callTool()   : tool 이름 → 담당 클라이언트로 CallTool 디스패치
       │
   AgentLoop (RunAgentLoop)               ← stdin REPL, tool-calling 루프
       │
   InferenceServiceClient::Infer(messages, tools)   → /v1/chat/completions
       ├── tool_calls 있음 → service.callTool() 실행 → tool 메시지로 피드백 → 반복
       └── tool_calls 없음 → 최종 텍스트 응답 출력
```

---

## 3. 처리 흐름 (AgentLoop)

```
messages = [system_prompt, user_input]

loop (최대 kMaxToolIterations = 8회):
    result = inference->Infer({messages, tools})

    if result.tool_calls 비어있음:
        print(result.content)            ← 최종 응답
        break

    messages += assistant(content, tool_calls)     ← 모델 의도 누적
    for each tool_call:
        content = service.callTool(name, args)      ← 실패 시 {"error": ...}
        messages += tool(tool_call_id, content)      ← 결과 피드백
```

- 입력은 stdin REPL (`> ` 프롬프트). `quit`/`exit`/EOF로 종료.
- `service.inference()`가 null이면(추론 서버 연결 실패) 루프를 건너뛴다.

---

## 4. 주요 설계 결정

### 4.1 툴 소유권은 jivi-core(서비스)에 있다
`DeviceManagerClient`/`AutomationServiceClient`가 `jivi::service::IToolHandler`를 구현하여
`GetToolList()`(OpenAI 호환 tool 스펙)와 `CallTool(name, args)`를 HTTP로 제공한다.
jivi-agent는 툴 스펙·실행 로직을 갖지 않으므로, 서비스에 툴이 추가되면 jivi-agent 수정 없이 노출된다.

### 4.2 HTTP REST 전환
서비스 간 통신이 D-Bus → HTTP REST로 이동. 클라이언트는 host/port로 연결한다
(device-manager 8095, automation-service 8096, inference 8094).

### 4.3 추론은 원격 Jetson REST
이 디바이스(Raspberry Pi)는 추론을 로컬에서 돌리지 않는다.
`InferenceServiceClient`가 `/v1/chat/completions`를 호출하며, `INFERENCE_SERVICE_HOST=jivi-life.com`로
원격 Jetson llama-server에 붙는다. `api_key` 기본값 `jivi-infer`, `default_model` `gemma-4-E2B-it-Q4_K_M.gguf`
— 모두 Jetson 서빙 설정과 일치하므로 별도 지정 불필요.

### 4.4 설정은 환경변수 (ServiceConfig)
`ServiceConfig::FromEnvironment()`가 `DEVICE_MANAGER_HOST/PORT`, `AUTOMATION_SERVICE_HOST/PORT`,
`INFERENCE_SERVICE_HOST/PORT`를 읽는다. 미설정 시 localhost + 기본 포트.

### 4.5 assistant 메시지의 tool_calls 누적
tool_call 응답 후 `messages`에 assistant 메시지를 추가할 때 `tool_calls` 배열을 포함한다.
누락 시 모델이 직전 호출 의도를 잃고 같은 tool을 반복 호출할 수 있다.

---

## 5. 핵심 인터페이스

```cpp
// jivi_core/common/service/IToolHandler.h — 서비스 클라이언트가 구현
class IToolHandler {
    virtual nlohmann::json GetToolList() = 0;                                   // OpenAI tool 스펙 배열
    virtual nlohmann::json CallTool(const std::string& name,
                                    const nlohmann::json& args) = 0;            // 실행 결과 JSON, 실패 시 throw
};

// src/ServiceConfig.h
struct ServiceConfig {
    std::string deviceManagerHost = "localhost"; int deviceManagerPort = 8095;
    std::string automationHost    = "localhost"; int automationPort    = 8096;
    std::string inferenceHost     = "localhost"; int inferencePort      = 8094;
    static ServiceConfig FromEnvironment();   // 위 env 키들을 읽음
};

// src/JiviAgentService.h
const nlohmann::json& tools() const;                                  // 병합된 tool 스펙
nlohmann::json        callTool(const std::string& name, const nlohmann::json& args);
inference_client::InferenceServiceClient* inference();                // 미연결 시 nullptr
```

---

## 6. 툴 목록 (현재 17개)

서비스가 `GetToolList()`로 제공 — jivi-agent는 정의를 갖지 않는다.

### DeviceManagerClient (12)
`list_devices` · `get_device` · `set_endpoint_state` · `set_device_name` · `remove_device` ·
`start_pairing` · `stop_pairing` · `list_locations` · `create_location` · `update_location` ·
`delete_location` · `set_device_location`

### AutomationServiceClient (5)
`list_rules` · `get_rule` · `create_rule` · `update_rule` · `delete_rule`

---

## 7. 파일 구조

```
src/
  main.cpp                  서비스 생성 → 툴 로깅 → RunAgentLoop
  JiviAgentService.h/cpp    클라이언트 소유, 콜백 등록, 툴 라우터(buildToolRouter), callTool
  AgentLoop.h/cpp           stdin REPL tool-calling 루프 (kMaxToolIterations=8)
  ServiceConfig.h           env 기반 host/port 설정
docs/
  agent_architecture_design.md   본 파일
```

---

## 8. 빌드 / 실행

```bash
./scripts/build.sh        # jivi-core 선행 빌드+설치(/opt/jivi) 필요
# device-manager(8095), automation-service(8096)가 새 HTTP 바이너리로 떠 있어야 함:
#   systemctl --user restart devicemanager.service automationservice.service

INFERENCE_SERVICE_HOST=jivi-life.com LD_LIBRARY_PATH=/opt/jivi/lib ./build/bin/jivi-agent
# > 프롬프트에 발화 입력, quit으로 종료
```

---

## 9. 미해결 / 확장 포인트

- **단일 루프 vs 라우팅 (트랙 0)**: 현재 17개 툴을 한 번의 LLM 호출에 전부 넘긴다.
  대안인 오케스트레이터-서브 구조의 전제(발화 → 하위 에이전트 분류) 정확도를 `test/`에서 측정함:
  gemma-4-E2B, 200케이스 × system prompt 3변형 → zero_shot 94.0% / with_examples 95.0% / with_boundaries 95.5%
  (결과 정본 `test/routing_report.html`). → 정확도 충분으로 판단, **오케스트레이터-서브로 진행 결정**
  (`with_examples` 잠정 채택). 목표 설계는 §10 참조.
- **system prompt**: `AgentLoop.cpp`의 `kSystemPrompt` 1개 고정. 검증 결과에 따라 다양화.
- **입력 경로**: 현재 stdin. 음성(STT) 연동 시 VoiceInputService → 텍스트를 AgentLoop에 주입하는 어댑터 필요.
- **TTS**: 최종 텍스트 응답을 음성 출력으로 전달하는 연결 미구현.

---

## 10. 목표 아키텍처 — 오케스트레이터-서브 (트랙 0 결정)

트랙 0 라우팅 검증(200케이스 × 3변형, 94~95.5%, `test/routing_report.html`)에서 소형 모델이 발화를
도메인으로 분류하는 정확도가 충분함을 확인했다. 17개 툴을 한 번에 넘기는 단일 루프(§1~§8) 대신
**① 분류 → ② 도메인 서브에이전트 위임** 2단계로 전환한다. 서브에이전트는 자기 도메인 툴만 보므로
툴 노출이 작아져 소형 모델의 툴 선택이 쉬워진다.

### 10.1 2단계 흐름

```
[user 발화]
   │
① Orchestrator (분류, 툴 없음)
   InferenceServiceClient::Infer(system=routing_prompt, user=발화)   ← LLM 1콜, temperature=0
   → {label, reason}                                                  라벨 ∈ 5종
   │
② label → 디스패치
   ├ DEVICE_INFO / DEVICE_CONTROL → Device 서브에이전트 (해당 툴 서브셋)
   ├ AUTOMATION                   → Automation 서브에이전트 (5툴)
   ├ PUBLIC                       → (미구현) 외부데이터 서브에이전트 / 현재는 미지원 안내
   └ DIRECT_ANSWER               → 오케스트레이터 직접 응답 (서브에이전트·툴 없음)
   │
③ 서브에이전트 = 스코프된 AgentLoop
   도메인 system prompt + 도메인 툴 서브셋으로 §3의 tool-calling 루프 수행 → 최종 응답
```

- 라우팅 프롬프트: `test/prompts.py`의 **with_examples** 변형(잠정 채택). 출력 `{label, reason}` 고정.
- 분류는 툴 미전달·`temperature=0`. 서브에이전트 루프는 §3과 동일(`kMaxToolIterations`).

### 10.2 라벨 → 서브에이전트 → 툴 매핑

| 라벨 | 서브에이전트 | 툴 서브셋 |
|------|------------|----------|
| `DEVICE_INFO` | Device(조회) | `list_devices` · `get_device` · `list_locations` |
| `DEVICE_CONTROL` | Device(제어·관리) | `set_endpoint_state` · `set_device_name` · `remove_device` · `start_pairing` · `stop_pairing` · `create_location` · `update_location` · `delete_location` · `set_device_location` |
| `AUTOMATION` | Automation | `list_rules` · `get_rule` · `create_rule` · `update_rule` · `delete_rule` |
| `PUBLIC` | (미구현) | 외부데이터(날씨·공휴일) 툴 — 미존재, 추후 서비스 추가 시 |
| `DIRECT_ANSWER` | 없음(orchestrator) | 없음 |

### 10.3 설계 결정

- **서브에이전트는 스코프된 AgentLoop 재사용**: 현재 `AgentLoop`는 전체 `tools()`+고정 `kSystemPrompt`로
  돈다. 이를 (툴셋, system prompt)를 인자로 받게 일반화해 도메인별로 인스턴스화한다. `callTool` 디스패치는 그대로.
- **JiviAgentService에 도메인별 툴 서브셋 제공**: 전체 병합 `tools()`에 더해 라벨→툴서브셋 매핑이 필요
  (툴 이름 기준 분류).
- **Device 조회/제어 분리 방식 (재고 여지)**: 둘 다 device-manager 소속이라 한 Device 서브에이전트로 합칠 수도
  있다. 초기엔 읽기/쓰기 툴 서브셋만 라벨로 가르고 루프 구현은 공유하는 절충을 제안 — read-only 보장이 쉽고
  툴 수가 더 준다. 조회→제어로 이어지는 혼합 발화는 단점.
- **라우팅 폴백**: parse 실패/무효 라벨 시 파괴적 동작이 없는 `DIRECT_ANSWER`로 폴백(또는 "다시 말해 달라").
  `test/run_routing_eval.py`의 본문 substring 폴백 로직 참고.
- **PUBLIC 보류**: 외부데이터 툴이 없어 서브에이전트 미구현. 당장은 미지원 안내로 처리, 서비스 추가 시 매핑만 연결.

### 10.4 범위 밖 (현 단계)

- 멀티턴·문맥 유지(분류는 단일 발화 가정), 교차도메인 복합 발화(단일 라벨 가정), STT/TTS 연동(트랙 B).
