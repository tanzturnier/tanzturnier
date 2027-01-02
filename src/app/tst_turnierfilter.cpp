// Filter der Turnierliste ohne Oberfläche: Tag, Fläche, Text und die Gruppenzeilen.
#include "sprache.h"
#include "turnierfilter.h"

#include <QTest>

using namespace tz;

class TstTurnierfilter : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void ohneFilterPasstAlles()
    {
        const Turnierfilter f;
        QVERIFY(!f.aktiv());
        QVERIFY(f.passt(QString(), 0, QString()));
        QVERIFY(f.passt(QStringLiteral("2026-12-19"), 7, QStringLiteral("Sen. II A")));
    }

    void jedeWahlMachtAktiv()
    {
        Turnierfilter text, tag, flaeche, ohneFlaeche;
        text.text = QStringLiteral("x");
        tag.tag = QString(); // auch der Eintrag ohne Datum ist eine Wahl
        flaeche.flaeche = 2;
        ohneFlaeche.flaeche = Turnierfilter::kOhneFlaeche;
        QVERIFY(text.aktiv() && tag.aktiv() && flaeche.aktiv() && ohneFlaeche.aktiv());
    }

    void tagFlaecheUndTextZusammen()
    {
        Turnierfilter f;
        f.tag = QStringLiteral("2026-12-20");
        f.flaeche = 2;
        f.bekannteFlaechen = {1, 2};
        f.text = QStringLiteral("latein");
        const QString titel = QStringLiteral("Hauptgruppe B Latein T17");
        QVERIFY(f.passt(QStringLiteral("2026-12-20"), 2, titel)); // Groß- und Kleinschreibung zählt nicht
        QVERIFY(!f.passt(QStringLiteral("2026-12-19"), 2, titel));
        QVERIFY(!f.passt(QStringLiteral("2026-12-20"), 1, titel));
        QVERIFY(!f.passt(QStringLiteral("2026-12-20"), 2, QStringLiteral("Hauptgruppe B Standard")));
    }

    // „Ohne Fläche“ zeigt auch Turniere, deren Fläche gelöscht wurde.
    void ohneFlaeche()
    {
        Veranstaltung v;
        v.flaechen.resize(2);
        v.flaechen[0].id = 1;
        v.flaechen[1].id = 3;
        Turnierfilter f;
        f.flaeche = Turnierfilter::kOhneFlaeche;
        f.bekannteFlaechen = flaechenIds(v);
        QCOMPARE(f.bekannteFlaechen, (QSet<int>{1, 3}));
        QVERIFY(f.passt(QString(), 0, QString()));
        QVERIFY(f.passt(QString(), 2, QString()));
        QVERIFY(!f.passt(QString(), 3, QString()));
    }

    void gruppenzeilen()
    {
        const QString samstag = QStringLiteral("2026-12-19");
        QCOMPARE(gruppenZeile(QStringLiteral("laeuft"), 2, 3, true), QStringLiteral("Läuft"));
        QCOMPARE(gruppenZeile(QStringLiteral("naechste"), 2, 3, true), QStringLiteral("Als Nächstes"));
        QCOMPARE(gruppenZeile(QStringLiteral("erledigt"), 2, 3, true), QStringLiteral("Erledigt · 2"));
        QCOMPARE(gruppenZeile(samstag, 45, 45, false), QStringLiteral("Sa 19.12. · 45"));
        QCOMPARE(gruppenZeile(samstag, 3, 45, true), QStringLiteral("Sa 19.12. · 3 von 45"));
        QCOMPARE(gruppenZeile(QString(), 1, 1, false), QStringLiteral("Ohne Datum · 1"));
        QCOMPARE(turnierlistenKopf(45, 45, false), QStringLiteral("TURNIERE (45)"));
        QCOMPARE(turnierlistenKopf(3, 45, true), QStringLiteral("TURNIERE (3 von 45)"));
    }

    // Die Texte stehen in der Übersetzung weiter unter tz::Hauptfenster.
    void englisch()
    {
        if (!englischVerfuegbar())
            QSKIP("ohne Qt Linguist gebaut");
        richteSpracheEin(Oberflaechensprache::Englisch);
        const QString erledigt = gruppenZeile(QStringLiteral("erledigt"), 2, 3, true);
        QVERIFY2(!erledigt.contains(QStringLiteral("Erledigt")), qPrintable(erledigt));
        QCOMPARE(gruppenZeile(QStringLiteral("2026-12-19"), 3, 45, true), QStringLiteral("Sat 19 Dec · 3 of 45"));
        const QString kopf = turnierlistenKopf(3, 45, true);
        QVERIFY2(!kopf.contains(QStringLiteral("TURNIERE")) && kopf.contains(QStringLiteral("3")), qPrintable(kopf));
    }

    void tagAusTitel()
    {
        Veranstaltung v;
        v.datumVon = "2027-03-06";
        for (const char *titel : {"07.03. Hauptgruppe D", "31.02., Sen. I", "Hauptgruppe S", "8.3. Kinder"}) {
            Turnier t;
            t.titel = titel;
            v.turniere.push_back(t);
        }
        Turnier mitTag;
        mitTag.titel = "07.03. Junioren";
        mitTag.datum = "2027-03-09";
        v.turniere.push_back(mitTag);
        ergaenzeTurniertageAusTiteln(v);
        QStringList tage;
        for (const Turnier &t : v.turniere)
            tage << QString::fromStdString(t.datum);
        QCOMPARE(tage, (QStringList{QStringLiteral("2027-03-07"), QStringLiteral("2027-03-06"), QStringLiteral("2027-03-06"),
                                    QStringLiteral("2027-03-08"), QStringLiteral("2027-03-09")}));
    }
};

QTEST_GUILESS_MAIN(TstTurnierfilter)
#include "tst_turnierfilter.moc"
