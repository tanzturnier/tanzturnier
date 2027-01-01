#include "abschluss.h"
#include "kern/satz.h"

#include "kern/fundstellen.h"

#include <algorithm>

namespace tz {

std::vector<Abschlusspunkt> offeneAbschlusspunkte(const Abschlusslage &l)
{
    std::vector<Abschlusspunkt> o;
    auto neu = [&](std::string text, Abschlussaktion aktion = Abschlussaktion::Keine) {
        o.push_back({std::move(text), aktion, false, true});
    };
    auto fehler = [&](std::string text, Abschlussaktion aktion = Abschlussaktion::Keine) {
        o.push_back({std::move(text), aktion, true, true});
    };
    auto anzahl = [](int n, const std::string &was) { return std::to_string(n) + " " + was; };
    auto fs = [&](Fundstelle f) { return fundstelle(l.regeln, f); };
    const bool tso = !l.regeln || l.regeln->verband == "DTV"; // sonst keine Fundstellen der TSO
    const bool wdsf = l.regeln && l.regeln->verband == "WDSF", taf = l.regeln && l.regeln->verband == "TAF";

    if (wdsf && !l.chairpersonBenannt) // Turnierleiter und Beisitzer kennt die WDSF nicht
        neu(satz("Chairperson nicht benannt"), Abschlussaktion::Turnierleitung);
    if (taf && !l.turnierleiterBenannt)
        neu(satz("Supervisor nicht benannt"), Abschlussaktion::Turnierleitung);
    if (tso && !l.turnierleiterBenannt)
        neu(satz("Turnierleiter nicht benannt (TSO D 2.1)"), Abschlussaktion::Turnierleitung);
    if (tso && !l.beisitzerBenannt)
        neu(satz("Beisitzer nicht benannt (TSO D 2.1, D 4.4)"), Abschlussaktion::Turnierleitung);
    for (const std::string &f : l.wertungsgerichtFehler) {
        fehler(satz("Wertungsgericht: ") + f, Abschlussaktion::Wertungsgericht);
        o.back().korrigierbar = !l.wertungsgerichtFest;
    }

    if (l.runden.empty())
        fehler(satz("Keine Runde getanzt"));
    else if (!l.runden.back().endrunde)
        fehler((!tso ? satz("Letzte Runde ist keine Endrunde") : satz("Letzte Runde ist keine Endrunde (TSO F I 6.5.1.1)")));
    for (std::size_t i = 0; i < l.runden.size(); ++i) {
        const Rundenstand &r = l.runden[i];
        const std::string name = r.bezeichnung.empty() ? satz("Runde %1", i + 1) : r.bezeichnung;
        if (!r.wertungenVollstaendig)
            neu(satz("%1: Wertungen unvollständig", name));
        for (const auto &h : r.pruefhinweise)
            fehler(name + ": " + h);
        const bool letzte = i + 1 == l.runden.size();
        if (!r.endrunde && !letzte) {
            if (!r.naechsteRundeFestgelegt)
                neu((!tso ? satz("%1: Teilnehmer der nächsten Runde nicht festgelegt", name) : satz("%1: Teilnehmer der nächsten Runde nicht festgelegt (TSO D 4.5)", name)));
            if (!r.qualifizierteBekanntgegeben)
                neu((!tso ? satz("%1: Qualifizierte nicht schriftlich bekanntgegeben", name) : satz("%1: Qualifizierte nicht schriftlich bekanntgegeben (TSO %2, D 4.5.4)", name,
                         fs(Fundstelle::QualifizierteBekanntgeben))));
        }
        if (!r.ausgeschiedeneAusgehaengt)
            neu((!tso ? satz("%1: Ergebnis der Ausgeschiedenen nicht ausgehängt", name) : satz("%1: Ergebnis der Ausgeschiedenen nicht ausgehängt (TSO %2)", name, fs(Fundstelle::ErgebnisAusgeschiedene))));
    }

    for (std::size_t i = 0; i < l.feldAbweichend.size(); ++i) {
        const std::string &name = l.feldAbweichend[i];
        // Entschieden wird in der Runde davor, deren Ergebnis das Feld bestimmt.
        const std::string davor = i < l.feldEntscheidet.size() ? l.feldEntscheidet[i] : std::string();
        neu((!tso ? satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden", name, davor)
                  : satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden (TSO %3)",
                         name, davor, fs(Fundstelle::Turnierbericht))));
    }
    if (!l.partnermeldungen.empty())
        neu(l.partnermeldungen);
    if (l.stichrundenOffen > 0)
        neu(anzahl(l.stichrundenOffen, (!tso ? satz("Stichrunde(n) offen") : satz("Stichrunde(n) offen (TSO %1)", fs(Fundstelle::StichrundePflicht)))));
    if (l.stichrundenWeiterGeteilt > 0)
        neu(anzahl(l.stichrundenWeiterGeteilt,
                   satz("Stichrunde(n) auch nach Skating geteilt – Entscheidung der Turnierleitung dokumentieren (TSO %1, %2)",
                        fs(Fundstelle::StichrundeGeteilt), fs(Fundstelle::Turnierbericht))));
    if (l.ausfaelleUnvollstaendig > 0)
        neu(anzahl(l.ausfaelleUnvollstaendig, satz("Ausfall-Vermerk(e) unvollständig")));
    if (l.disqualifikationenOhneBegruendung > 0)
        neu(anzahl(l.disqualifikationenOhneBegruendung,
                           (!tso ? satz("Disqualifikation(en) ohne Begründung") : satz("Disqualifikation(en) ohne Begründung (TSO %1)", fs(Fundstelle::DisqualifikationBegruendung)))));

    for (int nr : l.liftOhneDisqualifikation)
        neu(satz("Nr. %1: Die Mehrheit der Wertungsrichter erkannte Lift, das Paar ist aber nicht disqualifiziert", nr));

    if (!l.ergebnislisteErstellt)
        neu((!tso ? satz("Ergebnisliste nicht erstellt") : satz("Ergebnisliste nicht erstellt (TSO D 5.5.5)")), Abschlussaktion::Ergebnisliste);
    if (l.ersterOrdnung && !l.aufstiegBerechnet)
        neu(satz("Aufstiegspunkte und -plätze nicht eingetragen (TSO F I 7.1, D 5.5.5)"));
    if (!l.turnierberichtErstellt)
        neu((!tso ? satz("Turnierbericht fehlt") : satz("Turnierbericht fehlt (TSO %1)", fs(Fundstelle::Turnierbericht))), Abschlussaktion::Turnierbericht);
    if (l.berichtspflichtigeVorfaelleOhneVermerk > 0)
        neu(anzahl(l.berichtspflichtigeVorfaelleOhneVermerk,
                           satz("Vorkommnis(se) nicht im Turnierbericht (TSO %1)", fs(Fundstelle::Turnierbericht))));
    if (!l.entscheidungenBegruendet && taf)
        neu(satz("Entscheidungen des Supervisors ohne Begründung im Turnierbericht"));
    else if (!l.entscheidungenBegruendet)
        neu((!tso ? satz("Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht") : satz("Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht (TSO %1)", fs(Fundstelle::Turnierbericht))));
    if (l.papierhaft && !l.unterschriftenTurnierleitung)
        neu((taf ? satz("Unterschrift des Supervisors unter den Turnierunterlagen fehlt") : !tso ? satz("Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen fehlen") : satz("Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen fehlen (TSO D 7.2)")),
            Abschlussaktion::Unterschriften);
    if (l.esvNoetig && !l.esvErstellt)
        neu((!tso ? satz("ESV-Ergebnisdatei nicht erstellt") : satz("ESV-Ergebnisdatei nicht erstellt (TSO D 7.2)")),
            Abschlussaktion::EsvDatei);
    for (const Abschlusslage::EsvPartner &p : l.esvPartnerOffen) {
        neu((!tso ? satz("ESV-Ergebnisdatei für „%1“ nicht erstellt (gemeinsam getanzt)", p.titel)
                  : satz("ESV-Ergebnisdatei für „%1“ nicht erstellt (gemeinsam getanzt, TSO D 7.2)", p.titel)),
            Abschlussaktion::EsvDatei);
        o.back().turnierId = p.turnierId;
    }
    if (!l.breitensport && !taf && !l.wertungszettelZurEinsendung) // TAF: Einsenden verlangt das Reglement nicht
        neu((!tso ? satz("Wertungszettel zur Einsendung nicht vorbereitet") : satz("Wertungszettel zur Einsendung binnen drei Tagen nicht vorbereitet (TSO %1)",
                 fs(Fundstelle::WertungszettelEinsenden))),
            Abschlussaktion::Wertungszettel);
    if (l.wdsfUploadVeraltet)
        neu(satz("Ergebnis nicht vollständig oder vor einer Änderung zur WDSF hochgeladen"));
    if (!l.datensicherung)
        neu(satz("Datensicherung des Turniers fehlt (Betrieb, keine TSO-Vorgabe)"));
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
    const bool taf = l.regeln && l.regeln->verband == "TAF";
    if (l.turnierleiterBenannt)
        e.push_back(taf ? satz("Supervisor benannt") : satz("Turnierleiter benannt"));
    if (l.beisitzerIstTurnierleiter) // erlaubt: Ohne eigenen Beisitzer verantwortet der Turnierleiter dessen Aufgaben
        e.push_back(satz("Turnierleiter ist zugleich Beisitzer (TSO D 4.4)"));
    else if (l.beisitzerBenannt)
        e.push_back(satz("Beisitzer benannt"));
    if (l.chairpersonBenannt)
        e.push_back(satz("Chairperson benannt"));
    if (!l.runden.empty() && l.runden.back().endrunde
        && std::all_of(l.runden.begin(), l.runden.end(), [](const Rundenstand &r) { return r.wertungenVollstaendig; }))
        e.push_back(satz("Alle Runden vollständig gewertet"));
    if (l.ergebnislisteErstellt)
        e.push_back(satz("Ergebnisliste erstellt"));
    if (l.turnierberichtErstellt)
        e.push_back(satz("Turnierbericht erstellt"));
    if (l.papierhaft && l.unterschriftenTurnierleitung)
        e.push_back(taf ? satz("Unterlagen vom Supervisor unterschrieben") : satz("Unterlagen von Turnierleiter und Beisitzer unterschrieben"));
    if (l.esvNoetig && l.esvErstellt)
        e.push_back(l.esvAngenommen ? satz("ESV-Ergebnis von der ESV angenommen") : satz("ESV-Ergebnisdatei erstellt"));
    if (l.wertungszettelZurEinsendung)
        e.push_back(satz("Wertungszettel zur Einsendung bereitgelegt"));
    if (l.datensicherung)
        e.push_back(satz("Datensicherung läuft"));
    return e;
}

} // namespace tz
