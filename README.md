# NLU-agent

사용자 음성인식의 TEXT를 받아 NLU 분석을 수행하고, 적절한 디바이스 제어 기능을 호출하는 에이전트입니다.

## 구조

- `src/main.cpp`: 메인 함수 (DBus 서비스 시작)
- `src/NLUAgent.h/cpp`: NLU 분석 핵심 클래스
- `src/dbus/`: DBus 인터페이스 및 핸들러
  - `DBusClient.h/cpp`: 외부 서비스 메소드 호출
  - `DBusSignalReceiver.h/cpp`: 외부 서비스 시그널 감지
  - `DBusMethodHandler.h/cpp`: NLUAgent 메소드 처리
  - `DBusSignalEmitter.h/cpp`: NLUAgent 시그널 발생
  - `xml/`: DBus XML 인터페이스 정의
- `src/common/`: 공통 유틸리티 (로그, DBus 정의 등)

## 빌드 및 실행

### 1. 빌드
```bash
./scripts/build.sh
```

## DBus 인터페이스

- 서비스명: `com.jivi.NLUAgent`
- 객체 경로: `/com/jivi/NLUAgent`
- 메서드: `ProcessUtterance(text: string) -> resultCode: int`

## TODO

- [ ] 실제 NLU 분석 로직 구현
- [ ] 설정 파일 처리
- [ ] 로그 레벨 설정