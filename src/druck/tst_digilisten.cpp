// Tests der Digi-Druckstücke: WR-PIN-Liste mit persönlichem QR-Code je
// Wertungsrichter und Protokoll der digitalen Wertung. Namen erfunden.
#include "druck/digilisten.h"
#include "server/qr/qrcode.h"

#include <QGuiApplication>
#include <QPdfWriter>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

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
};

QTEST_MAIN(TestDigiListen)
#include "tst_digilisten.moc"
