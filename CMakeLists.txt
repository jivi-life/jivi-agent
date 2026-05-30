cmake_minimum_required(VERSION 3.16)
project(JiviAgent)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# jivi-core 설치 경로 (기본: /opt/jivi)
set(JIVI_PREFIX "/opt/jivi" CACHE PATH "Prefix for Jivi-installed dependencies")
list(APPEND CMAKE_PREFIX_PATH "${JIVI_PREFIX}")

find_package(jivi_core CONFIG REQUIRED)

set(SOURCES
    src/main.cpp
    src/JiviAgentService.cpp
    src/AgentLoop.cpp
)

set(HEADERS
    src/JiviAgentService.h
    src/ServiceConfig.h
    src/AgentLoop.h
)

add_executable(jivi-agent ${SOURCES} ${HEADERS})

target_include_directories(jivi-agent PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${JIVI_PREFIX}/include
)

target_link_libraries(jivi-agent PRIVATE
    jivi_core::jivi_core_client_devicemanager
    jivi_core::jivi_core_client_automationservice
    jivi_core::jivi_core_client_inferenceservice
)

set_target_properties(jivi-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

install(TARGETS jivi-agent DESTINATION bin)
