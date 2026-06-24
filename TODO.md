# jivi-agent TODO

브랜치: `feature/multi-agent-architecture`
아키텍처: [`docs/agent_architecture_design.md`](docs/agent_architecture_design.md)
마지막 업데이트: 2026-06-24

> 작업은 **구현 → 검증** 순. 검증 기준(`verify:`)을 통과해야 항목을 닫는다.

---

## 현재 상태

**오케스트레이터-서브에이전트** 구조 구현 완료 (단일 17툴 AgentLoop → 폐기).
오케스트레이터가 발화를 분류(IntentClassifier) 후 도메인 서브에이전트(DeviceControlAgent/PublicAgent)에
위임한다. 각 서브에이전트는 자기 툴 서브셋만 노출하고 공유 ToolLoop로 tool-calling을 돈다.
툴은 `IToolHandler`(`GetToolList()`/`CallTool()`) 규칙을 따르고, 추론은 원격 Jetson REST.
설계: [`docs/agent_architecture_design.md`](docs/agent_architecture_design.md).

### 완료 (2026-06-13)
- [x] 의존성 전체 최신화 — jivi-core 빌드+설치(`/opt/jivi`), device-manager·automation-service 재빌드 + systemd 재시작
- [x] 아키텍처 전환 — 구 멀티에이전트(MainAgent/sub-agent/ITool/LLMClient) 폐기, 2-http-rest-api 구현 머지
- [x] **end-to-end 기능테스트** — 17개 툴 로드 + Jetson REST 추론 + 한국어 응답 (인사말 케이스, tool_calls=0)
- [x] 설계문서 현행화 (`docs/agent_architecture_design.md`)

### 완료 (2026-06-24) — device 구조 평탄화 동기화
브랜치: `feature/device-structure-sync` (main 기준). 협업자의 device-centric 평탄화 스키마 개편에 맞춰 정렬.
- [x] jivi-core `3-device-structure` 빌드+`/opt/jivi` 재설치 (새 `Device.h`: exposes/state/lastSeen/linkQuality를 device 최상위로, Expose에 role/endpoint)
- [x] device-manager `3-device_structure` Release 빌드 (ExposeParser 통합, ZigbeeDevice 평탄화) — systemctl --user 단일 인스턴스로 정리
- [x] jivi-agent 호출부 수정 (`src/JiviAgentService.cpp`): `SetOnStateChanged` 콜백 endpointId 제거 / `callTool`을 `CallTool`의 `core::Result<json>`에 맞춰 리치 에러 전달
- [x] `scripts/run.sh`에 원격 inference 기본값(`INFERENCE_SERVICE_HOST=jivi-life.com:8094`) 추가
- [x] end-to-end 실증 — list_devices(읽기, 새 평탄화 스키마) · set_device_state(쓰기, 와이어에서 `zigbee2mqtt/<id>/set` 캡처) · 에러경로(`CONNECTION_FAILED`가 LLM 툴결과로 전달)
- ⚠️ **미커밋**: `src/JiviAgentService.cpp`(staged), `scripts/run.sh`, `TODO.md`

> **발견(협업자 device-manager 영역, 이슈 제기 필요)**: set 결과가 실제 물리상태와 어긋날 수 있음.
> 물리적으로 꺼졌는데 echo/ACK 타임아웃으로 `CONNECTION_FAILED` 반환(false-negative) 확인.
> publishWithSetResponse의 echo 대기/타임아웃 처리 재검토 필요. (참고: 인스턴스 충돌 시 false-positive도 가능)

### 완료 (2026-06-24) — 오케스트레이터-서브에이전트 구현
설계문서 §10(목표) → 실제 구현으로 전환. 모든 신규 코드는 jivi-agent 내부(`src/agent/`), jivi-core 무변경.
- [x] 공유 인프라 — `ISubAgent`, `ToolLoop`(AgentLoop 루프 추출, `RunToolLoop(deps, text)->string`)
- [x] `IntentClassifier` — LLM 1콜(temp=0, seed=0, 툴 없음), 라벨 3종(DEVICE_CONTROL/PUBLIC/DIRECT_ANSWER), 파싱 실패 시 DIRECT_ANSWER 폴백
- [x] `Orchestrator` — REPL 진입점, 분류 → 위임 (`AgentLoop` 대체·삭제)
- [x] `DeviceControlAgent` — DeviceManagerClient 툴에서 `list_devices`·`get_device`·`set_device_state`만 선별
- [x] `PublicTools`(IToolHandler) + `PublicAgent` — `get_weather`(wttr.in)·`get_holiday`(date.nager.at), cpp-httplib HTTPS
- [x] `JiviAgentService` 정리 — 병합 `tools()`/`buildToolRouter`/`callTool` 제거, provider 접근자(deviceManager/publicTools) 노출. `main.cpp` → Orchestrator 기동
- [x] CMake — 신규 소스 + OpenSSL + `jivi_core::cpp_httplib`, visibility hidden(아래 이슈 참고)
- [x] **end-to-end 실증 4경로** — 플러그 끄기/켜기(list_devices→set_device_state ON/OFF, `{"success":true}`) · 날씨 · 공휴일 · 인사(DIRECT_ANSWER, 툴 없음)
- [x] 설계/안내 문서 현행화 — `docs/agent_architecture_design.md`, `README.md`
- ⚠️ **미커밋**: `src/`(신규 8파일+서비스/main 수정), `CMakeLists.txt`, `docs/`, `README.md`, `TODO.md`

#### 구현 중 마주친 이슈 (해결/완화)
1. **httplib SSL이 jivi-core .so를 interpose → 힙 크래시** *(해결)*
   - 증상: `malloc(): mismatching next->prev_size` — InferenceService.Connect 시점에 크래시.
   - 원인: jivi-agent에 `CPPHTTPLIB_OPENSSL_SUPPORT`를 켜자 실행파일의 (SSL) `httplib::Client` weak inline 심볼이
     `libjivi_core_client_inferenceservice.so`의 (비-SSL) httplib를 interpose → ABI 불일치. **.so 경계라도 weak 심볼은 interpose됨**(처음엔 안전할 거라 오판).
   - 해결: jivi-agent 타깃에 `CXX_VISIBILITY_PRESET hidden` + `VISIBILITY_INLINES_HIDDEN ON`으로 inline 심볼 숨김.
2. **도구 호출이 본문 텍스트로 샘 (tool_calls 미발생)** *(해결)*
   - 증상: thinking off면 모델이 "list_devices"를 content에 적고 `tool_calls=0`(finish=stop) — 도구 미실행.
   - 원인: gemma-4-E2B는 reasoning 모델. thinking을 꺼야 빠른 분류엔 좋지만, 도구 호출엔 thinking이 필요.
   - 해결: 서브에이전트 `ToolLoop`은 `reasoning_enabled=true`. 분류기(IntentClassifier)는 off 유지(속도). 동일 발화 thinking on→finish=tool_calls 확인. ([[llm-server-reference]])
3. **set_device_state 인자(deviceId) 누락** *(완화)*
   - 증상: 첫 호출에 deviceId 빠짐 → `set_device_state requires 'deviceId'` 에러 후 narration으로 포기.
   - 완화: DeviceControlAgent 프롬프트에 완전한 예시 호출(deviceId+state) 명시 → 재시도 성공.
   - 잔존: 소형 모델 본연의 arg-fill 흔들림 — 안정성 모니터 필요.
4. **set 성공이나 상태 캐시 비어 있음** *(기존 device-manager 이슈)*
   - `set_device_state`→`{"success":true}`이나 device-manager state 캐시 `{}`(z2m가 상태 미보고). 위 device-structure-sync "발견"과 동일 맥락 — jivi-agent 경로 자체는 정상.

---

## 돌아올 작업 — "왜 응답이 안 오나" 조사 결론 (2026-06-24)

전 레포 검토 결과 **"응답이 안 온다"가 별개의 두 문제**였음. (LLM은 production에서 jivi-agent만 호출 — device-manager/jivi-core는 LLM 미사용, ldd로 확인)

### 문제 1 — LLM 답변이 안 나옴 (inference 엔드포인트 = localhost)
- 원인: `src/ServiceConfig.h:16` 기본값 `inferenceHost = "localhost"`. 협업자가 jetson 배포 기준(= LLM이 localhost, 또는 SSH 터널로 localhost→jetson)으로 둠. 이 라즈베리파이엔 로컬 LLM 없음 → `InferenceService connect failed` → agent loop 스킵.
- 현재 완화: `scripts/run.sh`가 `INFERENCE_SERVICE_HOST=jivi-life.com:8094` 기본 지정. **단 바이너리 직접 실행 시 여전히 localhost로 실패.**
- [ ] 영구 정리: `ServiceConfig.h` inference 기본값을 jetson 공개 URL로 바꾸거나(파이 배포 기준) 설정/env 강제. 협업자와 "배포 기준 host" 합의 필요.

### 문제 2 — set_device_state가 `CONNECTION_FAILED` (LLM 무관)
- 경로: jivi-agent → jivi-core `HttpClient`(read timeout 5s 기본) → device-manager `PATCH /state` → `ZigbeeDevice::SetState`.
- 원인: `SetState`가 HTTP 핸들러 스레드에서 z2m echo를 `future.get()`으로 **최대 5s 동기 대기**(`MqttAdapter.cpp` expire=5s). 클라이언트 HTTP 타임아웃도 5s → 핸들러 응답이 늦어 클라이언트가 먼저 끊음 → `HttpClient.cpp:50` `res=null` → `CONNECTION_FAILED`. **물리 동작은 이미 완료(false-negative).**
  - RC1(직접): HTTP 핸들러가 MQTT echo에 동기 결합 + 타임아웃 5s 동률.
  - RC2(잠복): echo 트랜잭션 매칭 키가 `zigbee2mqtt/<ieee_address>`(`ZigbeeController.cpp:215`)인데 z2m는 **friendly_name 토픽**으로 echo → 이름 바꾼 기기는 echo가 `"No callback registered"`로 버려져 매번 5s 타임아웃.
- **결정된 contract: Hybrid (accepted/confirmed)** — publish 성공 시 즉시 `{result_code:1, data:{status:"accepted"}}` 반환(동기 대기 제거), z2m echo 도착 시 기존 `StateChanged` SSE로 `confirmed` 통지. + RC2(friendly_name 매칭) 수정.
- [ ] device-manager `SetState` 디커플링 구현 (협업자 소유 — 신중)
- [ ] echo 콜백/트랜잭션 키 friendly_name 기준으로 수정
- [ ] (선택) jivi-agent set_device_state 툴 결과에 accepted/confirmed 표현 반영

---

## 남은 작업

### 트랙 0 — Orchestrator 라우팅 검증 (최우선)
> **업데이트(2026-06-24)**: 오케스트레이터-서브에이전트 C++ 구현 완료(위 "완료" 참고). 라우팅 정확도
> 측정도 완료. 남은 건 평가셋 라벨 검토와 최종 프롬프트 변형 확정(아래 "다음 세션").

방향 전환: 단일 17툴 루프의 툴선택 대신, **오케스트레이터-서브 구조**(소희 확정)의 전제인
**orchestrator 라우팅(발화 → 하위 에이전트 분류) 정확도**를 먼저 측정한다. 하위 에이전트는 미구현 →
라우팅 단계만 떼어 본다. (멀티턴은 이번 범위 제외)

5개 라우팅 라벨: `DEVICE_INFO`(조회) · `DEVICE_CONTROL`(제어·관리·페어링) · `AUTOMATION`(규칙) ·
`PUBLIC`(외부데이터: 날씨·공휴일) · `DIRECT_ANSWER`(인사·상식, orchestrator 직접).

**완료 (2026-06-13)**
- [x] 측정 인프라 구축 (`test/`): `routing_cases.json`(200케이스: DEVICE_INFO 51·DEVICE_CONTROL 55·AUTOMATION 51·PUBLIC 22·DIRECT_ANSWER 21),
  `prompts.py`(3 변형 zero_shot/with_examples/with_boundaries, 출력 `{label,reason}` 고정),
  `run_routing_eval.py`(측정 → results/ JSON + reports/ HTML, 정본 `routing_report.html`). 참고 label은 LLM에 미전달, 채점용.
- [x] **thinking 모델 이슈 해결** — `gemma-4-E2B`는 reasoning 모델. `chat_template_kwargs.enable_thinking=false`
  안 주면 content 비고 잘림. off=약 2s/깔끔, on=약 11s. 라우팅은 off 채택. ([[llm-server-reference]])
- [x] 균형 10개 스모크 — 3 변형 모두 10/10 (쉬운 대표 케이스)

**완료 (2026-06-14)**
- [x] **전체 200개 측정 실행** — 3변형 × 200 = 600콜 (gemma-4-E2B, measured 01:10:43).
  정확도: zero_shot 94.0% · with_examples 95.0% · with_boundaries 95.5%. 결과 정본 `test/routing_report.html`.
- [x] 평가셋 정리·커밋 (`22303bc`) — results/(JSON 이력)·reports/(HTML 이력)는 .gitignore, 정본만 커밋. `ask.py`는 평가와 분리(미커밋).
- [x] **다음 단계 결정** — 라우팅 정확도 충분(94~95.5%)으로 판단 → 오케스트레이터-서브 C++ 구현 진행 결정.
  라우팅 프롬프트는 잠정 `with_examples`(95.0%) 채택. 목표 설계: [`docs/agent_architecture_design.md`](docs/agent_architecture_design.md) §10.

**다음 세션**
- [ ] 참고 label 검토·수정 — 리포트 보며 내가 단 라벨이 틀린 칸 교정 후 재집계
- [ ] 최적 system prompt 변형 확정 — 잠정 `with_examples`. label 검토 후 `with_boundaries`(95.5%)와 재비교해 최종 고정
- [ ] (후순위) thinking on/off 정확도 비교 축 추가 검토

### 트랙 A — 실기기 동작 검증
- [~] 실제 제어 시나리오 — `list_devices`→`set_device_state` 호출 + 실기기 반영
  - [x] on/off 실증 — 스마트플러그 끄기/켜기 각 1회 성공(`{"success":true}`, args에 state ON/OFF 확인)
  - [ ] 위치/이름 지정 · 다중 기기 시나리오
  - [ ] 제어 결과가 실제 물리상태와 일치 — 현재 set 성공이나 state 캐시 `{}`(z2m 미보고). device-manager 영역(위 2026-06-24 발견 참고)
- [ ] 자동화 시나리오 — "매일 7시에 거실 불 켜줘" → `create_rule` 호출 + 규칙 등록 확인
  - verify: list→create→list(반영)→delete→list(제거) 전 과정 성공

### 트랙 B — 입출력 연동
- [ ] STT 입력 어댑터 — 현재 stdin REPL. VoiceInputService → 텍스트를 AgentLoop에 주입
  - verify: 음성/STT 텍스트가 AgentLoop 입력으로 전달되어 처리
- [ ] TTS 출력 — 최종 텍스트 응답을 음성 출력으로 전달
  - verify: 처리 결과가 TTS로 1회 재생

---

## 참고 / 실행

```bash
./scripts/build.sh        # jivi-core 선행 빌드+설치(/opt/jivi) 필요
systemctl --user restart devicemanager.service automationservice.service   # 새 HTTP 바이너리 반영
LD_LIBRARY_PATH=/opt/jivi/lib ./scripts/run.sh   # run.sh가 원격 inference(jivi-life.com:8094) 기본 설정
# > 프롬프트에 발화 입력, quit으로 종료
```

- **주의**: systemctl --user가 옛 바이너리를 물고 있을 수 있음 → 코드 빌드 후 반드시 재시작.
- `test/ask.py` — Jetson LLM 직접 질의 CLI (단발/대화형, 모델명 자동감지).
- 빌드/의존성 가이드: `~/gits/agent_docs/build-guide.md`
