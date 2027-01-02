// Selbsttest-Schritt TAF: ein Turnier an der Turnierseite auf den TAF umstellen, im geführten Ablauf bis zum Ergebnis
// bringen und prüfen, dass nirgends eine Meldung an ESV oder WDSF angeboten wird. Namen ERFUNDEN.
#include "ablaufseite.h"
#include "exportdialoge.h"
#include "hauptfenster.h"
#include "seiten.h"
#include "turnierfenster.h"
#include "videoausgabe.h"
#include "ajsdialog.h"
#include "kern/ablauf.h"
#include "kern/formation.h"
#include "kern/partnerlosung.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFileInfo>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>

#include <functional>
#include <set>

namespace tz {

namespace {

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.titel = "Probe";
    v.datumVon = v.datumBis = "2027-05-01";
    Funktionaer f;
    f.id = 1;
    f.name = "Sina Leitung";
    v.funktionaere.push_back(f);
    Turnier t = vorlageTurnier(v, findeRegelwerk(Verband::DTV, "2027"));
    t.datum = v.datumVon;
    t.turnierNummer = "4711";
    t.rollen.turnierleiterId = 1;
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= 5; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = s.partnerin.vorname = "Probe";
        s.partner.nachname = "Erste" + std::to_string(i);
        s.partnerin.nachname = "Zweite" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

// Alles, was in `w` gerade zu lesen ist.
QString sichtbarerText(QWidget &w)
{
    QStringList l;
    for (const QLabel *x : w.findChildren<QLabel *>())
        if (x->isVisibleTo(&w))
            l << x->text();
    for (const QAbstractButton *x : w.findChildren<QAbstractButton *>())
        if (x->isVisibleTo(&w))
            l << x->text() + u' ' + x->toolTip();
    return l.join(u'\n');
}

// Ein Turnier der Disziplin `art` mit laufenden Nummern, bereit für die erste Runde.
void fuegeAn(Veranstaltung &v, const std::string &art, int starter, int wr)
{
    const Wettbewerbsart *w = findeRegelwerk(Verband::TAF, "2027")->wettbewerbsart(art);
    Turnier t;
    t.id = static_cast<int>(v.turniere.size()) + 1;
    t.verband = "TAF";
    t.wettbewerbsart = art;
    t.turnierart = w->turnierarten.front().name;
    t.turnierform = "DC";
    t.startgruppe = w->startgruppen.back();
    t.startklasse = w->startklassen.empty() ? "" : w->startklassen.back();
    t.taenze = w->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
    t.datum = v.datumVon;
    t.rollen.turnierleiterId = 1;
    for (int i = 1; i <= wr; ++i)
        t.wertungsrichterIds.push_back(i);
    const int ab = static_cast<int>(v.starter.size());
    for (int i = 1; i <= starter; ++i) {
        Starter s;
        s.id = ab + i;
        s.partner.vorname = s.partnerin.vorname = "Probe";
        s.partner.nachname = "Erste" + std::to_string(s.id);
        s.partnerin.nachname = "Zweite" + std::to_string(s.id);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
}

Veranstaltung mitDisziplinen()
{
    Veranstaltung v;
    v.titel = "Probe";
    v.datumVon = v.datumBis = "2027-05-01";
    v.regelwerk.taf = "2027";
    Funktionaer f;
    f.id = 1;
    f.name = "Sina Leitung";
    v.funktionaere.push_back(f);
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
    }
    fuegeAn(v, "Discofox", 10, 5);
    fuegeAn(v, "Breaking Solo Boy", 8, 5);
    fuegeAn(v, "Discofox Jack & Jill Leader", 6, 5);
    fuegeAn(v, "Discofox Jack & Jill Follower", 5, 5);
    fuegeAn(v, "Discofox Sichtung", 7, 5);
    return v;
}

// Bedient den nächsten modalen Dialog; `bediene` füllt ihn und schließt ihn.
void imDialog(std::function<void(QDialog &)> bediene)
{
    QTimer::singleShot(0, qApp, [bediene = std::move(bediene)] {
        if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
            bediene(*d);
    });
}

void disziplinenTest(Hauptfenster &f, const std::function<void(QWidget &, const QString &)> &bild, const std::function<void(bool, const QString &)> &pruefe)
{
    f.setzeVeranstaltung(mitDisziplinen());
    const auto turnier = [&](int i) -> Turnier & { return const_cast<Turnier &>(f.veranstaltung().turniere[static_cast<std::size_t>(i)]); };
    QString gefragt, gemeldet;
    const auto oeffne = [&](int i) {
        TurnierFenster *tf = f.oeffneTurnierfenster(i);
        tf->resize(1280, 760);
        AblaufSeite *a = tf->ablauf();
        a->setzeRueckfrage([&](const QString &, const QString &x) { gefragt = x; return true; });
        a->setzeMeldung([&](const QString &, const QString &x) { gemeldet += x + u'\n'; });
        a->setzeUhr([] { return std::string("2027-05-01T10:30:00"); });
        a->zeige(i);
        return tf;
    };
    const auto schritt = [&](AblaufSeite *a, int i) { // auslosen, wo es nötig ist, dann weiter
        const Turnier &t = turnier(i);
        if (t.ablauf.schritt == Ablaufschritt::Rundenermittlung && t.runden[static_cast<std::size_t>(t.ablauf.runde)].auslosung.gruppen.empty())
            a->lose(2);
        a->weiter();
    };
    const auto bis = [&](AblaufSeite *a, int i, Ablaufschritt s) {
        for (int n = 0; n < 6 && turnier(i).ablauf.schritt != s; ++n)
            schritt(a, i);
        QApplication::processEvents();
        if (turnier(i).ablauf.schritt != s)
            gemeldet += QStringLiteral("Schritt %1: ").arg(static_cast<int>(turnier(i).ablauf.schritt)) + QString::fromStdString(weiterGesperrt(f.veranstaltung(), turnier(i), {}));
        return turnier(i).ablauf.schritt == s;
    };

    // Discofox: Verwarnung in der Vorrunde, danach Kleines und Großes Finale (K.8: 10 Paare, 5 + 1 im Großen).
    {
        TurnierFenster *tf = oeffne(0);
        AblaufSeite *a = tf->ablauf();
        pruefe(bis(a, 0, Ablaufschritt::Wertung), QStringLiteral("TAF Finale: Vorrunde offen (%1)").arg(gemeldet));
        auto *warnen = a->findChild<QAction *>(QStringLiteral("verwarnung"));
        for (int mal = 0; mal < 2; ++mal) {
            imDialog([&](QDialog &d) {
                d.findChild<QComboBox *>()->setCurrentIndex(2);
                d.findChild<QLineEdit *>()->setText(QStringLiteral("Hebefigur"));
                bild(d, QStringLiteral("5-verwarnung-%1").arg(mal + 1));
                if (mal == 0)
                    d.accept();
                else {
                    gefragt = sichtbarerText(d);
                    d.reject();
                }
            });
            warnen->trigger();
        }
        const Runde &r0 = turnier(0).runden.front();
        pruefe(warnen->isVisible() && r0.verwarnungen.size() == 1 && r0.verwarnungen[0].startnummer == 3 && gefragt.contains(QStringLiteral("Disqualifikation")),
               QStringLiteral("TAF: Verwarnung vermerkt, beim zweiten Mal Hinweis auf die Disqualifikation (%1)").arg(gefragt));
        Runde &r = turnier(0).runden.front();
        for (auto &tanz : r.wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (std::size_t w = 0; w < tanz[s].size(); ++w)
                    tanz[s][w] = static_cast<int>(w) < (s < 5 ? 5 : s < 7 ? 3 : 1);
        r.erfassteZettel = turnier(0).wertungsrichterIds;
        r.zettelstandBekannt = true;
        a->zeige(0);
        a->weiter();
        pruefe(turnier(0).ablauf.schritt == Ablaufschritt::Qualifikation && a->finaleKnopf()->isVisible(), QStringLiteral("TAF Finale: Knopf nach der Vorrunde (%1)").arg(gemeldet));
        pruefe(a->redanceKnopf()->isVisible(), QStringLiteral("TAF Redance: Knopf bei Kreuzgleichstand"));
        bild(*tf, QStringLiteral("6-qualifikation"));
        imDialog([&](QDialog &d) {
            auto *wahl = d.findChild<QComboBox *>(QStringLiteral("grossesFinale"));
            gefragt = wahl ? wahl->currentText() : QString();
            bild(d, QStringLiteral("7-finaldialog"));
            d.accept();
        });
        a->finaleKnopf()->click();
        pruefe(turnier(0).runden.size() == 3 && turnier(0).runden[1].startnummern.size() == 5 && gefragt.startsWith(QStringLiteral("5 + 1")),
               QStringLiteral("TAF Finale: beide Finals angelegt (%1; %2)").arg(gefragt, gemeldet));
        for (int n = 0; n < 12 && turnier(0).ablauf.schritt != Ablaufschritt::Turnierende; ++n) {
            if (turnier(0).ablauf.schritt == Ablaufschritt::Wertung) {
                fuelleRundeZufaellig(turnier(0), turnier(0).ablauf.runde, 11);
                a->zeige(0);
            }
            schritt(a, 0);
        }
        pruefe(turnier(0).ablauf.schritt == Ablaufschritt::Turnierende && turnier(0).runden[2].startnummern.size() == 6,
               QStringLiteral("TAF Finale: Sieger des Kleinen im Großen, bis zum Turnierende (%1)").arg(gemeldet));
        bild(*tf, QStringLiteral("8-finale-ende"));
        Videowahl vw;
        vw.turnier = 0;
        vw.runde = 1;
        vw.bild = Videobild::Wertung;
        const Videoszene klein = baueVideoszene(f.veranstaltung(), vw);
        pruefe((klein.titel + klein.untertitel + klein.oberzeile).contains(QStringLiteral("7 bis 10")),
               QStringLiteral("TAF Video: Kleines Finale um die Plätze 7 bis 10 (%1 | %2 | %3)").arg(klein.titel, klein.untertitel, klein.hinweis));
        tf->close();
    }

    // Battle: Punkte und Buchstaben, Setzliste, K.-o. bis Platz 3 und 1.
    gemeldet.clear();
    {
        TurnierFenster *tf = oeffne(1);
        AblaufSeite *a = tf->ablauf();
        int wertungen = 0;
        QStringList finals;
        for (int n = 0; n < 30 && turnier(1).ablauf.schritt != Ablaufschritt::Turnierende; ++n) {
            if (turnier(1).ablauf.schritt == Ablaufschritt::Wertung) {
                ++wertungen;
                bild(*tf, QStringLiteral("9-battle-%1").arg(wertungen));
                const int ri = turnier(1).ablauf.runde;
                if (turnier(1).runden[static_cast<std::size_t>(ri)].begegnungen) {
                    Videowahl vw;
                    vw.turnier = 1;
                    vw.runde = ri;
                    vw.bild = Videobild::Einteilung;
                    const Videoszene b = baueVideoszene(f.veranstaltung(), vw);
                    const std::vector<int> paarung = turnier(1).runden[static_cast<std::size_t>(ri)].auslosung.gruppen.front().front();
                    bool namen = b.zeilen.size() == 2 && paarung.size() == 2;
                    for (const Videozeile &z : b.zeilen)
                        namen = namen && !z.mitte.isEmpty() && !b.untertitel.contains(z.mitte);
                    pruefe(sichtbarerText(*a).contains(QStringLiteral("Battle 1: ")) && b.titel.contains(QStringLiteral("Battle 1 ")) && namen
                               && !b.untertitel.contains(QStringLiteral("Freilos")),
                           QStringLiteral("TAF Battle: wer gegen wen, am Pult und auf Sendung, Namen nur in den Zeilen (%1 | %2)").arg(b.titel, b.untertitel));
                    // Gegner gesperrt oder ausgefallen: kein Freilos. Von der Setzliste ohne Gegner: Freilos.
                    Veranstaltung w = f.veranstaltung();
                    for (Starter &s : w.starter)
                        s.gesperrt = &s == starterMitNummer(w, w.turniere[1], paarung.front());
                    const Videoszene sperre = baueVideoszene(w, vw);
                    w = f.veranstaltung();
                    w.turniere[1].runden[static_cast<std::size_t>(ri)].ausfaelle.push_back({.startnummer = paarung.front()});
                    const Videoszene ausfall = baueVideoszene(w, vw);
                    w = f.veranstaltung();
                    std::erase(w.turniere[1].runden[static_cast<std::size_t>(ri)].startnummern, paarung.front());
                    setzeBegegnungen(w.turniere[1], ri, 1, "2027-03-06T10:00:00");
                    QStringList allein;
                    const auto &neu = w.turniere[1].runden[static_cast<std::size_t>(ri)].auslosung.gruppen.front();
                    for (vw.gruppe = 0; vw.gruppe < static_cast<int>(neu.size()); ++vw.gruppe)
                        if (const Videoszene x = baueVideoszene(w, vw); neu[static_cast<std::size_t>(vw.gruppe)].size() == 1)
                            allein << x.untertitel;
                    pruefe(sperre.zeilen.size() == 1 && !sperre.untertitel.contains(QStringLiteral("Freilos")) && ausfall.zeilen.size() == 1
                               && !ausfall.untertitel.contains(QStringLiteral("Freilos")) && allein.size() == 1
                               && allein.front().startsWith(QStringLiteral("Freilos")),
                           QStringLiteral("TAF Battle: Freilos nur nach der Setzliste, nicht bei Sperre oder Ausfall (%1 | %2 | %3)")
                               .arg(sperre.untertitel, ausfall.untertitel, allein.join(QLatin1Char('/'))));
                } else if (ri > 0) { // um Platz 3 und Platz 1: ohne Auslosung, die beiden Antretenden sind die Paarung
                    const std::vector<int> &nr = turnier(1).runden[static_cast<std::size_t>(ri)].startnummern;
                    const QString gegen = nr.size() != 2 ? QStringLiteral("?")
                        : QStringLiteral("%1 gegen %2").arg(videoStarterName(f.veranstaltung(), turnier(1), nr[0]), videoStarterName(f.veranstaltung(), turnier(1), nr[1]));
                    Videowahl vw;
                    vw.turnier = 1;
                    vw.runde = ri;
                    vw.bild = Videobild::Einteilung;
                    const Videoszene b = baueVideoszene(f.veranstaltung(), vw);
                    vw.bild = Videobild::Tanz;
                    const Videoszene tanz = baueVideoszene(f.veranstaltung(), vw);
                    finals << b.titel.section(QStringLiteral(" · "), -1);
                    pruefe(b.zeilen.size() == 2 && !b.untertitel.contains(QStringLiteral(" gegen ")) && tanz.untertitel.contains(gegen) && tanz.untertitelKurz.contains(gegen),
                           QStringLiteral("TAF Battle um Platz 3 und 1: wer gegen wen auf Sendung (%1 | %2 | %3 | %4)").arg(b.titel, b.untertitel, b.hinweis, tanz.untertitel));
                    // Gesperrt: weder der Name noch eine Paarung mit Lücke.
                    Veranstaltung w = f.veranstaltung();
                    for (Starter &s : w.starter)
                        if (const Starter *x = starterMitNummer(w, w.turniere[1], nr.front()); x == &s)
                            s.gesperrt = true;
                    vw.bild = Videobild::Einteilung;
                    const Videoszene einer = baueVideoszene(w, vw);
                    vw.bild = Videobild::Tanz;
                    pruefe(einer.form == Videoform::Leer && !baueVideoszene(w, vw).untertitel.contains(QStringLiteral(" gegen ")),
                           QStringLiteral("TAF Battle um Platz 3 und 1: ohne den Gesperrten keine Paarung (%1)").arg(einer.untertitel));
                }
                for (unsigned saat = 5; saat < 200; ++saat) { // ohne Gleichstand in der Setzliste
                    fuelleRundeZufaellig(turnier(1), ri, saat);
                    if (ri > 0 || !redanceAmSchnitt(turnier(1), 0, 4, regelnDesTurniers(f.veranstaltung(), turnier(1))).moeglich)
                        break;
                }
                a->zeige(1);
            }
            if (turnier(1).ablauf.schritt == Ablaufschritt::Wertung && turnier(1).ablauf.runde == 0)
                imDialog([&](QDialog &d) { // Setzliste: die besten vier
                    auto *ajs = qobject_cast<AjsRundenDialog *>(&d);
                    bild(d, QStringLiteral("9-setzliste"));
                    if (ajs && ajs->legeFolgerundeAn(4, 1))
                        d.accept();
                    else
                        d.reject();
                });
            schritt(a, 1);
            QApplication::processEvents();
        }
        pruefe(finals == QStringList{QStringLiteral("Battle um Platz 3"), QStringLiteral("Battle um Platz 1")},
               QStringLiteral("TAF Battle: Überschrift nennt den Platz (%1)").arg(finals.join(QStringLiteral(", "))));
        const Turnier &t = turnier(1);
        pruefe(t.ablauf.schritt == Ablaufschritt::Turnierende && t.runden.size() == 4 && t.runden[1].begegnungen && t.runden[1].auslosung.gruppen.front().size() == 2,
               QStringLiteral("TAF Battle: Vorrunde, Halbfinale, Platz 3 und Platz 1 (%1 Runden, Schritt %2; %3)")
                   .arg(t.runden.size()).arg(static_cast<int>(t.ablauf.schritt)).arg(gemeldet));
        bild(*tf, QStringLiteral("10-battle-ende"));
        tf->close();
    }

    // Jack & Jill: erst beide Turniere anlegen, dann gemeinsam losen.
    gemeldet.clear();
    {
        TurnierFenster *l = oeffne(2);
        pruefe(bis(l->ablauf(), 2, Ablaufschritt::Rundenermittlung), QStringLiteral("TAF Jack & Jill: Leader angelegt (%1)").arg(gemeldet));
        pruefe(!l->ablauf()->losePartnerDerRunde() && gemeldet.contains(QStringLiteral("Partner")),
               QStringLiteral("TAF Jack & Jill: ohne die Follower keine Losung (%1)").arg(gemeldet));
        TurnierFenster *p = oeffne(3);
        bis(p->ablauf(), 3, Ablaufschritt::Rundenermittlung);
        l->ablauf()->zeige(2);
        auto *knopf = l->ablauf()->findChild<QPushButton *>(QStringLiteral("partnerLosen"));
        pruefe(knopf && knopf->isVisibleTo(l->ablauf()), QStringLiteral("TAF Jack & Jill: Knopf „Partner losen“"));
        // Die Losung steht in beiden Turnieren: nicht am Arbeitsplatz und nicht, solange ein anderer Rechner das zweite führt.
        for (const bool arbeitsplatz : {true, false}) {
            Kontext k;
            k.v = &f.bearbeitbareVeranstaltung();
            k.arbeitsplatz = [arbeitsplatz] { return arbeitsplatz; };
            k.turnierBearbeitetVon = [&](int id) { return !arbeitsplatz && id == turnier(3).id ? QStringLiteral("Saal B") : QString(); };
            AblaufSeite a(k, nullptr);
            QString grund;
            a.setzeMeldung([&](const QString &, const QString &x) { grund = x; });
            a.zeige(2);
            const bool gelost = a.losePartnerDerRunde();
            pruefe(!gelost && grund.contains(arbeitsplatz ? QStringLiteral("nur am Hauptrechner") : QStringLiteral("Saal B"))
                       && turnier(2).runden[0].partner.empty() && turnier(3).runden[0].partner.empty(),
                   QStringLiteral("TAF Jack & Jill: keine halbe Losung im Netz (%1)").arg(grund));
        }
        const Hindernis ohne = weiterHindernis(f.veranstaltung(), turnier(2), {});
        pruefe(ohne.art == Hindernisart::Wartet && ohne.text.find("Partner") != std::string::npos,
               QStringLiteral("TAF Jack & Jill: ohne Losung kein „Weiter“ (%1)").arg(QString::fromStdString(ohne.text)));
        knopf->click();
        pruefe(!turnier(2).runden[0].partner.empty() && !turnier(3).runden[0].partner.empty(), QStringLiteral("TAF Jack & Jill: Partner in beiden Turnieren (%1)").arg(gemeldet));
        pruefe(weiterHindernis(f.veranstaltung(), turnier(2), {}).art == Hindernisart::Keins && sichtbarerText(*l->ablauf()).contains(QStringLiteral(" + ")),
               QStringLiteral("TAF Jack & Jill: Paarungen stehen am Bildschirm, „Weiter“ ist frei"));
        {
            Videowahl vw;
            vw.turnier = 2;
            vw.runde = 0;
            vw.bild = Videobild::Einteilung;
            const Videoszene liste = baueVideoszene(f.veranstaltung(), vw);
            bool mit = !liste.zeilen.isEmpty();
            for (const Videozeile &z : liste.zeilen)
                mit = mit && z.rechts.startsWith(QStringLiteral("mit Nr. "));
            pruefe(mit, QStringLiteral("TAF Video: Jack & Jill mit Partner (%1 | %2)").arg(liste.titel, liste.hinweis));
            // Dieselben Felder in einer Vorrunde: Dort hat jeder je Tanz einen Partner, die Bauchbinde nennt ihn.
            Veranstaltung w = f.veranstaltung();
            for (std::size_t i : {2u, 3u}) {
                Runde &r = w.turniere[i].runden.front();
                r.art = Rundenart::Vorrunde;
                r.phasentyp = Phasentyp::Auswahl;
            }
            const std::string grund = losePartner(w, 2, 0, 3, 7, "2027-05-01T10:30:00", regelnDesTurniers(w, w.turniere[2]));
            vw.bild = Videobild::Paar;
            for (int ti : {2, 3}) {
                vw.turnier = ti;
                vw.startnummer = w.turniere[static_cast<std::size_t>(ti)].runden[0].startnummern.front();
                const Videoszene paar = baueVideoszene(w, vw);
                pruefe(grund.empty() && paar.untertitel.startsWith(QStringLiteral("mit Nr. ")),
                       QStringLiteral("TAF Video: Jack & Jill, Bauchbinde der Vorrunde mit Partner (%1; %2)").arg(paar.untertitel, QString::fromStdString(grund)));
            }
        }
        { // Finale, 6 gegen 5: sechs Durchgänge mit je fünf Paaren, aus beiden Turnieren gesehen
            const Veranstaltung &w = f.veranstaltung();
            for (int ti : {2, 3}) {
                Videowahl vw;
                vw.turnier = ti;
                vw.runde = 0;
                vw.bild = Videobild::Einteilung;
                QString lage;
                std::set<QString> paarungen;
                bool einzeln = true;
                for (vw.gruppe = 0; vw.gruppe < 6; ++vw.gruppe) {
                    const Videoszene d = baueVideoszene(w, vw);
                    std::set<QString> nummern;
                    for (const Videozeile &z : d.zeilen) {
                        nummern.insert(z.links);
                        paarungen.insert(z.links + z.rechts);
                    }
                    einzeln = einzeln && d.seiten == 1 && nummern.size() == 5 && d.zeilen.size() == 5
                        && d.titel.endsWith(QStringLiteral("Durchgang %1 von 6").arg(vw.gruppe + 1));
                    if (!einzeln)
                        lage += QStringLiteral("%1, %2 Zeilen, %3 Seiten; ").arg(d.titel).arg(d.zeilen.size()).arg(d.seiten);
                }
                pruefe(einzeln && paarungen.size() == 30 && baueVideoszene(w, vw).form == Videoform::Leer,
                       QStringLiteral("TAF Video: Jack-&-Jill-Finale je Durchgang, jeder mit jedem (Turnier %1: %2 Paarungen; %3)").arg(ti).arg(paarungen.size()).arg(lage));
                vw.gruppe = 0;
                vw.bild = Videobild::Paar;
                vw.startnummer = w.turniere[static_cast<std::size_t>(ti)].runden[0].startnummern.front();
                const Videoszene paar = baueVideoszene(w, vw);
                pruefe(paar.form == Videoform::Bauchbinde && !paar.titel.isEmpty() && !paar.untertitel.contains(QStringLiteral("mit Nr. ")) && paar.untertitelKurz.isEmpty(),
                       QStringLiteral("TAF Video: Bauchbinde im Jack-&-Jill-Finale ohne Partner (%1)").arg(paar.untertitel));
            }
            // Am Steuerfenster und an der Fernsteuerung lassen sich die Durchgänge wählen.
            VideoSteuerung st(w);
            st.setzeTurnier(2);
            QString feld;
            for (const VideoSteuerung::Fernliste &l : st.fernlisten())
                if (l.feld == QLatin1String("gruppe"))
                    feld = QStringLiteral("%1: %2").arg(l.name).arg(l.anzahl);
            pruefe(feld == QStringLiteral("Durchgang: 6"), QStringLiteral("TAF Video: Steuerfenster bietet die Durchgänge an (%1)").arg(feld));
            // R4-TV-1 (Prüfrunde 4, 2027-01-01): Gemeinsam getanzt nennt die Vorschlagsliste der Pausentafel zu jeder Runde beide Klassen.
            Veranstaltung gemeinsam = w;
            Turnier eins = gemeinsam.turniere[2];
            eins.titel.clear();
            eins.startgruppe = "Junioren II";
            eins.startklasse = "B";
            eins.turnierart = "Standard";
            Turnier zwei = eins;
            zwei.id = 9100;
            zwei.startgruppe = "Jugend";
            zwei.runden.clear();
            zwei.meldungen.clear();
            eins.kombination.mitTurnierIds = {zwei.id};
            gemeinsam.turniere = {eins, zwei};
            VideoSteuerung sg(gemeinsam);
            sg.setzeTurnier(0);
            QStringList pause;
            for (const QComboBox *c : sg.findChildren<QComboBox *>())
                if (c->isEditable())
                    for (int i = 0; i < c->count(); ++i)
                        pause << c->itemText(i);
            pruefe(std::any_of(pause.begin(), pause.end(), [](const QString &x) { return x.startsWith(QStringLiteral("Junioren II / Jugend B ")) && x.contains(QStringLiteral(" · ")); }),
                   QStringLiteral("R4-TV-1: Pausentafel schlägt beide Klassen vor (%1)").arg(pause.join(QStringLiteral(" | "))));
        }
        bild(*l, QStringLiteral("11-partner"));
        l->close();
        p->close();
    }

    // Sichtung: Das Ergebnis sind Klassen.
    gemeldet.clear();
    {
        TurnierFenster *tf = oeffne(4);
        AblaufSeite *a = tf->ablauf();
        for (int n = 0; n < 12 && turnier(4).ablauf.schritt != Ablaufschritt::Turnierende; ++n) {
            if (turnier(4).ablauf.schritt == Ablaufschritt::Wertung) {
                fuelleRundeZufaellig(turnier(4), turnier(4).ablauf.runde, 3);
                a->zeige(4);
            }
            schritt(a, 4);
        }
        QApplication::processEvents();
        pruefe(turnier(4).ablauf.schritt == Ablaufschritt::Turnierende, QStringLiteral("TAF Sichtung: bis zum Turnierende (Schritt %1; %2)").arg(static_cast<int>(turnier(4).ablauf.schritt)).arg(gemeldet));
        bild(*tf, QStringLiteral("12-sichtung"));
        turnier(4).ablauf.zustand = Ablaufzustand::Abgeschlossen;
        Videowahl vw;
        vw.turnier = 4;
        vw.bild = Videobild::Ergebnis;
        const Videoszene liste = baueVideoszene(f.veranstaltung(), vw);
        bool klassen = !liste.zeilen.isEmpty();
        for (const Videozeile &z : liste.zeilen)
            klassen = klassen && z.links == z.nummer && z.rang == 0 && !z.rechts.isEmpty();
        vw.bild = Videobild::Podest;
        pruefe(klassen && baueVideoszene(f.veranstaltung(), vw).form == Videoform::Leer,
               QStringLiteral("TAF Video: Sichtung zeigt Klassen statt Plätze (%1 %2)").arg(liste.zeilen.size()).arg(liste.hinweis));
        // Automatik: Eine große Sichtung kommt in Blöcken, dazwischen ist das laufende Turnier dran. Keine Seite
        // fehlt, auch wenn mittendrin ein weiteres Turnier abgeschlossen wird.
        {
            const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
            Veranstaltung w = f.veranstaltung();
            for (Turnier &x : w.turniere)
                x.ablauf = {};
            Turnier &s = w.turniere[4];
            const Starter muster = *findeStarter(w, s.meldungen.front().starterId);
            for (int i = 1; i <= 130; ++i) {
                Starter x = muster;
                x.id = 9000 + i;
                x.partner.nachname = "Sichtung" + std::to_string(i);
                w.starter.push_back(x);
                Meldung m = s.meldungen.front();
                m.starterId = x.id;
                m.startnummer = 1000 + i;
                m.anwesenheit = Anwesenheit::Anwesend;
                s.meldungen.push_back(m);
            }
            s.runden.clear();
            legeErsteRundeAn(s, false, regelnDesTurniers(w, s));
            fuelleRundeZufaellig(s, 0, 3);
            schliesseTurnierAb(s, QDateTime::currentDateTime().addSecs(-60).toString(Qt::ISODate).toStdString());
            w.turniere[0].runden.clear();
            beginneTurnier(w.turniere[0], jetzt); // Check-in: „Gleich geht es los“
            w.turniere[0].ablauf.schritt = Ablaufschritt::Checkin;
            VideoSteuerung st(w);
            st.setzeAutomatikWartezeit(0);
            st.setzeAutomatik(true);
            QSet<int> seiten;
            int amStueck = 0, laengstes = 0, laufendes = 0, gesamt = 1;
            for (int i = 0; i < 20 * 60; ++i) {
                if (i == 100) { // das Finale, längst gewertet, wird jetzt erst abgeschlossen
                    schliesseTurnierAb(w.turniere[1], jetzt);
                    st.aktualisiere();
                }
                st.spuleAutomatik(1);
                const bool ergebnis = st.sendeszene().form == Videoform::Liste && st.sendewahl().turnier == 4;
                if (ergebnis) {
                    seiten << st.sendewahl().seite;
                    gesamt = st.sendeszene().seiten;
                }
                laengstes = std::max(laengstes, amStueck = ergebnis ? amStueck + 1 : 0);
                laufendes += st.sendeszene().form == Videoform::Bauchbinde && st.sendewahl().turnier == 0 && seiten.size() < gesamt;
            }
            pruefe(gesamt > 10 && seiten.size() == gesamt && laengstes <= 4 * 12 + 1 && laufendes >= 8,
                   QStringLiteral("TAF Video: große Sichtung blockiert die Automatik nicht (%1 von %2 Seiten, höchstens %3 s am Stück, laufendes Turnier %4 s)")
                       .arg(seiten.size()).arg(gesamt).arg(laengstes).arg(laufendes));
        }
        // Wertungsrichter ausgefallen, danach die erste Runde storniert: Der Wechsel bleibt vermerkt, eine Runde gibt es nicht.
        Turnier &t = turnier(4);
        Gerichtswechsel w;
        w.altId = t.wertungsrichterIds.back();
        w.vorher = t.wertungsrichterIds;
        t.wertungsrichterIds.pop_back();
        w.nachher = t.wertungsrichterIds;
        t.ablauf.gerichtswechsel = {w};
        t.runden.clear();
        t.stichrunden.clear();
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Checkin;
        t.ablauf.runde = 0;
        a->zeige(4);
        QApplication::processEvents();
        pruefe(turnier(4).ablauf.schritt == Ablaufschritt::Checkin, QStringLiteral("Runde nach Ausfall eines Wertungsrichters storniert: Seite baut sich ohne Runde auf"));
        tf->close();
    }
}

} // namespace

void tafTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    f.setzeVeranstaltung(veranstaltung());
    const auto turnier = [&]() -> Turnier & { return const_cast<Turnier &>(f.veranstaltung().turniere.front()); };
    const auto bild = [&](QWidget &w, const QString &name) {
        if (!bildPfad.isEmpty()) {
            QApplication::processEvents();
            w.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("taf-%1.png").arg(name)));
        }
    };
    f.zeigeSeite(Seitenart::Turnier, 0);
    QApplication::processEvents();
    TurnierSeite *s = f.turnierSeite();
    QComboBox *wahl = s->verbandWahl();
    QString gefragt;
    bool antwort = true;
    s->setzeVerbandsfrage([&](const QString &x) { gefragt = x; return antwort; });
    pruefe(wahl->isEnabled() && !wahl->currentData().toBool() && !f.veranstaltungSeite()->tafWahl()->isEnabled(),
           QStringLiteral("TAF: Verband wählbar, Vorgabe DTV oder WDSF, keine TAF-Fassung ohne TAF-Turnier"));
    const auto waehle = [&](bool taf) {
        wahl->setCurrentIndex(wahl->findData(taf));
        emit wahl->activated(wahl->currentIndex());
        QApplication::processEvents();
    };
    waehle(true);
    pruefe(verbandDesTurniers(turnier()) == Verband::TAF && s->wettbewerbsartWahl()->currentText() == QStringLiteral("Discofox")
               && s->wettbewerbsartWahl()->findText(QStringLiteral("Einzel")) < 0 && s->beisitzerWahl()->isHidden()
               && turnier().taenze == std::vector<std::string>{"Slow", "Quick"},
           QStringLiteral("TAF: Turnierseite zeigt Disziplin und Tänze der Regeldatei, keinen Beisitzer"));
    bild(f, QStringLiteral("1-turnierseite"));
    // Fehlgriff und zurück: Alle Angaben stehen wieder da.
    waehle(false);
    turnier().turnierform = "WDSF Open";
    turnier().startgruppe = "Adult";
    turnier().rollen.beisitzerIds = {1};
    antwort = false;
    waehle(true);
    pruefe(verbandDesTurniers(turnier()) == Verband::WDSF && turnier().startgruppe == "Adult" && !wahl->currentData().toBool()
               && gefragt.contains(QStringLiteral("WDSF Open → ")) && gefragt.contains(QStringLiteral("Beisitzer")),
           QStringLiteral("TAF: Rückfrage nennt den Verlust, Abbrechen ändert nichts (%1)").arg(gefragt));
    antwort = true;
    waehle(true);
    gefragt.clear();
    waehle(false);
    pruefe(verbandDesTurniers(turnier()) == Verband::WDSF && turnier().startgruppe == "Adult" && turnier().rollen.beisitzerIds == std::vector<int>{1}
               && gefragt.isEmpty(),
           QStringLiteral("TAF: zurück bringt WDSF-Form, Startgruppe und Beisitzer wieder"));
    turnier().turnierform = "OT";
    turnier().startgruppe = "Hauptgruppe";
    turnier().rollen.beisitzerIds.clear();
    waehle(true);
    waehle(false);
    pruefe(verbandDesTurniers(turnier()) == Verband::DTV && !s->beisitzerWahl()->isHidden(), QStringLiteral("TAF: zurück auf DTV"));
    waehle(true);
    f.zeigeSeite(Seitenart::Veranstaltung);
    QApplication::processEvents();
    pruefe(f.veranstaltungSeite()->tafWahl()->isEnabled() && f.veranstaltungSeite()->tafWahl()->currentData().toString() == QStringLiteral("2027"),
           QStringLiteral("TAF: Fassung an der Veranstaltung"));
    bild(f, QStringLiteral("2-veranstaltung"));

    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    tf->resize(1280, 760);
    AblaufSeite *a = tf->ablauf();
    QString gemeldet;
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    a->setzeMeldung([&](const QString &, const QString &x) { gemeldet += x + u'\n'; });
    a->setzeUhr([] { return std::string("2027-05-01T10:30:00"); });
    const QRegularExpression fremd(QStringLiteral("TSO|\\bESV\\b|Turnierleiter|Beisitzer|4711"));
    QStringList funde;
    const auto lies = [&](const QString &wo) {
        QApplication::processEvents();
        const QString x = sichtbarerText(*tf);
        if (const auto m = fremd.match(x); m.hasMatch())
            funde << QStringLiteral("%1: …%2…").arg(wo, x.mid(std::max<qsizetype>(0, m.capturedStart() - 60), 140).replace(u'\n', u'|'));
    };
    a->zeige(0);
    lies(QStringLiteral("Prüfung"));
    bild(*tf, QStringLiteral("3-pruefung"));
    pruefe(sichtbarerText(*tf).contains(QStringLiteral("Supervisor")), QStringLiteral("TAF: Prüfung nennt den Supervisor"));
    for (int i = 0; i < 12 && turnier().ablauf.schritt != Ablaufschritt::Turnierende; ++i) {
        if (turnier().ablauf.schritt == Ablaufschritt::Wertung) {
            Runde &r = turnier().runden.back();
            for (auto &tanz : r.wertungen)
                for (std::size_t p = 0; p < tanz.size(); ++p)
                    for (int &w : tanz[p])
                        w = static_cast<int>(p) + 1;
            r.erfassteZettel = turnier().wertungsrichterIds;
            r.zettelstandBekannt = true;
            a->zeige(0);
        }
        a->weiter();
        lies(QStringLiteral("Schritt %1").arg(static_cast<int>(turnier().ablauf.schritt)));
    }
    pruefe(turnier().ablauf.schritt == Ablaufschritt::Turnierende, QStringLiteral("TAF: bis zum Turnierende (%1)").arg(gemeldet));
    bild(*tf, QStringLiteral("4-ende"));
    pruefe(funde.isEmpty(), QStringLiteral("TAF: kein Text zu TSO, ESV, Turnierleiter oder Beisitzer im Ablauf (%1)").arg(funde.join(QStringLiteral(" // "))));
    pruefe(!a->esvKnopf()->isVisible(), QStringLiteral("TAF: kein Knopf für die ESV"));
    pruefe(ungemeldeteAusfaelle(f.veranstaltung()).empty(), QStringLiteral("TAF: keine Ausfallmeldung offen"));
    f.zeigeSeite(Seitenart::Turnier, 0);
    QApplication::processEvents();
    pruefe(!wahl->isEnabled(), QStringLiteral("TAF: Verband nach dem Start gesperrt (%1)").arg(wahl->toolTip()));
    s->setzeVerbandsfrage({});
    tf->close();
    disziplinenTest(f, bild, pruefe);
}

} // namespace tz
