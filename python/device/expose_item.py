from __future__ import annotations

from dataclasses import dataclass, field
from typing import List

# type이 LEAF_TYPES에 없으면 fan/light/lock 같은 container → features를 flatten
LEAF_TYPES = {"binary", "numeric", "enum", "composite", "text", "list"}


@dataclass
class ExposeItem:
    type: str       # "binary" | "numeric" | "enum" | "composite"
    property: str   # "state" | "power" | "indicator_mode" | "level_config" ...
    label: str
    access: int     # 비트 플래그: 1=read, 2=write, 4=subscribe

    description: str = ""
    category: str = ""      # "diagnostic" 등, 없으면 빈 문자열

    # binary 전용
    value_on: str = ""      # bool/string 모두 str로 정규화 ("ON", "LOCK", "True" 등)
    value_off: str = ""
    value_toggle: str = ""  # 없으면 빈 문자열

    # numeric 전용
    unit: str = ""
    value_min: float = 0.0
    value_max: float = 0.0
    value_step: float = 0.0

    # enum 전용
    values: List[str] = field(default_factory=list)

    # composite 전용 (후순위 - Fan/Light 지원 시 사용)
    sub_features: List[ExposeItem] = field(default_factory=list)

    def is_readable(self) -> bool:
        return bool(self.access & 1)

    def is_writable(self) -> bool:
        return bool(self.access & 2)

    def is_subscribable(self) -> bool:
        return bool(self.access & 4)

    def is_binary(self) -> bool:
        return self.type == "binary"

    def is_numeric(self) -> bool:
        return self.type == "numeric"

    def is_enum(self) -> bool:
        return self.type == "enum"

    def is_composite(self) -> bool:
        return self.type == "composite"
