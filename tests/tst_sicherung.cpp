// Sicherungskopien der Veranstaltungsdatei (daten/sicherung.h, R13).
#include "daten/sicherung.h"
#include "daten/speicher.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QScopeGuard>
#ifndef Q_OS_WIN
#include <csignal>
#include <sys/resource.h>
#endif
#include <QtTest>

static QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(fehlt)");
}

using namespace tz;

namespace {

Veranstaltung beispiel(int turniere = 1, int runden = 1)
{
    Veranstaltung v;
    v.titel = "Probeball";
    v.datumVon = "2026-12-19";
    v.regelwerk.tso = "2027";
    for (int t = 0; t < turniere; ++t) {
        Turnier tu;
        tu.id = t + 1;
        tu.titel = "Probeturnier " + std::to_string(t + 1);
        for (int r = 0; r < runden; ++r)
            tu.runden.push_back(Runde{});
        v.turniere.push_back(tu);
    }
    return v;
}

QDateTime zeit(int stunde, int minute = 0, int tag = 19)
{
    return QDateTime(QDate(2026, 12, tag), QTime(stunde, minute));
}

} // namespace

class TstSicherung : public QObject
{
    Q_OBJECT
private slots:
    void anlegenUndPruefen();
    void zweitesZiel();
    void unerreichbaresZweitziel();
    void aufraeumen();
    void rundenendenAusduennen();
    void obergrenze();
    void uhrZurueckgestellt();
    void zukunftIstNichtDieNeueste();
    void volleUndFremdeKonten();
    void problemberichtOhnePruefwert();
    void wiederherstellen();
    void wiederherstellenNenntVerluste();
    void unterschiedeOhneNeueRunden();
    void beschaedigteVeranstaltungsdatei();
    void beschaedigteSicherung();
    void ereignisse();
    void vieleZettelEineSicherung();
    void dienstZeitUndEreignis();
};

void TstSicherung::anlegenUndPruefen()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    const Veranstaltung v = beispiel(2, 3);
    QVERIFY(speichere(v, pfad));
    Sicherungseinstellungen e;
    const auto r = legeSicherungAn(v, pfad, Sicherungsanlass::Rundenende, e, zeit(14, 3));
    QVERIFY2(r.ok, qPrintable(r.fehler));
    QCOMPARE(QFileInfo(r.pfad).absolutePath(), QDir(tmp.filePath("Probeball.sicherungen")).absolutePath());
    QVERIFY(QFileInfo(r.pfad).fileName().startsWith("20261219-140300-000_rundenende"));
    // gleiche Zeit, gleicher Anlass: kein Überschreiben
    const auto r2 = legeSicherungAn(v, pfad, Sicherungsanlass::Rundenende, e, zeit(14, 3));
    QVERIFY(r2.ok);
    QVERIFY(r2.pfad != r.pfad);
    const auto liste = sicherungen(pfad);
    QCOMPARE(liste.size(), 2);
    QVERIFY(liste[0].lesbar);
    QCOMPARE(liste[0].anlass, Sicherungsanlass::Rundenende);
    QCOMPARE(liste[0].turniere, 2);
    QCOMPARE(liste[0].runden, 6);
    QVERIFY(liste[0].groesse > 0);
    QCOMPARE(liste[0].zeit, zeit(14, 3));
    // Sicherung ist eine vollständige Veranstaltungsdatei
    Veranstaltung w;
    QVERIFY(lade(r.pfad, w));
    QCOMPARE(w.turniere.size(), std::size_t(2));
    // Dateistand sichern
    const auto r3 = sichereDateistand(pfad, Sicherungsanlass::VorImport, e, zeit(14, 4));
    QVERIFY2(r3.ok, qPrintable(r3.fehler));
    QCOMPARE(sicherungen(pfad).first().anlass, Sicherungsanlass::VorImport);
    QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::VorHerausnehmen, e, zeit(14, 5)).ok);
    QCOMPARE(sicherungen(pfad).first().anlass, Sicherungsanlass::VorHerausnehmen);
    QVERIFY(anlassImmerBehalten(Sicherungsanlass::VorHerausnehmen));
}

void TstSicherung::zweitesZiel()
{
    QTemporaryDir tmp, usb;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    e.zweitesZiel = usb.path();
    const auto r = legeSicherungAn(beispiel(), pfad, Sicherungsanlass::VonHand, e, zeit(10));
    QVERIFY(r.ok);
    QVERIFY2(r.zweitFehler.isEmpty(), qPrintable(r.zweitFehler));
    QCOMPARE(QDir(sicherungsordnerIn(usb.path(), pfad)).entryList({"*.json"}, QDir::Files).size(), 1);
}

void TstSicherung::unerreichbaresZweitziel()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    e.zweitesZiel = tmp.filePath("kein-stick/USB");
    const auto r = legeSicherungAn(beispiel(), pfad, Sicherungsanlass::VonHand, e, zeit(10));
    QVERIFY(r.ok); // Hauptziel trotzdem gesichert
    QVERIFY(r.zweitFehler.contains("nicht erreichbar"));
    QVERIFY(!QFileInfo::exists(e.zweitesZiel)); // nicht still angelegt

    // Der Dienst meldet den Fehler sichtbar.
    Sicherungsdienst d;
    Veranstaltung v = beispiel();
    d.setzeQuelle([&v] { return &v; }, [&pfad] { return pfad; });
    d.setzeEinstellungen(e);
    QSignalSpy fehler(&d, &Sicherungsdienst::fehlgeschlagen);
    QSignalSpy ok(&d, &Sicherungsdienst::gesichert);
    QVERIFY(d.jetztSichern().ok);
    QCOMPARE(fehler.size(), 0);
    QCOMPARE(ok.size(), 1);
    QVERIFY(ok.first().at(0).value<Sicherungsergebnis>().zweitFehler.contains("nicht erreichbar"));
    QVERIFY(d.letzterFehler().contains("nicht erreichbar"));
}

void TstSicherung::aufraeumen()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    e.obergrenze = 0; // nur Zeitregel
    const Veranstaltung v = beispiel();
    // gestern: drei zeitgesteuerte + ein Rundenende
    for (int m : {0, 20, 40})
        QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(9, m, 18)).ok);
    QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Rundenende, e, zeit(9, 30, 18)).ok);
    // heute 10:00–10:50 je 10 min, 11:00–11:50 je 10 min, 12:00–12:30
    for (int h : {10, 11})
        for (int m = 0; m < 60; m += 10)
            QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(h, m)).ok);
    for (int m = 0; m <= 30; m += 10)
        QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(12, m)).ok);

    const auto vorher = sicherungen(pfad).size();
    const QStringList weg = raeumeAuf(sicherungsordner(pfad), 0, zeit(12, 35));
    const auto liste = sicherungen(pfad);
    QCOMPARE(weg.size(), vorher - liste.size()); // gemeldet wird genau, was weg ist
    QVERIFY(!weg.isEmpty());
    // behalten: 11:40..12:30 (6, letzte Stunde; 11:40/11:50 vertreten Stunde 11) + 10:50 (je Stunde)
    // + gestern 9:40 (je Tag) + Rundenende
    QStringList zeiten;
    for (const auto &s : liste)
        zeiten << s.zeit.toString("dd HH:mm") + " " + anlassKennung(s.anlass);
    QCOMPARE(liste.size(), 9);
    QVERIFY2(zeiten.contains("18 09:30 rundenende"), qPrintable(zeiten.join(", ")));
    QVERIFY(zeiten.contains("18 09:40 zeit"));
    QVERIFY(!zeiten.contains("18 09:00 zeit"));
    QVERIFY(zeiten.contains("19 10:50 zeit"));
    QVERIFY(!zeiten.contains("19 10:40 zeit"));
    QVERIFY(zeiten.contains("19 11:40 zeit"));
    QVERIFY(!zeiten.contains("19 11:30 zeit"));
    QVERIFY(zeiten.contains("19 12:00 zeit"));
    // fremde Dateien bleiben unberührt
    QFile fremd(QDir(sicherungsordner(pfad)).filePath("notiz.json"));
    QVERIFY(fremd.open(QIODevice::WriteOnly));
    fremd.close();
    raeumeAuf(sicherungsordner(pfad), 1, zeit(12, 35));
    QVERIFY(fremd.exists());
}

// R2-DB-2: Nach dem Zurückstellen einer vorgehenden Uhr wurde jede neue Sicherung sofort gelöscht.
void TstSicherung::uhrZurueckgestellt()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    const Veranstaltung v = beispiel();
    Sicherungseinstellungen e;
    e.obergrenze = 3;
    for (int m = 0; m < 5; ++m)
        QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(12, m, 20)).ok); // Uhr ging vor
    QStringList neu;
    for (int m = 0; m < 3; ++m) {
        const Sicherungsergebnis r = legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(12, m));
        QVERIFY(r.ok);
        QVERIFY2(QFile::exists(r.pfad), qPrintable(r.pfad));
        neu << r.pfad;
    }
    for (const QString &p : neu)
        QVERIFY2(QFile::exists(p), qPrintable(p));
}

// Prüfrunde 4, R4-NP-3: Nach dem Zurückstellen einer vorgehenden Uhr galt deren ältere Sicherung als neueste.
void TstSicherung::zukunftIstNichtDieNeueste()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    const QDateTime jetzt = QDateTime::currentDateTime();
    const auto lege = [&](const char *titel, const QDateTime &wann) {
        Veranstaltung v = beispiel();
        v.titel = titel;
        return legeSicherungAn(v, pfad, Sicherungsanlass::VonHand, {}, wann).ok;
    };
    QVERIFY(lege("Uhr ging weit vor", jetzt.addSecs(5 * 3600)) && lege("Uhr ging vor", jetzt.addSecs(3 * 3600)));
    QCOMPARE(letzteLesbareSicherung(pfad).titel, QStringLiteral("Uhr ging weit vor")); // gibt es nur solche, die neueste davon
    QVERIFY(lege("frueher", jetzt.addSecs(-3600)) && lege("zuletzt", jetzt.addSecs(-60)));
    QCOMPARE(letzteLesbareSicherung(pfad).titel, QStringLiteral("zuletzt"));
    QStringList titel;
    for (const Sicherungseintrag &s : sicherungen(pfad))
        titel << s.titel;
    QCOMPARE(titel, QStringList({"zuletzt", "frueher", "Uhr ging weit vor", "Uhr ging vor"}));
}

// R2-DS-4, R2-DB-6, R2-TQ-2: Rechte der Dateien, Warnung vor voller Platte, Fehlschlag erst beim Abschließen.
void TstSicherung::volleUndFremdeKonten()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    const Veranstaltung v = beispiel(3, 3);
    QVERIFY(speichere(v, pfad));
    Sicherungseinstellungen e;
    const auto s = legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(9));
    QVERIFY(s.ok);
    QVERIFY(s.platzWarnung.isEmpty() || QStorageInfo(tmp.path()).bytesAvailable() < kPlatzWarngrenze);
#ifndef Q_OS_WIN
    const QFileDevice::Permissions fremde = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther | QFileDevice::WriteOther;
    QVERIFY(!(QFile::permissions(pfad) & fremde));
    QVERIFY(!(QFile::permissions(s.pfad) & fremde));
#endif

    freierPlatzErsatz() = [](const QString &) { return qint64(100) * 1024 * 1024; };
    const auto zurueck = qScopeGuard([] { freierPlatzErsatz() = {}; });
    const auto knapp = legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(10));
    QVERIFY(knapp.ok);
    QVERIFY2(knapp.platzWarnung.contains("100 MB"), qPrintable(knapp.platzWarnung));

#ifndef Q_OS_WIN
    // Schreiben scheitert erst beim Abschließen: Fehler mit Ursache, die alte Datei bleibt.
    const QByteArray vorher = lies(pfad);
    rlimit alt{};
    QCOMPARE(getrlimit(RLIMIT_FSIZE, &alt), 0);
    signal(SIGXFSZ, SIG_IGN);
    const rlimit eng{100, alt.rlim_max};
    QCOMPARE(setrlimit(RLIMIT_FSIZE, &eng), 0);
    QString fehler;
    const bool ok = speichere(beispiel(2, 2), pfad, &fehler);
    const auto s2 = legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(11));
    QCOMPARE(setrlimit(RLIMIT_FSIZE, &alt), 0);
    QVERIFY(!ok);
    QVERIFY2(fehler.contains("Platte"), qPrintable(fehler));
    QCOMPARE(lies(pfad), vorher);
    QVERIFY(!s2.ok);
    QVERIFY2(s2.fehler.contains("Platte"), qPrintable(s2.fehler));
    QVERIFY(!QFile::exists(s2.pfad));
#endif
}

// GV-05: Bei einer Großveranstaltung blieben alle Rundenenden für immer, zusammen Gigabyte.
void TstSicherung::rundenendenAusduennen()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    const QString ordner = sicherungsordner(pfad);
    QVERIFY(QDir().mkpath(ordner));
    const auto lege = [&](const QDateTime &z, Sicherungsanlass a) {
        QFile f(QDir(ordner).filePath(z.toString("yyyyMMdd-HHmmss-zzz") + '_' + anlassKennung(a) + ".json"));
        return f.open(QIODevice::WriteOnly);
    };
    const auto namen = [&](const QString &muster) { return QDir(ordner).entryList({muster}, QDir::Files, QDir::Name); };
    // Vier Tage, je 100 Rundenenden von 9:00 bis 17:15
    for (int tag : {18, 19, 20, 21})
        for (int i = 0; i < 100; ++i)
            QVERIFY(lege(zeit(9, 0, tag).addSecs(i * 300), Sicherungsanlass::Rundenende));
    QVERIFY(lege(zeit(9, 1, 18), Sicherungsanlass::VorWiederherstellen));
    QVERIFY(lege(zeit(9, 2, 18), Sicherungsanlass::Turnierabschluss));
    const QString neueste = namen("*.json").last();

    raeumeAuf(ordner, 1, zeit(17, 20, 21));
    QCOMPARE(namen("20261221-*_rundenende.json").size(), 100);
    QCOMPARE(namen("20261220-*_rundenende.json").size(), 100);
    // Älter als zwei Tage: je Stunde das letzte. Am 19. ist nur 17:20 und später jünger, da war schon Schluss.
    for (const char *tag : {"20261218", "20261219"}) {
        const QStringList l = namen(QLatin1String(tag) + "-*_rundenende.json");
        QCOMPARE(l.size(), 9);
        QVERIFY2(l.first().startsWith(QLatin1String(tag) + "-095500"), qPrintable(l.first()));
        QVERIFY2(l.last().startsWith(QLatin1String(tag) + "-171500"), qPrintable(l.last()));
    }
    QCOMPARE(namen("*_vor-wiederherstellen.json").size(), 1);
    QCOMPARE(namen("*_turnierende.json").size(), 1);
    QCOMPARE(namen("*.json").last(), neueste);
    QVERIFY(raeumeAuf(ordner, 1, zeit(17, 20, 21)).isEmpty()); // steht fest

    // Auch Monate später und bei engster Obergrenze bleiben die neueste und die Stände „vor …“.
    raeumeAuf(ordner, 1, zeit(12, 0, 21).addMonths(6));
    QCOMPARE(namen("*_rundenende.json").size(), 4 * 9);
    QCOMPARE(namen("*_vor-wiederherstellen.json").size(), 1);
    QCOMPARE(namen("*.json").last(), neueste);

    // Dieselben Daten ohne Einrückung: deutlich kleiner als die Veranstaltungsdatei.
    Veranstaltung v = beispiel(1, 1);
    v.turniere[0].runden[0].wertungen.assign(5, std::vector<std::vector<int>>(24, std::vector<int>(7, 1)));
    QVERIFY(speichere(v, pfad));
    const auto s = legeSicherungAn(v, pfad, Sicherungsanlass::VonHand, {}, zeit(18, 0, 21));
    QVERIFY2(s.ok, qPrintable(s.fehler));
    QVERIFY2(QFileInfo(s.pfad).size() * 3 < QFileInfo(pfad).size(), qPrintable(QString::number(QFileInfo(s.pfad).size())));
    QCOMPARE(QJsonDocument::fromJson(lies(s.pfad)), QJsonDocument::fromJson(lies(pfad)));
}

void TstSicherung::obergrenze()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    e.obergrenze = 3;
    const Veranstaltung v = beispiel();
    QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Turnierabschluss, e, zeit(12, 0)).ok);
    for (int m = 1; m <= 6; ++m)
        QVERIFY(legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(12, m)).ok);
    const auto liste = sicherungen(pfad);
    QCOMPARE(liste.size(), 4); // 3 ausdünnbare + Turnierende
    QCOMPARE(liste.last().anlass, Sicherungsanlass::Turnierabschluss);
    QCOMPARE(liste.first().zeit, zeit(12, 6));
}

// R2-KW-9, R2-BC-5: Vergleich und Turnierbericht nennen, was beim Zurückspielen verloren geht.
void TstSicherung::wiederherstellenNenntVerluste()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    Veranstaltung alt = beispiel(1, 1);
    Starter p;
    p.id = 7;
    p.partner.nachname = "Muster";
    p.partnerin.nachname = "Beispiel";
    alt.starter.push_back(p);
    QVERIFY(speichere(alt, pfad));
    const auto s = legeSicherungAn(alt, pfad, Sicherungsanlass::Auslosung, e, zeit(9));
    QVERIFY(s.ok);

    Veranstaltung neu = alt;
    Zahlung z;
    z.kennung = "z1";
    z.starterId = 7;
    z.betrag = 1500;
    neu.zahlungen.push_back(z);
    Rundenausfall a;
    a.startnummer = 12;
    a.art = Ausfallart::Disqualifikation;
    a.begruendung = "Probe";
    neu.turniere[0].runden[0].ausfaelle.push_back(a);
    neu.turniere[0].ablauf.vermerke.push_back({"2026-12-19T10:00:00", "Entscheidung", "Beschluss zur Probe"});
    QVERIFY(speichere(neu, pfad));

    const QString u = standUnterschiede(neu, alt).join('\n');
    QVERIFY2(u.contains("Muster") && u.contains("Buchung fehlt"), qPrintable(u));
    QVERIFY2(u.contains("Disqualifikation Nr. 12"), qPrintable(u));
    QVERIFY2(u.contains("Beschluss zur Probe"), qPrintable(u));

    Veranstaltung ergebnis;
    QString vor, fehler;
    QVERIFY2(stelleSicherungWiederHer(s.pfad, pfad, neu, e, &ergebnis, &vor, &fehler), qPrintable(fehler));
    Veranstaltung datei;
    QVERIFY(lade(pfad, datei));
    const auto &v = datei.turniere[0].ablauf.vermerke;
    QVERIFY(!v.empty());
    QCOMPARE(v.back().art, std::string("Wiederherstellung"));
    QVERIFY2(v.back().text.find("Disqualifikation Nr. 12") != std::string::npos, v.back().text.c_str());
}

void TstSicherung::wiederherstellen()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    const Veranstaltung alt = beispiel(1, 1);
    QVERIFY(speichere(alt, pfad));
    const auto s = legeSicherungAn(alt, pfad, Sicherungsanlass::Auslosung, e, zeit(9));
    QVERIFY(s.ok);

    Veranstaltung neu = beispiel(2, 2);
    neu.turniere[0].runden[0].erfassteZettel = {1, 2};
    QVERIFY(speichere(neu, pfad));
    Veranstaltung gesichert;
    QVERIFY(lade(s.pfad, gesichert));
    const QStringList u = standUnterschiede(neu, gesichert);
    QVERIFY2(u.join('\n').contains("Turniere: jetzt 2, in der Sicherung 1"), qPrintable(u.join('\n')));
    QVERIFY(u.join('\n').contains("Runden: jetzt 4, in der Sicherung 1"));
    QVERIFY(u.join('\n').contains("Nur jetzt vorhanden: Probeturnier 2"));

    Veranstaltung ergebnis;
    QString vor, fehler;
    QVERIFY2(stelleSicherungWiederHer(s.pfad, pfad, neu, e, &ergebnis, &vor, &fehler), qPrintable(fehler));
    QCOMPARE(ergebnis.turniere.size(), std::size_t(1));
    Veranstaltung datei;
    QVERIFY(lade(pfad, datei));
    QCOMPARE(datei.turniere.size(), std::size_t(1));
    // Vor-Sicherung enthält den überschriebenen Stand
    QVERIFY(QFileInfo(vor).fileName().contains("vor-wiederherstellen"));
    Veranstaltung v2;
    QVERIFY(lade(vor, v2));
    QCOMPARE(v2.turniere.size(), std::size_t(2));
    QVERIFY(anlassImmerBehalten(Sicherungsanlass::VorWiederherstellen));
}

// Die Rückfrage nannte keinen Unterschied, wenn nach der Sicherung nur kassiert, eingecheckt, gemeldet oder umbenannt wurde.
void TstSicherung::unterschiedeOhneNeueRunden()
{
    Veranstaltung alt = beispiel(1, 1);
    alt.titel = "Probeball";
    alt.turniere[0].meldungen.resize(2);
    QVERIFY(standUnterschiede(alt, alt).isEmpty());
    Veranstaltung neu = alt;
    Zahlung z;
    z.kennung = "z1";
    z.starterId = 1;
    z.betrag = 1250;
    neu.zahlungen.push_back(z);
    QCOMPARE(standUnterschiede(neu, alt), (QStringList{"Startgeldbuchungen: jetzt 1, in der Sicherung 0", "Startgeld: jetzt 12,50 €, in der Sicherung 0,00 €",
                                                   "Buchung fehlt in der Sicherung: 1, 12,50 €"}));
    neu = alt;
    neu.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
    QCOMPARE(standUnterschiede(neu, alt), QStringList{"Als anwesend erfasste Meldungen: jetzt 1, in der Sicherung 0"});
    neu = alt;
    neu.turniere[0].meldungen.resize(3);
    QCOMPARE(standUnterschiede(neu, alt), QStringList{"Meldungen: jetzt 3, in der Sicherung 2"});
    neu = alt;
    neu.titel = "Winterball";
    neu.turniere[0].titel = "Umbenannt";
    QCOMPARE(standUnterschiede(neu, alt), (QStringList{"Titel: jetzt „Winterball“, in der Sicherung „Probeball“",
                                                       QStringLiteral("Titel: jetzt „Umbenannt“, in der Sicherung „%1“").arg(QString::fromStdString(alt.turniere[0].titel))}));
}

// Abgeschnittene, leere und fremde Datei: Die Meldung nennt Datei und Sicherungsordner, nicht den englischen Text des Lesers.
void TstSicherung::beschaedigteVeranstaltungsdatei()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    const Veranstaltung v = beispiel(2, 1);
    QVERIFY(speichere(v, pfad));
    const QByteArray ganz = lies(pfad);
    const auto meldung = [&](const QByteArray &inhalt) {
        QFile f(pfad);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(inhalt) != inhalt.size())
            return QStringLiteral("nicht geschrieben");
        f.close();
        Veranstaltung w;
        QString fehler;
        return lade(pfad, w, &fehler) ? QStringLiteral("gelesen") : fehler;
    };
    const QByteArray kaputt = ganz.left(ganz.size() / 2);
    for (const QByteArray &x : {kaputt, QByteArray(), QByteArray("[]")})
        QCOMPARE(meldung(x), QStringLiteral("„Probeball.json“ ist leer oder beschädigt."));

    QVERIFY(!letzteLesbareSicherung(pfad).lesbar);
    const auto s = legeSicherungAn(beispiel(1, 1), pfad, Sicherungsanlass::Zeit, e, zeit(9));
    const auto s2 = legeSicherungAn(v, pfad, Sicherungsanlass::Zeit, e, zeit(10));
    QVERIFY(s.ok && s2.ok);
    for (const QByteArray &x : {QByteArray(), QByteArray("[]"), kaputt})
        QCOMPARE(meldung(x), QStringLiteral("„Probeball.json“ ist leer oder beschädigt. Sicherungen davon liegen im Ordner „%1“.").arg(QFileInfo(sicherungsordner(pfad)).fileName()));

    // Die neueste ist ebenfalls beschädigt: Es gilt die davor. Die kaputte Datei bleibt erhalten.
    {
        QFile f(s2.pfad);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    }
    const Sicherungseintrag letzte = letzteLesbareSicherung(pfad);
    QVERIFY(letzte.lesbar);
    QCOMPARE(letzte.pfad, s.pfad);
    QString aufgehoben, fehler;
    QVERIFY(!ersetzeBeschaedigteDatei(s2.pfad, pfad, &aufgehoben, &fehler));
    QCOMPARE(lies(pfad), kaputt);
    QVERIFY2(ersetzeBeschaedigteDatei(s.pfad, pfad, &aufgehoben, &fehler), qPrintable(fehler));
    Veranstaltung w;
    QVERIFY(lade(pfad, w));
    QCOMPARE(w.turniere.size(), std::size_t(1));
    QCOMPARE(lies(aufgehoben), kaputt);
    QCOMPARE(sicherungen(pfad).size(), 2); // zählt nicht als Sicherung
}

void TstSicherung::beschaedigteSicherung()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Sicherungseinstellungen e;
    const Veranstaltung v = beispiel(2, 1);
    QVERIFY(speichere(v, pfad));
    const auto s = legeSicherungAn(beispiel(1, 1), pfad, Sicherungsanlass::Zeit, e, zeit(9));
    QVERIFY(s.ok);
    {
        QFile f(s.pfad);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("{\"format\": 2, \"turniere\": [");
    }
    const auto eintrag = pruefeSicherung(s.pfad);
    QVERIFY(!eintrag.lesbar);
    QVERIFY(!eintrag.fehler.isEmpty());
    QVERIFY(!sicherungen(pfad).first().lesbar);
    const int vorher = static_cast<int>(sicherungen(pfad).size());
    QString fehler;
    QVERIFY(!stelleSicherungWiederHer(s.pfad, pfad, v, e, nullptr, nullptr, &fehler));
    QVERIFY(fehler.contains("beschädigt"));
    QCOMPARE(sicherungen(pfad).size(), vorher); // keine Vor-Sicherung, nichts überschrieben
    Veranstaltung datei;
    QVERIFY(lade(pfad, datei));
    QCOMPARE(datei.turniere.size(), std::size_t(2));
}

void TstSicherung::ereignisse()
{
    Veranstaltung v = beispiel(1, 2);
    auto vorher = sicherungsmerkmale(v);
    QVERIFY(erkenneAnlaesse(vorher, sicherungsmerkmale(v)).empty());

    v.turniere[0].runden[0].auslosung.herkunft = Losherkunft::Ausgelost;
    v.turniere[0].runden[0].auslosung.zeitpunkt = "2026-12-19T14:00:00";
    auto a = erkenneAnlaesse(vorher, sicherungsmerkmale(v));
    QCOMPARE(a, std::vector{Sicherungsanlass::Auslosung});
    vorher = sicherungsmerkmale(v);

    v.turniere[0].runden[0].erfassteZettel.push_back(7);
    QCOMPARE(erkenneAnlaesse(vorher, sicherungsmerkmale(v)), std::vector{Sicherungsanlass::Wertungszettel});
    vorher = sicherungsmerkmale(v);

    v.turniere[0].runden[0].erfassteZettel.push_back(8);
    v.turniere[0].runden[0].beendet = "2026-12-19T14:30:00";
    QCOMPARE(erkenneAnlaesse(vorher, sicherungsmerkmale(v)), std::vector{Sicherungsanlass::Rundenende});
    vorher = sicherungsmerkmale(v);

    v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
    QCOMPARE(erkenneAnlaesse(vorher, sicherungsmerkmale(v)), std::vector{Sicherungsanlass::Turnierabschluss});
    vorher = sicherungsmerkmale(v);

    v.regelwerk.tso = "2026";
    QCOMPARE(erkenneAnlaesse(vorher, sicherungsmerkmale(v)), std::vector{Sicherungsanlass::VorFassungswechsel});
}

// Befund GV-06: Senden 20 Wertungsrichter im selben Moment ab, schrieb jeder Bogen eine eigene Sicherung, und die
// Geräte warteten über 6 s.
void TstSicherung::vieleZettelEineSicherung()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Veranstaltung v = beispiel(1, 1);
    QVERIFY(speichere(v, pfad));
    Sicherungsdienst d;
    d.setzeQuelle([&v] { return &v; }, [&pfad] { return pfad; });
    d.setzeEinstellungen({});
    d.neuerStand();
    QSignalSpy ok(&d, &Sicherungsdienst::gesichert);
    for (int wr = 1; wr <= 20; ++wr) {
        v.turniere[0].runden[0].erfassteZettel.push_back(wr);
        d.aenderung();
    }
    QCOMPARE(ok.size(), 0);
    QTRY_COMPARE(ok.size(), 1);
    QCOMPARE(ok.last().at(1).value<Sicherungsanlass>(), Sicherungsanlass::Wertungszettel);
    Veranstaltung s;
    QVERIFY(lade(sicherungen(pfad).first().pfad, s));
    QCOMPARE(s.turniere[0].runden[0].erfassteZettel, v.turniere[0].runden[0].erfassteZettel);
    // Das Rundenende sichert sofort und schließt den letzten Zettel ein.
    v.turniere[0].runden[0].erfassteZettel.push_back(21);
    d.aenderung();
    v.turniere[0].runden[0].beendet = "2026-12-19T15:00:00";
    d.aenderung();
    QCOMPARE(ok.size(), 2);
    QTest::qWait(1300);
    QCOMPARE(ok.size(), 2);
}

void TstSicherung::dienstZeitUndEreignis()
{
    QTemporaryDir tmp;
    const QString pfad = tmp.filePath("Probeball.json");
    Veranstaltung v = beispiel(1, 1);
    QVERIFY(speichere(v, pfad));
    Sicherungsdienst d;
    d.setzeQuelle([&v] { return &v; }, [&pfad] { return pfad; });
    Sicherungseinstellungen e;
    d.setzeEinstellungen(e);
    d.neuerStand();
    QSignalSpy ok(&d, &Sicherungsdienst::gesichert);

    d.zeitpunktErreicht(); // nichts geändert → keine Sicherung
    QCOMPARE(ok.size(), 0);
    v.titel = "Probeball geändert";
    d.aenderung(); // keine Ereignisse
    QCOMPARE(ok.size(), 0);
    d.zeitpunktErreicht();
    QCOMPARE(ok.size(), 1);
    QCOMPARE(ok.last().at(1).value<Sicherungsanlass>(), Sicherungsanlass::Zeit);
    d.zeitpunktErreicht(); // seitdem unverändert
    QCOMPARE(ok.size(), 1);

    v.turniere[0].runden[0].beendet = "2026-12-19T15:00:00";
    d.aenderung();
    QCOMPARE(ok.size(), 2);
    QCOMPARE(ok.last().at(1).value<Sicherungsanlass>(), Sicherungsanlass::Rundenende);
    {
        // Nicht ueber first(): liegen beide Sicherungen im selben Zeitstempel (Windows), ist die Reihenfolge offen.
        const auto alle = sicherungen(pfad);
        QVERIFY(std::any_of(alle.begin(), alle.end(), [](const auto &s) { return s.anlass == Sicherungsanlass::Rundenende; }));
    }

    // Ereignis abgeschaltet
    e.beiTurnierabschluss = false;
    d.setzeEinstellungen(e);
    v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
    d.aenderung();
    QCOMPARE(ok.size(), 2);

    // Fassungswechsel: Stand der Datei (alte Fassung) wird gesichert
    v.regelwerk.tso = "2026";
    d.aenderung();
    QCOMPARE(ok.size(), 3);
    Veranstaltung s;
    QVERIFY(lade(sicherungen(pfad).first().pfad, s));
    QCOMPARE(s.regelwerk.tso, std::string("2027"));

    QVERIFY(d.ereignis(Sicherungsanlass::VorImport).ok);
    QCOMPARE(sicherungen(pfad).first().anlass, Sicherungsanlass::VorImport);

    // ausgeschaltet: nur „von Hand“
    e.aktiv = false;
    d.setzeEinstellungen(e);
    QVERIFY(!d.ereignis(Sicherungsanlass::VorImport).ok);
    QVERIFY(d.jetztSichern().ok);
}

// R2-DS-3: Der Problembericht nahm die Datei samt Prüfwert zum Kennwort der Chairperson mit.
void TstSicherung::problemberichtOhnePruefwert()
{
    tz::Veranstaltung v;
    v.chairKennwort = {"salz", "geheimerwert", 1};
    const QByteArray datei = QJsonDocument(tz::nachJson(v)).toJson();
    QVERIFY(datei.contains("geheimerwert"));
    const QByteArray weiter = tz::ohneKennwortPruefwert(datei);
    QVERIFY(!weiter.contains("geheimerwert"));
    QVERIFY(!weiter.contains("chairKennwort"));
}

QTEST_GUILESS_MAIN(TstSicherung)
#include "tst_sicherung.moc"
