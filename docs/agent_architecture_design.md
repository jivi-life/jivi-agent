# jivi-agent 아키텍처

브랜치: `feature/multi-agent-architecture`
최종 업데이트: 2026-06-24

---

## 1. 개요

음성/텍스트 명령을 **오케스트레이터-서브에이전트** 구조로 처리하는 에이전트.

오케스트레이터가 발화를 LLM으로 분류(라벨링)한 뒤, 라벨에 맞는 **도메인 서브에이전트**에 위임한다.
각 서브에이전트는 자기 도메인 툴만 들고 tool-calling 루프를 돌므로, 소형 모델이 보는 툴 수가
작아져 툴 선택이 쉬워진다. 라우팅 검증(gemma-4-E2B, 200케이스, 94~95.5%)에서 소형 모델의
분류 정확도가 충분함을 확인한 뒤 이 구조로 전환했다.

툴 정의·실행 규칙은 `jivi::service::IToolHandler`(`GetToolList()` / `CallTool()`)를 따른다.
기기 툴은 jivi-core 클라이언트가 HTTP로 제공하고, 외부정보(날씨·공휴일) 툴은 jivi-agent가
직접 REST를 래핑해 제공한다.

> 과거의 손으로 짠 멀티에이전트(MainAgent + sub-agent + ITool + LLMClient)와 그 후속인
> 단일 17툴 AgentLoop는 모두 폐기됨. 본 문서는 현재 구현(오케스트레이터-서브)을 기술한다.

---

## 2. 구조도

```
[stdin/STT 텍스트]
       │
JiviAgentService                         ← 클라이언트/툴 provider 소유
  ├── DeviceManagerClient      (HTTP localhost:8095, IToolHandler)
  ├── AutomationServiceClient  (HTTP localhost:8096)        ※ 콜백 로깅용, 서브에이전트 미연결
  ├── InferenceServiceClient   (HTTP, 기본 8094 → 원격 Jetson jivi-life.com:8094)
  └── PublicTools              (외부 REST 래핑, IToolHandler)
       │
   Orchestrator (RunRepl)                ← stdin REPL 진입점
       │
   ① IntentClassifier::Classify(text)    ← LLM 1콜, 툴 없음, temperature=0, thinking off
       → 라벨 ∈ {DEVICE_CONTROL, PUBLIC, DIRECT_ANSWER}
       │
   ② 라벨 → 디스패치
       ├ DEVICE_CONTROL → DeviceControlAgent  (device 툴 서브셋)
       ├ PUBLIC         → PublicAgent          (날씨·공휴일 툴)
       └ DIRECT_ANSWER  → Orchestrator 직접 응답 (서브에이전트·툴 없음)
       │
   ③ 서브에이전트 = 스코프된 ToolLoop
       도메인 system prompt + 도메인 툴 서브셋으로 tool-calling 루프 → 최종 응답
```

---

## 3. 처리 흐름

### 3.1 분류 (IntentClassifier)

```
result = inference->Infer({system=routing_prompt, user=발화})   ← 툴 미전달, temperature=0
label  = parse(result.content).label                            ← {"label","reason"} JSON
```

- 라우팅 프롬프트는 `test/prompts.py`의 with_examples 변형을 현재 범위(3 라벨)로 축약 포팅.
- 결정성을 위해 `temperature=0`, `seed=0`. 분류는 추론 불필요 → thinking off(빠름).
- 파싱 실패/무효 라벨 → 파괴적 동작이 없는 `DIRECT_ANSWER`로 폴백.

### 3.2 서브에이전트 루프 (ToolLoop)

```
messages = [domain_system_prompt, user_input]

loop (최대 kMaxToolIterations = 8회):
    result = inference->Infer({messages, domain_tools})    ← thinking on (도구 호출 위해)

    if result.tool_calls 비어있음:
        return result.content                ← 최종 응답
    messages += assistant(content, tool_calls)   ← 모델 의도 누적
    for each tool_call:
        content = dispatch(name, args)            ← 실패 시 {"error": ...}
        messages += tool(tool_call_id, content)   ← 결과 피드백
```

- `RunToolLoop(ToolLoopDeps, userText)`로 모든 서브에이전트가 공유. `ToolLoopDeps`는
  (inference, systemPrompt, tools, dispatch)를 받는다.
- 입력은 stdin REPL (`> ` 프롬프트). `quit`/`exit`/EOF로 종료.

---

## 4. 주요 설계 결정

### 4.1 오케스트레이터 = 분류 후 위임
한 번의 LLM 분류 호출로 라벨을 정하고, 해당 서브에이전트의 스코프된 루프로 넘긴다. 17툴을
한꺼번에 넘기지 않으므로 소형 모델의 툴 선택 부담이 작다. 분류 자체는 툴 없는 순수 텍스트 1콜.

### 4.2 tool_list는 서브에이전트가 선별한다
서브에이전트는 전체 병합 목록이 아니라 **자신이 쓸 툴만** LLM에 노출한다.
`DeviceControlAgent`는 `DeviceManagerClient::GetToolList()`에서 화이트리스트
(`list_devices`·`get_device`·`set_device_state`)만 필터한다. `PublicAgent`는 `PublicTools`가
주는 툴(`get_weather`·`get_holiday`)을 그대로 쓴다.

### 4.3 툴 호출 규칙은 IToolHandler
provider는 `GetToolList()`(OpenAI 호환 스펙 배열)와 `CallTool(name, args)`
(`core::Result<json>`, 실패 시 `core::Err(code, message)` — 예외 미사용, message가 LLM에
그대로 전달)를 구현한다. 디스패치는 서브에이전트가 람다로 provider에 위임한다.

### 4.4 외부정보는 REST를 로컬 툴로 래핑 (MCP 아님)
`PublicTools`가 `IToolHandler`를 구현해 외부 공개 API를 툴로 노출한다.
날씨 `wttr.in/{city}?format=j1&lang=ko`(영문 도시명), 공휴일
`date.nager.at/api/v3/PublicHolidays/{year}/KR`. 둘 다 키 불필요, HTTPS(cpp-httplib).
호스트는 생성자 인자로 교체 가능.

### 4.5 추론은 원격 Jetson REST
이 디바이스(Raspberry Pi)는 추론을 로컬에서 돌리지 않는다. `InferenceServiceClient`가
`/v1/chat/completions`를 호출하며 `INFERENCE_SERVICE_HOST=jivi-life.com`로 원격 Jetson
llama-server에 붙는다. `api_key` 기본 `jivi-infer`, `default_model` `gemma-4-E2B-it-Q4_K_M.gguf`.

### 4.6 설정은 환경변수 (ServiceConfig)
`ServiceConfig::FromEnvironment()`가 `DEVICE_MANAGER_HOST/PORT`, `AUTOMATION_SERVICE_HOST/PORT`,
`INFERENCE_SERVICE_HOST/PORT`를 읽는다. 미설정 시 localhost + 기본 포트.

---

## 5. 핵심 인터페이스

```cpp
// jivi_core/common/service/IToolHandler.h — 툴 provider가 구현
class IToolHandler {
    virtual nlohmann::json               GetToolList() = 0;                 // OpenAI tool 스펙 배열
    virtual core::Result<nlohmann::json> CallTool(const std::string& name,
                                                  const nlohmann::json& args) = 0;  // 실패 시 Err
};

// src/agent/ISubAgent.h — 도메인 서브에이전트
class ISubAgent {
    virtual std::string Label() const = 0;                       // 라우팅 라벨과 매칭
    virtual std::string Handle(const std::string& userText) = 0; // 스코프 루프 → 최종 응답
};

// src/agent/ToolLoop.h — 공유 tool-calling 루프
struct ToolLoopDeps {
    inference_client::InferenceServiceClient* inference;
    std::string    systemPrompt;
    nlohmann::json tools;       // 이 에이전트의 서브셋
    ToolDispatch   dispatch;    // (name,args)->json, 실패 시 throw → 루프가 {"error":...}로 감쌈
};
std::string RunToolLoop(const ToolLoopDeps&, const std::string& userText);

// src/JiviAgentService.h — provider 접근자
inference_client::InferenceServiceClient* inference();   // 미연결 시 nullptr
dm_client::DeviceManagerClient*           deviceManager();
PublicTools*                              publicTools();
```

---

## 6. 라벨 → 서브에이전트 → 툴 매핑 (현재)

| 라벨 | 서브에이전트 | 툴 서브셋 | provider |
|------|------------|----------|----------|
| `DEVICE_CONTROL` | `DeviceControlAgent` | `list_devices` · `get_device` · `set_device_state` | DeviceManagerClient |
| `PUBLIC` | `PublicAgent` | `get_weather` · `get_holiday` | PublicTools |
| `DIRECT_ANSWER` | 없음(orchestrator 직접) | 없음 | — |

- 기기 상태 조회(예: "플러그 켜져 있어?")는 `DeviceControlAgent`가 `list_devices`/`get_device`로
  함께 처리한다(별도 조회 에이전트 미분리).
- DeviceManagerClient는 이외에도 이름변경·위치·페어링·룰 등 더 많은 툴을 제공하지만, 현재
  서브에이전트는 위 서브셋만 노출한다(확장 포인트 §9).

---

## 7. 파일 구조

```
src/
  main.cpp                       서비스 생성 → Orchestrator 기동
  JiviAgentService.h/cpp         클라이언트·PublicTools 소유, 콜백 등록, provider 접근자
  ServiceConfig.h                env 기반 host/port 설정
  agent/
    Orchestrator.h/cpp           REPL 진입점, 분류 → 위임
    IntentClassifier.h/cpp       LLM 라벨 라우터 (temp=0, 툴 없음)
    ISubAgent.h                  서브에이전트 인터페이스
    ToolLoop.h/cpp               공유 tool-calling 루프 (kMaxToolIterations=8, thinking on)
    sub/
      DeviceControlAgent.h/cpp   device 툴 서브셋 + 제어 프롬프트
      PublicAgent.h/cpp          날씨·공휴일, PublicTools 사용
    public/
      PublicTools.h/cpp          IToolHandler — get_weather/get_holiday (cpp-httplib HTTPS)
docs/
  agent_architecture_design.md   본 파일
```

---

## 8. 빌드 / 실행

```bash
./scripts/build.sh        # jivi-core 선행 빌드+설치(/opt/jivi) 필요
# device-manager(8095), automation-service(8096)가 HTTP 바이너리로 떠 있어야 함:
#   systemctl --user restart devicemanager.service automationservice.service

LD_LIBRARY_PATH=/opt/jivi/lib ./scripts/run.sh   # run.sh가 원격 inference(jivi-life.com:8094) 기본 설정
# > 프롬프트에 발화 입력, quit으로 종료
```

- PublicTools가 외부 HTTPS를 호출하므로 jivi-agent 빌드는 OpenSSL과 cpp-httplib의 OpenSSL 지원을
  사용한다(`CMakeLists.txt`).

---

## 9. 확장 포인트 / 범위 밖

- **AUTOMATION 서브에이전트**: 라우팅 라벨/평가셋에는 있으나 현재 서브에이전트 미연결.
  `AutomationServiceClient`(룰 5툴)를 쓰는 `AutomationAgent`를 추가하고 라우팅 라벨에 연결하면 된다.
- **device 조회/제어 분리**: 필요 시 read-only 서브에이전트를 분리해 툴 노출을 더 줄일 수 있다.
- **새 서브에이전트 추가**: `ISubAgent` 구현 → `Orchestrator` 생성자에서 `_agents`에 push →
  `IntentClassifier` 라벨/프롬프트에 라벨 추가.
- **입출력**: 현재 stdin REPL. STT 입력 어댑터, TTS 출력 연동 미구현.
- **멀티턴·교차도메인 복합 발화**: 분류는 단일 발화·단일 라벨 가정.
