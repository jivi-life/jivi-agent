#!/usr/bin/env python3
"""간단한 LLM 요청 스크립트
사용: python3 test/ask.py "질문"
      python3 test/ask.py          # 대화형 모드
"""
import sys
import json
import requests

BASE_URL = "http://jivi-life.com:8094"
HEADERS  = {"Content-Type": "application/json", "Authorization": "Bearer jivi-infer"}

def _detect_model():
    """서버가 서빙 중인 모델명을 자동 감지 (하드코딩 불필요)."""
    r = requests.get(f"{BASE_URL}/v1/models", headers=HEADERS, timeout=10)
    r.raise_for_status()
    return r.json()["data"][0]["id"]

MODEL = _detect_model()

def ask(text):
    payload = {
        "model": MODEL,
        "messages": [{"role": "user", "content": text}],
        "max_tokens": 512,
    }
    r = requests.post(f"{BASE_URL}/v1/chat/completions", headers=HEADERS, json=payload, timeout=60)
    r.raise_for_status()
    return r.json()["choices"][0]["message"]["content"]

if len(sys.argv) > 1:
    print(ask(" ".join(sys.argv[1:])))
else:
    print("대화형 모드 (Ctrl+C 종료)")
    while True:
        try:
            text = input("> ").strip()
            if text:
                print(ask(text))
        except (KeyboardInterrupt, EOFError):
            break
