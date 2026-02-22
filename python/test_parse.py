#!/usr/bin/env python3
"""Smart Plug DBus 파싱 테스트 스크립트.

실행:
    cd /home/sohee/gits/nlu-agent/python
    python3 test_parse.py

    # 특정 기기 ID 지정:
    python3 test_parse.py 0x70b3d52b6005b65d
"""

import sys

from dbus_client import DbusClient


def print_separator(title: str):
    print(f"\n{'='*60}")
    print(f"  {title}")
    print('='*60)


def print_device_info(info):
    print_separator("DeviceInfo")
    print(f"  device_id      : {info.device_id}")
    print(f"  name           : {info.name}")
    print(f"  description    : {info.description}")
    print(f"  model          : {info.model}")
    print(f"  vendor         : {info.vendor}")
    print(f"  protocol_type  : {info.protocol_type}")
    print(f"  type           : {info.type}")
    print(f"  power_source   : {info.power_source}")
    print(f"  endpoint_ids   : {info.endpoint_ids}")
    print(f"  interview_done : {info.interview_completed}")
    print(f"  supports_ota   : {info.supports_ota}")
    print(f"\n  endpoint_paths :")
    for ep_id, ep_path in info.endpoint_paths.items():
        print(f"    {ep_id:10} → {ep_path}")


def print_device_state(state: dict, endpoint_info):
    """현재 상태 값을 expose 정보와 매핑해서 출력."""
    print_separator("현재 기기 상태")
    if not state:
        print("  상태 정보를 가져올 수 없습니다.")
        return

    expose_map = {}
    if endpoint_info:
        expose_map = {e.property: e for e in endpoint_info.exposes}

    for key, value in state.items():
        expose = expose_map.get(key)
        if expose and expose.is_numeric() and expose.unit:
            print(f"  {key:<25} : {value} {expose.unit}")
        else:
            print(f"  {key:<25} : {value}")


def print_endpoint_info(ep):
    print_separator(f"EndpointInfo: {ep.endpoint_id}")
    print(f"  device_id    : {ep.device_id}")
    print(f"  endpoint_id  : {ep.endpoint_id}")
    print(f"  dbus_path    : {ep.dbus_path}")
    print(f"  exposes ({len(ep.exposes)}):")

    for e in ep.exposes:
        access_str = ""
        if e.is_readable():     access_str += "R"
        if e.is_writable():     access_str += "W"
        if e.is_subscribable(): access_str += "S"

        if e.is_binary():
            extra = f"on={e.value_on!r}, off={e.value_off!r}"
            if e.value_toggle:
                extra += f", toggle={e.value_toggle!r}"
        elif e.is_numeric():
            extra = f"unit={e.unit!r}"
            if e.value_min or e.value_max:
                extra += f", range=[{e.value_min}, {e.value_max}]"
            if e.value_step:
                extra += f", step={e.value_step}"
        elif e.is_enum():
            extra = f"values={e.values}"
        elif e.is_composite():
            extra = f"sub_features={len(e.sub_features)}"
        else:
            extra = ""

        category = f" [{e.category}]" if e.category else ""
        print(f"    [{e.type:9}][{access_str:3}] {e.property:<30} {extra}{category}")

    writable = ep.get_writable_exposes()
    print(f"\n  제어 가능한 expose ({len(writable)}):")
    for e in writable:
        print(f"    {e.property} ({e.type})")


def main():
    client = DbusClient()

    print_separator("기기 목록 조회")
    id_path_map = client.get_device_id_path_list()

    if not id_path_map:
        print("  등록된 기기가 없습니다.")
        return

    for dev_id, path in id_path_map.items():
        print(f"  {dev_id}  →  {path}")

    # 대상 기기 결정 (인자로 받거나 첫 번째 기기)
    if len(sys.argv) > 1:
        target_id = sys.argv[1]
        if target_id not in id_path_map:
            print(f"\n오류: 기기 ID '{target_id}'를 찾을 수 없습니다.")
            return
    else:
        target_id = next(iter(id_path_map))

    device_path = id_path_map[target_id]
    print(f"\n대상 기기: {target_id}")

    # DeviceInfo 파싱
    device_info = client.get_device_info(device_path)
    print_device_info(device_info)

    # _global 엔드포인트 파싱 (현재 상태 표시에 사용)
    global_ep = None
    if "_global" in device_info.endpoint_paths:
        global_ep = client.get_endpoint_info(device_info.endpoint_paths["_global"])

    # 현재 기기 상태 (_global 엔드포인트 기준)
    if global_ep:
        raw = client.get_endpoint_state(device_info.endpoint_paths["_global"])
        state = raw.get("state", {})
        print_device_state(state, global_ep)
    else:
        print_device_state({}, None)

    # 각 엔드포인트 exposes 상세
    for ep_id, ep_path in device_info.endpoint_paths.items():
        if ep_id == "_global" and global_ep:
            print_endpoint_info(global_ep)
        else:
            ep = client.get_endpoint_info(ep_path)
            print_endpoint_info(ep)


if __name__ == "__main__":
    main()
