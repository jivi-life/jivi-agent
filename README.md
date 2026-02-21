# NLU-agent

사용자 음성인식의 TEXT를 받아 NLU 분석을 수행하고, 적절한 디바이스 제어 기능을 호출하는 에이전트입니다.

## 구조

- `src/main.cpp`: 메인 함수 (sdbus D-Bus 서비스 시작)
- `src/NLUAgent.h/cpp`: NLU 분석 핵심 클래스
- `src/dbus/`: D-Bus 인터페이스 (sdbus-c++)
  - `NLUAgentService.h/cpp`: NLUAgent D-Bus 서비스 (ProcessUtterance 메서드)
  - `DeviceManagerClient.h/cpp`: DeviceManager 프록시 (jivi glue 활용)
  - `NLUAgent.Method-glue.h`: NLUAgent Method 인터페이스 정의

## 의존성

- sdbus-c++
- jivi (`/opt/jivi/include`): log, dbus_defs, DeviceManager D-Bus glue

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