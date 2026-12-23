// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include "qwayland-treeland-eis-unstable-v1.h"

#include <QtWaylandClient/QWaylandClientExtension>
#include <QDBusUnixFileDescriptor>
#include <QList>
#include <QPointer>

class TreelandEisSession;

class TreelandEisManager : public QWaylandClientExtensionTemplate<TreelandEisManager>,
                           public QtWayland::treeland_eis_manager_v1
{
    Q_OBJECT
public:
    static constexpr int InterfaceVersion = 1;

    explicit TreelandEisManager(QObject *parent = nullptr);
    ~TreelandEisManager() override;

    QPointer<TreelandEisSession> connectToEis(uint32_t capabilities, const QString &appId);
    void releaseSession(QPointer<TreelandEisSession> session);

private:
    QList<TreelandEisSession *> m_sessions;
};

class TreelandEisSession : public QObject, public QtWayland::treeland_eis_session_v1
{
    Q_OBJECT
public:
    explicit TreelandEisSession(struct ::treeland_eis_session_v1 *object,
                                QObject *parent = nullptr);
    ~TreelandEisSession() override;

    QDBusUnixFileDescriptor fd() const;
    bool hasFailed() const;
    uint32_t failureReason() const;

Q_SIGNALS:
    void connected();
    void failed(uint32_t reason);

protected:
    void treeland_eis_session_v1_connected(int32_t fd) override;
    void treeland_eis_session_v1_failed(uint32_t reason) override;

private:
    QDBusUnixFileDescriptor m_fd;
    bool m_failed = false;
    uint32_t m_failureReason = 0;
};
