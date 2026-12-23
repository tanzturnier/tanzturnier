#include "abschluss.h"

#include "kern/fundstellen.h"

#include <algorithm>

namespace tz {

std::vector<Abschlusspunkt> offeneAbschlusspunkte(const Abschlusslage &l)
{
    std::vector<Abschlusspunkt> o;
    auto neu = [&](std::string text, Abschlussaktion aktion = Abschlussaktion::Keine) {
        o.push_back({std::move(text), aktion, false});
    };
    auto fehler = [&](std::string text, Abschlussaktion aktion = Abschlussaktion::Keine) {
        o.push_back({std::move(text), aktion, true});
    };
    auto anzahl = [](int n, const std::string &was) { return std::to_string(n) + " " + was; };
    auto fs = [&](Fundstelle f) { return fundstelle(l.regeln, f); };

    if (!l.turnierleiterBenannt)
        neu("Turnierleiter nicht benannt (TSO D 2.1)");
    if (!l.beisitzerBenannt)
        neu("Beisitzer nicht benannt (TSO D 2.1, D 4.4)");
    if (l.wertungsgerichtFehler > 0)
        fehler(anzahl(l.wertungsgerichtFehler, "Fehler im Wertungsgericht (TSO D 8)"), Abschlussaktion::Wertungsgericht);

    if (l.runden.empty())
        fehler("Keine Runde getanzt");
    else if (!l.runden.back().endrunde)
        fehler("Letzte Runde ist keine Endrunde (TSO F I 6.5.1.1)");
    for (std::size_t i = 0; i < l.runden.size(); ++i) {
        const Rundenstand &r = l.runden[i];
        const std::string name = r.bezeichnung.empty() ? "Runde " + std::to_string(i + 1) : r.bezeichnung;
        if (!r.wertungenVollstaendig)
            neu(name + ": Wertungen unvollständig");
        for (const auto &h : r.pruefhinweise)
            fehler(name + ": " + h);
        const bool letzte = i + 1 == l.runden.size();
        if (!r.endrunde && !letzte) {
            if (!r.naechsteRundeFestgelegt)
                neu(name + ": Teilnehmer der nächsten Runde nicht festgelegt (TSO D 4.5)");
            if (!r.qualifizierteBekanntgegeben)
                neu(name + ": Qualifizierte nicht schriftlich bekanntgegeben (TSO " + fs(Fundstelle::QualifizierteBekanntgeben) + ", D 4.5.4)");
        }
        if (!r.ausgeschiedeneAusgehaengt)
            neu(name + ": Ergebnis der Ausgeschiedenen nicht ausgehängt (TSO " + fs(Fundstelle::ErgebnisAusgeschiedene) + ")");
    }

    if (l.stichrundenOffen > 0)
        neu(anzahl(l.stichrundenOffen, "Stichrunde(n) offen (TSO " + fs(Fundstelle::StichrundePflicht) + ")"));
    if (l.stichrundenWeiterGeteilt > 0)
        neu(anzahl(l.stichrundenWeiterGeteilt,
                           "Stichrunde(n) auch nach Skating geteilt – Entscheidung der Turnierleitung "
                           "dokumentieren (TSO " + fs(Fundstelle::StichrundeGeteilt) + ", " + fs(Fundstelle::Turnierbericht) + ")"));
    if (l.ausfaelleUnvollstaendig > 0)
        neu(anzahl(l.ausfaelleUnvollstaendig, "Ausfall-Vermerk(e) unvollständig"));
    if (l.disqualifikationenOhneBegruendung > 0)
        neu(anzahl(l.disqualifikationenOhneBegruendung,
                           "Disqualifikation(en) ohne Begründung (TSO " + fs(Fundstelle::DisqualifikationBegruendung) + ")"));

    if (!l.ergebnislisteErstellt)
        neu("Ergebnisliste nicht erstellt (TSO D 5.5.5)", Abschlussaktion::Ergebnisliste);
    if (l.ersterOrdnung && !l.aufstiegBerechnet)
        neu("Aufstiegspunkte und -plätze nicht eingetragen (TSO F I 7.1, D 5.5.5)");
    if (!l.turnierberichtErstellt)
        neu("Turnierbericht fehlt (TSO " + fs(Fundstelle::Turnierbericht) + ")", Abschlussaktion::Turnierbericht);
    if (l.berichtspflichtigeVorfaelleOhneVermerk > 0)
        neu(anzahl(l.berichtspflichtigeVorfaelleOhneVermerk,
                           "Vorkommnis(se) nicht im Turnierbericht (TSO " + fs(Fundstelle::Turnierbericht) + ")"));
    if (!l.entscheidungenBegruendet)
        neu("Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht (TSO " + fs(Fundstelle::Turnierbericht) + ")");
    if (l.papierhaft && !l.unterschriftenTurnierleitung)
        neu("Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen "
                    "fehlen (TSO D 7.2)",
            Abschlussaktion::Unterschriften);
    if (l.esvNoetig && !l.esvErstellt)
        neu("ESV-Ergebnisdatei nicht erstellt – nach dem Hochladen signieren Turnierleiter "
            "und Beisitzer in der ESV digital (TSO D 7.2)",
            Abschlussaktion::EsvDatei);
    if (!l.wertungszettelZurEinsendung)
        neu("Wertungszettel zur Einsendung binnen drei Tagen nicht vorbereitet (TSO " + fs(Fundstelle::WertungszettelEinsenden) + ")",
            Abschlussaktion::Wertungszettel);
    if (!l.datensicherung)
        neu("Datensicherung des Turniers fehlt (Betrieb, keine TSO-Vorgabe)");
    return o;
}

std::vector<std::string> offenePunkteZumAbschluss(const Abschlusslage &l)
{
    std::vector<std::string> o;
    for (Abschlusspunkt &p : offeneAbschlusspunkte(l))
        o.push_back(std::move(p.text));
    return o;
}

std::vector<std::string> erledigteAbschlusspunkte(const Abschlusslage &l)
{
    std::vector<std::string> e;
    if (l.turnierleiterBenannt)
        e.push_back("Turnierleiter benannt");
    if (l.beisitzerBenannt)
        e.push_back("Beisitzer benannt");
    if (!l.runden.empty() && l.runden.back().endrunde
        && std::all_of(l.runden.begin(), l.runden.end(), [](const Rundenstand &r) { return r.wertungenVollstaendig; }))
        e.push_back("Alle Runden vollständig gewertet");
    if (l.ergebnislisteErstellt)
        e.push_back("Ergebnisliste erstellt");
    if (l.turnierberichtErstellt)
        e.push_back("Turnierbericht erstellt");
    if (l.papierhaft && l.unterschriftenTurnierleitung)
        e.push_back("Unterlagen von Turnierleiter und Beisitzer unterschrieben");
    if (l.esvNoetig && l.esvErstellt)
        e.push_back("ESV-Ergebnisdatei erstellt");
    if (l.wertungszettelZurEinsendung)
        e.push_back("Wertungszettel zur Einsendung bereitgelegt");
    if (l.datensicherung)
        e.push_back("Datensicherung läuft");
    return e;
}

} // namespace tz
