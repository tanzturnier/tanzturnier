#include "monitorfolge.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/paarsperre.h"
#include "kern/satz.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/solofinale.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/rundenablauf.h"
#include "kern/programm.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <cstddef>
#include <initializer_list>

namespace tz {

const char *bildschirmartKennung(Bildschirmart a)
{
    switch (a) {
    case Bildschirmart::Titel: return "titel";
    case Bildschirmart::Auslosung: return "auslosung";
    case Bildschirmart::Qualifizierte: return "qualifizierte";
    case Bildschirmart::Ausgeschiedene: return "ausgeschiedene";
    case Bildschirmart::Ergebnis: return "ergebnis";
    case Bildschirmart::Startliste: return "startliste";
    case Bildschirmart::Zeitplan: return "zeitplan";
    }
    return "titel";
}

std::string turnierTitel(const Turnier &t)
{
    if (!t.titel.empty()) {
        // Wie anzeigeTitel() im Turnierfenster (src/app/seiten.cpp): ein
        // vorangestelltes Turnierdatum „TT.MM.“ entfällt, der Rest bleibt.
        const QString original = QString::fromStdString(t.titel).trimmed();
        const QDate d = QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate);
        if (d.isValid()) {
            const QString tag = d.toString(QStringLiteral("dd.MM."));
            if (original.startsWith(tag)) {
                QString kurz = original.mid(tag.size()).trimmed();
                if (kurz.startsWith(QLatin1Char(',')))
                    kurz = kurz.mid(1).trimmed();
                if (!kurz.isEmpty())
                    return kurz.toStdString();
            }
        }
        return original.toStdString();
    }
    std::string s;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *teil : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!teil->empty())
            s += (s.empty() ? "" : " ") + *teil;
    return s.empty() ? satz("Turnier %1", t.id) : s;
}

std::string turnierTitel(const Veranstaltung &v, const Turnier &t)
{
    const std::string s = turnierTitel(t);
    const bool doppelt = !t.turnierform.empty() && std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
        return x.id != t.id && x.turnierform != t.turnierform && turnierTitel(x) == s;
    });
    return doppelt ? s + " " + t.turnierform : s;
}

bool endrundeAuswertbar(const Turnier &t)
{
    return platzierungAusgewertet(t);
}

namespace {

// Was der Monitor über ein Turnier wissen darf.
enum class Monitorlage { Nichts, Laeuft, Abgeschlossen, NichtBegonnen };

Monitorlage lageDes(const Turnier &t)
{
    switch (t.ablauf.zustand) {
    case Ablaufzustand::Laeuft: return Monitorlage::Laeuft;
    case Ablaufzustand::Abgeschlossen: return Monitorlage::Abgeschlossen;
    case Ablaufzustand::NichtBegonnen: return Monitorlage::NichtBegonnen;
    case Ablaufzustand::Ausgefallen: return Monitorlage::Nichts;
    case Ablaufzustand::Unbestimmt: break;
    }
    // Alte Dateien: nur die eindeutigen Fälle; „läuft“ ohne geführten
    // Ablauf sagt nicht, ob eine Entscheidung schon feststeht.
    switch (turnierstand(t).zustand) {
    case Turnierzustand::Abgeschlossen: return Monitorlage::Abgeschlossen;
    case Turnierzustand::NichtBegonnen: return t.runden.empty() ? Monitorlage::NichtBegonnen : Monitorlage::Nichts;
    case Turnierzustand::Laeuft:
    case Turnierzustand::Ausgefallen: break;
    }
    return Monitorlage::Nichts;
}

int zahl(std::size_t n)
{
    return static_cast<int>(n);
}

std::string paareText(std::size_t n)
{
    return satz("%1 Starter", n);
}

Monitorzeile zeileFuer(const Veranstaltung &v, const Turnier &t, int nummer)
{
    Monitorzeile z;
    z.startnummer = nummer;
    if (const Starter *s = starterMitNummer(v, t, nummer)) {
        z.name = anzeigename(*s);
        z.verein = s->verein.name;
        if (z.verein.empty() && verbandDesTurniers(t) == Verband::WDSF)
            z.verein = s->verein.nation; // WDSF: Die Paare starten für ihre Nation
    }
    return z;
}

// Titel über allem, was beteiligte Turniere gemeinsam tanzen: „A / B“.
std::string gemeinsamerTitel(const Veranstaltung &v, const Turnier &t)
{
    std::string s = turnierTitel(v, t);
    for (const Turnier *p : partnerturniere(v, t))
        s += " / " + turnierTitel(v, *p);
    return s;
}

int rasterzeilen(const Monitorauswahl &a) { return a.zeilen > 0 ? a.zeilen : kZeilenRaster; }

// Teilt Zeilenlisten in Bildschirme zu höchstens `je` Zeilen.
void haengeZeilenAn(std::vector<Bildschirm> &aus, const Bildschirm &vorlage, const std::vector<Monitorzeile> &zeilen,
                    int je)
{
    if (zeilen.empty())
        return;
    const std::size_t schritt = static_cast<std::size_t>(std::max(1, je));
    const int teile = zahl((zeilen.size() + schritt - 1) / schritt);
    for (std::size_t i = 0; i < zeilen.size(); i += schritt) {
        Bildschirm b = vorlage;
        const std::size_t ende = std::min(zeilen.size(), i + schritt);
        b.zeilen.assign(zeilen.begin() + static_cast<std::ptrdiff_t>(i), zeilen.begin() + static_cast<std::ptrdiff_t>(ende));
        b.teil = zahl(i / schritt) + 1;
        b.teile = teile;
        aus.push_back(std::move(b));
    }
}

void haengeNummernAn(std::vector<Bildschirm> &aus, const Bildschirm &vorlage, const std::vector<int> &nummern, int je)
{
    if (nummern.empty())
        return;
    const std::size_t schritt = static_cast<std::size_t>(std::max(1, je));
    const int teile = zahl((nummern.size() + schritt - 1) / schritt);
    for (std::size_t i = 0; i < nummern.size(); i += schritt) {
        Bildschirm b = vorlage;
        const std::size_t ende = std::min(nummern.size(), i + schritt);
        b.nummern.assign(nummern.begin() + static_cast<std::ptrdiff_t>(i), nummern.begin() + static_cast<std::ptrdiff_t>(ende));
        b.teil = zahl(i / schritt) + 1;
        b.teile = teile;
        aus.push_back(std::move(b));
    }
}

// Gruppen auf Bildschirme verteilen: je Bildschirm höchstens `zeilen`
// Rasterzeilen; zu große Gruppen werden zuvor geteilt.
void haengeGruppenAn(std::vector<Bildschirm> &aus, const Bildschirm &vorlage, const std::vector<Monitorgruppe> &gruppen,
                     int zeilen)
{
    const std::size_t maxNummern = static_cast<std::size_t>(std::max(1, zeilen) * kNummernJeZeile);
    std::vector<Monitorgruppe> stuecke;
    for (const Monitorgruppe &g : gruppen) {
        for (std::size_t i = 0; i < g.nummern.size(); i += maxNummern) {
            Monitorgruppe s;
            s.name = i == 0 ? g.name : satz("%1 (Fortsetzung)", g.name);
            const std::size_t ende = std::min(g.nummern.size(), i + maxNummern);
            s.nummern.assign(g.nummern.begin() + static_cast<std::ptrdiff_t>(i),
                             g.nummern.begin() + static_cast<std::ptrdiff_t>(ende));
            stuecke.push_back(std::move(s));
        }
    }
    std::vector<std::vector<Monitorgruppe>> seiten;
    int belegt = 0;
    for (Monitorgruppe &s : stuecke) {
        // Jede Gruppe braucht eine Zeile für den Namen und ihre Rasterzeilen.
        const int bedarf = 1 + zahl((s.nummern.size() + kNummernJeZeile - 1) / kNummernJeZeile);
        if (seiten.empty() || (belegt > 0 && belegt + bedarf > zeilen)) {
            seiten.emplace_back();
            belegt = 0;
        }
        seiten.back().push_back(std::move(s));
        belegt += bedarf;
    }
    const int teile = zahl(seiten.size());
    for (std::size_t i = 0; i < seiten.size(); ++i) {
        Bildschirm b = vorlage;
        b.gruppen = std::move(seiten[i]);
        b.teil = zahl(i) + 1;
        b.teile = teile;
        aus.push_back(std::move(b));
    }
}

// Auslosung der Runde `ri`, nur wenn sie gespeichert ist und zum Starterfeld passt.
void auslosungsBildschirme(std::vector<Bildschirm> &aus, const Veranstaltung &v, const Turnier &t, int ri, const Monitorauswahl &a)
{
    if (ri < 0 || ri >= zahl(t.runden.size()))
        return;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (r.auslosung.herkunft == Losherkunft::Keine || r.auslosung.gruppen.empty() || !auslosungPasst(t, r))
        return;
    const auto &los = r.auslosung.gruppen;
    const auto &taenze = effektiveTaenze(t, r);
    if (hatSolotaenze(t, r)) { // Finale mit Solotänzen: nur deren Startfolge, die Gruppentänze tanzen alle gemeinsam
        for (std::size_t d = 0; d < taenze.size(); ++d) {
            Monitorgruppe g;
            g.name = satz("Startreihenfolge");
            g.nummern = solofolge(t, r, static_cast<int>(d));
            if (g.nummern.empty())
                continue;
            Bildschirm b;
            b.art = Bildschirmart::Auslosung;
            b.dauer = a.dauerAuslosung;
            b.turnier = turnierTitel(v, t);
            b.ueberschrift = satz("%1 – Startreihenfolge", rundenName(t, ri));
            b.untertitel = satz("%1 (solo)", taenze[d]);
            haengeGruppenAn(aus, b, {std::move(g)}, rasterzeilen(a));
        }
        return;
    }
    bool alleGleich = !r.auslosung.jeTanz;
    if (!alleGleich)
        alleGleich = std::all_of(los.begin(), los.end(), [&](const auto &tanz) { return tanz == los.front(); });
    const std::size_t anzahl = alleGleich ? 1 : los.size();
    for (std::size_t d = 0; d < anzahl; ++d) {
        auto tanz = los[d];
        const bool reihenfolge = std::all_of(tanz.begin(), tanz.end(), [](const auto &g) { return g.size() == 1; });
        std::vector<Monitorgruppe> gruppen;
        if (reihenfolge) {
            Monitorgruppe g;
            g.name = satz("Startreihenfolge");
            const std::vector<int> da = antretendePaare(r); // Zurückgezogene behalten nur ihren Platz für die Rücknahme
            for (const auto &x : tanz)
                if (std::find(da.begin(), da.end(), x.front()) != da.end())
                    g.nummern.push_back(x.front());
            gruppen.push_back(std::move(g));
        } else {
            const std::vector<int> da = antretendePaare(r);
            for (std::size_t i = 0; i < tanz.size(); ++i)
                std::erase_if(tanz[i], [&](int nr) { return std::find(da.begin(), da.end(), nr) == da.end(); });
            for (std::size_t i = 0; i < tanz.size(); ++i)
                gruppen.push_back(Monitorgruppe{satz("Gruppe %1", i + 1), tanz[i]});
        }
        Bildschirm b;
        b.art = Bildschirmart::Auslosung;
        b.dauer = a.dauerAuslosung;
        b.turnier = gemeinsamerTitel(v, t);
        b.ueberschrift = reihenfolge ? satz("%1 – Startreihenfolge", rundenName(t, ri)) : satz("%1 – Gruppeneinteilung", rundenName(t, ri));
        if (alleGleich)
            b.untertitel = los.size() > 1 || taenze.size() > 1 ? satz("für alle Tänze") : (taenze.empty() ? std::string() : taenze.front());
        else
            b.untertitel = d < taenze.size() ? taenze[d] : satz("Tanz %1", d + 1);
        haengeGruppenAn(aus, b, gruppen, rasterzeilen(a));
    }
}

// Qualifizierte (und Ausgeschiedene) der Kreuzrunde `k`. Entschieden ist sie
// erst, wenn die Folgerunde angelegt ist (die Turnierleitung hat den Schnitt
// gesetzt); ein Schnitt ohne Folgerunde zeigt nichts (Korrekturfall).
void qualifikationsBildschirme(std::vector<Bildschirm> &aus, const Veranstaltung &v, const Turnier &t, int k,
                               const Monitorauswahl &a)
{
    const int n = zahl(t.runden.size());
    if (k < 0 || k + 1 >= n)
        return;
    const Runde &r = t.runden[static_cast<std::size_t>(k)];
    // Im Ablauf angelegt nennt die Hoffnungsrunde die direkt Qualifizierten; nur erkannt (Import) stehen sie noch nicht fest.
    const bool hoffnung = folgtHoffnungsrunde(t, k);
    if (!istAuswahlrunde(r) || (!hoffnung && (istHoffnungsrunde(t, k + 1) || folgerundeOhneBeste(t, k))))
        return;
    // Nicht einfach das Feld der nächsten Runde: Das kann das Kleine Finale der Übrigen sein.
    const std::vector<int> weiter = weitergekommene(t, k);
    if (weiter.empty())
        return;
    // OP-1: Passt das gespeicherte Feld nicht mehr zu den Wertungen, öffentlich nichts davon zeigen.
    if (!folgefeldWarnung(t, k, regelnDesTurniers(v, t)).empty()) {
        Bildschirm b;
        b.art = Bildschirmart::Qualifizierte;
        b.dauer = a.dauerQualifizierte;
        b.turnier = gemeinsamerTitel(v, t);
        b.ueberschrift = satz("Ergebnis wird geprüft");
        aus.push_back(b);
        return;
    }
    const std::string diese = rundenName(t, k);
    const bool finale = diese.ends_with("finale"); // WDSF: „Halbfinale“, „Viertelfinale“
    if (a.qualifizierte) {
        Bildschirm b;
        b.art = Bildschirmart::Qualifizierte;
        b.dauer = a.dauerQualifizierte;
        b.turnier = gemeinsamerTitel(v, t);
        b.ueberschrift = hoffnung ? satz("Direkt qualifiziert für %1", zielDerGewaehlten(t, k)) : satz("Qualifiziert für %1", zielDerGewaehlten(t, k));
        b.untertitel = finale ? satz("nach dem %1 · %2", diese, paareText(weiter.size()))
                              : satz("nach der %1 · %2", diese, paareText(weiter.size()));
        if (const std::size_t direkt = direktQualifizierte(t, k).size(); direkt > 0)
            b.untertitel += satz(" · dazu %1 direkt qualifiziert", direkt);
        haengeNummernAn(aus, b, weiter, rasterzeilen(a) * kNummernJeZeile);
        if (hoffnung) { // die Übrigen sind nicht ausgeschieden
            std::vector<int> uebrige = t.runden[static_cast<std::size_t>(k) + 1].startnummern;
            std::sort(uebrige.begin(), uebrige.end());
            b.ueberschrift = satz("In der Hoffnungsrunde");
            b.untertitel = paareText(uebrige.size());
            haengeNummernAn(aus, b, uebrige, rasterzeilen(a) * kNummernJeZeile);
        }
        // OP-2: Kleines Finale oder Platzierungsrunde der Übrigen mit ihrem Namen.
        for (int j : rundenDerUebrigen(t, k)) {
            if (hoffnung && j == k + 1)
                continue;
            std::vector<int> feld = t.runden[static_cast<std::size_t>(j)].startnummern;
            std::sort(feld.begin(), feld.end());
            b.ueberschrift = rundenName(t, j);
            b.untertitel = paareText(feld.size());
            haengeNummernAn(aus, b, feld, rasterzeilen(a) * kNummernJeZeile);
        }
    }
    if (a.ausgeschiedene) {
        const std::vector<int> spaeter = nummernSpaetererRunden(t, k);
        std::vector<int> raus;
        for (int nr : r.startnummern)
            if (!std::binary_search(spaeter.begin(), spaeter.end(), nr))
                raus.push_back(nr);
        std::sort(raus.begin(), raus.end());
        std::vector<Monitorzeile> zeilen;
        for (int nr : raus)
            zeilen.push_back(zeileFuer(v, t, nr));
        Bildschirm b;
        b.art = Bildschirmart::Ausgeschiedene;
        b.dauer = a.dauerAusgeschiedene;
        b.turnier = gemeinsamerTitel(v, t);
        b.ueberschrift = finale ? satz("Ausgeschieden im %1", diese) : satz("Ausgeschieden in der %1", diese);
        b.untertitel = paareText(zeilen.size());
        haengeZeilenAn(aus, b, zeilen, a.zeilen > 0 ? a.zeilen : kZeilenNamen);
    }
}

void laufendeBildschirme(std::vector<Bildschirm> &aus, const Veranstaltung &v, const Turnier &t,
                         const Monitorauswahl &a)
{
    const int n = zahl(t.runden.size());
    const int ri = t.ablauf.runde;
    if (ri < 0 || ri >= n)
        return;
    switch (t.ablauf.schritt) {
    case Ablaufschritt::Wertung:
        if (feldZurueckgehalten(t, ri, regelnDesTurniers(v, t))) // OP-1: statt des Felds der Hinweis
            qualifikationsBildschirme(aus, v, t, ri - 1, a);
        else if (a.auslosung)
            auslosungsBildschirme(aus, v, t, ri, a);
        break;
    case Ablaufschritt::Qualifikation: // Folgerunde schon angelegt (Korrektur)
        qualifikationsBildschirme(aus, v, t, ri, a);
        break;
    case Ablaufschritt::Rundenermittlung: // Runde ri wird vorbereitet, ri − 1 ist entschieden
        qualifikationsBildschirme(aus, v, t, ri - 1, a);
        break;
    case Ablaufschritt::Pruefung:
    case Ablaufschritt::Checkin:
    case Ablaufschritt::Endrundenergebnis: // Siegerehrung steht aus
    case Ablaufschritt::Turnierende: break;
    }
}

// Ergebnis nur mit vollständig und fehlerfrei auswertbarer Endrunde.
void ergebnisBildschirme(std::vector<Bildschirm> &aus, const Veranstaltung &v, const Turnier &t, const Monitorauswahl &a, int nurTurnierId)
{
    if (!endrundeAuswertbar(t))
        return;
    const Gesamtergebnis g = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
    // Kombiniertes Turnier: je Turnier ein eigenes Ergebnis (F I 7.1.10), wie im HTML-Export.
    const std::vector<Teilergebnis> teile = vollstaendigeTeilergebnisse(v, t, g);
    for (const Teilergebnis &te : teile) {
        if (nurTurnierId != 0 && te.turnierId != nurTurnierId)
            continue;
        const auto u = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == te.turnierId; });
        std::vector<Monitorzeile> zeilen;
        for (const Teilzeile &x : te.zeilen) {
            Monitorzeile z = zeileFuer(v, t, x.startnummer);
            z.platz = teilplatzText(g, x);
            zeilen.push_back(std::move(z));
        }
        Bildschirm b;
        b.art = Bildschirmart::Ergebnis;
        b.dauer = a.dauerErgebnis;
        b.turnier = u == v.turniere.end() ? te.titel : turnierTitel(v, *u);
        b.ueberschrift = satz("Endergebnis");
        b.untertitel = paareText(zeilen.size());
        haengeZeilenAn(aus, b, zeilen, a.zeilen > 0 ? a.zeilen : kZeilenNamen);
    }
    if (!teile.empty())
        return;
    const std::map<int, std::string> klassen = sichtungsklassen(t); // Sichtung: Klasse statt Platz
    std::vector<Monitorzeile> zeilen;
    for (const Ergebniszeile &e : nachKlassen(t, g).zeilen) {
        Monitorzeile z = zeileFuer(v, t, e.startnummer);
        const auto k = klassen.find(e.startnummer);
        z.platz = k != klassen.end() ? k->second : platzMitStatus(e);
        zeilen.push_back(std::move(z));
    }
    Bildschirm b;
    b.art = Bildschirmart::Ergebnis;
    b.dauer = a.dauerErgebnis;
    b.turnier = gemeinsamerTitel(v, t);
    b.ueberschrift = satz("Endergebnis");
    b.untertitel = paareText(zeilen.size());
    haengeZeilenAn(aus, b, zeilen, a.zeilen > 0 ? a.zeilen : kZeilenNamen);
}

void startlistenBildschirme(std::vector<Bildschirm> &aus, const Veranstaltung &v, const Turnier &t,
                            const Monitorauswahl &a)
{
    std::vector<int> nummern;
    for (const Meldung &m : t.meldungen)
        if (m.status != Meldestatus::Abgemeldet && m.startnummer > 0)
            nummern.push_back(m.startnummer);
    std::sort(nummern.begin(), nummern.end());
    std::vector<Monitorzeile> zeilen;
    for (int nr : nummern)
        zeilen.push_back(zeileFuer(v, t, nr));
    if (startnummernVerdeckt(v, t)) { // R2-DTV-1: nach Namen, ohne Nummer
        std::stable_sort(zeilen.begin(), zeilen.end(), [](const Monitorzeile &a, const Monitorzeile &b) { return a.name < b.name; });
        for (Monitorzeile &z : zeilen)
            z.startnummer = 0;
    }
    Bildschirm b;
    b.art = Bildschirmart::Startliste;
    b.dauer = a.dauerStartliste;
    b.turnier = gemeinsamerTitel(v, t);
    b.ueberschrift = satz("Startliste");
    b.untertitel = t.uhrzeit.empty() ? paareText(zeilen.size())
                                       : satz("Beginn %1 Uhr · %2", t.uhrzeit, paareText(zeilen.size()));
    haengeZeilenAn(aus, b, zeilen, a.zeilen > 0 ? a.zeilen : kZeilenNamen);
}

// Je Fläche der laufende und die nächsten Blöcke, so viele wie auf einen Bildschirm passen.
void zeitplanBildschirme(std::vector<Bildschirm> &aus, const Veranstaltung &v, const Monitorauswahl &a, const std::string &jetzt)
{
    const Programm p = berechneProgramm(v, programmtag(v, jetzt), jetzt, a.englisch, a.flaecheId);
    for (const Programmflaeche &f : p.flaechen) {
        Bildschirm b;
        b.art = Bildschirmart::Zeitplan;
        b.dauer = a.dauerZeitplan;
        b.turnier = f.name.empty() ? satz("Zeitplan") : (a.englisch ? "Floor " : "Fläche ") + f.name; // kein Turniertitel, den antwortsprache.h übersetzt
        b.ueberschrift = f.name.empty() ? std::string() : satz("Zeitplan");
        for (const Programmpunkt &x : f.punkte) {
            if (x.stand == Prognosezeit::Stand::Beendet)
                continue;
            if (b.bloecke.size() >= static_cast<std::size_t>(rasterzeilen(a)))
                break;
            const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
            b.bloecke.push_back({x.start.size() >= 16 ? x.start.substr(11, 5) : "", t == v.turniere.end() ? "" : turnierTitel(v, *t),
                                 x.text, x.stand == Prognosezeit::Stand::Laeuft});
        }
        // Anderer Tag: Datum dazu, sonst hielte man die Zeiten für heutige.
        if (p.tag.substr(0, 10) != jetzt.substr(0, 10) && p.tag.size() >= 10)
            b.untertitel = satz("am %1.%2.", p.tag.substr(8, 2), p.tag.substr(5, 2));
        if (!b.bloecke.empty())
            aus.push_back(std::move(b));
    }
}

// Gehört das Turnier zum heutigen Tag? Ohne eigenes Datum gilt der Zeitraum
// der Veranstaltung (ohne Angaben dort: ja).
bool istHeute(const Veranstaltung &v, const Turnier &t, const std::string &heute)
{
    if (!t.datum.empty())
        return t.datum == heute;
    if (v.datumVon.empty())
        return true;
    const std::string &bis = v.datumBis.empty() ? v.datumVon : v.datumBis;
    return v.datumVon <= heute && heute <= bis;
}

std::string tagDavor(const std::string &heute)
{
    return QDate::fromString(QString::fromStdString(heute), Qt::ISODate).addDays(-1).toString(Qt::ISODate).toStdString();
}

Monitorauswahl begrenzt(Monitorauswahl a)
{
    if (a.zeilen != 0)
        a.zeilen = std::clamp(a.zeilen, 4, 30);
    a.letzteAbgeschlossene = std::clamp(a.letzteAbgeschlossene, 0, 20);
    for (int *d : {&a.dauerTitel, &a.dauerAuslosung, &a.dauerQualifizierte, &a.dauerAusgeschiedene, &a.dauerErgebnis,
                   &a.dauerStartliste, &a.dauerZeitplan})
        *d = std::clamp(*d, 3, 120);
    return a;
}

} // namespace

std::string teilplatzText(const Gesamtergebnis &g, const Teilzeile &z)
{
    const auto e = std::find_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &x) { return x.startnummer == z.startnummer; });
    const bool dq = e != g.zeilen.end() && e->status == Ergebnisstatus::Disqualifiziert;
    return (z.turnier.ohnePlatz() ? std::string() : platzText(z.turnier)) + (dq ? (z.turnier.ohnePlatz() ? "D" : " D") : "");
}

std::vector<Teilergebnis> vollstaendigeTeilergebnisse(const Veranstaltung &v, const Turnier &t, const Gesamtergebnis &g)
{
    std::vector<Teilergebnis> teile = teilergebnisse(v, t, g);
    std::size_t n = 0;
    for (const Teilergebnis &te : teile)
        n += te.zeilen.size();
    return n == g.zeilen.size() ? teile : std::vector<Teilergebnis>();
}

bool turnierAbgeschlossen(const Turnier &t)
{
    return lageDes(t) == Monitorlage::Abgeschlossen;
}

bool ergebnisFreigegeben(const Turnier &t)
{
    return lageDes(t) == Monitorlage::Abgeschlossen && endrundeAuswertbar(t);
}

Monitorfolge monitorfolge(const Veranstaltung &alle, const Monitorauswahl &auswahl, const std::string &jetzt)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    const std::string heute = jetzt.substr(0, 10);
    const Monitorauswahl a = begrenzt(auswahl);
    Monitorfolge f;
    f.titel = v.titel;

    std::vector<Bildschirm> laufend;
    std::vector<std::pair<std::string, std::vector<Bildschirm>>> fertig; // Ende, Bildschirme
    const auto behandle = [&](const Turnier &t, bool ausdruecklich, int nurTurnierId = 0) {
        const std::size_t vorher = laufend.size(), vorherFertig = fertig.size();
        switch (lageDes(t)) {
        case Monitorlage::Laeuft: laufendeBildschirme(laufend, v, t, a); break;
        case Monitorlage::Abgeschlossen:
            if (a.ergebnis) {
                std::vector<Bildschirm> b;
                ergebnisBildschirme(b, v, t, a, nurTurnierId);
                if (!b.empty())
                    fertig.emplace_back(t.ablauf.ende, std::move(b));
            }
            break;
        case Monitorlage::NichtBegonnen:
            if (ausdruecklich && a.startliste)
                startlistenBildschirme(laufend, v, t, a);
            break;
        case Monitorlage::Nichts: break;
        }
        if (verbandDesTurniers(t) == Verband::WDSF) {
            for (std::size_t i = vorher; i < laufend.size(); ++i)
                laufend[i].englisch = true;
            for (std::size_t i = vorherFertig; i < fertig.size(); ++i)
                for (Bildschirm &b : fertig[i].second)
                    b.englisch = true;
        }
    };

    if (!a.turnierIds.empty()) {
        // Ausdrückliche Wahl: in der angegebenen Reihenfolge, ohne Datums- und Anzahlgrenze.
        std::vector<int> gesehen;
        for (int id : a.turnierIds) {
            if (std::find(gesehen.begin(), gesehen.end(), id) != gesehen.end())
                continue;
            gesehen.push_back(id);
            for (const Turnier &t : v.turniere)
                if (t.id == id) {
                    // Partner eines kombinierten Turniers: getanzt wird im führenden.
                    if (const Turnier *k = fuehrendesTurnier(v, t)) {
                        if (std::find(a.turnierIds.begin(), a.turnierIds.end(), k->id) != a.turnierIds.end())
                            continue; // zeigt das führende schon
                        behandle(*k, true, t.id);
                    } else {
                        behandle(t, true);
                    }
                    // Ergebnisse gleich anhängen, damit die Reihenfolge der Wahl gilt.
                    for (auto &e : fertig)
                        for (auto &b : e.second)
                            laufend.push_back(std::move(b));
                    fertig.clear();
                }
        }
    } else {
        for (const auto &tag : turniereNachTagen(v))
            for (int i : tag.second) {
                const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
                // R2-DB-4: Über Mitternacht bleibt stehen, was vom Vortag noch läuft oder heute endete.
                const bool gestern = !t.datum.empty() && t.datum == tagDavor(heute)
                                     && (lageDes(t) == Monitorlage::Laeuft || t.ablauf.ende.starts_with(heute));
                if (!istHeute(v, t, heute) && !gestern)
                    continue;
                if (a.flaecheId > 0 && t.flaecheId != a.flaecheId)
                    continue;
                behandle(t, false);
            }
        // Zuletzt beendete zuerst; ohne Ende ans Ende der Liste.
        std::stable_sort(fertig.begin(), fertig.end(), [](const auto &x, const auto &y) {
            if (x.first.empty() != y.first.empty())
                return y.first.empty();
            return x.first > y.first;
        });
        if (fertig.size() > static_cast<std::size_t>(a.letzteAbgeschlossene))
            fertig.resize(static_cast<std::size_t>(a.letzteAbgeschlossene));
    }

    if (a.titel && !v.titel.empty()) {
        Bildschirm b;
        b.art = Bildschirmart::Titel;
        b.dauer = a.dauerTitel;
        b.ueberschrift = v.titel;
        std::string unter = v.turnierstaette.name;
        if (!v.turnierstaette.ort.empty())
            unter += (unter.empty() ? "" : ", ") + v.turnierstaette.ort;
        b.untertitel = unter;
        f.bildschirme.push_back(std::move(b));
    }
    for (auto &b : laufend)
        f.bildschirme.push_back(std::move(b));
    if (a.zeitplan)
        zeitplanBildschirme(f.bildschirme, v, a, jetzt);
    for (auto &e : fertig)
        for (auto &b : e.second)
            f.bildschirme.push_back(std::move(b));
    // Nur der Titel: nichts Wichtiges zu zeigen, die Seite zeigt die ruhige Tafel.
    if (f.bildschirme.size() == 1 && f.bildschirme.front().art == Bildschirmart::Titel)
        f.bildschirme.clear();
    return f;
}

Monitorauswahl monitorauswahlAus(const QUrlQuery &q)
{
    Monitorauswahl a;
    const auto liste = [&](const char *name) {
        return q.queryItemValue(QString::fromLatin1(name), QUrl::FullyDecoded)
            .split(QLatin1Char(','), Qt::SkipEmptyParts);
    };
    for (const QString &teil : liste("turniere")) {
        bool ok = false;
        const int id = teil.trimmed().toInt(&ok);
        if (ok && id > 0 && a.turnierIds.size() < 50)
            a.turnierIds.push_back(id);
    }
    bool ok = false;
    const int flaeche = q.queryItemValue(QStringLiteral("flaeche")).toInt(&ok);
    if (ok && flaeche > 0)
        a.flaecheId = flaeche;
    const int zeilen = q.queryItemValue(QStringLiteral("zeilen")).toInt(&ok);
    if (ok)
        a.zeilen = std::clamp(zeilen, 4, 30);
    bool titel = false, auslosung = false, qualifizierte = false, ausgeschiedene = false, ergebnis = false,
         startliste = false, zeitplan = false, bekannt = false;
    for (const QString &roh : liste("listen")) {
        const QString w = roh.trimmed().toLower();
        bool *ziel = w == QLatin1String("titel")            ? &titel
                     : w == QLatin1String("auslosung")      ? &auslosung
                     : w == QLatin1String("qualifizierte")  ? &qualifizierte
                     : w == QLatin1String("ausgeschiedene") ? &ausgeschiedene
                     : w == QLatin1String("ergebnis")       ? &ergebnis
                     : w == QLatin1String("startliste")     ? &startliste
                     : w == QLatin1String("zeitplan")       ? &zeitplan
                                                            : nullptr;
        if (ziel) {
            *ziel = true;
            bekannt = true;
        }
    }
    if (bekannt) { // sonst Vorgabe
        a.titel = titel;
        a.auslosung = auslosung;
        a.qualifizierte = qualifizierte;
        a.ausgeschiedene = ausgeschiedene;
        a.ergebnis = ergebnis;
        a.startliste = startliste;
        a.zeitplan = zeitplan;
    }
    return a;
}

QJsonObject monitorJson(const Monitorfolge &f)
{
    const auto q = [](const std::string &s) { return QString::fromStdString(s); };
    QJsonArray liste;
    for (const Bildschirm &b : f.bildschirme) {
        QJsonObject o{{"art", QString::fromLatin1(bildschirmartKennung(b.art))},
                      {"dauer", b.dauer},
                      {"turnier", q(b.turnier)},
                      {"ueberschrift", q(b.ueberschrift)},
                      {"untertitel", q(b.untertitel)},
                      {"teil", b.teil},
                      {"teile", b.teile}};
        if (!b.gruppen.empty()) {
            QJsonArray gruppen;
            for (const Monitorgruppe &g : b.gruppen) {
                QJsonArray nummern;
                for (int nr : g.nummern)
                    nummern.append(nr);
                gruppen.append(QJsonObject{{"name", q(g.name)}, {"nummern", nummern}});
            }
            o["gruppen"] = gruppen;
        }
        if (!b.nummern.empty()) {
            QJsonArray nummern;
            for (int nr : b.nummern)
                nummern.append(nr);
            o["nummern"] = nummern;
        }
        if (!b.zeilen.empty()) {
            QJsonArray zeilen;
            for (const Monitorzeile &z : b.zeilen) {
                QJsonObject zo{{"startnummer", z.startnummer}, {"name", q(z.name)}, {"verein", q(z.verein)}};
                if (b.art == Bildschirmart::Ergebnis)
                    zo["platz"] = q(z.platz);
                zeilen.append(zo);
            }
            o["zeilen"] = zeilen;
        }
        if (!b.bloecke.empty()) {
            QJsonArray bloecke;
            for (const Monitorblock &x : b.bloecke)
                bloecke.append(QJsonObject{{"zeit", q(x.zeit)}, {"turnier", q(x.turnier)}, {"text", q(x.text)}, {"laeuft", x.laeuft}});
            o["bloecke"] = bloecke;
        }
        liste.append(o);
    }
    return QJsonObject{{"titel", q(f.titel)}, {"bildschirme", liste}};
}

QString monitorVersion(const Monitorfolge &f)
{
    Monitorfolge ohneZeiten = f;
    for (Bildschirm &b : ohneZeiten.bildschirme)
        b.bloecke.clear();
    const QByteArray inhalt = QJsonDocument(monitorJson(ohneZeiten)).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(inhalt, QCryptographicHash::Sha256).toHex().left(16));
}

} // namespace tz
