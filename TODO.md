# jivi-agent TODO

브랜치: `feature/multi-agent-architecture`  
설계 문서: `docs/agent_architecture_design.md`

---

## 구현 현황

### 인프라
- [x] 헤더 스켈레톤 (`ITool`, `ISubAgent`, `AgentDependencies`, `MainAgent`, 툴 헤더 전체)
- [x] LLM 서버 연결 검증 (`test/test_llm.py`, `test/test_llm.cpp`)

### 구현
- [x] CMakeLists — 타깃 구성, nlohmann/httplib 포함 경로
- [x] `LLMClient.cpp` — OpenAI 호환 Chat + Tool Calling
- [x] `DeviceQueryTool.cpp` — D-Bus GetDevices, 위치·이름 필터
- [x] `DeviceControlTool.cpp` — D-Bus SetState (JSON→StateMap 변환)
- [x] `DeviceAgent.cpp` — ReAct 루프 (MAX_ROUNDS=6)
- [x] `DeviceRenameTool.cpp`
- [x] `DeviceDeleteTool.cpp`
- [x] `DevicePairingTool.cpp`
- [x] `AutomationAgent.cpp` + 툴 3개
- [x] `UIAgent.cpp` + `GuiCreateTool.cpp`
- [x] `MainAgent.cpp` — 키워드 기반 라우팅
- [x] `JiviAgentService` 교체 — STT → detach 스레드 → MainAgent
- [x] **빌드 성공**
- [x] **D-Bus 데드락 수정** — STT 콜백 스레드 블로킹 방지 (`std::thread::detach`)
- [x] **Dangling reference 수정** — `_deps` 전체를 레퍼런스→값으로 변경 (agent + tool 헤더 11개)
- [x] **max_tokens 수정** — 256 → 8192 (reasoning 모델이 내부 추론에 토큰을 먼저 소비하므로 `finish_reason=length`로 잘렸음)
- [x] **tool_calls 메시지 포맷 수정** — assistant 메시지에 tool_calls 필드 누락으로 LLM이 이전 컨텍스트를 인식 못하고 무한 루프
- [x] **end-to-end 동작 확인** — STT → LLM → query_devices → control_device → TTS 응답 텍스트 생성 완료

### 남은 작업
- [ ] 기기 이름 설정 — device-manager에서 hex ID 대신 사람이 읽을 수 있는 이름 등록 (`rename_device` 툴 활용)
- [ ] `AutomationUpsertTool` 구현 (Rule 구조체 직렬화)
- [ ] `GuiCreateTool` 구현
- [ ] TTS 서비스 연결 (`JiviAgentService`에서 ProcessSTT 반환값 전달)
- [ ] 기존 `JiviAgent.h/cpp` 제거

---

## 주요 구현 메모

### LLMClient
- `httplib::Client("jivi-life.com", 8094)` — HTTP, SSL 불필요
- `POST /v1/chat/completions` with `tools` array
- `finish_reason == "tool_calls"` → `message.tool_calls` 파싱
- connection timeout 5초 / read timeout 90초 (온디바이스 LLM은 응답이 느릴 수 있음)
- `max_tokens = 8192` 필수 — reasoning 모델(`Gemma4-E2B`)은 내부 추론을 `reasoning_content`에 먼저 쓰고 그 후 응답/tool_call을 생성. 토큰이 부족하면 `finish_reason=length`로 잘려서 tool_call이 생성되지 않는다.
- assistant 메시지의 tool_calls 직렬화 필수 — tool call 응답 후 `messages`에 assistant 메시지를 추가할 때 `tool_calls` 배열을 포함해야 LLM이 이전 컨텍스트를 올바르게 인식. 누락 시 Round 2에서 같은 tool을 반복 호출하는 무한 루프 발생.

### DeviceQueryTool
- `dmClient->GetDevices()` → `map<id, shared_ptr<DeviceClient>>`
- 위치 필터: `dmClient->GetLocationList()` → "거실" → locationId 매핑
- LLM 반환 JSON: device_id, name, location, online, endpoints (id + writable properties)

### DeviceControlTool
- `GetDevice(id)->GetEndpoint(epId)->SetState(stateMap)`
- JSON state → `StateMap` 변환: bool/int/double/string 타입 분기

### AgentDependencies — 값 복사 필수
`_deps`를 레퍼런스(`const AgentDependencies&`)로 선언하면 JiviAgentService 생성자의  
지역변수 `deps`가 스택에서 사라진 후 dangling reference로 메모리 오염이 발생한다.  
모든 agent/tool 헤더에서 `AgentDependencies _deps;` (값)으로 선언해야 한다.

### D-Bus 데드락 방지
STT 콜백(D-Bus 이벤트 루프 스레드)에서 직접 LLM을 호출하면,  
DeviceQueryTool이 D-Bus 응답을 기다릴 때 이벤트 루프가 막혀 데드락이 발생한다.  
`std::thread([this, text]() { _mainAgent->ProcessSTT(text); }).detach()`로 해결.
