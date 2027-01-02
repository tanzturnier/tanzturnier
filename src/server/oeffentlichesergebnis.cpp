#include "oeffentlichesergebnis.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/skating.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "server/monitorfolge.h"

#include <QJsonArray>

#include <algorithm>
#include <map>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

void setzeTaenze(QJsonObject &o, const Turnier &t, const Runde *runde, bool englisch)
{
    QJsonArray taenze, kurz; // Kurzzeichen für die Spalten am Bildschirm
    for (const auto &tanz : runde ? effektiveTaenze(t, *runde) : t.taenze) {
        taenze.append(q(tanz));
        const std::string k = englisch ? englischesTanzkuerzel(tanz) : tanzkuerzel(tanz);
        kurz.append(q(k.empty() ? tanz : k));
    }
    o["taenze"] = taenze;
    o["taenzeKurz"] = kurz;
}

void setzeNamen(QJsonObject &z, const Veranstaltung &v, const Turnier &t, int startnummer)
{
    if (const Starter *s = starterMitNummer(v, t, startnummer)) {
        z["namen"] = q(anzeigename(*s));
        z["verein"] = q(s->verein.name);
    }
}

// Nur Klassen: Punkte und Plätze sind Rechenwerte und bleiben intern (TAF F.2.8.10, D.9.2).
void setzeSichtung(QJsonObject &o, const Veranstaltung &v, const Turnier &t, const Gesamtergebnis &gesamt)
{
    QJsonArray starter;
    const std::map<int, std::string> klassen = sichtungsklassen(t);
    for (const Ergebniszeile &e : nachKlassen(t, gesamt).zeilen) {
        const auto k = klassen.find(e.startnummer);
        QJsonObject z{{"startnummer", e.startnummer}, {"klasse", k == klassen.end() ? QStringLiteral("–") : q(k->second)}};
        setzeNamen(z, v, t, e.startnummer);
        starter.append(z);
    }
    o["art"] = QStringLiteral("sichtung");
    o["taenze"] = o["taenzeKurz"] = QJsonArray();
    o["starter"] = starter;
    o["vollstaendig"] = !starter.isEmpty();
}

// Tanzwerte der Runde, je Paar in der Folge ihrer Startnummern.
struct Tanzwerte {
    bool ajs = false;
    AjsAuswertung punkte; // nur absolute Wertung
    Endergebnis plaetze;  // sonst

    // AJS 24: Im Finale zählen Plätze nach dem Skatingsystem, Punkte gibt es dort nicht.
    bool absolut() const { return ajs && punkte.art != AjsErgebnisart::Plaetze; }
    std::size_t paare() const { return ajs ? punkte.paare.size() : plaetze.plaetze.size(); }
};

Tanzwerte tanzwerteDer(const Turnier &t, const Runde &r)
{
    Tanzwerte w;
    w.ajs = erfassungsart(r) == Erfassungsart::AjsWerte;
    if (w.ajs)
        w.punkte = werteAjsRunde(t, r);
    else
        w.plaetze = werteEndrundeImTurnier(t, r).ergebnis;
    return w;
}

void setzeAjsWerte(QJsonObject &z, const AjsPaarergebnis &p, bool absolut)
{
    QJsonArray je;
    if (absolut) {
        for (const AjsTanzergebnis &d : p.taenze)
            je.append(q(ajsPunkteText(d.summe)));
        z["tanzpunkte"] = je;
        z["punkte"] = q(ajsPunkteText(p.gesamt));
        return;
    }
    if (p.letzter) // vor der Endrunde zurückgezogen: letzter Platz, keine Tanzplätze
        return;
    for (const AjsTanzergebnis &d : p.taenze)
        je.append(d.tanzplatz);
    z["tanzplaetze"] = je;
    z["summe"] = p.skating.summe;
    z["regel"] = p.skating.regel;
}

void setzeTanzwerte(QJsonObject &z, const Tanzwerte &w, std::size_t i, bool disqualifiziert)
{
    if (w.ajs) {
        if (!disqualifiziert) // ohne Punkte: Nullen ab einem Tanz verrieten, wann es geschah
            setzeAjsWerte(z, w.punkte.paare[i], w.absolut());
        return;
    }
    QJsonArray je;
    for (const auto &tanz : w.plaetze.tanzplaetze)
        je.append(tanz[i]);
    z["tanzplaetze"] = je;
    z["summe"] = w.plaetze.plaetze[i].summe;
    z["regel"] = w.plaetze.plaetze[i].regel;
}

// `teil`: Zeile im eigenen Turnier eines kombinierten, sonst nullptr.
QJsonObject platzzeile(const Gesamtergebnis &gesamt, const Ergebniszeile &e, const Teilzeile *teil)
{
    const Platzbereich platz = teil ? teil->turnier : e.platz;
    QJsonObject z{{"startnummer", e.startnummer}, {"platzText", q(teil ? teilplatzText(gesamt, *teil) : platzMitStatus(e))},
                  {"disqualifiziert", e.status == Ergebnisstatus::Disqualifiziert}, {"geteilt", platz.geteilt()}};
    if (!platz.ohnePlatz())
        z["platz"] = (platz.von + platz.bis) / 2.0;
    return z;
}

} // namespace

QJsonObject oeffentlichesErgebnis(const Veranstaltung &alle, const Turnier &dieses, bool englisch)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    const Turnier &gefragt = fassung.turnier(dieses);
    // Kombiniertes Turnier: getanzt und gewertet wird im führenden, gezeigt
    // werden nur die Starter und Plätze des gefragten Turniers (F I 7.1.10).
    const Turnier *fuehrend = fuehrendesTurnier(v, gefragt);
    const Turnier &t = fuehrend ? *fuehrend : gefragt;
    QJsonObject o{{"turnier", gefragt.id}, {"titel", q(gefragt.titel)}, {"vollstaendig", false},
                  {"taenze", QJsonArray()}, {"starter", QJsonArray()}};
    // Öffentlich erst nach Abschluss des Turniers (wie der Saalmonitor);
    // die Vollständigkeit prüft der Rest dieser Funktion.
    if (!turnierAbgeschlossen(t))
        return o;
    // Platzierungsrunde des Turniers (kern/verfahren.h).
    const Runde *runde = platzierungsrunde(t);
    setzeTaenze(o, t, runde, englisch);
    if (!runde || !ergebnisFreigegeben(t))
        return o;

    // Tanzwerte aus der Runde wie Druck, HTML und ESV (mit Lifts und Ausfällen),
    // absolute Wertung als Punkte. Nur Summen, keine Einzelwertungen.
    const Rundenergebnis rg = werteRunde(t, *runde);
    if (!rg.vollstaendig || !rg.auswertbar)
        return o;
    const Tanzwerte werte = tanzwerteDer(t, *runde);
    if (werte.paare() != runde->startnummern.size())
        return o;

    // Platz und Reihenfolge aus dem Gesamtergebnis wie Saalmonitor und
    // Ergebnisliste: Dort sind Disqualifikation (je Regelwerk ohne Platz,
    // Letzter der Runde oder aufgerückt) und Stichrunden eingearbeitet.
    const Gesamtergebnis gesamt = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
    if (istSichtung(t)) {
        setzeSichtung(o, v, t, gesamt);
        return o;
    }
    const std::vector<Teilergebnis> teile = vollstaendigeTeilergebnisse(v, t, gesamt);
    std::map<int, const Teilzeile *> eigene;
    for (const Teilergebnis &te : teile)
        if (te.turnierId == gefragt.id)
            for (const Teilzeile &x : te.zeilen)
                eigene.emplace(x.startnummer, &x);
    QJsonArray starter;
    for (const Ergebniszeile &e : gesamt.zeilen) {
        const auto teil = eigene.find(e.startnummer);
        if (!teile.empty() && teil == eigene.end())
            continue; // Starter des anderen Turniers
        const auto it = std::find(runde->startnummern.begin(), runde->startnummern.end(), e.startnummer);
        if (it == runde->startnummern.end())
            continue; // früher ausgeschieden
        QJsonObject z = platzzeile(gesamt, e, teile.empty() ? nullptr : teil->second);
        setzeNamen(z, v, t, e.startnummer);
        setzeTanzwerte(z, werte, static_cast<std::size_t>(it - runde->startnummern.begin()), e.status == Ergebnisstatus::Disqualifiziert);
        starter.append(z);
    }
    if (starter.isEmpty())
        return o;
    o["art"] = werte.absolut() ? QStringLiteral("absolut") : QStringLiteral("skating");
    if (!teile.empty())
        o["gemeinsam"] = true; // Tanzplätze und Summen gelten im gemeinsamen Feld
    o["starter"] = starter;
    o["vollstaendig"] = true;
    return o;
}

} // namespace tz
