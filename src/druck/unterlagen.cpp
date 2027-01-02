// Turnierunterlagen: Turnierbericht, Startliste mit Ergebnis, Wertungstabelle
// gesamt, Qualifikationsübersicht, Deckblatt und das Unterlagenpaket. Alle
// Ergebnisse kommen aus dem einen Auswertungsweg in kern/auswertung.

#include "druck.h"
#include "kern/ajs.h"
#include "kern/qsatz.h"
#include "kern/aufstellung.h"
#include "kern/auslosung.h"
#include "kern/regelfassung.h"
#include "kern/equality.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/fundstellen.h"

#include <QDate>
#include <QLocale>
#include "intern.h"
#include "kern/verfahren.h"
#include "kern/ablauf.h"

#include "kern/annahmen.h"
#include "kern/ablaufdefinition.h"
#include "kern/phasenstand.h"
#include "kern/auswertung.h"
#include "kern/paarsperre.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/trickbegrenzung.h"

#include <QDateTime>

#include <algorithm>
#include <map>
#include <numeric>
#include <set>

namespace tz {

using namespace druckintern;

namespace {

const Turnier &turnierVon(const Veranstaltung &v, int i) { return v.turniere[static_cast<std::size_t>(i)]; }

QString person(const Veranstaltung &v, int funktionaerId)
{
    const Funktionaer *f = findeFunktionaer(v, funktionaerId);
    if (!f)
        return QStringLiteral("–");
    QString s = q(f->name);
    if (!f->verein.name.empty())
        s += QStringLiteral(" (") + q(f->verein.name) + u')';
    return s;
}

QString zeit(const std::string &iso)
{
    const QDateTime z = QDateTime::fromString(q(iso), Qt::ISODate);
    return z.isValid() ? zeitpunkt(z, sprache()) : (iso.empty() ? QStringLiteral("–") : q(iso));
}

QString anwesenheitText(const Meldung &m)
{
    if (m.status == Meldestatus::Abgemeldet)
        return tx("abgemeldet");
    switch (m.anwesenheit) {
    case Anwesenheit::Offen: return tx("offen");
    case Anwesenheit::Anwesend: return m.status == Meldestatus::Nachgemeldet ? tx("nachgemeldet") : tx("anwesend");
    case Anwesenheit::FehltEntschuldigt: return tx("fehlt (entsch.)");
    case Anwesenheit::FehltUnentschuldigt: return tx("fehlt (unentsch.)");
    }
    return {};
}

QString ausfallText(Ausfallart a)
{
    switch (a) {
    case Ausfallart::NichtAngetreten: return tx("nicht angetreten");
    case Ausfallart::Aufgabe: return tx("Aufgabe");
    case Ausfallart::Verletzung: return tx("Verletzung");
    case Ausfallart::Disqualifikation: return tx("Disqualifikation");
    }
    return {};
}

QString rundeName(const Turnier &t, int ri) { return rundeText(t, ri); }

// Abschnitt mit zwei Spalten „Angabe | Wert“.
Abschnitt angaben(const QString &ueberschrift, const QList<QStringList> &paare)
{
    Abschnitt a;
    a.ueberschrift = ueberschrift;
    a.spalten = {{tx("Angabe"), 1.4}, {tx("Wert"), 3.6}};
    for (const auto &p : paare)
        a.zeilen.append({p});
    a.zusammenhalten = true;
    return a;
}

// Absolute Wertung: Der Ausgefallene bleibt in seiner Gruppe und damit im Wertungsgericht stehen.
bool istAusgefallen(const Turnier &t, int id)
{
    return std::find(t.ablauf.ajsAusgefallen.begin(), t.ablauf.ajsAusgefallen.end(), id) != t.ablauf.ajsAusgefallen.end();
}

Abschnitt wertungsgericht(const Veranstaltung &v, const Turnier &t)
{
    Abschnitt a;
    a.ueberschrift = tx("Wertungsgericht");
    // WDSF: Auf das Land kommt es an (Rules C.3.6), oft gibt es keinen Verein.
    const bool wdsf = verbandDesTurniers(t) == Verband::WDSF;
    a.spalten = {{tx("WR"), 0.5, false, true}, {tx("Name"), 3}, {tx("Verein"), 3}};
    if (wdsf)
        a.spalten.append({landTitel(t), 0.9});
    const auto zeile = [&](const Wertungsrichter &w, const QString &name) {
        a.zeilen.append({{q(w.kennung), name, q(w.verein.name)}});
        if (wdsf)
            a.zeilen.last().zellen << q(w.verein.nation);
    };
    for (int id : t.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            zeile(*w, istAusgefallen(t, id) ? tx("%1 (ausgefallen)").arg(q(w->name)) : q(w->name));
    // Ersetzte und ausgefallene Wertungsrichter: ihre Kennung steht noch in den früheren Runden.
    for (int id : ehemaligeWertungsrichter(t))
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            zeile(*w, (wertungsrichterErsetzt(t, id) ? tx("%1 (ersetzt)") : tx("%1 (ausgefallen)")).arg(q(w->name)));
    a.zusammenhalten = true;
    return a;
}

// R2-UX-7: Der Bericht nennt Bausteine beim Namen, nicht mit der Programmkennung („skating@1“).
QString bausteinName(const std::string &kennung)
{
    static const std::map<std::string, const char *> namen{
        {"ajs-geltung", "absolute Wertung nach Regelwerk"},
        {"ajs-skating", "absolute Wertung mit Skating"},
        {"aufsteiger", "Aufsteiger"},
        {"begegnung", "Begegnungen im K.-o.-System"},
        {"buchstaben", "Buchstabenwertung"},
        {"einstufung", "Einstufung in Klassen"},
        {"einzel-tso-runden", "Rundenfolge für Einzel nach TSO"},
        {"einzel-tso-schnitt", "Auswahl der Weiterkommenden nach TSO"},
        {"entscheidung", "Entscheidung der Turnierleitung"},
        {"folge-auf-absteigend", "Startfolge auf- oder absteigend"},
        {"folge-gelost-je-runde", "Startfolge je Runde gelost"},
        {"geteilt-mittelwert", "geteilte Plätze"},
        {"gruppen-gelost", "geloste Gruppen"},
        {"kreuzmehrheit", "Kreuzmehrheit"},
        {"kreuzschnitt", "Schnitt nach Kreuzen"},
        {"kreuzsumme", "Summe der Kreuze"},
        {"majoritaet", "Majoritätssystem"},
        {"notensumme", "Summe der Noten"},
        {"platz-nach-rangschluessel", "Platzierung nach Rangfolge"},
        {"punkteschnitt", "Schnitt nach Punkten"},
        {"rangschnitt", "Schnitt nach Rangfolge"},
        {"rundenstaerke", "Rundenstärke"},
        {"rundentabelle", "Rundentabelle"},
        {"setzliste", "Setzliste"},
        {"skating", "Skatingsystem"},
        {"stichrunde-skating", "Stichrunde nach Skating"},
        {"untere-wr", "untere Wertungen"},
        {"wdsf-open-runden", "Rundenfolge nach WDSF Open"},
        {"zielzahl", "Zielzahl"},
        {"ziffernsumme", "Ziffernsumme"}};
    const std::string kurz = kennung.substr(0, kennung.find('@'));
    const auto it = namen.find(kurz);
    return it == namen.end() ? q(kurz) : txk("Baustein", it->second);
}

QStringList unterschriftenTurnierleitung(const Veranstaltung &v, const Turnier &t)
{
    if (verbandDesTurniers(t) == Verband::TAF)
        return {tx("Supervisor: ") + person(v, t.rollen.turnierleiterId)};
    QStringList u{tx("Turnierleiter: ") + person(v, t.rollen.turnierleiterId)};
    if (verbandDesTurniers(t) == Verband::WDSF) {
        if (!t.rollen.turnierleiterId)
            u.clear(); // dort freiwillig
        u << tx("Chairperson: ") + person(v, t.rollen.chairmanId);
        if (t.rollen.beisitzerIds.empty())
            return u; // international ist kein Beisitzer vorgesehen
    } else if (t.rollen.chairmanId && t.ablauf.papierhaft)
        u << tx("Chairperson: ") + person(v, t.rollen.chairmanId); // R2-DTV-Z-03: auch beim DTV (nur Papierweg)
    u << tx("Beisitzer: ")
             + (t.rollen.beisitzerIds.empty() ? QStringLiteral("–") : person(v, t.rollen.beisitzerIds.front()));
    return u;
}

} // namespace

// TSO D 7.2: Unterschriftslinien nur bei papierhafter Durchführung. Sonst signieren
// Turnierleiter und Beisitzer digital in der ESV; dann nur ein Hinweis mit den Namen.
void druckintern::setzeUnterschriften(Abschnitt &a, const Veranstaltung &v, const Turnier &t)
{
    const QStringList namen = unterschriftenTurnierleitung(v, t);
    if (t.ablauf.papierhaft || verbandDesTurniers(t) != Verband::DTV) // WDSF und TAF: keine ESV, also zum Unterschreiben
        a.unterschriften = namen;
    else
        a.hinweise << namen.join(QStringLiteral(" · "))
                          + tx(" – Signatur digital in der ESV (TSO D 7.2)");
}

// Wer von dieser Meldung in welchen Runden getanzt hat.
static Abschnitt eingesetzteAktive(const Turnier &t, const Meldung &m, const Starter &s)
{
    const Verband verband = verbandDesTurniers(t);
    const bool wdsf = verband == Verband::WDSF, mitNummer = verband != Verband::TAF; // TAF: weder DTV-ID noch MIN
    Abschnitt a;
    a.ueberschrift = tx("Eingesetzte Aktive: Nr. %1 %2").arg(QString::number(m.startnummer), paar(s));
    a.spalten = {{tx("Name"), 4}, {tx("Runden"), 4}};
    if (mitNummer)
        a.spalten.insert(1, {wdsf ? tx("MIN") : tx("DTV-ID"), 2});
    const auto getanzt = getanzteRunden(t, m.startnummer);
    QStringList ohne;
    for (int i : getanzt)
        if (startende(t, i, s).empty())
            ohne << rundeName(t, i);
    for (const Einsatz &e : einsaetze(t, s, m.startnummer)) {
        QStringList runden;
        for (int i : e.runden)
            runden << rundeName(t, i);
        a.zeilen.append({{q(aktiverText(*e.aktiver)), e.runden.size() == getanzt.size() ? tx("alle") : runden.join(QStringLiteral(", "))}});
        if (mitNummer)
            a.zeilen.last().zellen.insert(1, q(wdsf ? e.aktiver->person.wdsfId : e.aktiver->person.dtvId));
    }
    if (!ohne.isEmpty())
        a.hinweise << tx("Aktive nicht erfasst: %1").arg(ohne.join(QStringLiteral(", ")));
    return a;
}

QList<Abschnitt> druckintern::eingesetzteAbschnitte(const Veranstaltung &v, const Turnier &t, const std::set<int> *nur)
{
    QList<Abschnitt> l;
    if (!hatAufstellung(t))
        return l;
    std::vector<const Meldung *> ms;
    for (const Meldung &m : t.meldungen)
        if ((!nur || nur->count(m.startnummer)) && !getanzteRunden(t, m.startnummer).empty())
            ms.push_back(&m);
    std::sort(ms.begin(), ms.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    for (const Meldung *m : ms)
        if (const Starter *s = findeStarter(v, m->starterId))
            l << eingesetzteAktive(t, *m, *s);
    return l;
}

// --- Turnierbericht ---------------------------------------------------------------

namespace {

// Abschnitte des Turnierberichts. Partner eines kombinierten Turniers: Runden, Ablauf und Gericht stehen im
// führenden, genannt und gezählt werden nur die eigenen Paare. Der Bericht des führenden Turniers nennt weiter alle.
class Turnierbericht {
public:
    Turnierbericht(const Veranstaltung &v, const Turnier &eigenes)
        : v_(v), eigenes_(eigenes), fuehrend_(fuehrendesTurnier(v, eigenes)), t_(fuehrend_ ? *fuehrend_ : eigenes),
          meldungen_(meldungenDesTurniers(v, eigenes))
    {
        for (const Meldung *m : meldungen_)
            if (!fuehrend_ || m->ursprungTurnierId != 0)
                eigene_.insert(m->startnummer);
    }
    QList<Abschnitt> abschnitte() const;

private:
    // Meldungen nach Status und Erscheinen gezählt.
    struct Meldezahlen {
        int gemeldet = 0, angetreten = 0, entschuldigt = 0, unentschuldigt = 0, abgemeldet = 0, nachgemeldet = 0;
        QStringList gesperrt;
    };
    // Wer nach einer Runde weiterkam, unter den genannten Paaren.
    struct Weiterkommen {
        int weiter = 0;
        QStringList grund;
    };

    const std::set<int> *nur() const { return fuehrend_ ? &eigene_ : nullptr; }
    bool dabei(int nr) const { return !fuehrend_ || eigene_.count(nr) > 0; }
    int zahlEigene(const std::vector<int> &l) const
    {
        return static_cast<int>(std::count_if(l.begin(), l.end(), [&](int nr) { return dabei(nr); }));
    }
    int gestartet(const Runde &r) const;
    int ohneNachgerueckte(const Runde &r) const;
    const Regelwerk &regeln() const { return regelnDesTurniers(v_, t_); }

    Meldezahlen zaehle() const;
    QStringList nichtUebernommen() const;
    Abschnitt allgemein() const;
    Weiterkommen weiterkommen(std::size_t i) const;
    QString weggelassen(std::size_t i) const;
    Abschnitt runden() const;
    Abschnitt ausfaelle() const;
    Abschnitt sonderstarts() const;
    QString beschlussplatz(const Meldung &m, const Gesamtergebnis &g, const std::vector<Teilergebnis> &teile) const;
    Abschnitt beschluesse() const;
    Abschnitt schrittbegrenzung() const;
    Abschnitt verwarnungen() const;
    Abschnitt trickbegrenzung() const;
    Abschnitt relegation() const;
    QString stichrundenergebnis(const Stichrunde &st) const;
    Abschnitt stichrunden() const;
    Abschnitt regelgrundlage() const;
    Abschnitt vermerke() const;
    QStringList abweichendeZettel(int ri) const;
    QStringList kreuzhinweise() const;
    Abschnitt schluss(bool mitVermerken) const;

    const Veranstaltung &v_;
    const Turnier &eigenes_;
    const Turnier *fuehrend_;
    const Turnier &t_;
    std::vector<const Meldung *> meldungen_;
    std::set<int> eigene_;
};

int Turnierbericht::gestartet(const Runde &r) const
{
    return static_cast<int>(std::count_if(r.startnummern.begin(), r.startnummern.end(), [&](int nr) { return dabei(nr) && !nieGestartet(t_, nr); }));
}

int Turnierbericht::ohneNachgerueckte(const Runde &r) const
{
    const int nach = static_cast<int>(std::count_if(r.nachgerueckt.begin(), r.nachgerueckt.end(), [&](const Nachruecker &n) {
        return dabei(n.startnummer) && std::find(r.startnummern.begin(), r.startnummern.end(), n.startnummer) != r.startnummern.end();
    }));
    return zahlEigene(r.startnummern) - nach;
}

Turnierbericht::Meldezahlen Turnierbericht::zaehle() const
{
    Meldezahlen z;
    for (const Meldung *x : meldungen_) {
        const Meldung &m = *x;
        if (m.status == Meldestatus::Abgemeldet) {
            ++z.abgemeldet;
            continue;
        }
        ++z.gemeldet;
        z.nachgemeldet += m.status == Meldestatus::Nachgemeldet;
        if (fuehrend_ && m.ursprungTurnierId == 0)
            continue;
        z.angetreten += m.anwesenheit == Anwesenheit::Anwesend && !nieGestartet(t_, m.startnummer);
        bool entschuldigt = false;
        const bool trotzCheckin = fehltTrotzCheckin(t_, m, &entschuldigt); // Vermerk der Runde oder nie aufgenommen
        z.entschuldigt += m.anwesenheit == Anwesenheit::FehltEntschuldigt || (trotzCheckin && entschuldigt);
        z.unentschuldigt += m.anwesenheit == Anwesenheit::FehltUnentschuldigt || (trotzCheckin && !entschuldigt);
        if (istGesperrt(v_, m.starterId))
            z.gesperrt << QString::number(m.startnummer);
    }
    if (!t_.runden.empty() && z.angetreten == 0)
        z.angetreten = gestartet(t_.runden.front()); // Datei ohne Check-in
    return z;
}

// Aus einer älteren Datei noch im Partnerturnier und nicht übernommen: gemeldet, aber nicht angetreten.
QStringList Turnierbericht::nichtUebernommen() const
{
    QStringList liegen;
    for (const Turnier *p : fuehrend_ ? std::vector<const Turnier *>{&eigenes_} : partnerturniere(v_, eigenes_))
        for (const Meldung &m : p->meldungen)
            if (m.status != Meldestatus::Abgemeldet)
                liegen << QString::number(m.startnummer);
    return liegen;
}

QString textOderStrich(const std::string &s) { return s.empty() ? QStringLiteral("–") : q(s); }

Abschnitt Turnierbericht::allgemein() const
{
    const Meldezahlen n = zaehle();
    const bool taf = verbandDesTurniers(t_) == Verband::TAF;
    QList<QStringList> allg = {
        {tx("Turnier"), bezeichnung(turnierBezeichnung(eigenes_))},
        {tx("Turniernummer"), textOderStrich(eigenes_.turnierNummer)},
        {tx("Regelwerk"), q(regelwerkDesTurniers(v_, t_).name)},
        {tx("Angesetzt"), datum(eigenes_.datum) + (eigenes_.uhrzeit.empty() ? QString() : QStringLiteral(", ") + q(eigenes_.uhrzeit) + tx(" Uhr"))},
        {tx("Beginn / Ende"), zeit(t_.ablauf.beginn) + QStringLiteral(" / ") + zeit(t_.ablauf.ende)},
        {tx("Veranstalter"), textOderStrich(v_.veranstalter.name)},
        {tx("Ausrichter"), textOderStrich(v_.ausrichter.name)},
        {tx(q(leiterbezeichnung(t_))), person(v_, t_.rollen.turnierleiterId)},
        {tx("Beisitzer"), t_.rollen.beisitzerIds.empty() ? QStringLiteral("–") : person(v_, t_.rollen.beisitzerIds.front())},
        {tx("Zuschauer"), t_.ablauf.zuschauer > 0 ? QString::number(t_.ablauf.zuschauer) : QStringLiteral("–")},
        {tx("Paare gemeldet"), tx("%1 (davon %2 nachgemeldet), %3 abgemeldet").arg(n.gemeldet).arg(n.nachgemeldet).arg(n.abgemeldet)},
        {tx("Paare angetreten"), QString::number(n.angetreten)},
        {tx("Nicht angetreten"), tx("%1 entschuldigt, %2 unentschuldigt").arg(n.entschuldigt).arg(n.unentschuldigt)},
    };
    if (taf) // weder Beisitzer noch Turniernummer der ESV
        allg.removeIf([](const QStringList &z) { return z.front() == tx("Beisitzer") || z.front() == tx("Turniernummer"); });
    // C 16.3.3: ggf. Chairperson (nur wenn eingesetzt).
    if (t_.rollen.chairmanId && findeFunktionaer(v_, t_.rollen.chairmanId))
        allg.insert(taf ? 8 : 9, {tx("Chairperson"), person(v_, t_.rollen.chairmanId)});
    if (!n.gesperrt.isEmpty())
        allg.append({tx("Vorläufig gesperrt"), tx("Nr. %1").arg(n.gesperrt.join(QStringLiteral(", ")))});
    if (const QStringList liegen = nichtUebernommen(); !liegen.isEmpty() && !t_.runden.empty())
        allg.append({tx("Nicht übernommen"), tx("Nr. %1 noch im Partnerturnier gemeldet, nicht mitgetanzt").arg(liegen.join(QStringLiteral(", ")))});
    if (t_.ablauf.zustand == Ablaufzustand::Ausgefallen)
        allg.append({tx("Zustand"), tx("Turnier fällt aus")});
    return angaben(tx("Allgemeine Angaben"), allg);
}

Turnierbericht::Weiterkommen Turnierbericht::weiterkommen(std::size_t i) const
{
    const int ri = static_cast<int>(i);
    Weiterkommen w;
    if (folgtKleinesFinale(t_, ri)) {
        w.weiter = zahlEigene(direktImGrossenFinale(t_, ri));
        w.grund << tx("%1 im Großen Finale, %2 im Kleinen Finale").arg(w.weiter).arg(zahlEigene(t_.runden[i + 1].startnummern));
        return w;
    }
    if (folgtHoffnungsrunde(t_, ri)) {
        w.weiter = zahlEigene(t_.runden[i + 1].direktWeiter);
        w.grund << tx("%1 direkt weiter, %2 in der Hoffnungsrunde").arg(w.weiter).arg(zahlEigene(t_.runden[i + 1].startnummern));
        return w;
    }
    const int direkt = zahlEigene(direktQualifizierte(t_, ri));
    if (const int folge = rundeDerGewaehlten(t_, ri); folge >= 0)
        w.weiter = ohneNachgerueckte(t_.runden[static_cast<std::size_t>(folge)]) - direkt; // wie entschieden
    if (direkt > 0)
        w.grund << tx("dazu %1 direkt Qualifizierte").arg(direkt);
    return w;
}

// Welche Tänze in der Runde fehlten und wer das entschieden hat; leer, wenn alle getanzt wurden.
QString Turnierbericht::weggelassen(std::size_t i) const
{
    const Runde &r = t_.runden[i];
    const int ri = static_cast<int>(i);
    // Tänze, die der Ablauf für diese Phase vorsieht (Discofox, TAF F.2.5), hat niemand weggelassen.
    const bool nachAblauf = r.tanzwahlVon.empty() && !r.taenze.empty()
                            && r.taenze == taenzeImAblauf(t_, ri, phaseDerRunde(t_, ri), regeln());
    if (!istAuswahlrunde(r) || t_.taenze.size() <= 1 || nachAblauf)
        return {};
    const std::vector<std::string> ohne = weggelasseneTaenze(t_, r);
    if (ohne.empty())
        return {};
    QStringList namen;
    for (const std::string &tanz : ohne)
        namen << tanzName(tanz);
    return r.tanzwahlVon.empty() ? tx("Ohne %1, Entscheidung der Chairperson nicht eingetragen.").arg(namen.join(QStringLiteral(", ")))
                                 : tx("Ohne %1, entschieden von %2.").arg(namen.join(QStringLiteral(", ")), q(r.tanzwahlVon));
}

Abschnitt Turnierbericht::runden() const
{
    Abschnitt runden;
    runden.ueberschrift = tx("Runden");
    runden.spalten = {{tx("Runde"), 2.2}, {tx("Paare"), 0.8, true}, {tx("Kreuze"), 0.9, true},
                      {tx("Weiter"), 0.9, true}, {tx("Entscheidung / Begründung"), 5}};
    for (std::size_t i = 0; i < t_.runden.size(); ++i) {
        const Runde &r = t_.runden[i];
        const bool kreuz = istAuswahlrunde(r); // Ziel und Weiter nur bei Auswahlrunden
        Weiterkommen w = weiterkommen(i);
        if (const QString ohne = weggelassen(i); !ohne.isEmpty())
            w.grund << ohne;
        if (!r.schnittBegruendung.empty())
            w.grund << q(r.schnittBegruendung);
        runden.zeilen.append({{rundeName(t_, static_cast<int>(i)), QString::number(gestartet(r)),
                               kreuz ? QString::number(r.zuQualifizieren) : QStringLiteral("–"),
                               kreuz && w.weiter ? QString::number(w.weiter) : QStringLiteral("–"),
                               w.grund.join(QStringLiteral(" · "))}});
    }
    if (fuehrend_)
        runden.hinweise << tx("Kombiniertes Turnier: gemeinsam getanzt in „%1“, gezählt nur die Paare dieses Turniers. Die Kreuze gelten für das gemeinsame Feld.")
                               .arg(bezeichnung(turnierBezeichnung(t_)));
    return runden;
}

Abschnitt Turnierbericht::ausfaelle() const
{
    Abschnitt aus;
    aus.ueberschrift = tx("Ausfälle und Disqualifikationen");
    aus.spalten = {{tx("Runde"), 2}, {tx("Nr."), 0.6, true}, {tx("Paar"), 3.4},
                   {tx("Art"), 1.8}, {tx("ab Tanz"), 1.2}, {tx("Begründung"), 3.4}};
    for (std::size_t i = 0; i < t_.runden.size(); ++i) {
        const Runde &r = t_.runden[i];
        const auto &taenze = effektiveTaenze(t_, r);
        for (const Rundenausfall &a : r.ausfaelle) {
            if (!dabei(a.startnummer))
                continue;
            const Starter *s = starterMitNummer(v_, t_, a.startnummer);
            QString art = ausfallText(a.art);
            if (a.art == Ausfallart::NichtAngetreten)
                art += a.entschuldigt ? tx(" (entsch.)") : tx(" (unentsch.)");
            aus.zeilen.append({{rundeName(t_, static_cast<int>(i)), QString::number(a.startnummer), s ? paar(*s) : QString(),
                                art, a.abTanz < static_cast<int>(taenze.size()) ? tanzName(taenze[static_cast<std::size_t>(a.abTanz)]) : tx("nach der Runde"),
                                q(a.begruendung)}});
        }
    }
    return aus;
}

// F I 6.6, C 16.3.4: mittanzende Sieger und Aufsteiger als solche vermerkt.
Abschnitt Turnierbericht::sonderstarts() const
{
    Abschnitt sonder;
    sonder.ueberschrift = tx("Mittanzende Sieger und Aufsteiger");
    sonder.spalten = {{tx("Nr."), 0.6, true}, {tx("Paar"), 4}, {tx("Vermerk"), 3}};
    for (const Meldung *x : meldungen_)
        if (const Meldung &m = *x; m.sonderstart != Sonderstart::Keine && m.status != Meldestatus::Abgemeldet) {
            const Starter *s = findeStarter(v_, m.starterId);
            sonder.zeilen.append({{QString::number(m.startnummer), s ? paar(*s) : QString(), sonderstartText(m.sonderstart)}});
        }
    return sonder;
}

QString Turnierbericht::beschlussplatz(const Meldung &m, const Gesamtergebnis &g, const std::vector<Teilergebnis> &teile) const
{
    QString platz;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.startnummer == m.startnummer)
            platz = platzAusgabe(platzText(z.platz));
    for (const Teilergebnis &te : teile) // gemeinsam getanzt: Platz im eigenen Turnier
        for (const Teilzeile &z : te.zeilen)
            if (z.startnummer == m.startnummer)
                platz = platzAusgabe(platzText(z.turnier));
    return platz;
}

// D 5.5.6, F I 7.2.4: Aufstiege durch Beschluss (über die Erfassungsmaske eingetragen).
Abschnitt Turnierbericht::beschluesse() const
{
    const Beschlussrahmen rahmen = beschlussrahmen(v_, t_);
    const Gesamtergebnis g = gesamtergebnisImTurnier(t_, regeln());
    const std::vector<Teilergebnis> teile = teilergebnisse(v_, t_, g);
    Abschnitt beschluss;
    beschluss.ueberschrift = tx("Aufstieg durch Beschluss");
    beschluss.spalten = {{tx("Nr."), 0.6, true}, {tx("Paar"), 4}, {tx("Platz"), 1.1, true}, {tx("Bemerkung"), 3}};
    for (const Meldung *x : meldungen_) {
        const Meldung &m = *x;
        if (!m.beschluss.erfasst || m.status == Meldestatus::Abgemeldet)
            continue;
        const Starter *s = findeStarter(v_, m.starterId);
        QString bem = q(m.beschluss.bemerkung);
        if (const std::string f = beschlussUnzulaessig(t_, regeln(), g, m.startnummer, beschlussangaben(v_, t_));
            !f.empty())
            bem += (bem.isEmpty() ? QString() : QStringLiteral("; ")) + tx("nicht zulässig: ") + q(f);
        beschluss.zeilen.append({{QString::number(m.startnummer), s ? paar(*s) : QString(), beschlussplatz(m, g, teile), bem}});
    }
    std::vector<int> fehlend = fehlendePflichtaufstiege(t_, regeln(), g, beschlussangaben(v_, t_));
    std::erase_if(fehlend, [&](int nr) { return !dabei(nr); });
    if (!fehlend.empty()) {
        QStringList nummern;
        for (int nr : fehlend)
            nummern << QString::number(nr);
        beschluss.hinweise << tx("Plätze 1 bis 3 müssen aufsteigen (%1); nicht erfasst bei Nr. %2.")
                                  .arg(q(rahmen.fundstelle), nummern.join(QStringLiteral(", ")));
    }
    // D 5.5.6 (Erfassungsmaske) ist erst für TSO 2027 belegt; wie der Hinweis
    // auf die LTV-Bestätigung nur, wenn die Fassung diese Fundstelle kennt.
    if (!beschluss.zeilen.isEmpty() || !fehlend.empty())
        beschluss.kopfzeilen << q(rahmen.fundstelle)
                                    + (rahmen.ersatzbestaetigung.empty()
                                           ? QString()
                                           : tx("; eingetragen über die Erfassungsmaske (TSO D 5.5.6)."));
    return beschluss;
}

// F I 10.2.2/10.2.3: Vermerke wegen Schrittbegrenzung; 10.1.3: Protokoll der
// Kontrollkommission ist dem Turnierbericht beizufügen.
Abschnitt Turnierbericht::schrittbegrenzung() const
{
    Abschnitt schritt;
    schritt.kopfzeilen = schrittvermerkZeilen(t_, nur());
    if (schritt.kopfzeilen.isEmpty())
        return schritt;
    schritt.ueberschrift = tx("Schrittbegrenzung (Kontrollkommission)");
    for (const QString &h : schrittHinweisZeilen(t_, regeln()))
        schritt.kopfzeilen << tx("Hinweis: ") + h;
    schritt.hinweise << tx("Anlage: Protokoll der Kontrollkommission (TSO F I 10.1.3) ☐ beigefügt");
    return schritt;
}

// TAF H.9: Der Supervisor gibt die Verwarnung weiter, beim zweiten Verstoß folgt die Disqualifikation.
Abschnitt Turnierbericht::verwarnungen() const
{
    Abschnitt warnung;
    warnung.ueberschrift = tx("Verwarnungen (TAF H.9)");
    for (std::size_t ri = 0; ri < t_.runden.size(); ++ri)
        for (const Verwarnung &x : t_.runden[ri].verwarnungen)
            if (dabei(x.startnummer))
                warnung.kopfzeilen << tx("Nr. %1 (%2): %3").arg(x.startnummer).arg(rundeText(t_, static_cast<int>(ri)), q(x.grund));
    return warnung;
}

// TSO G I 8.3.1: Verwarnungen und Disqualifikationen wegen Trickbegrenzung (Formation), C 19.2.
Abschnitt Turnierbericht::trickbegrenzung() const
{
    Abschnitt trick;
    trick.kopfzeilen = trickvermerkZeilen(t_, nur());
    if (trick.kopfzeilen.isEmpty())
        return trick;
    trick.ueberschrift = tx("Trickbegrenzung (Turnierleitung)");
    for (const Pruefhinweis &h : pruefeTrickbegrenzung(t_, regeln()))
        trick.kopfzeilen << tx("Hinweis: ") + kernsatz(q(h.text));
    return trick;
}

// Relegation bei der Deutschen Meisterschaft (TSO I 21.3, 24.5): steht nicht im Ergebnis.
Abschnitt Turnierbericht::relegation() const
{
    Abschnitt a;
    a.ueberschrift = tx("Relegation");
    if (const std::string x = relegationsstand(t_, regeln()); !x.empty())
        a.kopfzeilen << kernsatz(q(x));
    return a;
}

QString stichrundenanlass(const Stichrunde &st)
{
    switch (st.zweck) {
    case Stichrundenzweck::PlatzEins:
        return st.platzVon > 1 ? tx("Stichrunde um Platz %1").arg(st.platzVon) : tx("Platz 1 (Gleichstand nach Skating)");
    case Stichrundenzweck::Qualifikation: return tx("Platzierungsrunde zur Qualifikation");
    case Stichrundenzweck::Relegation: return tx("Platzierungsrunde zur Relegation");
    case Stichrundenzweck::Schnitt: return tx("Kreuzgleichstand am Schnitt");
    default: return tx("Meisterschaftsqualifikation");
    }
}

QString Turnierbericht::stichrundenergebnis(const Stichrunde &st) const
{
    QString erg = stichrundenSatz(t_, st, regeln());
    if (!erg.isEmpty()) {
        for (const std::string &x : stichrundenausfallSaetze(t_, st))
            erg += QLatin1Char(' ') + kernsatz(q(x));
        return erg;
    }
    if (!stichrundeUeberholt(t_, st))
        return tx("Wertung noch nicht vollständig");
    return st.zweck == Stichrundenzweck::Meisterschaft
               ? tx("Zählt nicht: Das Ergebnis wurde geändert, die Stichrunde passt nicht mehr dazu")
               : tx("Zählt nicht: Das Ergebnis der Endrunde wurde geändert, die Paare teilen den Platz nicht mehr");
}

// Stichrunden (kern/stichrunde.h): Anlass, Ergebnis, Entscheidung.
Abschnitt Turnierbericht::stichrunden() const
{
    Abschnitt stich;
    stich.ueberschrift = tx("Stichrunden");
    stich.spalten = {{tx("Anlass"), 2.4}, {tx("Paare"), 1.6}, {tx("Ergebnis"), 5.4}};
    for (const Stichrunde &st : t_.stichrunden) {
        if (fuehrend_ && zahlEigene(st.startnummern) == 0)
            continue; // nur Paare des anderen Turniers
        QStringList nr;
        for (int n : st.startnummern)
            nr << QString::number(n);
        stich.zeilen.append({{stichrundenanlass(st), nr.join(QStringLiteral(", ")), stichrundenergebnis(st)}});
    }
    return stich;
}

// Regelgrundlage (Regel-Engine Schritt 8): Fassung, Revision, Ablauf und je
// Runde die Bausteine aus dem Schnappschuss. Eigener Abschnitt, damit die
// übrigen Abschnitte des Berichts unverändert bleiben (Vergleichslauf).
// Leerer Schnappschuss (offene letzte Runde einer Altdatei, Runde vor
// Schritt 6): aus dem Regelwerk abgeleitet wie beim Laden; „abgeleitet“ wird
// nicht ausgewiesen, sonst sähe derselbe Stand je nach Herkunft anders aus.
Abschnitt Turnierbericht::regelgrundlage() const
{
    Abschnitt rg;
    rg.ueberschrift = tx(kAbschnittRegelgrundlage);
    rg.kopfzeilen << tx("Regelwerk: %1, Revision %2")
                         .arg(q(regeln().anzeigename.empty() ? regeln().fassung : regeln().anzeigename))
                         .arg(regeln().revision);
    const Ablaufbezug b = ablaufDesTurniers(t_, regeln());
    if (b.ausfuehrbar())
        rg.kopfzeilen << (b.ablauf->implizit ? tx("Ablauf: %1 (aus den Regeln der Fassung abgeleitet)")
                                              : tx("Ablauf: %1"))
                             .arg(q(b.ablauf->name));
    else if (!b.sperrgruende.empty())
        rg.kopfzeilen << tx("Ablauf gesperrt: %1").arg(q(b.sperrgruende.front()));
    rg.spalten = {{tx("Runde"), 2}, {tx("Bausteine"), 7}};
    for (int ri = 0; ri < static_cast<int>(t_.runden.size()); ++ri) {
        const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
        const Rundenschnappschuss sn = r.schnappschuss.leer() ? schnappschussAusRegelwerk(t_, ri, regeln()) : r.schnappschuss;
        QStringList teile;
        for (const Bausteinvermerk &bv : sn.bausteine)
            teile << txk("Facette", facettenName(bv.facette)) + QStringLiteral(": ") + bausteinName(bv.kennung);
        rg.zeilen.append({{rundeText(t_, ri, regeln()), teile.isEmpty() ? QStringLiteral("–") : teile.join(QStringLiteral("; "))}});
    }
    return rg;
}

Abschnitt Turnierbericht::vermerke() const
{
    Abschnitt verm;
    verm.ueberschrift = tx("Entscheidungen und Vermerke");
    verm.spalten = {{tx("Zeit"), 1.6}, {tx("Art"), 1.6}, {tx("Text"), 6}};
    std::vector<Vermerk> vermerke = t_.ablauf.vermerke;
    if (fuehrend_) // vor der Kombination entstandene stehen noch hier
        vermerke.insert(vermerke.begin(), eigenes_.ablauf.vermerke.begin(), eigenes_.ablauf.vermerke.end());
    for (const Vermerk &m : vermerke)
        verm.zeilen.append({{zeit(m.zeitpunkt), txk("Vermerkart", m.art.c_str()), kernsatz(q(m.text))}});
    return verm;
}

// Zettel der Runde mit anderer Kreuzzahl als vorgegeben.
QStringList Turnierbericht::abweichendeZettel(int ri) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    const auto &ids = effektiveWertungsrichter(t_, r);
    QStringList zettel;
    for (std::size_t w = 0; w < ids.size(); ++w) {
        if (!zettelErfasst(t_, r, ids[w]))
            continue;
        const Wertungsrichter *x = findeWertungsrichter(v_, ids[w]);
        for (const Kreuzabweichung &a : kreuzabweichungen(t_, r, ids[w]))
            zettel << tx("%1, %2, %3: %4 statt %5")
                          .arg(rundeText(t_, ri, regeln()), x && !x->kennung.empty() ? q(x->kennung) : q(wrKennung(static_cast<int>(w))),
                               tanzName(effektiveTaenze(t_, r)[static_cast<std::size_t>(a.tanz)])).arg(a.kreuze).arg(r.zuQualifizieren);
    }
    return zettel;
}

// Welche Zettel es waren, gehört in den Bericht; ohne Abweichung auch kein allgemeiner Satz.
QStringList Turnierbericht::kreuzhinweise() const
{
    QStringList hinweise, zettel;
    for (int ri = 0; ri < static_cast<int>(t_.runden.size()); ++ri) {
        const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
        if (erfassungsart(r) != Erfassungsart::Kreuze)
            continue;
        if (r.eingabeart != Eingabeart::Kreuzsumme)
            zettel << abweichendeZettel(ri);
        else if (const Summenkontrolle k = kreuzsummenkontrolle(t_, r); k.weichtAb)
            hinweise << tx("%1: Alle Kreuze zusammen %2 statt %3, gewertet wie eingegeben.")
                            .arg(rundeText(t_, ri, regeln())).arg(k.summe).arg(k.soll);
    }
    if (!zettel.isEmpty())
        hinweise << tx("Wertungszettel mit abweichender Kreuzzahl, gewertet wie abgegeben: %1.").arg(zettel.join(QStringLiteral("; ")));
    return hinweise;
}

Abschnitt Turnierbericht::schluss(bool mitVermerken) const
{
    Abschnitt schluss;
    schluss.ueberschrift = tx("Besondere Vorkommnisse");
    // Kombiniertes Turnier: Vermerk nach TSO F I 6.2.7 (wer genehmigt hat), nur
    // bei der Ausgabe und nur, wenn verknüpft.
    const std::string kombiVermerk = kombinationsvermerk(v_, t_, englisch());
    if (fuehrend_ && !eigenes_.ablauf.vorkommnisse.empty())
        schluss.kopfzeilen << q(eigenes_.ablauf.vorkommnisse);
    if (!t_.ablauf.vorkommnisse.empty())
        schluss.kopfzeilen << q(t_.ablauf.vorkommnisse);
    else if (kombiVermerk.empty())
        schluss.kopfzeilen << (!mitVermerken && alleAusfaelle(t_).empty() ? tx("Keine.")
                                                                         : tx("Keine weiteren als die oben genannten."));
    if (!kombiVermerk.empty())
        schluss.kopfzeilen << q(kombiVermerk);
    if (zahlEigene(disqualifizierte(t_)) > 0)
        schluss.hinweise << disqualifikationsHinweis(regeln());
    if (annahmen().falscheKreuzzahlNurWarnung)
        schluss.hinweise << kreuzhinweise();
    setzeUnterschriften(schluss, v_, t_);
    schluss.zusammenhalten = true;
    return schluss;
}

QList<Abschnitt> Turnierbericht::abschnitte() const
{
    QList<Abschnitt> l{allgemein(), wertungsgericht(v_, t_)};
    // Abschnitte ohne Inhalt entfallen.
    const auto mitZeilen = [&](const Abschnitt &a) {
        if (!a.zeilen.isEmpty())
            l << a;
    };
    const auto mitKopfzeilen = [&](const Abschnitt &a) {
        if (!a.kopfzeilen.isEmpty())
            l << a;
    };
    mitZeilen(runden());
    l << eingesetzteAbschnitte(v_, t_, nur());
    mitZeilen(ausfaelle());
    mitZeilen(sonderstarts());
    mitKopfzeilen(beschluesse());
    mitKopfzeilen(schrittbegrenzung());
    mitKopfzeilen(verwarnungen());
    mitKopfzeilen(trickbegrenzung());
    mitKopfzeilen(relegation());
    mitZeilen(stichrunden());
    l << regelgrundlage();
    const Abschnitt verm = vermerke();
    mitZeilen(verm);
    l << schluss(!verm.zeilen.isEmpty());
    return l;
}

} // namespace

Dokument turnierbericht(const Veranstaltung &v, int ti, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, ti);
    Dokument d = kopf(v, ti, Liste::Turnierbericht);
    if (!d.fehler.isEmpty())
        return d;
    d.abschnitte << Turnierbericht(v, turnierVon(v, ti)).abschnitte();
    for (Abschnitt &a : d.abschnitte) // Entscheidungen mit Begründung, auch lange (TSO C 16.3.2)
        a.vollstaendig = true;
    return d;
}

// --- Startliste mit Ergebnis -------------------------------------------------------

// Platz, erreichte Runde und geschlagene Paare; leer ohne Ergebnis.
static QStringList ergebniszellen(const Turnier &t, const Ergebniszeile *z)
{
    if (!z)
        return {QString(), QString(), QString()};
    return {platzZelle(*z), z->letzteRunde >= 0 ? rundeName(t, z->letzteRunde) : QString(),
            z->geschlagen < 0 ? QStringLiteral("–") : QString::number(z->geschlagen)}; // C 16.2.2
}

// Paarname mit Sonderstart und Aufstieg durch Beschluss; `g`: Ergebnis des gemeinsamen Feldes.
static QString paarMitVermerken(const Veranstaltung &v, const Turnier &t, const Gesamtergebnis &g, const Meldung &m, const Starter *s)
{
    QString p = s ? paar(*s) : QString();
    if (const QString so = sonderstartText(m.sonderstart); !so.isEmpty())
        p += QStringLiteral(" (") + so + u')';
    if (m.status != Meldestatus::Abgemeldet && beschlussWirksam(t, regelnDesTurniers(v, t), g, m.startnummer, beschlussangaben(v, t)))
        p += QStringLiteral(" (") + tx("Aufstieg durch Beschluss") + u')'; // F I 7.2.4
    return p;
}

Dokument startlisteMitErgebnis(const Veranstaltung &v, int ti, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, ti);
    Dokument d = kopf(v, ti, Liste::StartlisteMitErgebnis);
    if (!d.fehler.isEmpty())
        return d;
    // Gemeinsam getanzt: Meldungen und Runden im führenden Turnier, hier nur die eigenen Paare mit ihren Plätzen.
    const Turnier &eigenes = turnierVon(v, ti);
    const Turnierendstand stand = endstandDesTurniers(v, eigenes);
    const Turnier &t = *stand.getanzt;
    std::vector<const Meldung *> ms;
    for (const auto &m : t.meldungen)
        if (!stand.kombiniert || ursprungDerMeldung(t, m) == eigenes.id)
            ms.push_back(&m);
    if (ms.empty()) {
        d.fehler = QSATZ("Das Turnier hat keine Meldungen.");
        return d;
    }
    const Gesamtergebnis &g = stand.ergebnis;
    const Gesamtergebnis gemeinsam = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)); // Aufstiege wie bei der Erfassung
    std::map<int, const Ergebniszeile *> nachNummer;
    for (const auto &z : g.zeilen)
        nachNummer[z.startnummer] = &z;
    std::sort(ms.begin(), ms.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    Abschnitt a;
    a.spalten = {{tx("Nr."), 0.6, true}, {tx("Paar"), 4.2}, {tx("Verein"), 3.2},
                 {tx("Status"), 1.7}, {tx("Platz"), 1.1, true}, {tx("Erreicht"), 2},
                 {tx("Geschl."), 1.0, true}};
    for (const Meldung *m : ms) {
        const Starter *s = findeStarter(v, m->starterId);
        const auto it = nachNummer.find(m->startnummer);
        a.zeilen.append({QStringList{QString::number(m->startnummer), paarMitVermerken(v, t, gemeinsam, *m, s), vereinUndLtv(t, s),
                                     startet(*m) && nieGestartet(t, m->startnummer) ? tx("nicht angetreten") : anwesenheitText(*m)}
                         + ergebniszellen(t, it == nachNummer.end() ? nullptr : it->second)});
    }
    if (stand.kombiniert)
        a.hinweise << tx("Kombiniertes Turnier: gemeinsam getanzt in „%1“, Plätze getrennt je Ursprungsturnier.").arg(bezeichnung(turnierBezeichnung(t)));
    if (g.zeilen.empty())
        a.hinweise << tx("Ergebnis liegt noch nicht vor.");
    else
        a.hinweise << geschlagenHinweisText(regelnDesTurniers(v, t));
    d.abschnitte << a;
    return d;
}

// --- Wertungstabelle gesamt --------------------------------------------------------

Dokument wertungstabelleGesamt(const Veranstaltung &v, int ti, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, ti);
    Dokument d = kopf(v, ti, Liste::WertungstabelleGesamt);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    if (t.runden.empty()) {
        d.fehler = QSATZ("Das Turnier hat noch keine Runden.");
        return d;
    }
    wertungsmatrix(d, v, t, true);
    return d;
}

// --- Qualifikationsübersicht -------------------------------------------------------

// Wie viele weiter sind, wohin die Übrigen kommen und warum so geschnitten wurde.
static QStringList qualifikationskopf(const Veranstaltung &v, const Turnier &t, int ri, int weiter)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    QStringList l;
    if (const std::string w = folgefeldWarnung(t, ri, regelnDesTurniers(v, t)); !w.empty())
        l << kernsatz(q(w));
    l << tx("%1 Paare, Kreuzvorgabe %2, weiter: %3 Paare").arg(gestartetePaare(t, r)).arg(r.zuQualifizieren).arg(weiter);
    if (folgtKleinesFinale(t, ri))
        l << tx("%1 im Großen Finale, %2 im Kleinen Finale").arg(weiter).arg(t.runden[static_cast<std::size_t>(ri) + 1].startnummern.size());
    else if (folgtHoffnungsrunde(t, ri))
        l << tx("%1 direkt weiter, %2 in der Hoffnungsrunde").arg(weiter).arg(t.runden[static_cast<std::size_t>(ri) + 1].startnummern.size());
    else if (const auto direkt = direktQualifizierte(t, ri).size(); direkt > 0)
        l << tx("dazu %1 direkt Qualifizierte").arg(direkt);
    else
        for (int j : rundenDerUebrigen(t, ri))
            l << tx("%1: %2 Paare").arg(rundeName(t, j)).arg(t.runden[static_cast<std::size_t>(j)].startnummern.size());
    if (!r.schnittBegruendung.empty())
        l << (verbandDesTurniers(t) == Verband::TAF ? tx("Begründung des Supervisors: ") : verbandDesTurniers(t) == Verband::WDSF ? tx("Begründung der Chairperson: ") : tx("Begründung des Turnierleiters: ")) + q(r.schnittBegruendung);
    return l;
}

// Stellen in r.startnummern, bester zuerst.
static std::vector<std::size_t> qualifikationsfolge(const Turnier &t, int ri, const std::vector<int> &summen)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    std::vector<std::size_t> idx(r.startnummern.size());
    std::iota(idx.begin(), idx.end(), std::size_t{0});
    const std::vector<int> dq = disqualifizierteBis(t, ri);
    const std::vector<int> da = antretendePaare(r);
    const auto abwesend = [&](std::size_t i) { return std::find(da.begin(), da.end(), r.startnummern[i]) == da.end(); };
    const auto disqualifiziert = [&](std::size_t i) { return std::binary_search(dq.begin(), dq.end(), r.startnummern[i]); };
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t x, std::size_t y) {
        if (const bool dx = disqualifiziert(x), dy = disqualifiziert(y); dx != dy)
            return dy; // Disqualifizierte ohne Platz am Ende
        const int sx = x < summen.size() ? summen[x] : 0, sy = y < summen.size() ? summen[y] : 0;
        if (sx != sy)
            return sx > sy;
        const bool ax = abwesend(x), ay = abwesend(y); // wie am Bildschirm: hinter den Angetretenen mit 0 Kreuzen
        return ax != ay ? ay : r.startnummern[x] < r.startnummern[y];
    });
    return idx;
}

// Spalte „Ergebnis“ der Paare, die nicht weiter sind.
static std::map<int, QString> ergebnisDerUebrigen(const Turnier &t, int ri)
{
    std::map<int, QString> platzAus;
    for (const auto &p : ausgeschiedenePaare(t, ri))
        platzAus[p.startnummer] = p.platzVon > 0 ? tx("ausgeschieden ") + platzBereich(p.platzVon, p.platzBis)
                                                  + (p.disqualifiziert ? u' ' + txk("Platzzelle", "D") : QString()) // R2-AG-5
                                            : tx("disqualifiziert");
    for (int nr : t.runden[static_cast<std::size_t>(ri)].startnummern)
        if (nieGestartet(t, nr))
            platzAus[nr] = tx("nicht angetreten");
    const bool hoffnung = folgtHoffnungsrunde(t, ri);
    for (int j : rundenDerUebrigen(t, ri)) // tanzen dort noch und sind nicht ausgeschieden
        for (int nr : t.runden[static_cast<std::size_t>(j)].startnummern)
            platzAus[nr] = hoffnung ? tx("Hoffnungsrunde") : rundeName(t, j);
    return platzAus;
}

static Abschnitt qualifikation(const Veranstaltung &v, const Turnier &t, int ri)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const auto spaeter = weitergekommene(t, ri);
    const auto istWeiter = [&](int nr) { return std::binary_search(spaeter.begin(), spaeter.end(), nr); };
    const bool summiert = !r.kreuzeAusRunden.empty(); // Diamond Cup: beide Runden zusammen
    const auto summen = summiert ? wertungskreuze(t, r) : rundensummen(t, r);
    const bool liegenVor = rundensummenLiegenVor(t, r);
    Abschnitt a;
    // Ziel der Gewählten; die angelegte nächste Runde kann die der Übrigen sein (Kleines Finale, Platzierungsrunde).
    const int ziel = rundeDerGewaehlten(t, ri);
    a.ueberschrift = rundeName(t, ri) + QStringLiteral(" → ") + (ziel >= 0 ? rundeName(t, ziel) : tx("nächste Runde"));
    a.kopfzeilen = qualifikationskopf(v, t, ri, static_cast<int>(std::count_if(r.startnummern.begin(), r.startnummern.end(), istWeiter)));
    a.spalten = {{tx("Nr."), 0.6, true}, {tx("Paar"), 4}, {tx("Verein"), 3.2},
                 {istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln) ? tx("Punkte") : tx("Kreuze"), summiert ? 1.6 : 0.9, true}, {tx("Ergebnis"), 3}};
    if (summiert)
        a.hinweise << tx("In Klammern stehen die Kreuze der einzelnen Runden; für Weiterkommen und Platz zählt die Summe.");
    std::map<int, QString> platzAus = ergebnisDerUebrigen(t, ri);
    for (std::size_t i : qualifikationsfolge(t, ri, summen)) {
        const int nr = r.startnummern[i];
        const Starter *s = starterMitNummer(v, t, nr);
        const bool w = istWeiter(nr);
        Zeile z;
        z.zellen << QString::number(nr) << (s ? paar(*s) : QString()) << vereinUndNation(t, s) // R4-WC-2
                 << (liegenVor && i < summen.size() ? (summiert ? q(wertungskreuzeText(t, r, nr)) : summenText(r, summen[i])) : QStringLiteral("–"))
                 << (w ? tx("weiter") : platzAus[nr]);
        z.hervorheben = w;
        a.zeilen << z;
    }
    return a;
}

Dokument qualifikationsuebersicht(const Veranstaltung &v, int ti, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, ti);
    Dokument d = kopf(v, ti, Liste::Qualifikationsuebersicht);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    for (int ri = 0; ri + 1 < static_cast<int>(t.runden.size()); ++ri)
        if (!istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]))
            d.abschnitte << qualifikation(v, t, ri);
    if (d.abschnitte.isEmpty())
        d.fehler = QSATZ("Das Turnier hat keine ausgewertete Vor- oder Zwischenrunde.");
    return d;
}

// --- Deckblatt ----------------------------------------------------------------------

// Titel: Kurzbezeichnung groß, darunter Tag, Ort, Beginn und Bezeichnung.
static Abschnitt deckblattTitel(const Veranstaltung &v, const Turnier &t)
{
    Abschnitt titel;
    QStringList kurz;
    for (const auto &s : {artzusatz(t), t.startgruppe, t.startklasse, artImNamen(t)})
        if (!s.empty())
            kurz << q(s);
    titel.ueberschrift = bezeichnung(kurz.isEmpty() ? turnierBezeichnung(t) : kurz.join(u' '));
    titel.gross = true;
    const QDate tag = QDate::fromString(q(t.datum.empty() ? v.datumVon : t.datum), Qt::ISODate);
    if (tag.isValid())
        titel.kopfzeilen << tx("am %1, dem %2")
                                .arg(QLocale(englisch() ? QLocale::English : QLocale::German).dayName(tag.dayOfWeek()),
                                     datum(t.datum.empty() ? v.datumVon : t.datum));
    const QString ort = q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort);
    if (!ort.isEmpty())
        titel.kopfzeilen << tx("in %1.").arg(ort);
    const QString titelText = t.titel.empty() ? q(v.titel) : bezeichnung(q(t.titel));
    titel.kopfzeilen << (t.uhrzeit.empty() ? titelText : q(t.uhrzeit) + QStringLiteral("  ") + titelText);
    if (verbandDesTurniers(t) != Verband::TAF && !t.turnierNummer.empty())
        titel.kopfzeilen << tx("Turniernummer ") + q(t.turnierNummer);
    return titel;
}

static Abschnitt deckblattVereine(const Veranstaltung &v)
{
    Abschnitt verein;
    verein.zusammenhalten = true;
    verein.spalten = {{QString(), 1.3}, {tx("Name"), 5}, {tx("LTV"), 0.9}};
    verein.zeilen.append({{tx("Veranstalter:"), q(v.veranstalter.name), q(v.veranstalter.ltv)}});
    verein.zeilen.append({{tx("Ausrichter:"), q(v.ausrichter.name), q(v.ausrichter.ltv)}});
    return verein;
}

static QString landVon(const Turnier &t, const Verein &x) { return q(verbandDesTurniers(t) == Verband::WDSF ? x.nation : x.ltv); }

// `getanzt`: gemeinsam getanzt das führende Turnier, sonst `t` selbst.
static Abschnitt deckblattLeitung(const Veranstaltung &v, const Turnier &t, const Turnier &getanzt)
{
    Abschnitt leitung;
    leitung.zusammenhalten = true;
    leitung.spalten = {{QString(), 1.3}, {tx("Nummer"), 1.3}, {tx("Name"), 2.6},
                       {tx("Verein"), 2.6}, {landTitel(t), 0.9}};
    const auto funktionaer = [&](const QString &rolle, int id) {
        const Funktionaer *f = id ? findeFunktionaer(v, id) : nullptr;
        leitung.zeilen.append({{rolle, f ? q(verbandsnummer(*f, t)) : QString(), f ? q(f->name) : QStringLiteral("–"),
                                f ? q(f->verein.name) : QString(), f ? landVon(t, f->verein) : QString()}});
    };
    funktionaer(verbandDesTurniers(t) == Verband::TAF ? tx("Supervisor:") : tx("Turnierleiter:"), getanzt.rollen.turnierleiterId);
    if (getanzt.rollen.beisitzerIds.empty() && verbandDesTurniers(t) != Verband::TAF)
        funktionaer(tx("Beisitzer:"), 0);
    for (int id : getanzt.rollen.beisitzerIds)
        funktionaer(tx("Beisitzer:"), id);
    if (getanzt.rollen.chairmanId && findeFunktionaer(v, getanzt.rollen.chairmanId)) // nur wenn eingesetzt
        funktionaer(tx("Chairperson:"), getanzt.rollen.chairmanId);
    return leitung;
}

static Abschnitt deckblattGericht(const Veranstaltung &v, const Turnier &t, const Turnier &getanzt)
{
    Abschnitt gericht;
    gericht.zusammenhalten = true;
    gericht.ueberschrift = tx("Wertungsrichter: (%1)").arg(aktiveWertungsrichter(getanzt));
    gericht.spalten = {{tx("Kürzel"), 0.8, false, true}, {tx("Name"), 3},
                       {tx("Verein"), 3}, {landTitel(t), 0.9}};
    for (int id : getanzt.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            gericht.zeilen.append({{q(w->kennung) + u':', istAusgefallen(getanzt, id) ? tx("%1 (ausgefallen)").arg(q(w->name)) : q(w->name), q(w->verein.name), landVon(t, w->verein)}});
    for (int id : ehemaligeWertungsrichter(getanzt))
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            gericht.zeilen.append({{q(w->kennung) + u':', (wertungsrichterErsetzt(getanzt, id) ? tx("%1 (ersetzt)") : tx("%1 (ausgefallen)")).arg(q(w->name)), q(w->verein.name), landVon(t, w->verein)}});
    return gericht;
}

static Abschnitt deckblattInhalt(const Veranstaltung &v, const Turnier &t)
{
    Abschnitt inhalt;
    inhalt.ueberschrift = tx("Inhalt der Unterlagen");
    inhalt.spalten = {{tx("Unterlage"), 4}, {tx("Beigefügt"), 1, false, true}};
    for (Liste l : {Liste::Turnierbericht, Liste::Ergebnisliste, Liste::StartlisteMitErgebnis, Liste::WertungstabelleGesamt,
                    Liste::Qualifikationsuebersicht})
        inhalt.zeilen.append({{tx(listenName(l)), QStringLiteral("☐")}});
    inhalt.zeilen.append({{tx("Wertungszettel der Wertungsrichter"), QStringLiteral("☐")}});
    setzeUnterschriften(inhalt, v, t);
    return inhalt;
}

Dokument deckblatt(const Veranstaltung &v, int ti, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, ti);
    Dokument d = kopf(v, ti, Liste::Deckblatt);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    // Gemeinsam getanzt: Es galten Leitung und Wertungsgericht des führenden Turniers.
    const Turnier *fuehrend = fuehrendesTurnier(v, t);
    const Turnier &getanzt = fuehrend ? *fuehrend : t;
    d.abschnitte << deckblattTitel(v, t) << deckblattVereine(v) << deckblattLeitung(v, t, getanzt)
                 << deckblattGericht(v, t, getanzt) << deckblattInhalt(v, t);
    return d;
}

QList<Dokument> unterlagenpaket(const Veranstaltung &v, int ti, DruckSprache sprache)
{
    QList<Dokument> l;
    for (Liste liste : {Liste::Deckblatt, Liste::Turnierbericht, Liste::Ergebnisliste, Liste::StartlisteMitErgebnis,
                        Liste::WertungstabelleGesamt, Liste::Qualifikationsuebersicht}) {
        Druckauftrag a;
        a.liste = liste;
        a.turnierIndex = ti;
        a.sprache = sprache;
        Dokument d = erzeuge(v, a);
        if (d.fehler.isEmpty())
            l << d;
    }
    // Absolute Wertung: Ergebnis und Einzelwertungen je Runde, die Wertungstabelle zeigt dort nur Summen.
    if (ti >= 0 && ti < static_cast<int>(v.turniere.size()))
        for (int ri = 0; ri < static_cast<int>(v.turniere[static_cast<std::size_t>(ti)].runden.size()); ++ri)
            for (Liste liste : {Liste::AjsErgebnis, Liste::AjsEinzelwertungen}) {
                if (!istAjsRunde(v.turniere[static_cast<std::size_t>(ti)].runden[static_cast<std::size_t>(ri)]))
                    break;
                Druckauftrag a{liste, ti, ri};
                a.sprache = sprache;
                Dokument d = erzeuge(v, a);
                if (d.fehler.isEmpty())
                    l << d;
            }
    if (ti >= 0 && ti < static_cast<int>(v.turniere.size()))
        for (int i = 0; i < static_cast<int>(v.turniere[static_cast<std::size_t>(ti)].stichrunden.size()); ++i) {
            Druckauftrag a{Liste::Stichrundenwertung, ti, i};
            a.sprache = sprache;
            Dokument d = erzeuge(v, a);
            if (d.fehler.isEmpty())
                l << d;
        }
    return l;
}

} // namespace tz
