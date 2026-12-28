// Nachbau der WDSF-API zum Ausprobieren ohne Token der WDSF.
//   wdsf_testserver [port] [token]
// Abfragen: WDSF_API_KEY=test wdsf_abfrage --basis http://localhost:8096/api/2 laender
#include "wdsfattrappe.h"

#include "http/attrappensteuerung.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QTextStream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? QByteArray(argv[1]).toUShort() : 8096;
    const QByteArray token = argc > 2 ? QByteArray(argv[2]) : QByteArray("test");
    tz::WdsfAttrappe a(token);
    if (!a.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    QTextStream(stdout) << "WDSF-API (Nachbau): " << a.basis() << ", Token: " << token << Qt::endl;
    tz::steuereUeberEingabe([&](const QJsonObject &o) {
        // Stellschrauben und Bestand, soweit genannt; Teilnehmer und Offizielle tragen „id“ und „competitionId“.
        if (o.contains("antworteMit"))
            a.antworteMit = o["antworteMit"].toInt();
        if (o.contains("nurLesen"))
            a.nurLesen = o["nurLesen"].toBool();
        if (o.contains("wettbewerbsangaben"))
            a.wettbewerbsangaben = o["wettbewerbsangaben"].toObject();
        const auto bestand = [&](const char *name, QMap<int, QJsonObject> &ziel) {
            if (!o.contains(QLatin1String(name)))
                return;
            ziel.clear();
            for (const QJsonValue &w : o[QLatin1String(name)].toArray())
                ziel[w["id"].toInt()] = w.toObject();
        };
        bestand("teilnehmer", a.teilnehmer);
        bestand("offizielle", a.offizielle);
        const QJsonObject listen = o["listen"].toObject();
        for (auto e = listen.begin(); e != listen.end(); ++e)
            a.listen[e.key().toUtf8()] = e->toArray();
        QJsonArray geschrieben;
        for (const auto &g : a.geschrieben)
            geschrieben << QJsonObject{{"zeile", g.zeile}, {"typ", QString::fromUtf8(g.typ)}, {"inhalt", g.inhalt}};
        const QJsonObject stand{{"anfragen", QJsonArray::fromStringList(a.anfragen)}, {"geschrieben", geschrieben},
                                {"teilnehmer", [&] {
                                     QJsonArray l;
                                     for (const QJsonObject &t : std::as_const(a.teilnehmer))
                                         l << t;
                                     return l;
                                 }()}};
        if (o["leeren"].toBool()) {
            a.anfragen.clear();
            a.geschrieben.clear();
        }
        return stand;
    });
    return app.exec();
}
