// Testserver für den Saalmonitor mit erfundener Veranstaltung am heutigen Tag:
// ein Turnier in der Wertung mit Auslosung, eines nach entschiedener Vorrunde
// und eines abgeschlossen. Nur für Browser-Prüfungen (Bildschirmfotos).
//   monitor_testserver [port] [ausloeserordner]
// Im Auslöserordner bewirkt eine Datei „aendern“ eine geänderte Wertung im
// ersten Turnier (wie eine Eingabe in der App), „widerrufen“ den Widerruf
// aller Tablet-Sitzungen; die Datei wird danach gelöscht.
#include "server/webserver.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QTimer>
#include <QTextStream>

#include <string>
#include <vector>

using namespace tz;

namespace {

const char *kVornamen[] = {"Alex", "Robin", "Sam", "Kim", "Luca", "Noah", "Mila", "Jona", "Ella", "Finn"};
const char *kNachnamen[] = {"Muster", "Beispiel", "Probe", "Demo", "Exempel", "Test"};
const char *kVereine[] = {"TSC Blau-Gold Musterstadt", "TC Rot-Weiß Beispielhausen", "Tanzsportclub Am See"};

void melde(Veranstaltung &v, Turnier &t, int nr)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner.vorname = kVornamen[nr % 10];
    s.partner.nachname = kNachnamen[nr % 6];
    s.partnerin.vorname = kVornamen[(nr + 3) % 10];
    s.partnerin.nachname = kNachnamen[(nr + 2) % 6];
    s.verein.name = kVereine[nr % 3];
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nr;
    t.meldungen.push_back(m);
}

Turnier turnier(Veranstaltung &v, int id, const char *titel, int von, int anzahl, const std::string &heute)
{
    Turnier t;
    t.id = id;
    t.titel = titel;
    t.datum = heute;
    t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int nr = von; nr < von + anzahl; ++nr)
        melde(v, t, nr);
    return t;
}

std::vector<int> nummern(int von, int anzahl)
{
    std::vector<int> n;
    for (int nr = von; nr < von + anzahl; ++nr)
        n.push_back(nr);
    return n;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? static_cast<quint16>(QString::fromLatin1(argv[1]).toUInt()) : 8094;
    const std::string heute = QDate::currentDate().toString(Qt::ISODate).toStdString();

    Veranstaltung v;
    v.titel = "Winterball Musterstadt (Testdaten)";
    v.datumVon = v.datumBis = heute;
    v.turnierstaette.name = "Musterhalle";
    v.turnierstaette.ort = "Musterstadt";

    // 1: Vorrunde in der Wertung, Auslosung je Tanz in drei Gruppen.
    Turnier a = turnier(v, 1, "Hgr. C Standard", 101, 21, heute);
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.zuQualifizieren = 12;
    vr.startnummern = nummern(101, 21);
    vr.auslosung.herkunft = Losherkunft::Ausgelost;
    for (int d = 0; d < 3; ++d) {
        std::vector<std::vector<int>> gruppen(3);
        for (int i = 0; i < 21; ++i)
            gruppen[static_cast<std::size_t>((i + d) % 3)].push_back(101 + i);
        vr.auslosung.gruppen.push_back(gruppen);
    }
    a.runden = {vr};
    a.ablauf.zustand = Ablaufzustand::Laeuft;
    a.ablauf.schritt = Ablaufschritt::Wertung;
    a.ablauf.runde = 0;

    // 2: Vorrunde entschieden, Endrunde angelegt (Rundenermittlung).
    Turnier b = turnier(v, 2, "Jug. B Latein", 201, 14, heute);
    Runde vb;
    vb.art = Rundenart::Vorrunde;
    vb.zuQualifizieren = 7;
    vb.startnummern = nummern(201, 14);
    vb.schnitt = 7;
    Runde eb;
    eb.art = Rundenart::Endrunde;
    eb.startnummern = {214, 203, 207, 201, 210, 205, 212};
    b.runden = {vb, eb};
    b.ablauf.zustand = Ablaufzustand::Laeuft;
    b.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    b.ablauf.runde = 1;

    // 3: abgeschlossen mit vollständiger Endrunde.
    Turnier c = turnier(v, 3, "Sen. I A Standard", 301, 5, heute);
    Runde ec;
    ec.art = Rundenart::Endrunde;
    ec.startnummern = nummern(301, 5);
    for (int d = 0; d < 3; ++d) {
        std::vector<std::vector<int>> tanz;
        for (int i = 0; i < 5; ++i)
            tanz.push_back({i + 1, i + 1, i + 1});
        ec.wertungen.push_back(tanz);
    }
    c.runden = {ec};
    c.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    c.ablauf.ende = heute + "T12:30:00";

    v.turniere = {a, b, c};

    Webserver server;
    if (!server.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    server.setzeVeranstaltung(v);
    server.leitung().setzeCode(QStringLiteral("TESTCODE")); // fester Testcode für die Browserprüfung
    QTextStream(stdout) << "Saalmonitor: http://localhost:" << port << "/monitor\n";
    const QString ordner = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString();
    QTimer ausloeser;
    if (!ordner.isEmpty()) {
        QObject::connect(&ausloeser, &QTimer::timeout, [&] {
            const QDir d(ordner);
            if (QFile::remove(d.filePath(QStringLiteral("aendern")))) {
                Runde &r = v.turniere.front().runden.front();
                r.wertungen = {{{1, 0, 1}}}; // erster Tanz, erstes Paar: Kreuze geändert
                if (!v.turniere.front().wertungsrichterIds.empty())
                    r.erfassteZettel = {v.turniere.front().wertungsrichterIds.front()}; // ein Zettel erfasst
                server.setzeVeranstaltung(v);
            }
            if (QFile::remove(d.filePath(QStringLiteral("widerrufen"))))
                server.leitung().widerrufeAlle();
        });
        ausloeser.start(300);
    }
    return app.exec();
}
