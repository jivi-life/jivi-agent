#include "dbus/DBusClient.h"
#include "common/util/log.h"
#include <iostream>
#include <stdexcept>

// 정적 멤버 초기화
DBusClient* DBusClient::s_instance = nullptr;
GDBusConnection* DBusClient::s_connection = nullptr;

DBusClient* DBusClient::GetInstance()
{
    if (s_instance == nullptr)
    {
        // 1. D-Bus 연결이 아직 없는 경우 연결 설정
        if (s_connection == nullptr)
        {
            GError* error = nullptr;
            s_connection = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error);
            if (error != nullptr || s_connection == nullptr)
            {
                ERROR("DBusClient 싱글톤의 D-Bus 연결 실패: %s", error ? error->message : "알 수 없는 D-Bus 연결 오류");
                if (error)
                {
                    g_error_free(error);
                }
                return nullptr; // 실패 시 nullptr 반환
            }
        }

        // 2. 인스턴스 생성 (new 사용은 불가피하나, 스마트 포인터 고려 가능)
        //    DBusClient 생성자가 s_connection을 사용합니다.
        DBusClient* temp_instance = new (std::nothrow) DBusClient(); 
        if (!temp_instance)
        {
            ERROR("DBusClient 싱글톤 인스턴스 메모리 할당 실패");
            // s_connection은 ReleaseInstance에서 정리될 수 있도록 유지
            return nullptr;
        }

        // 3. 인스턴스 초기화 (예: 프록시)
        if (!temp_instance->InitializeInternal()) // 이름 변경 반영
        {
            delete temp_instance; // temp_instance 정리
            // InitializeInternal 실패 시 싱글톤 설정이 실패한 것으로 간주합니다.
            // s_connection 정리는 ReleaseInstance()가 호출될 경우 처리합니다.
            ERROR("DBusClient 싱글톤의 InitializeInternal() 실패.");
            return nullptr; // 실패 시 nullptr 반환
        }
        s_instance = temp_instance; // 모든 초기화 성공 후 s_instance에 할당
    }
    return s_instance; // 성공 시 s_instance 반환
}

void DBusClient::ReleaseInstance()
{
    if (s_instance != nullptr)
    {
        delete s_instance; // 소멸자 호출 (Stop() 호출됨)
        s_instance = nullptr;
    }
    if (s_connection != nullptr)
    {
        g_object_unref(s_connection);
        s_connection = nullptr;
    }
}

DBusClient::DBusClient()
    : _deviceManagerProxy(nullptr),
      _connection(s_connection) // 정적 공유 연결 사용
{
    // 프록시 초기화는 InitializeInternal()에서 수행
}

DBusClient::~DBusClient()
{
    Stop(); // 리소스 정리 (프록시 등), 이름 변경 반영
}

bool DBusClient::InitializeInternal() // 이름 변경 반영
{
    if (!InitDeviceManagerProxy())
    {
        return false;
    }
    return true;
}

void DBusClient::Stop() // 이름 변경 반영
{
    CleanupProxy(&_deviceManagerProxy);
    // _connection은 s_connection 포인터의 복사본일 뿐입니다.
    // s_connection 자체는 GetInstance/ReleaseInstance에 의해 관리됩니다.
}

bool DBusClient::InitDeviceManagerProxy()
{
    if (!_connection)
    {
        ERROR("DBusClient::InitDeviceManagerProxy: _connection이 null입니다! 발생해서는 안 되는 상황입니다.");
        return false;
    }
    GError* error = nullptr;
    _deviceManagerProxy = g_dbus_proxy_new_for_bus_sync(
        G_BUS_TYPE_SESSION, 
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr, 
        "com.jivi.DeviceManager",    // D-Bus 이름 (직접 사용)
        "/com/jivi/DeviceManager",   // 객체 경로 (직접 사용)
        "com.jivi.DeviceManager.Method", // 인터페이스 이름 (직접 사용)
        nullptr, 
        &error);

    if (error != nullptr)
    {
        ERROR("DeviceManager 프록시 생성 실패: %s", error->message);
        g_error_free(error);
        return false;
    }
    if (_deviceManagerProxy == nullptr)
    {
        ERROR("DeviceManager 프록시 생성 실패: g_dbus_proxy_new_for_bus_sync가 오류 없이 null을 반환했습니다.");
        return false;
    }
    LOG("DeviceManager 프록시 성공적으로 생성됨.");
    return true;
}

void DBusClient::CleanupProxy(GDBusProxy** proxy)
{
    if (*proxy != nullptr)
    {
        g_object_unref(*proxy);
        *proxy = nullptr;
    }
}

// 변경: 반환 타입을 bool로 하고, 결과를 out 파라미터로 전달
bool DBusClient::GetDeviceIdNameList(std::vector<std::pair<std::string, std::string>>& deviceIdNameList) const
{
    deviceIdNameList.clear(); // 이전 결과 초기화
    if (!_deviceManagerProxy)
    {
        WARN("GetDeviceIdNameList에서 DeviceManager 프록시가 초기화되지 않았습니다.");
        return false;
    }

    GError* error = nullptr;
    GVariant* response = g_dbus_proxy_call_sync(
        _deviceManagerProxy,
        "GetDeviceIdNameList",
        nullptr, // 입력 파라미터 없음
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error);

    if (error != nullptr)
    {
        ERROR("GetDeviceIdNameList 호출 실패: %s", error->message);
        g_error_free(error);
        return false;
    }

    if (response != nullptr)
    {
        GVariantIter* iter;
        g_variant_get(response, "(a{ss})", &iter); 
        
        const char* key;
        const char* value;
        while (g_variant_iter_loop(iter, "{ss}", &key, &value))
        {
            deviceIdNameList.emplace_back(key, value);
        }
        
        g_variant_iter_free(iter);
        g_variant_unref(response);
        return true;
    }
    return false; // 응답이 null인 경우 (이론적으로 발생하지 않아야 함)
}

bool DBusClient::RequestSetDeviceName(const std::string& deviceId, const std::string& deviceName, int& resultCode)
{
    if (!_deviceManagerProxy)
    {
        WARN("RequestSetDeviceName에서 DeviceManager 프록시가 초기화되지 않았습니다.");
        resultCode = -1; // 오류 코드 (예시)
        return false;
    }

    GError* error = nullptr;
    GVariant* params = g_variant_new("(ss)", deviceId.c_str(), deviceName.c_str());
    GVariant* response = g_dbus_proxy_call_sync(
        _deviceManagerProxy,
        "RequestSetDeviceName", 
        params, // 입력: (deviceId, deviceName)
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error);

    if (error != nullptr)
    {
        ERROR("RequestSetDeviceName 호출 실패 (ID: %s, Name: %s): %s", deviceId.c_str(), deviceName.c_str(), error->message);
        g_error_free(error);
        resultCode = -2; // 오류 코드 (예시)
        return false;
    }

    if (response != nullptr)
    {
        g_variant_get(response, "(i)", &resultCode); // 출력: (resultCode)
        g_variant_unref(response);
        return true; // D-Bus 호출 자체는 성공
    }
    resultCode = -3; // 응답 없음 오류 (예시)
    return false;
}

bool DBusClient::RequestSetDevice(const std::string& deviceIdOrName, const std::string& setCommandJson, int& resultCode)
{
    if (!_deviceManagerProxy)
    {
        WARN("RequestSetDevice에서 DeviceManager 프록시가 초기화되지 않았습니다.");
        resultCode = -1;
        return false;
    }

    GError* error = nullptr;
    GVariant* params = g_variant_new("(ss)", deviceIdOrName.c_str(), setCommandJson.c_str());
    GVariant* response = g_dbus_proxy_call_sync(
        _deviceManagerProxy,
        "RequestSetDevice",
        params, // 입력: (deviceIdOrName, setCommandJson)
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error);

    if (error != nullptr)
    {
        ERROR("RequestSetDevice 호출 실패 (ID/Name: %s): %s", deviceIdOrName.c_str(), error->message);
        g_error_free(error);
        resultCode = -2;
        return false;
    }

    if (response != nullptr)
    {
        g_variant_get(response, "(i)", &resultCode); // 출력: (resultCode)
        g_variant_unref(response);
        return true;
    }
    resultCode = -3;
    return false;
}

bool DBusClient::GetDeviceState(const std::string& deviceIdOrName, std::string& deviceStateJson) const
{
    deviceStateJson.clear();
    if (!_deviceManagerProxy)
    {
        WARN("GetDeviceState에서 DeviceManager 프록시가 초기화되지 않았습니다.");
        return false;
    }

    GError* error = nullptr;
    GVariant* params = g_variant_new("(s)", deviceIdOrName.c_str());
    GVariant* response = g_dbus_proxy_call_sync(
        _deviceManagerProxy,
        "GetDeviceState",
        params,
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error);

    if (error != nullptr)
    {
        ERROR("GetDeviceState 호출 실패 (ID/Name: %s): %s", deviceIdOrName.c_str(), error->message);
        g_error_free(error);
        return false;
    }

    if (response != nullptr)
    {
        char* json_c_str = nullptr;
        g_variant_get(response, "(s)", &json_c_str);
        if (json_c_str)
        {
            deviceStateJson = json_c_str;
            g_free(json_c_str);
        }
        g_variant_unref(response);
        return true;
    }
    return false;
}

GDBusConnection* DBusClient::GetConnection() const
{
    return _connection;
}
