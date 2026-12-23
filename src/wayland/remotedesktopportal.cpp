// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "remotedesktopportal.h"
#include "remotedesktopsession.h"
#include "remotedesktopdialog.h"
#include "request2.h"
#include "loggings.h"
#include "utils.h"
#include "dbushelpers.h"
#include "amhelper.h"

#include "protocols/treelandeis.h"

#include <QEventLoop>
#include <QPointer>
#include <QTimer>

RemoteDesktopPortal::RemoteDesktopPortal(PortalWaylandContext *context)
    : AbstractWaylandPortal(context)
{
}

RemoteDesktopPortal::~RemoteDesktopPortal()
{
}

uint RemoteDesktopPortal::AvailableDeviceTypes() const
{
    return PortalCommon::Keyboard | PortalCommon::Pointer | PortalCommon::TouchScreen;
}

uint RemoteDesktopPortal::CreateSession(const QDBusObjectPath &handle,
                                        const QDBusObjectPath &session_handle,
                                        const QString &app_id,
                                        const QVariantMap &options,
                                        QVariantMap &results)
{
    Q_UNUSED(handle)
    Q_UNUSED(options)
    Q_UNUSED(results)

    Session *session = Session::createSession(this, Session::RemoteDesktop, app_id, session_handle.path());
    if (!session) {
        return PortalResponse::OtherError;
    }

    auto *remoteSession = qobject_cast<RemoteDesktopSession *>(session);
    if (!remoteSession) {
        session->close();
        return PortalResponse::OtherError;
    }
    connect(remoteSession, &Session::closed, this, [this, remoteSession] {
        disconnectEisForSession(remoteSession);
    }, Qt::DirectConnection);
    return PortalResponse::Success;
}

uint RemoteDesktopPortal::SelectDevices(const QDBusObjectPath &handle,
                                        const QDBusObjectPath &session_handle,
                                        const QString &app_id,
                                        const QVariantMap &options,
                                        QVariantMap &results)
{
    Q_UNUSED(handle)
    Q_UNUSED(app_id)
    Q_UNUSED(results)

    auto *session = Session::getSession<RemoteDesktopSession>(session_handle.path());
    if (!session) {
        qCWarning(SCREENCAST) << "Tried to select devices on non-existing session" << session_handle.path();
        return PortalResponse::OtherError;
    }

    const uint types = options.value(QStringLiteral("types")).toUInt();
    const uint allowed = PortalCommon::Keyboard | PortalCommon::Pointer | PortalCommon::TouchScreen;
    if ((types & ~allowed) != 0)
        return PortalResponse::OtherError;
    session->setDeviceTypes(PortalCommon::DeviceTypes::fromInt(static_cast<int>(types)));
    return PortalResponse::Success;
}

void RemoteDesktopPortal::Start(const QDBusObjectPath &handle,
                                const QDBusObjectPath &session_handle,
                                const QString &app_id,
                                const QString &parent_window,
                                const QVariantMap &options,
                                const QDBusMessage &message,
                                uint &replyResponse,
                                QVariantMap &replyResults)
{
    Q_UNUSED(options)
    Q_UNUSED(replyResults)

    QPointer<RemoteDesktopSession> session = Session::getSession<RemoteDesktopSession>(session_handle.path());
    if (!session) {
        replyResponse = PortalResponse::OtherError;
        return;
    }
    if (session->started()) {
        replyResponse = PortalResponse::OtherError;
        return;
    }
    if (session->deviceTypes() == PortalCommon::None) {
        replyResponse = PortalResponse::OtherError;
        return;
    }

    auto *dialog = new RemoteDesktopDialog(AMHelpers::nameFromAM(app_id), session->deviceTypes());
    dialog->setWindowTitle(tr("Remote Desktop"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    Request2::makeClosableDialogRequestWithSession(handle, dialog, session);
    dialog->open();
    Utils::setParentWindow(static_cast<QWidget *>(dialog), parent_window);

    delayReply(message, dialog, this, [dialog, session](int result) -> QVariantList {
        const auto response = PortalResponse::fromDialogCode(static_cast<QDialog::DialogCode>(result));
        if (response != PortalResponse::Success || !session)
            return {response, QVariantMap{}};

        const auto granted = dialog->grantedDeviceTypes();
        if (granted == PortalCommon::None)
            return {QVariant(PortalResponse::Cancelled), QVariantMap{}};

        session->setDeviceTypes(granted);
        session->setStarted(true);
        QVariantMap results;
        results.insert(QStringLiteral("devices"), quint32(granted.toInt()));
        return {QVariant(PortalResponse::Success), results};
    });
}

QDBusUnixFileDescriptor RemoteDesktopPortal::ConnectToEIS(const QDBusObjectPath &session_handle,
                                                          const QString &app_id,
                                                          const QVariantMap &options)
{
    Q_UNUSED(options)

    auto *session = Session::getSession<RemoteDesktopSession>(session_handle.path());
    if (!session) {
        qCWarning(SCREENCAST) << "ConnectToEIS on non-existing session" << session_handle.path();
        return {};
    }
    if (!session->started() || session->deviceTypes() == PortalCommon::None || session->eisConnected()) {
        qCWarning(SCREENCAST) << "ConnectToEIS rejected: session not ready" << session_handle.path();
        return {};
    }

    auto *portalContext = context().data();
    auto manager = portalContext ? portalContext->treelandEisManager()
                                 : QPointer<TreelandEisManager>();
    if (!manager || !manager->isActive()) {
        qCWarning(SCREENCAST) << "Treeland EIS manager is not available";
        return {};
    }

    QPointer<TreelandEisSession> eisSession =
            manager->connectToEis(quint32(session->deviceTypes().toInt()), app_id);
    if (!eisSession) {
        qCWarning(SCREENCAST) << "Failed to create treeland EIS session";
        return {};
    }

    QEventLoop loop;
    bool succeeded = false;
    const auto connectedConnection = connect(eisSession, &TreelandEisSession::connected,
                                             &loop, [&succeeded, &loop] {
                                                 succeeded = true;
                                                 loop.quit();
                                             });
    const auto failedConnection = connect(eisSession, &TreelandEisSession::failed,
                                          &loop, [&loop](uint32_t reason) {
                                              qCWarning(SCREENCAST) << "Treeland EIS session failed:" << reason;
                                              loop.quit();
                                          });
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    disconnect(connectedConnection);
    disconnect(failedConnection);

    if (!succeeded || !eisSession || eisSession->hasFailed()) {
        if (eisSession)
            manager->releaseSession(eisSession);
        return {};
    }

    const QDBusUnixFileDescriptor fd = eisSession->fd();
    if (!fd.isValid()) {
        qCWarning(SCREENCAST) << "Treeland returned invalid EIS fd";
        manager->releaseSession(eisSession);
        return {};
    }

    session->setEisSession(eisSession);
    connect(eisSession, &QObject::destroyed, session, [session] {
        session->setEisSession(nullptr);
    });
    return fd;
}

void RemoteDesktopPortal::disconnectEisForSession(RemoteDesktopSession *session)
{
    if (!session)
        return;
    auto *eisSession = session->eisSession();
    if (!eisSession)
        return;
    session->setEisSession(nullptr);
    if (auto *portalContext = context().data()) {
        auto manager = portalContext->treelandEisManager();
        if (manager)
            manager->releaseSession(eisSession);
    }
}

void RemoteDesktopPortal::NotifyPointerMotion(const QDBusObjectPath &session_handle,
                                             const QVariantMap &options, double dx, double dy)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(dx) Q_UNUSED(dy)
}

void RemoteDesktopPortal::NotifyPointerMotionAbsolute(const QDBusObjectPath &session_handle,
                                                       const QVariantMap &options,
                                                       uint stream, double x, double y)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(stream) Q_UNUSED(x) Q_UNUSED(y)
}

void RemoteDesktopPortal::NotifyPointerButton(const QDBusObjectPath &session_handle,
                                               const QVariantMap &options, int button, uint state)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(button) Q_UNUSED(state)
}

void RemoteDesktopPortal::NotifyPointerAxis(const QDBusObjectPath &session_handle,
                                             const QVariantMap &options, double dx, double dy)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(dx) Q_UNUSED(dy)
}

void RemoteDesktopPortal::NotifyPointerAxisDiscrete(const QDBusObjectPath &session_handle,
                                                     const QVariantMap &options, uint axis, int steps)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(axis) Q_UNUSED(steps)
}

void RemoteDesktopPortal::NotifyKeyboardKeycode(const QDBusObjectPath &session_handle,
                                                 const QVariantMap &options, int keycode, uint state)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(keycode) Q_UNUSED(state)
}

void RemoteDesktopPortal::NotifyKeyboardKeysym(const QDBusObjectPath &session_handle,
                                                const QVariantMap &options, int keysym, uint state)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(keysym) Q_UNUSED(state)
}

void RemoteDesktopPortal::NotifyTouchDown(const QDBusObjectPath &session_handle,
                                           const QVariantMap &options, uint stream, uint slot,
                                           double x, double y)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(stream) Q_UNUSED(slot) Q_UNUSED(x) Q_UNUSED(y)
}

void RemoteDesktopPortal::NotifyTouchMotion(const QDBusObjectPath &session_handle,
                                             const QVariantMap &options, uint stream, uint slot,
                                             double x, double y)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(stream) Q_UNUSED(slot) Q_UNUSED(x) Q_UNUSED(y)
}

void RemoteDesktopPortal::NotifyTouchUp(const QDBusObjectPath &session_handle,
                                         const QVariantMap &options, uint slot)
{
    Q_UNUSED(session_handle) Q_UNUSED(options) Q_UNUSED(slot)
}
