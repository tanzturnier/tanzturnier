#include "druckauswahl.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/partnerlosung.h"
#include "kern/qsatz.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

void Druckauswahl::waehle(int turnier, int runde)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_v->turniere.size())) {
        m_turnier = -1;
        m_runde = -1;
        return;
    }
    m_turnier = turnier;
    m_runde = runde < 0 ? -1 : runde;
}

Ebene Druckauswahl::ebene() const
{
    if (m_turnier < 0)
        return Ebene::Veranstaltung;
    return m_runde < 0 ? Ebene::Turnier : Ebene::Runde;
}

QList<Liste> Druckauswahl::angebot() const
{
    QList<Liste> l;
    for (Liste liste : listenDerEbene(ebene()))
        if (vorgesehen(liste))
            l << liste;
    return l;
}

bool Druckauswahl::vorgesehen(Liste liste) const
{
    const bool ajs = liste == Liste::AjsZettel || liste == Liste::AjsErgebnis || liste == Liste::AjsEinzelwertungen
                     || liste == Liste::AjsAbweichungen;
    const bool stich = liste == Liste::StichrundenZettel || liste == Liste::Stichrundenwertung;
    const bool platz = liste == Liste::Platzabweichungen || liste == Liste::Wertungstabelle || liste == Liste::WertungstabelleSkating;
    const bool startbuch = liste == Liste::Startbuchpunkte;
    const bool partner = liste == Liste::Partnerliste;
    if ((!ajs && !stich && !platz && !startbuch && !partner) || m_turnier < 0 || m_turnier >= static_cast<int>(m_v->turniere.size()))
        return true;
    const Turnier &t = m_v->turniere[static_cast<std::size_t>(m_turnier)];
    const Regelwerk &rw = regelnDesTurniers(*m_v, t);
    if (rw.fehlt)
        return !partner; // ohne Regelwerk nichts ausschließen; Partner lost nur, wer die Regel dazu hat
    if (partner)
        return mitPartnerlosung(t, rw);
    if (startbuch)
        return startbuchregel(*m_v, t) != nullptr;
    if (ajs) {
        // Absolute Wertung nur, wenn die Regeldatei einen AJS-Block hat (WDSF)
        // oder das Turnier schon eine AJS-Runde hat.
        if (ajsRegelnFuer(rw, t).vorhanden)
            return true;
        return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return istAjsRunde(r); });
    }
    // Plätze: nicht, wenn jede angelegte Endrunde absolut gewertet wird.
    if (platz) {
        const auto endrunde = [](const Runde &r) { return istPlatzierungsrunde(r); };
        const auto passt = [&](const Runde &r) { // AJS 24 vergibt Plätze: dafür gibt es die Skating-Tabelle
            return endrunde(r) && !(liste == Liste::WertungstabelleSkating ? istAjsPunkterunde(r) : istAjsRunde(r));
        };
        return std::none_of(t.runden.begin(), t.runden.end(), endrunde) || std::any_of(t.runden.begin(), t.runden.end(), passt);
    }
    // Stichrunden
    if (!t.stichrunden.empty())
        return true;
    if (rw.regeln.verfahrenFuer("stichrunde") == "keine")
        return false; // z. B. WDSF: im Regelwerk nicht vorgesehen
    if (const Stichrundenregel *q = qualifikationsregel(t, rw); q && q->zweck == "meisterschaft" && t.meisterschaftsplaetze > 0)
        return true; // Stichrunde zur Meisterschaftsqualifikation möglich
    // Sonst nur um Platz 1 nach der Endrunde: vor der ausgewerteten Endrunde
    // „noch nicht“ (ausgegraut), danach nur bei geteiltem Platz 1.
    if (!platzierungAusgewertet(t))
        return true;
    return stichrundeUmPlatzEins(t, rw).moeglich || stichrundeZurMeisterschaft(t, rw).moeglich;
}

Druckauftrag Druckauswahl::auftrag(Liste liste) const
{
    Druckauftrag a;
    a.liste = liste;
    a.turnierIndex = m_turnier;
    a.rundenIndex = m_runde;
    a.ausrichtung = m_ausrichtung;
    a.zettelJeBlatt = m_zettelJeBlatt;
    a.sprache = m_sprache;
    a.siegerehrungAbPlatzEins = m_siegerehrungAbPlatzEins;
    a.nachGruppen = m_nachGruppen;
    if (liste == Liste::DigiAbgleich && m_digidaten)
        a.digi = m_digidaten(m_turnier);
    return a;
}

QString Druckauswahl::grund(Liste liste) const
{
    if (!listenDerEbene(ebene()).contains(liste))
        return QSATZ("Gehört nicht zur gewählten Ebene.");
    if (!vorgesehen(liste))
        return QSATZ("Kommt bei diesem Turnier nicht vor.");
    return nichtVerfuegbar(*m_v, auftrag(liste));
}

void Druckauswahl::setzeHaken(Liste liste, bool an)
{
    if (an)
        m_haken.insert(static_cast<int>(liste));
    else
        m_haken.remove(static_cast<int>(liste));
}

QList<Liste> Druckauswahl::gewaehlt() const
{
    QList<Liste> l;
    for (Liste liste : angebot())
        if (haken(liste) && verfuegbar(liste))
            l << liste;
    return l;
}

QList<Dokument> Druckauswahl::dokumente(QString *fehler) const
{
    QList<Dokument> d;
    for (Liste liste : gewaehlt())
        d << erzeuge(*m_v, auftrag(liste));
    if (d.isEmpty() && fehler)
        *fehler = QStringLiteral("Keine verfügbare Liste angehakt.");
    return d;
}

} // namespace tz
