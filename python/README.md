# NLU-Agent Python 모듈

DeviceManager DBus API를 호출하고 기기/엔드포인트 정보를 파싱하는 Python 모듈입니다.  
라즈베리파이 경량 동작을 목표로 하며, 표준 라이브러리(`json`, `dataclasses`)와 `pydbus` 만 사용합니다.

---

## 디렉토리 구조

```
python/
├── requirements.txt
├── dbus_client.py          # DBus 클라이언트 (pydbus 캡슐화)
└── device/
    ├── __init__.py
    ├── expose_item.py      # ExposeItem dataclass
    ├── device_info.py      # DeviceInfo dataclass
    └── endpoint_info.py    # EndpointInfo dataclass + exposes 파싱
```

---

## 설치

```bash
pip install -r requirements.txt
```

---

## DBus 계층 구조

```
com.jivi.DeviceManager
├── /com/jivi/DeviceManager                          ← Manager
│   ├── GetDeviceIdPathList()  → {deviceId: dbusPath}
│   └── GetDeviceIdNameList()  → {deviceId: name}
│
└── /com/jivi/DeviceManager/Device/{deviceId}        ← Device
    ├── GetInfo()              → DeviceInfo (JSON)
    ├── GetEndpointIdPathList() → {endpointId: dbusPath}
    │
    └── /com/jivi/DeviceManager/Device/{deviceId}/{endpointId}  ← Endpoint
        └── GetInfo()          → EndpointInfo + exposes (JSON)
```

---

## 데이터 클래스

### `DeviceInfo`

`Device.GetInfo()` + `Device.GetEndpointIdPathList()` 응답을 합친 객체.

| 필드 | 타입 | 설명 |
|------|------|------|
| `device_id` | `str` | 기기 고유 ID (예: `"0x70b3d52b6005b65d"`) |
| `name` | `str` | 기기 이름 (예: `"myPlug"`) |
| `description` | `str` | 기기 설명 |
| `model` | `str` | 모델명 |
| `vendor` | `str` | 제조사 |
| `protocol_type` | `str` | `"Zigbee"` \| `"Matter"` |
| `type` | `str` | `"Router"` \| `"EndDevice"` |
| `power_source` | `str` | 전원 방식 |
| `endpoint_ids` | `List[str]` | 엔드포인트 ID 목록 (예: `["_config", "_global"]`) |
| `endpoint_paths` | `Dict[str, str]` | 엔드포인트 ID → DBus 경로 맵 |
| `interview_completed` | `bool` | 인터뷰 완료 여부 |
| `interviewing` | `bool` | 인터뷰 진행 중 여부 |
| `supports_ota` | `bool` | OTA 업데이트 지원 여부 |

### `EndpointInfo`

`Endpoint.GetInfo()` 응답을 파싱한 객체. `exposes` 리스트 포함.

| 필드 | 타입 | 설명 |
|------|------|------|
| `device_id` | `str` | 부모 기기 ID |
| `endpoint_id` | `str` | 엔드포인트 ID (예: `"_global"`) |
| `name` | `str` | 기기 이름 |
| `protocol_type` | `str` | `"Zigbee"` \| `"Matter"` |
| `dbus_path` | `str` | 이 엔드포인트의 DBus 경로 |
| `exposes` | `List[ExposeItem]` | 제어/모니터링 가능한 속성 목록 |

### `ExposeItem`

엔드포인트가 노출하는 개별 속성. `type`에 따라 유효한 필드가 다릅니다.

| 필드 | 타입 | 해당 type |
|------|------|---------|
| `type` | `str` | 공통 (`"binary"` \| `"numeric"` \| `"enum"` \| `"composite"`) |
| `property` | `str` | 공통 (예: `"state"`, `"power"`) |
| `label` | `str` | 공통 |
| `access` | `int` | 공통 (비트 플래그: `1`=read, `2`=write, `4`=subscribe) |
| `description` | `str` | 공통 |
| `category` | `str` | 공통 (예: `"diagnostic"`) |
| `value_on` | `str` | `binary` (bool/string → str 정규화) |
| `value_off` | `str` | `binary` |
| `value_toggle` | `str` | `binary` (없으면 `""`) |
| `unit` | `str` | `numeric` |
| `value_min` | `float` | `numeric` |
| `value_max` | `float` | `numeric` |
| `value_step` | `float` | `numeric` |
| `values` | `List[str]` | `enum` |
| `sub_features` | `List[ExposeItem]` | `composite` (후순위) |

**헬퍼 메서드**: `is_readable()`, `is_writable()`, `is_subscribable()`, `is_binary()`, `is_numeric()`, `is_enum()`

---

## 사용 예시

```python
from dbus_client import DbusClient

client = DbusClient()

# 1. 기기 목록 조회
id_path_map = client.get_device_id_path_list()
# {"0x70b3d52b6005b65d": "/com/jivi/DeviceManager/Device/0x70b3d52b6005b65d"}

# 2. 기기 정보 조회 (endpoint_paths까지 포함)
device_path = id_path_map["0x70b3d52b6005b65d"]
device_info = client.get_device_info(device_path)
print(device_info.name)          # "myPlug"
print(device_info.endpoint_paths)
# {"_config": "/com/.../Device/0x.../_config", "_global": "..."}

# 3. 엔드포인트 exposes 파싱
ep = client.get_endpoint_info(device_info.endpoint_paths["_global"])

# 제어 가능한 모든 expose 출력
for expose in ep.get_writable_exposes():
    print(f"[{expose.type}] {expose.property}")

# binary on/off 제어용 expose 찾기
state = ep.find_binary_expose("state")
print(state.value_on)     # "ON"
print(state.value_off)    # "OFF"
print(state.value_toggle) # "TOGGLE"
```

---

## exposes 구조 참고

기기 종류에 따라 `exposes` 배열 구조가 다릅니다.

| 구조 | 기기 예시 | 처리 방식 |
|------|---------|---------|
| Flat | Smart Plug, 센서 | 직접 파싱 |
| Container | Fan, Light, Lock | `features` 자동 flatten |
| Composite | Light `level_config` | `sub_features`에 저장 (후순위) |

---

## 구현 현황

| 기능 | 상태 |
|------|------|
| binary expose 파싱 | 완료 |
| numeric expose 파싱 | 완료 |
| enum expose 파싱 | 완료 |
| container flatten (Fan/Light) | 후순위 |
| composite sub_features (Light) | 후순위 |
