// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "remotedesktopdialog.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>

RemoteDesktopDialog::RemoteDesktopDialog(const QString &appName,
                                         PortalCommon::DeviceTypes requested,
                                         QWidget *parent)
    : QDialog(parent)
{
    setWindowModality(Qt::ApplicationModal);
    setMinimumWidth(380);

    auto *layout = new QVBoxLayout(this);
    auto *label = new QLabel(tr("Allow [%1] to control your desktop?").arg(appName), this);
    label->setWordWrap(true);
    layout->addWidget(label);

    if (requested & PortalCommon::Keyboard) {
        m_keyboard = new QCheckBox(tr("Keyboard"), this);
        m_keyboard->setChecked(true);
        layout->addWidget(m_keyboard);
    }
    if (requested & PortalCommon::Pointer) {
        m_pointer = new QCheckBox(tr("Pointer"), this);
        m_pointer->setChecked(true);
        layout->addWidget(m_pointer);
    }
    if (requested & PortalCommon::TouchScreen) {
        m_touch = new QCheckBox(tr("Touch screen"), this);
        m_touch->setChecked(true);
        layout->addWidget(m_touch);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (auto *okButton = buttons->button(QDialogButtonBox::Ok)) {
        okButton->setDefault(true);
        okButton->setFocus();
    }
    layout->addWidget(buttons);
}

RemoteDesktopDialog::~RemoteDesktopDialog()
{
}

PortalCommon::DeviceTypes RemoteDesktopDialog::grantedDeviceTypes() const
{
    PortalCommon::DeviceTypes types = PortalCommon::None;
    if (m_keyboard && m_keyboard->isChecked())
        types |= PortalCommon::Keyboard;
    if (m_pointer && m_pointer->isChecked())
        types |= PortalCommon::Pointer;
    if (m_touch && m_touch->isChecked())
        types |= PortalCommon::TouchScreen;
    return types;
}
