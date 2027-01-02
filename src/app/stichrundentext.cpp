#include "stichrundentext.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"

#include <algorithm>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }

QString nummern(const Stichrundenanlass &a)
{
    QStringList nr;
    for (int n : a.startnummern)
        nr << QString::number(n);
    return nr.join(QStringLiteral(", "));
}
} // namespace

Stichrundentext::Stichrundentext(const Veranstaltung &v, const Turnier &t) : m_v(v), m_t(t), m_regeln(regelnDesTurniers(v, t)) {}

QString Stichrundentext::regelsatz(const std::string &deutsch) const { return regelText(m_v, m_t, kernText(deutsch)); }

bool Stichrundentext::ausgewertet(int index) const
{
    return index >= 0 && werteStichrundeImTurnier(m_t, m_t.stichrunden[static_cast<std::size_t>(index)], m_regeln).auswertbar;
}

QString Stichrundentext::name(Stichrundenzweck zweck, int platz)
{
    return zweck == Stichrundenzweck::PlatzEins       ? tr("Stichrunde um Platz %1").arg(std::max(1, platz))
           : zweck == Stichrundenzweck::Qualifikation ? tr("Platzierungsrunde zur Qualifikation")
           : zweck == Stichrundenzweck::Relegation    ? tr("Platzierungsrunde zur Relegation")
           : zweck == Stichrundenzweck::Schnitt       ? tr("Redance am Schnitt")
                                                      : tr("Stichrunde Meisterschaftsqualifikation");
}

Stichrundentext::Knopf Stichrundentext::platzEins() const
{
    Knopf k;
    k.tip = regelsatz(gleichstandPlatzEinsHinweis(m_regeln));
    // Nur, wenn ein Platz geteilt ist, um den das Regelwerk eine Stichrunde vorsieht
    // (Einzel: Platz 1, Anhang 2 Regel 11), oder eine angesetzte noch zu öffnen ist.
    const bool eigener = !stichrundeNachWahl(m_t, m_regeln);
    const Stichrundenanlass anlass = stichrundeUmPlatzEins(m_t, m_regeln);
    const int angesetzt = stichrundeIndex(m_t, Stichrundenzweck::PlatzEins);
    // Gewertet und keine weitere fällig: Der Knopf öffnet nur noch die vorhandene.
    const bool gewertet = !anlass.moeglich && angesetzt >= 0
                          && std::all_of(m_t.stichrunden.begin(), m_t.stichrunden.end(), [&](const Stichrunde &st) {
                                 return st.zweck != Stichrundenzweck::PlatzEins || werteStichrundeImTurnier(m_t, st, m_regeln).auswertbar;
                             });
    k.text = gewertet                            ? tr("Stichrunde ansehen/ändern …")
             : !anlass.moeglich && angesetzt >= 0 ? tr("Stichrunde erfassen …")
                                                  : tr("Stichrunde um Platz %1 …").arg(anlass.moeglich ? anlass.platz.von : 1);
    k.sichtbar = anlass.moeglich || angesetzt >= 0;
    // Solange der Gleichstand offen ist, ist die Stichrunde der nächste Handgriff.
    k.haupt = anlass.moeglich ? !bleibtGeteilt(m_t, anlass) : angesetzt >= 0 && !gewertet;
    if (eigener)
        k.tip = anlass.siegerDisqualifiziert ? tr("Der Sieger ist disqualifiziert: Die beiden Nächsten tanzen um Platz 1.")
                                             : tr("Das Regelwerk sieht bei geteiltem Platz in dieser Turnierform eine Stichrunde vor.");
    return k;
}

Stichrundentext::Knopf Stichrundentext::meisterschaft() const
{
    // Die JMC-Platzierungsrunde (I 21.3) nur, wenn sie nötig oder angesetzt ist; sonst wie bisher nach den eingetragenen Plätzen.
    const Stichrundenanlass quali = stichrundeZurMeisterschaft(m_t, m_regeln);
    const bool relegation = quali.zweck == Stichrundenzweck::Relegation;
    const bool platzierung = relegation || quali.zweck == Stichrundenzweck::Qualifikation;
    const int angesetzt = stichrundeIndex(m_t, quali.zweck);
    const bool gewertet = ausgewertet(angesetzt);
    Knopf k;
    k.text = !platzierung     ? tr("Stichrunde Meisterschaftsqualifikation …")
             : gewertet       ? tr("Platzierungsrunde ansehen/ändern …")
             : angesetzt >= 0 ? tr("Platzierungsrunde erfassen …")
             : relegation     ? tr("Platzierungsrunde zur Relegation …")
                              : tr("Platzierungsrunde zur Qualifikation …");
    k.tip = relegation    ? tr("Die Relegationsteilnehmer, die in derselben Runde ausgeschieden sind, tanzen um die Startplätze in der 1. Bundesliga (TSO I 21.3)")
            : platzierung ? tr("Alle in dieser Runde Ausgeschiedenen tanzen um die letzten Plätze zur Deutschen Meisterschaft (TSO I 21.3)")
                          : tr("Gleichstand über den letzten zur Meisterschaft berechtigenden Platz (TSO F I 6.5.6)");
    k.sichtbar = angesetzt >= 0 || quali.moeglich || (!platzierung && m_t.meisterschaftsplaetze > 0 && qualifikationsregel(m_t, m_regeln));
    k.haupt = platzierung && (quali.moeglich || (angesetzt >= 0 && !gewertet));
    return k;
}

QStringList Stichrundentext::stand() const
{
    QStringList stand;
    for (const Stichrunde &st : m_t.stichrunden) {
        const std::string x = stichrundenText(m_t, st, m_regeln);
        // Angesetzt, aber noch leer: das sagen Knopf und Statuszeile.
        if (x.empty() && st.erfassteZettel.empty() && !stichrundeUeberholt(m_t, st))
            continue;
        stand << regelsatz(x.empty() ? stichrundeUnvollstaendig(m_t, st, m_regeln) : x);
    }
    if (const std::string x = relegationsstand(m_t, m_regeln); !x.empty())
        stand << regelsatz(x);
    if (const auto pz = platzziffern(m_t, m_regeln); !pz.empty() && !istKombiniert(m_v, m_t)) { // G I 20, G II 70, I 22
        QStringList l;
        for (const Platzziffer &p : pz)
            l << tr("Nr. %1: %2").arg(p.startnummer).arg(qs(platzzifferText(p.zehntel)));
        stand << tr("Platzziffern: %1").arg(l.join(QStringLiteral(", ")));
    }
    return stand;
}

Stichrundentext::Frage Stichrundentext::pflicht(const Stichrundenanlass &a) const
{
    return {(a.siegerDisqualifiziert ? tr("Der Sieger ist disqualifiziert. Nach dem Regelwerk tanzen die beiden Nächsten um Platz %1 (Nr. %2). Jetzt ansetzen?")
                                     : tr("Platz %1 ist geteilt (Nr. %2). Das Regelwerk sieht dafür eine Stichrunde vor. Jetzt ansetzen?"))
                .arg(a.siegerDisqualifiziert ? QStringLiteral("1") : qs(platzText(a.platz)), nummern(a)),
            tr("Stichrunde ansetzen")};
}

Stichrundentext::Frage Stichrundentext::zurMeisterschaft(const Stichrundenanlass &a) const
{
    if (a.zweck == Stichrundenzweck::Relegation)
        return {tr("Nr. %1 sind in derselben Runde ausgeschieden oder teilen den Platz, frei sind noch %2 Startplätze in der 1. Bundesliga. "
                   "Nach TSO I 21.3 entscheidet eine Platzierungsrunde. Das Ergebnis der Meisterschaft bleibt davon unberührt. "
                   "Jetzt ansetzen?")
                    .arg(nummern(a)).arg(a.freiePlaetze),
                tr("Platzierungsrunde ansetzen")};
    if (a.zweck == Stichrundenzweck::Qualifikation) // JMC, TSO I 21.3
        return {tr("Die letzten berechtigten Plätze fallen in die Ausgeschiedenen einer Runde (Platz %1, noch %2 berechtigt). "
                   "Nach TSO I 21.3 entscheiden darüber nicht die Kreuze: Nr. %3 tanzen eine Platzierungsrunde, und ihr Ergebnis "
                   "ändert die Plätze. Jetzt ansetzen?")
                    .arg(qs(platzText(a.platz))).arg(a.freiePlaetze).arg(nummern(a)),
                tr("Platzierungsrunde ansetzen")};
    return {tr("Gleichstand über den letzten berechtigten Platz (Nr. %1, Platz %2, noch %3 berechtigt). "
               "Die Stichrunde ist Pflicht (%4). Jetzt ansetzen?")
                .arg(nummern(a), qs(platzText(a.platz)))
                .arg(a.freiePlaetze)
                .arg(qs(tsoFundstelle(m_regeln, Fundstelle::StichrundePflicht))),
            tr("Stichrunde ansetzen")};
}

QString Stichrundentext::gleichstand(const Stichrundenanlass &a) const
{
    return tr("Platz 1 ist auch nach Regel 11 geteilt (Nr. %1).\n\nÜber Stichrunde oder geteilten Platz "
              "entscheidet: %2 (%3).\n\nHat %2 eine Stichrunde angeordnet?")
        .arg(nummern(a), qs(zustaendigFuerPlatzEins(m_regeln)), qs(tsoFundstelle(m_regeln, Fundstelle::GleichstandPlatzEins)));
}

} // namespace tz
