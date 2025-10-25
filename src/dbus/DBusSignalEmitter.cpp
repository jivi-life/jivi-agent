#include "dbus/DBusSignalEmitter.h"

// 정적 멤버 변수 초기화
DBusSignalEmitter* DBusSignalEmitter::_instance = nullptr;

DBusSignalEmitter::DBusSignalEmitter()
    : _connection(nullptr)
    , _skeleton(nullptr)
    , _registration_id(0)
{
    LOG("DBusSignalEmitter 인스턴스 생성됨.");
}

DBusSignalEmitter::~DBusSignalEmitter()
{
    LOG("DBusSignalEmitter 인스턴스 소멸됨.");
    Stop();
}

DBusSignalEmitter* DBusSignalEmitter::GetInstance()
{
    if (_instance == nullptr)
    {
        _instance = new DBusSignalEmitter();
    }
    return _instance;
}

void DBusSignalEmitter::ReleaseInstance()
{
    if (_instance != nullptr)
    {
        delete _instance;
        _instance = nullptr;
    }
}

bool DBusSignalEmitter::Init(GDBusConnection* connection)
{
    if (!connection)
    {
        ERROR("D-Bus connection이 null입니다.");
        return false;
    }

    _connection = connection;

    GError* error = nullptr;
    _skeleton = nluagent_signal_skeleton_new();
    if (!_skeleton)
    {
        ERROR("D-Bus signal skeleton (NLUAgentSignal) 생성 실패.");
        return false;
    }

    gboolean success = g_dbus_interface_skeleton_export(
        G_DBUS_INTERFACE_SKELETON(_skeleton),
        _connection,
        "/com/jivi/NLUAgent",
        &error);

    if (!success)
    {
        if (error)
        {
            ERROR("D-Bus signal skeleton 내보내기 실패: %s", error->message);
            g_error_free(error);
        }
        else
        {
            ERROR("D-Bus signal skeleton 내보내기 실패: 알 수 없는 오류.");
        }
        if (_skeleton)
        {
            g_object_unref(_skeleton);
            _skeleton = nullptr;
        }
        return false;
    }
    LOG("D-Bus signal skeleton (NLUAgentSignal) 성공적으로 내보냄.");

    return true;
}

void DBusSignalEmitter::Stop()
{
    if (_skeleton)
    {
        if (g_dbus_interface_skeleton_get_connection(G_DBUS_INTERFACE_SKELETON(_skeleton)) != nullptr)
        {
            g_dbus_interface_skeleton_unexport(G_DBUS_INTERFACE_SKELETON(_skeleton));
            LOG("D-Bus signal skeleton (NLUAgentSignal) 내보내기 취소됨.");
        }
        g_object_unref(_skeleton);
        _skeleton = nullptr;
    }
    _registration_id = 0;
    _connection = nullptr;
}

// TODO: 추후 시그널 메서드 구현
// 예시:
// void DBusSignalEmitter::EmitAnalysisCompleted(const std::string& analysisResult) {
//     if (_skeleton)
//     {
//         LOG("D-Bus 신호 AnalysisCompleted 발생: %s", analysisResult.c_str());
//         nluagent_signal_emit_analysis_completed(_skeleton, analysisResult.c_str());
//     }
//     else
//     {
//         WARN("AnalysisCompleted 신호 발생 실패: 스켈레톤이 초기화되지 않음.");
//     }
// }
