#!/bin/bash

# 이 파일의 경로 확인
SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

# 아키텍처 확인
ARCH=$(uname -m)

# 아키텍처에 따라 실행 파일 선택
if [ "$ARCH" = "x86_64" ]; then
    echo "x86_64"
elif [ "$ARCH" = "aarch64" ]; then
    echo "aarch64"
else
    echo "지원하지 않는 아키텍처입니다: $ARCH"
    exit 1
fi

if ! command -v gdbus-codegen >/dev/null 2>&1; then
    echo "Error: gdbus-codegen is not installed"
    echo "Please install glib2.0-dev package"
    echo "Ubuntu/Debian: sudo apt-get install libglib2.0-dev"
    echo "CentOS/RHEL: sudo yum install glib2-devel"
    exit 1
fi

# XML 파일들이 존재하는지 확인
for xml_file in "$SCRIPT_DIR/NLUAgent_DBus_Method.xml" "$SCRIPT_DIR/NLUAgent_DBus_Signal.xml"; do
    if [ ! -f "$xml_file" ]; then
        echo "XML 파일을 찾을 수 없습니다: $xml_file"
        exit 1
    fi
done

# codegen 파일 처리 
gdbus-codegen \
    --generate-c-code gdbus-codegen-method \
    --interface-prefix com.jivi. \
    --output-directory $SCRIPT_DIR/.. \
    $SCRIPT_DIR/NLUAgent_DBus_Method.xml
gdbus-codegen \
    --generate-c-code gdbus-codegen-signal \
    --interface-prefix com.jivi. \
    --output-directory $SCRIPT_DIR/.. \
    $SCRIPT_DIR/NLUAgent_DBus_Signal.xml


# gdbus rst 생성
gdbus-codegen \
    --generate-rst "$SCRIPT_DIR/rst-method" \
    --interface-prefix com.jivi. \
    "$SCRIPT_DIR/NLUAgent_DBus_Method.xml"
gdbus-codegen \
    --generate-rst "$SCRIPT_DIR/rst-signal" \
    --interface-prefix com.jivi. \
    "$SCRIPT_DIR/NLUAgent_DBus_Signal.xml"

echo "gdbus inferfase code 생성 완료"
