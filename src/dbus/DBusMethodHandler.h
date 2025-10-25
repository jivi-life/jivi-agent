#pragma once

#include <gio/gio.h>
#include "dbus/gdbus-codegen-method.h"
#include <vector>
#include <string>
#include <iostream>
#include "common/util/log.h"
#include "common/dbus/dbus_defs.h"
#include "NLUAgent.h"

class DBusMethodHandler
{
public:
    static DBusMethodHandler* GetInstance();
    static void ReleaseInstance();

    // 복사 및 이동 시맨틱 삭제
    DBusMethodHandler(const DBusMethodHandler&) = delete;
    DBusMethodHandler& operator=(const DBusMethodHandler&) = delete;
    DBusMethodHandler(DBusMethodHandler&&) = delete;
    DBusMethodHandler& operator=(DBusMethodHandler&&) = delete;

    bool Init(GDBusConnection* connection, NLUAgent* nluAgent);
    void Stop();

private:
    DBusMethodHandler();
    ~DBusMethodHandler();

    GDBusConnection* _connection;
    NLUAgentMethod* _skeleton;
    guint _registration_id;
    NLUAgent* _nluAgent;

    static DBusMethodHandler* s_instance;

    static gboolean handle_process_utterance(NLUAgentMethod* object,
                                           GDBusMethodInvocation* invocation,
                                           const gchar* text,
                                           gpointer user_data);
};
