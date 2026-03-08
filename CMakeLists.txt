cmake_minimum_required(VERSION 3.16)
project(NLUAgent)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# shared-core 설치 경로 (기본: /opt/jivi)
set(JIVI_PREFIX "/opt/jivi" CACHE PATH "Prefix for Jivi-installed dependencies")
list(APPEND CMAKE_PREFIX_PATH "${JIVI_PREFIX}")

find_package(shared_core CONFIG REQUIRED)

set(SOURCES
    src/main.cpp
    src/NLUAgent.cpp
    src/NLUAgentService.cpp
)

set(HEADERS
    src/NLUAgent.h
    src/NLUAgentService.h
)

add_executable(nlu-agent ${SOURCES} ${HEADERS})

target_include_directories(nlu-agent PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(nlu-agent PRIVATE
    shared_core::shared_core_client_devicemanager
    shared_core::shared_core_client_stt
)

set_target_properties(nlu-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

install(TARGETS nlu-agent DESTINATION bin)

# ── 테스트 바이너리 ────────────────────────────────────────────────────────────
add_executable(test-nlu
    test/test_nlu.cpp
    src/NLUAgent.cpp
)

target_include_directories(test-nlu PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(test-nlu PRIVATE
    shared_core::shared_core_client_devicemanager
)

set_target_properties(test-nlu PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
