// Empfänger zum Ausprobieren des Versands ohne echte Grafik.
//   feed_testserver [port] [schluessel] [ordner]
// Im Turnierprogramm unter „Datei → Ergebnisdaten für Grafik und Medien …“ eintragen:
// http://localhost:8096/ergebnisse und den Schlüssel. Jeder Eingang steht in einer Zeile,
// mit `ordner` liegt sein Inhalt dort als eigene Datei.
#include "feed/feedempfaenger.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QTime>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? QByteArray(argv[1]).toUShort() : 8096;
    const QByteArray schluessel = argc > 2 ? QByteArray(argv[2]) : QByteArray("test");
    const QString ordner = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QString();
    tz::FeedEmpfaenger e(schluessel);
    QTextStream aus(stdout);
    int nr = 0;
    e.neuerEingang = [&](const tz::FeedEmpfaenger::Eingang &x) {
        aus << QTime::currentTime().toString() << "  " << x.art.leftJustified(11) << x.kennung << "  Fassung " << x.version << "  " << x.status
            << "  " << x.inhalt.size() << " Byte\n";
        aus.flush();
        if (!ordner.isEmpty() && QDir().mkpath(ordner)) {
            QFile f(QDir(ordner).filePath(QStringLiteral("%1.%2").arg(++nr, 5, 10, QLatin1Char('0')).arg(x.xml ? "xml" : "json")));
            if (f.open(QIODevice::WriteOnly))
                f.write(x.inhalt);
        }
    };
    if (!e.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    aus << "Empfänger (Nachbau): " << e.adresse() << ", Schlüssel: " << schluessel << "\n";
    aus.flush();
    return app.exec();
}
