// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QXmlStreamReader>

#include <iostream>

namespace {

struct InterfaceContract
{
    QString name;
    QHash<QString, QString> methods;
    QHash<QString, QString> properties;
};

bool readInterface(const QString &path, InterfaceContract &contract)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        std::cerr << "Could not open " << path.toStdString() << '\n';
        return false;
    }

    QXmlStreamReader xml(&file);
    bool inInterface = false;
    bool inRemote = false;
    QString currentKind;
    QString currentName;
    QString inputSignature;
    QString outputSignature;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QStringView element = xml.name();
            if (element == u"interface") {
                inInterface = xml.attributes().value(u"name") == QLatin1String("org.freedesktop.impl.portal.RemoteDesktop");
                inRemote = inInterface;
                if (inRemote)
                    contract.name = xml.attributes().value(u"name").toString();
            } else if (inInterface && (element == u"method" || element == u"signal")) {
                currentKind = element.toString();
                currentName = xml.attributes().value(u"name").toString();
                inputSignature.clear();
                outputSignature.clear();
            } else if (inInterface && element == u"arg" && !currentKind.isEmpty()) {
                const QString type = xml.attributes().value(u"type").toString();
                const QString direction = xml.attributes().value(u"direction").toString();
                if (currentKind == u"signal" || direction == u"out")
                    outputSignature += type;
                else
                    inputSignature += type;
            } else if (inInterface && element == u"property") {
                contract.properties.insert(xml.attributes().value(u"name").toString(),
                                           xml.attributes().value(u"type").toString());
            }
        } else if (xml.isEndElement()) {
            const QStringView element = xml.name();
            if (inInterface && element == u"method" && currentKind == u"method") {
                contract.methods.insert(currentName, inputSignature + QStringLiteral("->") + outputSignature);
                currentKind.clear();
            } else if (inInterface && element == u"signal" && currentKind == u"signal") {
                currentKind.clear();
            } else if (element == u"interface" && inInterface) {
                inInterface = false;
            }
        }
    }
    if (xml.hasError()) {
        std::cerr << "Invalid XML " << path.toStdString() << ": " << xml.errorString().toStdString() << '\n';
        return false;
    }
    return inRemote;
}

bool expectEntry(const QHash<QString, QString> &entries,
                 const QString &name,
                 const QString &signature)
{
    if (entries.value(name) != signature) {
        std::cerr << "Expected " << name.toStdString() << " signature " << signature.toStdString()
                  << ", got " << entries.value(name, QStringLiteral("<missing>")).toStdString() << '\n';
        return false;
    }
    return true;
}

bool verifyXml()
{
    InterfaceContract contract;
    if (!readInterface(QStringLiteral(REMOTE_DESKTOP_XML_PATH), contract)) {
        std::cerr << "RemoteDesktop interface missing from XML\n";
        return false;
    }
    const QStringList requiredMethods = {
        QStringLiteral("CreateSession"),
        QStringLiteral("SelectDevices"),
        QStringLiteral("Start"),
        QStringLiteral("ConnectToEIS"),
        QStringLiteral("NotifyPointerMotion"),
        QStringLiteral("NotifyPointerMotionAbsolute"),
        QStringLiteral("NotifyPointerButton"),
        QStringLiteral("NotifyPointerAxis"),
        QStringLiteral("NotifyPointerAxisDiscrete"),
        QStringLiteral("NotifyKeyboardKeycode"),
        QStringLiteral("NotifyKeyboardKeysym"),
        QStringLiteral("NotifyTouchDown"),
        QStringLiteral("NotifyTouchMotion"),
        QStringLiteral("NotifyTouchUp"),
    };
    bool ok = contract.methods.size() == requiredMethods.size();
    for (const QString &method : requiredMethods) {
        if (!contract.methods.contains(method)) {
            std::cerr << "Missing RemoteDesktop method " << method.toStdString() << '\n';
            ok = false;
        }
    }
    return ok
            && expectEntry(contract.methods, QStringLiteral("CreateSession"), QStringLiteral("oosa{sv}->ua{sv}"))
            && expectEntry(contract.methods, QStringLiteral("SelectDevices"), QStringLiteral("oosa{sv}->ua{sv}"))
            && expectEntry(contract.methods, QStringLiteral("Start"), QStringLiteral("oossa{sv}->ua{sv}"))
            && expectEntry(contract.methods, QStringLiteral("ConnectToEIS"), QStringLiteral("osa{sv}->h"))
            && expectEntry(contract.properties, QStringLiteral("AvailableDeviceTypes"), QStringLiteral("u"))
            && expectEntry(contract.properties, QStringLiteral("version"), QStringLiteral("u"));
}

bool verifyPortalDeclaration()
{
    QFile file(QStringLiteral(DDE_PORTAL_DECLARATION_PATH));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    return file.readAll().contains("org.freedesktop.impl.portal.RemoteDesktop");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    return verifyXml() && verifyPortalDeclaration() ? 0 : 1;
}
