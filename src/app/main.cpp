#include "abgleich/antwortaufzeichnung.h"
#include "esv/esvaufzeichnung.h"
#include "wdsf/wdsfaufzeichnung.h"
#include "esv/esvbestand.h"
#include "demo.h"
#include "diagnose/flugschreiber.h"
#include "assistent/bruecke.h"
#include "diagnose/waechter.h"
#include "assistentanbindung.h"
#include "diagnoseanbindung.h"
#include "fenstergroesse.h"
#include "demoturnier.h"
#include "daten/speicher.h"
#include "optikfotos.h"
#include "ordner.h"
#include "radsperre.h"
#include "tabellenoptik.h"
#include "checkinplatz.h"
#include "hauptfenster.h"
#include "heatdrawausgabe.h"
#include "sprache.h"
#include "systemfarben.h"
#include "videoausgabe.h"
#include "zertifizierungspruefstand.h"
#include "messlauf.h"
#include "videoeditor.h"
#include "videosignal.h"
#include "systemmeldung.h"
#include "updateanbindung.h"
#include "wdsflizenzen.h"
#include "wachhalten.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QMutex>
#include <QSettings>
#include <QTemporaryDir>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QTimer>

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <optional>

#ifdef Q_OS_WIN
#include <windows.h>

namespace {
// true, wenn der Aufrufer den Kanal in eine Datei oder Pipe umgeleitet hat
// (z. B. PowerShell `*> datei`). Dann darf die Konsole ihn nicht überschreiben.
bool umgeleitet(DWORD kanal)
{
    const HANDLE h = GetStdHandle(kanal);
    if (h == nullptr || h == INVALID_HANDLE_VALUE)
        return false;
    const DWORD typ = GetFileType(h);
    return typ == FILE_TYPE_DISK || typ == FILE_TYPE_PIPE;
}

// Windows-GUI-Programme haben keine Konsole: für --selbsttest,
// --druck-beispiele und --video-beispiele an die Konsole des Aufrufers hängen, damit die Ausgabe
// dort erscheint – aber nur für Kanäle, die nicht schon umgeleitet sind.
void anKonsoleHaengen()
{
    const bool out = umgeleitet(STD_OUTPUT_HANDLE);
    const bool err = umgeleitet(STD_ERROR_HANDLE);
    if (out && err)
        return;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *f = nullptr;
        if (!out)
            freopen_s(&f, "CONOUT$", "w", stdout);
        if (!err)
            freopen_s(&f, "CONOUT$", "w", stderr);
    }
}
} // namespace
#endif

namespace {
// --protokoll PFAD: alle Qt-Meldungen (qInfo/qWarning/…) zusätzlich in eine
// Datei, plattformunabhängig. Die bisherige Ausgabe bleibt erhalten.
QFile *g_protokoll = nullptr;
QtMessageHandler g_vorherigerHandler = nullptr;

void protokollHandler(QtMsgType typ, const QMessageLogContext &kontext, const QString &text)
{
    {
        static QMutex sperre;
        const QMutexLocker halte(&sperre);
        if (g_protokoll && g_protokoll->isOpen()) {
            const char *art = typ == QtWarningMsg ? "WARNUNG: "
                : typ == QtCriticalMsg            ? "FEHLER: "
                : typ == QtFatalMsg               ? "ABBRUCH: "
                                                  : "";
            g_protokoll->write(art + qFormatLogMessage(typ, kontext, text).toUtf8() + '\n');
            g_protokoll->flush();
        }
    }
    if (g_vorherigerHandler)
        g_vorherigerHandler(typ, kontext, text);
}

void warteAufVeranstaltungsordner()
{
    // Das Hinweisfenster ist das einzige: Sein Schließen darf das Programm nicht beenden.
    const bool vorher = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const QString ordner = tz::ordner::gemerkterOrdner();
    std::unique_ptr<QLabel> hinweis;
    tz::ordner::warteAufZugriff(ordner, [&] {
        tz::Flugschreiber::vermerke(QStringLiteral("Veranstaltungsordner antwortet noch nicht, warte auf den Zugriff"));
        hinweis = std::make_unique<QLabel>(QCoreApplication::translate("tz", "Warte auf den Zugriff auf den Veranstaltungsordner:\n%1\n\n"
                                                                             "Fragt das System nach der Erlaubnis, bitte zustimmen.")
                                               .arg(QDir::toNativeSeparators(ordner)));
        hinweis->setTextFormat(Qt::PlainText);
        hinweis->setWindowTitle(QStringLiteral("Tanzturnier"));
        hinweis->setMargin(24);
        hinweis->show();
    });
    if (hinweis)
        tz::Flugschreiber::vermerke(QStringLiteral("Veranstaltungsordner antwortet"));
    hinweis.reset();
    QApplication::setQuitOnLastWindowClosed(vorher);
}
} // namespace

namespace {
constexpr auto kAufruf = R"hilfe(Aufruf:
  tanzturnier                      Auswahl der Veranstaltungen im Veranstaltungsordner
  tanzturnier --help, --version    diese Übersicht oder die Versionsnummer ausgeben, ohne Fenster
  tanzturnier --checkin            nur Check-in: verbindet sich mit einer Veranstaltung im Netz
  tanzturnier --demo               mit Beispielveranstaltung
  tanzturnier --demo-turniertag [HH:MM] [--speichern DATEI]
                                   Demo mitten im Turniertag (wie der Knopf der Startseite), auf Wunsch
                                   für eine andere Uhrzeit; mit --speichern nur die Datei schreiben
  tanzturnier --selbsttest [--bildschirmfoto PFAD.png]
                                   Oberfläche durchspielen, Exit-Code 0 = bestanden
  tanzturnier --druck-beispiele ORDNER
                                   alle Druckstücke der Demo als PDF in ORDNER, ohne Fenster
  tanzturnier --demo --optikfotos ORDNER
  tanzturnier --demo --uebersichtfotos ORDNER
                                   Bildschirmfotos der echten Fenster (Sichtprüfung der Systemoptik)
  tanzturnier --video-beispiele ORDNER
                                   alle Videoeinblendungen der Demo als PNG (1920×1080) in ORDNER
  tanzturnier --video-bedienen SOCKEL  Steuerfenster mit Demodaten, von außen bedient (werkzeuge/video-bedienen.py)
  tanzturnier --video-messen       Zeichenwege der Videoausgabe (Prozessor, Grafikkarte) prüfen und messen,
                                   öffnet dafür für etwa eine halbe Minute Ausgabefenster
  tanzturnier --video-signale [bild|takt|video|ndi|omt|browser|sdi]
                                   Bildgeber für NDI, OMT, SDI und Key/Fill prüfen und messen (etwa 20 s); sendet dabei
                                   ein Testbild an NDI, OMT und die erste DeckLink-Karte, wenn vorhanden
  tanzturnier --messlauf           große Veranstaltung bedienen und messen, wie lange die Oberfläche steht (etwa 30 s)
  zusätzlich --protokoll PFAD      alle Meldungen auch in die Datei PFAD (überschrieben)
)hilfe";

// Antwortet vor QApplication: Ohne Bildschirm (Server, Container) bräche Qt dort ab, und der
// Abbruch ginge als Absturzbericht hinaus (Berichte EXX-696 und FZS-749).
bool beantworteAuskunft(int argc, char *argv[])
{
    const auto gefragt = [&](std::initializer_list<const char *> schalter) {
        return std::any_of(argv + (argc > 0), argv + argc, [&](const char *a) {
            return std::any_of(schalter.begin(), schalter.end(), [a](const char *s) { return qstrcmp(a, s) == 0; });
        });
    };
    const bool hilfe = gefragt({"--help", "-h"});
    if (!hilfe && !gefragt({"--version"}))
        return false;
#ifdef Q_OS_WIN
    anKonsoleHaengen();
    const UINT vorher = GetConsoleOutputCP(); // 0 ohne Konsole
    if (vorher)
        SetConsoleOutputCP(CP_UTF8);
#endif
    std::fputs(hilfe ? kAufruf : "Tanzturnier " TANZTURNIER_VERSION "\n", stdout);
    std::fflush(stdout);
#ifdef Q_OS_WIN
    if (vorher)
        SetConsoleOutputCP(vorher);
#endif
    return true;
}
} // namespace

namespace tz {
int assistentPruefstand(Hauptfenster &f, const QString &ordner); // assistentselbsttest.cpp
}

// Nur im normal gestarteten Programm, nie in Selbsttest, Demo und Prüfständen.
static void beginneBetrieb(tz::Hauptfenster &fenster)
{
    fenster.heatdraw()->setzeVorgabe(true); // Senden ist die Vorgabe (docs/heatdraw.md)
    fenster.update()->pruefeBeimStart();
}

int main(int argc, char *argv[])
{
    // Zweiter Prozess ohne Fenster, der bei Absturz und Hänger berichtet (docs/diagnose.md).
    if (argc > 1 && qstrcmp(argv[1], tz::Bewacht::kSchalter) == 0)
        return tz::waechterProzess(argc, argv, QStringLiteral(TANZTURNIER_VERSION));
    // Vom KI-Programm gestartet: MCP über Standardein- und -ausgabe, ohne Fenster (ADR-37).
    if (argc > 1 && qstrcmp(argv[1], tz::assistent::kSchalter) == 0)
        return tz::assistent::assistentProzess(argc, argv, QStringLiteral(TANZTURNIER_VERSION));
    if (beantworteAuskunft(argc, argv))
        return 0;
#ifdef Q_OS_WIN
    // Ohne Konsole schreibt Qt Meldungen sonst nur in den Debugger-Kanal
    // (OutputDebugString) – auch wenn stderr in eine Datei umgeleitet ist.
    if (umgeleitet(STD_ERROR_HANDLE) && qEnvironmentVariableIsEmpty("QT_FORCE_STDERR_LOGGING"))
        qputenv("QT_FORCE_STDERR_LOGGING", "1");
#endif
    // Vor QApplication: Die Startwache braucht die Namen für den Ordner der Berichte.
    QApplication::setOrganizationName(QStringLiteral("Tanzturnier"));
    QApplication::setApplicationName(QStringLiteral("Tanzturnier"));
    QApplication::setApplicationVersion(QStringLiteral(TANZTURNIER_VERSION));
    std::optional<tz::Startwache> startwache(std::in_place, QStringLiteral(TANZTURNIER_VERSION));
    QApplication app(argc, argv);
    startwache.reset();
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/branding/tanzturnier-logo.png")));
    // Schrift der Videoeinblendungen, auf jedem System dieselbe (assets/schrift/README.md).
    for (const char *datei : {":/schrift/Inter-Regular.otf", ":/schrift/Inter-Bold.otf"})
        QFontDatabase::addApplicationFont(QString::fromLatin1(datei));
    // Kein eigener Stil: Qt wählt den nativen („macos“, „windows11“). Farben der
    // Oberfläche folgen Hell/Dunkel (systemfarben.h); TANZTURNIER_FARBSCHEMA=hell|dunkel
    // erzwingt das Schema nur für diese App (Prüfen, Bildschirmfotos).
    tz::Farbschema::einrichten();
    tz::richteTabellenoptikEin();
    tz::richteRadsperreEin();
    tz::richteFenstergroesseEin();
#ifdef Q_OS_WIN
    {
        // Fließtext von Windows 11 (14 Pixel), passend zu den WinUI-Teilen.
        // Ausdrucke und Videoeinblendungen setzen Schrift und Größe selbst.
        QFont f = QApplication::font();
        f.setPointSizeF(10.5);
        QApplication::setFont(f);
    }
#endif
    const QStringList argumente = app.arguments();
    // Testläufe und Beispielausgaben: nie der Schlüsselbund dieses Rechners, auch nicht nach setzeGeheimspeicher(nullptr).
    if (std::any_of(argumente.begin(), argumente.end(), [](const QString &a) {
            return a == QLatin1String("--selbsttest") || a == QLatin1String("--messlauf") || a == QLatin1String("--zertifizierung-pruefstand")
                   || a == QLatin1String("--druck-beispiele") || a.startsWith(QLatin1String("--video-"));
        }))
        qputenv("TANZTURNIER_OHNE_SCHLUESSELBUND", "1");
    // Selbsttest und Beispielausgaben prüfen deutsche Texte, nur der Teil „layout“ misst auch englische.
    const bool festDeutsch = qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") != QLatin1String("layout") && std::any_of(argumente.begin(), argumente.end(), [](const QString &a) {
        return a == QLatin1String("--selbsttest") || a == QLatin1String("--druck-beispiele") || a.startsWith(QLatin1String("--video-"));
    });
    tz::richteSpracheEin(festDeutsch ? tz::Oberflaechensprache::Deutsch : tz::gewaehlteSprache());
#ifdef Q_OS_WIN
    if (argumente.contains(QStringLiteral("--selbsttest")) || argumente.contains(QStringLiteral("--druck-beispiele"))
        || argumente.contains(QStringLiteral("--video-beispiele")) || argumente.contains(QStringLiteral("--video-messen"))
        || argumente.contains(QStringLiteral("--video-signale")))
        anKonsoleHaengen();
#endif
    QFile protokollDatei;
    if (const qsizetype p = argumente.indexOf(QStringLiteral("--protokoll")); p >= 0 && p + 1 < argumente.size()) {
        protokollDatei.setFileName(argumente.at(p + 1));
        if (protokollDatei.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            g_protokoll = &protokollDatei;
            g_vorherigerHandler = qInstallMessageHandler(protokollHandler);
        } else {
            qWarning("Protokolldatei %s nicht schreibbar: %s", qPrintable(protokollDatei.fileName()),
                     qPrintable(protokollDatei.errorString()));
        }
    }
    // Vor dem Schließen der Datei wieder abmelden (auch bei frühem return).
    struct Abmelden {
        ~Abmelden()
        {
            if (g_protokoll) {
                qInstallMessageHandler(g_vorherigerHandler);
                g_protokoll = nullptr;
            }
        }
    } abmelden;
    if (const qsizetype b = argumente.indexOf(QStringLiteral("--druck-beispiele")); b >= 0 && b + 1 < argumente.size()) {
        QStringList bericht;
        const int fehler = tz::schreibeDruckBeispiele(argumente.at(b + 1), &bericht);
        for (const QString &z : bericht)
            qInfo("%s", qPrintable(z));
        return fehler ? 1 : 0;
    }
    if (const qsizetype b = argumente.indexOf(QStringLiteral("--video-beispiele")); b >= 0 && b + 1 < argumente.size()) {
        QStringList bericht;
        const int fehler = tz::schreibeVideoBeispiele(argumente.at(b + 1), &bericht);
        for (const QString &z : bericht)
            qInfo("%s", qPrintable(z));
        return fehler ? 1 : 0;
    }
    // Nur die Proben der Videovorlagen und ihres Editors (ADR-29); schneller Teil von --video-beispiele.
    if (const qsizetype b = argumente.indexOf(QStringLiteral("--video-vorlagen")); b >= 0 && b + 1 < argumente.size()) {
        QStringList bericht;
        const int fehler = tz::pruefeVideoEditor(argumente.at(b + 1), &bericht);
        for (const QString &z : bericht)
            qInfo("%s", qPrintable(z));
        return fehler ? 1 : 0;
    }
    if (argumente.contains(QStringLiteral("--video-messen"))) {
        int fehler = 0;
        for (const QString &z : tz::messeVideowege(&fehler))
            qInfo("%s", qPrintable(z));
        return fehler ? 1 : 0;
    }
    if (argumente.contains(QStringLiteral("--video-pruefstand"))) {
        // Eigener Einstellungsordner: Der Prüfstand löscht und setzt Farben.
        QTemporaryDir einstellungen;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, einstellungen.path());
        return tz::starteVideoPruefstand();
    }
    if (const bool messlauf = argumente.contains(QStringLiteral("--messlauf")); messlauf || argumente.contains(QStringLiteral("--zertifizierung-pruefstand"))) {
        // Alles Eigene in einen Wegwerfordner: Einstellungen, Regelwerke, Veranstaltungen.
        QTemporaryDir eigen;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, eigen.path());
        QSettings().setValue(QStringLiteral("digi/browserwertung"), true); // die Prüfschritte werten über http, ab Werk ist das aus
        qputenv("TANZTURNIER_REGELWERKE", eigen.filePath(QStringLiteral("regelwerke")).toLocal8Bit());
        qputenv("TANZTURNIER_VERANSTALTUNGEN", eigen.filePath(QStringLiteral("veranstaltungen")).toLocal8Bit());
        qputenv("TANZTURNIER_KEIN_NETZ", "1"); // nichts im Hallennetz ankündigen
        qputenv("XDG_DATA_HOME", eigen.path().toLocal8Bit()); // Zähler der Ergebnisdaten (Linux)
        tz::wdsfPrueferErsatz() = {QUrl(QStringLiteral("http://localhost:9/api/2")), eigen.filePath(QStringLiteral("kein-wdsf-bestand.tzb"))};
        return messlauf ? tz::starteMesslauf() : tz::starteZertifizierungspruefstand();
    }
    // Protokoll und Wächter: Ein Absturz meldet sich selbst (docs/diagnose.md). Hier angelegt,
    // damit beide auch den Abbau der Fenster noch begleiten.
    struct Aufzeichnung {
        std::unique_ptr<tz::Bewacht> bewacht;
        void beginne(QApplication &app)
        {
            tz::verhindereDrosselung();
            if (!tz::Flugschreiber::starte(tz::Flugschreiber::standardBasis(), QCoreApplication::applicationVersion()))
                return;
            bewacht = std::make_unique<tz::Bewacht>(QCoreApplication::applicationVersion());
            // Abmelden oder Herunterfahren: Das System wartet nicht auf das Ende des Programms.
            QObject::connect(&app, &QGuiApplication::commitDataRequest, bewacht.get(), &tz::Bewacht::abmelden, Qt::DirectConnection);
        }
        ~Aufzeichnung()
        {
            tz::Flugschreiber::beende();
            bewacht.reset();
        }
    } aufzeichnung;
    if (const qsizetype b = argumente.indexOf(QStringLiteral("--video-bedienen")); b >= 0 && b + 1 < argumente.size()) {
        QTemporaryDir einstellungen; // wie beim Prüfstand
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, einstellungen.path());
        // Hier arbeitet jemand wie am echten Programm: Abstürze melden, anders als bei den Prüfläufen.
        aufzeichnung.beginne(app);
        tz::Flugschreiber::vermerke(QStringLiteral("Bedienprobe mit Demodaten (--video-bedienen)"));
        return tz::starteVideoBedienung(argumente.at(b + 1));
    }
    if (const qsizetype s = argumente.indexOf(QStringLiteral("--video-signale")); s >= 0) {
        const QString nur = argumente.value(s + 1);
        int fehler = 0;
        for (const QString &z : tz::pruefeVideosignale(&fehler, nur.startsWith(QLatin1Char('-')) ? QString() : nur))
            qInfo("%s", qPrintable(z));
        return fehler ? 1 : 0;
    }
    const bool selbsttest = argumente.contains(QStringLiteral("--selbsttest"));
    tz::Systemmeldung::setzeNativ(!selbsttest && QGuiApplication::platformName() != QLatin1String("offscreen")
                            && qEnvironmentVariable("TANZTURNIER_OPTIK") != QLatin1String("qt"));
    const bool demo = argumente.contains(QStringLiteral("--demo"));
    QString bildPfad;
    const qsizetype i = argumente.indexOf(QStringLiteral("--bildschirmfoto"));
    if (i >= 0 && i + 1 < argumente.size())
        bildPfad = argumente.at(i + 1);

    // Er schaltet Einstellungen um (Expertenmodus, Fenstergrößen): nie in die echten des Benutzers.
    QTemporaryDir selbsttestEinstellungen;
    if (selbsttest) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, selbsttestEinstellungen.path());
    }
    // Der Selbsttest spielt Regelwerke ein: nie in den echten Benutzerordner.
    QTemporaryDir selbsttestRegelwerke;
    if (selbsttest && qEnvironmentVariableIsEmpty("TANZTURNIER_REGELWERKE"))
        qputenv("TANZTURNIER_REGELWERKE", selbsttestRegelwerke.path().toLocal8Bit());
    // Er tippt auch MIN und DTV-IDs ein: nie die echte WDSF fragen, nie den Bestand dieses Rechners lesen.
    if (selbsttest)
        tz::wdsfPrueferErsatz() = {QUrl(QStringLiteral("http://localhost:9/api/2")), selbsttestRegelwerke.filePath(QStringLiteral("kein-wdsf-bestand.tzb"))};
    // Ebenso der Veranstaltungsordner: Die Auswahl ordnet dort Dateien ein.
    QTemporaryDir selbsttestVeranstaltungen;
    if (selbsttest)
        qputenv("TANZTURNIER_VERANSTALTUNGEN", selbsttestVeranstaltungen.path().toLocal8Bit());

    // Prüfläufe schreiben nichts auf und melden nichts.
    const bool pruefung = selbsttest || argumente.contains(QStringLiteral("--speichern")) || argumente.contains(QStringLiteral("--optikfotos"))
        || argumente.contains(QStringLiteral("--uebersichtfotos"));
    if (!pruefung)
        aufzeichnung.beginne(app);
    // Vor dem Hauptfenster: Seine Zeitgeber sollen während des Wartens noch nicht laufen.
    if (!pruefung && !demo)
        warteAufVeranstaltungsordner();

    auto hauptfenster = std::make_unique<tz::Hauptfenster>();
    tz::Hauptfenster &fenster = *hauptfenster; // nur bis zum ersten Sprachwechsel
    // Check-in-Platz: Das Hauptfenster bleibt verborgen und liefert Netz, Druck und Updates.
    if (argumente.contains(QStringLiteral("--checkin")) && !selbsttest) {
        fenster.zeigeAuswahl();
        tz::CheckinPlatz platz(fenster);
#ifdef Q_OS_MACOS
        tz::zentriere(&platz);
#endif
        platz.show();
        fenster.update()->pruefeBeimStart();
        fenster.diagnose()->starte();
        return app.exec();
    }
    // Vor dem Anzeigen: Ist beim ersten show() die Arbeitsansicht vorn, verschiebt Qt auf macOS mit den eingebetteten
    // nativen Ansichten (QWindowContainer) das ganze Fenster bis an den rechten Rand.
    const bool auswahl = !selbsttest && !demo && !argumente.contains(QStringLiteral("--demo-turniertag"));
    if (auswahl)
        fenster.zeigeAuswahl(); // Veranstaltung aus dem Veranstaltungsordner wählen
#ifdef Q_OS_MACOS
    if (!selbsttest)
        tz::zentriere(&fenster);
#endif
    fenster.show();
    const bool serverOk = fenster.starteServer();

    if (const qsizetype o = argumente.indexOf(QStringLiteral("--demo-turniertag")); o >= 0) {
        QDateTime jetzt = QDateTime::currentDateTime();
        if (const QTime uhr = QTime::fromString(argumente.value(o + 1), QStringLiteral("HH:mm")); uhr.isValid())
            jetzt.setTime(uhr);
        QStringList bericht;
        const tz::Veranstaltung v = tz::laufendeDemoVeranstaltung(jetzt, &bericht);
        for (const QString &zeile : std::as_const(bericht))
            qInfo("Demo: %s", qPrintable(zeile));
        if (const qsizetype s = argumente.indexOf(QStringLiteral("--speichern")); s >= 0 && s + 1 < argumente.size()) {
            QString fehler;
            if (tz::speichere(v, argumente.at(s + 1), &fehler))
                return bericht.isEmpty() ? 0 : 2;
            qWarning("%s", qPrintable(fehler));
            return 1;
        }
        fenster.setzeVeranstaltung(v);
    } else if (demo) {
        fenster.setzeVeranstaltung(tz::demoVeranstaltung());
        fenster.zeigeSeite(tz::Seitenart::Runden, 0);
    } else if (auswahl) {
        beginneBetrieb(fenster);
    }
    // Fotos der echten Fenster (mit Titelleiste und Systemmaterial) für die
    // Sichtprüfung auf macOS und Windows; nur zusammen mit --demo.
    if (const qsizetype o = argumente.indexOf(QStringLiteral("--optikfotos")); demo && o >= 0 && o + 1 < argumente.size()) {
        const QString ziel = argumente.at(o + 1);
        QTimer::singleShot(1500, &app, [&app, &fenster, ziel] { app.exit(tz::schreibeOptikFotos(fenster, ziel)); });
        return app.exec();
    }
    if (const qsizetype o = argumente.indexOf(QStringLiteral("--uebersichtfotos")); demo && o >= 0 && o + 1 < argumente.size()) {
        const QString ziel = argumente.at(o + 1);
        QTimer::singleShot(300, &app, [&app, &fenster, ziel] { app.exit(tz::schreibeUebersichtFotos(fenster, ziel)); });
        return app.exec();
    }
    if (!selbsttest) { // Gesamtliste der Lizenzträger, aufgezeichnete Antworten: nach sieben Tagen weg, auch ohne neuen Abruf
        tz::loescheAbgelaufenenEsvBestand(tz::esvBestandDatei());
        for (const QString &ordner : {tz::esvAntwortOrdner(), tz::wdsfAntwortOrdner()})
            tz::loescheAbgelaufeneAntworten(ordner);
    }
    if (selbsttest) {
        QTimer::singleShot(300, &app, [&app, &fenster, serverOk, bildPfad] {
            app.exit(tz::selbsttest(fenster, serverOk, bildPfad));
        });
    }
    if (const qsizetype o = argumente.indexOf(QStringLiteral("--assistent-pruefstand")); o >= 0 && o + 1 < argumente.size())
        return tz::assistentPruefstand(fenster, argumente.at(o + 1));
    fenster.diagnose()->starte();
    if (!selbsttest && !demo)
        fenster.assistent()->starte();
    int code = app.exec();
    // Sprachwechsel auf der Startseite: Die Texte entstehen beim Aufbau der Fenster,
    // also ein neues Hauptfenster an derselben Stelle. Das alte bleibt bis dahin stehen.
    while (hauptfenster->sprachwechselGewuenscht()) {
        tz::richteSpracheEin(tz::gewaehlteSprache());
        auto neu = std::make_unique<tz::Hauptfenster>();
        neu->setzeVeranstaltungsordner(hauptfenster->veranstaltungsordner(), false);
        neu->zeigeAuswahl();
        neu->auswahlSeite()->markiere(hauptfenster->auswahlSeite()->gewaehlterPfad());
        neu->restoreGeometry(hauptfenster->saveGeometry());
        neu->show();
        hauptfenster = std::move(neu); // gibt die Ports des Webservers frei
        hauptfenster->starteServer();
        beginneBetrieb(*hauptfenster);
        hauptfenster->diagnose()->starte();
        hauptfenster->assistent()->starte();
        code = app.exec();
    }
    return code;
}
