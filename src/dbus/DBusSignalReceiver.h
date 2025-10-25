#pragma once

#include <string>
#include <gio/gio.h>
#include <iostream>
#include <cstring> // For strcmp
#include "NLUAgent.h"
#include "dbus/DBusClient.h"
#include "common/util/log.h"

class DBusSignalReceiver
{
public:
    DBusSignalReceiver(NLUAgent& agent, DBusClient* dbusClient);
    ~DBusSignalReceiver();

    void ConnectToSignals();

private:
    NLUAgent& _agent;
    DBusClient* _dbusClient;
    // 모든 D-Bus 신호를 처리할 단일 정적 콜백 함수
    static void OnSignalReceived(GDBusConnection* connection, 
                                 const gchar* sender_name, 
                                 const gchar* object_path,
                                 const gchar* interface_name, 
                                 const gchar* signal_name, 
                                 GVariant* parameters, 
                                 gpointer user_data);
};
