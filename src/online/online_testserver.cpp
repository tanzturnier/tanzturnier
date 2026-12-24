// Empfänger zum Ausprobieren der Übertragung ohne das echte Online-Tool.
//   online_testserver [port] [schluessel]
// Im Turnierprogramm unter „Zeitplan → Online-Tool …“ eintragen:
// http://localhost:8095 und den Schlüssel. Jeder neue Stand wird ausgegeben.
#include "onlineempfaenger.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QTextStream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? QByteArray(argv[1]).toUShort() : 8095;
    const QByteArray schluessel = argc > 2 ? QByteArray(argv[2]) : QByteArray("test");
    tz::OnlineEmpfaenger e(schluessel, QStringLiteral("Testveranstaltung"));
    QTextStream aus(stdout);
    e.neuerStand = [&] {
        aus << "--- Stand " << e.angenommen << ": " << e.stand["veranstaltung"].toObject()["titel"].toString() << "\n";
        for (const auto &w : e.stand["bloecke"].toArray()) {
            const QJsonObject b = w.toObject();
            aus << b["tag"].toString() << "  " << b["flaeche"].toString().leftJustified(3) << " "
                << b["geplant"].toString().mid(11, 5).leftJustified(6) << b["stand"].toString().leftJustified(8)
                << b["istBeginn"].toString().mid(11, 5).leftJustified(6) << b["turnier"].toString() << "  " << b["text"].toString() << "\n";
        }
        aus.flush();
    };
    if (!e.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    aus << "Online-Tool (Nachbau): http://localhost:" << e.port() << ", Schlüssel: " << schluessel << "\n";
    aus.flush();
    return app.exec();
}
