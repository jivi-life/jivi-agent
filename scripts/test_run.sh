#!/bin/bash

# 스크립트가 실행되는 위치에 관계없이 프로젝트 루트를 찾기
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

echo "Project root: $PROJECT_ROOT"

# 실행 파일 경로
EXECUTABLE="$PROJECT_ROOT/build/bin/nlu-agent"

# 실행 파일이 존재하는지 확인
if [ ! -f "$EXECUTABLE" ]; then
    echo "Error: Executable not found at $EXECUTABLE"
    echo "Please run ./scripts/build.sh first"
    exit 1
fi

# 실행 권한 확인
if [ ! -x "$EXECUTABLE" ]; then
    echo "Making executable..."
    chmod +x "$EXECUTABLE"
fi

echo "Starting NLU Agent in background..."
"$EXECUTABLE" &
NLU_AGENT_PID=$!

# NLU Agent가 시작될 때까지 잠시 대기
echo "Waiting for NLU Agent to start..."
sleep 3

# NLU Agent가 실행 중인지 확인
if ! kill -0 $NLU_AGENT_PID 2>/dev/null; then
    echo "Error: NLU Agent failed to start"
    exit 1
fi

echo "NLU Agent started successfully (PID: $NLU_AGENT_PID)"
echo ""

# DBus 테스트 클라이언트
echo "Testing NLU Agent DBus interface..."
echo ""

# ProcessUtterance 메서드 호출 테스트
echo "Calling ProcessUtterance with test text..."
dbus-send --session \
    --dest=com.jivi.NLUAgent \
    --type=method_call \
    --print-reply \
    /com/jivi/NLUAgent \
    com.jivi.NLUAgent.Method.ProcessUtterance \
    string:"안녕하세요, 거실 불을 켜주세요"

echo ""
echo "Test completed!"

# NLU Agent 종료
echo "Stopping NLU Agent..."
kill $NLU_AGENT_PID 2>/dev/null

# 프로세스가 완전히 종료될 때까지 대기
wait $NLU_AGENT_PID 2>/dev/null
echo "NLU Agent stopped."