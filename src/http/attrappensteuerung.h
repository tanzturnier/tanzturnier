// Steuerung der Testserver von außen (tests/behave/zertifizierung): eine JSON-Zeile auf der
// Standardeingabe je Befehl, eine JSON-Zeile als Antwort. Ohne Eingabe laufen sie wie bisher.
#pragma once

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>

#include <functional>
#include <iostream>
#include <string>
#include <thread>

namespace tz {

inline void steuereUeberEingabe(std::function<QJsonObject(const QJsonObject &)> tue)
{
    // Lesen blockiert, darum in einem eigenen Faden; ausgeführt wird im Hauptfaden.
    std::thread([tue = std::move(tue)] {
        std::string zeile;
        while (std::getline(std::cin, zeile))
            QMetaObject::invokeMethod(qApp, [tue, roh = QByteArray::fromStdString(zeile)] {
                const QJsonObject aus = tue(QJsonDocument::fromJson(roh).object());
                std::cout << QJsonDocument(aus).toJson(QJsonDocument::Compact).toStdString() << std::endl;
            });
    }).detach();
}

} // namespace tz
