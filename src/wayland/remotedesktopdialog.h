// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include "portalcommon.h"

#include <QDialog>
#include <QCheckBox>

class RemoteDesktopDialog : public QDialog
{
    Q_OBJECT
public:
    explicit RemoteDesktopDialog(const QString &appName,
                                 PortalCommon::DeviceTypes requested,
                                 QWidget *parent = nullptr);
    ~RemoteDesktopDialog() override;

    PortalCommon::DeviceTypes grantedDeviceTypes() const;

private:
    QCheckBox *m_keyboard = nullptr;
    QCheckBox *m_pointer = nullptr;
    QCheckBox *m_touch = nullptr;
};
