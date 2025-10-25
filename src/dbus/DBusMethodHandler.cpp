#include "dbus/DBusMethodHandler.h"

// 정적 멤버 초기화
DBusMethodHandler* DBusMethodHandler::s_instance = nullptr;

DBusMethodHandler* DBusMethodHandler::GetInstance()
{
    if (s_instance == nullptr)
    {
        s_instance = new DBusMethodHandler();
    }
    return s_instance;
}

void DBusMethodHandler::ReleaseInstance()
{
    if (s_instance != nullptr)
    {
        delete s_instance;
        s_instance = nullptr;
    }
}

DBusMethodHandler::DBusMethodHandler()
    : _connection(nullptr), _skeleton(nullptr), _registration_id(0), _nluAgent(nullptr) {}

DBusMethodHandler::~DBusMethodHandler() {
    Stop();
}

bool DBusMethodHandler::Init(GDBusConnection* connection, NLUAgent* nluAgent) {
    if (!connection || !nluAgent) {
        ERROR("DBusMethodHandler::Init: connection 또는 nluAgent가 null입니다.");
        return false;
    }

    _connection = connection;
    _nluAgent = nluAgent;

    _skeleton = nluagent_method_skeleton_new();
    if (!_skeleton) {
        ERROR("Failed to create NLUAgentMethod skeleton");
        return false;
    }

    g_signal_connect(_skeleton, "handle-process-utterance", G_CALLBACK(DBusMethodHandler::handle_process_utterance), this);

    GError* error = nullptr;
    _registration_id = g_dbus_interface_skeleton_export(
        G_DBUS_INTERFACE_SKELETON(_skeleton),
        _connection,
        "/com/jivi/NLUAgent",
        &error
    );

    if (_registration_id == 0) {
        ERROR("Failed to export NLUAgent DBus interface: %s", error->message);
        g_error_free(error);
        g_object_unref(_skeleton);
        _skeleton = nullptr;
        return false;
    }

    LOG("NLUAgent DBus interface successfully exported");
    return true;
}

void DBusMethodHandler::Stop() {
    if (_skeleton) {
        if (g_dbus_interface_skeleton_get_connection(G_DBUS_INTERFACE_SKELETON(_skeleton)) != nullptr) {
            g_dbus_interface_skeleton_unexport(G_DBUS_INTERFACE_SKELETON(_skeleton));
            LOG("NLUAgent DBus interface unexported");
        }
        g_object_unref(_skeleton);
        _skeleton = nullptr;
    }
    _registration_id = 0;
    _connection = nullptr;
    _nluAgent = nullptr;
}

gboolean DBusMethodHandler::handle_process_utterance(NLUAgentMethod* object,
                                                           GDBusMethodInvocation* invocation,
                                                           const gchar* text,
                                                           gpointer user_data) {
    auto* self = static_cast<DBusMethodHandler*>(user_data);

    LOG("[DBus] ProcessUtterance called with: %s", text);

    int32_t resultCode = self->_nluAgent->ProcessUtterance(std::string(text));
    nluagent_method_complete_process_utterance(object, invocation, resultCode);
    return TRUE;
}
