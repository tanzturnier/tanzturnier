#include "abschluss.h"
#include "kern/satz.h"

#include "kern/fundstellen.h"

#include <algorithm>

namespace tz {

namespace {

class Abschlussliste
{
public:
    explicit Abschlussliste(const Abschlusslage &l)
        : m_l(l), m_tso(!l.regeln || l.regeln->verband == "DTV"), m_wdsf(l.regeln && l.regeln->verband == "WDSF"), m_taf(l.regeln && l.regeln->verband == "TAF")
    {
    }

    std::vector<Abschlusspunkt> offene()
    {
        pruefeLeitung();
        pruefeRunden();
        pruefeFelder();
        pruefeSonderfaelle();
        pruefeUnterlagen();
        pruefeEinreichung();
        return std::move(m_o);
    }

private:
    void neu(std::string text, Abschlussaktion aktion = Abschlussaktion::Keine) { m_o.push_back({std::move(text), aktion, false, true}); }
    void fehler(std::string text, Abschlussaktion aktion = Abschlussaktion::Keine) { m_o.push_back({std::move(text), aktion, true, true}); }
    static std::string anzahl(int n, const std::string &was) { return std::to_string(n) + " " + was; }
    std::string fs(Fundstelle f) const { return fundstelle(m_l.regeln, f); }

    void pruefeLeitung()
    {
        if (m_wdsf && !m_l.chairpersonBenannt) // Turnierleiter und Beisitzer kennt die WDSF nicht
            neu(satz("Chairperson nicht benannt"), Abschlussaktion::Turnierleitung);
        if (m_taf && !m_l.turnierleiterBenannt)
            neu(satz("Supervisor nicht benannt"), Abschlussaktion::Turnierleitung);
        if (m_tso && !m_l.turnierleiterBenannt)
            neu(satz("Turnierleiter nicht benannt (TSO D 2.1)"), Abschlussaktion::Turnierleitung);
        if (m_tso && !m_l.beisitzerBenannt)
            neu(satz("Beisitzer nicht benannt (TSO D 2.1, D 4.4)"), Abschlussaktion::Turnierleitung);
        for (const std::string &f : m_l.wertungsgerichtFehler) {
            fehler(satz("Wertungsgericht: ") + f, Abschlussaktion::Wertungsgericht);
            m_o.back().korrigierbar = !m_l.wertungsgerichtFest;
        }
    }

    void pruefeRunden()
    {
        if (m_l.runden.empty())
            fehler(satz("Keine Runde getanzt"));
        else if (!m_l.runden.back().endrunde)
            fehler((!m_tso ? satz("Letzte Runde ist keine Endrunde") : satz("Letzte Runde ist keine Endrunde (TSO F I 6.5.1.1)")));
        for (std::size_t i = 0; i < m_l.runden.size(); ++i)
            pruefeRunde(m_l.runden[i], i);
    }

    void pruefeRunde(const Rundenstand &r, std::size_t i)
    {
        const std::string name = r.bezeichnung.empty() ? satz("Runde %1", i + 1) : r.bezeichnung;
        if (!r.wertungenVollstaendig)
            neu(satz("%1: Wertungen unvollständig", name));
        for (const auto &h : r.pruefhinweise)
            fehler(name + ": " + h);
        const bool letzte = i + 1 == m_l.runden.size();
        if (!r.endrunde && !letzte) {
            if (!r.naechsteRundeFestgelegt)
                neu((!m_tso ? satz("%1: Teilnehmer der nächsten Runde nicht festgelegt", name) : satz("%1: Teilnehmer der nächsten Runde nicht festgelegt (TSO D 4.5)", name)));
            if (!r.qualifizierteBekanntgegeben)
                neu((!m_tso ? satz("%1: Qualifizierte nicht schriftlich bekanntgegeben", name) : satz("%1: Qualifizierte nicht schriftlich bekanntgegeben (TSO %2, D 4.5.4)", name,
                         fs(Fundstelle::QualifizierteBekanntgeben))));
        }
        if (!r.ausgeschiedeneAusgehaengt)
            neu((!m_tso ? satz("%1: Ergebnis der Ausgeschiedenen nicht ausgehängt", name) : satz("%1: Ergebnis der Ausgeschiedenen nicht ausgehängt (TSO %2)", name, fs(Fundstelle::ErgebnisAusgeschiedene))));
    }

    void pruefeFelder()
    {
        for (std::size_t i = 0; i < m_l.feldAbweichend.size(); ++i) {
            const std::string &name = m_l.feldAbweichend[i];
            // Entschieden wird in der Runde davor, deren Ergebnis das Feld bestimmt.
            const std::string davor = i < m_l.feldEntscheidet.size() ? m_l.feldEntscheidet[i] : std::string();
            neu((!m_tso ? satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden", name, davor)
                      : satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden (TSO %3)",
                             name, davor, fs(Fundstelle::Turnierbericht))));
        }
    }

    void pruefeSonderfaelle()
    {
        if (!m_l.partnermeldungen.empty())
            neu(m_l.partnermeldungen);
        if (m_l.stichrundenOffen > 0)
            neu(anzahl(m_l.stichrundenOffen, (!m_tso ? satz("Stichrunde(n) offen") : satz("Stichrunde(n) offen (TSO %1)", fs(Fundstelle::StichrundePflicht)))));
        if (m_l.stichrundenWeiterGeteilt > 0)
            neu(anzahl(m_l.stichrundenWeiterGeteilt,
                       satz("Stichrunde(n) auch nach Skating geteilt – Entscheidung der Turnierleitung dokumentieren (TSO %1, %2)",
                            fs(Fundstelle::StichrundeGeteilt), fs(Fundstelle::Turnierbericht))));
        if (m_l.ausfaelleUnvollstaendig > 0)
            neu(anzahl(m_l.ausfaelleUnvollstaendig, satz("Ausfall-Vermerk(e) unvollständig")));
        if (m_l.disqualifikationenOhneBegruendung > 0)
            neu(anzahl(m_l.disqualifikationenOhneBegruendung,
                               (!m_tso ? satz("Disqualifikation(en) ohne Begründung") : satz("Disqualifikation(en) ohne Begründung (TSO %1)", fs(Fundstelle::DisqualifikationBegruendung)))));

        for (int nr : m_l.liftOhneDisqualifikation)
            neu(satz("Nr. %1: Die Mehrheit der Wertungsrichter erkannte Lift, das Paar ist aber nicht disqualifiziert", nr));
    }

    void pruefeUnterlagen()
    {
        if (!m_l.ergebnislisteErstellt)
            neu((!m_tso ? satz("Ergebnisliste nicht erstellt") : satz("Ergebnisliste nicht erstellt (TSO D 5.5.5)")), Abschlussaktion::Ergebnisliste);
        if (m_l.ersterOrdnung && !m_l.aufstiegBerechnet)
            neu(satz("Aufstiegspunkte und -plätze nicht eingetragen (TSO F I 7.1, D 5.5.5)"));
        if (!m_l.turnierberichtErstellt)
            neu((!m_tso ? satz("Turnierbericht fehlt") : satz("Turnierbericht fehlt (TSO %1)", fs(Fundstelle::Turnierbericht))), Abschlussaktion::Turnierbericht);
        if (m_l.berichtspflichtigeVorfaelleOhneVermerk > 0)
            neu(anzahl(m_l.berichtspflichtigeVorfaelleOhneVermerk,
                               satz("Vorkommnis(se) nicht im Turnierbericht (TSO %1)", fs(Fundstelle::Turnierbericht))));
        if (!m_l.entscheidungenBegruendet && m_taf)
            neu(satz("Entscheidungen des Supervisors ohne Begründung im Turnierbericht"));
        else if (!m_l.entscheidungenBegruendet)
            neu((!m_tso ? satz("Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht") : satz("Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht (TSO %1)", fs(Fundstelle::Turnierbericht))));
        if (m_l.papierhaft && !m_l.unterschriftenTurnierleitung)
            neu((m_taf ? satz("Unterschrift des Supervisors unter den Turnierunterlagen fehlt") : !m_tso ? satz("Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen fehlen") : satz("Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen fehlen (TSO D 7.2)")),
                Abschlussaktion::Unterschriften);
    }

    void pruefeEinreichung()
    {
        if (m_l.esvNoetig && !m_l.esvErstellt)
            neu((!m_tso ? satz("ESV-Ergebnisdatei nicht erstellt") : satz("ESV-Ergebnisdatei nicht erstellt (TSO D 7.2)")),
                Abschlussaktion::EsvDatei);
        for (const Abschlusslage::EsvPartner &p : m_l.esvPartnerOffen) {
            neu((!m_tso ? satz("ESV-Ergebnisdatei für „%1“ nicht erstellt (gemeinsam getanzt)", p.titel)
                      : satz("ESV-Ergebnisdatei für „%1“ nicht erstellt (gemeinsam getanzt, TSO D 7.2)", p.titel)),
                Abschlussaktion::EsvDatei);
            m_o.back().turnierId = p.turnierId;
        }
        if (!m_l.breitensport && !m_taf && !m_l.wertungszettelZurEinsendung) // TAF: Einsenden verlangt das Reglement nicht
            neu((!m_tso ? satz("Wertungszettel zur Einsendung nicht vorbereitet") : satz("Wertungszettel zur Einsendung binnen drei Tagen nicht vorbereitet (TSO %1)",
                     fs(Fundstelle::WertungszettelEinsenden))),
                Abschlussaktion::Wertungszettel);
        if (m_l.wdsfUploadVeraltet)
            neu(satz("Ergebnis nicht vollständig oder vor einer Änderung zur WDSF hochgeladen"));
        if (!m_l.datensicherung)
            neu(satz("Datensicherung des Turniers fehlt (Betrieb, keine TSO-Vorgabe)"));
    }

    const Abschlusslage &m_l;
    const bool m_tso; // sonst keine Fundstellen der TSO
    const bool m_wdsf, m_taf;
    std::vector<Abschlusspunkt> m_o;
};

} // namespace

std::vector<Abschlusspunkt> offeneAbschlusspunkte(const Abschlusslage &l)
{
    return Abschlussliste(l).offene();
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
