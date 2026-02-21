cmake_minimum_required(VERSION 3.16)
project(NLUAgent)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
find_package(sdbus-c++ REQUIRED)

set(JIVI_INCLUDE_DIR "/opt/jivi-test" CACHE PATH "jivi include directory")
set(JIVI_LIB_DIR "${JIVI_INCLUDE_DIR}/lib" CACHE PATH "jivi lib directory")
if(NOT EXISTS "${JIVI_INCLUDE_DIR}/include")
    message(WARNING "jivi include dir not found at ${JIVI_INCLUDE_DIR}/include")
endif()

set(SOURCES
    src/main.cpp
    src/NLUAgent.cpp
    src/dbus/NLUAgentService.cpp
)

set(HEADERS
    src/NLUAgent.h
    src/dbus/NLUAgentService.h
)

add_executable(nlu-agent ${SOURCES} ${HEADERS})

target_include_directories(nlu-agent PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${JIVI_INCLUDE_DIR}/include
    ${JIVI_INCLUDE_DIR}/include/shared_core/common
)

target_link_directories(nlu-agent PRIVATE ${JIVI_LIB_DIR})
target_link_libraries(nlu-agent PRIVATE
    SDBusCpp::sdbus-c++
    shared_core_client_stt
    shared_core_client_devicemanager
)

set_target_properties(nlu-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

install(TARGETS nlu-agent DESTINATION bin)
