// Entscheidungsdialog der Turnierleitung (Regel-Engine Schritt 8): Option und
// Pflichtbegründung, Abbruch, Vermerk im Turnier; Einzel ohne Dialog.
#include "entscheidungsdialog.h"

#include "daten/regelwerkdatei.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/verfahren.h"
#include "../../tests/testregelwerk.h"

#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTimer>
#include <QtTest>

using namespace tz;

namespace {

// Einzel-Ablauf aus Schema 2, dessen Vorrunde immer eine Entscheidung zwischen
// Zwischen- und Endrunde verlangt (entscheidung@1, Pflichtbegründung).
QByteArray regeldatei(bool mitEntscheidung)
{
    QFile f(QStringLiteral(TZ_SCHEMA2 "/einzel-dtv.json"));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (!mitEntscheidung)
        return QJsonDocument(o).toJson();
    QJsonObject bs = o["bausteine"].toObject();
    QJsonArray erf = bs["erfordert"].toArray();
    erf.append(QStringLiteral("entscheidung@1"));
    bs["erfordert"] = erf;
    o["bausteine"] = bs;
    QJsonObject ab = o["ablaeufe"].toObject();
    QJsonObject ein = ab["einzel"].toObject();
    QJsonArray ph = ein["phasen"].toArray();
    for (qsizetype i = 0; i < ph.size(); ++i) {
        QJsonObject p = ph[i].toObject();
        if (p["id"].toString() != QStringLiteral("vorrunde"))
            continue;
        p["auswahl"] = QJsonObject{{"baustein", "entscheidung@1"}};
        p["weiter"] = QJsonArray{QJsonObject{{"sonst", true},
                                             {"ziele", QJsonArray{QJsonObject{{"ziel", "entscheidung"},
                                                                              {"durch", "turnierleiter"},
                                                                              {"optionen", QJsonArray{"zwischenrunde", "endrunde"}},
                                                                              {"begruendungPflicht", true}}}}}};
        ph[i] = p;
    }
    ein["phasen"] = ph;
    ab["einzel"] = ein;
    o["ablaeufe"] = ab;
    QJsonArray bsp = o["beispiele"].toArray();
    QJsonObject b0 = bsp[0].toObject();
    QJsonArray rn = b0["runden"].toArray();
    QJsonObject r0 = rn[0].toObject();
    r0["entscheidung"] = QStringLiteral("endrunde");
    rn[0] = r0;
    b0["runden"] = rn;
    bsp[0] = b0;
    o["beispiele"] = bsp;
    return QJsonDocument(o).toJson();
}

Turnier vorrundeGewertet(const Regelwerk &r)
{
    Turnier t;
    t.id = 1;
    t.taenze = {"LW"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 1; i <= 8; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        t.meldungen.push_back(m);
    }
    std::string f;
    if (!legeErsteRundeAn(t, false, r, &f))
        qWarning("%s", f.c_str());
    Runde &v = t.runden[0];
    for (auto &tanz : v.wertungen)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (auto &x : tanz[s])
                x = s < 6 ? 1 : 0;
    v.erfassteZettel = t.wertungsrichterIds;
    v.zettelstandBekannt = true;
    return t;
}

} // namespace

class TstEntscheidungsdialog : public QObject
{
    Q_OBJECT

private slots:
    void mitErsatz()
    {
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(regeldatei(true), r, &f), qPrintable(f));
        Turnier t = vorrundeGewertet(r);
        int gefragt = 0;
        setzeEntscheidungsersatz([&](const Ablaufentscheidung &e) -> std::optional<Entscheidungsantwort> {
            ++gefragt;
            if (gefragt == 1)
                return std::nullopt; // abgebrochen
            return Entscheidungsantwort{e.optionen.back().first, "Begründung im Test"};
        });
        std::string fehler = "x";
        QVERIFY(!legeNaechsteRundeMitEntscheidungAn(nullptr, t, 0, 6, Rundenart::Endrunde, r, "12:00", &fehler));
        QVERIFY(fehler.empty()); // Abbruch: keine Meldung
        QCOMPARE(t.runden.size(), std::size_t(1));
        QVERIFY2(legeNaechsteRundeMitEntscheidungAn(nullptr, t, 0, 6, Rundenart::Endrunde, r, "12:00", &fehler),
                 fehler.c_str());
        QCOMPARE(gefragt, 2);
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Entscheidung"));
        // Einzel (Schema 2 ohne Entscheidung mit Optionen): kein Dialog.
        Regelwerk einzel;
        QVERIFY2(ladeRegelwerk(regeldatei(false), einzel, &f), qPrintable(f));
        Turnier e = vorrundeGewertet(einzel);
        QVERIFY2(legeNaechsteRundeMitEntscheidungAn(nullptr, e, 0, 6, zielFuerSchnitt(e, 0, 6, einzel), einzel, "12:00",
                                                    &fehler),
                 fehler.c_str());
        QCOMPARE(gefragt, 2);
        setzeEntscheidungsersatz({});
    }

    // Prüfrunde 3, WC3-2: Freilose ohne Check-in fehlten in der zweiten Runde, ohne dass jemand gefragt wurde.
    void fragtVorRundeOhneFreilose()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *w = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(w);
        Turnier t;
        t.id = 1;
        t.turnierform = "WDSF Open";
        t.turnierart = "Latein";
        t.taenze = {"Samba"};
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        for (int i = 1; i <= 30; ++i) {
            Meldung m;
            m.starterId = i;
            m.startnummer = 100 + i;
            m.anwesenheit = i <= 28 ? Anwesenheit::Anwesend : Anwesenheit::Offen;
            m.gesetztFuerRunde = i <= 28 ? 0 : 2;
            t.meldungen.push_back(m);
        }
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, *w, &f), f.c_str());
        Runde &r = t.runden[0];
        const int n = r.zuQualifizieren;
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.assign(r.startnummern.size(), 1);
        std::fill_n(r.kreuzsummen.begin(), n, 5);
        QString text;
        bool antwort = false;
        const auto lege = [&] {
            return legeNaechsteRundeMitEntscheidungAn(nullptr, t, 0, n, Rundenart::Zwischenrunde, *w, "12:00", &f, [&](const QString &, const QString &x) {
                text = x;
                return antwort;
            });
        };
        QVERIFY(!lege());
        QVERIFY(f.empty()); // selbst abgebrochen: keine Meldung
        QCOMPARE(t.runden.size(), std::size_t(1));
        QVERIFY2(text.contains(QStringLiteral("(129, 130)")), qPrintable(text));
        antwort = true;
        QVERIFY2(lege(), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.runden[1].startnummern.size(), static_cast<std::size_t>(n));
        // Alle eingecheckt: keine Frage, sie steigen ein.
        t.runden.resize(1);
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        text.clear();
        QVERIFY2(lege(), f.c_str());
        QVERIFY(text.isEmpty());
        QCOMPARE(t.runden[1].startnummern.size(), static_cast<std::size_t>(n + 2));
    }

    // Echter Dialog: „Entscheiden“ erst mit Option und Begründung.
    void dialogVerlangtOptionUndBegruendung()
    {
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(regeldatei(true), r, &f), qPrintable(f));
        Turnier t = vorrundeGewertet(r);
        const Ablaufentscheidung e = offeneEntscheidung(t, 0, 6, r);
        QVERIFY(e.noetig);
        bool okAnfangs = true, okNurOption = true, okBeides = false;
        QTimer::singleShot(0, [&] {
            QDialog *d = nullptr;
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *x = qobject_cast<QDialog *>(w); x && x->isVisible())
                    d = x;
            if (!d)
                return;
            QPushButton *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            okAnfangs = ok->isEnabled();
            d->findChild<QRadioButton *>(QStringLiteral("option_endrunde"))->click();
            okNurOption = ok->isEnabled();
            d->findChild<QPlainTextEdit *>(QStringLiteral("begruendung"))->setPlainText(QStringLiteral("Klarer Abstand"));
            okBeides = ok->isEnabled();
            ok->click();
        });
        const auto a = frageEntscheidung(nullptr, e, QStringLiteral("Vorrunde"));
        QVERIFY(!okAnfangs);
        QVERIFY(!okNurOption);
        QVERIFY(okBeides);
        QVERIFY(a.has_value());
        QCOMPARE(a->option, std::string("endrunde"));
        QCOMPARE(a->begruendung, std::string("Klarer Abstand"));
    }

    // Hälfte oder Höchstzahl: nichts ist vorgewählt, Begründung und Name sind Pflicht.
    void abwaegungVerlangtAlles()
    {
        Punkteschnittabwaegung x;
        x.zuWenige = 12;
        x.zuViele = 25;
        x.mindest = 25;
        x.hoechstens = 12;
        std::vector<bool> frei;
        QStringList texte;
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d)
                return;
            QPushButton *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            for (const QRadioButton *b : d->findChildren<QRadioButton *>())
                texte << b->text();
            const auto merke = [&] { frei.push_back(ok->isEnabled()); };
            d->findChild<QLineEdit *>(QStringLiteral("person"))->clear();
            merke();
            d->findChild<QRadioButton *>(QStringLiteral("weiter_12"))->click();
            merke();
            d->findChild<QLineEdit *>(QStringLiteral("begruendung"))->setText(QStringLiteral("Zeitplan"));
            merke();
            d->findChild<QLineEdit *>(QStringLiteral("person"))->setText(QStringLiteral("C. Hair"));
            merke();
            ok->click();
        });
        const auto a = frageAbwaegung(nullptr, x, QStringLiteral("Lage"), QStringLiteral("Vorbelegt"));
        QCOMPARE(frei, (std::vector<bool>{false, false, false, true}));
        QCOMPARE(texte.size(), 2);
        QVERIFY(texte[0].contains(QStringLiteral("25")) && texte[1].contains(QStringLiteral("12"))); // die verletzte Grenze
        QVERIFY(a.has_value());
        QCOMPARE(a->paare, 12);
        QCOMPARE(a->begruendung, std::string("Zeitplan (entschieden von C. Hair)"));
    }
};

QTEST_MAIN(TstEntscheidungsdialog)
#include "tst_entscheidungsdialog.moc"
