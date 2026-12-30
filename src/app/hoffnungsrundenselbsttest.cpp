// Selbsttest-Schritt Hoffnungsrunde: ein Turnier von der Vorrunde bis zum Ergebnis im geführten Ablauf, mit Dialog,
// Zurücknehmen, Ändern und Korrektur. Kein mitgeliefertes Regelwerk sieht sie vor: Der Test ergänzt sie an einer Kopie
// des Ablaufs für Solo und Duo (JMC) und meldet sie nur für sich an. Namen ERFUNDEN.
#include "ablaufseite.h"
#include "hauptfenster.h"
#include "turnierfenster.h"
#include "kern/ablauf.h"
#include "kern/ablaufdefinition.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/verfahren.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QDir>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>

#include <functional>
#include <map>

namespace tz {

namespace {

const std::string kSumme = "selbsttest-hoffnungsrunde";

bool meldeRegelnAn()
{
    const Regelwerk *basis = findeRegelwerk(Verband::DTV, "2027");
    if (!basis)
        return false;
    Regelwerk r = *basis;
    r.herkunft = Regelherkunft::Eingebettet;
    r.pruefsumme = kSumme;
    for (Ablaufdefinition &a : r.ablaeufe.ablaeufe) {
        if (a.name != "jmc-einzel")
            continue;
        Phase h = a.phasen.front();
        h.id = "hoffnungsrunde";
        h.name = "Hoffnungsrunde";
        h.kreuzvorgabe = {};
        h.auswahl->kennung = kAufsteiger;
        std::erase_if(h.weiter, [](const Uebergang &u) { return u.wenn.ausgang == "endrundeMoeglich"; });
        a.phasen.front().hoffnungsrunde = h.id;
        a.phasen.insert(a.phasen.begin() + 1, std::move(h));
    }
    std::string f;
    if (registriereRegelwerk(std::move(r), &f))
        return true;
    qWarning("%s", f.c_str());
    return false;
}

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.titel = "Hoffnungsrunde";
    v.datumVon = v.datumBis = "2027-05-01";
    v.regelwerk.tso = "2027";
    v.regelwerk.tsoPruefsumme = kSumme;
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Duo";
    t.turnierform = "OT";
    t.turnierart = "JMC";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "A";
    t.datum = v.datumVon;
    t.taenze = {"Vortrag"};
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= 16; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = "Probe";
        s.partner.nachname = "Erste" + std::to_string(i);
        s.partnerin.vorname = "Probe";
        s.partnerin.nachname = "Zweite" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    std::string f;
    beginneTurnier(t, "2027-05-01T10:00:00");
    if (!legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &f))
        qWarning("%s", f.c_str());
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.runde = 0;
    v.turniere.push_back(t);
    return v;
}

// Kreuzsumme je Startnummer; nicht genannt = 0. In der Endrunde Plätze nach Startnummer.
void werte(Turnier &t, int ri, const std::map<int, int> &summen)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    for (std::size_t s = 0; s < r.startnummern.size(); ++s)
        for (std::size_t w = 0; w < r.wertungen[0][s].size(); ++w) {
            const auto it = summen.find(r.startnummern[s]);
            r.wertungen[0][s][w] = istPlatzierungsrunde(r) ? static_cast<int>(s) + 1 : it != summen.end() && static_cast<int>(w) < it->second ? 1 : 0;
        }
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
}

// Füllt den nächsten Dialog „Hoffnungsrunde“ und bestätigt ihn; `text` bekommt die angekündigte Folge.
void bediene(int direkt, int aufsteiger, QString *text, bool *leerGesperrt, const std::function<void(QDialog &)> &foto)
{
    QTimer::singleShot(0, qApp, [=] {
        auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d)
            return;
        auto *k = d->findChild<QComboBox *>(QStringLiteral("direkt"));
        auto *n = d->findChild<QSpinBox *>(QStringLiteral("aufsteiger"));
        auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        if (!k || !n) {
            d->reject();
            return;
        }
        if (leerGesperrt)
            *leerGesperrt = k->currentIndex() < 0 && n->value() == 0 && !ok->isEnabled();
        k->setCurrentIndex(k->findData(direkt));
        n->setValue(aufsteiger);
        *text = d->findChild<QLabel *>(QStringLiteral("folge"))->text();
        if (foto)
            foto(*d);
        if (ok->isEnabled())
            ok->click();
        else
            d->reject();
    });
}

} // namespace

void hoffnungsrundenTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    if (!meldeRegelnAn()) {
        pruefe(false, QStringLiteral("Hoffnungsrunde: Regelwerk des Tests angemeldet"));
        return;
    }
    f.setzeVeranstaltung(veranstaltung());
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    tf->resize(1280, 760);
    AblaufSeite *a = tf->ablauf();
    QString gefragt, gemeldet;
    a->setzeRueckfrage([&](const QString &, const QString &x) { gefragt = x; return true; });
    a->setzeMeldung([&](const QString &, const QString &x) { gemeldet = x; });
    a->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Zählfehler"); });
    a->setzeUhr([] { return std::string("2027-05-01T10:30:00"); });
    const auto turnier = [&]() -> Turnier & { return const_cast<Turnier &>(f.veranstaltung().turniere.front()); };
    const auto bild = [&](QWidget &w, const QString &name) {
        if (!bildPfad.isEmpty()) {
            QApplication::processEvents();
            w.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("hoffnungsrunde-%1.png").arg(name)));
        }
    };
    const auto felder = [&](std::size_t ri) { return ri < turnier().runden.size() ? turnier().runden[ri].startnummern : std::vector<int>{}; };

    std::map<int, int> vorrunde;
    for (int nr = 1; nr <= 14; ++nr)
        vorrunde[nr] = nr <= 5 ? 5 : nr <= 10 ? 3 : 1;
    werte(turnier(), 0, vorrunde);
    a->zeige(0);
    a->weiter();
    pruefe(turnier().ablauf.schritt == Ablaufschritt::Qualifikation && a->hoffnungsrundenKnopf()->isVisible() && !a->hoffnungsrundeWegKnopf()->isVisible(),
           QStringLiteral("Hoffnungsrunde: Knopf nach der Vorrunde (%1)").arg(a->hoffnungsrundenKnopf()->text()));
    bild(*tf, QStringLiteral("1-wahl"));

    QString folge;
    bool gesperrt = false;
    bediene(5, 7, &folge, &gesperrt, [&](QDialog &d) { bild(d, QStringLiteral("2-dialog")); });
    a->hoffnungsrundenKnopf()->click();
    pruefe(gesperrt && folge.contains(QStringLiteral("11")) && folge.contains(QStringLiteral("12")),
           QStringLiteral("Hoffnungsrunde: Dialog ohne Vorgabe, nennt beide Felder (%1)").arg(folge));
    pruefe(turnier().runden.size() == 2 && turnier().runden[1].direktWeiter == std::vector<int>{1, 2, 3, 4, 5} && felder(1).size() == 11
               && turnier().ablauf.runde == 1 && turnier().ablauf.schritt == Ablaufschritt::Rundenermittlung,
           QStringLiteral("Hoffnungsrunde: angelegt und geöffnet"));

    // Zurück: Schnitt gesperrt, zurücknehmen, danach mit anderen Zahlen.
    a->zurueck();
    pruefe(turnier().ablauf.schritt == Ablaufschritt::Qualifikation && !a->schnittWahl()->isEnabled() && a->hoffnungsrundeWegKnopf()->isVisible()
               && a->schnittWahl()->currentIndex() >= 0,
           QStringLiteral("Hoffnungsrunde: Wahl steht fest (%1)").arg(a->schnittWahl()->currentText()));
    bild(*tf, QStringLiteral("3-festgelegt"));
    a->hoffnungsrundeWegKnopf()->click();
    pruefe(turnier().runden.size() == 1 && a->schnittWahl()->isEnabled() && a->hoffnungsrundenKnopf()->isVisible(),
           QStringLiteral("Hoffnungsrunde: zurückgenommen, die Wahl ist wieder offen"));
    bediene(5, 5, &folge, nullptr, {});
    a->hoffnungsrundenKnopf()->click();
    a->zurueck();
    bediene(5, 7, &folge, nullptr, {});
    a->hoffnungsrundenKnopf()->click();
    pruefe(turnier().runden.size() == 2 && turnier().runden[1].zuQualifizieren == 7 && !gefragt.isEmpty(),
           QStringLiteral("Hoffnungsrunde: geändert mit Rückfrage"));

    // Korrektur der Vorrunde: 5 und 6 vertauscht. „Weiter“ fragt nach und legt neu an.
    a->zurueck();
    std::swap(vorrunde[5], vorrunde[6]);
    werte(turnier(), 0, vorrunde);
    a->zeige(0);
    bediene(5, 7, &folge, nullptr, {});
    a->weiter();
    pruefe(turnier().runden.size() == 2 && turnier().runden[1].direktWeiter == std::vector<int>{1, 2, 3, 4, 6} && turnier().ablauf.runde == 1,
           QStringLiteral("Hoffnungsrunde: nach einer Korrektur neu festgelegt (%1)").arg(gemeldet));

    // Hoffnungsrunde werten: 7 Aufsteiger, danach zwölf in der Zwischenrunde.
    turnier().ablauf.schritt = Ablaufschritt::Wertung;
    werte(turnier(), 1, {{5, 5}, {7, 5}, {8, 5}, {9, 4}, {10, 4}, {11, 4}, {16, 3}, {12, 1}});
    a->zeige(0);
    a->weiter();
    pruefe(turnier().ablauf.schritt == Ablaufschritt::Qualifikation && a->schnittWahl()->currentData().toInt() == 7
               && a->schnittWahl()->currentText().contains(QStringLiteral("12")) && !a->hoffnungsrundenKnopf()->isVisible(),
           QStringLiteral("Hoffnungsrunde: Aufsteiger vorgeschlagen (%1)").arg(a->schnittWahl()->currentText()));
    bild(*tf, QStringLiteral("4-aufsteiger"));
    a->weiter();
    pruefe(felder(2) == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 16},
           QStringLiteral("Hoffnungsrunde: direkt Qualifizierte und Aufsteiger zusammengeführt (%1)").arg(gemeldet));

    turnier().ablauf.schritt = Ablaufschritt::Wertung;
    werte(turnier(), 2, {{1, 5}, {2, 5}, {3, 5}, {4, 5}, {5, 5}, {16, 5}, {6, 1}});
    a->zeige(0);
    a->weiter();
    a->weiter();
    const bool endrunde = turnier().runden.size() == 4 && istPlatzierungsrunde(turnier().runden[3]);
    pruefe(endrunde, QStringLiteral("Hoffnungsrunde: Endrunde angelegt (%1)").arg(gemeldet));
    if (!endrunde)
        return;
    turnier().ablauf.schritt = Ablaufschritt::Wertung;
    werte(turnier(), 3, {});
    a->zeige(0);
    a->weiter();
    const Gesamtergebnis g = gesamtergebnisImTurnier(turnier(), regelnDesTurniers(f.veranstaltung(), turnier()));
    const auto platz = [&](int nr) {
        for (const Ergebniszeile &z : g.zeilen)
            if (z.startnummer == nr)
                return z.platz;
        return Platzbereich{};
    };
    pruefe(g.zeilen.size() == 16 && platz(1) == Platzbereich{1, 1} && platz(12) == Platzbereich{13, 13} && platz(15) == Platzbereich{14, 16},
           QStringLiteral("Hoffnungsrunde: Ausgeschiedene hinter allen Weitergekommenen"));
    tf->close();
}

} // namespace tz
