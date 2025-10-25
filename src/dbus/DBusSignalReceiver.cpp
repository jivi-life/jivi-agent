#include "dbus/DBusSignalReceiver.h"

DBusSignalReceiver::DBusSignalReceiver(NLUAgent& agent, DBusClient* dbusClient) : _agent(agent), _dbusClient(dbusClient)
{
    // Constructor implementation
}

DBusSignalReceiver::~DBusSignalReceiver()
{
    // Destructor implementation
}

void DBusSignalReceiver::ConnectToSignals()
{
    if (!_dbusClient)
    {
        ERROR("DBusSignalReceiver::ConnectToSignals: DBusClient가 null입니다.");
        return;
    }

    GDBusConnection* connection = _dbusClient->GetConnection();
    if (!connection)
    {
        ERROR("DBusSignalReceiver::ConnectToSignals: 유효한 DBus 연결을 가져올 수 없습니다.");
        return;
    }

    // DeviceManager 시그널 구독
    const char* deviceManagerBusName = "com.jivi.DeviceManager";
    const char* deviceManagerInterfaceName = "com.jivi.DeviceManager.Signal";
    const char* deviceManagerObjectPath = "/com/jivi/DeviceManager";

    g_dbus_connection_signal_subscribe(connection, deviceManagerBusName, deviceManagerInterfaceName, nullptr, deviceManagerObjectPath, nullptr, G_DBUS_SIGNAL_FLAGS_NONE, OnSignalReceived, this, nullptr);
    LOG("%s 인터페이스의 모든 D-Bus 신호에 대한 구독 시작.", deviceManagerInterfaceName);

    // AutomationService 시그널 구독 (필요시)
    const char* automationServiceBusName = "com.jivi.AutomationService";
    const char* automationServiceInterfaceName = "com.jivi.AutomationService.Signal";
    const char* automationServiceObjectPath = "/com/jivi/AutomationService";

    g_dbus_connection_signal_subscribe(connection, automationServiceBusName, automationServiceInterfaceName, nullptr, automationServiceObjectPath, nullptr, G_DBUS_SIGNAL_FLAGS_NONE, OnSignalReceived, this, nullptr);
    LOG("%s 인터페이스의 모든 D-Bus 신호에 대한 구독 시작.", automationServiceInterfaceName);
}

void DBusSignalReceiver::OnSignalReceived(GDBusConnection* connection, const gchar* sender_name, const gchar* object_path,
                                          const gchar* interface_name, const gchar* signal_name, GVariant* parameters, gpointer user_data)
{
    (void)connection; 
    (void)sender_name; 
    (void)object_path; 

    DBusSignalReceiver* self = static_cast<DBusSignalReceiver*>(user_data);
    bool signalProcessed = false;

    // DeviceManager 시그널 처리
    if (std::strcmp(interface_name, "com.jivi.DeviceManager.Signal") == 0)
    {
        if (std::strcmp(signal_name, "DeviceAdded") == 0)
        {
            const gchar* deviceInfoJson;
            g_variant_get(parameters, "(s)", &deviceInfoJson);
            LOG("DeviceManager 시그널 수신: DeviceAdded - %s", deviceInfoJson);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "DeviceRemoved") == 0)
        {
            const gchar* deviceId;
            g_variant_get(parameters, "(s)", &deviceId);
            LOG("DeviceManager 시그널 수신: DeviceRemoved - %s", deviceId);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "DeviceRenamed") == 0)
        {
            const gchar* deviceId;
            const gchar* deviceName;
            g_variant_get(parameters, "(ss)", &deviceId, &deviceName);
            LOG("DeviceManager 시그널 수신: DeviceRenamed - ID: %s, Name: %s", deviceId, deviceName);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "DeviceStateNotify") == 0)
        {
            const gchar* deviceId;
            const gchar* deviceStateJson;
            g_variant_get(parameters, "(ss)", &deviceId, &deviceStateJson);
            LOG("DeviceManager 시그널 수신: DeviceStateNotify - ID: %s, State: %s", deviceId, deviceStateJson);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "DeviceStateChanged") == 0)
        {
            const gchar* deviceId;
            const gchar* deviceStateJson;
            g_variant_get(parameters, "(ss)", &deviceId, &deviceStateJson);
            LOG("DeviceManager 시그널 수신: DeviceStateChanged - ID: %s, State: %s", deviceId, deviceStateJson);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "ZigbeeStateChanged") == 0)
        {
            gboolean state;
            g_variant_get(parameters, "(b)", &state);
            LOG("DeviceManager 시그널 수신: ZigbeeStateChanged - %s", state ? "true" : "false");
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "MatterStateChanged") == 0)
        {
            gboolean state;
            g_variant_get(parameters, "(b)", &state);
            LOG("DeviceManager 시그널 수신: MatterStateChanged - %s", state ? "true" : "false");
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
    }
    // AutomationService 시그널 처리
    else if (std::strcmp(interface_name, "com.jivi.AutomationService.Signal") == 0)
    {
        if (std::strcmp(signal_name, "RuleAdded") == 0)
        {
            gint ruleId;
            g_variant_get(parameters, "(i)", &ruleId);
            LOG("AutomationService 시그널 수신: RuleAdded - %d", ruleId);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "RuleUpdated") == 0)
        {
            gint ruleId;
            g_variant_get(parameters, "(i)", &ruleId);
            LOG("AutomationService 시그널 수신: RuleUpdated - %d", ruleId);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "RuleDeleted") == 0)
        {
            gint ruleId;
            g_variant_get(parameters, "(i)", &ruleId);
            LOG("AutomationService 시그널 수신: RuleDeleted - %d", ruleId);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "RuleExecuted") == 0)
        {
            gint ruleId;
            const gchar* timestamp;
            g_variant_get(parameters, "(is)", &ruleId, &timestamp);
            LOG("AutomationService 시그널 수신: RuleExecuted - ID: %d, Time: %s", ruleId, timestamp);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
        else if (std::strcmp(signal_name, "RequestResult") == 0)
        {
            const gchar* transactionId;
            gint result;
            g_variant_get(parameters, "(si)", &transactionId, &result);
            LOG("AutomationService 시그널 수신: RequestResult - ID: %s, Result: %d", transactionId, result);
            // TODO: NLUAgent에서 처리할 로직 추가
            signalProcessed = true;
        }
    }

    if (!signalProcessed)
    {
        WARN("DBusSignalReceiver::OnSignalReceived: 처리되지 않은 D-Bus 신호 수신 - Interface: %s, Signal: %s", interface_name, signal_name);
    }
}
