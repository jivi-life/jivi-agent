# DBus method, signal 작성, 적용 가이드.

### 1. XML 파일을 작성
`NLUAgent_DBus_Method.xml`, `NLUAgent_DBus_Signal.xml` 파일을 xml 포멧에 맞게 작성 한다.

### 2. 스크립트 실행
`create_xml2gdbus-codegen.sh` 을 실행.

### 3. 생성된 파일 확인
`src/dbus/` 경로에 `gdbus-codegen-method.c`, `gdbus-codegen-method.h`, `gdbus-codegen-signal.h`, `gdbus-codegen-signal.c` 파일이 생성됨

### 4. 추가한 Method, signal 을 작성
`src/dbus/DBusMethodHandler.h`, `src/dbus/DBusSignalEmitter.h`  
`dbus/DBusMethodHandler.cpp`, `dbus/DBusSignalEmitter.cpp`  
파일에 1번에서 추가 생성한 Signal, Method 를 구현

#### 참고.
- 이 폴더(src/dbus/xml/)는 실제 빌드 시 사용하지 않는 폴더임.
- .xml, .rst 파일은 다른 모듈들에서 참고할 수 있도록 문서화 하여 제공됨. (구현 필요)