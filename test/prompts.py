"""orchestrator 라우팅 eval — 공유 정의 (system prompt / 라벨 / 모델·요청 파라미터).

HTML 생성기와 측정 스크립트가 이 파일을 함께 import 한다 (단일 소스).
LLM에 전달되는 입력은 system prompt(아래) + user(발화 원문)뿐. label은 전달하지 않는다.
"""

MODEL = "gemma-4-E2B-it-Q4_K_M.gguf"

LABELS = ["DEVICE_INFO", "DEVICE_CONTROL", "AUTOMATION", "PUBLIC", "DIRECT_ANSWER"]

LABEL_DESC = {
    "DEVICE_INFO":    "기기·장소의 현재 상태나 정보를 조회 (목록, \"켜져 있어?\", 센서 값, 위치 목록)",
    "DEVICE_CONTROL": "기기를 실제로 조작·관리 (켜기/끄기, 값 설정, 이름변경, 삭제, 위치배정, 페어링, 위치 생성/수정/삭제)",
    "AUTOMATION":     "시간·조건 기반 자동화 규칙을 생성·조회·수정·삭제 (\"매일 7시에\", \"~하면 ~해줘\")",
    "PUBLIC":         "집 밖의 외부 데이터가 필요한 질문 (날씨, 미세먼지, 공휴일, 날짜)",
    "DIRECT_ANSWER":  "인사·감사·잡담, 또는 비서가 바로 답할 수 있는 일반 상식 질문 (오케스트레이터가 직접 답변)",
}

# LLM 호출 파라미터 (분류이므로 tools 미전달, 결정성 위해 temperature=0).
# 이 모델은 thinking(reasoning) 모델 — enable_thinking=false로 끄지 않으면 추론에 토큰을
# 다 써 content가 빈 채 잘린다(finish_reason=length). 라우팅은 추론 불필요 → off가 빠르고(약 2s) 깔끔.
REQUEST_PARAMS = {"temperature": 0, "max_tokens": 128,
                  "chat_template_kwargs": {"enable_thinking": False}}

# --- system prompt 변형 ---------------------------------------------------
# 출력 스키마 {label, reason}는 3개 변형 공통. 변하는 건 지시문 블록뿐(공정 비교).
# 변형은 아래 공유 블록을 조합해 만든다:
#   zero_shot       = 역할 + 에이전트설명 + 출력형식
#   with_examples   = zero_shot + 위임 예시 5개
#   with_boundaries = with_examples + 경계 구분 지침

_HEADER = """당신은 스마트홈 비서 Jivi의 오케스트레이터입니다.
사용자 발화를 읽고, 아래 5개 에이전트 중 처리를 맡길 한 곳을 고르세요."""

_AGENTS = "\n".join(f"- {l}: {LABEL_DESC[l]}" for l in LABELS)

_EXAMPLES = """예시:
- "거실 불 꺼줘"            → DEVICE_CONTROL  (조명 전원을 끄는 조작)
- "거실 불 켜져 있어?"      → DEVICE_INFO     (현재 상태 조회)
- "매일 아침 7시에 거실 불 켜줘" → AUTOMATION  (시간 기반 규칙 생성)
- "오늘 날씨 어때?"         → PUBLIC          (외부 날씨 데이터 필요)
- "고마워"                 → DIRECT_ANSWER   (인사·잡담)"""

_BOUNDARIES = """구분 지침:
- "켜줘/꺼줘/바꿔줘/맞춰줘" 같은 조작 명령은 DEVICE_CONTROL, "켜져 있어?/몇이야?/보여줘" 같은 조회는 DEVICE_INFO.
- "매일/매주", "~하면/~되면", "30분 뒤에"처럼 반복·조건·예약 시점이 붙으면 AUTOMATION.
- 날씨·미세먼지·공휴일처럼 집밖 실시간 정보가 필요하면 PUBLIC, 변하지 않는 일반 상식은 DIRECT_ANSWER."""

_FOOTER = """반드시 아래 JSON 한 줄로만 답하세요. 다른 말은 쓰지 마세요.
{"label": "<위 5개 중 하나>", "reason": "<한 줄 근거>"}"""

SYSTEM_PROMPTS = {
    "zero_shot":       "\n\n".join([_HEADER, _AGENTS, _FOOTER]),
    "with_examples":   "\n\n".join([_HEADER, _AGENTS, _EXAMPLES, _FOOTER]),
    "with_boundaries": "\n\n".join([_HEADER, _AGENTS, _EXAMPLES, _BOUNDARIES, _FOOTER]),
}

DEFAULT_PROMPT = "with_examples"
