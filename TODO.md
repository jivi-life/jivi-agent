# NLU-Agent 개선 작업 TODO

> 이 파일은 작업 진행 상황을 세션 간에 유지하기 위한 WBS/TODO 관리 파일입니다.
> 작업 완료 시 `[x]`, 진행 중이면 `[~]`, 미시작이면 `[ ]`로 표시합니다.
> 마지막 업데이트: 2026-02-19 (세션 2 - DeviceInfo/EndpointInfo 파싱 구현 및 검증 완료)

---

## 현재 브랜치: `poc`

---

## 전체 구조 요약

```
NLU-Agent 개선
├── 0. 기기 정보 파싱 인프라 [완료 - Smart Plug]
├── 1. NLU 분석 엔진 연동
├── 2. 기기 제어 액션 실행
├── 3. DBus 시그널 핸들러 구현
├── 4. 설정/환경 관리
└── 5. 테스트 및 검증
```

---

## 0. 기기 정보 파싱 인프라 [Smart Plug 완료]

> 플랜 파일: `~/.cursor/plans/deviceinfo_파싱_함수_1e7f3015.plan.md`

### 확인된 DBus API (실제 테스트로 검증 완료)

| 경로 | 메서드 | 반환 |
|------|--------|------|
| `/com/jivi/DeviceManager` | `GetDeviceIdPathList()` | `a{ss}` deviceId→path |
| `/com/jivi/DeviceManager/Device/{id}` | `GetInfo()` | JSON |
| `/com/jivi/DeviceManager/Device/{id}` | `GetEndpointIdPathList()` | `a{ss}` epId→path |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `GetInfo()` | JSON (exposes 포함) |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `GetState()` | JSON (현재 상태값) |
| `/com/jivi/DeviceManager/Device/{id}/{epId}` | `SetState()` | - (제어용, 미사용) |

> `GetDeviceIdNameList`, `GetDeviceState` 는 Manager에 존재하지 않음 (확인 완료)

### 구현 파일 (`nlu-agent/python/`)

```
python/
├── requirements.txt       pydbus
├── README.md
├── dbus_client.py         get_device_id_path_list, get_device_info,
│                          get_endpoint_info, get_endpoint_state
├── test_parse.py          테스트/디버그 스크립트
└── device/
    ├── expose_item.py     ExposeItem dataclass (binary/numeric/enum 구현)
    ├── device_info.py     DeviceInfo dataclass + from_json()
    └── endpoint_info.py   EndpointInfo + from_json() + 헬퍼 메서드
```

### 0.3 구현 완료 항목

- [x] binary expose 파싱 (`value_on`/`value_off` bool/string 정규화)
- [x] numeric expose 파싱 (unit, value_min/max/step 옵셔널)
- [x] enum expose 파싱 (values 배열)
- [x] `DeviceInfo.endpoint_paths` - GetEndpointIdPathList 결과 포함
- [x] `get_endpoint_state()` - Endpoint.GetState() 현재 상태 조회
- [x] `test_parse.py` - 기기 상태/exposes 출력 스크립트

### 0.4 후순위 (다음 기기 추가 시)

- [ ] composite expose 파싱 (Light `level_config` 등)
- [ ] container flatten (Fan: `type:"fan"` → features 펼치기)
- [ ] Light 기기 검증

---

## [중요] Zigbee/Matter 엔드포인트 아키텍처 주의사항

> 다음 세션에서도 반드시 숙지하고 작업할 것.

### 엔드포인트는 기기마다, 프로토콜마다 다르다

**엔드포인트 구조 예시 (실제 데이터 기준):**

```
Smart Plug (0x70b3d52b6005b65d, Zigbee)
├── _config   ← 보정/설정값 (write-only numeric 위주)
│   exposes: current_calibration, energy_calibration, state_action(binary)...
└── _global   ← 실제 제어/모니터링 (binary + numeric + enum 혼재)
    exposes: state(binary ON/OFF), child_lock(binary), countdown(numeric),
             current/power/voltage/energy(numeric, read-only), indicator_mode(enum)...
```

**중요한 사실들:**

1. **엔드포인트 ID는 기기마다 다르다**
   - Zigbee2MQTT 기반: `_config`, `_global`, `1`, `2` 등 다양
   - Matter: 번호형 (`0`, `1`, `2`...), `0`은 root endpoint
   - 멀티 스위치: `1`, `2`, `3` 각각 다른 스위치 채널

2. **같은 property가 여러 엔드포인트에 있을 수 있다**
   - `state` binary가 ep1, ep2 모두에 있는 경우 (2구 스위치)
   - NLU에서 "1번 스위치 켜줘" 같은 명령 처리 시 구분 필요

3. **exposes 배열 구조가 기기마다 다르다 (중요!)**

   **구조 A - Flat** (Smart Plug, 센서류):
   ```
   exposes: [ binary, numeric, enum ... ]
   ```
   **구조 B - Container** (Fan, Light, Lock 등):
   ```
   exposes: [ { type:"fan", features: [binary, enum] } ]
   ```
   → flatten 처리: container wrapper 버리고 features 펼침

   **구조 C - Composite** (Light의 level_config 등):
   ```
   features 안에: { type:"composite", property:"level_config", features:[numeric, numeric] }
   ```
   → **flatten 금지**: 중첩 오브젝트로 SET하기 때문에 그룹 유지 필요
   → `ExposeItem.sub_features`에 저장

   **구분 로직**: `LEAF_TYPES = {"binary","numeric","enum","composite","text","list"}`
   - type이 LEAF_TYPES에 없으면 → container → flatten
   - type == "composite" → sub_features 유지

4. **expose type별 특성:**
   - `binary`: on/off 제어. `value_on`/`value_off`가 string 또는 bool 혼재
     - `state_action`: `value_on: true` (bool)
     - `state`: `value_on: "ON"` (string)
     - `child_lock`: `value_on: "LOCK"` (string, 도메인 특화)
     - `fan_state`: `value_on: "ON"` (fan container 내부)
   - `numeric`: 센서 값(read-only) 또는 설정값(writable). `unit` 필수 확인
     - `access=1` → 읽기 전용 (current, power, voltage)
     - `access=2/7` → 쓰기 가능 (countdown, calibration 값)
   - `enum`: 선택지 제한 (`values[]` 배열). `indicator_mode`, `fan_mode` 등

5. **access 비트 플래그로 제어 가능 여부 판단:**
   - `access & 2 != 0` → NLU가 제어 명령을 보낼 수 있는 항목
   - `access & 1 != 0` → 상태 읽기 가능 (모니터링)
   - `access & 4 != 0` → 상태 변경 구독 가능

6. **NLU가 제어할 수 있는 expose 찾는 전략:**
   - 모든 엔드포인트의 exposes를 탐색
   - `IsWritable()` == true인 expose 중 NLU intent에 매핑
   - binary writable → on/off 제어
   - `_config` 엔드포인트는 일반적으로 설정용, `_global` 또는 번호형이 제어용

---

## 1. NLU 분석 엔진 연동

### 1.1 엔진 선택 및 설계
- [ ] NLU 엔진 방식 결정 (로컬 룰 기반 / 외부 API / 경량 ML 모델)
- [ ] `AnalyzeText()` 입출력 데이터 구조 설계 (의도(intent), 개체(entity) 등)
- [ ] 분석 결과 구조체/클래스 정의 (`NLUResult` 등)

### 1.2 엔진 초기화
- [ ] `InitializeNLUEngine()` 구현 (`src/NLUAgent.cpp:69`)
  - 현재 상태: TODO 플레이스홀더만 존재
- [ ] 엔진 설정 파일 로드 연동

### 1.3 텍스트 분석 구현
- [ ] `AnalyzeText(text)` 구현 (`src/NLUAgent.cpp:77`)
  - 현재 상태: TODO 플레이스홀더만 존재
  - 입력: 발화 텍스트 (string)
  - 출력: 분석 결과 (intent, entity 등)
- [ ] 한국어 처리 고려 (형태소 분석 등 필요 여부 검토)

---

## 2. 기기 제어 액션 실행

### 2.1 액션 매핑 설계
- [ ] intent → DeviceManager 메서드 매핑 테이블 설계
- [ ] 지원할 액션 목록 정의
  - 예: 켜기/끄기, 밝기 조절, 이름 변경 등

### 2.2 액션 실행 구현
- [ ] `ExecuteAction(result)` 구현 (`src/NLUAgent.cpp:122`)
  - 현재 상태: TODO 플레이스홀더만 존재
- [ ] `CallDeviceManagerMethod()` 구현 (`src/NLUAgent.cpp:89`)
  - 현재 상태: TODO 플레이스홀더만 존재

### 2.3 DBus 클라이언트 메서드 활용
- [x] `GetDeviceIdNameList()` - 기기 목록 조회 (구현 완료, 동작 확인)
- [ ] `RequestSetDevice()` - 기기 제어 실제 사용 연동
- [ ] `RequestSetDeviceName()` - 기기 이름 변경 실제 사용 연동
- [ ] `GetDeviceState()` - 기기 상태 조회 실제 사용 연동

---

## 3. DBus 시그널 핸들러 구현

### 3.1 DeviceManager 시그널 (`src/dbus/DBusSignalReceiver.cpp`)
- [ ] `OnDeviceAdded` 핸들러 구현 (line 63) - 기기 추가 시 처리
- [ ] `OnDeviceRemoved` 핸들러 구현 (line 71) - 기기 제거 시 처리
- [ ] `OnDeviceRenamed` 핸들러 구현 (line 80) - 기기 이름 변경 시 처리
- [ ] `OnDeviceStateNotify` 핸들러 구현 (line 89) - 기기 상태 알림 처리
- [ ] `OnDeviceStateChanged` 핸들러 구현 (line 98) - 기기 상태 변경 처리
- [ ] `OnZigbeeStateChanged` 핸들러 구현 (line 106) - Zigbee 상태 변경 처리
- [ ] `OnMatterStateChanged` 핸들러 구현 (line 114) - Matter 상태 변경 처리

### 3.2 AutomationService 시그널 (`src/dbus/DBusSignalReceiver.cpp`)
- [ ] `OnRuleAdded` 핸들러 구현 (line 126)
- [ ] `OnRuleUpdated` 핸들러 구현 (line 134)
- [ ] `OnRuleDeleted` 핸들러 구현 (line 142)
- [ ] `OnRuleExecuted` 핸들러 구현 (line 151)
- [ ] `OnRequestResult` 핸들러 구현 (line 160)

### 3.3 NLUAgent 시그널 발신 (`src/dbus/DBusSignalEmitter`)
- [ ] 발신할 시그널 목록 정의 (현재 미정의)
  - 예: `UtteranceProcessed`, `ActionExecuted` 등
- [ ] XML 인터페이스 정의 업데이트 (`src/dbus/xml/NLUAgent_DBus_Signal.xml`)
- [ ] gdbus-codegen 재생성 및 구현

---

## 4. 설정/환경 관리

- [ ] 설정 파일 형식 결정 (JSON / INI / YAML)
- [ ] 설정 파일 로드 구현
  - NLU 엔진 설정
  - DBus 연결 설정
  - 로그 레벨 설정
- [ ] 환경 변수 또는 설정 파일 경로 처리

---

## 5. 테스트 및 검증

- [x] DBus 기본 인프라 동작 확인 (`scripts/test_run.sh`)
- [x] `GetDeviceIdNameList()` 동작 확인
- [ ] `ProcessUtterance()` end-to-end 테스트 (NLU → 기기 제어)
- [ ] 시그널 수신 동작 테스트
- [ ] 엣지 케이스 처리 (빈 발화, 미인식 명령 등)

---

## 다음에 시작할 작업

> 세션 시작 시 이 섹션을 먼저 확인하세요.

**현재 다음 작업**: `2. 기기 제어 액션 실행` - NLU 입력 → expose 매핑 → SetState 호출
- 파싱 인프라 완성됨. 이제 "myPlug 켜줘" 같은 발화를 받아 실제 제어하는 로직 필요.
- Endpoint.SetState() 메서드 확인됨 (python/dbus_client.py에 추가 필요)
- 플랜 파일: `~/.cursor/plans/deviceinfo_파싱_함수_1e7f3015.plan.md`

**세션 2 종료 시점 요약 (2026-02-19)**
- Smart Plug DBus 파싱 전체 완료 및 실동작 검증
- `state: ON/OFF` 실시간 조회 확인
- 다음 세션: NLU 텍스트 → 기기 제어 액션 연결

---

## 참고 사항

- 빌드: `./scripts/build.sh [Debug|Release]`
- 테스트: `./scripts/test_run.sh`
- DBus 서비스명: `com.jivi.NLUAgent`
- DBus 오브젝트 경로: `/com/jivi/NLUAgent`
- DeviceManager DBus: `com.jivi.DeviceManager`
