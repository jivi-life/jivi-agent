# Jivi-Agent 개선 작업 TODO

> 이 파일은 작업 진행 상황을 세션 간에 유지하기 위한 WBS/TODO 관리 파일입니다.
> 작업 완료 시 `[x]`, 진행 중이면 `[~]`, 미시작이면 `[ ]`로 표시합니다.
> 마지막 업데이트: 2026-03-08 (세션 7 - 다중 기기 처리, 페어링 커맨드 추가)

---

## 현재 브랜치: `feature/parsingExpose`

---

## 전체 구조 요약

```
Jivi-Agent 개선
├── 0. 기기 정보 파싱 인프라 [완료 - Python 검증 / C++ 구조 전환 완료]
├── 1. NLU 분석 엔진 연동
├── 2. 기기 제어 액션 실행
├── 3. DBus 시그널 핸들러 구현
├── 4. 설정/환경 관리
└── 5. 테스트 및 검증
```

---

## [필수 선행 지식] 관련 레포 구조

> 세션 시작 시 반드시 확인. jivi-agent는 아래 레포에 의존합니다.

| 레포 | 경로 | 역할 |
|------|------|------|
| `jivi-core` | `~/gits/jivi-core` | 공통 D-Bus 클라이언트 라이브러리 |
| `device-manager` | `~/gits/device-manager` | 기기 제어 D-Bus 서비스 (실행 중이어야 함) |
| `voice-input-service` | `~/gits/voice-input-service` | 음성인식 D-Bus 서비스 (`com.jivi.VoiceInputService`) |
| `automation-service` | `~/gits/automation-service` | 자동화 규칙 D-Bus 서비스 |
| `inference-service` | `~/gits/inference-service` | LLM 추론 D-Bus 서비스 |
| `jivi-agent` | `~/gits/jivi-agent` | 본 프로젝트 |

### jivi-core 주요 파일

```
jivi-core/
├── common/
│   ├── result_code.h                 core::ResultCode 공통 에러코드
│   ├── util/log.h                    LOG / WARN / ERROR 매크로
│   └── client/devicemanager/
│       └── dm_types.h                DeviceInfo, EndpointInfo, ExposeInfo, StateMap
└── client/
    ├── devicemanager/
    │   ├── DeviceManagerClient.h/cpp     GetDevices(), GetDevice(), 시그널 콜백
    │   ├── DeviceClient.h/cpp            GetInfo(), GetEndpoints(), GetEndpoint()
    │   ├── EndpointClient.h/cpp          GetInfo(), GetState(), SetState(StateMap), 시그널 콜백
    │   └── ControllerClient.h/cpp        StartPairing(), StopPairing()
    ├── voiceinputservice/
    │   └── VoiceInputServiceClient.h/cpp SetOnTranscriptionResult() 시그널 구독
    ├── automationservice/
    │   └── AutomationServiceClient.h/cpp
    └── inferenceservice/
        └── InferenceServiceClient.h/cpp
```

### jivi-core 수정이 필요한 경우
- `dm_types.h`의 구조체 필드 추가/변경 필요 시
- 새로운 D-Bus 메서드/시그널 클라이언트 래퍼 추가 필요 시
- 빌드 후 `/opt/jivi`에 재설치 필요

### [중요] jivi-core API 변경 이력 (세션마다 확인)

| 변경 시점 | 내용 |
|-----------|------|
| ~세션4 이전 | 설치 경로 `/opt/jivi-test`, 수동 `target_link_libraries`, `dbus::ResultCode` |
| 세션5 (2026-03-07) | 설치 경로 **`/opt/jivi`**, `find_package(jivi_core CONFIG REQUIRED)` + `jivi_core::client_*` 타깃 방식으로 전환, `dbus_defs.h` 삭제 → **`result_code.h` (`core::ResultCode`)** 사용 |

> **세션 시작 시 반드시**: `cd ~/gits/jivi-core && git log --oneline -5` 로 최신 커밋 확인 후 작업할 것.

---

## [중요] D-Bus API 구조 (실제 테스트로 검증 완료)

| 경로 | 인터페이스 | 메서드 | 반환 타입 |
|------|-----------|--------|----------|
| `/com/jivi/DeviceManager` | `com.jivi.DeviceManager` | `GetDeviceIdPathList()` | `a{ss}` |
| `/com/jivi/DeviceManager/Device/{id}` | `com.jivi.DeviceManager.Device` | `GetInfo()` | `(ssssssssbbbbast)` |
| `/com/jivi/DeviceManager/Device/{id}` | `com.jivi.DeviceManager.Device` | `GetEndpointIdPathList()` | `a{ss}` |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `com.jivi.DeviceManager.Endpoint` | `GetInfo()` | `(ssssa(ssssia{sv}))` |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `com.jivi.DeviceManager.Endpoint` | `GetState()` | `(ssa{sv}uy)` |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `com.jivi.DeviceManager.Endpoint` | `SetState(a{sv})` | `i` (ResultCode) |
| `/com/jivi/DeviceManager/Controller/{type}` | `com.jivi.DeviceManager.Controller` | `StartPairing(i)`, `StopPairing()` | `i` (ResultCode) |

> `GetInfo()` 반환은 JSON이 아닌 **native D-Bus struct**임. (세션 2~3에서 확인)
> `DeviceInfo` 구조체 필드: 세션 7 기준 `(ssssssssbbbbast)` — `online(b)`, `locationId(t)` 포함. devicemanager도 **C++20** 으로 재빌드 필요.

---

## [중요] Endpoint expose 구조 및 access 비트 플래그

### ExposeInfo 필드 (dm_types.h 기준)
```cpp
struct ExposeInfo {
    string type;        // "binary" | "numeric" | "enum" | "composite"
    string property;    // "state", "child_lock", "countdown" ...
    string label;
    string description;
    int32_t access;     // 비트 플래그
    map<string, StateValue> attributes;
    // binary:  "value_on", "value_off", "value_toggle"
    // numeric: "unit", "value_min", "value_max", "value_step"
    // enum:    "values" (comma-separated string)
};
```

### access 비트 플래그
- `access & 0x01` → 읽기 가능 (R)
- `access & 0x02` → 쓰기 가능 (W) ← NLU 제어 대상 여부 판단
- `access & 0x04` → 구독 가능 (S, StateChanged 시그널)

### Smart Plug (0x70b3d52b6005b65d) 검증 데이터

**`_global` 엔드포인트 (제어/모니터링):**

| property | type | access | 역할 |
|----------|------|--------|------|
| `state` | binary | 7 (RWS) | 켜기/끄기 (ON/OFF/TOGGLE) |
| `child_lock` | binary | 3 (RW) | 물리 버튼 잠금 (LOCK/UNLOCK) |
| `countdown` | numeric | 3 (RW) | 자동 꺼짐 타이머 (0~43200s) |
| `power_outage_memory` | enum | 7 (RWS) | 정전 후 복구 동작 (on/off/restore) |
| `current` | numeric | 1 (R) | 전류 모니터링 (A) |
| `power` | numeric | 1 (R) | 소비 전력 (W) |
| `voltage` | numeric | 1 (R) | 전압 (V) |
| `energy` | numeric | 1 (R) | 누적 전력량 (kWh) |
| `linkquality` | numeric | 1 (R) | Zigbee 신호 강도 (diagnostic) |

**`_config` 엔드포인트 (보정/설정값, NLU 제어 비권장):**
- `indicator_mode` (enum, access=7): LED 표시등 모드
- `*_calibration`, `*_precision` (numeric, access=2): 센서 보정값

---

## 0. 기기 정보 파싱 인프라

### Python 검증 (완료)

- [x] `pydbus` 기반 `DbusClient` 구현
- [x] `DeviceInfo.from_dbus(tuple)` - D-Bus struct → dataclass
- [x] `EndpointInfo.from_dbus(tuple)` - expose struct `(ssssia{sv})` 파싱
- [x] `ExposeItem` - binary/numeric/enum 파싱
- [x] `test_parse.py` - 기기 상태/exposes 출력 스크립트 (실동작 검증 완료)

### C++ 전환 (완료)

- [x] `JiviAgent` 생성자를 `dm_client::DeviceManagerClient*` 매개변수로 변경
- [x] `JiviAgentService`에서 `DeviceManagerClient` 연결 후 `JiviAgent`에 주입
- [x] 구 `DBusClient` (GLib 기반) 의존성 제거
- [x] `GetDeviceIdPathList()` 구현 - `GetDevices()` → `GetObjectPath()` (deviceId → D-Bus 경로)
- [x] `JiviAgent.h/cpp` 코드 정비 - 함수 구조/주석/변수명 검수 완료
- [x] `.gitignore` 정비 - `__pycache__`, `*.pyc`, `compile_commands.json` 추가

### 후순위

- [ ] composite expose 파싱 (Light `level_config` 등)
- [ ] container flatten (Fan: `type:"fan"` → features 펼치기) - C++ 미구현

---

## 1. NLU 분석 엔진 연동

- [x] NLU 엔진 방식 결정 → 룰 기반으로 확정 (ML 모델 연동은 후순위)
- [x] `AnalyzeText()` 구현 (`src/JiviAgent.cpp`)
  - 키워드 테이블 기반 intent 탐지, 키워드 제거 후 나머지 → deviceName 추출
- [x] 한국어/영어 키워드 매칭 (`켜줘`, `꺼`, `on`, `off`, `토글` 등)
- [x] `NLUResult` 구조체 정의 (`NLUIntent`, `NLUEntity`, `confidence`)
- [ ] 형태소 분석 기반 고도화 (현재는 단순 substring 매칭)

---

## 2. 기기 제어 액션 실행

- [x] `NLUResult` → 제어 대상 expose 매핑 로직 구현
  - intent=`TURN_ON/OFF/TOGGLE` → `state` binary expose → `SetState({"state": "ON/OFF/TOGGLE"})`
- [x] `ExecuteAction()` 구현 (`src/JiviAgent.cpp`)
  - `GetDevices()` → `FindDevicesByName()` → `_global` endpoint → expose access 확인 → `SetState()` 호출
- [x] `SetState` 결과 코드(`core::ResultCode`) 처리
- [x] end-to-end 테스트 완료 (실기기 Smart Plug, 2026-03-08)
  - 기기명 없는 발화(`"켜줘"`, `"꺼"`)는 단일 기기 폴백으로 정상 동작 (SUCCESS)
  - 기기명 있는 발화(`"플러그 켜줘"`)는 `r` 커맨드로 friendly name 설정 후 정상 동작
- [x] **다중 기기 처리** (세션 7, 2026-03-08)
  - `FindDevicesByName()` → `vector` 반환으로 변경
  - 0개: `NOT_FOUND`, 1개: 정상, 2개+: `MISSING_ARGUMENT(104)` + 후보 목록 로그

> **알려진 이슈**: DeviceManager에 등록된 기기의 `name` 필드가 hex MAC 주소로 기본 설정됨. `test-jivi-agent`의 `r` 커맨드로 friendly name 설정 후 발화 매칭 가능.

---

## 3. DBus 시그널 핸들러 구현

> `EndpointClient::SetOnStateChanged()` / `SetOnStateNotify()` 활용

- [ ] `DeviceManagerClient::SetOnDeviceAdded()` 콜백 등록
- [ ] `DeviceManagerClient::SetOnDeviceRemoved()` 콜백 등록
- [ ] `EndpointClient::SetOnStateChanged()` - 상태 변경 시 처리
- [ ] `EndpointClient::SetOnStateNotify()` - 주기적 상태 알림 처리
- [ ] JiviAgent 시그널 발신 (UtteranceProcessed, ActionExecuted 등) - 설계 필요

---

## 4. 설정/환경 관리

- [ ] 설정 파일 형식 결정 (JSON / INI / YAML)
- [ ] NLU 엔진 설정, DBus 연결 설정, 로그 레벨 설정

---

## 5. 테스트 및 검증

- [x] Python `test_parse.py` - Smart Plug 파싱 실동작 확인
- [x] C++ 빌드 및 `ProcessSTT` 기기 목록 출력 확인
- [x] C++ D-Bus 클라이언트 검증 - `DumpDeviceInfo()` (2026-03-08)
  - Device/Endpoint/Expose 전체 파싱 완료 (Smart Plug: `_config` 10개, `_global` 9개 expose)
  - access 플래그(R/W/S) 정상 확인
- [x] `ProcessSTT()` end-to-end 테스트 (2026-03-08)
  - 기기명 없는 발화: SUCCESS (단일 기기 폴백 동작)
  - 기기명 있는 발화: `r` 커맨드로 이름 설정 후 SUCCESS 확인
- [x] 엣지 케이스 자동 테스트 - 빈 발화(INVALID_ARGUMENT), 미인식 명령(INVALID_ARGUMENT), 없는 기기(NOT_FOUND) 확인
- [x] 다중 기기 AMBIGUOUS 케이스 테스트 항목 추가 (자동 테스트 케이스에 반영)
- [x] 페어링 커맨드 추가 (`p` - `ControllerClient::StartPairing/StopPairing`, 카운트다운 시그널 수신)
- [ ] 시그널 수신 동작 테스트 (StateNotify, DeviceAdded/Removed)
- [ ] 다중 기기 환경에서 AMBIGUOUS 케이스 실기기 검증

---

## 다음에 시작할 작업

> 세션 시작 시 이 섹션을 먼저 확인하세요.

**현재 다음 작업**: `3. D-Bus 시그널 핸들러 구현`
- `DeviceManagerClient::SetOnDeviceAdded/Removed()` 콜백 등록
- `EndpointClient::SetOnStateNotify()` 상태 변경 수신
- 브랜치: `feature/parsingExpose`

**세션 7 종료 시점 요약 (2026-03-08)**
- `src/JiviAgent.cpp`: `FindDeviceByName()` → `FindDevicesByName()` (vector 반환)
  - 0개: NOT_FOUND / 1개: 정상 / 2개+: MISSING_ARGUMENT(104) + 후보 로그
- `test/test_nlu.cpp`: 페어링 커맨드 추가
  - `p` / `pairing`: `GetZigbeeController()` → `StartPairing(timeSec)`, 카운트다운 시그널 출력, Enter로 `StopPairing()`
  - `#include "ControllerClient.h"`, `<atomic>` 추가
- `CMakeLists.txt`: `CMAKE_CXX_STANDARD 17` → `20` 수정 (jivi-core/sdbus-c++ C++20 요구)
- `README.md`: 전체 현행화 (`run.sh` 반영, 커맨드 표, 다중 기기 처리 내용 추가)
- `devicemanager`: `find_package(sdbus-c++)` + C++20으로 재빌드하여 `DeviceInfo` struct 불일치 해결

**세션 6 종료 시점 요약 (2026-03-08)**
- `test/test_nlu.cpp`: 대화형 모드 커맨드 추가 (`r` / `i`)
- 실기기 테스트: 기기명 없는 발화 SUCCESS, 기기명 있는 발화 NOT_FOUND → friendly name 설정 필요 확인

**세션 5 종료 시점 요약 (2026-03-07)**
- `JiviAgent.h`: `NLUIntent` enum, `NLUEntity`, `NLUResult` 구조체 추가
- `JiviAgent.cpp`: `AnalyzeText()` 룰 기반 한국어/영어 키워드 매칭 구현
- `JiviAgent.cpp`: `ExecuteAction()` 기기 조회 → endpoint → expose → `SetState()` 전체 파이프라인 구현
- `CMakeLists.txt`: `/opt/jivi-test` → `/opt/jivi`, `find_package(jivi_core CONFIG REQUIRED)` 방식으로 전환
- `dbus_defs.h` → `result_code.h` (`core::ResultCode`) 로 교체

**세션 4 종료 시점 요약 (2026-02-21)**
- `JiviAgent.h`: 생성자 매개변수, 멤버 변수명, 기본값 초기화, 함수 목록 검수 완료
- `JiviAgent.cpp`: 원본 구조 복원 + `DeviceManagerClient` 기반으로 재작성, 함수별 주석 추가
- `GetDeviceIdPathList()`: 실제 D-Bus API(`GetDeviceIdPathList`) 기준으로 정정 (name → path)
- `.gitignore` 정비

---

## 참고

- 빌드: `./scripts/build.sh`
- 서비스 실행: `./scripts/run.sh`
- 테스트 실행: `./scripts/run.sh test`
- 테스트 (Python): `./python/test_parse.py`
- jivi-core 설치 경로: `/opt/jivi` (구: `/opt/jivi-test`)
- DBus 서비스명: `com.jivi.JiviAgent` / `com.jivi.DeviceManager`
- jivi-core 브랜치: `main` (항상 최신 커밋 확인)
- C++ 표준: **C++20** (jivi-core sdbus-c++ 요구사항)
