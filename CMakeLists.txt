cmake_minimum_required(VERSION 3.16)
project(JiviAgent)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# jivi-core 설치 경로 (기본: /opt/jivi)
set(JIVI_PREFIX "/opt/jivi" CACHE PATH "Prefix for Jivi-installed dependencies")
list(APPEND CMAKE_PREFIX_PATH "${JIVI_PREFIX}")

find_package(jivi_core CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)

set(SOURCES
    src/main.cpp
    src/JiviAgentService.cpp
    src/agent/ToolLoop.cpp
    src/agent/IntentClassifier.cpp
    src/agent/Orchestrator.cpp
    src/agent/sub/DeviceControlAgent.cpp
    src/agent/sub/PublicAgent.cpp
    src/agent/public/PublicTools.cpp
)

add_executable(jivi-agent ${SOURCES})

target_include_directories(jivi-agent PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${JIVI_PREFIX}/include
)

# PublicTools가 외부 REST(HTTPS)를 호출하므로 cpp-httplib의 OpenSSL 지원을 켠다.
# jivi-core는 shared(.so)라 이 정의는 jivi-agent 바이너리에만 적용된다(ODR 충돌 없음).
target_compile_definitions(jivi-agent PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT)

target_link_libraries(jivi-agent PRIVATE
    jivi_core::jivi_core_client_devicemanager
    jivi_core::jivi_core_client_automationservice
    jivi_core::jivi_core_client_inferenceservice
    jivi_core::cpp_httplib
    OpenSSL::SSL
    OpenSSL::Crypto
)

set_target_properties(jivi-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    # jivi-agent의 (SSL 지원) httplib inline 심볼이 jivi-core .so의 (비-SSL) httplib
    # 심볼을 interpose해 ABI 불일치로 힙이 깨지는 것을 막는다. inline 심볼을 hidden 처리.
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

install(TARGETS jivi-agent DESTINATION bin)
