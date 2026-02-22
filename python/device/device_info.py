import json
from dataclasses import dataclass, field
from typing import Dict, List


@dataclass
class DeviceInfo:
    device_id: str
    name: str
    description: str = ""
    model: str = ""
    vendor: str = ""
    protocol_type: str = ""     # "Zigbee" | "Matter"
    type: str = ""              # "Router" | "EndDevice"
    power_source: str = ""
    endpoint_ids: List[str] = field(default_factory=list)
    endpoint_paths: Dict[str, str] = field(default_factory=dict)
    # endpoint_paths: GetEndpointIdPathList() 호출 후 채워짐
    # {"_config": "/com/jivi/DeviceManager/Device/0x.../_config", "_global": "..."}
    interview_completed: bool = False
    interviewing: bool = False
    supports_ota: bool = False

    @staticmethod
    def from_json(json_str: str) -> "DeviceInfo":
        d = json.loads(json_str)
        return DeviceInfo(
            device_id=d["deviceId"],
            name=d.get("name", ""),
            description=d.get("description", ""),
            model=d.get("model", ""),
            vendor=d.get("vendor", ""),
            protocol_type=d.get("protocolType", ""),
            type=d.get("type", ""),
            power_source=d.get("powerSource", ""),
            endpoint_ids=d.get("endpointIds", []),
            interview_completed=d.get("interviewCompleted", False),
            interviewing=d.get("interviewing", False),
            supports_ota=d.get("supports_ota", False),
        )
