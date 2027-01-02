// Namen der Turniere in Listen und Seitenleiste ohne Oberfläche.
#include "sprache.h"
#include "turniertitel.h"

#include <QTest>

using namespace tz;

namespace {
Turnier turnier(const char *titel, const char *datum = "2026-12-20")
{
    Turnier t;
    t.titel = titel;
    t.datum = datum;
    return t;
}
} // namespace

class TstTurniertitel : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    // Das eigene Datum am Titelanfang fällt weg, ein fremdes bleibt außerhalb der Seitenleiste stehen.
    void datumAmAnfang()
    {
        QCOMPARE(anzeigeTitel(turnier("20.12. Hgr. A Latein"), 0), QStringLiteral("Hgr. A Latein"));
        QCOMPARE(anzeigeTitel(turnier("20.12., Hgr. A Latein"), 0), QStringLiteral("Hgr. A Latein"));
        QCOMPARE(anzeigeTitel(turnier("19.12. Hgr. A Latein"), 0), QStringLiteral("19.12. Hgr. A Latein"));
        QCOMPARE(anzeigeTitel(turnier("20.12."), 0), QStringLiteral("20.12.")); // sonst bliebe nichts übrig
        QCOMPARE(turnierNavigationsTitel(turnier("19.12. Hgr. A Latein"), 0), QStringLiteral("Hgr. A Latein"));
        QCOMPARE(turnierNavigationsTitel(turnier("1.2., Hgr. A Latein", ""), 0), QStringLiteral("Hgr. A Latein"));
        QCOMPARE(turnierNavigationsTitel(turnier("19.12."), 0), QStringLiteral("19.12."));
    }

    void ohneTitel()
    {
        Turnier t;
        QCOMPARE(anzeigeTitel(t, 4), QStringLiteral("Turnier 5"));
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "B";
        t.turnierart = "Latein";
        QCOMPARE(anzeigeTitel(t, 4), QStringLiteral("Hauptgruppe B Latein"));
        richteSpracheEin(Oberflaechensprache::Englisch);
        QCOMPARE(anzeigeTitel(Turnier{}, 4), QStringLiteral("Competition 5"));
    }

    // Gesucht wird auch nach dem weggelassenen Datum und den Nummern.
    void suchtext()
    {
        Turnier t = turnier("19.12. Hgr. A Latein");
        t.turnierNummer = "4711";
        t.wdsfNummer = "60123";
        QCOMPARE(turnierSuchtext(t, 0), QStringLiteral("Hgr. A Latein 19.12. Hgr. A Latein 4711 60123"));
    }

    // Ohne Eintrag im Regelwerk der Veranstaltung steht die Form da, wie sie eingetragen ist.
    void formNurBeiWdsf()
    {
        Veranstaltung v;
        Turnier t = turnier("Adult Standard");
        t.turnierform = "OT";
        QCOMPARE(anzeigeTitelMitForm(v, t, 0), QStringLiteral("Adult Standard"));
        t.turnierform = "WDSF Probeform";
        QCOMPARE(anzeigeTitelMitForm(v, t, 0), QStringLiteral("Adult Standard (WDSF Probeform)"));
        t.titel = "Probeform Adult Standard"; // im Titel schon genannt
        QCOMPARE(anzeigeTitelMitForm(v, t, 0), QStringLiteral("Probeform Adult Standard"));
    }
};

QTEST_GUILESS_MAIN(TstTurniertitel)
#include "tst_turniertitel.moc"
