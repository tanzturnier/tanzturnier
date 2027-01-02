// Tests der Digi-Druckstücke: WR-PIN-Liste mit persönlichem QR-Code je
// Wertungsrichter und Protokoll der digitalen Wertung. Namen erfunden.
#include "druck/digilisten.h"
#include "server/qr/qrcode.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QPdfWriter>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <memory>

using namespace tz;

namespace {

// Erfundenes Turnier: Vorrunde (6 Paare, 7 Wertungsrichter) und Endrunde, alle Bögen digital wie gewertet.
struct Abgleichsfall {
    Veranstaltung v;
    std::shared_ptr<DigiVergleichsdaten> d = std::make_shared<DigiVergleichsdaten>();
    Turnier &t() { return v.turniere[0]; }
    static long long zeit(int stunde, int minute) { return QDateTime(QDate(2026, 12, 19), QTime(stunde, minute)).toMSecsSinceEpoch(); }
    DigiAbgabe &abgabe(int runde, int wr)
    {
        return *std::find_if(d->abgaben.begin(), d->abgaben.end(), [&](const DigiAbgabe &a) { return a.runde == runde && a.wertungsrichterId == wr; });
    }
    Dokument drucke(DruckSprache s = DruckSprache::Deutsch) const { return erzeuge(v, {Liste::DigiAbgleich, 0, -1, Ausrichtung::Vorgabe, 1, s, false, false, d}); }
};

Abgleichsfall abgleichsfall()
{
    Abgleichsfall f;
    f.v.titel = "Winterball Musterstadt";
    f.v.datumVon = "2026-12-19";
    const char *namen[] = {"Anna Probe", "Bernd Beispiel", "Clara Muster", "Dirk Vorlage", "Eva Entwurf", "Frank Test", "Gerda Skizze"};
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.turnierform = "OT";
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierart = "Standard";
    f.v.turnierstaette.ort = "Musterstadt";
    t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
    for (int i = 0; i < 7; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = namen[i];
        f.v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(w.id);
    }
    Runde vor, end;
    vor.art = Rundenart::Vorrunde;
    vor.startnummern = {101, 102, 103, 104, 105, 106};
    vor.zuQualifizieren = 3;
    end.startnummern = {101, 102, 103};
    t.runden = {vor, end};
    for (int ri = 0; ri < 2; ++ri) {
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        r.eingabe = Eingabeweg::Digital;
        r.erfassteZettel = t.wertungsrichterIds;
        r.wertungen.assign(3, std::vector<std::vector<int>>(r.startnummern.size(), std::vector<int>(7)));
        for (int wr = 0; wr < 7; ++wr) {
            DigiAbgabe a;
            a.runde = ri;
            a.wertungsrichterId = wr + 1;
            a.ms = Abgleichsfall::zeit(ri ? 16 : 14, 10 + wr);
            a.startnummern = r.startnummern;
            a.taenze = t.taenze;
            a.werte.assign(3, std::vector<int>(r.startnummern.size()));
            for (std::size_t tz = 0; tz < 3; ++tz)
                for (std::size_t s = 0; s < r.startnummern.size(); ++s)
                    r.wertungen[tz][s][static_cast<std::size_t>(wr)] = a.werte[tz][s] = ri ? static_cast<int>(s) + 1 : s < 3 ? 1 : 0;
            f.d->abgaben.push_back(a);
        }
    }
    f.v.turniere = {t};
    f.d->pruefung = "Kette vollständig geprüft: 64 Einträge, keine Änderung erkannt.";
    return f;
}

QString textVon(const Dokument &d)
{
    QStringList l;
    for (const Abschnitt &a : d.abschnitte) {
        l << a.ueberschrift << a.kopfzeilen << a.hinweise;
        for (const Zeile &z : a.zeilen)
            l << z.zellen.join(QStringLiteral(" | "));
    }
    return l.join(u'\n');
}

} // namespace

class TestDigiListen : public QObject {
    Q_OBJECT

private slots:
    void pinListe()
    {
        Veranstaltung v;
        v.titel = "Testball";
        v.datumVon = "2026-12-19";
        QList<WrPinEintrag> liste;
        for (int i = 0; i < 9; ++i) {
            WrPinEintrag e;
            e.kuerzel = QString(QChar('A' + i));
            e.name = QStringLiteral("Probe %1").arg(i + 1);
            e.pin = QStringLiteral("%1").arg(123450 + i);
            e.anmeldeUrl = QStringLiteral("http://192.168.1.20:8080/digi#t=TOKEN%1").arg(i);
            e.qr = qr::erzeuge(e.anmeldeUrl.toUtf8()).module;
            liste << e;
        }
        const Dokument d = wrPinListe(v, liste, "http://192.168.1.20:8080/digi");
        QVERIFY(d.fehler.isEmpty());
        QCOMPARE(d.freieSeiten.size(), 2); // 8 Karten je Blatt
        int pins = 0, codes = 0;
        bool kuerzel = false, name = false;
        for (const FreieSeite &s : d.freieSeiten)
            for (const FreiesFeld &f : s.felder) {
                pins += f.text == QStringLiteral("123 450") || f.text == QStringLiteral("123 458");
                codes += !f.module.empty();
                kuerzel = kuerzel || f.text == "I";
                name = name || f.text == "Probe 9";
            }
        QCOMPARE(pins, 2);
        QCOMPARE(codes, 9);
        QVERIFY(kuerzel && name);

        // Nur Digi-App: keine QR-Codes, kein Hinweis darauf.
        const Dokument app = wrPinListe(v, liste, "192.168.1.20:8190", DruckSprache::Deutsch, true);
        bool adresse = false;
        for (const FreieSeite &s : app.freieSeiten)
            for (const FreiesFeld &f : s.felder) {
                QVERIFY(f.module.empty());
                QVERIFY(!f.text.contains("QR"));
                adresse = adresse || f.text.contains("192.168.1.20:8190");
            }
        QVERIFY(adresse);

        QTemporaryDir dir;
        QString fehler;
        QCOMPARE(speicherePdf(d, dir.filePath("pins.pdf"), &fehler), 2);
        QVERIFY(fehler.isEmpty());
        QVERIFY(!wrPinListe(v, {}, {}).fehler.isEmpty());
    }

    void protokoll()
    {
        Veranstaltung v;
        v.titel = "Testball";
        QList<DigiProtokollZeile> z{{"1", "19.12.2026 10:00:00", "Freigabe", "", "Vorrunde freigegeben"},
                                    {"2", "19.12.2026 10:05:00", "Entsperrt", "A Probe", "Begründung: Testfall", true}};
        const Dokument d = digiProtokollListe(v, "Hgr. C Standard", "Vorrunde", z, "Kette vollständig geprüft", "x.digiprotokoll");
        QVERIFY(d.fehler.isEmpty());
        QCOMPARE(d.abschnitte.size(), 1);
        QCOMPARE(d.abschnitte[0].zeilen.size(), 2);
        QVERIFY(d.abschnitte[0].zeilen[1].hervorheben);
        QTemporaryDir dir;
        QVERIFY(speicherePdf(d, dir.filePath("prot.pdf")) >= 1);
        QCOMPARE(digiProtokollListe(v, {}, {}, {}, {}, {}).abschnitte[0].zeilen.size(), 1);
    }

    void wertungsboegen()
    {
        Veranstaltung v;
        v.titel = "Testball";
        DigiWertungsbogen k{DigiWertungsbogen::Art::Kreuze, "A  Anna Probe", {"Tango"}, {}, {{}}, {}, {}, "20:15:00", 74, {{0, 0, 1000, 300, 500, 20}}};
        for (int nr = 1; nr <= 20; ++nr) {
            k.startnummern << nr;
            k.werte[0] << (nr <= 18 ? "x" : "");
        }
        const DigiWertungsbogen p{DigiWertungsbogen::Art::Absolut, "B  Bernd Beispiel", {"Tango", "Quickstep"}, {11, 12},
                                  {{"8,25", "7,50"}, {"8,00", "9,75"}}, {}, {}, "20:16:00", -1, {}};
        const Dokument d = digiWertungsboegen(v, "Hgr. C Standard", "Vorrunde", {k, p});
        QVERIFY(d.fehler.isEmpty());
        QCOMPARE(d.abschnitte.size(), 2);
        QCOMPARE(d.abschnitte[0].zeilen.size(), 2); // 18 Kreuze in zwei Zeilen
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen[1], QStringLiteral("18"));
        QVERIFY(d.abschnitte[0].zeilen[1].zellen[2].endsWith("18") && d.abschnitte[0].kopfzeilen[0].contains("0074"));
        QCOMPARE(d.abschnitte[0].unterschriftStriche.size(), size_t(1));
        QCOMPARE(d.abschnitte[1].zeilen[1].zellen, (QStringList{"12", "7,50", "9,75"}));
        // Formation: Punkte je Gebiet, Summe, Kreuz (DTV 1.9.2, TSO D 12.2)
        DigiWertungsbogen f{DigiWertungsbogen::Art::Kreuze, "C  Clara Muster", {"Vortrag"}, {3, 4}, {{"1", ""}}, {"TQ", "MM"}, {{8, 7}, {9, -1}}, "20:17:00", 5, {}};
        const Dokument df = digiWertungsboegen(v, "Regionalliga", "Vorrunde", {f});
        QCOMPARE(df.abschnitte[0].zeilen[0].zellen, (QStringList{"3", "8", "9", "17", "X"}));
        QCOMPARE(df.abschnitte[0].zeilen[1].zellen, (QStringList{"4", "7", "–", "–", "0"}));
        QTemporaryDir dir;
        QCOMPARE(speicherePdf(d, dir.filePath("boegen.pdf")), 1);
        if (const QString ziel = qEnvironmentVariable("TZ_PROBEDRUCK"); !ziel.isEmpty())
            speicherePdf(d, ziel);
        QVERIFY(!digiWertungsboegen(v, {}, {}, {}).fehler.isEmpty());
    }

    // Ohne Unterschied steht das ausdrücklich da, mit der Zahl der Bögen; Papier und fehlende Daten zählen nie dazu.
    void abgleichOhneAbweichung()
    {
        Abgleichsfall f = abgleichsfall();
        const Dokument d = f.drucke();
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY(textVon(d).contains(QStringLiteral("Keine Abweichung. Verglichene Bögen: 14, Runden: 2.")));
        QVERIFY(textVon(d).contains(QStringLiteral("Keine Abweichung. Verglichene Bögen: 7.")));
        QVERIFY(!textVon(d).contains(QStringLiteral("icht verglichen: 1")));

        // Vom Papier: C in der Vorrunde. Der Bogen fehlt, die Wertung ist da.
        std::erase_if(f.d->abgaben, [](const DigiAbgabe &a) { return a.runde == 0 && a.wertungsrichterId == 3; });
        QString x = textVon(f.drucke());
        QVERIFY(x.contains(QStringLiteral("Verglichene Bögen: 13")));
        QVERIFY(x.contains(QStringLiteral("Vom Papier erfasst, nicht verglichen: C Clara Muster")));
        // Endrunde ganz ohne Digi-Daten, obwohl digital gewertet
        std::erase_if(f.d->abgaben, [](const DigiAbgabe &a) { return a.runde == 1; });
        x = textVon(f.drucke());
        QVERIFY(x.contains(QStringLiteral("Verglichene Bögen: 6, Runden: 1.")));
        QVERIFY(x.contains(QStringLiteral("liegt auf diesem Rechner nicht vor, nicht verglichen: A Anna Probe")));
        // Gar keine Digi-Daten: kein „keine Abweichung“
        f.d.reset();
        x = textVon(f.drucke());
        QVERIFY(x.contains(QStringLiteral("Kein Bogen verglichen.")) && !x.contains(QStringLiteral("Keine Abweichung")));
        QVERIFY(x.contains(QStringLiteral("Protokoll der digitalen Wertung: liegt auf diesem Rechner nicht vor")));
        // Reines Papierturnier: nicht druckbar, mit Grund
        for (Runde &r : f.t().runden)
            r.eingabe = Eingabeweg::Papier;
        QVERIFY(f.drucke().fehler.contains(QStringLiteral("digital abgegeben")));
    }

    void abgleichMitAbweichung()
    {
        Abgleichsfall f = abgleichsfall();
        Runde &vor = f.t().runden[0], &end = f.t().runden[1];
        // C vom Papier
        std::erase_if(f.d->abgaben, [](const DigiAbgabe &a) { return a.runde == 0 && a.wertungsrichterId == 3; });
        // A: am Turnierrechner ein Kreuz von 103 auf 104 versetzt
        vor.wertungen[1][2][0] = 0;
        vor.wertungen[1][3][0] = 1;
        f.d->ereignisse.push_back({DigiEreignis::Art::Handaenderung, 0, 1, -1, f.zeit(14, 25), "Tina Leitung",
                                   "WR meldet Zahlendreher, Papierzettel liegt bei", false,
                                   {{1, 103, {1}, {0}}, {1, 104, {0}, {1}}}});
        // B: am Gerät geöffnet, korrigiert neu abgegeben
        DigiAbgabe neu = f.abgabe(0, 2);
        f.abgabe(0, 2).werte[2] = {1, 1, 0, 0, 1, 0};
        neu.ms = f.zeit(14, 22);
        f.d->abgaben.push_back(neu);
        f.d->ereignisse.push_back({DigiEreignis::Art::Entsperrt, 0, 2, -1, f.zeit(14, 20), "Tina Leitung", "Kreuz bei Nr. 105 versehentlich", false, {}});
        // F: Endrunde, Änderung ohne Eintrag
        std::swap(end.wertungen[0][0][5], end.wertungen[0][1][5]);

        const Dokument d = f.drucke();
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY(d.querformat);
        const QString x = textVon(d);
        QVERIFY(x.contains(QStringLiteral("Abweichende Wertungen: 4, in 2 von 13 verglichenen Bögen.")));
        QVERIFY(x.contains(QStringLiteral("A Anna Probe | Tango | 103 | Kreuz | kein Kreuz | 19.12.2026 14:25 | Tina Leitung | WR meldet Zahlendreher, Papierzettel liegt bei")));
        QVERIFY(x.contains(QStringLiteral("F Frank Test | Langsamer Walzer | 101 | 1 | 2 | nicht festgehalten | nicht festgehalten | nicht festgehalten")));
        QVERIFY(x.contains(QStringLiteral("Quickstep Nr. 103: kein Kreuz → Kreuz; Quickstep Nr. 105: Kreuz → kein Kreuz")));
        QCOMPARE(d.abschnitte.size(), 4); // Übersicht, Vorrunde, Korrekturen, Endrunde
        const Dokument en = f.drucke(DruckSprache::Englisch);
        QVERIFY(textVon(en).contains(QStringLiteral("Differing marks: 4, in 2 of 13 sheets compared.")));
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QTemporaryDir dir;
        QVERIFY(speicherePdf(d, dir.filePath("abgleich.pdf")) >= 1);
        if (const QString ziel = qEnvironmentVariable("TZ_PROBEABGLEICH"); !ziel.isEmpty()) {
            speicherePdf(d, ziel + QStringLiteral("-de.pdf"));
            speicherePdf(en, ziel + QStringLiteral("-en.pdf"));
        }
    }

    // Jeder Zustand, der kein Vergleich ist, steht mit Namen da und nicht unter „ohne Abweichung“.
    void abgleichSonderfaelle()
    {
        Abgleichsfall f = abgleichsfall();
        Runde &vor = f.t().runden[0], &end = f.t().runden[1];
        const auto leere = [](Runde &r, int wr) {
            for (auto &tz : r.wertungen)
                for (auto &s : tz)
                    s[static_cast<std::size_t>(wr - 1)] = 0;
            std::erase(r.erfassteZettel, wr);
        };
        leere(vor, 1); // geöffnet, neue Abgabe fehlt
        f.d->ereignisse.push_back({DigiEreignis::Art::Entsperrt, 0, 1, -1, f.zeit(14, 30), "Tina Leitung", "Test", false, {}});
        leere(vor, 2); // abgegeben, Wertung fehlt
        f.abgabe(0, 3).uebernommen = false;
        f.abgabe(0, 4).taenze = {"Langsamer Walzer", "Tango", "Slowfox"};
        // E: Gerät nach dem Öffnen ausgefallen, vom Papier zu Ende erfasst
        vor.wertungen[0][0][4] = 0;
        f.d->ereignisse.push_back({DigiEreignis::Art::Entsperrt, 0, 5, -1, f.zeit(14, 31), "Tina Leitung", "Gerät ausgefallen", false, {}});
        // F: geändert und wieder zurückgesetzt
        f.d->ereignisse.push_back({DigiEreignis::Art::Handaenderung, 0, 6, -1, f.zeit(14, 32), "Tina Leitung", {}, false, {{0, 101, {1}, {0}}}});
        f.d->ereignisse.push_back({DigiEreignis::Art::Handaenderung, 0, 6, -1, f.zeit(14, 33), "Tina Leitung", {}, false, {{0, 101, {0}, {1}}}});
        // Endrunde: G ersetzt, Nr. 103 nicht mehr dabei
        end.wertungsrichterIds = {1, 2, 3, 4, 5, 6};
        end.startnummern = {101, 102};
        for (auto &tz : end.wertungen) {
            tz.pop_back();
            for (auto &s : tz)
                s.pop_back();
        }
        const QString x = textVon(f.drucke());
        for (const char *erwartet : {"Zur Korrektur geöffnet, neue Abgabe fehlt noch: A Anna Probe", "aber ohne Wertung in der Runde: B Bernd Beispiel",
                                     "gewertet ist die Eingabe am Turnierrechner, nicht verglichen: C Clara Muster",
                                     "nach der Abgabe geändert, nicht verglichen: D Dirk Vorlage",
                                     "| nach 19.12.2026 14:31 | nicht festgehalten | am Turnierrechner erfasst, nachdem Tina Leitung den Bogen zur Korrektur geöffnet hat: Gerät ausgefallen",
                                     "Änderungen am Turnierrechner, die nicht mehr gelten", "Langsamer Walzer Nr. 101: kein Kreuz → Kreuz",
                                     "gehört nicht mehr zum Wertungsgericht dieser Runde: G Gerda Skizze",
                                     "A Anna Probe: auf dem Bogen, aber nicht mehr in der Runde: Nr. 103",
                                     "nur zum Teil vergleichbar: A Anna Probe"})
            QVERIFY2(x.contains(QString::fromUtf8(erwartet)), qPrintable(QString::fromUtf8(erwartet) + u'\n' + x));
        leere(end, 6);
        std::erase_if(f.d->abgaben, [](const DigiAbgabe &a) { return a.runde == 1 && a.wertungsrichterId == 6; });
        QVERIFY(textVon(f.drucke()).contains(QStringLiteral("Noch ohne Abgabe und Wertung: F Frank Test")));
        QVERIFY2(x.contains(QStringLiteral("Nicht verglichen: 0 vom Papier erfasst, 11 aus anderen Gründen")), qPrintable(x));
        QVERIFY(x.contains(QStringLiteral("Vorrunde | 3 | 2 | 1 | 1 | 0 | 4 | 2")));
        QVERIFY(x.contains(QStringLiteral("Endrunde | 0 | 0 | 0 | 0 | 0 | 7 | 0")));
        f.drucke(DruckSprache::Englisch);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
    }

    // Neue Startnummer nach der Abgabe: Was nicht verglichen werden kann, zählt nie als „ohne Abweichung“.
    void abgleichNeueStartnummer()
    {
        Abgleichsfall f = abgleichsfall();
        Runde &vor = f.t().runden[0];
        vor.startnummern[3] = 204;
        vor.wertungen[0][3][0] = 1; // von Hand dazu, auf dem Bogen steht es nicht
        const QString x = textVon(f.drucke());
        QVERIFY2(x.contains(QStringLiteral("Vorrunde | 0 | 0 | 0 | 0 | 0 | 7 | 0")), qPrintable(x));
        QVERIFY(x.contains(QStringLiteral("nicht auf dem Bogen: Nr. 204")));
    }

    // Lücke im Protokoll: Ein fehlender Bogen ist dann nicht sicher ein Papierzettel.
    void abgleichLueckeImProtokoll()
    {
        Abgleichsfall f = abgleichsfall();
        std::erase_if(f.d->abgaben, [](const DigiAbgabe &a) { return a.runde == 0 && a.wertungsrichterId == 3; });
        f.d->protokollOk = false;
        const QString x = textVon(f.drucke());
        QVERIFY(x.contains(QStringLiteral("liegt auf diesem Rechner nicht vor, nicht verglichen: C Clara Muster")));
        QVERIFY(!x.contains(QStringLiteral("Vom Papier erfasst, nicht verglichen")));
    }

    // Änderung vor dem Öffnen, verstellte Uhr, Rechnername und Punkte.
    void abgleichVerlauf()
    {
        Abgleichsfall f = abgleichsfall();
        DigiAbgabe &alt = f.abgabe(0, 1);
        alt.nr = 10;
        alt.punkte = {{7, 7, 7, 7, 7, 7}};
        DigiAbgabe neu = alt;
        neu.nr = 14;
        neu.ms = f.zeit(14, 0); // Uhr zurückgestellt
        neu.punkte = {{8, 7, 7, 7, 7, 7}};
        alt.werte[0][0] = 0;
        f.d->abgaben.push_back(neu);
        f.d->ereignisse.push_back({DigiEreignis::Art::Handaenderung, 0, 1, -1, f.zeit(14, 20), "Rechner „Saal 2“", {}, true, {{0, 101, {0}, {1}}}, 11});
        f.d->ereignisse.push_back({DigiEreignis::Art::Entsperrt, 0, 1, -1, f.zeit(14, 25), "Tina Leitung", "Test", false, {}, 13});
        const QString x = textVon(f.drucke());
        QVERIFY2(x.contains(QStringLiteral("Keine Abweichung. Verglichene Bögen: 14")), qPrintable(x)); // der neue Bogen gilt
        QVERIFY(x.contains(QStringLiteral("bis 19.12.2026 14:20 | Rechner „Saal 2“")));
        QVERIFY(x.contains(QStringLiteral("| 19.12.2026 14:00 | Langsamer Walzer Nr. 101")));
        QVERIFY(textVon(f.drucke(DruckSprache::Englisch)).contains(QStringLiteral("Computer “Saal 2”")));
        f.abgabe(0, 1).werte[0][0] = 1;
        f.d->ausErsetztenRunden = 3;
        const QString y = textVon(f.drucke());
        QVERIFY(y.contains(QStringLiteral("nur Punkte je Wertungsgebiet")));
        QVERIFY(y.contains(QStringLiteral("Nicht enthalten: 3 digital abgegebene Bögen")));
        f.drucke(DruckSprache::Englisch);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
    }

    void abgleichAjs()
    {
        Abgleichsfall f = abgleichsfall();
        Runde &r = f.t().runden[1];
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs.gruppen = {{1}, {2}};
        r.wertungsrichterIds = {1, 2};
        r.ausfaelle.push_back({103, 1, Ausfallart::Aufgabe, false, {}, {}}); // ab dem zweiten Tanz: nicht übernommen, kein Unterschied
        f.d->abgaben.clear();
        for (int wr = 1; wr <= 2; ++wr)
            for (int tz = 0; tz < 3; ++tz) {
                f.d->abgaben.push_back({1, wr, tz, f.zeit(16, tz), true, r.startnummern, f.t().taenze, {{800, 825, 850}}, {}, {}});
                for (int nr : {101, 102, 103})
                    if (nr != 103 || tz == 0)
                        r.ajs.wertungen.push_back({tz, nr, wr, 800 + (nr - 101) * 25, -1});
            }
        r.ajs.wertungen.back().wert1 = 900;
        const QString x = textVon(f.drucke());
        QVERIFY2(x.contains(QStringLiteral("Endrunde | 6 | 5 | 1 | 1 | 0 | 0 | 0")), qPrintable(x));
        QVERIFY(x.contains(QStringLiteral("B Bernd Beispiel | Quickstep | 102 | 8,25 | 9,00")));
        // B fällt aus, bleibt aber in seiner Gruppe: nicht „ohne Abweichung“
        r.ajs.ausgefallen = {2};
        const QString y = textVon(f.drucke());
        QVERIFY2(y.contains(QStringLiteral("Endrunde | 3 | 3 | 0 | 0 | 0 | 3 | 0")), qPrintable(y));
        QVERIFY(y.contains(QStringLiteral("In dieser Runde ausgefallen, nicht verglichen: B Bernd Beispiel (Langsamer Walzer)")));
    }
};

QTEST_MAIN(TestDigiListen)
#include "tst_digilisten.moc"
