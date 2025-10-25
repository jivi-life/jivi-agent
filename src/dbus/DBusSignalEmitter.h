#pragma once

#include <string>
#include <vector>
#include <glib.h>
#include <gio/gio.h>
#include "dbus/gdbus-codegen-signal.h"
#include "common/util/log.h"

class DBusSignalEmitter
{
public:
    // 싱글톤 인스턴스 접근
    static DBusSignalEmitter* GetInstance();
    static void ReleaseInstance();

    // 초기화 및 정리
    bool Init(GDBusConnection* connection);
    void Stop();

    // TODO: 추후 시그널 추가 시 여기에 메서드 정의
    // 예시:
    // void EmitAnalysisCompleted(const std::string& analysisResult);
    // void EmitProcessingStarted();
    // void EmitProcessingError(const std::string& errorMessage);

private:
    // 싱글톤을 위한 private 생성자/소멸자
    DBusSignalEmitter();
    ~DBusSignalEmitter();
    
    // 복사 생성자와 대입 연산자 삭제
    DBusSignalEmitter(const DBusSignalEmitter&) = delete;
    DBusSignalEmitter& operator=(const DBusSignalEmitter&) = delete;

    static DBusSignalEmitter* _instance;
    GDBusConnection* _connection;
    NLUAgentSignal* _skeleton;
    guint _registration_id;
};
