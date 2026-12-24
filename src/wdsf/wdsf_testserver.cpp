// Nachbau der WDSF-API zum Ausprobieren ohne Token der WDSF.
//   wdsf_testserver [port] [token]
// Abfragen: WDSF_API_KEY=test wdsf_abfrage --basis http://localhost:8096/api/2 laender
#include "wdsfattrappe.h"

#include <QCoreApplication>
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
    QTextStream(stdout) << "WDSF-API (Nachbau): " << a.basis() << ", Token: " << token << "\n";
    return app.exec();
}
