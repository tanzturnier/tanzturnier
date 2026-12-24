// Nachbau der ESV-Schnittstelle zum Ausprobieren ohne Kennschlüssel.
//   esv_testserver [port] [benutzer] [kennwort] [token]
// Abfragen: ESV_BENUTZER=test ESV_KENNWORT=test ESV_TOKEN=test esv_abfrage --basis http://localhost:8097 veranstaltungen
#include "esvattrappe.h"

#include <QCoreApplication>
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
                        << ", Veranstaltung " << tz::EsvAttrappe::kVeranstaltung << "\n";
    return app.exec();
}
