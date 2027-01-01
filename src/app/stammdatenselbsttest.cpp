// Selbsttest-Schritte „Neue Person“ und „Turnierleitung kopieren“ (TANZTURNIER_SELBSTTEST_TEIL=stammdaten).
// Anlass: Rückmeldungen aus der Praxis vom 2027-01-01. Namen ERFUNDEN.
#include "seiten.h"
#include "stammseiten.h"
#include "esvlizenzen.h"
#include "esv/esvbestand.h"
#include "kern/personalplan.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollBar>

#include <functional>

namespace tz {

namespace {

Turnier turnier(int id, const std::string &zulassung = {})
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.zulassung = zulassung;
    t.datum = "2027-03-06";
    return t;
}

// Das offene Eingabefeld, sofern es ganz im sichtbaren Teil der Tabelle über der Zelle steht. Ändert eine Eingabe die
// Spaltenbreiten, rückt das Feld erst mit dem nächsten Aufbau der Tabelle nach: kurz darauf warten.
QLineEdit *eingabe(const QTableWidget *t, int zeile, int spalte)
{
    QElapsedTimer zeit;
    zeit.start();
    do {
        for (QLineEdit *e : t->viewport()->findChildren<QLineEdit *>())
            if (e->isVisible() && t->viewport()->rect().contains(e->geometry()) && t->visualItemRect(t->item(zeile, spalte)).contains(e->geometry().center()))
                return e;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    } while (zeit.elapsed() < 1000);
    return nullptr;
}

void tab(QLineEdit *e)
{
    QKeyEvent taste(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
    QCoreApplication::sendEvent(e, &taste);
    QCoreApplication::processEvents();
}

// Bildschirmfotos zum Ansehen: TANZTURNIER_STAMMDATEN_FOTOS=<Ordner>.
void foto(QWidget &w, const QString &name)
{
    if (const QString ordner = qEnvironmentVariable("TANZTURNIER_STAMMDATEN_FOTOS"); !ordner.isEmpty())
        w.grab().save(ordner + QLatin1Char('/') + name + QStringLiteral(".png"));
}

template <typename S>
void neuePerson(const char *knopf, int wdsfSpalte, const QString &seitenname, const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v;
    v.datumVon = v.datumBis = "2027-03-06";
    Kontext k;
    k.v = &v;
    k.geaendert = [] {};
    S seite(k);
    seite.resize(700, 320); // schmal: Die Spalte der ID liegt zunächst außerhalb
    seite.show();
    seite.zeige(-1);
    QTableWidget *t = seite.tabelle();
    const auto neu = [&] {
        t->horizontalScrollBar()->setValue(0);
        for (QPushButton *b : seite.template findChildren<QPushButton *>())
            if (b->text() == QCoreApplication::translate(S::staticMetaObject.className(), knopf))
                b->click();
        QCoreApplication::processEvents();
        return t->rowCount() - 1;
    };
    int z = neu();
    QLineEdit *e = eingabe(t, z, 5);
    pruefe(z == 0 && e, QStringLiteral("%1: Eine neue Person beginnt sichtbar bei der DTV-ID").arg(seitenname));
    foto(seite, seitenname);
    if (e)
        tab(e);
    e = eingabe(t, z, 1);
    pruefe(e, QStringLiteral("%1: Ohne DTV-ID führt Tab zum Namen").arg(seitenname));
    if (e) {
        e->setText(QStringLiteral("Anna Ahorn"));
        tab(e);
    }
    pruefe(t->item(z, 1)->text() == QStringLiteral("Anna Ahorn") && eingabe(t, z, 2), QStringLiteral("%1: Vom Namen geht Tab wie bisher zum Verein").arg(seitenname));

    // Mit Namen bleibt Tab bei der ID, was es war: zur nächsten Spalte, nicht zurück zum Namen.
    t->setCurrentCell(z, 5);
    t->editItem(t->item(z, 5));
    QCoreApplication::processEvents();
    if ((e = eingabe(t, z, 5)))
        tab(e);
    pruefe(e && t->currentColumn() == 6, QStringLiteral("%1: Mit Namen führt Tab von der DTV-ID weiter").arg(seitenname));

    // Bei mehr Zeilen, als hineinpassen, rollt die Liste bis zur neuen.
    for (int i = 0; i < 20; ++i)
        z = neu();
    pruefe(z == 20 && eingabe(t, z, 5), QStringLiteral("%1: In einer langen Liste rollt die neue Zeile ins Bild").arg(seitenname));

    v.turniere = {turnier(1, "WDSF")};
    z = neu();
    e = eingabe(t, z, wdsfSpalte);
    pruefe(e, QStringLiteral("%1: Nur WDSF-Turniere, Beginn bei der WDSF-ID").arg(seitenname));
    if (e)
        tab(e);
    pruefe(eingabe(t, z, 1), QStringLiteral("%1: Ohne WDSF-ID führt Tab zum Namen").arg(seitenname));
    v.turniere.push_back(turnier(2));
    z = neu();
    pruefe(eingabe(t, z, 5), QStringLiteral("%1: WDSF- und DTV-Turniere, Beginn bei der DTV-ID").arg(seitenname));
    v.turniere = {turnier(1)};
    v.turniere[0].verband = "TAF";
    z = neu();
    pruefe(eingabe(t, z, 1), QStringLiteral("%1: Nur TAF-Turniere, Beginn beim Namen").arg(seitenname));
}

void leitungKopieren(const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v;
    v.datumVon = v.datumBis = "2027-03-06";
    for (int i = 1; i <= 3; ++i) {
        Funktionaer f;
        f.id = i;
        f.name = "Leitung " + std::to_string(i);
        v.funktionaere.push_back(f);
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
    }
    v.turniere = {turnier(1), turnier(2), turnier(3), turnier(4, "WDSF")};
    v.turniere[0].rollen = {1, {2}, {3}, 0, {}};
    v.turniere[0].wertungsrichterIds = {1, 2, 3};
    v.turniere[2].runden.emplace_back();
    v.turniere[2].ablauf.schritt = Ablaufschritt::Wertung;
    int geaendert = 0;
    Kontext k;
    k.v = &v;
    k.geaendert = [&] { ++geaendert; };
    TurnierSeite seite(k);
    seite.zeige(0);

    seite.zeigeTurnierleitung();
    seite.resize(900, 600);
    seite.show();
    QCoreApplication::processEvents();
    foto(seite, QStringLiteral("Reiter Turnierleitung"));
    auto d = seite.kopierdialog(true);
    d->show();
    auto *liste = d->findChild<QListWidget *>();
    QPushButton *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QList<QCheckBox *> haken = d->findChildren<QCheckBox *>();
    pruefe(haken.size() == 3 && haken[0]->text().contains(QStringLiteral("Leitung 1")) && haken[1]->text().contains(QStringLiteral("Leitung 2")),
           QStringLiteral("Turnierleitung kopieren: nur die besetzten Aufgaben zur Wahl, mit Namen"));
    pruefe(liste->count() == 3 && !(liste->item(1)->flags() & Qt::ItemIsEnabled) && !ok->isEnabled(),
           QStringLiteral("Turnierleitung kopieren: begonnenes Turnier nicht wählbar, ohne Ziel kein „Kopieren“"));
    foto(*d, QStringLiteral("Turnierleitung kopieren"));
    if (haken.size() == 3)
        haken[2]->setChecked(false); // Protokoll bleibt hier
    liste->item(0)->setCheckState(Qt::Checked);
    liste->item(2)->setCheckState(Qt::Checked);
    const bool bereit = ok->isEnabled();
    ok->click();
    const Rollen &zwei = v.turniere[1].rollen;
    pruefe(bereit && geaendert == 1 && zwei.turnierleiterId == 1 && zwei.beisitzerIds == std::vector<int>{2} && zwei.protokollIds.empty()
               && v.turniere[1].wertungsrichterIds.empty(),
           QStringLiteral("Turnierleitung kopieren: gewählte Aufgaben übernommen, Protokoll und Wertungsrichter nicht"));
    pruefe(v.turniere[3].rollen.turnierleiterId == 0 && v.turniere[3].rollen.beisitzerIds.empty(),
           QStringLiteral("Turnierleitung kopieren: kein Turnierleiter und Beisitzer bei der WDSF"));

    // R4-DTV-Z-02: Beim Kopieren fehlte die Warnung zur Turnierleiterlizenz, die bei der Auswahl von Hand kommt.
    {
        const QString echt = esvBestandDatei();
        setzeEsvBestandDatei(QStringLiteral("/gibt/es/nicht/bestand.tze")); // nie der Bestand dieses Rechners
        QStringList warnungen;
        leitungslizenzErsatz() = [&warnungen](const QString &x) { warnungen << x; };
        const Veranstaltung stand = v;
        for (Funktionaer &f : v.funktionaere) {
            f.verbandsId = "DE10000000" + std::to_string(f.id);
            f.esvLizenzen = {{f.id == 1 ? "TL" : "WR-A-Std"}, "2027-03-01", 2027, false}; // nur Leitung 1 darf leiten
        }
        for (Turnier &t : v.turniere)
            t.datum = "2027-03-06";
        for (const bool leitung : {true, false}) {
            v.turniere[1].rollen = {};
            v.turniere[3].rollen = {};
            warnungen.clear();
            d = seite.kopierdialog(leitung);
            d->show();
            d->findChild<QListWidget *>()->item(0)->setCheckState(Qt::Checked);
            d->findChild<QListWidget *>()->item(2)->setCheckState(Qt::Checked); // WDSF: keine Lizenz des DTV nötig
            if (!leitung)
                d->findChildren<QCheckBox *>().first()->setChecked(true);
            d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            const QString w = warnungen.join(u'\n');
            pruefe(warnungen.size() == 1 && w.count(u'\n') == 0 && w.contains(QStringLiteral("Leitung 2")) && w.contains(QStringLiteral("Beisitzer"))
                       && v.turniere[1].rollen.beisitzerIds == std::vector<int>{2},
                   QStringLiteral("Turnierleitung kopieren (%1): fehlende Lizenz gewarnt, trotzdem kopiert (%2)").arg(leitung ? QStringLiteral("eigener Dialog") : QStringLiteral("mit der Zuteilung"), w));
        }
        leitungslizenzErsatz() = {};
        setzeEsvBestandDatei(echt);
        v = stand;
    }

    // R4-BC-1: Übernimmt jemand aus dem Wertungsgericht während des Turniers die Leitung, nennen Frage und Bericht beides.
    {
        Veranstaltung w = v;
        w.wertungsrichter[1].name = w.funktionaere[1].name;
        Turnier &t = w.turniere[2];
        t.wertungsrichterIds = {1, 2, 3};
        t.rollen.turnierleiterId = 1;
        Rollen neu = t.rollen;
        neu.turnierleiterId = 2;
        QString frage;
        const bool ok2 = leitungswechselBestaetigt(nullptr, w, t, neu, "2027-03-06T12:00:00", [&frage](const QString &, const QString &f) {
            frage = f;
            return QStringLiteral("Erkrankt");
        });
        pruefe(ok2 && frage.contains(QStringLiteral("leitet es zugleich")) && !t.ablauf.vermerke.empty()
                   && t.ablauf.vermerke.back().text.find("leitet es zugleich") != std::string::npos,
               QStringLiteral("Wechsel in der Turnierleitung: wertet und leitet zugleich steht in Frage und Bericht"));
    }

    v.turniere[1].rollen = {};
    for (const bool mit : {false, true}) {
        d = seite.kopierdialog(false);
        d->show();
        haken = d->findChildren<QCheckBox *>();
        d->findChild<QListWidget *>()->item(0)->setCheckState(Qt::Checked);
        const bool einer = haken.size() == 1 && !haken[0]->isChecked();
        if (einer)
            haken[0]->setChecked(mit);
        foto(*d, QStringLiteral("Zuteilung kopieren"));
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        pruefe(einer && v.turniere[1].wertungsrichterIds == std::vector<int>{1, 2, 3} && v.turniere[1].rollen.turnierleiterId == (mit ? 1 : 0)
                   && v.turniere[1].rollen.protokollIds.size() == (mit ? 1u : 0u),
               mit ? QStringLiteral("Zuteilung kopieren: auf Wunsch geht die Turnierleitung mit") : QStringLiteral("Zuteilung kopieren: ohne Haken bleibt die Turnierleitung"));
    }
}

} // namespace

void stammdatenTest(const std::function<void(bool, const QString &)> &pruefe)
{
    neuePerson<WertungsrichterSeite>("Wertungsrichter hinzufügen", 8, QStringLiteral("Wertungsrichter"), pruefe);
    neuePerson<OffizielleSeite>("Person hinzufügen", 7, QStringLiteral("Turnierleitung"), pruefe);
    leitungKopieren(pruefe);
}

} // namespace tz
