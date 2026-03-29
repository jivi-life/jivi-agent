#!/bin/bash

# 스크립트가 실행되는 위치에 관계없이 프로젝트 루트를 찾기
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

echo "Project root: $PROJECT_ROOT"

# 실행 파일 경로
EXECUTABLE="$PROJECT_ROOT/build/bin/jivi-agent"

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

echo "Starting Jivi Agent in background..."
"$EXECUTABLE" &
JIVI_AGENT_PID=$!

# Jivi Agent가 시작될 때까지 잠시 대기
echo "Waiting for Jivi Agent to start..."
sleep 3

# Jivi Agent가 실행 중인지 확인
if ! kill -0 $JIVI_AGENT_PID 2>/dev/null; then
    echo "Error: Jivi Agent failed to start"
    exit 1
fi

echo "Jivi Agent started successfully (PID: $JIVI_AGENT_PID)"
echo ""

# DBus 테스트 클라이언트
echo "Testing Jivi Agent DBus interface..."
echo ""

# ProcessUtterance 메서드 호출 테스트
echo "Calling ProcessUtterance with test text..."
dbus-send --session \
    --dest=com.jivi.JiviAgent \
    --type=method_call \
    --print-reply \
    /com/jivi/JiviAgent \
    com.jivi.JiviAgent.Method.ProcessUtterance \
    string:"안녕하세요, 거실 불을 켜주세요"

echo ""
echo "Test completed!"

# Jivi Agent 종료
echo "Stopping Jivi Agent..."
kill $JIVI_AGENT_PID 2>/dev/null

# 프로세스가 완전히 종료될 때까지 대기
wait $JIVI_AGENT_PID 2>/dev/null
echo "Jivi Agent stopped."