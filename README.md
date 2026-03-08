# nlu-agent

사용자 음성인식(STT) 결과 텍스트를 수신하여 NLU 분석을 수행하고, 적절한 기기 제어 액션을 실행하는 에이전트 서비스입니다.

---

## 아키텍처

```
STT 서비스  ──(TranscriptionResult 시그널)──▶  NLUAgentService
                                                    │
                                              NLUAgent::ProcessUtterance()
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
| `shared-core` | 공통 D-Bus 클라이언트 라이브러리 | `dm_types.h`, `DeviceManagerClient`, `EndpointClient` 등 |
| `devicemanager` | 기기 제어 D-Bus 서비스 | `com.jivi.DeviceManager` |
| `jivi-stt` | 음성인식 D-Bus 서비스 | `com.jivi.STT` |
| `nlu-agent` | 본 레포. STT 수신 → NLU → 기기 제어 | `com.jivi.NLUAgent` |

> **주의**: shared-core 인터페이스 변경 시 nlu-agent도 함께 수정해야 합니다.
> 세션 시작 전 `cd ~/gits/shared-core && git log --oneline -5` 로 최신 커밋 확인 필수.

---

## 프로젝트 구조

```
nlu-agent/
├── src/
│   ├── main.cpp                    진입점 (SIGINT 대기 루프)
│   ├── NLUAgent.h/cpp              NLU 핵심 클래스
│   │                               - NLUIntent / NLUEntity / NLUResult 구조체
│   │                               - AnalyzeText()   : 룰 기반 intent/entity 추출
│   │                               - ExecuteAction() : 기기 조회 → SetState() 호출
│   └── NLUAgentService.h/cpp       서비스 조립 클래스
│                                   DeviceManagerClient + STTClient 보유
│                                   STT TranscriptionResult → ProcessUtterance() 연결
├── test/
│   └── test_nlu.cpp                독립 테스트 바이너리 (자동/대화형 발화 테스트)
│                                   - r: 기기 이름 변경 (SetDeviceName)
│                                   - i: 기기 정보 출력 (GetDeviceInfo)
├── python/                         D-Bus API 검증용 Python 스크립트 (참고용)
│   ├── dbus_client.py
│   ├── test_parse.py
│   └── device/
└── scripts/
    ├── build.sh                    전체 빌드
    └── test_run.sh                 (레거시, test-nlu 바이너리 사용 권장)
```

---

## 의존성

- `shared-core` 설치 경로: `/opt/jivi`
  - `libshared_core_client_devicemanager.so`
  - `libshared_core_client_stt.so`
  - 헤더: `/opt/jivi/include/shared_core/`
- `sdbus-c++` (`/opt/jivi`, C++20 필요)

> **주의**: shared-core와 devicemanager는 반드시 `/opt/jivi` 기준 **동일 버전** sdbus-c++로 빌드해야 합니다.

---

## 빌드

```bash
# 전체 빌드 (nlu-agent + test-nlu)
./scripts/build.sh

# 테스트 바이너리만 빌드
cmake -S . -B build
cmake --build build --target test-nlu
```

---

## 실행

```bash
# 서비스 실행
LD_LIBRARY_PATH=/opt/jivi/lib ./build/bin/nlu-agent

# 테스트 (자동 케이스 + 대화형 입력)
LD_LIBRARY_PATH=/opt/jivi/lib ./build/bin/test-nlu
# 대화형 모드 커맨드
#   r / rename : 기기 이름 변경 (SetDeviceName API 호출)
#   i / info   : 기기 정보 출력 (Device/Endpoint/Expose 전체)
#   q / quit   : 종료
```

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
2. `FindDeviceByName()` → `DeviceInfo.name` 부분 일치로 기기 탐색
3. `DeviceClient::GetEndpoints()` → `_global` endpoint 우선 선택
4. `EndpointClient::GetInfo()` → expose 목록에서 `property` 탐색 + access `0x02`(W) 확인
5. `EndpointClient::SetState(StateMap)` → 제어 실행

---

## D-Bus 인터페이스

### DeviceManager (사용)

| 경로 | 인터페이스 | 메서드 |
|------|-----------|--------|
| `/com/jivi/DeviceManager` | `com.jivi.DeviceManager` | `GetDeviceIdPathList()` |
| `/com/jivi/DeviceManager/Device/{id}` | `...Device` | `GetInfo()`, `GetEndpointIdPathList()` |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `...Endpoint` | `GetInfo()`, `GetState()`, `SetState(a{sv})` |

### STT (사용)

- 서비스명: `com.jivi.STT`
- 시그널: `TranscriptionResult(text: string)`

---

## 핵심 타입 (shared-core)

```cpp
// dm_types.h
dm_client::DeviceInfo    // protocolType, deviceId, name, type, online, endpointIds, ...
dm_client::EndpointInfo  // endpointId, name, exposes[]
dm_client::ExposeInfo    // type, property, access(R=0x01/W=0x02/S=0x04), attributes
dm_client::StateMap      // map<string, variant<bool, int32_t, double, string>>

// NLUAgent.h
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
| 2. 기기 제어 액션 실행 | ✅ 구현 완료, end-to-end 테스트 완료 |
| 3. D-Bus 시그널 핸들러 | ⬜ 미시작 |
| 4. 설정/환경 관리 | ⬜ 미시작 |

자세한 내용 → [`TODO.md`](./TODO.md)
