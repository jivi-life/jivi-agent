# jivi-agent

음성/텍스트 명령을 받아 **오케스트레이터가 의도를 분류하고, 도메인 서브에이전트에 위임**하여
기기 제어·외부정보 조회를 수행하는 온디바이스 AI 홈 에이전트.

추론은 원격 Jetson llama-server(OpenAI 호환 REST)에서 수행하고, 기기 제어는 device-manager
HTTP API로, 날씨·공휴일은 외부 공개 REST를 툴로 래핑해 처리한다.

> 상세 설계: [`docs/agent_architecture_design.md`](docs/agent_architecture_design.md) ·
> 작업 현황/이슈: [`TODO.md`](./TODO.md)

---

## 동작 개요

```
[발화 텍스트]
   │
Orchestrator
   ├─ ① IntentClassifier   발화 → 라벨 분류 (LLM 1콜, temperature=0, 툴 없음)
   │       라벨 ∈ {DEVICE_CONTROL, PUBLIC, DIRECT_ANSWER}
   │
   └─ ② 라벨 → 위임
         ├ DEVICE_CONTROL → DeviceControlAgent   list_devices / get_device / set_device_state
         ├ PUBLIC         → PublicAgent           get_weather / get_holiday
         └ DIRECT_ANSWER  → Orchestrator 직접 응답 (툴 없음)
```

각 서브에이전트는 **자기 도메인 툴만** 들고 tool-calling 루프(`ToolLoop`)를 돈다.
툴 정의·실행은 `jivi::service::IToolHandler`(`GetToolList()` / `CallTool()`) 규칙을 따른다.

예) `"플러그 꺼줘"` → DEVICE_CONTROL → `list_devices`(플러그 탐색) →
`set_device_state({deviceId, state:{state:"OFF"}})` → "플러그를 껐습니다".

---

## 관련 레포지토리

| 레포 | 역할 | 비고 |
|------|------|------|
| `jivi-core` | 공통 클라이언트 라이브러리 | `IToolHandler`, `DeviceManagerClient`, `InferenceServiceClient` |
| `device-manager` | 기기 제어 HTTP 서비스 (8095) | `list_devices` / `set_device_state` 등 툴 제공 |
| `automation-service` | 자동화 규칙 HTTP 서비스 (8096) | 룰 CRUD 툴 (서브에이전트 미연결) |
| `inference-service` | 온디바이스 LLM 추론 | 운영은 원격 Jetson `jivi-life.com:8094` |
| `jivi-agent` | 본 레포. 오케스트레이터 + 서브에이전트 | |

> **주의**: jivi-core 인터페이스 변경 시 jivi-agent도 함께 수정·재빌드해야 한다.
> jivi-core 변경 시 `/opt/jivi` 재설치 필요.

---

## 프로젝트 구조

```
jivi-agent/
├── src/
│   ├── main.cpp                  진입점 — 서비스 생성 → Orchestrator 기동
│   ├── JiviAgentService.h/cpp    클라이언트·PublicTools 소유, provider 접근자
│   ├── ServiceConfig.h           env 기반 host/port 설정
│   └── agent/
│       ├── Orchestrator.h/cpp        REPL, 분류 → 위임
│       ├── IntentClassifier.h/cpp    LLM 라벨 라우터
│       ├── ISubAgent.h               서브에이전트 인터페이스
│       ├── ToolLoop.h/cpp            공유 tool-calling 루프
│       ├── sub/
│       │   ├── DeviceControlAgent.h/cpp   기기 제어
│       │   └── PublicAgent.h/cpp          날씨·공휴일
│       └── public/
│           └── PublicTools.h/cpp     외부 REST 래핑 (IToolHandler)
├── test/                         라우팅 평가셋·스크립트 (prompts.py, run_routing_eval.py 등)
├── docs/agent_architecture_design.md
└── scripts/
    ├── build.sh                  CMake Release 빌드
    └── run.sh                    실행 (원격 inference 기본값 주입)
```

---

## 의존성

- `jivi-core` 설치 경로: `/opt/jivi`
  - `libjivi_core_client_devicemanager.so` · `libjivi_core_client_automationservice.so` ·
    `libjivi_core_client_inferenceservice.so`
  - 헤더: `/opt/jivi/include/jivi_core/` (cpp-httplib 포함)
- `OpenSSL` (PublicTools의 외부 HTTPS 호출용)
- C++23 / CMake ≥ 3.16

---

## 빌드 및 실행

```bash
# 빌드
./scripts/build.sh

# 사전 조건: device-manager(8095) / automation-service(8096)가 HTTP 바이너리로 떠 있어야 함
systemctl --user restart devicemanager.service automationservice.service

# 실행 (run.sh가 INFERENCE_SERVICE_HOST=jivi-life.com:8094 기본 주입)
./scripts/run.sh
# > 프롬프트에 발화 입력, quit/exit 으로 종료
```

바이너리를 직접 실행할 때는 원격 추론 호스트를 명시한다:

```bash
INFERENCE_SERVICE_HOST=jivi-life.com LD_LIBRARY_PATH=/opt/jivi/lib ./build/bin/jivi-agent
```

> `./scripts/run.sh test`는 이 재구현에서 제거되었다 (`service` 모드만 사용).

---

## 설정 (환경변수)

`ServiceConfig::FromEnvironment()`가 읽는다. 미설정 시 localhost + 기본 포트.

| 변수 | 기본값 | 용도 |
|------|--------|------|
| `DEVICE_MANAGER_HOST` / `_PORT` | `localhost` / `8095` | 기기 제어 서비스 |
| `AUTOMATION_SERVICE_HOST` / `_PORT` | `localhost` / `8096` | 자동화 서비스 |
| `INFERENCE_SERVICE_HOST` / `_PORT` | `localhost` / `8094` | LLM 추론 (운영 시 `jivi-life.com`) |

---

## 새 서브에이전트 추가

1. `ISubAgent`를 구현한다 (`Label()` + `Handle()`). `Handle()`은 도메인 툴 서브셋과
   전용 system prompt로 `RunToolLoop()`를 호출한다.
2. 툴은 `IToolHandler` provider로 제공한다 — jivi-core 클라이언트(HTTP)거나, `PublicTools`처럼
   직접 REST를 래핑한 로컬 provider.
3. `Orchestrator` 생성자에서 `_agents`에 추가하고, `IntentClassifier`의 라벨/프롬프트에 라벨을 더한다.
