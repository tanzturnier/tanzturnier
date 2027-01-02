#include "kreuzrundenstand.h"

#include "anzeigenamen.h"
#include "ergebniszeilen.h"
#include "namenstext.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/eingabemaske.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/gesamtergebnis.h"
#include "kern/qualifikation.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <algorithm>
#include <map>

namespace tz {

int kreuzeVon(const Runde &r, size_t tanz, size_t wr)
{
    int n = 0;
    for (const auto &zeile : r.wertungen[tanz])
        if (wr < zeile.size() && zeile[wr])
            ++n;
    return n;
}

Kreuzrundenstand::Kreuzrundenstand(const Veranstaltung &v, const Turnier &t, int runde, std::optional<int> gewaehlt)
    : m_v(v)
    , m_t(t)
    , m_ri(runde)
    , m_r(t.runden[static_cast<std::size_t>(runde)])
    , m_regeln(regelnDesTurniers(v, t))
{
    const Kreuzauswertung a = werteKreuzrunde(t, runde, m_regeln);
    m_e = a.ergebnis;
    m_x = a.naechste;
    m_teiler = a.teiler;
    if (kreuzphase(t, runde, m_regeln) || zielzahlphase(t, runde, m_regeln))
        nimmMehrheit();
    m_schnitt = waehleSchnitt(gewaehlt);
}

// Mehrheit der Kreuze (Formation) oder Teiler mit Gleichstand (JMC Solo, Duo): Schnitt und Begründung aus der Schnittanalyse.
// Ebenso die vorgegebene Zahl beim Diamond Cup.
void Kreuzrundenstand::nimmMehrheit()
{
    const Schnittanalyse sa = schnittanalyse(m_t, m_ri, m_regeln);
    m_x = sa.basis;
    m_e.moeglicheSchnitte = sa.basis.moeglicheSchnitte;
    if (sa.vorschlag >= 0)
        m_mehrheit = tr("%1 kommen weiter: %2")
                           .arg(sa.optionen[static_cast<size_t>(sa.vorschlag)].paare)
                           .arg(regelText(m_v, m_t, kernText(sa.optionen[static_cast<size_t>(sa.vorschlag)].begruendung)));
    else
        m_mehrheit = tr("Die Regel lässt keinen eindeutigen Schnitt zu. Die Turnierleitung entscheidet.");
}

bool Kreuzrundenstand::moeglich(int schnitt) const
{
    return std::find(m_e.moeglicheSchnitte.begin(), m_e.moeglicheSchnitte.end(), schnitt) != m_e.moeglicheSchnitte.end();
}

// Vorschlag aus bestimmeNaechsteRunde, Nutzerwahl bleibt erhalten.
int Kreuzrundenstand::waehleSchnitt(std::optional<int> gewaehlt) const
{
    const int schnitt = gewaehlt.value_or(m_r.schnitt); // OP-3: sonst schon entschieden (Chairperson, geführter Ablauf)
    return moeglich(schnitt) ? schnitt : static_cast<int>(m_x.starter.size());
}

QString Kreuzrundenstand::abweichungen() const
{
    QStringList l{falscheKreuzzahl(), kreuzeBeiAbwesenden()};
    if (feldOffen())
        l << tr("⚠ Nach diesem Ergebnis kämen andere Paare weiter als in der schon angelegten nächsten Runde. Die Turnierleitung "
                "entscheidet im Reiter der laufenden Runde: mit „Zurück“ bis zur Qualifikation, dann „Nächste Runde anlegen“.");
    l.removeAll(QString());
    return l.join(u'\n');
}

QString Kreuzrundenstand::falscheKreuzzahl() const
{
    QStringList abw;
    const auto &taenze = effektiveTaenze(m_t, m_r);
    const auto richter = richterDerRunde(m_v, m_t, m_r);
    for (size_t d = 0; d < m_r.wertungen.size() && d < taenze.size(); ++d)
        for (size_t w = 0; w < richter.size(); ++w) {
            const int k = kreuzeVon(m_r, d, w);
            if (k != m_r.zuQualifizieren)
                abw << tr("%1 – %2: %3").arg(anzeigeTanz(taenze[d]), kennungText(richter, static_cast<int>(w))).arg(k);
        }
    if (abw.isEmpty())
        return {};
    const int zeigen = 6;
    QString text = tr("Abweichung von der Vorgabe (%1 Kreuze): %2").arg(m_r.zuQualifizieren).arg(abw.mid(0, zeigen).join(QStringLiteral(", ")));
    if (abw.size() > zeigen)
        text += tr(" … und %1 weitere").arg(abw.size() - zeigen);
    return text;
}

QString Kreuzrundenstand::kreuzeBeiAbwesenden() const
{
    const auto richter = richterDerRunde(m_v, m_t, m_r);
    QStringList nichtDa;
    for (const Rundenausfall &a : m_r.ausfaelle)
        if (std::any_of(richter.begin(), richter.end(), [&](const auto &x) {
                const auto l = ausfallkreuze(m_t, m_r, x->id, true);
                return std::any_of(l.begin(), l.end(), [&](const Ausfallkreuz &k) { return m_r.startnummern[static_cast<size_t>(k.starter)] == a.startnummer; });
            }))
            nichtDa << QString::number(a.startnummer);
    if (nichtDa.isEmpty())
        return {};
    return tr("⚠ Kreuz bei Nr. %1, tanzt in dieser Runde nicht. Es zählt im Ergebnis nicht.").arg(nichtDa.join(QStringLiteral(", ")));
}

// Passt die schon angelegte Folgerunde noch? Auch die Runden, in denen die Kreuze dieser mitzählen (Diamond Cup).
bool Kreuzrundenstand::feldOffen() const
{
    for (int k = m_ri; k < static_cast<int>(m_t.runden.size()); ++k) {
        const auto &mit = m_t.runden[static_cast<size_t>(k)].kreuzeAusRunden;
        if ((k == m_ri || std::find(mit.begin(), mit.end(), m_ri) != mit.end()) && feldNachKorrekturOffen(m_t, k, m_regeln))
            return true;
    }
    return false;
}

Rundenart Kreuzrundenstand::naechsteArt() const
{
    if (!direktQualifizierte(m_t, m_ri).empty()) // Hoffnungsrunde: die direkt Qualifizierten tanzen mit
        for (const Schnittoption &o : schnittanalyse(m_t, m_ri, m_regeln).optionen)
            if (o.paare == m_schnitt)
                return o.ziel == Rundenziel::Endrunde ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
    if (m_x.entscheidung == Entscheidung::Turnierleitung || m_schnitt != static_cast<int>(m_x.starter.size()))
        return m_schnitt <= 7 ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
    return m_x.entscheidung == Entscheidung::Zwischenrunde ? Rundenart::Zwischenrunde : Rundenart::Endrunde;
}

// Platz der Zeile z in der Reihenfolge, bei gleicher Kreuzzahl geteilt
QString Kreuzrundenstand::platz(int z) const
{
    const auto kreuze = [this](int i) { return m_e.kreuze[static_cast<size_t>(m_e.reihenfolge[static_cast<size_t>(i)])]; };
    const int n = static_cast<int>(m_e.reihenfolge.size());
    int erster = z, letzter = z;
    while (erster > 0 && kreuze(erster - 1) == kreuze(z))
        --erster;
    while (letzter + 1 < n && kreuze(letzter + 1) == kreuze(z))
        ++letzter;
    return platzText((erster + letzter) / 2.0 + 1, letzter - erster + 1);
}

std::vector<Kreuzrundenstand::Zeile> Kreuzrundenstand::zeilen() const
{
    // Plätze der Ausgeschiedenen wie im Ablauf und im Aushang: Der Platz eines Disqualifizierten bleibt frei (C 19.1).
    std::map<int, Platzbereich> frei;
    if (!m_e.ausgeschlossen.empty())
        for (const Qualifikationszeile &q : qualifikationszeilen(m_t, m_ri, m_schnitt, m_regeln))
            frei[q.startnummer] = q.platz;
    std::vector<Zeile> l;
    for (int z = 0; z < static_cast<int>(m_e.reihenfolge.size()); ++z) {
        const int nr = m_r.startnummern[static_cast<size_t>(m_e.reihenfolge[static_cast<size_t>(z)])];
        const Starter *st = starterMitNummer(m_v, m_t, nr);
        const auto f = frei.find(nr);
        l.push_back({{f != frei.end() ? QString::fromStdString(platzText(f->second)) : platz(z), QString::number(nr),
                      st ? paarName(*st) : tr("(nicht in der Startliste)"), QString::fromStdString(wertungskreuzeText(m_t, m_r, nr))},
                     z < m_schnitt});
    }
    for (int s : m_e.ausgeschlossen) { // disqualifiziert: ohne Platz am Ende (C 19.1)
        const int nr = m_r.startnummern[static_cast<size_t>(s)];
        const Starter *st = starterMitNummer(m_v, m_t, nr);
        l.push_back({{tr("disq."), QString::number(nr), st ? paarName(*st) : QString(), QString::number(m_e.kreuze[static_cast<size_t>(s)])}, false});
    }
    return l;
}

QString Kreuzrundenstand::entscheidung(const QString &fehlerfarbe) const
{
    const bool wdsf = verbandDesTurniers(m_t) == Verband::WDSF; // sonst nimmt starterText dem TAF-Turnier die TSO heraus
    QStringList zeilen;
    if (!m_mehrheit.isEmpty()) {
        zeilen << m_mehrheit;
    } else {
        zeilen << starterText(m_v, m_t, tr("Vorgabe: %1 Paare kommen weiter.")).arg(m_teiler) << folge(fehlerfarbe);
        if (m_x.platzgleichheitAmTeiler)
            zeilen << starterText(m_v, m_t, wdsf ? tr("<b>Gleichstand am Schnitt:</b> %1 statt %2 Paare kommen weiter (WDSF E.8.1.2).")
                                                         : tr("<b>Gleichstand am Schnitt:</b> %1 statt %2 Paare kommen weiter (TSO F I 6.5.4.3)."))
                          .arg(m_x.starter.size())
                          .arg(m_teiler);
    }
    QStringList schnitte;
    for (int k : m_e.moeglicheSchnitte)
        schnitte << QString::number(k);
    zeilen << tr("Mögliche Schnitte: %1").arg(schnitte.isEmpty() ? tr("–") : schnitte.join(QStringLiteral(", ")));
    zeilen << stichrunde();
    return zeilen.join(QStringLiteral("<br>"));
}

QString Kreuzrundenstand::folge(const QString &fehlerfarbe) const
{
    const bool wdsf = verbandDesTurniers(m_t) == Verband::WDSF;
    switch (m_x.entscheidung) {
    case Entscheidung::Zwischenrunde:
        return (wdsf ? tr("Weiter mit einer <b>Zwischenrunde</b>.") : starterText(m_v, m_t, tr("Nach TSO: weiter mit einer <b>Zwischenrunde</b>.")));
    case Entscheidung::Endrunde:
        return (wdsf ? tr("Weiter mit der <b>Endrunde</b>.") : starterText(m_v, m_t, tr("Nach TSO: weiter mit der <b>Endrunde</b>.")));
    case Entscheidung::Turnierleitung:
        return (wdsf ? tr("<span style='color:%1'><b>Entscheidung der Chairperson</b></span> bei Gleichstand am Finalschnitt "
                             "(WDSF E.8.1.2). Schnitt und Art der nächsten Runde unten wählen.")
                        : starterText(m_v, m_t, tr("<span style='color:%1'><b>Entscheidung der Turnierleitung</b></span> – die TSO "
                             "regelt diesen Fall nicht ausdrücklich. Schnitt und Art der nächsten Runde unten wählen.")))
                      .arg(fehlerfarbe);
    }
    return {};
}

QString Kreuzrundenstand::stichrunde() const
{
    const std::vector<int> stich = stichrundeNachRunde(m_t, m_ri, m_schnitt, m_regeln);
    if (stich.empty())
        return tr("Stichrunde: nicht erforderlich.");
    QStringList nr;
    for (int s : stich)
        nr << QString::number(s);
    return tr("<b>Stichrunde Pflicht</b> (%1): Nr. %2")
        .arg(QString::fromStdString(tsoFundstelle(m_regeln, Fundstelle::StichrundePflicht)), nr.join(QStringLiteral(", ")));
}

} // namespace tz
