#pragma once

#include <string>
#include <vector>
#include <map>
// C 표준 라이브러리는 현재 사용되지 않음
#include <glib.h>
#include <gio/gio.h>

class DBusClient
{
public:
    static DBusClient* GetInstance(); // 성공 시 인스턴스, 실패 시 nullptr 반환
    static void ReleaseInstance();   // 싱글톤 인스턴스 및 D-Bus 연결을 해제합니다.

    // 복사 및 이동 시맨틱 삭제
    DBusClient(const DBusClient&) = delete;
    DBusClient& operator=(const DBusClient&) = delete;
    DBusClient(DBusClient&&) = delete;
    DBusClient& operator=(DBusClient&&) = delete;

    // DeviceManager 메소드들
    bool GetDeviceIdNameList(std::vector<std::pair<std::string, std::string>>& deviceIdNameList) const;
    bool RequestSetDeviceName(const std::string& deviceId, const std::string& deviceName, int& resultCode);
    bool RequestSetDevice(const std::string& deviceIdOrName, const std::string& setCommandJson, int& resultCode);
    bool GetDeviceState(const std::string& deviceIdOrName, std::string& deviceStateJson) const;
    
    GDBusConnection* GetConnection() const; // D-Bus 연결을 반환하는 public 메서드 추가

private:
    DBusClient();  // private 생성자
    ~DBusClient(); // public 소멸자, ReleaseInstance()에 의해 호출됨

    bool InitializeInternal(); // private 초기화 로직, 이름 변경 (InitInternal -> InitializeInternal)
    void Stop();         // 소멸자에 의해 호출됨, 이름 변경 (stop -> Stop)

    GDBusProxy* _deviceManagerProxy;
    GDBusConnection* _connection; // 인스턴스는 s_connection에 대한 참조를 유지합니다.

    static DBusClient* s_instance;        // 정적 싱글톤 인스턴스 포인터
    static GDBusConnection* s_connection; // 공유 D-Bus 연결

    bool InitDeviceManagerProxy();
    void CleanupProxy(GDBusProxy** proxy);
};
