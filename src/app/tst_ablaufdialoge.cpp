// Die Dialoge zum Turnierablauf einzeln, ohne Ablaufseite: was sie vorschlagen, freigeben und liefern. Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "ausfalldialog.h"
#include "esvlizenzen.h"
#include "nachmeldedialog.h"
#include "nichtangetretendialog.h"
#include "rueckzugdialog.h"
#include "schrittdialog.h"
#include "seiten.h"
#include "solotaenzedialog.h"
#include "sprache.h"
#include "startfolgedialog.h"
#include "trickdialog.h"
#include "verwarnungdialog.h"

#include "kern/ablauf.h"
#include "kern/stammdaten.h"
#include "kern/trickbegrenzung.h"

#include <QAbstractItemModel>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QtTest>

// Aus seiten.cpp und esvlizenzen.cpp, die das ganze Programm mitbrächten.
namespace tz {
QPushButton *knopf(const QString &text, QWidget *eltern) { return new QPushButton(text, eltern); }
QString anzeigeTitel(const Turnier &t, int) { return QString::fromStdString(t.titel); }
QString sonderstartName(Sonderstart s) { return QString::number(static_cast<int>(s)); }
EsvBestand esvBestand() { return {}; }
} // namespace tz

using namespace tz;

namespace {

struct Buehne {
    Veranstaltung v;
    QStringList meldungen;

    Buehne()
    {
        Turnier t;
        t.id = 7;
        t.titel = "Probeturnier";
        t.datum = "2027-03-06";
        t.taenze = {"Langsamer Walzer", "Tango"};
        t.wertungsrichterIds = {1, 2, 3};
        for (int i = 0; i < 8; ++i) {
            Starter s;
            s.id = i + 1;
            s.partner = {.vorname = "Arno", .nachname = "Probe" + std::to_string(i)};
            s.partnerin = {.vorname = "Britta", .nachname = "Probe" + std::to_string(i)};
            s.verein.name = "TSC Muster";
            v.starter.push_back(s);
            Meldung m;
            m.starterId = s.id;
            m.startnummer = 101 + i;
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
        }
        v.turniere.push_back(t);
        legeErsteRundeAn(this->t(), false);
        this->t().ablauf.runde = 0;
        this->t().ablauf.schritt = Ablaufschritt::Wertung;
    }
    Turnier &t() { return v.turniere[0]; }
    Runde &r() { return t().runden[0]; }
    Ablaufzugriff zugriff()
    {
        return {v, [this] { return &t(); }, [this](const QString &, const QString &text) { meldungen << text; }};
    }
};

// Das Feld neben der Beschriftung.
template<class T> T *feld(const QDialog &d, const char *beschriftung)
{
    for (const QLabel *l : d.findChildren<QLabel *>())
        if (l->text() == QString::fromUtf8(beschriftung))
            return qobject_cast<T *>(l->buddy());
    return nullptr;
}

QPushButton *ok(const QDialog &d) { return d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok); }

QPushButton *taste(const QDialog &d, const char *text)
{
    for (QPushButton *k : d.findChildren<QPushButton *>())
        if (k->text() == QString::fromUtf8(text))
            return k;
    return nullptr;
}

bool hatText(const QDialog &d, const char *teil)
{
    const auto l = d.findChildren<QLabel *>();
    return std::any_of(l.begin(), l.end(), [teil](const QLabel *x) { return x->text().contains(QString::fromUtf8(teil)); });
}

} // namespace

class TstAblaufdialoge : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void ausfall()
    {
        Buehne b;
        AusfallDialog d(b.zugriff(), b.t(), b.r(), nullptr);
        auto *paar = feld<QComboBox>(d, "Paar"), *ab = feld<QComboBox>(d, "ab Tanz"), *art = feld<QComboBox>(d, "Art");
        QVERIFY(paar && ab && art);
        QCOMPARE(paar->currentIndex(), -1); // nichts vorgewählt
        QCOMPARE(paar->itemText(2), QStringLiteral("103 Arno Probe2 / Britta Probe2"));
        paar->setCurrentIndex(2);
        QVERIFY(!ok(d)->isEnabled());
        art->setCurrentIndex(static_cast<int>(Ausfallart::NichtAngetreten)); // fehlt vom ersten Tanz an
        QCOMPARE(ab->currentIndex(), 0);
        QVERIFY(ok(d)->isEnabled());
        ab->setCurrentIndex(2); // nach der Runde: nur Disqualifikation
        QVERIFY(!ok(d)->isEnabled());
        art->setCurrentIndex(static_cast<int>(Ausfallart::Disqualifikation));
        QVERIFY(ok(d)->isEnabled());
        ok(d)->click();
        QCOMPARE(b.meldungen, QStringList{QStringLiteral("Eine Disqualifikation braucht eine Begründung (Turnierbericht).")});
        QCOMPARE(d.result(), static_cast<int>(QDialog::Rejected));
        feld<QLineEdit>(d, "Begründung")->setText(QStringLiteral(" Hebefigur "));
        ok(d)->click();
        QCOMPARE(d.result(), static_cast<int>(QDialog::Accepted));
        const Rundenausfall a = d.ausfall();
        QCOMPARE(a.startnummer, 103);
        QCOMPARE(a.abTanz, 2);
        QCOMPARE(a.art, Ausfallart::Disqualifikation);
        QVERIFY(!a.entschuldigt);
        QCOMPARE(a.begruendung, std::string("Hebefigur"));
    }

    void ausfallNachDerWertung() // dann ist es in der Regel eine Disqualifikation
    {
        Buehne b;
        b.t().ablauf.schritt = Ablaufschritt::Qualifikation;
        const AusfallDialog d(b.zugriff(), b.t(), b.r(), nullptr);
        QCOMPARE(d.ausfall().abTanz, 2);
        QCOMPARE(d.ausfall().art, Ausfallart::Disqualifikation);
    }

    void nichtAngetreten()
    {
        Buehne b;
        b.r().zuQualifizieren = 3;
        for (const int z : {0, 1, 2, 3}) // ab 105 ohne Kreuz
            b.r().wertungen[0][static_cast<std::size_t>(z)][0] = 1;
        b.r().erfassteZettel = {1, 2, 3};
        b.r().ausfaelle.push_back({106, 1, Ausfallart::Aufgabe, false, ""}); // anderer Vermerk: hier nicht zu ändern
        b.t().ablauf.schritt = Ablaufschritt::Qualifikation;
        NichtAngetretenDialog d(b.zugriff(), b.t(), b.r(), nullptr);
        auto *liste = d.findChild<QTableWidget *>();
        auto *nummer = d.findChild<QLineEdit *>(QStringLiteral("nichtAngetretenNummer"));
        auto *stand = d.findChild<QLabel *>(QStringLiteral("nichtAngetretenStand"));
        QVERIFY(liste->isRowHidden(0) && !liste->isRowHidden(4)); // nach der Runde zuerst nur die Verdächtigen
        QVERIFY(liste->item(0, 2)->text().startsWith(QStringLiteral("1 Kreuz"))); // Mehrzahl ohne Übersetzungsdatei: „Kreuz(e)“
        QCOMPARE(liste->item(4, 2)->text(), QStringLiteral("ohne Kreuz"));
        const auto tippe = [&](const char *text) {
            nummer->setText(QString::fromUtf8(text));
            QTest::keyClick(nummer, Qt::Key_Return);
        };
        tippe("105");
        tippe("102");
        QCOMPARE(d.gewaehlt(), (std::vector<int>{102, 105}));
        QCOMPARE(d.neuMitKreuzen(), QStringList{QStringLiteral("102")});
        QVERIFY(!liste->isRowHidden(1));
        QCOMPARE(stand->text(), QStringLiteral("2 nicht angetreten"));
        tippe("102"); // noch einmal: zurück
        QCOMPARE(d.gewaehlt(), std::vector<int>{105});
        QVERIFY(d.neuMitKreuzen().isEmpty());
        tippe("199");
        QCOMPARE(stand->text(), QStringLiteral("Nr. 199 steht nicht in dieser Runde."));
        tippe("106");
        QCOMPARE(stand->text(), QStringLiteral("Nr. 106 hat schon einen anderen Vermerk."));
        QCOMPARE(d.gewaehlt(), std::vector<int>{105});
        QCOMPARE(d.result(), 0); // die Eingabetaste im Nummernfeld übernimmt nichts
    }

    void rueckzug()
    {
        Buehne b;
        b.r().ausfaelle.push_back({102, 0, Ausfallart::NichtAngetreten, false, ""}); // tanzt schon nicht mehr
        RueckzugDialog d(b.zugriff(), b.t(), b.r(), QStringLiteral("Nachrücken …"), nullptr);
        auto *paar = feld<QComboBox>(d, "Paar");
        QCOMPARE(paar->count(), 7);
        QCOMPARE(paar->findData(102), -1);
        QCOMPARE(d.startnummer(), 0);
        QVERIFY(!ok(d)->isEnabled());
        paar->setCurrentIndex(paar->findData(104));
        QVERIFY(ok(d)->isEnabled());
        QCOMPARE(d.startnummer(), 104);
        QCOMPARE(d.nachruecker(), 0); // beim DTV rückt niemand nach
        QVERIFY(!d.entschuldigt());
    }

    void schrittbegrenzung()
    {
        Buehne b;
        b.r().schrittvermerke.push_back({.startnummer = 103});
        SchrittDialog d(b.zugriff(), b.t(), b.r(), nullptr);
        auto *paar = feld<QComboBox>(d, "Paar"), *art = feld<QComboBox>(d, "Vermerk");
        QVERIFY(paar->itemText(2).endsWith(QStringLiteral(" – schon verwarnt")));
        QVERIFY(!paar->itemText(1).contains(QStringLiteral("verwarnt")));
        paar->setCurrentIndex(1);
        QVERIFY(!ok(d)->isEnabled());
        art->setCurrentIndex(0);
        QVERIFY(ok(d)->isEnabled() && !d.disqualifikation());
        art->setCurrentIndex(1);
        QVERIFY(d.disqualifikation());
        QCOMPARE(d.startnummer(), 102);
    }

    void verwarnung()
    {
        Buehne b;
        b.r().verwarnungen.push_back({103, "Hebefigur"});
        VerwarnungDialog d(b.zugriff(), b.t(), b.r(), nullptr);
        auto *paar = feld<QComboBox>(d, "Paar");
        paar->setCurrentIndex(1);
        QVERIFY(hatText(d, "ändert die Wertung nicht"));
        QVERIFY(!ok(d)->isEnabled()); // ohne Verstoß
        feld<QLineEdit>(d, "Verstoß")->setText(QStringLiteral(" zu laut "));
        QVERIFY(ok(d)->isEnabled());
        QCOMPARE(d.verwarnung().startnummer, 102);
        QCOMPARE(d.verwarnung().grund, std::string("zu laut"));
        paar->setCurrentIndex(2);
        QVERIFY(hatText(d, "Schon verwarnt (Vorrunde: Hebefigur)."));
    }

    void trickbegrenzung()
    {
        Buehne b;
        b.r().phasentyp = Phasentyp::Auswahl;
        setzeTrickvermerk(b.t(), kTrickProbe, 103, false);
        setzeTrickvermerk(b.t(), 0, 104, false);
        TrickDialog d(b.zugriff(), b.t(), 0, "G I 8.3.1", nullptr);
        auto *wo = feld<QComboBox>(d, "Festgestellt in"), *wer = feld<QComboBox>(d, "Formation"), *art = feld<QComboBox>(d, "Vermerk");
        QPushButton *zurueck = taste(d, "Vermerk zurücknehmen");
        QCOMPARE(d.startnummer(), -1);
        QVERIFY(!ok(d)->isEnabled() && zurueck->isHidden());
        wer->setCurrentIndex(0);
        QVERIFY(!d.disqualifikation() && ok(d)->isEnabled());
        QVERIFY(hatText(d, "Erster Verstoß in diesem Turnier: Verwarnung (G I 8.3.1)."));
        wer->setCurrentIndex(2); // in der Probe verwarnt: zweiter Verstoß
        QVERIFY(d.disqualifikation() && ok(d)->isEnabled());
        QVERIFY(hatText(d, "Schon verwarnt (Probe)."));
        QVERIFY(zurueck->isHidden()); // der Vermerk steht an der Probe, nicht hier
        wer->setCurrentIndex(3); // steht hier schon so
        QVERIFY(!ok(d)->isEnabled() && !zurueck->isHidden());
        art->setCurrentIndex(1);
        QVERIFY(ok(d)->isEnabled());
        wo->setCurrentIndex(1); // Probe: nur Verwarnung, neu wählen
        QVERIFY(!art->isEnabled() && !d.disqualifikation());
        QCOMPARE(d.ort(), kTrickProbe);
        QCOMPARE(d.startnummer(), -1);
        wer->setCurrentIndex(2);
        QVERIFY(!d.zuruecknehmen());
        zurueck->click();
        QVERIFY(d.zuruecknehmen());
        QCOMPARE(d.result(), static_cast<int>(QDialog::Accepted));
        QCOMPARE(d.startnummer(), 103);
    }

    void startfolge()
    {
        Buehne b;
        b.r().einzelvortrag = true;
        StartfolgeDialog d(b.zugriff(), b.t(), 0, nullptr);
        QCOMPARE(d.folge(), (std::vector<int>{101, 102, 103, 104, 105, 106, 107, 108})); // noch nicht gelost
        QVERIFY(!d.findChild<QPushButton *>(QStringLiteral("umgekehrt"))->isEnabled()); // keine Runde davor
        taste(d, "Absteigend")->click();
        QCOMPARE(d.folge(), (std::vector<int>{108, 107, 106, 105, 104, 103, 102, 101}));
        taste(d, "Früher")->click(); // steht schon vorn
        taste(d, "Später")->click();
        QCOMPARE(d.folge(), (std::vector<int>{107, 108, 106, 105, 104, 103, 102, 101}));
        QCOMPARE(d.findChild<QListWidget *>()->currentRow(), 1);
        taste(d, "Aufsteigend")->click();
        QCOMPARE(d.folge().front(), 101);
    }

    void solotaenze()
    {
        Buehne b;
        SolotaenzeDialog d(b.zugriff(), b.t(), b.r(), nullptr);
        const auto kaesten = d.findChildren<QCheckBox *>();
        QCOMPARE(kaesten.size(), 2);
        QVERIFY(!d.folge() && d.solotaenze().empty());
        QVERIFY(d.unveraendert(b.t(), b.r()));
        kaesten[1]->setChecked(true);
        QCOMPARE(d.solotaenze(), std::vector<std::string>{"Tango"});
        QVERIFY(!d.unveraendert(b.t(), b.r()));
    }

    void nachmeldung()
    {
        Buehne b;
        b.v.starter[2].verein.name = "TC Beispiel";
        NachmeldeDialog d(b.zugriff(), b.t(), nullptr);
        QVERIFY(feld<QComboBox>(d, "Nachmelden zu") == nullptr); // nur ein Turnier
        auto *vorschlaege = d.findChild<QCompleter *>(QStringLiteral("starterVorschlag"))->model();
        QCOMPARE(vorschlaege->rowCount(), 8);
        QCOMPARE(vorschlaege->index(2, 0).data().toString(), QStringLiteral("Arno Probe2 / Britta Probe2 – TC Beispiel"));
        feld<QLineEdit>(d, "Partner")->setText(QStringLiteral("  arno  probe2 "));
        feld<QLineEdit>(d, "Partnerin")->setText(QStringLiteral("Britta Probe2"));
        Nachmeldung n = d.nachmeldung();
        QCOMPARE(n.zu, &b.t());
        QCOMPARE(n.sonderstart, Sonderstart::Keine);
        QCOMPARE(vorhandenerStarter(b.v, n), &b.v.starter[2]); // Groß- und Kleinschreibung, Leerzeichen; kein Verein genannt
        n.verein = QStringLiteral("TSC Muster");
        QVERIFY(!vorhandenerStarter(b.v, n)); // gleicher Name, anderer Verein
        n.verein = QStringLiteral("TC Beispiel");
        n.partnerin = QStringLiteral("Britta Probe3");
        QVERIFY(!vorhandenerStarter(b.v, n));
    }
};

QTEST_MAIN(TstAblaufdialoge)
#include "tst_ablaufdialoge.moc"
