# jivi-agent TODO

브랜치: `feature/multi-agent-architecture` (2-http-rest-api 머지, 커밋 780fcac)
아키텍처: [`docs/agent_architecture_design.md`](docs/agent_architecture_design.md)
마지막 업데이트: 2026-06-14

> 작업은 **구현 → 검증** 순. 검증 기준(`verify:`)을 통과해야 항목을 닫는다.

---

## 현재 상태

새 jivi-core(HTTP REST + IToolHandler) 기반 **단일 AgentLoop** 구현으로 전환 완료.
툴은 서비스 클라이언트가 `GetToolList()`/`CallTool()`로 제공(현재 17개), 추론은 원격 Jetson REST.

### 완료 (2026-06-13)
- [x] 의존성 전체 최신화 — jivi-core 빌드+설치(`/opt/jivi`), device-manager·automation-service 재빌드 + systemd 재시작
- [x] 아키텍처 전환 — 구 멀티에이전트(MainAgent/sub-agent/ITool/LLMClient) 폐기, 2-http-rest-api 구현 머지
- [x] **end-to-end 기능테스트** — 17개 툴 로드 + Jetson REST 추론 + 한국어 응답 (인사말 케이스, tool_calls=0)
- [x] 설계문서 현행화 (`docs/agent_architecture_design.md`)

---

## 남은 작업

### 트랙 0 — Orchestrator 라우팅 검증 (최우선)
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
- [ ] 실제 제어 시나리오 — "거실 불 켜줘" 등 → `list_devices`→`set_endpoint_state` 호출 + 실기기 반영
  - verify: on/off · 위치/이름 지정 · 다중 기기 각 1회 이상 성공, 제어 불가 시 거짓 성공 응답 없음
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
INFERENCE_SERVICE_HOST=jivi-life.com LD_LIBRARY_PATH=/opt/jivi/lib ./build/bin/jivi-agent
# > 프롬프트에 발화 입력, quit으로 종료
```

- **주의**: systemctl --user가 옛 바이너리를 물고 있을 수 있음 → 코드 빌드 후 반드시 재시작.
- `test/ask.py` — Jetson LLM 직접 질의 CLI (단발/대화형, 모델명 자동감지).
- 빌드/의존성 가이드: `~/gits/agent_docs/build-guide.md`
