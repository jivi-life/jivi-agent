import json
from dataclasses import dataclass, field
from typing import List, Optional

from .expose_item import LEAF_TYPES, ExposeItem


def _to_str(v) -> str:
    """JSON의 bool/string 혼재 값을 string으로 정규화.
    true  → "True",  false → "False"
    "ON"  → "ON",    "LOCK" → "LOCK"
    """
    if v is None:
        return ""
    return str(v)


def _parse_expose(d: dict) -> ExposeItem:
    item = ExposeItem(
        type=d["type"],
        property=d.get("property", ""),
        label=d.get("label", ""),
        access=d.get("access", 0),
        description=d.get("description", ""),
        category=d.get("category", ""),
    )

    if item.type == "binary":
        item.value_on = _to_str(d.get("value_on"))
        item.value_off = _to_str(d.get("value_off"))
        item.value_toggle = _to_str(d.get("value_toggle", ""))

    elif item.type == "numeric":
        item.unit = d.get("unit", "")
        item.value_min = float(d["value_min"]) if "value_min" in d else 0.0
        item.value_max = float(d["value_max"]) if "value_max" in d else 0.0
        item.value_step = float(d["value_step"]) if "value_step" in d else 0.0

    elif item.type == "enum":
        item.values = d.get("values", [])

    elif item.type == "composite":
        # 후순위: Fan/Light 지원 시 구현
        item.sub_features = _flatten_exposes(d.get("features", []))

    return item


def _flatten_exposes(exposes_data: list) -> List[ExposeItem]:
    """세 가지 구조를 처리하여 ExposeItem 리스트로 반환.

    - Flat  : binary/numeric/enum → 직접 파싱
    - Container: fan/light/lock 등 (LEAF_TYPES 외) → features 재귀 flatten
    - Composite: type=="composite" → ExposeItem 유지, sub_features에 저장
    """
    result = []
    for item in exposes_data:
        item_type = item.get("type", "")
        if item_type not in LEAF_TYPES and "features" in item:
            result.extend(_flatten_exposes(item["features"]))
        else:
            result.append(_parse_expose(item))
    return result


@dataclass
class EndpointInfo:
    device_id: str
    endpoint_id: str
    name: str
    protocol_type: str
    dbus_path: str = ""     # get_endpoint_id_path_list() 결과로 채워짐
    exposes: List[ExposeItem] = field(default_factory=list)

    @staticmethod
    def from_json(json_str: str) -> "EndpointInfo":
        d = json.loads(json_str)
        ep = EndpointInfo(
            device_id=d["deviceId"],
            endpoint_id=d["endpointId"],
            name=d.get("name", ""),
            protocol_type=d.get("protocolType", ""),
        )
        ep.exposes = _flatten_exposes(d.get("exposes", []))
        return ep

    def find_binary_expose(self, property_name: str) -> Optional[ExposeItem]:
        """writable binary expose를 property 이름으로 탐색."""
        for e in self.exposes:
            if e.is_binary() and e.is_writable() and e.property == property_name:
                return e
        return None

    def get_writable_binary_exposes(self) -> List[ExposeItem]:
        """제어 가능한 모든 binary expose 반환 (NLU 의도 매핑용)."""
        return [e for e in self.exposes if e.is_binary() and e.is_writable()]

    def get_writable_exposes(self) -> List[ExposeItem]:
        """제어 가능한 모든 expose 반환 (binary + numeric + enum)."""
        return [e for e in self.exposes if e.is_writable()]
