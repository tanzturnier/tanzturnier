// Dialog „Startgelder festlegen“ (startgeldzuweisung.h). Nur erfundene Namen.
#include "startgeldzuweisung.h"

#include "kern/stammdaten.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTableWidget>
#include <QtTest>

using namespace tz;

class TstStartgeldzuweisung : public QObject {
    Q_OBJECT

    // 1 Hgr. D Standard, 2 Hgr. D Latein, 3 Sen. I D Standard (12,00 €), 4 WDSF Open Adult Latein.
    static Veranstaltung beispiel()
    {
        Veranstaltung v;
        v.titel = "Startgeldtest (erfunden)";
        auto turnier = [&v](int id, const char *form, const char *gruppe, const char *klasse, const char *art) {
            Turnier t;
            t.id = id;
            t.wettbewerbsart = "Einzel";
            t.turnierform = form;
            t.startgruppe = gruppe;
            t.startklasse = klasse;
            t.turnierart = art;
            t.datum = "2027-03-14";
            v.turniere.push_back(t);
        };
        turnier(1, "OT", "Hauptgruppe", "D", "Standard");
        turnier(2, "OT", "Hauptgruppe", "D", "Latein");
        turnier(3, "OT", "Senioren I", "D", "Standard");
        turnier(4, "WDSF Open", "Adult", "", "Latein");
        v.turniere[2].startgeld = 1200;
        for (int i = 1; i <= 2; ++i) {
            Starter s;
            s.id = i;
            s.partner = {"Max", "Probe" + std::to_string(i), "", ""};
            v.starter.push_back(s);
        }
        melde(v, v.turniere[2], 1);
        melde(v, v.turniere[2], 2);
        meldungVon(v.turniere[2], 2)->gebuehr = {Gebuehrart::Abweichend, 500};
        return v;
    }

    struct Aufbau {
        Veranstaltung v = beispiel();
        Startgeldverlauf verlauf;
        QHash<int, QString> gesperrt;
        int uebernommen = 0;
        QStringList fragen;
        bool antwort = true;
        std::unique_ptr<StartgeldzuweisungDialog> d;
        Aufbau() { oeffne(); }
        void oeffne()
        {
            Startgeldumgebung u;
            u.titel = [](const Turnier &t, int) {
                return QString::fromStdString(t.startgruppe + " " + t.startklasse + " " + t.turnierart).simplified();
            };
            u.gesperrtBei = [this](int id) { return gesperrt.value(id); };
            u.uebernommen = [this] { ++uebernommen; };
            d = std::make_unique<StartgeldzuweisungDialog>(v, verlauf, u);
            d->rueckfrage = [this](const QString &t) {
                fragen << t;
                return antwort;
            };
            d->show();
        }
        void weiseZu(const QList<int> &ids, const QString &geld, const QString &zuschlag = {})
        {
            for (int id : ids)
                d->waehle(id, true);
            d->startgeldFeld()->setText(geld);
            d->zuschlagFeld()->setText(zuschlag);
            QVERIFY(d->weiseZu());
        }
        Startgeldsatz satz(int id) const { return startgeldsatz(v.turniere[static_cast<size_t>(id - 1)]); }
    };

    static QString zelle(const Aufbau &a, int z, int s) { return a.d->tabelle()->item(z, s)->text(); }

    static void setzeFilter(QComboBox *b, const QString &wert)
    {
        const int i = b->findData(wert);
        QVERIFY(i > 0);
        b->setCurrentIndex(i);
    }

private slots:
    void vormerkenZeigtVorherNachherUndSchreibtNichts()
    {
        Aufbau a;
        a.weiseZu({1, 3}, "15", "5,50");
        QCOMPARE(a.satz(1), Startgeldsatz{});
        QCOMPARE(a.satz(3), (Startgeldsatz{1200, 0}));
        QCOMPARE(zelle(a, 0, StartgeldzuweisungDialog::SpStartgeld), QStringLiteral("– → 15,00 €"));
        QCOMPARE(zelle(a, 2, StartgeldzuweisungDialog::SpStartgeld), QStringLiteral("12,00 € → 15,00 €"));
        QCOMPARE(zelle(a, 0, StartgeldzuweisungDialog::SpZuschlag), QStringLiteral("– → 5,50 €"));
        QVERIFY(zelle(a, 2, StartgeldzuweisungDialog::SpHinweis).contains(QStringLiteral("ersetzt")));
        QVERIFY(zelle(a, 0, StartgeldzuweisungDialog::SpHinweis).isEmpty());
        // Bereit für den nächsten Betrag: nichts angekreuzt, Felder leer, Betrag in der Liste.
        QVERIFY(!a.d->zuweisenKnopf()->isEnabled());
        QVERIFY(a.d->startgeldFeld()->text().isEmpty());
        QVERIFY(qobject_cast<QComboBox *>(a.d->startgeldFeld()->parentWidget())->findText(QStringLiteral("15,00")) >= 0);
        QCOMPARE(a.uebernommen, 0);
    }

    // TSO C 14.1: Der Hinweis steht schon beim Vormerken in der Liste. Befund RW-7 vom 2026-12-31.
    void hinweisAufObergrenze()
    {
        Aufbau a;
        a.v.turniere[0].startgruppe = "Kinder II";
        a.oeffne();
        a.weiseZu({1, 2}, "15");
        QVERIFY(zelle(a, 0, StartgeldzuweisungDialog::SpHinweis).isEmpty());
        a.weiseZu({1, 2}, "16");
        QCOMPARE(zelle(a, 0, StartgeldzuweisungDialog::SpHinweis), QStringLiteral("mehr als 15,00 € (TSO C 14.1)"));
        QVERIFY(zelle(a, 1, StartgeldzuweisungDialog::SpHinweis).isEmpty());
        QVERIFY(a.d->uebernimm()); // keine Sperre
        QCOMPARE(a.satz(1), (Startgeldsatz{1600, 0}));
    }

    void ersetzenNurNachRueckfrage()
    {
        Aufbau a;
        a.weiseZu({1, 3}, "15");
        a.antwort = false;
        QVERIFY(!a.d->uebernimm());
        QCOMPARE(a.fragen.size(), 1);
        QVERIFY(a.fragen[0].contains(QStringLiteral("Senioren I D Standard: 12,00 € → 15,00 €")));
        QVERIFY(!a.fragen[0].contains(QStringLiteral("Hauptgruppe")));
        QCOMPARE(a.satz(1), Startgeldsatz{});
        QCOMPARE(a.d->vorgemerkt().size(), size_t(2)); // Vormerkung bleibt
        a.antwort = true;
        QVERIFY(a.d->uebernimm());
        QCOMPARE(a.satz(1), (Startgeldsatz{1500, 0}));
        QCOMPARE(a.satz(3), (Startgeldsatz{1500, 0}));
        QCOMPARE(a.uebernommen, 1);
        QCOMPARE(meldungVon(a.v.turniere[2], 2)->gebuehr.betrag, Cent(500));
        QVERIFY(a.d->vorgemerkt().empty());
    }

    void nurNeueBetraegeOhneRueckfrage()
    {
        Aufbau a;
        a.weiseZu({1, 2}, "15");
        a.weiseZu({4}, "40", "10");
        QVERIFY(a.d->uebernimm());
        QVERIFY(a.fragen.isEmpty());
        QCOMPARE(a.satz(2), (Startgeldsatz{1500, 0}));
        QCOMPARE(a.satz(4), (Startgeldsatz{4000, 1000}));
    }

    void leeresFeldBleibtUnveraendertNullLoescht()
    {
        Aufbau a;
        a.weiseZu({3}, "", "4");
        QCOMPARE(a.d->vorgemerkt()[0].nachher, (Startgeldsatz{1200, 400}));
        a.weiseZu({3}, "0");
        QCOMPARE(a.d->vorgemerkt()[0].nachher, (Startgeldsatz{0, 400}));
        QVERIFY(a.d->uebernimm());
        QCOMPARE(a.fragen.size(), 1); // 12,00 € entfällt
        // Der bisherige Betrag ist keine Änderung.
        a.weiseZu({3}, "0", "4");
        QVERIFY(a.d->vorgemerkt().empty());
    }

    void unlesbareBetraegeWerdenAbgewiesen()
    {
        Aufbau a;
        a.d->waehle(1, true);
        a.d->startgeldFeld()->setText("zwölf");
        QVERIFY(!a.d->weiseZu());
        a.d->startgeldFeld()->setText("12,505");
        QVERIFY(!a.d->weiseZu());
        a.d->startgeldFeld()->clear();
        QVERIFY(!a.d->weiseZu());
        QVERIFY(a.d->vorgemerkt().empty());
        QCOMPARE(a.d->startgeldFeld()->placeholderText(), QStringLiteral("unverändert"));
    }

    void filterUndAlleAnkreuzen()
    {
        Aufbau a;
        QVERIFY(!a.d->filter(StartgeldzuweisungDialog::NachWettbewerbsart)->isVisibleTo(a.d.get())); // nur ein Wert
        QVERIFY(a.d->filter(StartgeldzuweisungDialog::NachVerband)->isVisibleTo(a.d.get()));
        setzeFilter(a.d->filter(StartgeldzuweisungDialog::NachVerband), "WDSF");
        QCOMPARE(a.d->tabelle()->rowCount(), 1);
        a.d->filter(StartgeldzuweisungDialog::NachVerband)->setCurrentIndex(0);
        setzeFilter(a.d->filter(StartgeldzuweisungDialog::NachKlasse), "D");
        QCOMPARE(a.d->tabelle()->rowCount(), 3);
        setzeFilter(a.d->filter(StartgeldzuweisungDialog::NachTurnierart), "Standard");
        QCOMPARE(a.d->tabelle()->rowCount(), 2);
        a.d->nurOhne()->setChecked(true);
        QCOMPARE(a.d->tabelle()->rowCount(), 1);
        a.d->nurOhne()->setChecked(false);
        a.d->alle()->click();
        a.d->startgeldFeld()->setText("9");
        QTest::keyClick(a.d->startgeldFeld(), Qt::Key_Return); // Eingabetaste weist zu, schließt nichts
        QVERIFY(a.d->isVisible());
        const auto plan = a.d->vorgemerkt();
        QCOMPARE(plan.size(), size_t(2));
        QCOMPARE(plan[0].turnierId, 1);
        QCOMPARE(plan[1].turnierId, 3);
        // Ausgeblendete Turniere sind nie angekreuzt.
        a.d->waehle(1, true);
        setzeFilter(a.d->filter(StartgeldzuweisungDialog::NachGruppe), "Senioren I");
        a.d->filter(StartgeldzuweisungDialog::NachGruppe)->setCurrentIndex(0);
        QCOMPARE(a.d->tabelle()->item(0, 0)->checkState(), Qt::Unchecked);
    }

    void warntBeiSchonBezahlten()
    {
        Aufbau a;
        Zahlung z;
        z.kennung = "z1";
        z.starterId = 1;
        z.betrag = 1200;
        QVERIFY(bucheZahlung(a.v, z).empty());
        a.weiseZu({3}, "15");
        QVERIFY(zelle(a, 2, StartgeldzuweisungDialog::SpHinweis).contains(QStringLiteral("bezahlt")));
        QVERIFY(a.d->stand()->text().contains(QStringLiteral("3,00 € mehr offen")));
        QVERIFY(a.d->uebernimm());
        QVERIFY(a.fragen[0].contains(QStringLiteral("schon bezahlt")));
        QCOMPARE(a.v.zahlungen.size(), size_t(1));
        QCOMPARE(startgeldDesStarters(a.v, 1).offen, Cent(300));
        QVERIFY(a.d->nimmZurueck()); // ändert das Soll wieder: fragt ebenfalls
        QCOMPARE(a.fragen.size(), 2);
        QCOMPARE(startgeldDesStarters(a.v, 1).offen, Cent(0));
    }

    void gesperrteTurniereBleiben()
    {
        Aufbau a;
        a.gesperrt[2] = "Kasse";
        a.d->aktualisiere();
        QVERIFY(!a.d->tabelle()->item(1, 0)->flags().testFlag(Qt::ItemIsUserCheckable));
        QVERIFY(zelle(a, 1, StartgeldzuweisungDialog::SpHinweis).contains(QStringLiteral("Kasse")));
        a.d->alle()->click();
        a.d->startgeldFeld()->setText("20");
        QVERIFY(a.d->weiseZu());
        QCOMPARE(a.d->vorgemerkt().size(), size_t(3));
        a.gesperrt[1] = "Kasse"; // nach dem Vormerken gesperrt
        QVERIFY(a.d->uebernimm());
        QCOMPARE(a.satz(1), Startgeldsatz{});
        QCOMPARE(a.satz(2), Startgeldsatz{});
        QCOMPARE(a.satz(3).startgeld, Cent(2000));
        QCOMPARE(a.d->vorgemerkt().size(), size_t(1)); // Turnier 1 bleibt vorgemerkt
        // Beim Zurücknehmen gesperrt: bleibt für später stehen.
        a.gesperrt[3] = "Kasse";
        QVERIFY(a.d->nimmZurueck());
        QCOMPARE(a.satz(4), Startgeldsatz{});
        QCOMPARE(a.satz(3).startgeld, Cent(2000));
        QCOMPARE(a.verlauf.size(), size_t(1));
        a.gesperrt.clear();
        QVERIFY(a.d->nimmZurueck());
        QCOMPARE(a.satz(3).startgeld, Cent(1200));
        QVERIFY(a.verlauf.empty());
        QVERIFY(!a.d->nimmZurueck());
    }

    void aenderungVonAussenBleibtSichtbar()
    {
        Aufbau a;
        a.weiseZu({1}, "15");
        a.v.turniere[0].startgeld = 1800; // anderer Rechner
        a.d->aktualisiere();
        QCOMPARE(zelle(a, 0, StartgeldzuweisungDialog::SpStartgeld), QStringLiteral("18,00 € → 15,00 €"));
        QVERIFY(zelle(a, 0, StartgeldzuweisungDialog::SpHinweis).contains(QStringLiteral("inzwischen geändert")));
        QVERIFY(a.d->uebernimm());
        QCOMPARE(a.fragen.size(), 1);
        // Turnier gelöscht: Zurücknehmen läuft durch.
        a.v.turniere.erase(a.v.turniere.begin());
        a.d->aktualisiere();
        QVERIFY(a.d->nimmZurueck());
        QVERIFY(a.verlauf.empty());
    }

    void zuruecknehmenNachDemSchliessen()
    {
        Aufbau a;
        a.weiseZu({1, 2}, "15");
        QVERIFY(a.d->uebernimm());
        a.d->reject();
        QVERIFY(a.fragen.isEmpty()); // nichts vorgemerkt
        a.oeffne();
        QVERIFY(a.d->zuruecknehmenKnopf()->isEnabled());
        a.weiseZu({4}, "40"); // Vormerkung überlebt das Zurücknehmen
        QVERIFY(a.d->nimmZurueck());
        QCOMPARE(a.satz(1), Startgeldsatz{});
        QCOMPARE(a.d->vorgemerkt().size(), size_t(1));
        a.antwort = false;
        a.d->reject(); // Vormerkung offen: Rückfrage, bleibt offen
        QVERIFY(a.d->isVisible());
        a.d->entferneVormerkungen();
        a.d->reject();
        QVERIFY(!a.d->isVisible());
    }

    // Erst die Sonderfälle, dann „der Rest“: Vorgemerktes darf nicht noch einmal drankommen.
    void nurOhneStartgeldLaesstVorgemerkteWeg()
    {
        Aufbau a;
        a.d->nurOhne()->setChecked(true);
        QCOMPARE(a.d->tabelle()->rowCount(), 3);
        a.weiseZu({4}, "40");
        QCOMPARE(a.d->tabelle()->rowCount(), 2);
        a.d->alle()->click();
        a.d->startgeldFeld()->setText("15");
        QVERIFY(a.d->weiseZu());
        QVERIFY(a.d->uebernimm());
        QCOMPARE(a.satz(4).startgeld, Cent(4000));
        QCOMPARE(a.satz(1).startgeld, Cent(1500));
    }

    void ersetzteVormerkungWirdGemeldet()
    {
        Aufbau a;
        a.weiseZu({1}, "10");
        QVERIFY(a.d->meldung()->isHidden());
        a.weiseZu({1}, "", "3"); // nur der Zuschlag kommt dazu
        QVERIFY(a.d->meldung()->isHidden());
        a.weiseZu({1, 2}, "15");
        QVERIFY(a.d->meldung()->isVisible());
        QVERIFY(a.d->meldung()->text().contains(QStringLiteral("vorgemerkter Betrag ersetzt")));
    }

    void sucheTrenntKlasseUndWortteil()
    {
        Aufbau a;
        a.v.turniere[2].startklasse = "C"; // Senioren I C Standard: ein „d“ steckt nur in „Standard“
        a.d->aktualisiere();
        a.d->suche()->setText("senioren d");
        QCOMPARE(a.d->tabelle()->rowCount(), 0);
        a.d->suche()->setText("senioren c");
        QCOMPARE(a.d->tabelle()->rowCount(), 1);
        a.d->suche()->setText("hgr. d stand");
        QCOMPARE(a.d->tabelle()->rowCount(), 1);
        QCOMPARE(zelle(a, 0, 0), QStringLiteral("Hauptgruppe D Standard"));
    }

    void zuruecknehmenRuhtBeiOffenenVormerkungen()
    {
        Aufbau a;
        a.weiseZu({1, 2}, "15");
        QVERIFY(a.d->uebernimm());
        QVERIFY(a.d->zuruecknehmenKnopf()->isEnabled());
        QVERIFY(a.d->zuruecknehmenKnopf()->text().contains(QStringLiteral("(2)")));
        a.weiseZu({4}, "40");
        QVERIFY(!a.d->zuruecknehmenKnopf()->isEnabled());
        a.d->entferneVormerkungen();
        QVERIFY(a.d->zuruecknehmenKnopf()->isEnabled());
    }

    void getippterBetragGehtNichtStillVerloren()
    {
        Aufbau a;
        a.weiseZu({1}, "15");
        QVERIFY(a.d->uebernehmenKnopf()->isEnabled());
        a.d->waehle(2, true);
        a.d->startgeldFeld()->setText("20");
        QVERIFY(!a.d->uebernehmenKnopf()->isEnabled());
        QVERIFY(a.d->weiseZu());
        QVERIFY(a.d->uebernehmenKnopf()->isEnabled());
        QVERIFY(a.d->uebernimm());
        a.d->waehle(4, true);
        a.d->startgeldFeld()->setText("25");
        a.antwort = false;
        a.d->reject();
        QCOMPARE(a.fragen.size(), 1);
        QVERIFY(a.d->isVisible());
    }

    void entfernteKreuzeWerdenGemeldet()
    {
        Aufbau a;
        a.d->waehle(1, true);
        a.d->suche()->setText("latein");
        QVERIFY(a.d->meldung()->isVisible());
        QVERIFY(a.d->meldung()->text().contains(QStringLiteral("Kreuz")));
        a.d->suche()->clear();
        QVERIFY(a.d->meldung()->isHidden());
        // Ein zweites Enter nach dem Zuweisen meldet keinen Fehler.
        QTest::keyClick(a.d->startgeldFeld(), Qt::Key_Return);
        QVERIFY(a.d->meldung()->isHidden());
    }

    void betragsfelderBleibenAnIhremPlatz()
    {
        Aufbau a;
        QVERIFY(QTest::qWaitForWindowExposed(a.d.get()));
        auto lage = [&] {
            QCoreApplication::processEvents();
            return a.d->startgeldFeld()->mapTo(a.d.get(), QPoint(0, 0));
        };
        const QPoint vorher = lage();
        a.d->waehle(1, true);
        a.d->startgeldFeld()->setText("zwölf");
        QCOMPARE(lage(), vorher);
        QVERIFY(!a.d->weiseZu());
        QCOMPARE(lage(), vorher);
        a.weiseZu({1}, "15");
        QCOMPARE(lage(), vorher);
    }

    // Der längste Hinweis darf den Namen nicht aus der Tabelle drängen.
    void langerHinweisLaesstDenNamenStehen()
    {
        Aufbau a;
        QVERIFY(QTest::qWaitForWindowExposed(a.d.get()));
        Zahlung z;
        z.kennung = "z1";
        z.starterId = 1;
        z.betrag = 1200;
        QVERIFY(bucheZahlung(a.v, z).empty());
        a.weiseZu({3}, "15");
        a.v.turniere[2].startgeld = 1300;
        a.gesperrt[3] = "KASSE-MIT-EINEM-SEHR-LANGEN-RECHNERNAMEN-4F7K2LM";
        a.d->aktualisiere();
        QCoreApplication::processEvents();
        QVERIFY(zelle(a, 2, StartgeldzuweisungDialog::SpHinweis).contains(QStringLiteral("inzwischen geändert")));
        const QTableWidget *t = a.d->tabelle();
        const int noetig = t->fontMetrics().horizontalAdvance(QStringLiteral("Hauptgruppe D Standard"));
        QVERIFY(t->columnWidth(StartgeldzuweisungDialog::SpTurnier) > noetig);
        QVERIFY(!t->horizontalScrollBar()->isVisible());
    }

    void leertasteKreuztAlleMarkiertenAn()
    {
        Aufbau a;
        a.d->tabelle()->selectAll();
        a.d->tabelle()->setFocus();
        QTest::keyClick(a.d->tabelle(), Qt::Key_Space);
        for (int z = 0; z < 4; ++z)
            QCOMPARE(a.d->tabelle()->item(z, 0)->checkState(), Qt::Checked);
        QTest::keyClick(a.d->tabelle(), Qt::Key_Space);
        QVERIFY(!a.d->alle()->isChecked());
    }
};

QTEST_MAIN(TstStartgeldzuweisung)
#include "tst_startgeldzuweisung.moc"
