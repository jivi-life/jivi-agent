#!/usr/bin/env bash
set -e

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"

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
        BIN_PATH="${BUILD_DIR}/bin/test-jivi-agent"
        if [ ! -f "$BIN_PATH" ]; then
            echo "❌ test-jivi-agent not found. Please build first: ./scripts/build.sh"
            exit 1
        fi
        echo "🧪 Running test-jivi-agent..."
        LD_LIBRARY_PATH=/opt/jivi/lib "$BIN_PATH"
        ;;
    *)
        echo "Usage: $0 [service|test]"
        echo "  service  : jivi-agent 서비스 실행 (기본값)"
        echo "  test     : test-jivi-agent 대화형 테스트 실행"
        exit 1
        ;;
esac
