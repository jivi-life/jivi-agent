# NLU-agent

사용자 음성인식 TEXT를 받아 NLU 분석을 수행하고, 적절한 디바이스 제어 기능을 호출하는 에이전트입니다.

---

## 관련 레포지토리

| 레포 | 역할 | 비고 |
|------|------|------|
| `shared-core` | 공통 D-Bus 클라이언트 라이브러리 | `dm_types.h`, `DeviceManagerClient`, `EndpointClient` 등 |
| `devicemanager` | 기기 제어 D-Bus 서비스 | `com.jivi.DeviceManager` |
| `nlu-agent` | 본 레포. STT 결과 수신 → NLU → 기기 제어 | `com.jivi.NLUAgent` |

> **작업 시 주의**: nlu-agent는 shared-core의 클라이언트 라이브러리(`libshared_core_client_devicemanager`, `libshared_core_client_stt`)를 링크하여 사용합니다.
> shared-core 인터페이스 변경이 필요한 경우 해당 레포를 함께 수정해야 합니다.

---

## 프로젝트 구조

```
nlu-agent/
├── src/
│   ├── main.cpp                    진입점 (SIGINT 대기 루프)
│   ├── NLUAgent.h/cpp              NLU 핵심 클래스 (ProcessUtterance)
│   └── dbus/
│       └── NLUAgentService.h/cpp   D-Bus 서비스 래퍼
│                                   DeviceManagerClient + STTClient 보유
├── python/                         D-Bus API 검증용 Python 스크립트
│   ├── dbus_client.py              pydbus 기반 DeviceManager 호출 래퍼
│   ├── test_parse.py               기기/endpoint/expose 출력 테스트
│   └── device/
│       ├── device_info.py          DeviceInfo dataclass (from_dbus)
│       ├── endpoint_info.py        EndpointInfo dataclass (from_dbus)
│       └── expose_item.py          ExposeItem dataclass
└── scripts/
    ├── build.sh
    └── test_run.sh
```

---

## 의존성

- `sdbus-c++`
- `shared-core` (설치 경로: `/opt/jivi-test`)
  - `libshared_core_client_devicemanager.so`
  - `libshared_core_client_stt.so`
  - 헤더: `/opt/jivi-test/include/shared_core/`

---

## 빌드

```bash
./scripts/build.sh [Debug|Release]
```

---

## D-Bus 인터페이스

### NLUAgent (제공)
- 서비스명: `com.jivi.NLUAgent`
- 객체 경로: `/com/jivi/NLUAgent`
- 메서드: `ProcessUtterance(text: string) → resultCode: int`

### DeviceManager (사용)
- 서비스명: `com.jivi.DeviceManager`
- 주요 메서드: `GetDeviceIdPathList`, `Device.GetInfo`, `Endpoint.GetInfo`, `Endpoint.GetState`, `Endpoint.SetState`

---

## 핵심 타입 (shared-core dm_types.h)

```cpp
dm_client::DeviceInfo      // protocolType, deviceId, name, type, description, model, vendor, ...
dm_client::EndpointInfo    // protocolType, deviceId, endpointId, name, exposes[]
dm_client::ExposeInfo      // type, property, label, description, access, attributes
dm_client::StateMap        // map<string, variant<bool, int32_t, double, string>>
```

---

## 현재 진행 상태

| 단계 | 상태 |
|------|------|
| 0. 기기 정보 파싱 인프라 | ✅ 완료 (Python 검증 + C++ 구조 전환) |
| 1. NLU 분석 엔진 연동 | ⬜ 미시작 |
| 2. 기기 제어 액션 실행 | ⬜ 미시작 → **다음 작업** |
| 3. D-Bus 시그널 핸들러 | ⬜ 미시작 |
| 4. 설정/환경 관리 | ⬜ 미시작 |

자세한 내용 → `TODO.md` 참조
