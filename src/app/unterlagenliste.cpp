#include "unterlagenliste.h"

#include "anzeigenamen.h"
#include "druckauswahl.h"
#include "starterbezeichnung.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/kombiniert.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

static const Runde *laufendeRunde(const Turnier &t)
{
    return t.ablauf.runde < 0 || t.ablauf.runde >= static_cast<int>(t.runden.size()) ? nullptr : &t.runden[static_cast<std::size_t>(t.ablauf.runde)];
}

int spaetereVortragsrunde(const Turnier &t)
{
    const Runde *r = laufendeRunde(t);
    if (!r || !r->einzelvortrag)
        return -1;
    const int ri = t.ablauf.runde + 1;
    return ri < static_cast<int>(t.runden.size()) && t.runden[static_cast<std::size_t>(ri)].einzelvortrag ? ri : -1;
}

Unterlagenliste::Unterlagenliste(const Veranstaltung &v, int turnier)
    : m_v(v), m_turnier(turnier), m_t(v.turniere[static_cast<std::size_t>(turnier)]), m_ri(m_t.ablauf.runde), m_r(laufendeRunde(m_t)),
      m_ajs(m_r && istAjsRunde(*m_r))
{
}

QList<std::pair<QString, int>> Unterlagenliste::auswahl(const Veranstaltung &v, const Turnier &t)
{
    QList<std::pair<QString, int>> l{{tr("Aktueller Schritt"), kAktuellerSchritt}, {tr("Turnier gesamt"), kTurnierGesamt}};
    const int spaeter = spaetereVortragsrunde(t); // schon gelost, also auch schon zu drucken
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
        // Mit „Zurück“ verlassene Runden gelten gerade nicht: Ihr Feld kann sich noch ändern.
        if (t.ablauf.zustand != Ablaufzustand::Laeuft || i <= t.ablauf.runde || i == spaeter)
            l.emplace_back(anzeigeRunde(v, t, i), i);
    return l;
}

QList<Unterlage> Unterlagenliste::fuer(int auswahl)
{
    m_liste.clear();
    if (auswahl != kAktuellerSchritt)
        fuegeAlleVerfuegbaren(auswahl);
    else
        fuelleSchritt();
    return m_liste;
}

void Unterlagenliste::fuege(const QString &name, int code, int runde) { m_liste << Unterlage{name, code, runde}; }
void Unterlagenliste::fuege(Liste l, int runde) { fuege(kernText(listenName(l)), static_cast<int>(l), runde); }

void Unterlagenliste::fuegeAlleVerfuegbaren(int wahl)
{
    Druckauswahl auswahl(m_v);
    auswahl.waehle(m_turnier, wahl);
    for (Liste l : auswahl.angebot()) {
        if (l == Liste::Startnummern) {
            fuege(tr("Startnummern …"), Unterlage::kStartnummern);
        } else if (l == Liste::StichrundenZettel || l == Liste::Stichrundenwertung) {
            for (int i = 0; i < static_cast<int>(m_t.stichrunden.size()); ++i)
                if (nichtVerfuegbar(m_v, {l, m_turnier, i}).isEmpty())
                    fuege(l, i);
        } else if (!auswahl.verfuegbar(l)) {
            continue;
        } else if (l == Liste::Urkunden) {
            fuege(tr("Urkunden …"), Unterlage::kUrkunden);
        } else {
            fuege(l, wahl);
            if (l == Liste::Wertungen && istAjsRunde(m_t.runden[static_cast<std::size_t>(wahl)]))
                fuege(Liste::AjsEinzelwertungen, wahl);
        }
    }
}

void Unterlagenliste::fuelleSchritt()
{
    switch (m_t.ablauf.schritt) {
    case Ablaufschritt::Pruefung: pruefung(); break;
    case Ablaufschritt::Checkin:
        fuege(Liste::Startliste);
        fuege(Liste::KorrigierteStartliste);
        fuege(tr("Startnummern …"), Unterlage::kStartnummern);
        break;
    case Ablaufschritt::Rundenermittlung: rundenermittlung(); break;
    case Ablaufschritt::Wertung:
        fuege(m_ajs ? Liste::AjsEinzelwertungen : Liste::Wertungen, m_ri);
        fuege(m_ajs ? Liste::AjsZettel : Liste::Wertungsrichterzettel, m_ri);
        break;
    case Ablaufschritt::Qualifikation: qualifikation(); break;
    case Ablaufschritt::Endrundenergebnis: endrundenergebnis(); break;
    case Ablaufschritt::Turnierende: turnierende(); break;
    }
}

void Unterlagenliste::pruefung()
{
    fuege(Liste::Startliste);
    fuege(Liste::Deckblatt);
    // Partner eines kombinierten Turniers bleibt in „Prüfung“: Teilergebnis
    // (Ergebnisliste) und Turnierbericht von hier, mit Vorschau. Steht das
    // gemeinsame Ergebnis, auch Siegerehrung und Urkunden mit eigenen Plätzen.
    const Turnier *f = fuehrendesTurnier(m_v, m_t);
    if (!f)
        return;
    fuege(Liste::Ergebnisliste);
    fuege(Liste::Turnierbericht);
    if (endergebnisSteht(*f)) {
        fuege(Liste::Siegerehrungsliste);
        fuege(Liste::StartlisteMitErgebnis);
        fuege(tr("Urkunden …"), Unterlage::kUrkunden);
    }
}

void Unterlagenliste::rundenermittlung()
{
    fuege(tr("Rundenunterlagen (alles)"), Unterlage::kRundenpaket, m_ri); // eine Vorschau, ein Druck
    if (m_r && m_r->einzelvortrag) { // eine Liste genügt: keine Gruppen, ein Vortrag
        fuege(tr("Startfolge"), static_cast<int>(Liste::AuslosungGruppen), m_ri);
    } else if (m_r && (istAuswahlrunde(*m_r) || istDuellfinale(*m_r))) { // sonst wird nicht gelost
        fuege(Liste::AuslosungGruppen, m_ri);
        fuege(Liste::AuslosungPaare, m_ri);
    } else if (m_r && hatSolotaenze(m_t, *m_r)) {
        fuege(tr("Startfolge der Solotänze"), static_cast<int>(Liste::AuslosungGruppen), m_ri);
    }
    fuege(m_ajs ? Liste::AjsZettel : Liste::Wertungsrichterzettel, m_ri);
    fuege(Liste::Vorstellungsliste, m_ri);
    // Schon vor dem Kleinen Finale gelost: auch das Große gleich drucken.
    if (const int s = spaetereVortragsrunde(m_t); s >= 0 && hatAuslosung(m_t.runden[static_cast<std::size_t>(s)])) {
        const Liste zettel = istAjsRunde(m_t.runden[static_cast<std::size_t>(s)]) ? Liste::AjsZettel : Liste::Wertungsrichterzettel;
        const QString name = anzeigeRunde(m_v, m_t, s);
        fuege(tr("Startfolge: %1").arg(name), static_cast<int>(Liste::AuslosungGruppen), s);
        fuege(QStringLiteral("%1: %2").arg(kernText(listenName(zettel)), name), static_cast<int>(zettel), s);
    }
    if (!m_t.runden[static_cast<std::size_t>(m_ri)].partner.empty())
        fuege(Liste::Partnerliste, m_ri);
    if (m_ri > 0)
        fuege(starterText(m_v, m_t, tr("Ausgeschiedene Paare (vorige Runde)")), static_cast<int>(Liste::AusgeschiedenePaare), m_ri - 1);
}

void Unterlagenliste::qualifikation()
{
    fuege(Liste::QualifiziertePaare, m_ri);
    fuege(Liste::AusgeschiedenePaare, m_ri);
    fuege(m_ajs ? Liste::AjsErgebnis : Liste::Wertungen, m_ri);
    if (m_ajs) {
        fuege(Liste::AjsEinzelwertungen, m_ri);
    } else {
        fuege(Liste::VorlaeufigeWertungstabelle);
        fuege(Liste::AusgefuellteZettel, m_ri);
    }
    fuege(Liste::Qualifikationsuebersicht);
}

void Unterlagenliste::endrundenergebnis()
{
    fuege(Liste::Ergebnisliste);
    if (const Runde *p = platzierungsrunde(m_t); p && istAjsRunde(*p)) {
        const int pi = static_cast<int>(p - m_t.runden.data());
        fuege(Liste::AjsErgebnis, pi);
        fuege(Liste::AjsEinzelwertungen, pi);
        if (!istAjsPunkterunde(*p)) // AJS 24: Plätze nach Skating
            fuege(Liste::WertungstabelleSkating);
    } else {
        fuege(Liste::Wertungstabelle);
        fuege(Liste::WertungstabelleSkating);
    }
    fuege(Liste::Siegerehrungsliste);
    for (int i = 0; i < static_cast<int>(m_t.stichrunden.size()); ++i) {
        fuege(Liste::StichrundenZettel, i);
        fuege(Liste::Stichrundenwertung, i);
    }
    fuege(tr("Urkunden …"), Unterlage::kUrkunden);
}

void Unterlagenliste::turnierende()
{
    fuege(tr("Unterlagenpaket (alles)"), Unterlage::kPaket); // das Übliche zuerst, Einzelnes darunter
    fuege(Liste::Turnierbericht);
    fuege(Liste::Ergebnisliste);
    fuege(Liste::Siegerehrungsliste);
    fuege(Liste::StartlisteMitErgebnis);
    fuege(Liste::WertungstabelleGesamt);
    if (const Runde *p = platzierungsrunde(m_t); p && istAjsRunde(*p)) {
        fuege(Liste::AjsErgebnis, static_cast<int>(p - m_t.runden.data()));
        fuege(Liste::AjsEinzelwertungen, static_cast<int>(p - m_t.runden.data()));
    }
    if (std::any_of(m_t.runden.begin(), m_t.runden.end(), [](const Runde &x) { return !istAjsRunde(x); }))
        fuege(Liste::IndividuelleWertungen);
    if (verbandDesTurniers(m_t) != Verband::TAF)
        fuege(Liste::ErgebnisNachLtv);
    if (startbuchregel(m_v, m_t))
        fuege(Liste::Startbuchpunkte);
    fuege(Liste::Qualifikationsuebersicht);
    fuege(Liste::Deckblatt);
    for (int i = 0; i < static_cast<int>(m_t.stichrunden.size()); ++i)
        fuege(Liste::Stichrundenwertung, i);
    fuege(tr("Urkunden …"), Unterlage::kUrkunden);
}

} // namespace tz
