cmake_minimum_required(VERSION 3.16)
project(JiviAgent)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

# jivi-core 설치 경로 (기본: /opt/jivi)
set(JIVI_PREFIX "/opt/jivi" CACHE PATH "Prefix for Jivi-installed dependencies")
list(APPEND CMAKE_PREFIX_PATH "${JIVI_PREFIX}")

# jivi-core 소스 경로 (third_party 헤더 참조용)
set(JIVI_CORE_SRC "/home/sohee/gits/jivi-core" CACHE PATH "jivi-core source directory")

find_package(jivi_core CONFIG REQUIRED)

set(SOURCES
    src/main.cpp
    src/JiviAgent.cpp
    src/JiviAgentService.cpp
    src/agent/llm/LLMClient.cpp
    src/agent/sub/DeviceAgent.cpp
    src/agent/sub/AutomationAgent.cpp
    src/agent/sub/UIAgent.cpp
    src/agent/tools/device/DeviceQueryTool.cpp
    src/agent/tools/device/DeviceControlTool.cpp
    src/agent/tools/device/DeviceRenameTool.cpp
    src/agent/tools/device/DeviceDeleteTool.cpp
    src/agent/tools/device/DevicePairingTool.cpp
    src/agent/tools/automation/AutomationListTool.cpp
    src/agent/tools/automation/AutomationUpsertTool.cpp
    src/agent/tools/automation/AutomationDeleteTool.cpp
    src/agent/tools/ui/GuiCreateTool.cpp
    src/agent/MainAgent.cpp
)

set(HEADERS
    src/JiviAgent.h
    src/JiviAgentService.h
)

add_executable(jivi-agent ${SOURCES} ${HEADERS})

target_include_directories(jivi-agent PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${JIVI_PREFIX}/include
    ${JIVI_CORE_SRC}/third_party/cpp-httplib
    ${JIVI_CORE_SRC}/third_party/nlohmann_json
)

target_link_libraries(jivi-agent PRIVATE
    jivi_core::jivi_core_client_devicemanager
    jivi_core::jivi_core_client_voiceinputservice
    jivi_core::jivi_core_client_automationservice
    pthread
)

set_target_properties(jivi-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

install(TARGETS jivi-agent DESTINATION bin)

# ── 테스트 바이너리 ────────────────────────────────────────────────────────────

add_executable(test-llm test/test_llm.cpp)

target_include_directories(test-llm PRIVATE
    ${JIVI_CORE_SRC}/third_party/cpp-httplib
    ${JIVI_CORE_SRC}/third_party/nlohmann_json
)

target_link_libraries(test-llm PRIVATE pthread)

set_target_properties(test-llm PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

add_executable(test-jivi-agent
    test/test_nlu.cpp
    src/JiviAgent.cpp
)

target_include_directories(test-jivi-agent PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${JIVI_PREFIX}/include
)

target_link_libraries(test-jivi-agent PRIVATE
    jivi_core::jivi_core_client_devicemanager
)

set_target_properties(test-jivi-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
