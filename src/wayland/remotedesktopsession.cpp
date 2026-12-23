// SPDX-FileCopyrightText: 2025 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "remotedesktopsession.h"
#include "screencastportal.h"
#include "protocols/treelandeis.h"

RemoteDesktopSession::RemoteDesktopSession(const QString &appId, const QString &path, QObject *parent)
    :ScreenCastSession(appId, path, "", parent)
    , m_screenSharingEnabled(false)
    , m_clipboardEnabled(false)
{
}

RemoteDesktopSession::~RemoteDesktopSession()
{
}

void RemoteDesktopSession::setOpations(const QVariantMap &options)
{
    if (options.contains(QStringLiteral("types")))
        setDeviceTypes(PortalCommon::DeviceTypes::fromInt(options.value(QStringLiteral("types")).toUInt()));
}

PortalCommon::DeviceTypes RemoteDesktopSession::deviceTypes() const
{
    return m_deviceTypes;
}

void RemoteDesktopSession::setDeviceTypes(PortalCommon::DeviceTypes deviceTypes)
{
    if (m_deviceTypes == deviceTypes){
        return;
    }

    m_deviceTypes = deviceTypes;
    Q_EMIT deviceTypesChanged();
}

bool RemoteDesktopSession::screenSharingEnabled() const
{
    return m_screenSharingEnabled;
}

void RemoteDesktopSession::setScreenSharingEnabled(bool enabled)
{
    if (m_screenSharingEnabled == enabled) {
        return;
    }

    m_screenSharingEnabled = enabled;
    Q_EMIT screenSharingEnabledChanged();
}

bool RemoteDesktopSession::clipboardEnabled() const
{
    return m_clipboardEnabled;;
}

void RemoteDesktopSession::setClipboardEnabled(bool enabled)
{
    if (m_clipboardEnabled == enabled) {
        return;
    }

    m_clipboardEnabled = enabled;
    Q_EMIT clipboardEnabledChanged();
}

void RemoteDesktopSession::acquireStreamingInput()
{
    m_acquired = true;
}

void RemoteDesktopSession::refreshDescription()
{
}

Session::SessionType RemoteDesktopSession::type() const
{
    return SessionType::RemoteDesktop;
}

bool RemoteDesktopSession::started() const
{
    return m_started;
}

void RemoteDesktopSession::setStarted(bool started)
{
    if (m_started == started)
        return;
    m_started = started;
}

bool RemoteDesktopSession::eisConnected() const
{
    return m_eisSession != nullptr;
}

TreelandEisSession *RemoteDesktopSession::eisSession() const
{
    return m_eisSession;
}

void RemoteDesktopSession::setEisSession(TreelandEisSession *session)
{
    m_eisSession = session;
}
