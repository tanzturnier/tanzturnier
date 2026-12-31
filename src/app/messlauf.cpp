#include "messlauf.h"

#include "demoturnier.h"
#include "druckoptionen.h"
#include "feedausgabe.h"
#include "hauptfenster.h"
#include "liveexport.h"
#include "tvliveexport.h"

#include "daten/sicherung.h"
#include "daten/speicher.h"
#include "kern/stammdaten.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdio>
#include <map>

namespace tz {

namespace {

// Länger darf die Oberfläche bei keinem Schritt stehen. Großzügig, damit ein beschäftigter Rechner
// nicht stört; auf einem ruhigen liegen die Werte weit darunter.
#if defined(__GNUC__) && !defined(__OPTIMIZE__)
// Die Prüfung auf GitHub baut ohne Optimierung (paket/linux/pruefen.sh); die Personalplanung braucht dort 1,5 statt 0,3 s.
constexpr int kErlaubtMs = 4500;
#else
constexpr int kErlaubtMs = 1500;
#endif

// Längste Pause der Ereignisschleife seit beginne(): So lange nahm das Programm keinen Klick an.
class Herzschlag : public QObject {
public:
    Herzschlag()
    {
        m_takt.setInterval(5);
        connect(&m_takt, &QTimer::timeout, this, [this] {
            m_laengste = std::max(m_laengste, m_uhr.restart());
        });
    }
    void beginne()
    {
        m_laengste = 0;
        m_uhr.start();
        m_takt.start();
    }
    qint64 beende()
    {
        m_takt.stop();
        return std::max(m_laengste, m_uhr.elapsed());
    }

private:
    QTimer m_takt;
    QElapsedTimer m_uhr;
    qint64 m_laengste = 0;
};

void warte(int ms)
{
    QEventLoop schleife;
    QTimer::singleShot(ms, &schleife, &QEventLoop::quit);
    schleife.exec();
}

} // namespace

Veranstaltung messVeranstaltung()
{
    // Tagesende der Demo: alle Turniere getanzt. Danach vervielfacht, jedes Mal mit eigenen Paaren.
    const Veranstaltung demo = laufendeDemoVeranstaltung(QDateTime(QDate(2027, 5, 8), QTime(23, 50)));
    Veranstaltung v = demo;
    v.titel = "Messlauf: großes Wochenende";
    v.datumBis = "2027-05-10";
    v.startnummernModus = StartnummernModus::JeTurnier;
    v.zahlungen.clear();
    v.zeitplan = {};
    for (Turnier &t : v.turniere) // Turniere ohne Titel zeigt jede Stelle mit gebildetem Namen
        t.titel.clear();
    const int tage[] = {8, 9, 10};
    // Paare starten auch zweimal: Nach dem ersten Durchgang tanzen dieselben Paare noch einmal.
    std::vector<std::map<int, int>> paare;
    std::size_t wieder = 0;
    for (int kopie = 1; v.starter.size() < 770 || wieder < paare.size(); ++kopie) {
        std::map<int, int> starter, turnier;
        const bool neue = v.starter.size() < 770;
        if (!neue)
            starter = paare[wieder++];
        for (Starter s : neue ? demo.starter : std::vector<Starter>()) {
            const int alt = s.id;
            s.id = naechsteId(v.starter);
            starter[alt] = s.id;
            s.partner.nachname += "-" + std::to_string(kopie);
            v.starter.push_back(s);
        }
        if (neue)
            paare.push_back(starter);
        int id = naechsteId(v.turniere);
        for (const Turnier &t : demo.turniere)
            turnier[t.id] = id++;
        const auto neu = [](const std::map<int, int> &m, int &x) {
            if (const auto it = m.find(x); it != m.end())
                x = it->second;
        };
        for (Turnier t : demo.turniere) {
            t.id = turnier[t.id];
            t.titel.clear();
            t.datum = "2027-05-" + std::string(tage[kopie % 3] < 10 ? "0" : "") + std::to_string(tage[kopie % 3]);
            for (int &x : t.kombination.mitTurnierIds)
                neu(turnier, x);
            for (Meldung &m : t.meldungen) {
                neu(starter, m.starterId);
                neu(turnier, m.ursprungTurnierId);
            }
            v.turniere.push_back(t);
        }
    }
    return v;
}

int starteMesslauf()
{
    Hauptfenster f; // meldet auch die Regelwerke an, ohne die niemand tanzt
    QTemporaryDir ordner;
    const Veranstaltung v = messVeranstaltung();
    std::size_t meldungen = 0, runden = 0;
    for (const Turnier &t : v.turniere) {
        meldungen += t.meldungen.size();
        runden += t.runden.size();
    }
    std::printf("Veranstaltung: %zu Starter, %zu Turniere, %zu Meldungen, %zu Runden\n", v.starter.size(), v.turniere.size(), meldungen, runden);
    const QString datei = ordner.filePath(QStringLiteral("messlauf.tturnier"));
    if (!speichere(v, datei))
        return 2;
    std::printf("Datei: %.1f MB\n", static_cast<double>(QFileInfo(datei).size()) / 1e6);

    f.resize(1400, 900);
    f.show();
    f.starteServer();
    Herzschlag herz;
    int zuLang = 0;
    // Führt den Schritt aus und lässt danach alles laufen, was er angestoßen hat (Speichern, Server, Exporte).
    const auto miss = [&](const char *name, const std::function<void()> &schritt, int danach = 400) {
        herz.beginne();
        QElapsedTimer uhr;
        uhr.start();
        schritt();
        QApplication::processEvents();
        const qint64 selbst = uhr.elapsed();
        warte(danach);
        const qint64 pause = herz.beende();
        const bool schlecht = std::max(selbst, pause) > kErlaubtMs;
        zuLang += schlecht;
        std::printf("%-46s %6lld ms, längste Pause %6lld ms%s\n", name, static_cast<long long>(selbst), static_cast<long long>(pause),
                    schlecht ? "  ZU LANG" : "");
        std::fflush(stdout);
    };

    miss("Veranstaltung öffnen", [&] { f.oeffneVeranstaltungsdatei(datei); }, 1500);
    if (f.veranstaltung().starter.empty())
        return 2;
    const std::pair<const char *, Seitenart> seiten[] = {
        {"Seite Übersicht", Seitenart::Uebersicht},       {"Seite Zeitplan", Seitenart::Zeitplan},
        {"Seite Personalplanung", Seitenart::Personalplan}, {"Seite Veranstaltung", Seitenart::Veranstaltung},
        {"Seite Turniere", Seitenart::Turniere},          {"Seite Wertungsrichter", Seitenart::Wertungsrichter},
        {"Seite Turnierleitung", Seitenart::Offizielle},  {"Seite WR-Panels", Seitenart::Panels},
        {"Seite Starter", Seitenart::Starter}};
    for (const auto &[name, art] : seiten)
        miss(name, [&, art = art] { f.zeigeSeite(art); });

    QPushButton *drucken = nullptr;
    for (QPushButton *b : f.starterSeite()->findChildren<QPushButton *>())
        if (b->text() == QCoreApplication::translate("tz::StarterSeite", "Startnummern drucken …"))
            drucken = b;
    if (!drucken)
        return 2;
    druckoptionenAbfangen() = [](QDialog &d) {
        d.show();
        QApplication::processEvents();
        return false;
    };
    miss("Starter: „Startnummern drucken“ öffnen", [&] { drucken->click(); });
    miss("Starter: dasselbe, alle Turniere", [&] { f.druckeListe(Liste::Startnummern, -1); });
    druckoptionenAbfangen() = {};
    miss("Starter: anderen Starter wählen", [&] { f.starterSeite()->waehleStarter(f.veranstaltung().starter[400].id); });

    bool getippt = true;
    const auto tippe = [&] {
        for (QLineEdit *e : f.starterSeite()->findChildren<QLineEdit *>())
            if (e->isVisible() && e->isEnabled() && !e->isReadOnly() && e->placeholderText() == QCoreApplication::translate("tz::StarterSeite", "Vorname")) {
                e->setText(e->text() + QLatin1Char('x'));
                emit e->textEdited(e->text());
                return;
            }
        getippt = false;
    };
    miss("Starter: Buchstabe tippen, speichern", tippe, 4000);
    miss("Sicherung von Hand", [&] { f.findChild<Sicherungsdienst *>()->jetztSichern(); });
    miss("Starter: Ansicht „Nach Turnieren“", [&] { f.starterSeite()->zeigeNachTurnieren(20); });
    miss("Seite Turnier", [&] { f.zeigeSeite(Seitenart::Turnier, 20); });
    miss("Seite Startliste", [&] { f.zeigeSeite(Seitenart::Startliste, 20); });
    miss("Check-in öffnen", [&] { f.oeffneCheckin(); });
    miss("Listen drucken öffnen", [&] { f.oeffneDruckDialog(20, -1); });
    const auto oeffnen = [&](int i) { return [&f, i] { f.oeffneTurnierfenster(i); }; };
    miss("Turnierfenster öffnen", oeffnen(20), 800);
    miss("Veranstaltung prüfen", [&] { f.zeigePruefung(); }, 1500);
    const bool fensterOffen = !f.turnierfenster().isEmpty();
    f.schliesseTurnierfenster();
    f.zeigeSeite(Seitenart::Starter);
    f.starterSeite()->zeigeAlle();

    // Dieselbe Eingabe mit allen Ausgaben: Webseiten, Fernsehgrafik, Ergebnisdaten.
    ExportEinstellungen web;
    web.ordner = ordner.filePath(QStringLiteral("web"));
    web.live = true;
    speichereExportEinstellungen(f.veranstaltung(), web);
    speichereTvExportOrdner(f.veranstaltung(), ordner.filePath(QStringLiteral("tv")), datei);
    FeedEinstellung feed;
    feed.an = true;
    feed.ordner = ordner.filePath(QStringLiteral("feed"));
    speichereFeedEinstellung(f.veranstaltung(), FeedZugang::Oeffentlich, feed, datei);
    miss("Starter: tippen mit TV und Feed", tippe, 4000);
    miss("Webseiten schreiben", [&] { f.liveExport()->aktualisiere(true); }, 3000);
    for (QElapsedTimer uhr = [] { QElapsedTimer u; u.start(); return u; }(); !f.liveExport()->untaetig() && uhr.elapsed() < 60000;)
        warte(50);
    if (!getippt || !fensterOffen || QDir(web.ordner).isEmpty() || QDir(ordner.filePath(QStringLiteral("tv"))).isEmpty() || QDir(feed.ordner).isEmpty()) {
        std::printf("Der Messlauf hat nicht alles bedient (tippen %d, Turnierfenster %d, Exporte).\n", getippt, fensterOffen);
        return 2;
    }

    std::printf("%s\n", zuLang ? "Mindestens ein Schritt hielt die Oberfläche zu lange an." : "Alle Schritte im Rahmen.");
    f.schliesseDatei();
    return zuLang ? 1 : 0;
}

} // namespace tz
