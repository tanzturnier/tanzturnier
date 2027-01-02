// Hält fest, was planeWdsfUpload, uebernimmWdsfErgebnisse und uebernimmWdsfWettbewerb liefern: jeweils die ganze Liste
// der Hinweise in ihrer Reihenfolge, dazu Bericht, Turnier und Meldung als Text. Daten erfunden, ohne Netz.
#include "daten/regelwerkdatei.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "testregelwerk.h"
#include "wdsf/wdsfbestand.h"
#include "wdsf/wdsfimport.h"
#include "wdsf/wdsfoffizielle.h"
#include "wdsf/wdsfupload.h"

#include <QFile>
#include <QTest>

#include <algorithm>
#include <functional>

using namespace tz;

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

// Nennt bei einer Abweichung die ganze Liste; QCOMPARE zeigt nur die erste Stelle.
#define GLEICH(ist, soll) \
    do { \
        const QStringList i_ = (ist), s_ = (soll); \
        QVERIFY2(i_ == s_, qPrintable(QLatin1Char('\n') + i_.join(QLatin1Char('\n')))); \
    } while (false)

template <typename Liste>
QString zahlen(const Liste &l)
{
    QStringList t;
    for (const auto x : l)
        t << QString::number(x);
    return t.join(QLatin1Char(' '));
}

QString hash(const QHash<int, int> &h)
{
    QStringList t;
    QList<int> k = h.keys();
    std::ranges::sort(k);
    for (int x : std::as_const(k))
        t << QStringLiteral("%1:%2").arg(x).arg(h.value(x));
    return t.join(QLatin1Char(' '));
}

// --- Abbilder als Text ----------------------------------------------------------

QString wertungstext(const WdsfWertung &w)
{
    QString s = QStringLiteral("%1 %2").arg(w.wertungsrichter).arg(w.art);
    if (w.gesetzt)
        s += QStringLiteral(" set");
    if (w.platz)
        s += QStringLiteral(" P%1").arg(w.platz);
    for (auto it = w.komponenten.cbegin(); it != w.komponenten.cend(); ++it)
        s += QStringLiteral(" %1=%2").arg(it.key()).arg(it.value());
    return s;
}

// Eine Zeile je Tanz.
QStringList teilnehmertext(const WdsfTeilnehmeraenderung &a)
{
    QStringList l{QStringLiteral("%1 Art %2 Wettbewerb %3 Nr. %4 %5 Platz %6")
                      .arg(a.id).arg(static_cast<int>(a.art)).arg(a.wettbewerb).arg(a.startnummer).arg(a.status)
                      .arg(a.platz ? QString::number(*a.platz) : QStringLiteral("–"))};
    for (const WdsfRunde &r : a.runden.value_or(QList<WdsfRunde>{})) {
        l << QStringLiteral("Runde %1 Toleranz %2 weiter %3 Kreuze %4").arg(r.name).arg(r.maxAbweichung).arg(r.weiter).arg(r.kreuzeVerlangt);
        for (const WdsfTanz &t : r.taenze) {
            QStringList w;
            for (const WdsfWertung &x : t.wertungen)
                w << wertungstext(x);
            l << QStringLiteral("%1%2: %3").arg(t.name, t.gruppentanz ? QStringLiteral(" (Gruppe)") : QString(), w.join(QStringLiteral(", ")));
        }
    }
    return l;
}

// Gleiche Zeilen hintereinander als eine: „  5× …“.
QStringList gezaehlt(const QStringList &l)
{
    QStringList t;
    for (qsizetype i = 0, k = 0; i < l.size(); i = k) {
        while (k < l.size() && l[k] == l[i])
            ++k;
        t << QStringLiteral("  %1× %2").arg(k - i).arg(l[i]);
    }
    return t;
}

QStringList rundentext(const Turnier &t)
{
    QStringList l;
    for (const Runde &r : t.runden) {
        QStringList taenze;
        for (const std::string &x : r.taenze)
            taenze << qs(x);
        l << QStringLiteral("Art %1 „%2“ Feld %3 | Ziel %4 Schnitt %5 behalten [%6] Tänze [%7] Gericht [%8] Zettel [%9]")
                 .arg(static_cast<int>(r.art)).arg(qs(r.bezeichnung), zahlen(r.startnummern)).arg(r.zuQualifizieren).arg(r.schnitt)
                 .arg(zahlen(r.feldBehalten), taenze.join(QLatin1Char(',')), zahlen(r.wertungsrichterIds), zahlen(r.erfassteZettel));
        if (!istAjsRunde(r)) {
            QStringList w;
            for (const auto &tanz : r.wertungen) {
                QStringList zeilen;
                for (const auto &zeile : tanz)
                    zeilen << zahlen(zeile);
                w << zeilen.join(QLatin1Char('/'));
            }
            l << gezaehlt(w);
            continue;
        }
        QStringList gruppen, arten, werte, abzuege;
        for (const auto &g : r.ajs.gruppen)
            gruppen << zahlen(g);
        for (AjsTanzart a : r.ajs.tanzarten)
            arten << (a == AjsTanzart::Solo ? QStringLiteral("S") : QStringLiteral("G"));
        std::vector<AjsEintrag> sortiert = r.ajs.wertungen; // die Reihenfolge der Einträge hat keine Bedeutung
        std::ranges::sort(sortiert, {}, [](const AjsEintrag &e) { return std::tuple(e.tanz, e.startnummer, e.wertungsrichterId); });
        for (std::size_t tanz = 0; tanz < effektiveTaenze(t, r).size(); ++tanz) {
            QStringList w;
            for (const AjsEintrag &e : sortiert)
                if (e.tanz == static_cast<int>(tanz))
                    w << QStringLiteral("%1/%2=%3,%4,%5,%6").arg(e.startnummer).arg(e.wertungsrichterId).arg(e.wert1).arg(e.wert2).arg(e.wert3).arg(e.wert4);
            werte << w.join(QLatin1Char(' '));
        }
        for (const AjsAbzug &a : r.ajs.abzuege)
            abzuege << QStringLiteral("%1/%2=%3 %4").arg(a.tanz).arg(a.startnummer).arg(a.tausendstel).arg(qs(a.grund));
        l << QStringLiteral("  AJS %1 Toleranz %2 Kriterien %3 Gruppen [%4] Tänze %5 ausgefallen [%6] Abzüge [%7]")
                 .arg(qs(r.ajs.regeln.fassung)).arg(r.ajs.toleranz).arg(r.ajs.kriterien)
                 .arg(gruppen.join(QLatin1Char('/')), arten.join(QString()), zahlen(r.ajs.ausgefallen), abzuege.join(QStringLiteral("; ")));
        l << gezaehlt(werte);
    }
    return l;
}

QString ablauftext(const Turnier &t)
{
    return QStringLiteral("Zustand %1 Schritt %2 Runde %3 Beginn „%4“")
        .arg(static_cast<int>(t.ablauf.zustand)).arg(static_cast<int>(t.ablauf.schritt)).arg(t.ablauf.runde).arg(qs(t.ablauf.beginn));
}

QStringList meldungstext(const Turnier &t)
{
    QStringList l;
    for (const Meldung &m : t.meldungen)
        l << QStringLiteral("%1 Nr. %2 Status %3 Anwesenheit %4 gesetzt %5 WDSF %6")
                 .arg(m.starterId).arg(m.startnummer).arg(static_cast<int>(m.status)).arg(static_cast<int>(m.anwesenheit)).arg(m.gesetztFuerRunde).arg(m.wdsfTeilnehmer);
    return l;
}

QStringList starterabbild(const Veranstaltung &v)
{
    const auto person = [](const Person &p) { return QStringLiteral("%1 %2 (%3)").arg(qs(p.vorname), qs(p.nachname), qs(p.wdsfId)); };
    QStringList l;
    for (const Starter &s : v.starter) {
        QString z = QStringLiteral("%1 Art %2 %3 / %4 Team „%5“ Thema „%6“ Kennung „%7“ Nation „%8“")
                        .arg(s.id).arg(static_cast<int>(s.art)).arg(person(s.partner), person(s.partnerin), qs(s.teamname), qs(s.musikthema), qs(s.wdsfKennung), qs(s.verein.nation));
        for (const Aktiver &a : s.aufstellung)
            z += QStringLiteral(" + %1 %2 %3").arg(person(a.person), qs(a.geschlecht), qs(a.nationalitaet));
        l << z;
    }
    return l;
}

QStringList personalabbild(const Veranstaltung &v, const Turnier &t)
{
    QStringList l;
    for (const Wertungsrichter &w : v.wertungsrichter)
        l << QStringLiteral("WR %1 %2 %3 MIN „%4“ Nation „%5“").arg(w.id).arg(qs(w.kennung), qs(w.name), qs(w.wdsfId), qs(w.verein.nation));
    for (const Funktionaer &f : v.funktionaere)
        l << QStringLiteral("Off %1 %2 %3 MIN „%4“ Nation „%5“").arg(f.id).arg(qs(f.funktion), qs(f.name), qs(f.wdsfId), qs(f.verein.nation));
    l << QStringLiteral("Gericht %1 | Chair %2 Musik %3 Protokoll %4")
             .arg(zahlen(t.wertungsrichterIds)).arg(t.rollen.chairmanId).arg(zahlen(t.rollen.musikIds), zahlen(t.rollen.protokollIds));
    QStringList z;
    for (const WdsfOffizielleneintrag &e : t.wdsfZuordnung.offizielle)
        z << QStringLiteral("%1:%2/%3").arg(e.id).arg(e.wertungsrichterId).arg(e.funktionaerId);
    l << QStringLiteral("Zuordnung %1: %2").arg(t.wdsfZuordnung.wettbewerb).arg(z.join(QLatin1Char(' ')));
    return l;
}

QStringList berichtstext(const WdsfImportbericht &b)
{
    return {QStringLiteral("Paare %1 Meldungen %2 WR neu %3 Offizielle neu %4 Nummern %5 ergänzt %6 Gericht %7")
                .arg(b.paare).arg(b.meldungen).arg(b.wertungsrichterNeu).arg(b.offizielleNeu).arg(b.nummernGeaendert).arg(b.ergaenzt).arg(b.gerichtGesetzt),
            QStringLiteral("Runden %1 roh %2 abgeschlossen %3 Plätze %4/%5 ohne Ende „%6“ nicht zugeordnet „%7“ Toleranz [%8]")
                .arg(b.runden).arg(b.rundenRoh).arg(b.abgeschlossen).arg(b.plaetzeGleich).arg(b.plaetzeVerglichen)
                .arg(b.ohneEndergebnis, b.nichtZugeordnet, zahlen(b.toleranzGenannt)),
            QStringLiteral("Starter %1").arg(hash(b.starterZuTeilnehmer)), QStringLiteral("Richter %1").arg(hash(b.richterZuOffiziellem))};
}

// --- Daten ------------------------------------------------------------------------

const QStringList &latein()
{
    static const QStringList l{QStringLiteral("SAMBA"), QStringLiteral("CHA CHA CHA"), QStringLiteral("RUMBA"), QStringLiteral("PASO DOBLE"), QStringLiteral("JIVE")};
    return l;
}

WdsfTeilnehmer paar(int i, int nummer)
{
    WdsfTeilnehmer p;
    p.id = 200 + i;
    p.startnummer = nummer;
    p.status = QStringLiteral("Present");
    p.paarId = QStringLiteral("rls-%1").arg(i);
    p.name = QStringLiteral("Paar %1").arg(i);
    p.athleten = {WdsfAthlet{10000300 + i, QStringLiteral("Herr"), QStringLiteral("Nummer%1").arg(i), {}, 0, {}},
                  WdsfAthlet{10000400 + i, QStringLiteral("Dame"), QStringLiteral("Nummer%1").arg(i), {}, 0, {}}};
    return p;
}

WdsfOffizieller offizieller(int id, const char *aufgabe, const QString &name, const QString &kennung = {})
{
    WdsfOffizieller o;
    o.id = id;
    o.aufgabe = QLatin1String(aufgabe);
    o.name = name;
    o.kennung = kennung;
    o.min = 10000000 + id;
    return o;
}

// `n` Paare mit Startnummer 11+i und Kennung 200+i, `wr` Wertungsrichter 100+k.
WdsfWettbewerbsdaten wettbewerb(int n, int wr)
{
    WdsfWettbewerbsdaten d;
    d.wettbewerb.id = 4711;
    d.wettbewerb.disziplin = QStringLiteral("LATIN");
    d.wettbewerb.altersgruppe = QStringLiteral("ADULT");
    d.wettbewerb.art = QStringLiteral("OPEN");
    d.wettbewerb.datum = QDate(2027, 3, 6);
    for (int k = 0; k < wr; ++k)
        d.offizielle << offizieller(100 + k, "Adjudicator", QStringLiteral("Richter %1").arg(k), QString(QChar('A' + k)));
    for (int i = 0; i < n; ++i)
        d.teilnehmer << paar(i, 11 + i);
    return d;
}

// Runde mit allen fünf Tänzen; `wertung` liefert die Wertung des Wertungsrichters k für das Paar i, std::nullopt = keine.
using Wertung = std::function<std::optional<WdsfWertung>(int i, int tanz, int k)>;
void runde(WdsfWettbewerbsdaten &d, const char *name, const QList<int> &feld, const Wertung &wertung, const std::function<void(WdsfRunde &)> &dazu = {})
{
    const int wr = static_cast<int>(std::ranges::count(d.offizielle, QStringLiteral("Adjudicator"), &WdsfOffizieller::aufgabe));
    for (int i : feld) {
        WdsfRunde r;
        r.name = QLatin1String(name);
        for (int ti = 0; ti < latein().size(); ++ti) {
            WdsfTanz t;
            t.name = latein()[ti];
            for (int k = 0; k < wr; ++k)
                if (auto w = wertung(i, ti, k)) {
                    w->wertungsrichter = 100 + k;
                    t.wertungen << *w;
                }
            r.taenze << t;
        }
        if (dazu)
            dazu(r);
        d.teilnehmer[i].runden << r;
    }
}
// Kreuze der ersten kreuze(i) Wertungsrichter.
void kreuze(WdsfWettbewerbsdaten &d, const char *name, const QList<int> &feld, const std::function<int(int)> &anzahl)
{
    runde(d, name, feld, [&](int i, int, int k) {
        WdsfWertung w;
        w.art = QStringLiteral("mark");
        return k < anzahl(i) ? std::optional(w) : std::nullopt;
    });
}
// Alle setzen das Paar feld[j] auf Platz j+1.
void endrunde(WdsfWettbewerbsdaten &d, const QList<int> &feld)
{
    runde(d, "F", feld, [&](int i, int, int) {
        WdsfWertung w;
        w.art = QStringLiteral("final");
        w.platz = static_cast<int>(feld.indexOf(i)) + 1;
        return std::optional(w);
    });
    for (int j = 0; j < feld.size(); ++j)
        d.teilnehmer[feld[j]].platz = j + 1;
}
WdsfWertung absolut(const char *art, const QMap<QString, double> &komponenten)
{
    WdsfWertung w;
    w.art = QLatin1String(art);
    w.komponenten = komponenten;
    return w;
}
QList<int> alle(int n)
{
    QList<int> l;
    for (int i = 0; i < n; ++i)
        l << i;
    return l;
}
// Runde 1 mit neun Paaren, sechs kommen weiter.
WdsfWettbewerbsdaten nachRundeEins(int wr = 7)
{
    WdsfWettbewerbsdaten d = wettbewerb(9, wr);
    kreuze(d, "1", alle(9), [wr](int i) { return i < 6 ? wr : 1; });
    return d;
}

Veranstaltung ausDaten(const WdsfWettbewerbsdaten &d, WdsfImportbericht *b = nullptr)
{
    WdsfVeranstaltungsdaten alles;
    alles.wettbewerbe = {d};
    return veranstaltungAusWdsf(alles, QStringLiteral("Probe"), b);
}

} // namespace

class TstWdsfumbau : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // --- Hochladen ------------------------------------------------------------------

    // Vorrunde, Redance, Endrunde mit möglichst vielen Besonderheiten: Die Reihenfolge der Hinweise ist die, in der sie auffallen.
    void uploadHinweise()
    {
        WdsfWettbewerbsdaten d = wettbewerb(10, 5);
        kreuze(d, "1", alle(10), [](int i) { return i < 3 ? 5 : 1; });
        kreuze(d, "R", alle(10), [](int i) { return i < 6 ? 5 : 1; });
        for (int i = 0; i < 3; ++i)
            for (WdsfTanz &tanz : d.teilnehmer[i].runden[1].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.gesetzt = true;
        endrunde(d, {0, 1, 2, 3, 4, 5});
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(3));
        // Wertungsrichter E fällt nach Runde 1 ohne Ersatz aus.
        const std::vector<int> voll = t.wertungsrichterIds, rest(voll.begin(), voll.end() - 1);
        for (size_t i = 0; i < 3; ++i) {
            t.runden[i].wertungsrichterIds = i ? rest : voll;
            if (i)
                for (auto &tanz : t.runden[i].wertungen)
                    for (auto &zeile : tanz)
                        zeile.pop_back();
        }
        t.wertungsrichterIds = rest;
        Gerichtswechsel w;
        w.altId = voll.back();
        w.abRunde = 1;
        w.vorher = voll;
        w.nachher = rest;
        t.ablauf.gerichtswechsel.push_back(w);

        t.runden[0].ausfaelle.push_back({19, 2, Ausfallart::Aufgabe, false, {}});
        t.runden[1].ausfaelle.push_back({18, 0, Ausfallart::Disqualifikation, false, "Probe"});
        t.runden[2].ausfaelle.push_back({11, 4, Ausfallart::Verletzung, false, {}});
        for (auto &zeile : t.runden[2].wertungen[4]) // im letzten Tanz rücken die übrigen auf
            for (int &platz : zeile)
                --platz;
        t.runden[2].lifts.push_back({16, "Samba", voll.front()});
        findeStarter(v, findeMeldung(t, 12)->starterId)->gesperrt = true;
        for (int nr : {70, 71, 72}) { // in keiner Runde: offen, abgemeldet ohne Kennung, entschuldigt
            Starter s;
            s.id = naechsteId(v.starter);
            s.partner.nachname = "Herr" + std::to_string(nr);
            s.partnerin.nachname = "Dame" + std::to_string(nr);
            v.starter.push_back(s);
            Meldung m;
            m.starterId = s.id;
            m.startnummer = nr;
            m.wdsfTeilnehmer = nr == 72 ? 272 : 0;
            m.status = nr == 71 ? Meldestatus::Abgemeldet : Meldestatus::Regulaer;
            m.anwesenheit = nr == 72 ? Anwesenheit::FehltEntschuldigt : Anwesenheit::Offen;
            t.meldungen.push_back(m);
        }
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        GLEICH(plan.hindernisse, QStringList{});
        GLEICH(plan.runden, (QStringList{"1", "R", "F"}));
        GLEICH(plan.hinweise, (QStringList{"Wertungsrichter E Richter 4 ist ohne Ersatz ausgefallen und bleibt bei der WDSF gemeldet. Bei absoluter Wertung geht für ihn 0 („nicht gewertet“) hinaus, in Kreuzrunden kein Kreuz, in der Endrunde kein Platz. Ob die WDSF das annimmt, ist nicht bestätigt.",
            "11 Herr Nummer0 / Dame Nummer0 ist in der Endrunde ausgefallen; gesendet werden ab dann die letzten Plätze, wie das Programm sie rechnet.",
            "Die Wertung „L“ (Lift) kennt die Schnittstelle nicht; gesendet wird der letzte Platz, wie das Programm ihn rechnet.",
            "12 Herr Nummer1 / Dame Nummer1 ist vorläufig gesperrt und wird trotzdem mit Namen gemeldet. Soll der Name vorerst nicht erscheinen, bitte vor dem Hochladen mit der WDSF sprechen.",
            "Disqualifizierte Paare: Die WDSF löscht mit diesem Status Platz und Wertungen des Paares. Welchen Platz sie dort bekommen, beschreibt die Schnittstelle nicht.",
            "19 Herr Nummer8 / Dame Nummer8 ist in Runde 1 ausgefallen; für die Tänze ab dann werden keine Wertungen gesendet.",
            "70 Herr70 / Dame70 ist gemeldet, steht aber in keiner Runde; wird nicht gesendet.",
            "71 Herr71 / Dame71 (zurückgezogen) hat bei der WDSF keine Kennung in diesem Wettbewerb; wird nicht gesendet."}));
        GLEICH(plan.schritte, (QStringList{"11 Herr Nummer0 / Dame Nummer0: Platz 2, Runden 1, R (gesetzt), F",
            "12 Herr Nummer1 / Dame Nummer1: Platz 1, Runden 1, R (gesetzt), F",
            "13 Herr Nummer2 / Dame Nummer2: Platz 3, Runden 1, R (gesetzt), F",
            "14 Herr Nummer3 / Dame Nummer3: Platz 4, Runden 1, R, F",
            "15 Herr Nummer4 / Dame Nummer4: Platz 5, Runden 1, R, F",
            "16 Herr Nummer5 / Dame Nummer5: Platz 6, Runden 1, R, F",
            "17 Herr Nummer6 / Dame Nummer6: Platz 7, Runden 1, R",
            "18 Herr Nummer7 / Dame Nummer7: disqualifiziert",
            "19 Herr Nummer8 / Dame Nummer8: Platz 7, Runden 1, R",
            "20 Herr Nummer9 / Dame Nummer9: Platz 7, Runden 1, R",
            "72 Herr72 / Dame72: fehlt entschuldigt"}));
        GLEICH(teilnehmertext(plan.teilnehmer[0]), (QStringList{"200 Art 0 Wettbewerb 4711 Nr. 11 Present Platz 2",
            "Runde 1 Toleranz 0 weiter 0 Kreuze 0",
            "SAMBA: 100 mark, 101 mark, 102 mark, 103 mark, 104 mark",
            "CHA CHA CHA: 100 mark, 101 mark, 102 mark, 103 mark, 104 mark",
            "RUMBA: 100 mark, 101 mark, 102 mark, 103 mark, 104 mark",
            "PASO DOBLE: 100 mark, 101 mark, 102 mark, 103 mark, 104 mark",
            "JIVE: 100 mark, 101 mark, 102 mark, 103 mark, 104 mark",
            "Runde R Toleranz 0 weiter 0 Kreuze 0",
            "SAMBA: 100 mark set, 101 mark set, 102 mark set, 103 mark set, 104 mark set",
            "CHA CHA CHA: 100 mark set, 101 mark set, 102 mark set, 103 mark set, 104 mark set",
            "RUMBA: 100 mark set, 101 mark set, 102 mark set, 103 mark set, 104 mark set",
            "PASO DOBLE: 100 mark set, 101 mark set, 102 mark set, 103 mark set, 104 mark set",
            "JIVE: 100 mark set, 101 mark set, 102 mark set, 103 mark set, 104 mark set",
            "Runde F Toleranz 0 weiter 0 Kreuze 0",
            "SAMBA: 100 final P1, 101 final P1, 102 final P1, 103 final P1",
            "CHA CHA CHA: 100 final P1, 101 final P1, 102 final P1, 103 final P1",
            "RUMBA: 100 final P1, 101 final P1, 102 final P1, 103 final P1",
            "PASO DOBLE: 100 final P1, 101 final P1, 102 final P1, 103 final P1",
            "JIVE: 100 final P6, 101 final P6, 102 final P6, 103 final P6"}));
        GLEICH(teilnehmertext(plan.teilnehmer[5]), (QStringList{"205 Art 0 Wettbewerb 4711 Nr. 16 Present Platz 6",
            "Runde 1 Toleranz 0 weiter 0 Kreuze 0",
            "SAMBA: 100 mark",
            "CHA CHA CHA: 100 mark",
            "RUMBA: 100 mark",
            "PASO DOBLE: 100 mark",
            "JIVE: 100 mark",
            "Runde R Toleranz 0 weiter 0 Kreuze 0",
            "SAMBA: 100 mark, 101 mark, 102 mark, 103 mark",
            "CHA CHA CHA: 100 mark, 101 mark, 102 mark, 103 mark",
            "RUMBA: 100 mark, 101 mark, 102 mark, 103 mark",
            "PASO DOBLE: 100 mark, 101 mark, 102 mark, 103 mark",
            "JIVE: 100 mark, 101 mark, 102 mark, 103 mark",
            "Runde F Toleranz 0 weiter 0 Kreuze 0",
            "SAMBA: 100 final P6, 101 final P6, 102 final P6, 103 final P6",
            "CHA CHA CHA: 100 final P6, 101 final P6, 102 final P6, 103 final P6",
            "RUMBA: 100 final P6, 101 final P6, 102 final P6, 103 final P6",
            "PASO DOBLE: 100 final P6, 101 final P6, 102 final P6, 103 final P6",
            "JIVE: 100 final P5, 101 final P5, 102 final P5, 103 final P5"}));
        GLEICH(teilnehmertext(plan.teilnehmer.last()), (QStringList{"272 Art 0 Wettbewerb 4711 Nr. 72 Excused Platz –"}));
    }

    // Ein General Look geht nicht mit; die Runde danach heißt bei der WDSF trotzdem „1“.
    void uploadNachGeneralLook()
    {
        WdsfWettbewerbsdaten d = wettbewerb(6, 5);
        kreuze(d, "1", alle(6), [](int i) { return i < 4 ? 5 : 1; });
        endrunde(d, {0, 1, 2, 3});
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(2));
        Runde look;
        look.art = Rundenart::Vorrunde;
        look.startnummern = t.runden[0].startnummern;
        t.runden[0].art = Rundenart::Zwischenrunde;
        t.runden.insert(t.runden.begin(), look);
        normalisiere(t);
        WdsfUploadplan plan = planeWdsfUpload(v, t);
        GLEICH(plan.hindernisse, QStringList{});
        GLEICH(plan.runden, (QStringList{"1", "F"}));
        GLEICH(plan.hinweise, (QStringList{"Vorrunde: wird nicht gesendet, die WDSF führt diese Runde nicht."}));
        GLEICH(plan.schritte, (QStringList{"11 Herr Nummer0 / Dame Nummer0: Platz 1, Runden 1, F",
            "12 Herr Nummer1 / Dame Nummer1: Platz 2, Runden 1, F",
            "13 Herr Nummer2 / Dame Nummer2: Platz 3, Runden 1, F",
            "14 Herr Nummer3 / Dame Nummer3: Platz 4, Runden 1, F",
            "15 Herr Nummer4 / Dame Nummer4: Platz 5, Runden 1",
            "16 Herr Nummer5 / Dame Nummer5: Platz 5, Runden 1"}));
        // Nur der General Look: nichts zu senden, der Hinweis bleibt.
        t.runden.resize(1);
        plan = planeWdsfUpload(v, t);
        GLEICH(plan.hindernisse, (QStringList{"Es gibt noch keine vollständig gewertete Runde."}));
        GLEICH(plan.hinweise, (QStringList{"Vorrunde: wird nicht gesendet, die WDSF führt diese Runde nicht."}));
    }

    void uploadOffeneRedance()
    {
        WdsfWettbewerbsdaten d = nachRundeEins(5);
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(1));
        Runde redance = t.runden[0];
        redance.art = Rundenart::Zwischenrunde;
        redance.bezeichnung = "Redance";
        t.runden.push_back(redance);
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        GLEICH(plan.hindernisse, QStringList{});
        GLEICH(plan.runden, QStringList{"1"});
        GLEICH(plan.hinweise, (QStringList{"Redance: wird erst gesendet, wenn die nächste Runde angelegt ist.",
            "Nach der letzten Runde ist noch nicht entschieden, wer weiterkommt. Ihre Paare werden ohne Platz gesendet."}));
        GLEICH(plan.schritte, (QStringList{"11 Herr Nummer0 / Dame Nummer0: noch ohne Platz, Runden 1",
            "12 Herr Nummer1 / Dame Nummer1: noch ohne Platz, Runden 1",
            "13 Herr Nummer2 / Dame Nummer2: noch ohne Platz, Runden 1",
            "14 Herr Nummer3 / Dame Nummer3: noch ohne Platz, Runden 1",
            "15 Herr Nummer4 / Dame Nummer4: noch ohne Platz, Runden 1",
            "16 Herr Nummer5 / Dame Nummer5: noch ohne Platz, Runden 1",
            "17 Herr Nummer6 / Dame Nummer6: noch ohne Platz, Runden 1",
            "18 Herr Nummer7 / Dame Nummer7: noch ohne Platz, Runden 1",
            "19 Herr Nummer8 / Dame Nummer8: noch ohne Platz, Runden 1"}));
    }

    // Jedes Hindernis mit der ganzen Liste. Manche beenden die Prüfung, andere sammeln weiter; die Runden bleiben stehen.
    void uploadHindernisse_data()
    {
        using Aenderung = std::function<void(Veranstaltung &, Turnier &)>;
        QTest::addColumn<Aenderung>("aendere");
        QTest::addColumn<QStringList>("hindernisse");
        QTest::addColumn<QStringList>("runden");
        const QStringList beide{"1", "F"};
        QTest::newRow("Test und TAF") << Aenderung([](Veranstaltung &v, Turnier &t) {
            v.titel = "Test: Probe";
            t.verband = "TAF";
        }) << QStringList{"Testveranstaltung: Es wird nichts an die WDSF gesendet.",
            "TAF-Turnier: Es wird nicht an die WDSF gesendet."} << QStringList{};
        QTest::newRow("Test und ohne Nummer") << Aenderung([](Veranstaltung &v, Turnier &t) {
            v.titel = "Test: Probe";
            t.wdsfNummer.clear();
        }) << QStringList{"Testveranstaltung: Es wird nichts an die WDSF gesendet.",
            "Das Turnier hat keine WDSF-Nummer. Sie steht in den Turnierdaten."} << QStringList{};
        QTest::newRow("kombiniert") << Aenderung([](Veranstaltung &, Turnier &t) { t.kombination.mitTurnierIds = {99}; }) << QStringList{"Das Turnier ist mit einem anderen kombiniert. Die Schnittstelle der WDSF kennt nur getrennte Wettbewerbe."} << QStringList{};
        QTest::newRow("ohne Zuordnung") << Aenderung([](Veranstaltung &, Turnier &t) { t.wdsfZuordnung = {}; }) << QStringList{"Zu diesem Turnier fehlen die Kennungen der WDSF. Bitte zuerst „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“ mit Offiziellen und Startliste ausführen."} << QStringList{};
        QTest::newRow("fremde Zuordnung") << Aenderung([](Veranstaltung &, Turnier &t) { t.wdsfNummer = "4799"; }) << QStringList{"Die Kennungen der WDSF gehören zum Wettbewerb 4711, das Turnier trägt die Nummer 4799. Bitte Offizielle und Startliste neu übernehmen."} << QStringList{};
        QTest::newRow("zwei Endrunden") << Aenderung([](Veranstaltung &, Turnier &t) { t.runden.push_back(t.runden.back()); }) << QStringList{"Das Turnier hat mehr als eine Endrunde. Die Schnittstelle der WDSF kennt nur eine."} << QStringList{"1"};
        QTest::newRow("nur Kreuzsummen") << Aenderung([](Veranstaltung &, Turnier &t) {
            Runde &r = t.runden[0];
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.kreuzsummen = {25, 25, 25, 25, 25, 25, 5, 5, 5};
        }) << QStringList{"Vorrunde: Es sind nur Kreuzsummen erfasst. Die WDSF verlangt die Kreuze jedes Wertungsrichters."} << QStringList{};
        QTest::newRow("mehr als neun Runden") << Aenderung([](Veranstaltung &, Turnier &t) {
            Runde r = t.runden[0];
            r.art = Rundenart::Zwischenrunde;
            r.schnitt = r.zuQualifizieren = 9;
            t.runden[0].schnitt = t.runden[0].zuQualifizieren = 9;
            t.runden.insert(t.runden.begin() + 1, 9, r);
        }) << QStringList{"Das Turnier hat mehr als neun Runden vor der Endrunde. Die WDSF kennt dafür keinen Namen."} << QStringList{"1", "2", "3", "4", "5", "6", "7", "8", "9"};
        QTest::newRow("ungewertet") << Aenderung([](Veranstaltung &, Turnier &t) {
            t.runden[0].erfassteZettel.clear();
            for (auto &tanz : t.runden[0].wertungen)
                for (auto &zeile : tanz)
                    std::ranges::fill(zeile, 0);
        }) << QStringList{"Es gibt noch keine vollständig gewertete Runde."} << QStringList{};
        QTest::newRow("alles zugleich") << Aenderung([](Veranstaltung &v, Turnier &t) {
            v.titel = "Test: Probe";
            t.taenze[1] = "Salsa";
            t.taenze[3] = "Mambo";
            std::erase_if(t.wdsfZuordnung.offizielle, [](const WdsfOffizielleneintrag &e) { return e.id == 101 || e.id == 103; });
            findeMeldung(t, 12)->wdsfTeilnehmer = 0;
            findeMeldung(t, 14)->wdsfTeilnehmer = 200;
        }) << QStringList{"Testveranstaltung: Es wird nichts an die WDSF gesendet.",
            "Den Tanz „Salsa“ kann das Programm keinem Namen der WDSF zuordnen.",
            "Den Tanz „Mambo“ kann das Programm keinem Namen der WDSF zuordnen.",
            "Wertungsrichter B Richter 1 ist bei der WDSF für diesen Wettbewerb nicht gemeldet oder noch nicht zugeordnet.",
            "Wertungsrichter D Richter 3 ist bei der WDSF für diesen Wettbewerb nicht gemeldet oder noch nicht zugeordnet.",
            "12 Herr Nummer1 / Dame Nummer1 hat bei der WDSF keine Kennung in diesem Wettbewerb. Bitte dort melden und die Startliste neu übernehmen.",
            "14 Herr Nummer3 / Dame Nummer3 teilt sich die Kennung der WDSF mit einem anderen Starter. Bitte die Startliste neu übernehmen."} << beide;
    }
    void uploadHindernisse()
    {
        QFETCH(const std::function<void(Veranstaltung &, Turnier &)>, aendere);
        QFETCH(const QStringList, hindernisse);
        QFETCH(const QStringList, runden);
        WdsfWettbewerbsdaten d = nachRundeEins(5);
        endrunde(d, {0, 1, 2, 3, 4, 5});
        Veranstaltung v = ausDaten(d);
        QCOMPARE(v.turniere[0].runden.size(), size_t(2));
        QVERIFY(planeWdsfUpload(v, v.turniere[0]).moeglich());
        aendere(v, v.turniere[0]);
        const WdsfUploadplan plan = planeWdsfUpload(v, v.turniere[0]);
        GLEICH(plan.hindernisse, hindernisse);
        GLEICH(plan.runden, runden);
        QVERIFY(plan.teilnehmer.isEmpty() && plan.schritte.isEmpty());
    }

    // Absolute Wertung 3.0: ein Solotanz, ein ausgefallener Wertungsrichter, ein Abzug mit und ohne Chairperson, ein Ausfall.
    void uploadAbsoluteWertung()
    {
        WdsfWettbewerbsdaten d = wettbewerb(6, 10);
        d.offizielle << offizieller(99, "Chairperson", QStringLiteral("Carla Chair"));
        runde(d, "F", alle(6), [](int i, int ti, int k) {
            const double x = 9.5 - 0.5 * i;
            QMap<QString, double> w{{k % 2 ? "mm" : "tq", x}};
            if (ti == 0)
                w.insert(k % 2 ? "cp" : "ps", x - 0.25);
            return std::optional(absolut("onScale3", w));
        }, [](WdsfRunde &r) {
            r.maxAbweichung = 1.2;
            for (int ti = 1; ti < 5; ++ti)
                r.taenze[ti].gruppentanz = true;
        });
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QVERIFY(t.runden.size() == 1 && istAjsRunde(t.runden[0]));
        setzeAjsAusgefallen(t.runden[0].ajs, t.wertungsrichterIds[3], true);
        setzeAjsAbzug(t.runden[0].ajs, 1, 11, 500, "Probe");
        t.runden[0].ausfaelle.push_back({16, 3, Ausfallart::Aufgabe, false, {}});
        WdsfUploadplan plan = planeWdsfUpload(v, t);
        GLEICH(plan.hindernisse, QStringList{});
        GLEICH(plan.hinweise, (QStringList{"Wertungsrichter D Richter 3 ist ohne Ersatz ausgefallen und bleibt bei der WDSF gemeldet. Bei absoluter Wertung geht für ihn 0 („nicht gewertet“) hinaus, in Kreuzrunden kein Kreuz, in der Endrunde kein Platz. Ob die WDSF das annimmt, ist nicht bestätigt.",
            "Abzüge der Chairperson gehen als eigene Wertung mit ihrer Kennung mit. Bitte auf der Seite der WDSF nachsehen.",
            "16 Herr Nummer5 / Dame Nummer5 ist in Runde F ausgefallen; für die Tänze ab dann werden keine Wertungen gesendet."}));
        GLEICH(plan.schritte, (QStringList{"11 Herr Nummer0 / Dame Nummer0: Platz 1, Runden F",
            "12 Herr Nummer1 / Dame Nummer1: Platz 2, Runden F",
            "13 Herr Nummer2 / Dame Nummer2: Platz 3, Runden F",
            "14 Herr Nummer3 / Dame Nummer3: Platz 4, Runden F",
            "15 Herr Nummer4 / Dame Nummer4: Platz 5, Runden F",
            "16 Herr Nummer5 / Dame Nummer5: Platz 6, Runden F"}));
        GLEICH(teilnehmertext(plan.teilnehmer[0]), (QStringList{"200 Art 0 Wettbewerb 4711 Nr. 11 Present Platz 1",
            "Runde F Toleranz 1.2 weiter 0 Kreuze 0",
            "SAMBA: 100 onScale3 ps=9.25 tq=9.5, 101 onScale3 cp=9.25 mm=9.5, 102 onScale3 ps=9.25 tq=9.5, 103 onScale3 cp=0 mm=0, 104 onScale3 ps=9.25 tq=9.5, 105 onScale3 cp=9.25 mm=9.5, 106 onScale3 ps=9.25 tq=9.5, 107 onScale3 cp=9.25 mm=9.5, 108 onScale3 ps=9.25 tq=9.5, 109 onScale3 cp=9.25 mm=9.5",
            "CHA CHA CHA (Gruppe): 100 onScale3 tq=9.5, 101 onScale3 mm=9.5, 102 onScale3 tq=9.5, 103 onScale3 mm=0, 104 onScale3 tq=9.5, 105 onScale3 mm=9.5, 106 onScale3 tq=9.5, 107 onScale3 mm=9.5, 108 onScale3 tq=9.5, 109 onScale3 mm=9.5, 99 onScale3 reduction=0.5",
            "RUMBA (Gruppe): 100 onScale3 tq=9.5, 101 onScale3 mm=9.5, 102 onScale3 tq=9.5, 103 onScale3 mm=0, 104 onScale3 tq=9.5, 105 onScale3 mm=9.5, 106 onScale3 tq=9.5, 107 onScale3 mm=9.5, 108 onScale3 tq=9.5, 109 onScale3 mm=9.5",
            "PASO DOBLE (Gruppe): 100 onScale3 tq=9.5, 101 onScale3 mm=9.5, 102 onScale3 tq=9.5, 103 onScale3 mm=0, 104 onScale3 tq=9.5, 105 onScale3 mm=9.5, 106 onScale3 tq=9.5, 107 onScale3 mm=9.5, 108 onScale3 tq=9.5, 109 onScale3 mm=9.5",
            "JIVE (Gruppe): 100 onScale3 tq=9.5, 101 onScale3 mm=9.5, 102 onScale3 tq=9.5, 103 onScale3 mm=0, 104 onScale3 tq=9.5, 105 onScale3 mm=9.5, 106 onScale3 tq=9.5, 107 onScale3 mm=9.5, 108 onScale3 tq=9.5, 109 onScale3 mm=9.5"}));
        GLEICH(teilnehmertext(plan.teilnehmer[5]), (QStringList{"205 Art 0 Wettbewerb 4711 Nr. 16 Present Platz 6",
            "Runde F Toleranz 1.2 weiter 0 Kreuze 0",
            "SAMBA: 100 onScale3 ps=6.75 tq=7, 101 onScale3 cp=6.75 mm=7, 102 onScale3 ps=6.75 tq=7, 103 onScale3 cp=0 mm=0, 104 onScale3 ps=6.75 tq=7, 105 onScale3 cp=6.75 mm=7, 106 onScale3 ps=6.75 tq=7, 107 onScale3 cp=6.75 mm=7, 108 onScale3 ps=6.75 tq=7, 109 onScale3 cp=6.75 mm=7",
            "CHA CHA CHA (Gruppe): 100 onScale3 tq=7, 101 onScale3 mm=7, 102 onScale3 tq=7, 103 onScale3 mm=0, 104 onScale3 tq=7, 105 onScale3 mm=7, 106 onScale3 tq=7, 107 onScale3 mm=7, 108 onScale3 tq=7, 109 onScale3 mm=7",
            "RUMBA (Gruppe): 100 onScale3 tq=7, 101 onScale3 mm=7, 102 onScale3 tq=7, 103 onScale3 mm=0, 104 onScale3 tq=7, 105 onScale3 mm=7, 106 onScale3 tq=7, 107 onScale3 mm=7, 108 onScale3 tq=7, 109 onScale3 mm=7",
            "PASO DOBLE (Gruppe): ",
            "JIVE (Gruppe): "}));
        // Ohne zugeordnete Chairperson und mit einer unbekannten Komponente: zwei Hindernisse in der Reihenfolge der Tänze.
        t.rollen.chairmanId = 0;
        t.runden[0].ajs.regeln.komponenten.front().kuerzel = "XX";
        plan = planeWdsfUpload(v, t);
        GLEICH(plan.hindernisse, (QStringList{"Die Komponente „XX“ der absoluten Wertung kann das Programm der WDSF nicht zuordnen.",
            "Endrunde: Es gibt Abzüge der Chairperson, sie ist aber keinem Offiziellen der WDSF zugeordnet."}));
        GLEICH(plan.hinweise, (QStringList{"Wertungsrichter D Richter 3 ist ohne Ersatz ausgefallen und bleibt bei der WDSF gemeldet. Bei absoluter Wertung geht für ihn 0 („nicht gewertet“) hinaus, in Kreuzrunden kein Kreuz, in der Endrunde kein Platz. Ob die WDSF das annimmt, ist nicht bestätigt.",
            "Abzüge der Chairperson gehen als eigene Wertung mit ihrer Kennung mit. Bitte auf der Seite der WDSF nachsehen.",
            "16 Herr Nummer5 / Dame Nummer5 ist in Runde F ausgefallen; für die Tänze ab dann werden keine Wertungen gesendet."}));
        QVERIFY(plan.teilnehmer.isEmpty());
    }

    // --- Ergebnisse -----------------------------------------------------------------

private:
    struct Ergebnis {
        bool uebernommen = false;
        Veranstaltung v;
        WdsfImportbericht b;
        const Turnier &t() const { return v.turniere[0]; }
    };
    // Legt das Turnier ohne Runden an, übernimmt Offizielle und Startliste und ruft dann die Ergebnisse direkt auf.
    static Ergebnis ergebnisse(const WdsfWettbewerbsdaten &d, const std::string &jetzt = "2027-03-06T20:00:00",
                               const std::function<void(Ergebnis &, Regelwerk &)> &vorher = {})
    {
        WdsfWettbewerbsdaten leer = d;
        for (WdsfTeilnehmer &p : leer.teilnehmer)
            p.runden.clear();
        Ergebnis e;
        e.v = ausDaten(leer);
        uebernimmWdsfWettbewerb(e.v, e.v.turniere[0], leer, {}, e.b);
        e.b.hinweise.clear();
        Regelwerk regeln = regelnDesTurniers(e.v, e.v.turniere[0]);
        if (vorher)
            vorher(e, regeln);
        e.uebernommen = uebernimmWdsfErgebnisse(e.v, e.v.turniere[0], d, regeln, e.b, jetzt);
        return e;
    }

private slots:
    // Abbruch in Runde 2: Runde 1 bleibt, und der Abschluss danach läuft trotzdem.
    void ergebnisseAbbruchInRundeZwei_data()
    {
        QTest::addColumn<int>("fall");
        QTest::addColumn<QStringList>("hinweise");
        QTest::newRow("unbekannte Wertungsart") << 0 << QStringList{"Adult Latein: Runde F hat die Wertungsart „stars“, die das Programm nicht führt; ab hier nicht übernommen.",
            "Adult Latein: Kein vollständiges Endergebnis (die Endrunde ist nicht übernommen); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."};
        QTest::newRow("ein Starter") << 1 << QStringList{"Adult Latein: Runde F hat weniger als zwei Starter; ab hier nicht übernommen.",
            "Adult Latein: Kein vollständiges Endergebnis (die Endrunde ist nicht übernommen); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."};
        QTest::newRow("Richter nicht im Gericht") << 2 << QStringList{"Adult Latein: Runde F: Wertungen von Personen, die nicht im Wertungsgericht des Turniers stehen; ab hier nicht übernommen.",
            "Adult Latein: Kein vollständiges Endergebnis (die Endrunde ist nicht übernommen); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."};
        QTest::newRow("unbekannte absolute Wertung") << 3 << QStringList{"Adult Latein: Runde 1 mit 9 Startern steht, wie die WDSF sie führt (Ablauf „einzel“ nach WDSF Competition Rules 2027 kann nicht beginnen (für dieses Regelwerk noch nicht umgesetzt): wertungen.ajs: absolute Wertung ohne regeln.ajs kann die Engine in diesem Programmstand nicht ausführen.).",
            "Adult Latein: Runde F mit 6 Startern sieht der Rundenplan des Regelwerks so nicht vor; sie steht, wie die WDSF sie führt.",
            "Adult Latein: Runde F: Das Regelwerk des Turniers kennt die absolute Wertung „onScale3“ nicht; ab hier nicht übernommen.",
            "Adult Latein: Kein vollständiges Endergebnis (die Endrunde ist nicht übernommen); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."};
    }
    void ergebnisseAbbruchInRundeZwei()
    {
        QFETCH(const int, fall);
        QFETCH(const QStringList, hinweise);
        WdsfWettbewerbsdaten d = wettbewerb(9, 7);
        kreuze(d, "1", alle(9), [](int i) { return i < 6 ? 6 : 1; }); // G wertet erst in der Endrunde
        const QList<int> feld = fall == 1 ? QList<int>{0} : QList<int>{0, 1, 2, 3, 4, 5};
        runde(d, "F", feld, [&](int i, int, int) {
            WdsfWertung w = absolut(fall == 0 ? "stars" : fall == 3 ? "onScale3" : "final", {});
            if (fall == 3)
                w.komponenten = {{"tq", 9.0 - i}};
            else
                w.platz = i + 1;
            return std::optional(w);
        });
        const Ergebnis e = ergebnisse(d, "2027-03-06T20:00:00", [&](Ergebnis &x, Regelwerk &regeln) {
            if (fall == 2)
                x.v.turniere[0].wertungsrichterIds.pop_back();
            if (fall == 3) {
                regeln.regeln.ajs = {};
                regeln.regeln.ajsWeitere.clear();
            }
        });
        QVERIFY(e.uebernommen);
        GLEICH(e.b.hinweise, hinweise);
        QCOMPARE(e.t().runden.size(), size_t(1));
        QCOMPARE(e.b.runden, 1);
        QCOMPARE(e.b.ohneEndergebnis, QStringLiteral("die Endrunde ist nicht übernommen"));
        QCOMPARE(ablauftext(e.t()), QStringLiteral("Zustand 2 Schritt 3 Runde 0 Beginn „“"));
    }

    // Ein Paar mit Wertungen ist nicht gemeldet: nichts übernommen, auch die Anwesenheit bleibt.
    void ergebnisseNichtGemeldet()
    {
        WdsfWettbewerbsdaten d = nachRundeEins();
        const Ergebnis e = ergebnisse(d, "2027-03-06T20:00:00", [](Ergebnis &x, Regelwerk &) {
            x.b.starterZuTeilnehmer.remove(204);
            x.b.toleranzGenannt = {3};
        });
        QVERIFY(!e.uebernommen);
        QVERIFY(e.t().runden.empty());
        QVERIFY(std::ranges::all_of(e.t().meldungen, [](const Meldung &m) { return m.anwesenheit == Anwesenheit::Offen; }));
        GLEICH(e.b.hinweise, (QStringList{"Adult Latein: Paar 4 hat bei der WDSF Wertungen, ist im Turnier aber nicht gemeldet; ohne dieses Paar sind die Runden unvollständig. Ergebnisse nicht übernommen."}));
        GLEICH(berichtstext(e.b).mid(0, 2), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „Paar 4 ist hier nicht gemeldet“ Toleranz []"}));
        // Hat das Turnier schon Runden, bleibt auch der Bericht, wie er ist.
        const Ergebnis f = ergebnisse(d, "2027-03-06T20:00:00", [](Ergebnis &x, Regelwerk &) {
            x.v.turniere[0].runden.push_back({});
            x.b.toleranzGenannt = {3};
        });
        QVERIFY(!f.uebernommen);
        GLEICH(f.b.hinweise, (QStringList{"Adult Latein: Das Turnier hat schon Runden; die Ergebnisse der WDSF wurden nicht übernommen."}));
        GLEICH(berichtstext(f.b).mid(0, 2), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz [3]"}));
    }

    // Kreuze mit fremdem Tanz und unbekanntem Wertungsrichter, abweichendes Feld, Endrunde mit anderen Plätzen.
    void ergebnisseKreuzeUndPlaetze()
    {
        WdsfWettbewerbsdaten d = nachRundeEins();
        endrunde(d, {3, 0, 1, 2, 4, 6}); // die WDSF führt Nr. 17 statt Nr. 16
        for (WdsfTeilnehmer &p : d.teilnehmer)
            p.runden[0].taenze[2].name = QStringLiteral("SALSA");
        d.teilnehmer[0].runden[0].taenze[0].wertungen[0].wertungsrichter = 999;
        d.teilnehmer[4].platz = 6;
        d.teilnehmer[6].platz = 5;
        d.teilnehmer[5].platz = d.teilnehmer[7].platz = d.teilnehmer[8].platz = 7;
        const Ergebnis e = ergebnisse(d, "2027-03-07T09:00:00");
        QVERIFY(e.uebernommen);
        GLEICH(e.b.hinweise, (QStringList{"Adult Latein: Runde 1: Die WDSF nennt Wertungen von 1 Wertungsrichter(n), die nicht in ihrer Liste der Offiziellen stehen; diese Wertungen fehlen, das Ergebnis kann abweichen.",
            "Adult Latein: Runde 1: Tänze der WDSF, die das Turnier nicht hat: SALSA.",
            "Adult Latein: Runde F: Das Starterfeld der WDSF (6) weicht von dem ab, das das Programm errechnet (6); es gilt das der WDSF.",
            "Adult Latein: Plätze weichen von der WDSF ab bei Startnummer 15 (WDSF 6, Programm 5.), 17 (WDSF 5, Programm 6.), 18 (WDSF 7, Programm 8.–9.), 19 (WDSF 7, Programm 8.–9.)."}));
        GLEICH(berichtstext(e.b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 2 roh 0 abgeschlossen 1 Plätze 5/9 ohne Ende „“ nicht zugeordnet „Wertungsrichter fehlen in der Liste der Offiziellen“ Toleranz []",
            "Starter 200:1 201:2 202:3 203:4 204:5 205:6 206:7 207:8 208:9",
            "Richter 100:1 101:2 102:3 103:4 104:5 105:6 106:7"}));
        GLEICH(rundentext(e.t()), (QStringList{"Art 0 „“ Feld 11 12 13 14 15 16 17 18 19 | Ziel 6 Schnitt 6 behalten [] Tänze [Samba,Cha-Cha-Cha,Paso Doble,Jive] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  1× 0 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "  3× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "Art 2 „“ Feld 11 12 13 14 15 17 | Ziel 0 Schnitt 0 behalten [11 12 13 14 15 16] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 2 2 2 2 2 2 2/3 3 3 3 3 3 3/4 4 4 4 4 4 4/1 1 1 1 1 1 1/5 5 5 5 5 5 5/6 6 6 6 6 6 6"}));
        GLEICH(meldungstext(e.t()), (QStringList{"1 Nr. 11 Status 0 Anwesenheit 1 gesetzt 0 WDSF 200",
            "2 Nr. 12 Status 0 Anwesenheit 1 gesetzt 0 WDSF 201",
            "3 Nr. 13 Status 0 Anwesenheit 1 gesetzt 0 WDSF 202",
            "4 Nr. 14 Status 0 Anwesenheit 1 gesetzt 0 WDSF 203",
            "5 Nr. 15 Status 0 Anwesenheit 1 gesetzt 0 WDSF 204",
            "6 Nr. 16 Status 0 Anwesenheit 1 gesetzt 0 WDSF 205",
            "7 Nr. 17 Status 0 Anwesenheit 1 gesetzt 0 WDSF 206",
            "8 Nr. 18 Status 0 Anwesenheit 1 gesetzt 0 WDSF 207",
            "9 Nr. 19 Status 0 Anwesenheit 1 gesetzt 0 WDSF 208"}));
        QCOMPARE(ablauftext(e.t()), QStringLiteral("Zustand 3 Schritt 6 Runde 1 Beginn „“"));
    }

    // Freilos in Runde 1, danach eine Redance, mit der die Übernahme endet.
    void ergebnisseBisZurRedance()
    {
        WdsfWettbewerbsdaten d = wettbewerb(9, 3);
        kreuze(d, "R", alle(9), [](int i) { return i < 6 ? 3 : 1; }); // kommt vor Runde 1 an
        kreuze(d, "1", alle(9), [](int i) { return i < 3 ? 3 : 1; });
        const auto gesetzt = [&](int i, int r) {
            for (WdsfTanz &tanz : d.teilnehmer[i].runden[r].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.gesetzt = true;
        };
        gesetzt(0, 1);
        for (int i = 0; i < 3; ++i)
            gesetzt(i, 0);
        const Ergebnis e = ergebnisse(d);
        QVERIFY(e.uebernommen);
        GLEICH(e.b.hinweise, (QStringList{"Adult Latein: Runde R mit 6 Startern steht, wie die WDSF sie führt (Redance).",
            "Adult Latein: Die letzte übernommene Runde ist eine Redance. Das Regelwerk im Programm führt keine Redance mehr; das Feld der nächsten Runde (Gesetzte, direkt Qualifizierte und Qualifizierte der Redance) bitte von Hand prüfen."}));
        GLEICH(berichtstext(e.b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 2 roh 1 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 200:1 201:2 202:3 203:4 204:5 205:6 206:7 207:8 208:9",
            "Richter 100:1 101:2 102:3"}));
        GLEICH(rundentext(e.t()), (QStringList{"Art 0 „“ Feld 12 13 14 15 16 17 18 19 | Ziel 2 Schnitt 2 behalten [] Tänze [] Gericht [] Zettel [1 2 3]",
            "  5× 1 1 1/1 1 1/1 0 0/1 0 0/1 0 0/1 0 0/1 0 0/1 0 0",
            "Art 1 „Redance“ Feld 14 15 16 17 18 19 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3]",
            "  5× 1 1 1/1 1 1/1 1 1/1 0 0/1 0 0/1 0 0"}));
        GLEICH(meldungstext(e.t()), (QStringList{"1 Nr. 11 Status 0 Anwesenheit 1 gesetzt 2 WDSF 200",
            "2 Nr. 12 Status 0 Anwesenheit 1 gesetzt 0 WDSF 201",
            "3 Nr. 13 Status 0 Anwesenheit 1 gesetzt 0 WDSF 202",
            "4 Nr. 14 Status 0 Anwesenheit 1 gesetzt 0 WDSF 203",
            "5 Nr. 15 Status 0 Anwesenheit 1 gesetzt 0 WDSF 204",
            "6 Nr. 16 Status 0 Anwesenheit 1 gesetzt 0 WDSF 205",
            "7 Nr. 17 Status 0 Anwesenheit 1 gesetzt 0 WDSF 206",
            "8 Nr. 18 Status 0 Anwesenheit 1 gesetzt 0 WDSF 207",
            "9 Nr. 19 Status 0 Anwesenheit 1 gesetzt 0 WDSF 208"}));
        QCOMPARE(ablauftext(e.t()), QStringLiteral("Zustand 2 Schritt 3 Runde 1 Beginn „2027-03-06T20:00:00“"));
    }

    // Absolute Wertung 3.0: Abzug, dann „nicht auswertbar“, dann der fremde Tanz; einer nur mit Nullen.
    void ergebnisseAbsoluteWertung()
    {
        WdsfWettbewerbsdaten d = wettbewerb(3, 4);
        runde(d, "F", alle(3), [](int i, int ti, int k) {
            const double x = k == 3 ? 0 : 9 - i;
            QMap<QString, double> w{{k % 2 ? "mm" : "tq", x}};
            if (ti == 0)
                w.insert(k % 2 ? "cp" : "ps", k == 3 ? 0 : x - 0.25);
            return std::optional(absolut("onScale3", w));
        }, [](WdsfRunde &r) {
            r.maxAbweichung = 1.2;
            for (int ti = 1; ti < 5; ++ti)
                r.taenze[ti].gruppentanz = true;
            r.taenze[4].name = QStringLiteral("SALSA");
        });
        d.teilnehmer[1].runden[0].taenze[2].wertungen[0].komponenten.insert("reduction", 0.5);
        const Ergebnis e = ergebnisse(d);
        QVERIFY(e.uebernommen);
        GLEICH(e.b.hinweise, (QStringList{"Adult Latein: Runde F: Abzüge der Chairperson übernommen; bitte prüfen.",
            "Adult Latein: Runde F: Die absolute Wertung ist im Programm noch nicht auswertbar (4 Wertungsrichter zugeordnet; AJS 3.0 sieht 8, 10 oder 12 vor.).",
            "Adult Latein: Runde F: Tänze der WDSF, die das Turnier nicht hat: SALSA.",
            "Adult Latein: Kein vollständiges Endergebnis (4 Wertungsrichter zugeordnet; AJS 3.0 sieht 8, 10 oder 12 vor.); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."}));
        GLEICH(berichtstext(e.b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 1 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „4 Wertungsrichter zugeordnet; AJS 3.0 sieht 8, 10 oder 12 vor.“ nicht zugeordnet „“ Toleranz [0]",
            "Starter 200:1 201:2 202:3",
            "Richter 100:1 101:2 102:3 103:4"}));
        GLEICH(rundentext(e.t()), (QStringList{"Art 2 „“ Feld 11 12 13 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4]",
            "  AJS 3.0 Toleranz 120 Kriterien 0 Gruppen [1 3/2 4] Tänze SGGGG ausgefallen [4] Abzüge [2/12=500 von der WDSF übernommen]",
            "  1× 11/1=900,875,-1,-1 11/2=900,875,-1,-1 11/3=900,875,-1,-1 12/1=800,775,-1,-1 12/2=800,775,-1,-1 12/3=800,775,-1,-1 13/1=700,675,-1,-1 13/2=700,675,-1,-1 13/3=700,675,-1,-1",
            "  3× 11/1=900,-1,-1,-1 11/2=900,-1,-1,-1 11/3=900,-1,-1,-1 12/1=800,-1,-1,-1 12/2=800,-1,-1,-1 12/3=800,-1,-1,-1 13/1=700,-1,-1,-1 13/2=700,-1,-1,-1 13/3=700,-1,-1,-1",
            "  1× "}));
        QCOMPARE(ablauftext(e.t()), QStringLiteral("Zustand 2 Schritt 3 Runde 0 Beginn „“"));
    }

    // AJS 24: vier verschiedene Komponenten im Gruppentanz, ein Solotanz, ein Wertungsrichter nur mit Nullen, ein fremder Tanz.
    void ergebnisseAjs24()
    {
        WdsfWettbewerbsdaten d = wettbewerb(3, 3);
        runde(d, "F", alle(3), [](int i, int, int k) {
            const double x = 9 - i;
            return std::optional(k == 2 ? absolut("onScaleSkating", {{"tq", 0}, {"mm", 0}, {"ps", 0}, {"cp", 0}})
                                        : absolut("onScaleSkating", {{"tq", x}, {"mm", x - 0.1}, {"ps", x - 0.2}, {"cp", x - 0.3}}));
        }, [](WdsfRunde &r) {
            for (int ti = 1; ti < 5; ++ti)
                r.taenze[ti].gruppentanz = true;
            r.taenze[4].name = QStringLiteral("SALSA");
        });
        const Ergebnis e = ergebnisse(d);
        QVERIFY(e.uebernommen);
        GLEICH(e.b.hinweise, (QStringList{"Adult Latein: Runde F: Die absolute Wertung ist im Programm noch nicht auswertbar (6 Wertung(en) fehlen (zuerst Tanz 5, Paar 11). Eine fehlende Wertung zählt nicht als 0: nachtragen oder den Wertungsrichter für diese Runde als ausgefallen markieren.).",
            "Adult Latein: Runde F: Tänze der WDSF, die das Turnier nicht hat: SALSA.",
            "Adult Latein: Kein vollständiges Endergebnis (6 Wertung(en) fehlen (zuerst Tanz 5, Paar 11). Eine fehlende Wertung zählt nicht als 0: nachtragen oder den Wertungsrichter für diese Runde als ausgefallen markieren.); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."}));
        GLEICH(berichtstext(e.b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 1 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „6 Wertung(en) fehlen (zuerst Tanz 5, Paar 11). Eine fehlende Wertung zählt nicht als 0: nachtragen oder den Wertungsrichter für diese Runde als ausgefallen markieren.“ nicht zugeordnet „“ Toleranz []",
            "Starter 200:1 201:2 202:3",
            "Richter 100:1 101:2 102:3"}));
        GLEICH(rundentext(e.t()), (QStringList{"Art 2 „“ Feld 11 12 13 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3]",
            "  AJS 24 Toleranz 0 Kriterien 4 Gruppen [1 2 3] Tänze SGGGG ausgefallen [3] Abzüge []",
            "  4× 11/1=900,890,880,870 11/2=900,890,880,870 12/1=800,790,780,770 12/2=800,790,780,770 13/1=700,690,680,670 13/2=700,690,680,670",
            "  1× "}));
        QCOMPARE(ablauftext(e.t()), QStringLiteral("Zustand 2 Schritt 3 Runde 0 Beginn „“"));
    }

    // Der Turniertag endet am Folgetag um 6 Uhr.
    void ergebnisseTurniertagEndetUmSechs()
    {
        WdsfWettbewerbsdaten d = nachRundeEins();
        endrunde(d, {3, 0, 1, 2, 4, 5});
        for (const auto &[jetzt, zustand, anzahl] : {std::tuple("2027-03-07T05:59:59", Ablaufzustand::Laeuft, 0), std::tuple("2027-03-07T06:00:00", Ablaufzustand::Abgeschlossen, 1)}) {
            const Ergebnis e = ergebnisse(d, jetzt);
            GLEICH(e.b.hinweise, QStringList{});
            QCOMPARE(e.t().ablauf.zustand, zustand);
            QCOMPARE(e.b.abgeschlossen, anzahl);
        }
        // Am Tag danach fehlt die Endrunde: Das Turnier bleibt offen.
        const Ergebnis e = ergebnisse(nachRundeEins(), "2027-03-07T06:00:00");
        GLEICH(e.b.hinweise, (QStringList{"Adult Latein: Kein vollständiges Endergebnis (die WDSF führt keine Endrunde); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen."}));
        QCOMPARE(ablauftext(e.t()), QStringLiteral("Zustand 2 Schritt 3 Runde 0 Beginn „2027-03-07T06:00:00“"));
    }

    // --- Offizielle und Startliste -----------------------------------------------------

private:
    struct Startliste {
        Veranstaltung v;
        WdsfWettbewerbsdaten d;
    };
    static int starter(Veranstaltung &v, int i, bool min = true)
    {
        Starter s;
        s.id = naechsteId(v.starter);
        s.partner = {"Herr", "Nummer" + std::to_string(i), {}, min ? std::to_string(10000300 + i) : std::string()};
        s.partnerin = {"Dame", "Nummer" + std::to_string(i), {}, min ? std::to_string(10000400 + i) : std::string()};
        v.starter.push_back(s);
        return s.id;
    }
    static Meldung &meldung(Turnier &t, int starterId, int nummer)
    {
        Meldung m;
        m.starterId = starterId;
        m.startnummer = nummer;
        t.meldungen.push_back(m);
        return t.meldungen.back();
    }
    // Turnier aus der ESV mit einer Turnierform, die das Regelwerk nicht führt; dazu ein zweites am selben Tag.
    static Startliste startliste()
    {
        Startliste l;
        for (int i = 1; i <= 2; ++i) {
            Turnier t;
            t.id = i;
            t.startgruppe = i == 1 ? "Adult" : "Youth";
            t.turnierart = "Latein";
            t.wettbewerbsart = "Einzel";
            t.turnierform = i == 1 ? "WDSF Erfunden" : "WDSF Open";
            t.datum = "2027-03-06";
            l.v.turniere.push_back(t);
        }
        Turnier &t = l.v.turniere[0];
        t.ausEsv = true;
        t.turnierNummer = "4711";
        l.d.wettbewerb.id = 4711;
        l.d.wettbewerb.name = QStringLiteral("Pro-Am Open");
        l.d.wettbewerb.disziplin = QStringLiteral("LATIN");
        l.d.wettbewerb.art = QStringLiteral("OPEN");
        l.d.offizielle = {offizieller(102, "Adjudicator", QStringLiteral("Cäsar"), QStringLiteral("aa")), offizieller(101, "Adjudicator", QStringLiteral("Berta"), QStringLiteral("B")),
                          offizieller(100, "Adjudicator", QStringLiteral("Anton"), QStringLiteral("A")), offizieller(99, "Chairman", QStringLiteral("Carla")),
                          offizieller(98, "DJ", QStringLiteral("Dora")), offizieller(97, "Scrutiny", QStringLiteral("Emil")), offizieller(96, "Invigilator", QStringLiteral("Frieda"))};
        l.v.wertungsrichter.push_back({1, "X", "Berta Bekannt", {}, "10000101"}); // ältere Datei: MIN als Verbands-ID
        return l;
    }

private slots:
    // Möglichst viele Hinweise in einem Lauf. Der zu den Startern ohne MIN steht vorn.
    void wettbewerbHinweise()
    {
        Startliste l = startliste();
        Veranstaltung &v = l.v;
        Turnier &t = v.turniere[0];
        meldung(t, starter(v, 1, false), 30);                                    // ohne MIN, bei der WDSF nicht wiederzufinden
        meldung(t, starter(v, 2), 12);                                           // tauscht mit 3
        meldung(t, starter(v, 3), 13);
        meldung(t, starter(v, 4), 14).anwesenheit = Anwesenheit::Anwesend;       // eingecheckt, Nummer steht fest
        meldung(t, starter(v, 6), 16);
        v.starter.back().partnerin.wdsfId.clear();                               // nur an einer Person erkannt
        meldung(t, starter(v, 7, false), 17);
        v.starter.back().ausEsv = true;
        v.starter.back().wdsfKennung = "rls-7";                                  // nur an der Kennung erkannt
        meldung(t, starter(v, 8), 18);
        meldung(t, starter(v, 9), 19);
        meldung(v.turniere[1], starter(v, 17), 50);                              // schon in einem anderen Turnier gemeldet
        Starter sperre;
        sperre.partner.wdsfId = "10000305";
        sperre.partnerin.wdsfId = "10000405";
        t.esvGesperrt.push_back(sperre);

        QList<WdsfTeilnehmer> &p = l.d.teilnehmer;
        p = {paar(2, 13), paar(3, 12), paar(4, 15), paar(5, 21), paar(6, 16), paar(7, 17), paar(8, 18), paar(9, 19), paar(10, 1200), paar(11, 30),
             paar(12, 22), paar(13, 23), paar(14, 24), paar(15, 25), paar(16, 26), paar(17, 51), paar(2, 13)};
        p[6].status = QStringLiteral("Withdrawn");
        p[7].status = QStringLiteral("Disqualified");
        p[10].status = QStringLiteral("Excused");
        p[11].status = QStringLiteral("Noshow");
        p[12].status = QStringLiteral("Withdrawn");
        p[13].art = WdsfTeilnehmerart::Team;
        p[14].athleten[0].min = 10000302; // derselbe Herr wie in Paar 2
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, t, l.d, {}, b, [](const QString &) { return QStringLiteral("GER"); });
        GLEICH(b.hinweise, (QStringList{"Adult Latein: Diese Starter haben im Programm keine MIN (Teams: keine WDSF-Kennung) und lassen sich nicht mit der Startliste der WDSF abgleichen: 30 Herr Nummer1 / Dame Nummer1. Stehen sie dort auch, sind sie danach doppelt: vorher MIN oder WDSF-Kennung eintragen.",
            "Die Turnierform „WDSF Erfunden“ führt das Regelwerk im Programm nicht. Die Zahl der Wertungsrichter wird dort nicht geprüft. Bitte die Turnierform in den Turnierdaten wählen.",
            "Adult Latein: Buchstaben bei der WDSF anders als im Programm (in Klammern): Berta B (X). Die Reihenfolge im Wertungsgericht ist die der WDSF.",
            "Adult Latein: Paar 4 hat bei der WDSF die Startnummer 15, im Programm 14; nicht geändert.",
            "Adult Latein: Paar 6 als derselbe Starter geführt wie Herr Nummer6 / Dame Nummer6, erkannt nur an einem Teil der Nummern; bitte prüfen.",
            "Adult Latein: Paar 7 ist nur an der WDSF-Kennung erkannt; die MIN bitte selbst eintragen.",
            "Adult Latein: Paar 8 ist laut WDSF zurückgezogen; die Meldung bleibt, bitte prüfen.",
            "Adult Latein: Paar 9 ist laut WDSF disqualifiziert; bitte prüfen.",
            "Adult Latein: Team „Paar 15“ nicht übernommen.",
            "Adult Latein: Paar 17 hat jetzt überall die Startnummer 51 der WDSF statt 50. Schon gedruckte Startnummer austauschen.",
            "Adult Latein: Startnummer 1200 von Paar 10 liegt über 999 und ist in WDSF-Turnieren nicht zulässig; das Paar hat die Nummer 52.",
            "Adult Latein: Startnummer 30 von Paar 11 ist schon vergeben; das Paar hat die Nummer 53.",
            "Adult Latein: Startnummern an die WDSF angeglichen: Paar 2 12 → 13; Paar 3 13 → 12. Schon gedruckte Startnummern austauschen.",
            "Adult Latein: Startsperre laut ESV, nicht aus der Startliste der WDSF gemeldet: Paar 5.",
            "Adult Latein: Laut Name ist „Pro-Am Open“ ein Teacher-and-Student- oder Pro-Am-Wettbewerb. Er läuft als gewöhnliches Paarturnier; bitte prüfen.",
            "Adult Latein: doppelt gemeldet (gleiche DTV-Nummer oder MIN), bitte prüfen: 13 Herr Nummer2 / Dame Nummer2 / 26 Herr Nummer16 / Dame Nummer16.",
            "Adult Latein: gemeldet, aber nicht in der Startliste der WDSF: 30 Herr Nummer1 / Dame Nummer1."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 6 Meldungen 7 WR neu 2 Offizielle neu 4 Nummern 3 ergänzt 8 Gericht 1",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 202:2 203:3 204:4 206:5 207:6 208:7 209:8 210:14 211:15 212:10 213:11 214:12 216:13 217:9",
            "Richter 100:2 101:1 102:3"}));
        GLEICH(meldungstext(t), (QStringList{"1 Nr. 30 Status 0 Anwesenheit 0 gesetzt 0 WDSF 0",
            "2 Nr. 13 Status 0 Anwesenheit 0 gesetzt 0 WDSF 202",
            "3 Nr. 12 Status 0 Anwesenheit 0 gesetzt 0 WDSF 203",
            "4 Nr. 14 Status 0 Anwesenheit 1 gesetzt 0 WDSF 204",
            "5 Nr. 16 Status 0 Anwesenheit 0 gesetzt 0 WDSF 206",
            "6 Nr. 17 Status 0 Anwesenheit 0 gesetzt 0 WDSF 207",
            "7 Nr. 18 Status 0 Anwesenheit 0 gesetzt 0 WDSF 208",
            "8 Nr. 19 Status 0 Anwesenheit 0 gesetzt 0 WDSF 209",
            "10 Nr. 22 Status 0 Anwesenheit 2 gesetzt 0 WDSF 212",
            "11 Nr. 23 Status 0 Anwesenheit 3 gesetzt 0 WDSF 213",
            "12 Nr. 24 Status 2 Anwesenheit 0 gesetzt 0 WDSF 214",
            "13 Nr. 26 Status 0 Anwesenheit 0 gesetzt 0 WDSF 216",
            "9 Nr. 51 Status 0 Anwesenheit 0 gesetzt 0 WDSF 217",
            "14 Nr. 52 Status 0 Anwesenheit 0 gesetzt 0 WDSF 210",
            "15 Nr. 53 Status 0 Anwesenheit 0 gesetzt 0 WDSF 211"}));
        GLEICH(starterabbild(v), (QStringList{"1 Art 0 Herr Nummer1 () / Dame Nummer1 () Team „“ Thema „“ Kennung „“ Nation „“",
            "2 Art 0 Herr Nummer2 (10000302) / Dame Nummer2 (10000402) Team „“ Thema „“ Kennung „rls-2“ Nation „GER“",
            "3 Art 0 Herr Nummer3 (10000303) / Dame Nummer3 (10000403) Team „“ Thema „“ Kennung „rls-3“ Nation „GER“",
            "4 Art 0 Herr Nummer4 (10000304) / Dame Nummer4 (10000404) Team „“ Thema „“ Kennung „rls-4“ Nation „GER“",
            "5 Art 0 Herr Nummer6 (10000306) / Dame Nummer6 (10000406) Team „“ Thema „“ Kennung „rls-6“ Nation „GER“",
            "6 Art 0 Herr Nummer7 () / Dame Nummer7 () Team „“ Thema „“ Kennung „rls-7“ Nation „GER“",
            "7 Art 0 Herr Nummer8 (10000308) / Dame Nummer8 (10000408) Team „“ Thema „“ Kennung „rls-8“ Nation „GER“",
            "8 Art 0 Herr Nummer9 (10000309) / Dame Nummer9 (10000409) Team „“ Thema „“ Kennung „rls-9“ Nation „GER“",
            "9 Art 0 Herr Nummer17 (10000317) / Dame Nummer17 (10000417) Team „“ Thema „“ Kennung „rls-17“ Nation „GER“",
            "10 Art 0 Herr Nummer12 (10000312) / Dame Nummer12 (10000412) Team „“ Thema „“ Kennung „rls-12“ Nation „GER“",
            "11 Art 0 Herr Nummer13 (10000313) / Dame Nummer13 (10000413) Team „“ Thema „“ Kennung „rls-13“ Nation „GER“",
            "12 Art 0 Herr Nummer14 (10000314) / Dame Nummer14 (10000414) Team „“ Thema „“ Kennung „rls-14“ Nation „GER“",
            "13 Art 0 Herr Nummer16 (10000302) / Dame Nummer16 (10000416) Team „“ Thema „“ Kennung „rls-16“ Nation „GER“",
            "14 Art 0 Herr Nummer10 (10000310) / Dame Nummer10 (10000410) Team „“ Thema „“ Kennung „rls-10“ Nation „GER“",
            "15 Art 0 Herr Nummer11 (10000311) / Dame Nummer11 (10000411) Team „“ Thema „“ Kennung „rls-11“ Nation „GER“"}));
        GLEICH(personalabbild(v, t), (QStringList{"WR 1 X Berta Bekannt MIN „“ Nation „GER“",
            "WR 2 A Anton MIN „10000100“ Nation „GER“",
            "WR 3 AA Cäsar MIN „10000102“ Nation „GER“",
            "Off 1 Chairperson Carla MIN „10000099“ Nation „GER“",
            "Off 2 DJ Dora MIN „10000098“ Nation „GER“",
            "Off 3 Protokoll Emil MIN „10000097“ Nation „GER“",
            "Off 4 Invigilator Frieda MIN „10000096“ Nation „GER“",
            "Gericht 2 1 3 | Chair 1 Musik 2 Protokoll 3",
            "Zuordnung 4711: 99:0/1 98:0/2 97:0/3 96:0/4 100:2/0 101:1/0 102:3/0"}));
        QCOMPARE(qs(t.wdsfNummer + "|" + t.turnierNummer + "|" + t.turnierform + "|" + t.startgruppe), QStringLiteral("4711||WDSF Erfunden|Adult"));

        // Der zweite Lauf in denselben Bericht nennt die Turnierform nicht noch einmal.
        b.hinweise = b.hinweise.filter(QStringLiteral("Turnierform"));
        QCOMPARE(b.hinweise.size(), 1);
        uebernimmWdsfWettbewerb(v, t, l.d, {}, b, [](const QString &) { return QStringLiteral("GER"); });
        GLEICH(b.hinweise, (QStringList{"Die Turnierform „WDSF Erfunden“ führt das Regelwerk im Programm nicht. Die Zahl der Wertungsrichter wird dort nicht geprüft. Bitte die Turnierform in den Turnierdaten wählen.",
            "Adult Latein: Buchstaben bei der WDSF anders als im Programm (in Klammern): Berta B (X). Die Reihenfolge im Wertungsgericht ist die der WDSF.",
            "Adult Latein: Paar 4 hat bei der WDSF die Startnummer 15, im Programm 14; nicht geändert.",
            "Adult Latein: Paar 7 ist nur an der WDSF-Kennung erkannt; die MIN bitte selbst eintragen.",
            "Adult Latein: Paar 8 ist laut WDSF zurückgezogen; die Meldung bleibt, bitte prüfen.",
            "Adult Latein: Paar 9 ist laut WDSF disqualifiziert; bitte prüfen.",
            "Adult Latein: Paar 10 hat bei der WDSF die Startnummer 1200, im Programm 52; nicht geändert.",
            "Adult Latein: Team „Paar 15“ nicht übernommen.",
            "Adult Latein: Paar 11 hat bei der WDSF die Startnummer 30, im Programm 53; nicht geändert.",
            "Adult Latein: Startsperre laut ESV, nicht aus der Startliste der WDSF gemeldet: Paar 5.",
            "Adult Latein: Laut Name ist „Pro-Am Open“ ein Teacher-and-Student- oder Pro-Am-Wettbewerb. Er läuft als gewöhnliches Paarturnier; bitte prüfen.",
            "Adult Latein: doppelt gemeldet (gleiche DTV-Nummer oder MIN), bitte prüfen: 13 Herr Nummer2 / Dame Nummer2 / 26 Herr Nummer16 / Dame Nummer16.",
            "Adult Latein: gemeldet, aber nicht in der Startliste der WDSF: 30 Herr Nummer1 / Dame Nummer1."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 6 Meldungen 7 WR neu 2 Offizielle neu 4 Nummern 3 ergänzt 8 Gericht 1",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 202:2 203:3 204:4 206:5 207:6 208:7 209:8 210:14 211:15 212:10 213:11 214:12 216:13 217:9",
            "Richter 100:2 101:1 102:3"}));
    }

    // Das Turnier läuft schon: Gericht, Chairperson, Meldungen und Nummern bleiben, der Bericht nennt die Abweichungen.
    void wettbewerbLaufendesTurnier()
    {
        Startliste l = startliste();
        Veranstaltung &v = l.v;
        Turnier &t = v.turniere[0];
        t.turnierform = "OT"; // nach den Regeln des DTV
        t.startgruppe = "Hgr.";
        t.startklasse = "S";
        t.zulassung = "DTV offen";
        v.funktionaere.push_back({5, "Chairperson", "Andere", {}, {}, "77"});
        t.rollen.chairmanId = 5;
        t.wertungsrichterIds = {1};
        meldung(t, starter(v, 2), 12);
        meldung(t, starter(v, 3), 13);
        Runde r;
        r.startnummern = {12, 13};
        t.runden.push_back(r);
        normalisiere(t);
        l.d.teilnehmer = {paar(2, 13), paar(4, 14), paar(5, 15)};
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, t, l.d, {}, b);
        GLEICH(b.hinweise, (QStringList{"Hgr. Latein: Das Turnier läuft weiter nach den Regeln des DTV, weil schon Runden angelegt sind oder es mit einem anderen kombiniert ist.",
            "Hgr. Latein: Das Turnier läuft schon; die Chairperson bleibt, wie sie ist (WDSF: Carla).",
            "Hgr. Latein: Das Turnier läuft schon; das Wertungsgericht bleibt, wie es ist. Die WDSF nennt: A Anton, B Berta, AA Cäsar.",
            "Hgr. Latein: Paar 2 hat bei der WDSF die Startnummer 13, im Programm 12; nicht geändert.",
            "Hgr. Latein: Das Turnier läuft schon; nicht nachgemeldet: Paar 4; Paar 5.",
            "Hgr. Latein: Laut Name ist „Pro-Am Open“ ein Teacher-and-Student- oder Pro-Am-Wettbewerb. Er läuft als gewöhnliches Paarturnier; bitte prüfen.",
            "Hgr. Latein: gemeldet, aber nicht in der Startliste der WDSF: 13 Herr Nummer3 / Dame Nummer3."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 4 Nummern 0 ergänzt 1 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 202:1",
            "Richter 101:1"}));
        GLEICH(meldungstext(t), (QStringList{"1 Nr. 12 Status 0 Anwesenheit 0 gesetzt 0 WDSF 202",
            "2 Nr. 13 Status 0 Anwesenheit 0 gesetzt 0 WDSF 0"}));
        GLEICH(personalabbild(v, t), (QStringList{"WR 1 X Berta Bekannt MIN „“ Nation „“",
            "Off 5 Chairperson Andere MIN „77“ Nation „“",
            "Off 6 Chairperson Carla MIN „10000099“ Nation „“",
            "Off 7 DJ Dora MIN „10000098“ Nation „“",
            "Off 8 Protokoll Emil MIN „10000097“ Nation „“",
            "Off 9 Invigilator Frieda MIN „10000096“ Nation „“",
            "Gericht 1 | Chair 5 Musik 7 Protokoll 8",
            "Zuordnung 4711: 99:0/6 98:0/7 97:0/8 96:0/9 101:1/0"}));
        // Nur Offizielle: Die Startliste und ihre Schlussberichte bleiben aus.
        b = {};
        WdsfUebernahme was;
        was.startliste = false;
        l.d.wettbewerb.disziplin = QStringLiteral("STANDARD"); // falsche WDSF-Nummer
        uebernimmWdsfWettbewerb(v, t, l.d, was, b);
        GLEICH(b.hinweise, (QStringList{"Hgr. Latein: Der Wettbewerb 4711 der WDSF ist „Pro-Am Open“. Bitte die WDSF-Nummer prüfen.",
            "Hgr. Latein: Das Turnier läuft schon; die Chairperson bleibt, wie sie ist (WDSF: Carla).",
            "Hgr. Latein: Das Turnier läuft schon; das Wertungsgericht bleibt, wie es ist. Die WDSF nennt: A Anton, B Berta, AA Cäsar."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter ",
            "Richter 101:1"}));
    }

    // Aus der ESV mit Turnierform des DTV: Form und Startgruppe kommen von der WDSF, die Zulassung bleibt; der Name im Hinweis bleibt der alte.
    void wettbewerbStelltAufWdsfUm()
    {
        Startliste l = startliste();
        Veranstaltung &v = l.v;
        Turnier &t = v.turniere[0];
        t.turnierform = "OT";
        t.startgruppe = "Hgr.";
        t.startklasse = "S";
        t.zulassung = "DTV offen";
        l.d.wettbewerb.altersgruppe = QStringLiteral("YOUTH");
        meldung(t, starter(v, 1), 11).wdsfTeilnehmer = 999; // Kennung eines anderen Wettbewerbs
        t.wdsfZuordnung = {4700, {{1, 2, 3}}};
        l.d.offizielle.clear();
        l.d.teilnehmer = {paar(2, 11)};
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, t, l.d, {}, b);
        QCOMPARE(qs(t.turnierform + "|" + t.startgruppe + "|" + t.zulassung), QStringLiteral("WDSF Open|Youth|DTV offen"));
        GLEICH(b.hinweise, (QStringList{"Hgr. Latein: Startnummer 11 von Paar 2 ist schon vergeben; das Paar hat die Nummer 12.",
            "Hgr. Latein: Laut Name ist „Pro-Am Open“ ein Teacher-and-Student- oder Pro-Am-Wettbewerb. Er läuft als gewöhnliches Paarturnier; bitte prüfen.",
            "Hgr. Latein: gemeldet, aber nicht in der Startliste der WDSF: 11 Herr Nummer1 / Dame Nummer1."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 1 Meldungen 1 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 202:2",
            "Richter "}));
        GLEICH(meldungstext(t), (QStringList{"1 Nr. 11 Status 0 Anwesenheit 0 gesetzt 0 WDSF 0",
            "2 Nr. 12 Status 0 Anwesenheit 0 gesetzt 0 WDSF 202"}));
        GLEICH(personalabbild(v, t), (QStringList{"WR 1 X Berta Bekannt MIN „“ Nation „“",
            "Gericht  | Chair 0 Musik  Protokoll ",
            "Zuordnung 4711: "}));
    }

    // Teams: Mitglieder aus Meldung oder Teamabruf, ergänzt statt doppelt; ein Paar gehört hier nicht hin.
    void wettbewerbTeams()
    {
        Startliste l = startliste();
        Veranstaltung &v = l.v;
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = "Formation";
        t.turnierform = "WDSF WM";
        t.taenze = {"Vortrag"};
        l.d.wettbewerb.disziplin = QStringLiteral("FORMATION LATIN");
        l.d.offizielle.clear();
        WdsfTeilnehmer eins = paar(1, 5);
        eins.art = WdsfTeilnehmerart::Team;
        eins.name = QStringLiteral("Team Eins");
        eins.auftrittsname = QStringLiteral("Phoenix");
        eins.land = QStringLiteral("Germany");
        eins.mitglieder = {{10000301, QStringLiteral("egal"), QStringLiteral("Austria"), {}, QStringLiteral("Male"), {}, {}}};
        WdsfTeilnehmer zwei = eins;
        zwei.id = 202;
        zwei.startnummer = 6;
        zwei.paarId = QStringLiteral("zwei");
        zwei.name = QStringLiteral("Team Zwei");
        zwei.athleten.clear();
        zwei.mitglieder = {{10000501, QStringLiteral("Muster, Max"), QStringLiteral("Germany"), {}, QStringLiteral("Male"), QStringLiteral("Active"), {}},
                           {10000502, QStringLiteral("Eva Maria Muster"), QStringLiteral("Germany"), {}, QStringLiteral("Female"), QStringLiteral("active"), {}},
                           {10000503, QStringLiteral("Weg"), {}, {}, {}, QStringLiteral("Retired"), {}},
                           {0, QStringLiteral("Ohne"), {}, {}, QStringLiteral("x"), {}, {}}};
        l.d.teilnehmer = {eins, zwei, paar(3, 7)};
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, t, l.d, {}, b);
        GLEICH(b.hinweise, (QStringList{"Adult Latein: „Paar 3“ ist kein Team und wurde nicht übernommen."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 2 Meldungen 2 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 201:1 202:2",
            "Richter "}));
        GLEICH(starterabbild(v), (QStringList{"1 Art 2   () /   () Team „Team Eins“ Thema „Phoenix“ Kennung „rls-1“ Nation „Germany“ + Herr Nummer1 (10000301) m Austria + Dame Nummer1 (10000401)  ",
            "2 Art 2   () /   () Team „Team Zwei“ Thema „Phoenix“ Kennung „zwei“ Nation „Germany“ + Max Muster (10000501) m Germany + Eva Maria Muster (10000502) w Germany"}));
        // Zweiter Lauf: ein Mitglied mehr, eines mit nachgereichtem Geschlecht; wer keine MIN hat, kommt nicht doppelt.
        l.d.teilnehmer[0].mitglieder << WdsfTeammitglied{10000401, {}, {}, {}, QStringLiteral("Woman"), {}, {}};
        l.d.teilnehmer[1].mitglieder << WdsfTeammitglied{10000504, QStringLiteral("Neu, Nele"), {}, {}, {}, {}, {}};
        b = {};
        uebernimmWdsfWettbewerb(v, t, l.d, {}, b);
        GLEICH(b.hinweise, (QStringList{"Adult Latein: „Paar 3“ ist kein Team und wurde nicht übernommen."}));
        GLEICH(berichtstext(b), (QStringList{"Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 2 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "Starter 201:1 202:2",
            "Richter "}));
        GLEICH(starterabbild(v), (QStringList{"1 Art 2   () /   () Team „Team Eins“ Thema „Phoenix“ Kennung „rls-1“ Nation „Germany“ + Herr Nummer1 (10000301) m Austria + Dame Nummer1 (10000401) w ",
            "2 Art 2   () /   () Team „Team Zwei“ Thema „Phoenix“ Kennung „zwei“ Nation „Germany“ + Max Muster (10000501) m Germany + Eva Maria Muster (10000502) w Germany + Nele Neu (10000504)  "}));
    }

    // Lizenzprüfung gegen den vollständigen Bestand: je Meldung ein Mangel, dazu Wertungsrichter, Chairperson und DJ.
    void lizenzen()
    {
        WdsfWettbewerbsdaten d = wettbewerb(11, 3);
        d.offizielle << offizieller(90, "Chairman", QStringLiteral("Chair")) << offizieller(91, "DJ", QStringLiteral("Musik"));
        Veranstaltung v = ausDaten(d);
        WdsfBestand b;
        const QDate vorher(2027, 3, 5), danach(2027, 4, 1);
        const auto person = [&b](int min, const QString &vorname, const QString &nachname, const QString &art, const std::function<void(WdsfLizenz &)> &dazu = {}) {
            WdsfPerson p;
            p.min = min;
            p.vorname = vorname;
            p.nachname = nachname;
            p.name = vorname + QLatin1Char(' ') + nachname;
            WdsfLizenz l;
            l.art = art;
            l.division = QStringLiteral("General");
            if (dazu)
                dazu(l);
            p.lizenzen << l;
            b.personen << p;
        };
        for (int i = 0; i < 10; ++i) { // Paar 10 steht nicht im Bestand
            const auto lizenz = [&](WdsfLizenz &l) {
                if (i == 1)
                    l.gueltigBis = vorher;
                if (i == 2)
                    l.division = QStringLiteral("PD");
                if (i == 3)
                    l.ranglisteGesperrtBis = l.meisterschaftGesperrtBis = danach;
            };
            person(10000300 + i, QStringLiteral("Herr"), i == 4 ? QStringLiteral("Anders") : QStringLiteral("Nummer%1").arg(i),
                   i == 5 ? QStringLiteral("Trainer") : QStringLiteral("Athlete"), lizenz);
            person(10000400 + i, QStringLiteral("Dame"), QStringLiteral("Nummer%1").arg(i), QStringLiteral("athlete"));
            WdsfPaar p;
            p.id = QStringLiteral("rls-%1").arg(i);
            p.minHerr = 10000300 + i;
            p.minDame = 10000400 + i;
            p.vornameHerr = QStringLiteral("Herr");
            p.vornameDame = QStringLiteral("Dame");
            p.nachnameHerr = p.nachnameDame = QStringLiteral("Nummer%1").arg(i);
            if (i == 6)
                p.minDame = 10000499;
            if (i == 7) {
                p.status = QStringLiteral("Retired");
                p.endetAm = vorher;
                p.ranglisteGesperrtBis = p.meisterschaftGesperrtBis = danach;
            }
            if (i == 8) { // bei der WDSF andersherum
                std::swap(p.vornameHerr, p.vornameDame);
                std::swap(p.minHerr, p.minDame);
            }
            b.paare << p;
            if (i == 9) // zweimal derselbe Name
                b.paare << p;
        }
        for (int i : {8, 9}) {
            v.starter[static_cast<std::size_t>(i)].wdsfKennung.clear();
            v.starter[static_cast<std::size_t>(i)].partner.wdsfId.clear();
        }
        person(10000100, {}, QStringLiteral("Richter 0"), QStringLiteral("Adjudicator"));
        person(10000101, {}, QStringLiteral("Richter 1"), QStringLiteral("Adjudicator"), [](WdsfLizenz &l) { l.status = QStringLiteral("Suspended"); });
        person(10000090, {}, QStringLiteral("Chair"), QStringLiteral("Chairman"));
        person(10000091, {}, QStringLiteral("Musik"), QStringLiteral("Trainer"));
        b.indiziere();
        const auto text = [](const WdsfLizenzpruefung &p) {
            QStringList l{QStringLiteral("geprüft %1 Fehler %2 Hinweise %3 Vorschläge %4 Teams %5").arg(p.geprueft).arg(p.fehler).arg(p.hinweise).arg(p.vorschlaege).arg(p.teams)};
            for (const WdsfLizenzbefund &f : p.befunde)
                l << QStringLiteral("%1/%2/%3 %4 (%5) Stufe %6 [%7 %8 %9] ").arg(f.startnummer).arg(f.wertungsrichterId).arg(f.funktionaerId).arg(f.wer, f.rolle)
                             .arg(static_cast<int>(f.stufe)).arg(f.paarId).arg(f.minHerr).arg(f.minDame)
                         + f.texte.join(QStringLiteral(" | "));
            return l;
        };
        GLEICH(text(pruefeWdsfLizenzen(v, {}, b)), (QStringList{
            "geprüft 16 Fehler 9 Hinweise 4 Vorschläge 1 Teams 0",
            "11/0/0 Herr Nummer0 – Dame Nummer0 (Paar) Stufe 0 [ 0 0] ",
            "12/0/0 Herr Nummer1 – Dame Nummer1 (Paar) Stufe 2 [ 0 0] Herr Nummer1 (MIN 10000301): Lizenz als Athlet nicht gültig (Status –, gültig bis 05.03.2027).",
            "13/0/0 Herr Nummer2 – Dame Nummer2 (Paar) Stufe 1 [ 0 0] Herr Nummer2 (MIN 10000302): Lizenz nur in der Division PD.",
            "14/0/0 Herr Nummer3 – Dame Nummer3 (Paar) Stufe 1 [ 0 0] Herr Nummer3 (MIN 10000303): für Ranglistenturniere gesperrt bis 01.04.2027. | Herr Nummer3 (MIN 10000303): für Meisterschaften und Cups gesperrt bis 01.04.2027.",
            "15/0/0 Herr Nummer4 – Dame Nummer4 (Paar) Stufe 1 [ 0 0] MIN 10000304 gehört bei der WDSF zu Herr Anders, gemeldet ist Herr Nummer4.",
            "16/0/0 Herr Nummer5 – Dame Nummer5 (Paar) Stufe 2 [ 0 0] Herr Nummer5 (MIN 10000305): keine Lizenz als Athlet.",
            "17/0/0 Herr Nummer6 – Dame Nummer6 (Paar) Stufe 2 [ 0 0] Paar rls-6 besteht bei der WDSF aus MIN 10000306 und 10000499, gemeldet sind 10000306 und 10000406.",
            "18/0/0 Herr Nummer7 – Dame Nummer7 (Paar) Stufe 2 [ 0 0] Paar rls-7 ist bei der WDSF nicht aktiv (Status Retired). | Paar rls-7 endet bei der WDSF am 05.03.2027. | Paar für Ranglistenturniere gesperrt bis 01.04.2027. | Paar für Meisterschaften und Cups gesperrt bis 01.04.2027.",
            "19/0/0 Herr Nummer8 – Dame Nummer8 (Paar) Stufe 1 [rls-8 10000308 0] MIN fehlt; im Bestand über die Namen gefunden: rls-8 (MIN 10000408 und 10000308).",
            "20/0/0 Herr Nummer9 – Dame Nummer9 (Paar) Stufe 2 [ 0 0] MIN fehlt; im Bestand stehen 2 Paare mit diesen Namen. | Herr Nummer9: MIN fehlt.",
            "21/0/0 Herr Nummer10 – Dame Nummer10 (Paar) Stufe 2 [ 0 0] Herr Nummer10 (MIN 10000310) steht nicht im Bestand: keine aktive Lizenz bei der WDSF. | Dame Nummer10 (MIN 10000410) steht nicht im Bestand: keine aktive Lizenz bei der WDSF. | Die beiden sind bei der WDSF nicht als aktives Paar geführt.",
            "0/1/0 Richter 0 (Wertungsrichter A) Stufe 0 [ 0 0] ",
            "0/2/0 Richter 1 (Wertungsrichter B) Stufe 2 [ 0 0]  Richter 1 (MIN 10000101): Lizenz als Wertungsrichter nicht gültig (Status Suspended).",
            "0/3/0 Richter 2 (Wertungsrichter C) Stufe 2 [ 0 0] Richter 2 (MIN 10000102) steht nicht im Bestand: keine aktive Lizenz bei der WDSF.",
            "0/0/1 Chair (Chairperson) Stufe 0 [ 0 0] ",
            "0/0/2 Musik (DJ) Stufe 2 [ 0 0]  Musik (MIN 10000091): keine Lizenz als DJ."}));
        // Einzeln abgefragt heißt „nicht gefunden“ nicht „nicht aktiv“, und nach Namen wird nicht gesucht.
        b.vollstaendig = false;
        v.turniere[0].meldungen.erase(v.turniere[0].meldungen.begin(), v.turniere[0].meldungen.begin() + 8);
        v.starter[8].art = StarterArt::Einzel;
        GLEICH(text(pruefeWdsfLizenzen(v, {}, b)), (QStringList{
            "geprüft 8 Fehler 6 Hinweise 0 Vorschläge 0 Teams 0",
            "19/0/0 Herr Nummer8 (Solo) Stufe 2 [ 0 0] Herr Nummer8: MIN fehlt.",
            "20/0/0 Herr Nummer9 – Dame Nummer9 (Paar) Stufe 2 [ 0 0] Herr Nummer9: MIN fehlt.",
            "21/0/0 Herr Nummer10 – Dame Nummer10 (Paar) Stufe 2 [ 0 0] Herr Nummer10 (MIN 10000310): bei der WDSF nicht gefunden. | Dame Nummer10 (MIN 10000410): bei der WDSF nicht gefunden. | Das Paar ist bei der WDSF nicht zu finden.",
            "0/1/0 Richter 0 (Wertungsrichter A) Stufe 0 [ 0 0] ",
            "0/2/0 Richter 1 (Wertungsrichter B) Stufe 2 [ 0 0]  Richter 1 (MIN 10000101): Lizenz als Wertungsrichter nicht gültig (Status Suspended).",
            "0/3/0 Richter 2 (Wertungsrichter C) Stufe 2 [ 0 0] Richter 2 (MIN 10000102): bei der WDSF nicht gefunden.",
            "0/0/1 Chair (Chairperson) Stufe 0 [ 0 0] ",
            "0/0/2 Musik (DJ) Stufe 2 [ 0 0]  Musik (MIN 10000091): keine Lizenz als DJ."}));
    }

    // Offizielle melden: schon da, über die gemerkte Kennung, ohne MIN, falscher oder vergebener Buchstabe, Ersatz aus einer Runde.
    void lizenzenOhneAbgemeldeteUndTeams()
    {
        Veranstaltung v = ausDaten(wettbewerb(3, 0));
        v.turniere[0].meldungen[0].status = Meldestatus::Abgemeldet;
        v.starter[1].art = StarterArt::Team;
        const WdsfLizenzpruefung p = pruefeWdsfLizenzen(v, {}, WdsfBestand());
        QCOMPARE(p.teams, 1);
        QCOMPARE(p.befunde.size(), 1);
        QCOMPARE(p.befunde.first().startnummer, 13);
    }

    void offizielleMelden()
    {
        Veranstaltung v = ausDaten(wettbewerb(3, 7));
        Turnier &t = v.turniere[0];
        v.wertungsrichter[2].wdsfId.clear();
        v.wertungsrichter[3].kennung.clear();
        v.wertungsrichter[4].kennung = "ABC";
        v.wertungsrichter[5].kennung = "a";
        t.wertungsrichterIds.pop_back(); // Richter 6 hat nur in der Runde gewertet
        Runde r;
        r.wertungsrichterIds = {7};
        t.runden = {r};
        v.funktionaere = {{1, "Chairperson", "Chair", {}, {}, "10000090"}, {2, "DJ", "Musik", {}, {}, ""}, {3, "Scrutiny", "Protokoll", {}, {}, "10000092"}};
        t.rollen.chairmanId = 1;
        t.rollen.musikIds = {2};
        t.rollen.protokollIds = {3, 99};
        t.wdsfZuordnung = {4711, {{102, 3, 0}}};
        QList<WdsfOffizieller> da{offizieller(100, "Adjudicator", QStringLiteral("Richter 0"), QStringLiteral("Z")),
                                  offizieller(102, "Adjudicator", QStringLiteral("Richter 2"), QStringLiteral("C")),
                                  offizieller(190, "Chairman", QStringLiteral("Chair")), offizieller(170, "Invigilator", QStringLiteral("Aufsicht")),
                                  offizieller(171, "Adjudicator", QStringLiteral("Fremd"), QStringLiteral("A"))};
        da[2].min = 10000090;
        WdsfWettbewerb w;
        w.status = QStringLiteral("Closed");
        const auto text = [](const WdsfOffiziellenplan &p) {
            QStringList l;
            for (const auto &[was, liste] : {std::pair("da", p.vorhanden), std::pair("nicht", p.nichtGesendet), std::pair("Hindernis", p.hindernisse), std::pair("Hinweis", p.hinweise)})
                for (const QString &x : liste)
                    l << QLatin1String(was) + QStringLiteral(": ") + x;
            for (const WdsfOffiziellenplan::Schritt &s : p.schritte)
                l << QStringLiteral("Schritt %1/%2/%3/%4 %5/%6: %7").arg(s.eintrag.wettbewerb).arg(s.eintrag.min).arg(s.eintrag.aufgabe, s.eintrag.kennung)
                         .arg(s.wertungsrichterId).arg(s.funktionaerId).arg(s.zeile);
            for (const WdsfOffizielleneintrag &e : p.kennungen)
                l << QStringLiteral("Kennung %1: %2/%3").arg(e.id).arg(e.wertungsrichterId).arg(e.funktionaerId);
            return l;
        };
        GLEICH(text(planeWdsfOffizielle(v, t, w, da, QDate(2027, 3, 1))), (QStringList{
            "da: A Richter 0 (Adjudicator)",
            "da: C Richter 2 (Adjudicator)",
            "da: Chair (Chairman)",
            "nicht: Richter 3 (Adjudicator): Der Buchstabe fehlt.",
            "nicht: ABC Richter 4 (Adjudicator): Die WDSF nimmt höchstens zwei Zeichen als Buchstaben an.",
            "nicht: A Richter 5 (Adjudicator): Der Buchstabe ist im Wettbewerb schon vergeben (Fremd).",
            "nicht: Musik (DJ): Die WDSF-ID (MIN) fehlt.",
            "Hindernis: Der Wettbewerb ist bei der WDSF abgeschlossen oder abgesagt (Closed). Er lässt sich nicht mehr ändern.",
            "Hinweis: A Richter 0: Bei der WDSF steht der Buchstabe „Z“. Er bleibt dort, wie er ist.",
            "Hinweis: Nur bei der WDSF, nicht im Turnier: Aufsicht (Invigilator), A Fremd (Adjudicator). Das Programm entfernt dort niemanden.",
            "Schritt 4711/10000101/Adjudicator/B 2/0: B Richter 1 (Adjudicator, MIN 10000101)",
            "Schritt 4711/10000106/Adjudicator/G 7/0: G Richter 6 (Adjudicator, MIN 10000106)",
            "Schritt 4711/10000092/Scrutiny/ 0/3: Protokoll (Scrutiny, MIN 10000092)",
            "Kennung 100: 1/0",
            "Kennung 102: 3/0",
            "Kennung 190: 0/1"}));
        t.wertungsrichterIds.clear();
        t.runden.clear();
        t.rollen.chairmanId = 0;
        GLEICH(text(planeWdsfOffizielle(v, t, {}, {}, QDate(2027, 3, 1))), (QStringList{
            "nicht: Musik (DJ): Die WDSF-ID (MIN) fehlt.",
            "Hinweis: Dem Turnier ist noch kein Wertungsgericht zugeteilt.",
            "Hinweis: Dem Turnier ist noch keine Chairperson zugeteilt.",
            "Hinweis: Die WDSF nennt noch keine Offiziellen. Bei geheimer Nominierung zeigt sie sie erst einen Tag vor dem Turnier; dann könnten hier Personen doppelt gemeldet werden.",
            "Schritt 4711/10000092/Scrutiny/ 0/3: Protokoll (Scrutiny, MIN 10000092)"}));
    }

    // „Ersetzen“: Was hier anders steht, bleibt stehen oder weicht auf Wunsch; was nur hier steht, wird mitgenommen.
    void ersetzen()
    {
        WdsfWettbewerbsdaten d = nachRundeEins();
        endrunde(d, {0, 1, 2, 3, 4, 5});
        d.wettbewerb.status = QStringLiteral("Closed");
        const Veranstaltung frisch = ausDaten(d);
        const auto lauf = [&](const std::function<void(Turnier &)> &hier, bool auchAbweichende) {
            Veranstaltung v = frisch;
            Turnier &t = v.turniere[0];
            hier(t);
            WdsfUebernahme was;
            was.ergebnisse = was.rundenErsetzen = true;
            was.auchAbweichende = auchAbweichende;
            WdsfImportbericht b;
            uebernimmWdsf(v, t, d, was, b, {}, "2027-03-07T09:00:00");
            return b.hinweise + berichtstext(b).mid(0, 2) + QStringList{QStringLiteral("unverändert %1 verworfen %2").arg(b.rundenUnveraendert).arg(b.rundenVerworfen), ablauftext(t)}
                   + rundentext(t);
        };
        // Nichts Neues: Der Ablauf bleibt, wie er war.
        GLEICH(lauf([](Turnier &t) { t.ablauf.beginn = "2027-03-06T10:00:00"; }, false), (QStringList{
            "Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 1 Plätze 6/6 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "unverändert 2 verworfen 0",
            "Zustand 3 Schritt 6 Runde 1 Beginn „2027-03-06T10:00:00“",
            "Art 0 „“ Feld 11 12 13 14 15 16 17 18 19 | Ziel 6 Schnitt 6 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "Art 2 „“ Feld 11 12 13 14 15 16 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/2 2 2 2 2 2 2/3 3 3 3 3 3 3/4 4 4 4 4 4 4/5 5 5 5 5 5 5/6 6 6 6 6 6 6"}));
        // Abweichungen aller Arten.
        const auto anders = [](Turnier &t) {
            Runde &r = t.runden[0];
            r.wertungen[0][7][1] = 1;
            r.lifts = {{11, "Samba", 1}, {12, "Tango", 1}};
            r.schrittvermerke = {{13, true}, {14, false}};
            r.trickvermerke = {{15, true}};
            r.verwarnungen = {{16, "Kleid"}};
            r.auslosung.gruppen = {{r.startnummern}};
            t.runden[1].wertungen[0][0] = std::vector<int>(7, 2);
            t.runden[1].wertungen[0][1] = std::vector<int>(7, 1);
            t.runden[1].ausfaelle = {{16, 1, Ausfallart::Aufgabe, true, {}, {}, false}};
            Stichrunde s;
            s.startnummern = {11, 12};
            t.stichrunden = {s};
        };
        GLEICH(lauf(anders, false), (QStringList{
            "Adult Latein: Hier steht etwas anderes als bei der WDSF (nur hier ausgefallen oder disqualifiziert: Nr. 13, 15, 16; nur hier in einer Stichrunde: Nr. 11, 12; anderer Platz: Nr. 13, 14, 15, 16, 17, 18, 19; andere Wertungen: Nr. 11, 12, 18). Die Runden und das Ergebnis hier bleiben, wie sie sind. Gilt der Stand der WDSF, „Auch Turniere ersetzen, die hier anders stehen“ ankreuzen.",
            "Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "unverändert 0 verworfen 0",
            "Zustand 3 Schritt 6 Runde 1 Beginn „“",
            "Art 0 „“ Feld 11 12 13 14 15 16 17 18 19 | Ziel 6 Schnitt 6 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  1× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 1 0 0 0 0 0/1 0 0 0 0 0 0",
            "  4× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "Art 2 „“ Feld 11 12 13 14 15 16 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  1× 2 2 2 2 2 2 2/1 1 1 1 1 1 1/3 3 3 3 3 3 3/4 4 4 4 4 4 4/5 5 5 5 5 5 5/6 6 6 6 6 6 6",
            "  4× 1 1 1 1 1 1 1/2 2 2 2 2 2 2/3 3 3 3 3 3 3/4 4 4 4 4 4 4/5 5 5 5 5 5 5/6 6 6 6 6 6 6"}));
        GLEICH(lauf(anders, true), (QStringList{
            "Adult Latein: Hier stand etwas anderes als bei der WDSF (nur hier ausgefallen oder disqualifiziert: Nr. 13, 15, 16; nur hier in einer Stichrunde: Nr. 11, 12; anderer Platz: Nr. 13, 14, 15, 16, 17, 18, 19; andere Wertungen: Nr. 11, 12, 18). Es gilt jetzt der Stand der WDSF.",
            "Adult Latein: Vorrunde steht bei der WDSF anders als bisher hier. Das passt nicht mehr dazu und ist entfallen: Lift Nr. 12, Vermerk zur Schrittbegrenzung Nr. 13, Vermerk zur Trickbegrenzung Nr. 15.",
            "Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 2 roh 0 abgeschlossen 1 Plätze 6/6 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "unverändert 0 verworfen 2",
            "Zustand 3 Schritt 6 Runde 1 Beginn „“",
            "Art 0 „“ Feld 11 12 13 14 15 16 17 18 19 | Ziel 6 Schnitt 6 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "Art 2 „“ Feld 11 12 13 14 15 16 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/2 2 2 2 2 2 2/3 3 3 3 3 3 3/4 4 4 4 4 4 4/5 5 5 5 5 5 5/6 6 6 6 6 6 6"}));
        // Hier eine Runde weiter zurück und mit anderem Schnitt: Begründung und Solotänze passen nicht mehr.
        const auto zurueck = [](Turnier &t) {
            t.runden.pop_back();
            t.ablauf.zustand = Ablaufzustand::Laeuft;
            Runde &r = t.runden[0];
            r.schnitt = 5;
            r.schnittBegruendung = "Gleichstand";
            r.taenze = {"Samba", "Rumba"};
            r.wertungen.resize(2);
            r.solotaenze = {"Samba"};
            r.istzeiten.resize(2);
            r.auslosung.gruppen = {{r.startnummern}};
        };
        GLEICH(lauf(zurueck, true), (QStringList{
            "Adult Latein: Vorrunde steht bei der WDSF anders als bisher hier. Das passt nicht mehr dazu und ist entfallen: Auslosung, Solotänze, Ist-Zeiten, Begründung der Paarzahl für die nächste Runde („Gleichstand“).",
            "Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 2 roh 0 abgeschlossen 1 Plätze 6/6 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "unverändert 0 verworfen 1",
            "Zustand 3 Schritt 6 Runde 1 Beginn „“",
            "Art 0 „“ Feld 11 12 13 14 15 16 17 18 19 | Ziel 6 Schnitt 6 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "Art 2 „“ Feld 11 12 13 14 15 16 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/2 2 2 2 2 2 2/3 3 3 3 3 3 3/4 4 4 4 4 4 4/5 5 5 5 5 5 5/6 6 6 6 6 6 6"}));
        // Dort weniger als hier: bleibt.
        for (WdsfTeilnehmer &p : d.teilnehmer)
            for (WdsfRunde &r : p.runden)
                for (WdsfTanz &x : r.taenze)
                    x.wertungen.removeIf([](const WdsfWertung &w) { return w.wertungsrichter == 103; });
        d.teilnehmer[2].runden[1].taenze[0].wertungen.clear();
        GLEICH(lauf([](Turnier &) {}, true), (QStringList{
            "Adult Latein: Der Stand der WDSF lässt sich nicht vollständig übernehmen (in der Endrunde fehlen Wertungen). Die Runden und das Ergebnis hier bleiben, wie sie sind.",
            "Paare 0 Meldungen 0 WR neu 0 Offizielle neu 0 Nummern 0 ergänzt 0 Gericht 0",
            "Runden 0 roh 0 abgeschlossen 0 Plätze 0/0 ohne Ende „“ nicht zugeordnet „“ Toleranz []",
            "unverändert 0 verworfen 0",
            "Zustand 3 Schritt 6 Runde 1 Beginn „“",
            "Art 0 „“ Feld 11 12 13 14 15 16 17 18 19 | Ziel 6 Schnitt 6 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 1 1 1 1 1 1/1 0 0 0 0 0 0/1 0 0 0 0 0 0/1 0 0 0 0 0 0",
            "Art 2 „“ Feld 11 12 13 14 15 16 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5 6 7]",
            "  5× 1 1 1 1 1 1 1/2 2 2 2 2 2 2/3 3 3 3 3 3 3/4 4 4 4 4 4 4/5 5 5 5 5 5 5/6 6 6 6 6 6 6"}));
    }

    // Absolute Wertung ersetzen: andere Punkte, Abzug nur hier, eigene Toleranz.
    void ersetzenGrenzfaelle()
    {
        WdsfWettbewerbsdaten d = nachRundeEins();
        endrunde(d, {0, 1, 2, 3, 4, 5});
        const Veranstaltung frisch = ausDaten(d);
        Veranstaltung v;
        const auto lauf = [&](const std::function<void(Turnier &)> &hier, bool auchAbweichende) {
            v = frisch;
            hier(v.turniere[0]);
            WdsfUebernahme was;
            was.ergebnisse = was.rundenErsetzen = true;
            was.auchAbweichende = auchAbweichende;
            WdsfImportbericht b;
            uebernimmWdsf(v, v.turniere[0], d, was, b, {}, "2027-03-07T09:00:00");
            return b.hinweise.join(QLatin1Char('|'));
        };
        // Ein hier noch leerer Zettel ist keine eigene Eingabe.
        const QString leer = lauf([](Turnier &t) {
            for (auto &starter : t.runden[0].wertungen[0])
                starter[2] = 0;
        }, false);
        QVERIFY2(!leer.contains(QStringLiteral("andere Wertungen")), qPrintable(leer));
        // Kreuzsummen: nur die geänderte zählt, eine offene nicht.
        const QString summe = lauf([](Turnier &t) {
            Runde &r = t.runden[0];
            r.kreuzsummen = {35, 34, 35, 35, 35, 35, 5, 5, -1};
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.wertungen.clear();
        }, false);
        QVERIFY2(summe.contains(QStringLiteral("andere Wertungen: Nr. 12)")), qPrintable(summe));
        // Die Begründung der Paarzahl gilt nur für denselben Schnitt.
        lauf([](Turnier &t) {
            t.runden[0].schnitt = 5;
            t.runden[0].schnittBegruendung = "Gleichstand";
            t.runden[0].wertungen[0][7][1] = 1; // sonst gilt die Runde als unverändert
        }, true);
        QCOMPARE(v.turniere[0].runden[0].schnitt, 6);
        QCOMPARE(v.turniere[0].runden[0].schnittBegruendung, std::string());
        // Dort eine Runde weniger: Die Runden hier bleiben, auch ohne Endergebnis.
        for (WdsfTeilnehmer &p : d.teilnehmer)
            p.runden.resize(1);
        const QString weniger = lauf([](Turnier &t) {
            t.runden[1].wertungen[0][0][0] = 0;
            t.ablauf.zustand = Ablaufzustand::Laeuft;
        }, true);
        QVERIFY2(weniger.contains(QStringLiteral("hat hier 2 Runden, die WDSF erst 1; die Runden bleiben")), qPrintable(weniger));
        QCOMPARE(v.turniere[0].runden.size(), size_t(2));
    }

    void ersetzenAbsoluteWertung()
    {
        WdsfWettbewerbsdaten d = wettbewerb(4, 5);
        runde(d, "1", alle(4), [](int i, int, int k) { return std::optional(absolut("onScale3", {{k % 2 ? "ps" : "tq", 9.0 - i * 0.5}, {k % 2 ? "cp" : "mm", 9.0 - i * 0.5}})); },
              [](WdsfRunde &r) { r.maxAbweichung = 1.5; });
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QVERIFY(istAjsRunde(t.runden.at(0)));
        t.runden[0].ajs.wertungen[3].wert1 += 50;
        t.runden[0].ajs.toleranz = 170;
        setzeAjsAbzug(t.runden[0].ajs, 0, 12, 500, "Lift");
        for (bool auch : {false, true}) {
            WdsfUebernahme was;
            was.ergebnisse = was.rundenErsetzen = true;
            was.auchAbweichende = auch;
            WdsfImportbericht b;
            uebernimmWdsf(v, t, d, was, b, {}, "2027-03-07T09:00:00");
            const QStringList ist = b.hinweise + rundentext(t).mid(0, 2);
            if (auch)
                GLEICH(ist, (QStringList{
                    "Adult Latein: Hier stand etwas anderes als bei der WDSF (andere Wertungen: Nr. 11, 12; andere Toleranz: Vorrunde). Es gilt jetzt der Stand der WDSF.",
                    "Adult Latein: Runde 1 mit 4 Startern steht, wie die WDSF sie führt (andere Rundenart).",
                    "Adult Latein: Runde 1: Die absolute Wertung ist im Programm noch nicht auswertbar (Gruppe MM+CP hat keinen (nicht ausgefallenen) Wertungsrichter.).",
                    "Adult Latein: Kein vollständiges Endergebnis (die WDSF führt keine Endrunde); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen ergänzen oder den Ausfall erfassen und das Turnier dort abschließen.",
                    "Adult Latein, Vorrunde: Es gilt jetzt die Toleranz der WDSF, 1,5 statt 1,7.",
                    "Art 0 „“ Feld 11 12 13 14 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5]",
                    "  AJS 3.0 Toleranz 150 Kriterien 0 Gruppen [1 2 3 4 5/] Tänze SSSSS ausgefallen [] Abzüge []"}));
            else
                GLEICH(ist, (QStringList{
                    "Adult Latein: Hier steht etwas anderes als bei der WDSF (andere Wertungen: Nr. 11, 12; andere Toleranz: Vorrunde). Die Runden und das Ergebnis hier bleiben, wie sie sind. Gilt der Stand der WDSF, „Auch Turniere ersetzen, die hier anders stehen“ ankreuzen.",
                    "Art 0 „“ Feld 11 12 13 14 | Ziel 0 Schnitt 0 behalten [] Tänze [] Gericht [] Zettel [1 2 3 4 5]",
                    "  AJS 3.0 Toleranz 170 Kriterien 0 Gruppen [1 2 3 4 5/] Tänze SSSSS ausgefallen [] Abzüge [0/12=500 Lift]"}));
        }
    }

    // Disziplin und Name der WDSF → Wettbewerbsart, Turnierart, Turnierform und Startgruppe; dazu die daraus angelegten Turniere.
    void wettbewerbsarten()
    {
        const std::initializer_list<std::tuple<const char *, const char *, const char *, const char *>> faelle = {
            {"SYNCHRO LATIN", "WDSF Open Synchro Duo Female", "ADULT", "OPEN"}, {"CHOREOGRAPHIC LATIN", "WDSF Open Small Team", "ADULT", "OPEN"},
            {"TEAM MATCH LATIN", "WDSF Team Match", "ADULT", "OPEN"}, {"SHOWDANCE STANDARD", "WDSF Showdance", "ADULT", "WORLD CHAMPIONSHIP"},
            {"CARIBBEAN SHOW DANCE", "WDSF Show Solo Female", "ADULT", "OPEN"}, {"CARIBBEAN SHOW DANCE", "WDSF Show", "ADULT", "OPEN"},
            {"STREET DANCE SHOW", "WDSF Show Dance Small Team", "ADULT", "OPEN"}, {"STREET DANCE SHOW", "WDSF Small Team", "ADULT", "OPEN"},
            {"SHOW DANCE", "WDSF Solo Male", "ADULT", "OPEN"}, {"RUEDA DE CASINO", "WDSF Small Team", "ADULT", "OPEN"},
            {"CARIBBEAN DANCES", "WDSF Open", "ADULT", "OPEN"}, {"SALSA SHINE", "WDSF Solo Female", "ADULT", "OPEN"}, {"BACHATA SHINE", "WDSF Duo", "ADULT", "OPEN"},
            {"SALSA", "WDSF Open", "ADULT", "OPEN"}, {"SALSA ON 1", "WDSF Open", "ADULT", "OPEN"}, {"SALSA ON 2", "WDSF Open", "ADULT", "OPEN"},
            {"BACHATA", "WDSF Open", "ADULT", "OPEN"}, {"MERENGUE", "WDSF Solo Male", "ADULT", "OPEN"}, {"BREAKING", "WDSF Open", "ADULT", "OPEN"},
            {"DISCO DANCE", "WDSF Solo Female", "ADULT", "OPEN"}, {"DISCO SLOW", "WDSF Solo Female", "ADULT", "OPEN"},
            {"DISCO FREESTYLE", "WDSF Solo Male", "ADULT", "OPEN"}, {"HIP HOP", "WDSF Battle", "ADULT", "OPEN"}, {"HIP HOP", "WDSF Duo Mix", "ADULT", "OPEN"},
            {"FLAMENCO TRIPLE DANCE", "WDSF Solo", "ADULT", "OPEN"}, {"FLAMENCO", "WDSF Duo", "ADULT", "OPEN"}, {"FLAMENCO", "WDSF Small Team", "ADULT", "OPEN"},
            {"ELECTRIC BOOGIE", "WDSF Solo Male", "ADULT", "OPEN"}, {"TECHNO", "WDSF Duo", "ADULT", "OPEN"}, {"TECHNO", "WDSF Small Team", "ADULT", "OPEN"},
            {"JAZZ", "WDSF Solo Female", "JUVENILE T", "OPEN"}, {"TAP", "WDSF Big Team", "ADULT", "OPEN"}, {"BELLY DANCE", "WDSF Solo Female", "ADULT", "OPEN"},
            {"SMOOTH", "WDSF Open Smooth", "ADULT", "OPEN"}, {"SOLO LATIN", "WDSF Solo Female", "JUNIOR I", "OPEN"}, {"SOLO SAMBA", "WDSF Solo Male", "YOUTH", "OPEN"},
            {"SOLO LATIN", "WDSF Solo", "YOUTH", "OPEN"}, {"LATIN", "WDSF Open Rising Stars", "ADULT", "OPEN"}, {"PD LATIN", "WDSF PD Open", "ADULT", "OPEN"},
            {"PD LATIN", "WDSF PD Rising Star", "ADULT", "OPEN"}, {"PD LATIN", "WDSF PD Master Class", "ADULT", "OPEN WORLD CHAMPIONSHIP"},
            {"PD LATIN", "WDSF PD Master Class", "PD ADULT", "WORLD CUP"}, {"PD LATIN", "WDSF PD Master Class", "ADULT", "OPEN"},
            {"FORMATION LATIN", "WDSF Formation", "ADULT", "INTERNATIONAL INVITATIONAL"}, {"SAMBA", "WDSF Open", "ADULT", "OPEN"}, {"KARATE", "WDSF Open", "ADULT", "OPEN"}};
        WdsfVeranstaltungsdaten daten;
        daten.gruppe.land = QStringLiteral("Greece");
        for (const auto &[disziplin, name, gruppe, art] : faelle) {
            WdsfWettbewerbsdaten d;
            d.wettbewerb.id = 5000 + static_cast<int>(daten.wettbewerbe.size());
            d.wettbewerb.disziplin = QLatin1String(disziplin);
            d.wettbewerb.name = QLatin1String(name) + QStringLiteral(" in Athens - Greece");
            d.wettbewerb.altersgruppe = QLatin1String(gruppe);
            d.wettbewerb.art = QLatin1String(art);
            d.wettbewerb.datum = QDate(2027, 3, 6 + static_cast<int>(daten.wettbewerbe.size() % 2));
            daten.wettbewerbe << d;
        }
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(daten, QStringLiteral("Viele"), &b, [](const QString &l) { return l.left(3).toUpper(); });
        GLEICH(b.hinweise, (QStringList{
            "1 Solo-Wettbewerb(e) als Einzelturnier mit Solistinnen und Solisten angelegt, am Titel erkennbar. Ob weiblich oder männlich, geht aus den Daten nicht hervor; bitte die Wettbewerbsart in den Turnierdaten wählen.",
            "Diese Disziplinen führt das Regelwerk im Programm nicht: Bachata Shine, Salsa, Merengue, Disco Freestyle, Tap, Karate. Die Turniere sind mit einem Tanz dieses Namens angelegt. Bitte Wettbewerbs- und Turnierart in den Turnierdaten wählen, vorher beginnt das Turnier nicht.",
            "Die Turnierform „WDSF Open“ führt das Regelwerk im Programm nicht. Die Zahl der Wertungsrichter wird dort nicht geprüft. Bitte die Turnierform in den Turnierdaten wählen."}));
        QStringList l{QStringLiteral("%1 %2 %3 %4").arg(qs(v.datumVon), qs(v.datumBis), qs(v.ausrichter.nation)).arg(b.turniere)};
        for (const WdsfWettbewerbsdaten &d : daten.wettbewerbe) {
            const WdsfArt art = wdsfArtDesWettbewerbs(d.wettbewerb, regelnDesTurniers(v, v.turniere.at(0)));
            l << QStringLiteral("%1 %2: %3 / %4").arg(d.wettbewerb.id).arg(d.wettbewerb.disziplin, qs(art.wettbewerbsart), qs(art.turnierart));
        }
        for (const Turnier &t : v.turniere)
            l << QStringLiteral("%1 %2 „%3“ %4 | %5 | %6 | %7 | %8 Tänze").arg(t.id).arg(qs(t.wdsfNummer), qs(t.titel), qs(t.wettbewerbsart), qs(t.turnierart), qs(t.turnierform), qs(t.startgruppe)).arg(t.taenze.size());
        GLEICH(l, (QStringList{
            "2027-03-06 2027-03-07 GRE 46",
            "5000 SYNCHRO LATIN: Synchro Duo weiblich / Latein",
            "5001 CHOREOGRAPHIC LATIN: Choreographic Small Team / Latein",
            "5002 TEAM MATCH LATIN: Team Match / Latein",
            "5003 SHOWDANCE STANDARD: ShowDance / Standard",
            "5004 CARIBBEAN SHOW DANCE: Caribbean Show Dance Solo weiblich / Caribbean Show Dance",
            "5005 CARIBBEAN SHOW DANCE: Caribbean Show Dance / Caribbean Show Dance",
            "5006 STREET DANCE SHOW: Street Small Team / Street Dance Show",
            "5007 STREET DANCE SHOW: Street Small Team / Street Dance Show",
            "5008 SHOW DANCE: Stage Show Dance Solo männlich / Show Dance",
            "5009 RUEDA DE CASINO: Rueda de Casino Small Team / Rueda de Casino",
            "5010 CARIBBEAN DANCES: Caribbean Dances / Caribbean Dances",
            "5011 SALSA SHINE: Caribbean Shine Solo weiblich / Salsa Shine",
            "5012 BACHATA SHINE:  / ",
            "5013 SALSA:  / ",
            "5014 SALSA ON 1: Caribbean Einzeltanz / Salsa on 1",
            "5015 SALSA ON 2: Caribbean Einzeltanz / Salsa on 2",
            "5016 BACHATA: Caribbean Einzeltanz / Bachata",
            "5017 MERENGUE:  / ",
            "5018 BREAKING: Breaking / Breaking",
            "5019 DISCO DANCE: Disco Dance Solo / Disco Dance",
            "5020 DISCO SLOW: Disco Slow Solo / Disco Slow",
            "5021 DISCO FREESTYLE:  / ",
            "5022 HIP HOP: Hip Hop Freestyle / Hip Hop Freestyle",
            "5023 HIP HOP: Hip Hop Choreography Duo / Hip Hop Choreography",
            "5024 FLAMENCO TRIPLE DANCE: Flamenco Solo Triple Dance / Flamenco",
            "5025 FLAMENCO: Flamenco Duo / Flamenco",
            "5026 FLAMENCO: Folklore Small Team / Flamenco",
            "5027 ELECTRIC BOOGIE: Electric Boogie Solo männlich / Electric Boogie",
            "5028 TECHNO: Techno Duo / Techno",
            "5029 TECHNO: Street Small Team / Techno",
            "5030 JAZZ: Stage Solo weiblich / Jazz",
            "5031 TAP:  / ",
            "5032 BELLY DANCE: Folklore Solo weiblich / Belly Dance",
            "5033 SMOOTH: Einzel / Smooth",
            "5034 SOLO LATIN: SoloWeiblich / Latein",
            "5035 SOLO SAMBA: SoloMaennlich / Latein",
            "5036 SOLO LATIN:  / ",
            "5037 LATIN:  / ",
            "5038 PD LATIN:  / ",
            "5039 PD LATIN:  / ",
            "5040 PD LATIN:  / ",
            "5041 PD LATIN:  / ",
            "5042 PD LATIN:  / ",
            "5043 FORMATION LATIN:  / ",
            "5044 SAMBA:  / ",
            "5045 KARATE:  / ",
            "1 5000 „WDSF Open Synchro Duo Female“ Synchro Duo weiblich | Latein | WDSF Open | Adult | 5 Tänze",
            "2 5002 „WDSF Team Match“ Team Match | Latein | WDSF Open | Adult | 20 Tänze",
            "3 5004 „WDSF Show Solo Female“ Caribbean Show Dance Solo weiblich | Caribbean Show Dance | WDSF Open | Adult | 1 Tänze",
            "4 5006 „WDSF Show Dance Small Team“ Street Small Team | Street Dance Show | WDSF Open | Adult | 1 Tänze",
            "5 5008 „WDSF Solo Male“ Stage Show Dance Solo männlich | Show Dance | WDSF Open | Adult | 1 Tänze",
            "6 5010 „WDSF Open“ Caribbean Dances | Caribbean Dances | WDSF Open | Adult | 4 Tänze",
            "7 5012 „WDSF Duo“ Einzel | Bachata Shine | WDSF Open | Adult | 1 Tänze",
            "8 5014 „WDSF Open“ Caribbean Einzeltanz | Salsa on 1 | WDSF Open | Adult | 1 Tänze",
            "9 5016 „WDSF Open“ Caribbean Einzeltanz | Bachata | WDSF Open | Adult | 1 Tänze",
            "10 5018 „WDSF Open“ Breaking | Breaking | WDSF Open | Adult | 1 Tänze",
            "11 5020 „WDSF Solo Female“ Disco Slow Solo | Disco Slow | WDSF Open | Adult | 1 Tänze",
            "12 5022 „WDSF Battle“ Hip Hop Freestyle | Hip Hop Freestyle | WDSF Open | Adult | 1 Tänze",
            "13 5024 „WDSF Solo“ Flamenco Solo Triple Dance | Flamenco | WDSF Open | Adult | 1 Tänze",
            "14 5026 „WDSF Small Team“ Folklore Small Team | Flamenco | WDSF Open | Adult | 1 Tänze",
            "15 5028 „WDSF Duo“ Techno Duo | Techno | WDSF Open | Adult | 1 Tänze",
            "16 5030 „WDSF Solo Female“ Stage Solo weiblich | Jazz | WDSF Open | Juvenile T | 1 Tänze",
            "17 5032 „WDSF Solo Female“ Folklore Solo weiblich | Belly Dance | WDSF Open | Adult | 1 Tänze",
            "18 5034 „WDSF Solo Female“ SoloWeiblich | Latein | WDSF Open | Junior I | 5 Tänze",
            "19 5036 „WDSF Solo“ Einzel | Latein | WDSF Open | Youth | 5 Tänze",
            "20 5038 „WDSF PD Open“ Einzel | Latein | WDSF PD Open | PD Adult | 5 Tänze",
            "21 5040 „WDSF PD Master Class“ Einzel | Latein | WDSF PD Open World Championship Master Class | PD Adult | 5 Tänze",
            "22 5042 „WDSF PD Master Class“ Einzel | Latein | WDSF PD Open Master Class | PD Adult | 5 Tänze",
            "23 5044 „WDSF Open“ Einzel | Latein | WDSF Open | Adult | 1 Tänze",
            "24 5001 „WDSF Open Small Team“ Choreographic Small Team | Latein | WDSF Open | Adult | 1 Tänze",
            "25 5003 „WDSF Showdance“ ShowDance | Standard | WDSF WM | Adult | 1 Tänze",
            "26 5005 „WDSF Show“ Caribbean Show Dance | Caribbean Show Dance | WDSF Open | Adult | 1 Tänze",
            "27 5007 „WDSF Small Team“ Street Small Team | Street Dance Show | WDSF Open | Adult | 1 Tänze",
            "28 5009 „WDSF Small Team“ Rueda de Casino Small Team | Rueda de Casino | WDSF Open | Adult | 1 Tänze",
            "29 5011 „WDSF Solo Female“ Caribbean Shine Solo weiblich | Salsa Shine | WDSF Open | Adult | 1 Tänze",
            "30 5013 „WDSF Open“ Einzel | Salsa | WDSF Open | Adult | 1 Tänze",
            "31 5015 „WDSF Open“ Caribbean Einzeltanz | Salsa on 2 | WDSF Open | Adult | 1 Tänze",
            "32 5017 „WDSF Solo Male“ Einzel | Merengue | WDSF Open | Adult | 1 Tänze",
            "33 5019 „WDSF Solo Female“ Disco Dance Solo | Disco Dance | WDSF Open | Adult | 1 Tänze",
            "34 5021 „WDSF Solo Male“ Einzel | Disco Freestyle | WDSF Open | Adult | 1 Tänze",
            "35 5023 „WDSF Duo Mix“ Hip Hop Choreography Duo | Hip Hop Choreography | WDSF Open | Adult | 1 Tänze",
            "36 5025 „WDSF Duo“ Flamenco Duo | Flamenco | WDSF Open | Adult | 1 Tänze",
            "37 5027 „WDSF Solo Male“ Electric Boogie Solo männlich | Electric Boogie | WDSF Open | Adult | 1 Tänze",
            "38 5029 „WDSF Small Team“ Street Small Team | Techno | WDSF Open | Adult | 1 Tänze",
            "39 5031 „WDSF Big Team“ Formation | Tap | WDSF Open | Adult | 1 Tänze",
            "40 5033 „WDSF Open Smooth“ Einzel | Smooth | WDSF Open | Adult | 4 Tänze",
            "41 5035 „WDSF Solo Male“ SoloMaennlich | Latein | WDSF Open | Youth | 1 Tänze",
            "42 5037 „“ Einzel | Latein | WDSF Open Rising Stars | Adult | 5 Tänze",
            "43 5039 „WDSF PD Rising Star“ Einzel | Latein | WDSF PD Open Rising Star | PD Adult | 5 Tänze",
            "44 5041 „WDSF PD Master Class“ Einzel | Latein | WDSF PD Open World Cup Master Class | PD Adult | 5 Tänze",
            "45 5043 „“ Formation | Latein | WDSF Invitational | Adult | 1 Tänze",
            "46 5045 „WDSF Open“ Einzel | Karate | WDSF Open | Adult | 1 Tänze"}));
    }
};

QTEST_GUILESS_MAIN(TstWdsfumbau)
#include "tst_wdsfumbau.moc"
