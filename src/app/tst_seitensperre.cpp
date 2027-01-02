// Sperrbereich der gezeigten Seite ohne Oberfläche und ohne Netz. Der nachgebaute
// Weg antwortet wie der Hauptrechner (sofort) oder der Arbeitsplatz (später).
#include "seitensperre.h"
#include "sprache.h"

#include <QTest>

#include <memory>

using namespace tz;

namespace {

enum class Antwort { Erteilt, Abgelehnt, Spaeter };

struct Netzattrappe {
    Antwort antwort = Antwort::Erteilt;
    QString gehalten;
    QStringList ablauf;
    std::unique_ptr<Seitensperre> sperre;

    Netzattrappe()
    {
        sperre = std::make_unique<Seitensperre>(Seitensperre::Wege{
            .haelt = [this](const QString &b) { return b == gehalten; },
            .anfordern = [this](const QString &b) {
                ablauf << QStringLiteral("anfordern ") + b;
                if (antwort == Antwort::Spaeter)
                    return;
                beantworte(b, antwort == Antwort::Erteilt);
            },
            .freigeben = [this](const QString &b) {
                ablauf << QStringLiteral("freigeben ") + b;
                if (gehalten == b)
                    gehalten.clear();
            },
            .hinweisGeaendert = [this] { ablauf << QStringLiteral("hinweis"); },
        });
    }
    bool beantworte(const QString &b, bool erteilt)
    {
        if (erteilt)
            gehalten = b;
        return sperre->beantwortet(b, erteilt);
    }
};

const QString kFlaechen = QStringLiteral("flaechen");
const QString kTurniere = QStringLiteral("turniere");

Seitenlage hauptrechner(const QString &bereich) { return {.bereich = bereich}; }
Seitenlage arbeitsplatz(const QString &bereich, bool bearbeitbar = true)
{
    return {.bereich = bereich, .nurAnsicht = true, .arbeitsplatz = true, .bearbeitbar = bearbeitbar};
}

} // namespace

class TstSeitensperre : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void seiteOhneSperre()
    {
        Netzattrappe n;
        QVERIFY(!n.sperre->eingabe(hauptrechner(QString()), true));
        QVERIFY(n.sperre->eingabe(arbeitsplatz(QString()), true)); // nur Ansicht
        QVERIFY(n.sperre->eingabe(arbeitsplatz(kFlaechen, false), true));
        QCOMPARE(n.ablauf, QStringList());
    }

    void hauptrechnerErteiltSofort()
    {
        Netzattrappe n;
        QVERIFY(n.sperre->eingabe(hauptrechner(kFlaechen), false)); // Loslassen fordert nichts an
        QCOMPARE(n.ablauf, QStringList());
        QVERIFY(!n.sperre->eingabe(hauptrechner(kFlaechen), true)); // dieselbe Eingabe geht durch
        QCOMPARE(n.sperre->bereich(), kFlaechen);
        QVERIFY(!n.sperre->eingabe(hauptrechner(kFlaechen), true));
        QCOMPARE(n.ablauf, QStringList{QStringLiteral("anfordern flaechen")});
    }

    void hauptrechnerLehntSofortAb()
    {
        Netzattrappe n;
        n.antwort = Antwort::Abgelehnt;
        QVERIFY(n.sperre->eingabe(hauptrechner(kFlaechen), true));
        QVERIFY(n.sperre->bereich().isEmpty());
        QVERIFY(n.sperre->eingabe(hauptrechner(kFlaechen), true)); // die nächste Eingabe fragt neu
        QCOMPARE(n.ablauf.count(QStringLiteral("anfordern flaechen")), 2);
    }

    void arbeitsplatzWartetAufAntwort()
    {
        Netzattrappe n;
        n.antwort = Antwort::Spaeter;
        QVERIFY(n.sperre->eingabe(arbeitsplatz(kFlaechen), true));
        QVERIFY(n.sperre->eingabe(arbeitsplatz(kFlaechen), true)); // schon angefragt: nicht noch einmal
        QCOMPARE(n.ablauf, (QStringList{QStringLiteral("anfordern flaechen"), QStringLiteral("hinweis")}));
        QVERIFY(!n.beantworte(kTurniere, false)); // Antwort für einen anderen Bereich
        QCOMPARE(n.sperre->bereich(), kFlaechen);
        QVERIFY(n.beantworte(kFlaechen, true));
        QVERIFY(!n.sperre->eingabe(arbeitsplatz(kFlaechen), true));
    }

    void seitenwechselGibtFrei()
    {
        Netzattrappe n;
        QVERIFY(!n.sperre->eingabe(hauptrechner(kFlaechen), true));
        n.sperre->verlasse(kFlaechen); // dieselbe Seite: hält weiter
        QCOMPARE(n.sperre->bereich(), kFlaechen);
        n.ablauf.clear();
        QVERIFY(!n.sperre->eingabe(hauptrechner(kTurniere), true)); // ohne verlasse(): erst freigeben, dann anfordern
        QCOMPARE(n.ablauf, (QStringList{QStringLiteral("freigeben flaechen"), QStringLiteral("hinweis"), QStringLiteral("anfordern turniere")}));
        n.ablauf.clear();
        n.sperre->verlasse(QString());
        QCOMPARE(n.ablauf, (QStringList{QStringLiteral("freigeben turniere"), QStringLiteral("hinweis")}));
        n.sperre->gibAb(); // nichts mehr zu tun
        QCOMPARE(n.ablauf.size(), 2);
    }

    void verloreneSperreWirdNeuAngefordert()
    {
        Netzattrappe n;
        QVERIFY(!n.sperre->eingabe(hauptrechner(kFlaechen), true));
        n.gehalten.clear();
        QVERIFY(!n.sperre->eingabe(hauptrechner(kFlaechen), true));
        QCOMPARE(n.ablauf.count(QStringLiteral("anfordern flaechen")), 2);
    }

    void hinweise()
    {
        Netzattrappe n;
        n.antwort = Antwort::Spaeter;
        const QString name = QStringLiteral("Flächen");
        const auto hinweis = [&](const Seitenlage &l, const QString &bei = {}) { return n.sperre->hinweis(l, name, bei); };
        QVERIFY(hinweis(hauptrechner(kFlaechen)).text.isEmpty());
        QVERIFY(hinweis(arbeitsplatz(QString())).text.isEmpty());
        QVERIFY(hinweis(arbeitsplatz(kFlaechen, false)).text.isEmpty());
        const Seitenhinweis fremd = hinweis(hauptrechner(kFlaechen), QStringLiteral("Saal 2"));
        QCOMPARE(fremd.text, QStringLiteral("Wird gerade an Rechner „Saal 2“ bearbeitet – nur Ansicht"));
        QVERIFY(fremd.fremd);

        QVERIFY(hinweis(arbeitsplatz(kFlaechen)).text.startsWith(QStringLiteral("Zum Bearbeiten in die Seite klicken")));
        QVERIFY(n.sperre->eingabe(arbeitsplatz(kFlaechen), true));
        QCOMPARE(hinweis(arbeitsplatz(kFlaechen)).text, QStringLiteral("Bearbeiten wird beim Hauptrechner angefragt …"));
        n.beantworte(kFlaechen, true);
        const Seitenhinweis eigen = hinweis(arbeitsplatz(kFlaechen));
        QCOMPARE(eigen.text, QStringLiteral("Flächen: Sie bearbeiten sie an diesem Rechner; Änderungen gehen an den Hauptrechner."));
        QVERIFY(!eigen.fremd);

        Seitenlage abgeloest = hauptrechner(QString());
        abgeloest.abgeloest = true;
        QVERIFY(hinweis(abgeloest).fremd && hinweis(abgeloest).text.startsWith(QStringLiteral("Nur Ansicht: Ein anderer Rechner")));
    }

    // Die Texte stehen in der Übersetzung weiter unter tz::Hauptfenster.
    void ablehnungDeutschUndEnglisch()
    {
        QCOMPARE(Seitensperre::ablehnung(QStringLiteral("Flächen"), QString()),
                 QStringLiteral("Flächen kann an diesem Rechner gerade nicht bearbeitet werden."));
        const QString bei = Seitensperre::ablehnung(QStringLiteral("Flächen"), QStringLiteral("Saal 2"));
        QCOMPARE(bei, QStringLiteral("Flächen wird gerade an Rechner „Saal 2“ bearbeitet – nur Ansicht."));
        if (!englischVerfuegbar())
            QSKIP("ohne Qt Linguist gebaut");
        richteSpracheEin(Oberflaechensprache::Englisch);
        const QString englisch = Seitensperre::ablehnung(QStringLiteral("Flächen"), QStringLiteral("Saal 2"));
        QVERIFY2(englisch != bei && englisch.contains(QStringLiteral("Saal 2")), qPrintable(englisch));
    }
};

QTEST_GUILESS_MAIN(TstSeitensperre)
#include "tst_seitensperre.moc"
