#!/bin/bash

# 스크립트가 실행되는 위치에 관계없이 프로젝트 루트를 찾기
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

echo "Project root: $PROJECT_ROOT"
cd "$PROJECT_ROOT"

# 빌드 디렉토리 생성
BUILD_DIR="$PROJECT_ROOT/build"
mkdir -p "$BUILD_DIR"

# CMake 빌드
echo "Building with CMake..."
cd "$BUILD_DIR"
cmake "$PROJECT_ROOT"
if [ $? -ne 0 ]; then
    echo "Error: CMake configuration failed"
    exit 1
fi

make -j$(nproc)
if [ $? -ne 0 ]; then
    echo "Error: Build failed"
    exit 1
fi

echo "Build completed successfully!"
echo "Executable location: $BUILD_DIR/bin/jivi-agent"
