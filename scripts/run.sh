#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"

# 원격 inference(LLM) 서버 기본값. 외부에서 env를 주면 그 값이 우선된다.
: "${INFERENCE_SERVICE_HOST:=jivi-life.com}"
: "${INFERENCE_SERVICE_PORT:=8094}"
export INFERENCE_SERVICE_HOST INFERENCE_SERVICE_PORT

MODE="${1:-service}"

case "$MODE" in
    service)
        BIN_PATH="${BUILD_DIR}/bin/jivi-agent"
        if [ ! -f "$BIN_PATH" ]; then
            echo "❌ jivi-agent not found. Please build first: ./scripts/build.sh"
            exit 1
        fi
        echo "🚀 Running jivi-agent..."
        LD_LIBRARY_PATH=/opt/jivi/lib "$BIN_PATH"
        ;;
    test)
        echo "🧪 test-jivi-agent is removed in this reimplementation."
        echo "   Use: ./scripts/run.sh service"
        exit 1
        ;;
    *)
        echo "Usage: $0 [service|test]"
        echo "  service  : jivi-agent 서비스 실행 (기본값)"
        echo "  test     : (removed) test-jivi-agent"
        exit 1
        ;;
esac
