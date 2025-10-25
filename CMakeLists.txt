cmake_minimum_required(VERSION 3.16)
project(NLUAgent)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLIB REQUIRED glib-2.0)
pkg_check_modules(GIO REQUIRED gio-2.0)

# jsoncpp is optional
pkg_check_modules(JSONCPP jsoncpp)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/src)
include_directories(${CMAKE_SOURCE_DIR}/src/common)
include_directories(${CMAKE_SOURCE_DIR}/src/dbus)
include_directories(${GLIB_INCLUDE_DIRS})
include_directories(${GIO_INCLUDE_DIRS})
if(JSONCPP_FOUND)
    include_directories(${JSONCPP_INCLUDE_DIRS})
endif()

# Source files
set(SOURCES
    src/main.cpp
    src/NLUAgent.cpp
    src/dbus/DBusClient.cpp
    src/dbus/DBusMethodHandler.cpp
    src/dbus/DBusSignalEmitter.cpp
    src/dbus/DBusSignalReceiver.cpp
    src/dbus/gdbus-codegen-method.c
    src/dbus/gdbus-codegen-signal.c
)

# Header files
set(HEADERS
    src/NLUAgent.h
    src/dbus/DBusClient.h
    src/dbus/DBusMethodHandler.h
    src/dbus/DBusSignalEmitter.h
    src/dbus/DBusSignalReceiver.h
    src/dbus/gdbus-codegen-method.h
    src/dbus/gdbus-codegen-signal.h
)

# Create executable
add_executable(nlu-agent ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(nlu-agent 
    ${GLIB_LIBRARIES}
    ${GIO_LIBRARIES}
)

if(JSONCPP_FOUND)
    target_link_libraries(nlu-agent ${JSONCPP_LIBRARIES})
endif()

# Compiler flags
target_compile_options(nlu-agent PRIVATE ${GLIB_CFLAGS_OTHER})
target_compile_options(nlu-agent PRIVATE ${GIO_CFLAGS_OTHER})
if(JSONCPP_FOUND)
    target_compile_options(nlu-agent PRIVATE ${JSONCPP_CFLAGS_OTHER})
endif()

# Set output directory
set_target_properties(nlu-agent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Install target
install(TARGETS nlu-agent DESTINATION bin)
