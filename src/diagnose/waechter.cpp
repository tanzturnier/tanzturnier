#include "diagnose/waechter.h"

#include "diagnose/absturz.h"
#include "diagnose/bericht.h"
#include "diagnose/berichtsender.h"
#include "diagnose/flugschreiber.h"

#include <QAtomicInteger>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QProcess>
#include <QScopeGuard>
#include <QThread>
#include <QUuid>
#include <QXmlStreamReader>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <system_error>
#include <optional>
#include <utility>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <pwd.h>
#include <unistd.h>
#endif

namespace tz {

namespace {

int hakt() // Sekunden ohne Lebenszeichen
{
    const int s = qEnvironmentVariableIntValue("TANZTURNIER_HAENGER_S"); // Tests
    return s > 0 ? s : 20;
}
int ueberlastAb() // Sekunden, die dem Wächter selbst fehlen müssen
{
    const int s = qEnvironmentVariableIntValue("TANZTURNIER_UEBERLAST_S"); // Tests
    return s > 0 ? s : hakt() / 2;
}
constexpr int kHaengerHoechstens = 3;     // Berichte je Lauf
constexpr int kHaengerAufgeben = 300;     // s: dann berichten, auch wenn es noch hängt
constexpr int kSendenHoechstens = 60'000; // ms, danach schickt es der nächste Programmstart
#ifdef Q_OS_MACOS
constexpr int kAufSystemberichtWarten = 8'000; // ms
#endif
#ifdef Q_OS_WIN
constexpr int kAufWindowsWarten = 8'000; // ms, Windows trägt Abstürze mit Verzögerung ein
#endif

constexpr auto kPulsdatei = "puls.dat"; // Zähler des Nebenfadens, geht nicht in den Bericht
constexpr auto kNebenpuls = std::chrono::milliseconds(500); // halber Takt des Wächters
constexpr int kStillstandVermerke = 20; // je Lauf, die Drosselung kann stundenlang dauern
constexpr int kUeberlastHoechstens = 20; // je Lauf, danach wird kein Stapel mehr festgehalten
using Pulszaehler = QBasicAtomicInteger<quint32>;
static_assert(sizeof(Pulszaehler) == sizeof(quint32));

bool lebt(qint64 pid)
{
#ifdef Q_OS_WIN
    const HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, DWORD(pid));
    if (!p)
        return false;
    const bool ja = WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
    CloseHandle(p);
    return ja;
#else
    return ::kill(pid_t(pid), 0) == 0 || errno == EPERM;
#endif
}

#ifdef Q_OS_WIN
// Manche Abbrüche gehen am Absturzfang vorbei und hinterlassen keinen Stapel. Der Endcode bleibt.
QString endcodeText(DWORD code)
{
    const char *was = "";
    switch (code) {
    case 1: was = ", vermutlich von außen beendet, etwa im Task-Manager"; break;
    case 0xFFFFFFFF: was = ", vermutlich von einem Skript oder anderen Programm beendet"; break; // Stop-Process, Process.Kill
    case 0xC000027B: was = ", Fehler in der WinUI-Oberfläche"; break;
    case 0xC0000374: was = ", Speicherverwaltung beschädigt"; break;
    case 0xC0000409: was = ", Sofortabbruch"; break;
    case 0xC0000602: was = ", Sofortabbruch"; break;
    case 0xC000041D: was = ", Ausnahme in einer Fensternachricht"; break;
    case 0xC00000FD: was = ", Stapel übergelaufen"; break;
    }
    return QStringLiteral("Endcode 0x%1%2").arg(QString::number(code, 16).toUpper().rightJustified(8, u'0'), QString::fromUtf8(was));
}
#endif

qint64 liesEingabe(char *ziel, qint64 platz)
{
#ifdef Q_OS_WIN
    DWORD n = 0;
    return ReadFile(GetStdHandle(STD_INPUT_HANDLE), ziel, DWORD(platz), &n, nullptr) ? qint64(n) : 0;
#else
    ssize_t n;
    do
        n = ::read(STDIN_FILENO, ziel, size_t(platz));
    while (n < 0 && errno == EINTR);
    return n;
#endif
}

QString waechterProgramm()
{
#ifdef Q_OS_LINUX
    // Im AppImage läuft das Programm unter Umständen über einen mitgelieferten Lader.
    if (const QString a = qEnvironmentVariable("APPIMAGE"); !a.isEmpty())
        return a;
#endif
    return QCoreApplication::applicationFilePath();
}

QStringList waechterArgumente(const QString &marke)
{
    return {QLatin1String(Bewacht::kSchalter), Flugschreiber::basis(), Flugschreiber::lauf(),
            QString::number(QCoreApplication::applicationPid()), marke};
}

QString g_startVersion;
QtMessageHandler g_vorStart = nullptr;

// Läuft im abbrechenden Programm, kurz vor abort(): Speicher und Dateien gehen hier noch.
void berichteStartabbruch(const QString &text)
{
    if (!Flugschreiber::starte(Flugschreiber::standardBasis(), g_startVersion))
        return;
    QStringList schalter; // nur Schalter, keine Dateinamen
    for (const QString &a : QCoreApplication::arguments().mid(1))
        if (a.startsWith(QLatin1String("--")))
            schalter << a.section(QLatin1Char('='), 0, 0);
    Flugschreiber::vermerke(QStringLiteral("Abbruch beim Start, Schalter: %1; QT_QPA_PLATFORM: %2")
                                .arg(schalter.isEmpty() ? QStringLiteral("keine") : schalter.join(QLatin1Char(' ')),
                                     qEnvironmentVariable("QT_QPA_PLATFORM", QStringLiteral("nicht gesetzt"))));
    Flugschreiber::vermerke(QStringLiteral("ABBRUCH: ") + text);
    const QString marke = QUuid::createUuid().toString(QUuid::Id128);
    richteAbsturzfangEin(Flugschreiber::lauf(), g_startVersion, marke);
    // Leere Eingabe: Der Wächter hält die Verbindung gleich für abgerissen, wartet auf das Ende
    // dieses Prozesses und berichtet.
    QProcess p;
    p.setProgram(waechterProgramm());
    p.setArguments(waechterArgumente(marke));
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    if (!p.startDetached())
        Flugschreiber::vermerke(QStringLiteral("Wächter: %1").arg(p.errorString()));
}

void startmeldung(QtMsgType typ, const QMessageLogContext &kontext, const QString &text)
{
    static std::atomic_flag schon;
    if (typ == QtFatalMsg && !schon.test_and_set())
        berichteStartabbruch(text);
    if (g_vorStart)
        g_vorStart(typ, kontext, text);
#ifdef Q_OS_WIN
    // Qt beendet das Programm hier mit __fastfail, am Absturzfang vorbei. Unser abort() geht
    // hindurch und hinterlässt Stapel und Minidump.
    if (typ == QtFatalMsg && Flugschreiber::laeuft())
        std::abort();
#endif
}

qint64 fehlendeZeit(int takte, qint64 verstrichenMs) { return qMax<qint64>(0, verstrichenMs - takte * 1000LL); }

class Wache : public QObject {
public:
    Wache(QString basis, QString lauf, qint64 pid) : m_basis(std::move(basis)), m_lauf(std::move(lauf)), m_pid(pid)
    {
#ifdef Q_OS_WIN
        // Gleich öffnen: Nach dem Ende gäbe es den Prozess unter dieser Nummer nicht mehr.
        m_prozess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, DWORD(pid));
#endif
        m_pulsdatei.setFileName(m_lauf + QLatin1Char('/') + QLatin1String(kPulsdatei));
        if (m_pulsdatei.open(QIODevice::ReadOnly)) // fehlt nach einem Abbruch beim Start
            m_nebenpuls = reinterpret_cast<const Pulszaehler *>(m_pulsdatei.map(0, sizeof(Pulszaehler)));
        // Gezählt wird in Takten dieses Prozesses, nicht nach der Uhr: Nach dem
        // Ruhezustand des Rechners stünde sonst jedes Mal ein Hänger im Bericht.
        m_seitPuls.start();
        m_takt.setInterval(1000);
        connect(&m_takt, &QTimer::timeout, this, &Wache::takt);
        m_takt.start();
        m_leser.reset(QThread::create([this] {
            QByteArray rest;
            char b[256];
            for (qint64 n; (n = liesEingabe(b, sizeof b)) > 0;) {
                rest += QByteArray(b, n);
                for (qsizetype e; (e = rest.indexOf('\n')) >= 0; rest.remove(0, e + 1))
                    QMetaObject::invokeMethod(this, [this, z = rest.left(e)] { empfange(z); }, Qt::QueuedConnection);
            }
            QMetaObject::invokeMethod(this, [this] { abgerissen(); }, Qt::QueuedConnection);
        }));
        m_leser->start();
    }
    ~Wache() override
    {
        m_leser->wait();
#ifdef Q_OS_WIN
        if (m_prozess)
            CloseHandle(m_prozess);
#endif
    }

private:
#ifdef Q_OS_WIN
    std::optional<DWORD> endcode() const // leer: unbekannt
    {
        DWORD code = 0;
        if (m_prozess && WaitForSingleObject(m_prozess, 0) == WAIT_OBJECT_0 && GetExitCodeProcess(m_prozess, &code))
            return code;
        return {};
    }

    void holeEintrag()
    {
        const QString programm = QFileInfo(QCoreApplication::applicationFilePath()).fileName(); // dieselbe Datei
        QElapsedTimer u;
        for (u.start(); u.elapsed() < kAufWindowsWarten; QThread::msleep(500)) {
            const QString text = holeWindowsEintrag(programm, m_pid);
            if (text.isEmpty())
                continue;
            if (QFile f(m_lauf + QLatin1Char('/') + QLatin1String(kWindowsText)); f.open(QIODevice::WriteOnly))
                f.write(text.toUtf8());
            return;
        }
        notiere(QStringLiteral("kein Eintrag im Windows-Protokoll"));
    }
#endif

    void empfange(const QByteArray &zeile)
    {
        if (zeile == "ende")
            m_ende = true;
        else if (zeile == "abmelden")
            m_abgemeldet = true;
        if (m_ohne >= hakt() && m_haengt) { // wieder da
            const int takte = m_ohne + m_still;
            const qint64 ms = m_seitPuls.elapsed();
            notiere(QStringLiteral("reagiert wieder nach %1 s (nach der Uhr %2 s, dem Wächter fehlten %3 s)")
                        .arg(m_ohne).arg(ms / 1000).arg(fehlendeZeit(takte, ms) / 1000));
            if (rechnerUeberlastet(takte, ms)) {
                // Nur hier: Wer weiter hängt oder beendet wird, geht trotzdem in einen Bericht.
                notiere(QStringLiteral("Rechner überlastet, auch der Wächter kam kaum voran: kein Bericht"));
                m_haengt = false;
                ++m_ueberlast;
            } else {
                berichteHaenger(QStringLiteral("Das Programm hat %1 Sekunden nicht reagiert und lief danach weiter.").arg(m_ohne));
            }
        }
        m_seitPuls.start();
        m_ohne = 0;
        meldeStillstand();
    }

    void meldeStillstand()
    {
        if (m_still >= hakt() && m_vermerke < kStillstandVermerke) {
            ++m_vermerke;
            notiere(QStringLiteral("Programm stand %1 s ganz still, vom System angehalten oder gedrosselt: kein Hänger").arg(m_still));
        }
        m_still = 0;
    }

    // macOS drosselt Programme im Hintergrund (App Nap), diesen Prozess aber nicht. Ein Takt
    // zählt deshalb nur, wenn wenigstens der Nebenfaden des Programms gelaufen ist.
    bool programmLief()
    {
        if (!m_nebenpuls)
            return true;
        const quint32 stand = m_nebenpuls->loadRelaxed();
        return std::exchange(m_letzterStand, stand) != stand;
    }

    void takt()
    {
        if (!programmLief()) {
            ++m_still;
            return;
        }
        ++m_ohne;
        if (m_ohne == hakt() && !m_haengt && m_haenger < kHaengerHoechstens && m_ueberlast < kUeberlastHoechstens) {
            m_haengt = true;
            notiere(QStringLiteral("kein Lebenszeichen seit %1 s, Stapel wird festgehalten").arg(m_ohne));
            halteStapelFest(m_pid, m_lauf);
        } else if (m_haengt && m_ohne == kHaengerAufgeben) {
            berichteHaenger(QStringLiteral("Das Programm reagiert seit %1 Sekunden nicht.").arg(m_ohne));
        }
    }

    void berichteHaenger(const QString &text)
    {
        m_haengt = false;
        ++m_haenger;
        if (automatischErlaubt(m_basis))
            berichte(QStringLiteral("haenger"), text);
    }

    void abgerissen()
    {
        m_takt.stop();
        if (m_ende)
            return beende();
        QElapsedTimer u;
        u.start();
        while (lebt(m_pid) && u.elapsed() < 30'000) // schreibt vielleicht noch den Stapel
            QThread::msleep(100);
        if (m_abgemeldet || QFile::exists(m_lauf + QLatin1Char('/') + QLatin1String(kVonAussen))) {
            notiere(QStringLiteral("von außen beendet (Abmelden, Herunterfahren)"));
            QFile f(m_lauf + QLatin1Char('/') + QLatin1String(Flugschreiber::kEnde));
            if (f.open(QIODevice::WriteOnly))
                f.write("von aussen\n");
            return beende();
        }
        const bool stapel = QFile::exists(m_lauf + QLatin1Char('/') + QLatin1String(kAbsturzText));
        QString zusatz;
#ifdef Q_OS_WIN
        const std::optional<DWORD> code = endcode();
        if (code)
            zusatz = QStringLiteral(" (%1)").arg(endcodeText(*code));
#endif
        notiere((stapel ? QStringLiteral("abgestürzt") : QStringLiteral("ohne Absturzmeldung verschwunden")) + zusatz);
#ifdef Q_OS_MACOS
        holeSystembericht();
#elif defined(Q_OS_WIN)
        // Mit Stapel ist alles bekannt, und unser Absturzfang verhindert den Eintrag. Fehlercodes
        // des Systems beginnen mit 8 bis F; wer von außen beendet, hinterlässt meist 1 oder FFFFFFFF.
        if (!stapel && (!code || (*code >= 0x80000000 && *code != 0xFFFFFFFF)))
            holeEintrag();
#endif
        if (!automatischErlaubt(m_basis))
            return beende();
        const QString nummer = berichte(stapel ? QStringLiteral("absturz") : QStringLiteral("beendet"),
                                        m_haengt ? QStringLiteral("Das Programm hing und wurde dann beendet.")
                                        : stapel ? QStringLiteral("Das Programm ist abgestürzt.")
                                                 : QStringLiteral("Das Programm wurde ohne Absturzmeldung beendet%1.").arg(zusatz));
        if (nummer.isEmpty())
            return beende();
        QFile f(m_lauf + QLatin1Char('/') + QLatin1String(Flugschreiber::kGemeldet));
        if (f.open(QIODevice::WriteOnly))
            f.write(nummer.toUtf8());
    }

    QString berichte(const QString &art, const QString &text)
    {
        Bericht b;
        b.art = art;
        b.nimm(QStringLiteral("beschreibung.txt"), text.toUtf8() + '\n');
        b.nimmLaeufe(m_basis);
        QString fehler;
        if (!legeInAusgang(b, m_basis, &fehler)) {
            notiere(QStringLiteral("Bericht nicht angelegt: %1").arg(fehler));
            return {};
        }
        notiere(QStringLiteral("Bericht %1 (%2)").arg(b.nummer, art));
        if (QFile f(m_lauf + QStringLiteral("/automatisch-%1.txt").arg(b.nummer)); f.open(QIODevice::WriteOnly)) // zählt für automatischErlaubt()
            f.write(art.toUtf8());
        if (!m_sender) {
            m_sender = std::make_unique<Berichtsender>(m_basis);
            const auto weiter = [this] {
                if (!m_leser->isRunning() || m_leser->isFinished())
                    beende(); // das Programm ist weg, und mehr gibt es nicht zu tun
            };
            connect(m_sender.get(), &Berichtsender::leer, this, weiter);
            connect(m_sender.get(), &Berichtsender::verschoben, this, weiter);
        }
        if (!Berichtsender::netzErlaubt()) {
            if (art != QLatin1String("haenger"))
                beende();
            return b.nummer;
        }
        m_sender->sende();
        QTimer::singleShot(kSendenHoechstens, this, [this] {
            if (m_leser->isFinished())
                beende();
        });
        return b.nummer;
    }

#ifdef Q_OS_MACOS
    // macOS schreibt zu jedem Absturz selbst einen vollständigen Bericht.
    void holeSystembericht()
    {
        // Immer im Ordner des Benutzerkontos, auch wenn HOME umgebogen ist (werkzeuge/video-bedienen.py).
        const passwd *konto = ::getpwuid(::getuid());
        const QString heim = konto && konto->pw_dir ? QFile::decodeName(konto->pw_dir) : QDir::homePath();
        const QDir d(heim + QStringLiteral("/Library/Logs/DiagnosticReports"));
        const QDateTime seit = QDateTime::currentDateTime().addSecs(-60);
        QElapsedTimer u;
        for (u.start(); u.elapsed() < kAufSystemberichtWarten; QThread::msleep(500)) {
            for (const QFileInfo &i : d.entryInfoList({QStringLiteral("*anzturnier*.ips")}, QDir::Files, QDir::Time)) {
                if (i.lastModified() >= seit && QFile::copy(i.filePath(), m_lauf + QStringLiteral("/system.ips")))
                    return;
            }
        }
    }
#endif

    void beende() { QTimer::singleShot(0, qApp, [] { QCoreApplication::exit(0); }); }

    void notiere(const QString &text)
    {
        QFile f(m_lauf + QStringLiteral("/waechter.log"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Append))
            f.write((QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")) + QStringLiteral("  ") + text).toUtf8() + '\n');
    }

    QString m_basis, m_lauf;
    qint64 m_pid;
#ifdef Q_OS_WIN
    HANDLE m_prozess = nullptr;
#endif
    QTimer m_takt;
    std::unique_ptr<QThread> m_leser;
    std::unique_ptr<Berichtsender> m_sender;
    QFile m_pulsdatei;
    const Pulszaehler *m_nebenpuls = nullptr;
    quint32 m_letzterStand = 0;
    QElapsedTimer m_seitPuls; // seit dem letzten Lebenszeichen, nach der Uhr
    int m_ohne = 0, m_haenger = 0, m_still = 0, m_vermerke = 0, m_ueberlast = 0;
    bool m_haengt = false, m_ende = false, m_abgemeldet = false;
};

} // namespace

bool rechnerUeberlastet(int takte, qint64 verstrichenMs) { return fehlendeZeit(takte, verstrichenMs) >= ueberlastAb() * 1000LL; }

QString windowsEintrag(const QString &xml, const QString &programm, qint64 pid)
{
    // Ältere Windows-Fassungen nennen die Felder nicht, die Reihenfolge ist dieselbe.
    static const QStringList namen{QStringLiteral("AppName"), QStringLiteral("AppVersion"), QStringLiteral("AppTimeStamp"),
                                   QStringLiteral("ModuleName"), QStringLiteral("ModuleVersion"), QStringLiteral("ModuleTimeStamp"),
                                   QStringLiteral("ExceptionCode"), QStringLiteral("FaultingOffset"), QStringLiteral("ProcessId")};
    QStringList werte;
    QXmlStreamReader r(xml);
    while (!r.atEnd())
        if (r.readNext() == QXmlStreamReader::StartElement && r.name() == QLatin1String("Data"))
            werte << r.readElementText().trimmed();
    if (r.hasError() || werte.size() < namen.size() || werte.at(0).compare(programm, Qt::CaseInsensitive) != 0
        || werte.at(8).toLongLong(nullptr, 16) != pid)
        return {};
    QString text;
    for (qsizetype i = 0; i < namen.size(); ++i) // danach folgen Pfade
        text += QStringLiteral("%1: %2\n").arg(namen.at(i), werte.at(i));
    return text;
}

Startwache::Startwache(const QString &version)
{
    g_startVersion = version;
    g_vorStart = qInstallMessageHandler(startmeldung);
}

Startwache::~Startwache() { qInstallMessageHandler(g_vorStart); }

Bewacht::Bewacht(const QString &version, QObject *eltern) : QObject(eltern)
{
    if (!Flugschreiber::laeuft())
        return;
    const QString marke = QUuid::createUuid().toString(QUuid::Id128);
    richteAbsturzfangEin(Flugschreiber::lauf(), version, marke);
    starteNebenpuls(); // vor dem Wächter, er öffnet die Datei beim Start
    m_prozess = std::make_unique<QProcess>();
    m_prozess->setStandardOutputFile(QProcess::nullDevice());
    m_prozess->setStandardErrorFile(QProcess::nullDevice());
#ifdef Q_OS_UNIX
    QProcess::UnixProcessParameters p;
    p.flags = QProcess::UnixProcessFlag::CreateNewSession; // Strg+C im Terminal trifft nur das Programm
    m_prozess->setUnixProcessParameters(p);
#endif
    connect(m_prozess.get(), &QProcess::errorOccurred, this, [this] {
        Flugschreiber::vermerke(QStringLiteral("Wächter: %1").arg(m_prozess->errorString()));
        m_puls.stop();
    });
    m_prozess->start(waechterProgramm(), waechterArgumente(marke), QIODevice::WriteOnly);
    m_puls.setInterval(1000);
    connect(&m_puls, &QTimer::timeout, this, [this] { sende("puls\n"); });
    m_puls.start();
}

Bewacht::~Bewacht()
{
    m_puls.stop();
    // Zuletzt: Solange der Wächter läuft, hält er unter Windows die Datei offen.
    const auto danach = qScopeGuard([this] { beendeNebenpuls(); });
    if (!m_prozess)
        return;
    m_prozess->disconnect(this);
    if (m_prozess->state() == QProcess::NotRunning)
        return;
    sende("ende\n");
    m_prozess->waitForBytesWritten(1000);
    m_prozess->closeWriteChannel();
    // Kurz warten: Unter Windows hielte ein laufender Wächter sonst die Programmdatei für
    // das Update fest. Schickt er noch einen Bericht, darf er das zu Ende bringen.
    if (!m_prozess->waitForFinished(3000)) {
        m_prozess->kill();
        m_prozess->waitForFinished(1000);
    }
}

// Ohne Nebenpuls zählt der Wächter jeden Takt, wie vor seiner Einführung.
void Bewacht::starteNebenpuls()
{
    auto datei = std::make_unique<QFile>(Flugschreiber::lauf() + QLatin1Char('/') + QLatin1String(kPulsdatei));
    if (!datei->open(QIODevice::ReadWrite | QIODevice::Truncate))
        return;
    uchar *platz = datei->resize(sizeof(Pulszaehler)) ? datei->map(0, sizeof(Pulszaehler)) : nullptr;
    if (!platz) {
        datei->remove();
        return;
    }
    m_pulsdatei = std::move(datei);
    // Nichts als zählen und warten: Auch ein Hänger mit gesperrter Speicherverwaltung hält ihn nicht auf.
    try {
        m_nebenfaden = std::thread([this, z = reinterpret_cast<Pulszaehler *>(platz)] {
            std::unique_lock l(m_sperre);
            do
                z->fetchAndAddRelaxed(1);
            while (!m_wecker.wait_for(l, kNebenpuls, [this] { return m_schluss; }));
        });
    } catch (const std::system_error &) {
        beendeNebenpuls();
    }
}

void Bewacht::beendeNebenpuls()
{
    if (m_nebenfaden.joinable()) {
        {
            const std::lock_guard l(m_sperre);
            m_schluss = true;
        }
        m_wecker.notify_one();
        m_nebenfaden.join();
    }
    if (m_pulsdatei)
        m_pulsdatei->remove(); // löst auch die Abbildung
    m_pulsdatei.reset();
}

void Bewacht::sende(const char *zeile)
{
    if (m_prozess && m_prozess->state() == QProcess::Running)
        m_prozess->write(zeile);
}

void Bewacht::abmelden()
{
    sende("abmelden\n");
    if (m_prozess)
        m_prozess->waitForBytesWritten(500);
}

int waechterProzess(int argc, char *argv[], const QString &version)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Tanzturnier")); // dieselben Einstellungen wie das Programm
    QCoreApplication::setApplicationName(QStringLiteral("Tanzturnier"));
    QCoreApplication::setApplicationVersion(version);
    const QStringList a = QCoreApplication::arguments();
    const qsizetype i = a.indexOf(QLatin1String(Bewacht::kSchalter));
    if (i < 0 || a.size() < i + 5)
        return 2;
    const QString basis = a.at(i + 1), lauf = a.at(i + 2), marke = a.at(i + 4);
    const qint64 pid = a.at(i + 3).toLongLong();
    if (pid <= 0 || !QFile::exists(lauf + QStringLiteral("/lauf.json")))
        return 2;
#ifdef Q_OS_WIN
    const Dumpwache dump(pid, lauf, marke);
#endif
    Wache wache(basis, lauf, pid);
    return QCoreApplication::exec();
}

} // namespace tz
