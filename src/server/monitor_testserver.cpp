// Testserver für den Saalmonitor mit erfundener Veranstaltung am heutigen Tag:
// ein Turnier in der Wertung mit Auslosung, eines nach entschiedener Vorrunde
// und eines abgeschlossen. Nur für Browser-Prüfungen (Bildschirmfotos).
//   monitor_testserver [port] [ausloeserordner] [bilddatei] [veranstaltung]
// `veranstaltung`: gespeicherte Datei statt der eingebauten, z. B. aus
// „tanzturnier --demo-turniertag 14:00 --speichern <datei>“. Leere Angaben ("") überspringen.
// Im Auslöserordner bewirkt eine Datei „aendern“ eine geänderte Wertung im
// ersten Turnier (wie eine Eingabe in der App), „widerrufen“ den Widerruf
// aller Tablet-Sitzungen; die Datei wird danach gelöscht.
#include "daten/speicher.h"
#include "kern/zeitplan.h"
#include "server/webserver.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QTime>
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

    // 4: noch nicht begonnen.
    Turnier d = turnier(v, 4, "Sen. II S Standard", 401, 14, heute);
    Runde vd;
    vd.art = Rundenart::Vorrunde;
    vd.zuQualifizieren = 6;
    vd.startnummern = nummern(401, 14);
    d.runden = {vd};
    v.turniere = {a, b, c, d};

    // 5, 6: Check-in offen, für das Self-Service-Terminal (/checkin, Code TESTCODE).
    for (int id : {5, 6}) {
        Turnier t = turnier(v, id, id == 5 ? "Sen. III B Standard" : "Sen. III B Latein", 0, 0, heute);
        t.uhrzeit = id == 5 ? "15:00" : "17:30";
        for (int i = 0; i < 10; ++i) {
            if (id == 5)
                melde(v, t, 501 + i);
            else if (i < 5) { // dieselben Paare noch einmal
                Meldung m;
                m.starterId = v.turniere.back().meldungen[static_cast<std::size_t>(i)].starterId;
                m.startnummer = 501 + i;
                t.meldungen.push_back(m);
            }
        }
        v.turniere.push_back(t);
    }
    // 502 tanzt nur eines, 503 ist in einem als fehlend vermerkt.
    v.turniere[5].meldungen.erase(v.turniere[5].meldungen.begin() + 1);
    v.turniere[5].meldungen[1].anwesenheit = Anwesenheit::FehltEntschuldigt;

    // Zeitplan: zwei Flächen ab einer Stunde vor jetzt; auf A läuft die Vorrunde.
    v.flaechen.resize(2);
    v.flaechen[0].id = 1;
    v.flaechen[0].kuerzel = "A";
    v.flaechen[1].id = 2;
    v.flaechen[1].kuerzel = "B";
    const std::string beginn = QTime::currentTime().addSecs(-1200).toString(QStringLiteral("HH:mm")).toStdString();
    for (const auto &[id, flaeche] : {std::pair{1, 1}, std::pair{3, 2}, std::pair{2, 2}, std::pair{4, 1}}) {
        for (Turnier &t : v.turniere)
            if (t.id == id)
                t.flaecheId = flaeche;
        planeTurnierEin(v, id, heute, flaeche);
        zeitplantag(v.zeitplan, heute, flaeche).beginn = beginn;
    }
    veroeffentlicheZeitplan(v, heute + "T00:00:00");
    v.zeitplan.hinweise = {{"Eintanzen Fläche B ab 14 Uhr", "Practice on floor B from 14:00", {}}};
    const auto jetzt = [] { return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(); };
    meldeRundenstart(v, 1, 0, -1, QDateTime::currentDateTime().addSecs(-300).toString(Qt::ISODate).toStdString());

    if (argc > 4) {
        QString fehler;
        if (!lade(QString::fromLocal8Bit(argv[4]), v, &fehler)) {
            QTextStream(stderr) << fehler << "\n";
            return 1;
        }
    }

    Webserver server;
    server.starteBlock = [&](int position, bool zurueck) {
        const std::string grund = zurueck ? "" : startHindernis(v, position, jetzt());
        if (!grund.empty() || !(zurueck ? nimmStartZurueck(v, position) : startePosition(v, position, jetzt())))
            return grund.empty() ? QStringLiteral("Nicht möglich.") : QString::fromStdString(grund);
        QTimer::singleShot(0, &server, [&] { server.setzeVeranstaltung(v); });
        return QString();
    };
    server.bucheCheckin = [&](const Checkinbuchung &b) {
        const std::string grund = bucheCheckin(v, b);
        server.setzeVeranstaltung(v);
        return QString::fromStdString(grund);
    };
    server.setzeTabletAnwesenheit(true);
    server.setzeTerminal({false, false, QStringLiteral("Startnummern bitte am Schalter abholen.")});
    if (argc > 3) { // Bild als Logo und Sponsor
        QFile f(QString::fromLocal8Bit(argv[3]));
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray b = f.readAll();
            server.setzeAnzeigebilder(b, {b, b, b});
        }
    }
    if (!server.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    server.setzeVeranstaltung(v);
    server.terminals().setzeCode(QStringLiteral("TESTCODE"));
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
