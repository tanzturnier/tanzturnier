// Nachbau der ESV-Schnittstelle zum Ausprobieren ohne Kennschlüssel.
//   esv_testserver [port] [benutzer] [kennwort] [token]
// Abfragen: ESV_BENUTZER=test ESV_KENNWORT=test ESV_TOKEN=test esv_abfrage --basis http://localhost:8097 veranstaltungen
#include "esvattrappe.h"

#include "http/attrappensteuerung.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QTextStream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? QByteArray(argv[1]).toUShort() : 8097;
    const QByteArray benutzer = argc > 2 ? QByteArray(argv[2]) : QByteArray("test");
    const QByteArray kennwort = argc > 3 ? QByteArray(argv[3]) : QByteArray("test");
    const QByteArray token = argc > 4 ? QByteArray(argv[4]) : QByteArray("test");
    tz::EsvAttrappe a(benutzer, kennwort, token);
    if (!a.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    QTextStream(stdout) << "ESV (Nachbau): " << a.basis() << ", Benutzer: " << benutzer << ", Kennwort: " << kennwort << ", Token: " << token
                        << ", Veranstaltung " << tz::EsvAttrappe::kVeranstaltung << Qt::endl;
    tz::steuereUeberEingabe([&](const QJsonObject &o) {
        // Stellschrauben, soweit genannt; „ersatz“: Medienname → Antwort (null = wieder die erfundene)
        if (o.contains("antworteMit"))
            a.antworteMit = o["antworteMit"].toInt();
        if (o.contains("nurLevel1"))
            a.nurLevel1 = o["nurLevel1"].toBool();
        const QJsonObject ersatz = o["ersatz"].toObject();
        for (auto e = ersatz.begin(); e != ersatz.end(); ++e) {
            if (e->isNull())
                a.ersatz.remove(e.key().toUtf8());
            else
                a.ersatz[e.key().toUtf8()] = QJsonDocument(e->toObject()).toJson(QJsonDocument::Compact);
        }
        const QJsonObject stand{{"anfragen", QJsonArray::fromStringList(a.anfragen)}, {"rumpf", QJsonDocument::fromJson(a.rumpf).object()},
                                {"userAgent", QString::fromUtf8(a.userAgents.value(a.userAgents.size() - 1))}, {"inhaltstyp", QString::fromUtf8(a.inhaltstyp)},
                                {"pruefsumme", QString::fromUtf8(a.pruefsumme)}, {"endergebnisse", a.endergebnisse}};
        if (o["leeren"].toBool()) {
            a.anfragen.clear();
            a.rumpf.clear();
            a.pruefsumme.clear();
            a.endergebnisse = 0;
        }
        return stand;
    });
    return app.exec();
}
