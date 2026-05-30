#!/usr/bin/env python3
"""
LLM 서버 연결 및 Tool Calling 테스트
실행: python3 test/test_llm.py
"""

import json
import requests

BASE_URL = "http://jivi-life.com:8094"
API_KEY  = "jivi-infer"
MODEL    = "Gemma4-E2B"

HEADERS = {
    "Content-Type": "application/json",
    "Authorization": f"Bearer {API_KEY}",
}

def ok(msg):   print(f"  [OK] {msg}")
def fail(msg): print(f"  [FAIL] {msg}")
def step(msg): print(f"\n{'='*50}\n{msg}\n{'='*50}")


# ─── Test 1: Health Check ─────────────────────────────

step("Test 1: Health Check")
try:
    r = requests.get(f"{BASE_URL}/health", timeout=5)
    if r.status_code == 200:
        ok(f"status={r.status_code}  body={r.text.strip()}")
    else:
        fail(f"status={r.status_code}")
except Exception as e:
    fail(str(e))


# ─── Test 2: 기본 한국어 채팅 ──────────────────────────

step("Test 2: 기본 한국어 채팅")
try:
    payload = {
        "model": MODEL,
        "messages": [
            {"role": "user", "content": "안녕, 넌 뭘 할 수 있어?"}
        ],
        "max_tokens": 128,
    }
    r = requests.post(f"{BASE_URL}/v1/chat/completions", headers=HEADERS, json=payload, timeout=30)
    r.raise_for_status()
    content = r.json()["choices"][0]["message"]["content"]
    ok(f"응답: {content[:100]}...")
except Exception as e:
    fail(str(e))


# ─── Test 3: Tool Calling ─────────────────────────────

step("Test 3: Tool Calling — '거실에 있는 조명을 꺼줘'")

TOOLS = [
    {
        "type": "function",
        "function": {
            "name": "query_devices",
            "description": "위치나 이름으로 스마트홈 디바이스 목록을 조회합니다.",
            "parameters": {
                "type": "object",
                "properties": {
                    "location": {"type": "string", "description": "조회할 위치 이름 (예: 거실, 침실)"},
                    "name":     {"type": "string", "description": "디바이스 이름 검색어"},
                },
            },
        },
    },
    {
        "type": "function",
        "function": {
            "name": "control_device",
            "description": "스마트홈 디바이스를 제어합니다 (켜기/끄기/값 설정).",
            "parameters": {
                "type": "object",
                "required": ["device_id", "endpoint_id", "state"],
                "properties": {
                    "device_id":   {"type": "string", "description": "디바이스 ID"},
                    "endpoint_id": {"type": "string", "description": "엔드포인트 ID"},
                    "state":       {"type": "object", "description": "설정할 상태 (예: {\"state\": \"OFF\"})"},
                },
            },
        },
    },
]

SYSTEM_PROMPT = (
    "당신은 스마트홈 AI 어시스턴트입니다. "
    "사용자의 요청을 이해하고 적절한 도구를 사용하여 디바이스를 제어하세요. "
    "도구 호출 결과를 바탕으로 자연스럽게 답변하세요."
)

messages = [
    {"role": "system", "content": SYSTEM_PROMPT},
    {"role": "user",   "content": "거실에 있는 조명을 꺼줘"},
]

try:
    round_num = 0
    while True:
        round_num += 1
        print(f"\n  [Round {round_num}] LLM 호출 중...")

        payload = {
            "model": MODEL,
            "messages": messages,
            "tools": TOOLS,
            "max_tokens": 512,
        }
        r = requests.post(f"{BASE_URL}/v1/chat/completions", headers=HEADERS, json=payload, timeout=30)
        r.raise_for_status()

        resp    = r.json()
        choice  = resp["choices"][0]
        message = choice["message"]
        reason  = choice["finish_reason"]

        print(f"  [Raw] finish_reason={reason}  message={json.dumps(message, ensure_ascii=False)[:200]}")
        messages.append(message)

        # tool_calls 응답
        if reason == "tool_calls" or message.get("tool_calls"):
            for tc in message["tool_calls"]:
                fn   = tc["function"]["name"]
                args = json.loads(tc["function"]["arguments"])
                print(f"  [Tool] {fn}({args})")

                # 모의 툴 실행 결과
                if fn == "query_devices":
                    result = json.dumps([
                        {"device_id": "dev_001", "name": "거실 조명", "endpoint_id": "_global",
                         "location": "거실", "state": {"state": "ON"}}
                    ], ensure_ascii=False)
                elif fn == "control_device":
                    result = json.dumps({"success": True, "message": "상태가 변경되었습니다."}, ensure_ascii=False)
                else:
                    result = json.dumps({"error": "unknown tool"})

                print(f"  [Tool Result] {result}")
                messages.append({
                    "role":         "tool",
                    "tool_call_id": tc["id"],
                    "content":      result,
                })

        # 최종 텍스트 응답
        elif message.get("content"):
            ok(f"최종 응답: {message['content']}")
            break

        else:
            fail(f"예상치 못한 finish_reason: {reason}")
            break

        if round_num >= 5:
            fail("루프 5회 초과 — 강제 종료")
            break

except Exception as e:
    fail(str(e))

print("\n완료")
