import json

from pydbus import SessionBus

from device.device_info import DeviceInfo
from device.endpoint_info import EndpointInfo

MANAGER_BUS = "com.jivi.DeviceManager"
MANAGER_PATH = "/com/jivi/DeviceManager"


class DbusClient:
    def __init__(self):
        self._bus = SessionBus()

    def _proxy(self, path: str):
        return self._bus.get(MANAGER_BUS, path)

    def get_device_id_path_list(self) -> dict:
        """deviceId → DBus 오브젝트 경로 맵 반환."""
        return dict(self._proxy(MANAGER_PATH).GetDeviceIdPathList())

    def get_endpoint_state(self, endpoint_path: str) -> dict:
        """Endpoint.GetState() 호출. 현재 상태 값을 dict로 반환. 실패 시 빈 dict.
        응답 예: {"deviceId":..., "endpointId":..., "lastSeen":..., "state": {...}}
        """
        try:
            json_str = self._proxy(endpoint_path).GetState()
            return json.loads(json_str) if json_str else {}
        except Exception:
            return {}

    def get_device_info(self, device_path: str) -> DeviceInfo:
        """Device.GetInfo + Device.GetEndpointIdPathList 를 합쳐 DeviceInfo 반환.
        endpoint_paths 필드까지 채워진 완성된 객체를 반환한다.
        """
        proxy = self._proxy(device_path)
        info = DeviceInfo.from_json(proxy.GetInfo())
        info.endpoint_paths = dict(proxy.GetEndpointIdPathList())
        return info

    def get_endpoint_info(self, endpoint_path: str) -> EndpointInfo:
        """Endpoint.GetInfo를 호출해 EndpointInfo(exposes 포함) 반환."""
        ep = EndpointInfo.from_json(self._proxy(endpoint_path).GetInfo())
        ep.dbus_path = endpoint_path
        return ep
