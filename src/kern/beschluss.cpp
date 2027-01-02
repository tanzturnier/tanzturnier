#include "kern/beschluss.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/aufstieg.h"
#include "kern/auswertung.h"
#include "kern/equality.h"
#include "kern/fundstellen.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace tz {

namespace {

std::string gross(const std::string &s)
{
    std::string r;
    for (unsigned char c : s)
        if (!std::isspace(c))
            r += static_cast<char>(std::toupper(c));
    return r;
}

enum class Form { Andere, LM, DC };

Form form(const std::string &turnierform)
{
    const std::string f = gross(turnierform);
    if (f == "LM" || f == "LANDESMEISTERSCHAFT")
        return Form::LM;
    if (f == "DC" || f == "DEUTSCHLAND-CUP" || f == "DEUTSCHLANDCUP")
        return Form::DC;
    return Form::Andere;
}

// Wettbewerbsart wie im ESV-Schlüssel (esv/zuordnung.cpp): leer/Einzel/Paar;
// Solo, SoloMaennlich, SoloWeiblich; Duo (auch „Synchro Duo“).
enum class Art { Andere, Paar, Solo };

Art art(const std::string &wettbewerbsart)
{
    std::string a;
    for (char c : gross(wettbewerbsart))
        if (c != '.' && c != '-')
            a += c;
    if (a.empty() || a == "EINZEL" || a == "PAAR")
        return Art::Paar;
    if (a.rfind("SOLO", 0) == 0 || a == "DUO" || a == "SYNCHRODUO")
        return Art::Solo;
    return Art::Andere;
}

// "A", "a", "A-Klasse" → 'A'; sonst 0.
char klasse(const std::string &startklasse)
{
    const std::string k = gross(startklasse);
    if (k.empty() || !std::isalpha(static_cast<unsigned char>(k[0])))
        return 0;
    const std::string rest = k.substr(1);
    if (rest.empty() || rest == "-KLASSE" || rest == "KLASSE")
        return k[0];
    return 0;
}

Meldung *meldungMitNummer(Turnier &t, int nr)
{
    for (Meldung &m : t.meldungen)
        if (m.startnummer == nr && m.status != Meldestatus::Abgemeldet)
            return &m;
    return nullptr;
}

const Meldung *meldungMitNummer(const Turnier &t, int nr)
{
    return meldungMitNummer(const_cast<Turnier &>(t), nr);
}

// Index der Endrunde, wenn sie die letzte Runde ist und ausgewertet werden kann; sonst -1.
int auswertbareEndrunde(const Turnier &t)
{
    if (!platzierungAusgewertet(t))
        return -1;
    return static_cast<int>(t.runden.size()) - 1;
}

const Ergebniszeile *zeile(const Gesamtergebnis &g, int nr)
{
    for (const Ergebniszeile &z : g.zeilen)
        if (z.startnummer == nr)
            return &z;
    return nullptr;
}

} // namespace

namespace {

// Zusammen durchgeführte Klassen (F III 71.6, 71.7): F III 76.2.4.1 regelt nur
// die einzelnen. Annahme: je nach eigener Klasse, der Platz des Turniers zählt.
void setzeZusammengelegt(Beschlussrahmen &r, const Turnier &t, const std::vector<std::string> &zusammen)
{
    const bool a = std::find(zusammen.begin(), zusammen.end(), "A") != zusammen.end();
    const bool b = std::find(zusammen.begin(), zusammen.end(), "B") != zusammen.end();
    const bool s = std::find(zusammen.begin(), zusammen.end(), "S") != zusammen.end();
    r.erlaubt = a || b;
    r.bisPlatz = b ? 0 : 3;
    if (b && s)
        r.text = satz("Landesmeisterschaft %1: Aufsteigen können nach Beschluss des LTV aus der B-Klasse die Endrundenteilnehmer, aus der "
                      "A-Klasse nur die Plätze 1 bis 3, aus der S-Klasse niemand (%2). Es gilt die Startklasse laut Startbuch.",
                      t.startklasse, r.fundstelle);
    else if (b)
        r.text = satz("Landesmeisterschaft %1: Aufsteigen können nach Beschluss des LTV aus der B-Klasse die Endrundenteilnehmer, aus der "
                      "A-Klasse nur die Plätze 1 bis 3 (%2). Es gilt die Startklasse laut Startbuch.",
                      t.startklasse, r.fundstelle);
    else
        r.text = satz("Landesmeisterschaft %1: Aufsteigen können nach Beschluss des LTV nur aus der A-Klasse die Plätze 1 bis 3 (%2). Es "
                      "gilt die Startklasse laut Startbuch.",
                      t.startklasse, r.fundstelle);
}

} // namespace

Beschlussrahmen beschlussrahmen(const Turnier &t, const Regelwerk &regeln)
{
    Beschlussrahmen r;
    const Art a = art(t.wettbewerbsart);
    if (a == Art::Andere) {
        r.text = satz("Aufstieg durch Beschluss gibt es nur für Paare, Solisten und Synchro Duos.");
        return r;
    }
    if (istBreitensportwettbewerb(t)) {
        r.text = satz("Breitensportwettbewerb: kein Aufstieg.");
        return r;
    }
    const bool solo = a == Art::Solo;
    r.fundstelle = tsoFundstelle(regeln, solo ? Fundstelle::AufstiegDurchBeschlussSolo : Fundstelle::AufstiegDurchBeschluss);
    r.ersatzbestaetigung =
        tsoFundstelle(regeln, solo ? Fundstelle::BeschlussErsatzbestaetigungSolo : Fundstelle::BeschlussErsatzbestaetigung);
    if (r.fundstelle.empty()) {
        r.text = satz("Das Regelwerk des Turniers nennt keinen Aufstieg durch Beschluss für diese Wettbewerbsart.");
        return r;
    }
    const std::string wer = solo ? satz("Solisten bzw. Synchro Duos") : "Paare";
    const Form f = form(t.turnierform);
    const char k = klasse(t.startklasse);
    const std::vector<std::string> zusammen = [&] {
        const Wettbewerbsart *w = regeln.wettbewerbsart(t.wettbewerbsart);
        return w ? w->einzelklassen(t.startklasse) : std::vector<std::string>{};
    }();
    if (solo && f == Form::LM && zusammen.size() > 1) {
        setzeZusammengelegt(r, t, zusammen);
        return r;
    }
    if (f == Form::LM && k == 'A') {
        r.erlaubt = true;
        r.bisPlatz = 3;
        r.text = satz("Landesmeisterschaft A-Klasse: die ersten drei %1 können nach Beschluss des LTV aufsteigen (%2).", wer,
                      r.fundstelle);
        return r;
    }
    if (f == Form::LM && (k == 'B' || k == 'C' || k == 'D')) {
        r.erlaubt = true;
        r.text = satz("Landesmeisterschaft %1-Klasse: Endrundenteilnehmer können nach Beschluss des LTV aufsteigen (%2).",
                      std::string(1, k), r.fundstelle);
        return r;
    }
    if (solo) {
        r.text = satz("Aufstieg durch Beschluss gibt es für Solisten und Synchro Duos nur bei Landesmeisterschaften der Klassen "
                      "D bis A (%1).",
                      r.fundstelle);
        return r;
    }
    if (f == Form::DC && k == 'A' && aufstiegsStartgruppe(t.startgruppe) == "Hauptgruppe"
        && !aufstiegsTurnierart(t.turnierart).empty()) {
        r.erlaubt = true;
        r.pflicht = true;
        r.bisPlatz = 3;
        r.text = satz("Deutschland-Cup Hauptgruppe A: die Plätze 1 bis 3 müssen aufsteigen (%1).", r.fundstelle);
        return r;
    }
    r.text = satz("Aufstieg durch Beschluss gibt es nur bei Landesmeisterschaften der Klassen D bis A und beim Deutschland-Cup "
                  "Hauptgruppe A Standard/Latein (%1).",
                  r.fundstelle);
    return r;
}

Beschlussrahmen beschlussrahmen(const Veranstaltung &v, const Turnier &t)
{
    Beschlussrahmen r = beschlussrahmen(t, regelnDesTurniers(v, t));
    if (!t.kombination.gesetzt())
        return r;
    for (const Turnier *p : partnerturniere(v, t)) {
        const Beschlussrahmen x = beschlussrahmen(*p, regelnDesTurniers(v, *p));
        if (!x.erlaubt)
            continue;
        if (!r.erlaubt)
            r = x;
        else if (x.text != r.text)
            r.text += "\n" + x.text;
        r.pflicht = r.pflicht || x.pflicht;
    }
    return r;
}

namespace {

// Rahmen und Platz jedes Paars im eigenen Turnier der Kombination
void nimmEigenes(Beschlussangaben &a, const Veranstaltung &v, const Turnier &t, const std::map<int, Beschlussrahmen> &rahmen)
{
    const std::vector<Teilergebnis> teile = teilergebnisse(v, t);
    for (const Meldung &m : t.meldungen) {
        const int id = ursprungDerMeldung(t, m);
        if (m.startnummer <= 0 || !rahmen.count(id))
            continue;
        Beschlussangaben::Eigenes e{id, rahmen.at(id), {}, false};
        if (const Teilergebnis *te = teilergebnisVon(teile, id)) {
            e.lautGesamt = te->lautGesamt;
            for (const Teilzeile &z : te->zeilen)
                if (z.startnummer == m.startnummer)
                    e.platz = z.turnier;
        }
        a.eigenes[m.startnummer] = e;
    }
}

// Landesmeisterschaft mehrerer Verbände: der Verband jedes Paars
void nimmVerbaende(Beschlussangaben &a, const Veranstaltung &v, const Turnier &t)
{
    std::set<std::string> verbaende;
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = startet(m) && m.startnummer > 0 ? findeStarter(v, m.starterId) : nullptr) {
            a.ltv[m.startnummer] = s->verein.ltv;
            if (!s->verein.ltv.empty())
                verbaende.insert(s->verein.ltv);
        }
    if (verbaende.size() < 2)
        a.ltv.clear();
}

} // namespace

Beschlussangaben beschlussangaben(const Veranstaltung &v, const Turnier &t)
{
    Beschlussangaben a(startnummernOhneAufstieg(v, t));
    bool lm = form(t.turnierform) == Form::LM;
    if (t.kombination.gesetzt()) {
        std::map<int, Beschlussrahmen> rahmen{{t.id, beschlussrahmen(t, regelnDesTurniers(v, t))}};
        for (const Turnier *p : partnerturniere(v, t)) {
            rahmen[p->id] = beschlussrahmen(*p, regelnDesTurniers(v, *p));
            lm = lm || form(p->turnierform) == Form::LM;
        }
        nimmEigenes(a, v, t, rahmen);
    }
    if (lm)
        nimmVerbaende(a, v, t);
    return a;
}

Platzbereich beschlussplatz(const Gesamtergebnis &g, int nr, const Beschlussangaben &a)
{
    const Ergebniszeile *z = zeile(g, nr);
    if (!z)
        return {};
    const auto ich = a.eigenes.find(nr);
    // Gemeinsam getanzt: der Platz im eigenen Turnier; außer bei Plätzen laut Gesamtergebnis zählen nur dessen Paare mit.
    const bool nurEigene = ich != a.eigenes.end() && !ich->second.lautGesamt;
    const auto platzVon = [&](const Ergebniszeile &x) {
        const auto i = a.eigenes.find(x.startnummer);
        return !nurEigene || i == a.eigenes.end() ? x.platz : i->second.platz;
    };
    const auto fremd = [&](int x) {
        const auto i = a.eigenes.find(x);
        return nurEigene && i != a.eigenes.end() && i->second.turnierId != ich->second.turnierId;
    };
    const Platzbereich meiner = platzVon(*z);
    const auto ltv = [&a](int x) {
        const auto i = a.ltv.find(x);
        return i == a.ltv.end() ? std::string() : i->second;
    };
    const std::string eigen = ltv(nr);
    if (meiner.ohnePlatz() || eigen.empty())
        return meiner;
    int eigeneBesser = 0, eigeneGleich = 0;
    for (const Ergebniszeile &x : g.zeilen) {
        if (fremd(x.startnummer))
            continue;
        const Platzbereich platz = platzVon(x);
        const std::string l = ltv(x.startnummer);
        const bool dabei = l.empty() || l == eigen;
        if (platz.ohnePlatz()) {
            // Der Platz eines Disqualifizierten bleibt frei (C 19.1), auch im eigenen Landesverband; er zählt nur,
            // wenn er vor dem Paar liegt. Befund R4-SE-1.
            eigeneBesser += dabei && x.freierPlatz > 0 && x.freierPlatz < z->platz.von;
        } else if (platz.von < meiner.von) {
            eigeneBesser += dabei;
        } else if (platz.von == meiner.von) {
            eigeneGleich += dabei;
        }
    }
    return {eigeneBesser + 1, eigeneBesser + eigeneGleich};
}

static const Beschlussangaben::Eigenes *eigenes(const Beschlussangaben &a, int nr)
{
    const auto i = a.eigenes.find(nr);
    return i == a.eigenes.end() ? nullptr : &i->second;
}

static Beschlussrahmen rahmenFuer(const Turnier &t, const Regelwerk &regeln, const Beschlussangaben &a, int nr)
{
    const auto *e = eigenes(a, nr);
    return e ? e->rahmen : beschlussrahmen(t, regeln);
}

std::string beschlussUnzulaessig(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int nr,
                                 const Beschlussangaben &angaben)
{
    const Beschlussrahmen r = rahmenFuer(t, regeln, angaben, nr);
    if (!r.erlaubt)
        return r.text;
    if (!meldungMitNummer(t, nr))
        return satz("Nr. %1 ist im Turnier nicht gemeldet.", nr);
    if (std::find(angaben.ohneAufstieg.begin(), angaben.ohneAufstieg.end(), nr) != angaben.ohneAufstieg.end()) {
        const std::string f = regeln.regeln.equality.fundstelle("aufstieg");
        return satz("Nr. %1 ist ein Equality-Paar ohne Aufstiegswertung; kein Aufstieg durch Beschluss (%2 %3, Pilot DVET).", nr,
                    (regeln.regeln.fundstellenPraefix.empty() ? std::string("TSO") : regeln.regeln.fundstellenPraefix),
                    (f.empty() ? std::string("Anhang 8") : f));
    }
    const int end = auswertbareEndrunde(t);
    if (end < 0)
        return satz("Das Ergebnis der Endrunde steht noch nicht fest.");
    const Ergebniszeile *z = zeile(g, nr);
    if (!z || z->letzteRunde != end)
        return satz("Nr. %1 hat die Endrunde nicht erreicht.", nr);
    if (z->status != Ergebnisstatus::Platziert || z->platz.ohnePlatz())
        return satz("Nr. %1 ist ohne Platz (disqualifiziert).", nr);
    if (const Platzbereich p = beschlussplatz(g, nr, angaben); r.bisPlatz > 0 && p.von > r.bisPlatz)
        return !angaben.ltv.empty()
                   ? satz("Nr. %1 ist auf Platz %2, im eigenen Landesverband auf Platz %3; zulässig sind dort nur die Plätze 1 bis %4.", nr,
                          platzText(eigenes(angaben, nr) ? eigenes(angaben, nr)->platz : z->platz), platzText(p), r.bisPlatz)
                   : satz("Nr. %1 ist auf Platz %2; zulässig sind nur die Plätze 1 bis %3.", nr, platzText(p), r.bisPlatz);
    return {};
}

std::vector<int> beschlussGeteilterGrenzplatz(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                              const Beschlussangaben &angaben)
{
    std::vector<int> l;
    for (const Ergebniszeile &z : g.zeilen)
        if (const int grenze = rahmenFuer(t, regeln, angaben, z.startnummer).bisPlatz; grenze > 0 && beschlussplatz(g, z.startnummer, angaben).bis > grenze && beschlussUnzulaessig(t, regeln, g, z.startnummer, angaben).empty())
            l.push_back(z.startnummer);
    return l;
}

std::vector<int> beschlussKandidaten(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                     const Beschlussangaben &angaben)
{
    std::vector<int> l;
    for (const Ergebniszeile &z : g.zeilen)
        if (beschlussUnzulaessig(t, regeln, g, z.startnummer, angaben).empty())
            l.push_back(z.startnummer);
    return l;
}

Beschlusssperre beschlusssperre(const Turnier &t)
{
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return Beschlusssperre::Abgeschlossen;
    if (t.ablauf.esvErstellt)
        return Beschlusssperre::EsvDateiErstellt;
    return Beschlusssperre::Frei;
}

std::string setzeAufstiegDurchBeschluss(Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int nr,
                                        const std::string &bemerkung, const std::string &zeitpunkt,
                                        const Beschlussangaben &angaben)
{
    if (beschlusssperre(t) == Beschlusssperre::Abgeschlossen)
        return satz("Das Turnier ist abgeschlossen; Änderung nur nach „Turnier wieder öffnen“.");
    if (std::string f = beschlussUnzulaessig(t, regeln, g, nr, angaben); !f.empty())
        return f;
    Meldung *m = meldungMitNummer(t, nr);
    m->beschluss.erfasst = true;
    m->beschluss.bemerkung = bemerkung;
    m->beschluss.erfasstUm = zeitpunkt;
    unterlagenVeraltet(t); // Ergebnisliste, Bericht und ESV-Datei nennen den Beschluss
    const Ergebniszeile *z = zeile(g, nr);
    vermerke(t, zeitpunkt, satz("Aufstieg durch Beschluss"),
             satz("Nr. %1 (Platz %2): Aufstieg durch Beschluss erfasst (%3)%4", nr,
                  (!z ? std::string() : platzText(eigenes(angaben, nr) ? eigenes(angaben, nr)->platz : z->platz)),
                  rahmenFuer(t, regeln, angaben, nr).fundstelle, (bemerkung.empty() ? "" : ": " + bemerkung)));
    return {};
}

std::string nimmAufstiegDurchBeschlussZurueck(Turnier &t, int nr, const std::string &zeitpunkt)
{
    if (beschlusssperre(t) == Beschlusssperre::Abgeschlossen)
        return satz("Das Turnier ist abgeschlossen; Änderung nur nach „Turnier wieder öffnen“.");
    Meldung *m = meldungMitNummer(t, nr);
    if (!m || !m->beschluss.erfasst)
        return satz("Für Nr. %1 ist kein Aufstieg durch Beschluss erfasst.", nr);
    m->beschluss = {};
    unterlagenVeraltet(t); // Ergebnisliste, Bericht und ESV-Datei nennen den Beschluss
    vermerke(t, zeitpunkt, satz("Aufstieg durch Beschluss"),
             satz("Nr. %1: Aufstieg durch Beschluss zurückgenommen", nr));
    return {};
}

std::vector<int> fehlendePflichtaufstiege(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                          const Beschlussangaben &angaben)
{
    std::vector<int> l;
    for (int nr : beschlussKandidaten(t, regeln, g, angaben))
        if (!rahmenFuer(t, regeln, angaben, nr).pflicht)
            continue;
        else if (const Meldung *m = meldungMitNummer(t, nr); m && !m->beschluss.erfasst)
            l.push_back(nr);
    return l;
}

int esvAufstieg(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int nr, std::string *befund,
                const Beschlussangaben &angaben)
{
    const Meldung *m = meldungMitNummer(t, nr);
    if (!m || !m->beschluss.erfasst)
        return 0;
    if (std::string f = beschlussUnzulaessig(t, regeln, g, nr, angaben); !f.empty()) {
        if (befund)
            *befund = satz("Aufstieg durch Beschluss erfasst, aber nicht (mehr) zulässig: %1", f);
        return 0;
    }
    return 2;
}

bool beschlussWirksam(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int nr,
                      const Beschlussangaben &angaben)
{
    return esvAufstieg(t, regeln, g, nr, nullptr, angaben) == 2;
}

} // namespace tz
