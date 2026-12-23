// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "treelandeis.h"

TreelandEisManager::TreelandEisManager(QObject *parent)
    : QWaylandClientExtensionTemplate<TreelandEisManager>(InterfaceVersion)
    , QtWayland::treeland_eis_manager_v1()
{
    if (parent)
        setParent(parent);
    initialize();
}

TreelandEisManager::~TreelandEisManager()
{
    qDeleteAll(m_sessions);
    m_sessions.clear();
    destroy();
}

QPointer<TreelandEisSession> TreelandEisManager::connectToEis(uint32_t capabilities, const QString &appId)
{
    if (!isActive())
        return nullptr;
    auto *sessionObject = connect_to_eis(capabilities, appId);
    if (!sessionObject)
        return nullptr;
    auto *session = new TreelandEisSession(sessionObject, this);
    m_sessions.append(session);
    return session;
}

void TreelandEisManager::releaseSession(QPointer<TreelandEisSession> session)
{
    if (!session)
        return;
    m_sessions.removeOne(session.data());
    session->deleteLater();
}

TreelandEisSession::TreelandEisSession(struct ::treeland_eis_session_v1 *object, QObject *parent)
    : QObject(parent)
    , QtWayland::treeland_eis_session_v1(object)
{
}

TreelandEisSession::~TreelandEisSession()
{
    destroy();
}

QDBusUnixFileDescriptor TreelandEisSession::fd() const
{
    return m_fd;
}

bool TreelandEisSession::hasFailed() const
{
    return m_failed;
}

uint32_t TreelandEisSession::failureReason() const
{
    return m_failureReason;
}

void TreelandEisSession::treeland_eis_session_v1_connected(int32_t fd)
{
    m_fd = QDBusUnixFileDescriptor(fd);
    Q_EMIT connected();
}

void TreelandEisSession::treeland_eis_session_v1_failed(uint32_t reason)
{
    m_failed = true;
    m_failureReason = reason;
    Q_EMIT failed(reason);
}
