// Lizenzgenerator (docs/lizenzschluessel.md).
//   lizenzgenerator [--ordner DIR]                 Fenster
//   lizenzgenerator neu                            Geheimnis anlegen
//   lizenzgenerator geheimnis                      Geheimnis für den Bau ausgeben (64 Hexziffern)
//   lizenzgenerator ausstellen --inhaber NAME --module dtv,wdsf [--ab DATUM]
//                   (--monate N | --tage N | --bis DATUM | --unbefristet)
//   lizenzgenerator pruefen --inhaber NAME SCHLÜSSEL
// Daten als JJJJ-MM-TT. Das Kennwort wird abgefragt, für Skripte steht es in der
// Umgebungsvariable TANZTURNIER_LIZENZ_KENNWORT; nie als Argument.
#include "generatorfenster.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QStandardPaths>
#include <QTextStream>

#include <iostream>
#include <memory>
#include <string>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

using namespace tz;

namespace {

int scheitere(const QString &text)
{
    QTextStream(stderr) << text << "\n";
    return 1;
}

QString frage(const char *text)
{
    std::cerr << text << ": " << std::flush;
#ifdef Q_OS_WIN
    const HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD alt = 0;
    const bool konsole = GetConsoleMode(h, &alt);
    if (konsole)
        SetConsoleMode(h, alt & ~static_cast<DWORD>(ENABLE_ECHO_INPUT));
#else
    termios alt{};
    const bool konsole = tcgetattr(STDIN_FILENO, &alt) == 0;
    if (konsole) {
        termios still = alt;
        still.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &still);
    }
#endif
    std::string s;
    std::getline(std::cin, s);
    if (konsole) {
#ifdef Q_OS_WIN
        SetConsoleMode(h, alt);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &alt);
#endif
        std::cerr << std::endl;
    }
    if (!s.empty() && s.back() == '\r')
        s.pop_back();
#ifdef Q_OS_WIN
    if (konsole)
        return QString::fromLocal8Bit(QByteArray::fromStdString(s));
#endif
    return QString::fromStdString(s);
}

QString kennwort(bool neu, QString *fehler)
{
    if (const QString k = qEnvironmentVariable("TANZTURNIER_LIZENZ_KENNWORT"); !k.isEmpty())
        return k;
    const QString k = frage("Kennwort");
    if (neu && k != frage("Kennwort wiederholen")) {
        *fehler = QStringLiteral("Die Kennwörter sind verschieden.");
        return {};
    }
    return k;
}

QString befundText(Lizenzbefund b)
{
    switch (b) {
    case Lizenzbefund::Gueltig: return QStringLiteral("gültig");
    case Lizenzbefund::NochNicht: return QStringLiteral("echt, gilt noch nicht");
    case Lizenzbefund::Abgelaufen: return QStringLiteral("echt, abgelaufen");
    case Lizenzbefund::PasstNicht: return QStringLiteral("Name und Schlüssel passen nicht zusammen");
    case Lizenzbefund::Tippfehler: return QStringLiteral("Tippfehler im Schlüssel");
    case Lizenzbefund::NameFehlt: return QStringLiteral("--inhaber fehlt");
    case Lizenzbefund::NeueresFormat: return QStringLiteral("neueres Format");
    case Lizenzbefund::Fehlt:
    case Lizenzbefund::KeinGeheimnis:
    case Lizenzbefund::Unlesbar: break;
    }
    return QStringLiteral("kein lesbarer Lizenzschlüssel");
}

int befehlszeile(const QCommandLineParser &p, const QString &ordner)
{
    QTextStream aus(stdout);
    const QString befehl = p.positionalArguments().value(0);
    if (!QStringList{"neu", "geheimnis", "ausstellen", "pruefen"}.contains(befehl))
        return scheitere(QStringLiteral("Unbekannter Befehl „%1“, siehe --help.").arg(befehl));

    QString fehler;
    const QString k = kennwort(befehl == QLatin1String("neu"), &fehler);
    if (!fehler.isEmpty())
        return scheitere(fehler);
    if (befehl == QLatin1String("neu") && !Aussteller::erzeuge(ordner, k, &fehler))
        return scheitere(fehler);
    Aussteller a;
    if (!a.oeffne(ordner, k, &fehler))
        return scheitere(fehler);

    if (befehl == QLatin1String("neu")) {
        aus << "Geheimnis angelegt, Prüfzeichen " << a.pruefzeichen() << ". Ordner und Kennwort getrennt sichern.\n";
        return 0;
    }
    if (befehl == QLatin1String("geheimnis")) {
        aus << a.geheimnisText() << "\n";
        return 0;
    }
    if (befehl == QLatin1String("pruefen")) {
        const Lizenzpruefung e = pruefeLizenz(p.value(QStringLiteral("inhaber")), p.positionalArguments().mid(1).join(QString()),
                                              {a.geheimnis()}, QDate::currentDate());
        aus << befundText(e.befund) << "\n";
        if (e.echt())
            aus << e.lizenz.inhaber << ", " << e.lizenz.module.join(QLatin1Char(',')) << ", "
                << e.lizenz.ab.toString(Qt::ISODate) << " bis "
                << (e.lizenz.bis.isValid() ? e.lizenz.bis.toString(Qt::ISODate) : QStringLiteral("unbefristet")) << "\n";
        return e.befund == Lizenzbefund::Gueltig ? 0 : 1;
    }

    Lizenz l;
    l.inhaber = p.value(QStringLiteral("inhaber"));
    for (const QString &m : p.value(QStringLiteral("module")).toLower().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const auto &alle = lizenzmodule(); // nur bekannte: schützt vor Tippfehlern
        const QString kennung = m.trimmed();
        if (std::none_of(alle.begin(), alle.end(), [&](const Lizenzmodulinfo &i) { return i.kennung == kennung; }))
            return scheitere(QStringLiteral("Unbekanntes Modul „%1“.").arg(kennung));
        if (!l.module.contains(kennung))
            l.module << kennung;
    }
    l.ab = p.isSet(QStringLiteral("ab")) ? QDate::fromString(p.value(QStringLiteral("ab")), Qt::ISODate) : QDate::currentDate();
    if (!l.ab.isValid())
        return scheitere(QStringLiteral("--ab ist kein Datum (JJJJ-MM-TT)."));
    if (p.isSet(QStringLiteral("monate")) + p.isSet(QStringLiteral("tage")) + p.isSet(QStringLiteral("bis"))
            + p.isSet(QStringLiteral("unbefristet"))
        != 1)
        return scheitere(QStringLiteral("Genau eine Laufzeit angeben: --monate, --tage, --bis oder --unbefristet."));
    if (!p.isSet(QStringLiteral("unbefristet"))) {
        if (p.isSet(QStringLiteral("bis"))) {
            l.bis = QDate::fromString(p.value(QStringLiteral("bis")), Qt::ISODate);
        } else {
            const bool monate = p.isSet(QStringLiteral("monate"));
            const int n = p.value(monate ? QStringLiteral("monate") : QStringLiteral("tage")).toInt();
            if (n > 0)
                l.bis = monate ? lizenzendeNachMonaten(l.ab, n) : lizenzendeNachTagen(l.ab, n);
        }
        if (!l.bis.isValid())
            return scheitere(QStringLiteral("Die Laufzeit ist ungültig.")); // nie versehentlich unbefristet
    }
    QString nummer;
    const QString s = a.stelleAus(l, &nummer, &fehler);
    if (s.isEmpty())
        return scheitere(fehler);
    QTextStream(stderr) << "Lizenz " << nummer << " in lizenzen.csv eingetragen.\n";
    aus << s << "\n";
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    // Ohne Befehl das Fenster, sonst läuft es auch ohne Bildschirm.
    bool fenster = true;
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a == "--ordner")
            ++i;
        else if (!a.startsWith("--ordner="))
            fenster = false;
    }
    const std::unique_ptr<QCoreApplication> app(fenster ? new QApplication(argc, argv) : new QCoreApplication(argc, argv));
    QCoreApplication::setOrganizationName(QStringLiteral("Tanzturnier"));
    QCoreApplication::setApplicationName(QStringLiteral("Lizenzgenerator"));

    QCommandLineParser p;
    p.setApplicationDescription(QStringLiteral("Stellt Lizenzen für Tanzturnier aus. Ohne Befehl öffnet sich das Fenster."));
    p.addHelpOption();
    p.addPositionalArgument(QStringLiteral("befehl"), QStringLiteral("neu | geheimnis | ausstellen | pruefen"));
    p.addOptions({{QStringLiteral("ordner"), QStringLiteral("Ordner mit Geheimnis und Verzeichnis."), QStringLiteral("ORDNER"),
                   QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)},
                  {QStringLiteral("inhaber"), QStringLiteral("Name oder Verein."), QStringLiteral("NAME")},
                  {QStringLiteral("module"), QStringLiteral("Kennungen mit Komma: dtv,wdsf."), QStringLiteral("LISTE")},
                  {QStringLiteral("ab"), QStringLiteral("Erster Tag (Vorgabe: heute)."), QStringLiteral("DATUM")},
                  {QStringLiteral("bis"), QStringLiteral("Letzter Tag."), QStringLiteral("DATUM")},
                  {QStringLiteral("monate"), QStringLiteral("Laufzeit in Monaten."), QStringLiteral("N")},
                  {QStringLiteral("tage"), QStringLiteral("Laufzeit in Tagen."), QStringLiteral("N")},
                  {QStringLiteral("unbefristet"), QStringLiteral("Ohne Ende.")}});
    p.process(*app);
    const QString ordner = p.value(QStringLiteral("ordner"));
    if (!fenster)
        return befehlszeile(p, ordner);
    Generatorfenster f(ordner);
    if (!f.oeffne())
        return 0;
    f.show();
    return app->exec();
}
