#include <glib.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <iostream>
#include <memory>
#include "common/util/log.h"
#include "NLUAgent.h"
#include "dbus/DBusClient.h"
#include "dbus/DBusMethodHandler.h"
#include "dbus/DBusSignalEmitter.h"
#include "dbus/DBusSignalReceiver.h"

static GMainLoop* g_main_loop = nullptr;
static GDBusConnection* g_connection = nullptr;
static std::unique_ptr<NLUAgent> g_nlu_agent = nullptr;
static std::unique_ptr<DBusSignalReceiver> g_signal_receiver = nullptr;

static void on_bus_acquired(GDBusConnection* connection, const gchar* name, gpointer user_data) {
    LOG("Bus acquired for name: %s", name);
    g_connection = connection;
    
    // 1. DBusClient 초기화
    DBusClient* dbusClient = DBusClient::GetInstance();
    if (!dbusClient) {
        ERROR("Failed to initialize DBusClient");
        return;
    }
    
    // 2. NLUAgent 초기화
    g_nlu_agent = std::make_unique<NLUAgent>();
    if (!g_nlu_agent->Initialize()) {
        ERROR("Failed to initialize NLUAgent");
        return;
    }
    
    // 3. DBus Method Handler 초기화
    DBusMethodHandler* methodHandler = DBusMethodHandler::GetInstance();
    if (!methodHandler->Init(connection, g_nlu_agent.get())) {
        ERROR("Failed to initialize DBusMethodHandler");
        return;
    }
    
    // 4. DBus Signal Emitter 초기화
    DBusSignalEmitter* signalEmitter = DBusSignalEmitter::GetInstance();
    if (!signalEmitter->Init(connection)) {
        ERROR("Failed to initialize DBusSignalEmitter");
        return;
    }
    
    // 5. DBus Signal Receiver 초기화
    g_signal_receiver = std::make_unique<DBusSignalReceiver>(*g_nlu_agent, dbusClient);
    g_signal_receiver->ConnectToSignals();
    
    LOG("NLUAgent DBus service started successfully");
}

static void on_name_lost(GDBusConnection* connection, const gchar* name, gpointer user_data) {
    ERROR("Name lost: %s", name);
    if (g_main_loop) {
        g_main_loop_quit(g_main_loop);
    }
}

static gboolean on_sigint(gpointer user_data) {
    LOG("Received SIGINT, shutting down...");
    if (g_main_loop) {
        g_main_loop_quit(g_main_loop);
    }
    return FALSE;
}

int main(int argc, char* argv[]) {
    LOG("Starting NLUAgent...");
    
    // GLib 초기화 (deprecated in newer versions)
    // g_type_init();
    
    // 메인 루프 생성
    g_main_loop = g_main_loop_new(nullptr, FALSE);
    
    // 시그널 핸들러 등록
    g_unix_signal_add(SIGINT, on_sigint, nullptr);
    g_unix_signal_add(SIGTERM, on_sigint, nullptr);
    
    // DBus 이름 요청
    guint owner_id = g_bus_own_name(
        G_BUS_TYPE_SESSION,
        "com.jivi.NLUAgent",
        G_BUS_NAME_OWNER_FLAGS_NONE,
        on_bus_acquired,
        nullptr,
        on_name_lost,
        nullptr,
        nullptr
    );
    
    if (owner_id == 0) {
        ERROR("Failed to request bus name");
        return 1;
    }
    
    LOG("NLUAgent started, waiting for DBus name...");
    
    // 메인 루프 실행
    g_main_loop_run(g_main_loop);
    
    // 정리 (역순으로)
    LOG("Cleaning up...");
    
    // 1. DBus Signal Receiver 정리
    if (g_signal_receiver) {
        g_signal_receiver.reset();
    }
    
    // 2. DBus Signal Emitter 정리
    DBusSignalEmitter::ReleaseInstance();
    
    // 3. DBus Method Handler 정리
    DBusMethodHandler::ReleaseInstance();
    
    // 4. NLUAgent 정리
    if (g_nlu_agent) {
        g_nlu_agent->Shutdown();
        g_nlu_agent.reset();
    }
    
    // 5. DBusClient 정리
    DBusClient::ReleaseInstance();
    
    if (g_main_loop) {
        g_main_loop_unref(g_main_loop);
        g_main_loop = nullptr;
    }
    
    g_bus_unown_name(owner_id);
    
    LOG("NLUAgent shutdown completed");
    return 0;
}
