# jivi-agent

사용자 음성인식(STT) 결과 텍스트를 수신하여 NLU 분석을 수행하고, 적절한 기기 제어 액션을 실행하는 에이전트 서비스입니다.

---

## 아키텍처

```
VoiceInputService ──(TranscriptionResult 시그널)──▶  JiviAgentService
                                                    │
                                              JiviAgent::ProcessSTT()
                                                    │
                                    ┌───────────────┴───────────────┐
                              AnalyzeText()                   ExecuteAction()
                           (룰 기반 intent/entity 추출)    (DeviceManager SetState 호출)
                                                                    │
                                                        DeviceManagerClient
                                                        └─ DeviceClient
                                                           └─ EndpointClient::SetState()
```

---

## 관련 레포지토리

| 레포 | 역할 | 비고 |
|------|------|------|
| `jivi-core` | 공통 D-Bus 클라이언트 라이브러리 | `dm_types.h`, `DeviceManagerClient`, `EndpointClient` 등 |
| `device-manager` | 기기 제어 D-Bus 서비스 | `com.jivi.DeviceManager` |
| `voice-input-service` | 음성인식 D-Bus 서비스 | `com.jivi.VoiceInputService` |
| `automation-service` | 자동화 규칙 D-Bus 서비스 | `com.jivi.AutomationService` |
| `inference-service` | LLM 추론 D-Bus 서비스 | `com.jivi.InferenceService` |
| `jivi-agent` | 본 레포. STT 수신 → NLU → 기기 제어 | `com.jivi.JiviAgent` |

> **주의**: jivi-core 인터페이스 변경 시 jivi-agent도 함께 수정해야 합니다.
> 세션 시작 전 `cd ~/gits/jivi-core && git log --oneline -5` 로 최신 커밋 확인 필수.

---

## 핵심 클래스 역할

### JiviAgent
발화 텍스트를 분석하고 기기를 제어하는 **순수 비즈니스 로직** 클래스.
외부 의존성은 생성자에서 주입받은 `DeviceManagerClient*` 하나뿐이며, 독립적으로 테스트 가능합니다.

| 메서드 | 역할 |
|--------|------|
| `ProcessSTT(text)` | STT 결과 텍스트 수신 → 분석 → 제어 실행, 결과 코드 반환 |
| `AnalyzeText(text)` | 룰 기반 키워드 매칭으로 intent/entity 추출 → `NLUResult` 반환 |
| `ExecuteAction(result)` | `NLUResult` 기반으로 기기 탐색 → endpoint → `SetState()` 호출 |
| `FindDeviceByName(...)` | `DeviceInfo.name` 부분 일치로 기기 탐색, 단일 기기 폴백 지원 |

### JiviAgentService
`DeviceManagerClient`와 `VoiceInputServiceClient`를 **소유하고 조립**하는 최상위 클래스.
`main.cpp`에서 단 하나 생성되며, VoiceInputService 시그널과 JiviAgent를 연결하는 진입점 역할을 합니다.

| 책임 | 내용 |
|------|------|
| 연결 관리 | DM/VoiceInputService D-Bus 연결·해제 |
| 시그널 연결 | `VoiceInputServiceClient::SetOnTranscriptionResult` → `JiviAgent::ProcessSTT` |
| 라이프사이클 | 생성자에서 초기화, 소멸자에서 정리 |

---

## 프로젝트 구조

```
jivi-agent/
├── src/
│   ├── main.cpp                    진입점 (SIGINT 대기 루프)
│   ├── JiviAgent.h/cpp              NLU 핵심 클래스 (비즈니스 로직)
│   │                               - NLUIntent / NLUEntity / NLUResult 구조체
│   │                               - AnalyzeText()   : 룰 기반 intent/entity 추출
│   │                               - ExecuteAction() : 기기 조회 → SetState() 호출
│   └── JiviAgentService.h/cpp       최상위 조립 클래스
│                                   - DeviceManagerClient + VoiceInputServiceClient 소유
│                                   - VoiceInputService TranscriptionResult → ProcessSTT() 연결
├── test/
│   └── test_nlu.cpp                독립 테스트 바이너리 (자동/대화형)
│                                   커맨드: q=종료 / r=기기 이름 변경 / i=기기 정보 출력 / p=페어링
├── python/                         D-Bus API 검증용 Python 스크립트 (참고용)
│   ├── dbus_client.py
│   ├── test_parse.py
│   └── device/
└── scripts/
    ├── build.sh                    전체 빌드 (jivi-agent + test-jivi-agent)
    ├── run.sh                      실행 스크립트 (service / test 모드)
    └── test_run.sh                 테스트 전용 실행 스크립트
```

---

## 의존성

- `jivi-core` 설치 경로: `/opt/jivi`
  - `libjivi_core_client_devicemanager.so`
  - `libjivi_core_client_voiceinputservice.so`
  - 헤더: `/opt/jivi/include/jivi_core/`
- `sdbus-c++` (`/opt/jivi`, **C++20** 필요)

> **주의**: jivi-core와 devicemanager는 반드시 `/opt/jivi` 기준 **동일 버전** sdbus-c++로 빌드해야 합니다.

---

## 빌드 및 실행

```bash
# 빌드 (jivi-agent + test-jivi-agent 전체)
./scripts/build.sh

# 서비스 실행
./scripts/run.sh

# 테스트 실행 (자동 케이스 + 대화형 입력)
./scripts/run.sh test
```

### run.sh 모드

| 모드 | 명령어 | 설명 |
|------|--------|------|
| `service` (기본값) | `./scripts/run.sh` | jivi-agent 서비스 실행 |
| `test` | `./scripts/run.sh test` | test-jivi-agent 대화형 테스트 실행 |

### test-jivi-agent 대화형 커맨드

| 입력 | 동작 |
|------|------|
| 발화 텍스트 | NLU 분석 → 기기 제어 시도, 결과 코드 출력 |
| `i` / `info` | 전체 기기/endpoint/expose 정보 출력 |
| `r` / `rename` | 기기 이름 변경 (`SetDeviceName` 호출) |
| `p` / `pairing` | Zigbee 페어링 시작 (`StartPairing`) → Enter로 중단 |
| `q` / `quit` | 종료 |

---

## NLU 처리 흐름

### 1. AnalyzeText() — 룰 기반 intent/entity 추출

| 입력 예 | intent | entity.deviceName |
|---------|--------|-------------------|
| `"플러그 켜줘"` | `TURN_ON` | `"플러그"` |
| `"꺼"` | `TURN_OFF` | `""` (단일 기기 시 자동 매칭) |
| `"플러그 토글"` | `TURN_TOGGLE` | `"플러그"` |
| `"상태 알려줘"` | `QUERY_STATE` | `""` |
| `"안녕하세요"` | `UNKNOWN` | — |

### 2. ExecuteAction() — 기기 제어

1. `DeviceManagerClient::GetDevices()` → 기기 목록 조회
2. `FindDevicesByName()` → `DeviceInfo.name` 부분 일치, **복수 반환**
   - 0개: `NOT_FOUND`
   - 1개: 정상 진행
   - 2개+: `MISSING_ARGUMENT(104)` — 후보 기기 목록 로그 출력
3. `DeviceClient::GetEndpoints()` → `_global` endpoint 우선 선택
4. `EndpointClient::GetInfo()` → expose 목록에서 `property` 탐색 + access `0x02`(W) 확인
5. `EndpointClient::SetState(StateMap)` → 제어 실행

> **다중 기기 환경 주의**: 기기명을 구체적으로 발화해야 합니다 (예: "거실 플러그 켜줘").
> 기기 이름은 `r` 커맨드로 설정 가능 (`DeviceManagerClient::SetDeviceName`).

---

## D-Bus 인터페이스

### DeviceManager (사용)

| 경로 | 인터페이스 | 메서드 |
|------|-----------|--------|
| `/com/jivi/DeviceManager` | `com.jivi.DeviceManager` | `GetDeviceIdPathList()` |
| `/com/jivi/DeviceManager/Device/{id}` | `...Device` | `GetInfo()`, `GetEndpointIdPathList()`, `SetDeviceName()` |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `...Endpoint` | `GetInfo()`, `GetState()`, `SetState(a{sv})` |

### VoiceInputService (사용)

- 서비스명: `com.jivi.VoiceInputService`
- 경로: `/com/jivi/VoiceInputService`
- 시그널: `TranscriptionResult(text: string)`

---

## 핵심 타입 (jivi-core)

```cpp
// dm_types.h
dm_client::DeviceInfo    // protocolType, deviceId, name, type, online, endpointIds, ...
dm_client::EndpointInfo  // endpointId, name, exposes[]
dm_client::ExposeInfo    // type, property, access(R=0x01/W=0x02/S=0x04), attributes
dm_client::StateMap      // map<string, variant<bool, int32_t, double, string>>

// JiviAgent.h
NLUIntent   // UNKNOWN / TURN_ON / TURN_OFF / TURN_TOGGLE / SET_VALUE / QUERY_STATE
NLUEntity   // deviceName, property, value(optional)
NLUResult   // intent, entity, confidence
```

---

## 개발 현황

| 단계 | 상태 |
|------|------|
| 0. 기기 정보 파싱 인프라 | ✅ 완료 (Python 검증 + C++ 전환 + 실기기 검증) |
| 1. NLU 분석 엔진 | ✅ 룰 기반 구현 완료 (ML 모델 연동은 후순위) |
| 2. 기기 제어 액션 실행 | ✅ 구현 완료 (단일/다중 기기 처리, end-to-end 검증) |
| 3. D-Bus 시그널 핸들러 | ⬜ 미시작 (다음 작업) |
| 4. 설정/환경 관리 | ⬜ 미시작 |

### 최근 변경 사항 (세션 7, 2026-03-08)
- **다중 기기 처리**: `FindDevicesByName()` → 매칭 기기가 2개 이상이면 `MISSING_ARGUMENT(104)` 반환 + 후보 목록 로그
- **페어링 커맨드**: `test-jivi-agent` 대화형 모드에 `p` 추가 → Zigbee `StartPairing/StopPairing` (카운트다운 실시간 출력)
- **빌드 환경**: C++20 표준 통일 (`jivi-agent`, `devicemanager` 모두)

자세한 내용 → [`TODO.md`](./TODO.md)
