#include "qualifikationstext.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/rundenvermerk.h"
#include "kern/sonderfaelle.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {
QString zulaessigkeitText(Zulaessigkeit z)
{
    switch (z) {
    case Zulaessigkeit::Pflicht: return QObject::tr("vorgeschrieben");
    case Zulaessigkeit::Zulaessig: return QObject::tr("zulässig");
    case Zulaessigkeit::Turnierleitung: return QObject::tr("Turnierleiter entscheidet");
    case Zulaessigkeit::Unzulaessig: return QObject::tr("nicht zulässig");
    }
    return {};
}
} // namespace

Qualifikationstext::Qualifikationstext(const Veranstaltung &v, const Turnier &t)
    : m_v(v), m_t(t), m_regeln(regelnDesTurniers(v, t)), m_ri(t.ablauf.runde)
{
}

QString Qualifikationstext::regelsatz(const QString &deutsch) const { return regelText(m_v, m_t, kernText(deutsch)); }

QString Qualifikationstext::ausgang(const Qualifikationszeile &q) const
{
    using Lage = Qualifikationszeile::Lage;
    const Runde &r = m_t.runden[static_cast<std::size_t>(m_ri)];
    QString text = q.lage == Lage::Weiter             ? tr("weiter")
                   : q.lage == Lage::Ausgeschieden    ? tr("ausgeschieden")
                   : q.lage == Lage::NichtAngetreten  ? tr("nicht angetreten")
                   : q.lage == Lage::Disqualifiziert  ? tr("disqualifiziert")
                                                      : kernText(q.runde);
    if (q.gleichstandAmSchnitt && !folgtHoffnungsrunde(m_t, m_ri)) // der direkte Schnitt trennt keine Gleichstände
        text = text.isEmpty() ? tr("Gleichstand am Schnitt") : tr("%1 (Gleichstand am Schnitt)").arg(text);
    for (const Rundenausfall &x : r.ausfaelle) // weiter trotz Aufgabe: gehört vor dem Anlegen der Runde gesehen
        if (q.lage == Lage::Weiter && x.startnummer == q.startnummer && x.art != Ausfallart::Disqualifikation) {
            const auto &namen = effektiveTaenze(m_t, r);
            const auto d = static_cast<std::size_t>(std::max(0, x.abTanz));
            text = tr("%1 (%2 ab %3)").arg(text, kernText(ausfallName(x.art)), d < namen.size() ? anzeigeTanz(namen[d]) : QString());
        }
    return text;
}

QString Qualifikationstext::gleichstand(const Qualifikationszeile &q, const std::vector<Qualifikationszeile> &zeilen) const
{
    using Lage = Qualifikationszeile::Lage;
    const bool weiter = q.lage == Lage::Weiter;
    // Trennt ein (nach einer Korrektur überholter) Schnitt die Gleichstehenden, gilt „alle“ nicht; die Statuszeile sperrt.
    const bool getrennt = std::any_of(zeilen.begin(), zeilen.end(), [&q](const Qualifikationszeile &x) {
        return x.kreuze == q.kreuze && x.lage != q.lage && x.lage != Lage::Disqualifiziert;
    });
    if (!q.gleichstandAmSchnitt || getrennt || !(weiter || q.lage == Lage::Ausgeschieden))
        return {};
    return starterText(m_v, m_t, weiter ? tr("Vorgesehen waren %1 Paare. Alle %2 Paare mit %3 Kreuzen kommen weiter.")
                                        : tr("Vorgesehen waren %1 Paare. Alle %2 Paare mit %3 Kreuzen scheiden aus."))
        .arg(zielDerRunde(m_t.runden[static_cast<std::size_t>(m_ri)]))
        .arg(q.gleichstehende)
        .arg(q.kreuze);
}

QString Qualifikationstext::schnitt(const Schnittoption &o) const
{
    const auto danach = [this] { return m_t.runden[static_cast<std::size_t>(m_ri) + 1].startnummern.size(); };
    if (folgtKleinesFinale(m_t, m_ri))
        return tr("%1 im Großen Finale, %2 im Kleinen Finale").arg(o.paare).arg(danach());
    if (folgtHoffnungsrunde(m_t, m_ri))
        return tr("%1 direkt weiter, %2 in der Hoffnungsrunde").arg(o.paare).arg(danach());
    const QString ziel = o.ziel == Rundenziel::Endrunde ? tr("Endrunde") : tr("Zwischenrunde");
    const QString zulaessig = regelsatz(zulaessigkeitText(o.zulaessigkeit));
    const int direkt = static_cast<int>(direktQualifizierte(m_t, m_ri).size()); // nur in der Hoffnungsrunde
    if (direkt > 0)
        return tr("%1 Aufsteiger + %2 direkt = %3 → %4 (%5)").arg(o.paare).arg(direkt).arg(o.paare + direkt).arg(ziel, zulaessig);
    return starterText(m_v, m_t, tr("%1 Paare → %2 (%3)")).arg(o.paare).arg(ziel, zulaessig);
}

QString Qualifikationstext::redance(int grenze) const
{
    // Wenn am Schnitt oder an der verlangten Zahl Paare gleich stehen, oder schon einer angesetzt ist.
    const int angesetzt = redanceIndex(m_t, m_ri);
    if (angesetzt < 0)
        return redanceAmSchnitt(m_t, m_ri, grenze, m_regeln).moeglich ? tr("Redance am Schnitt …") : QString();
    return werteStichrundeImTurnier(m_t, m_t.stichrunden[static_cast<std::size_t>(angesetzt)], m_regeln).auswertbar
               ? tr("Redance am Schnitt ansehen/ändern …")
               : tr("Redance am Schnitt erfassen …");
}

QString Qualifikationstext::schnittPasstNicht(const std::vector<Qualifikationszeile> &zeilen) const
{
    using Lage = Qualifikationszeile::Lage;
    QStringList gleich;
    int kreuze = 0;
    for (const Qualifikationszeile &q : zeilen)
        if (std::any_of(zeilen.begin(), zeilen.end(), [&q](const Qualifikationszeile &x) {
                return x.kreuze == q.kreuze && (x.lage == Lage::Weiter) != (q.lage == Lage::Weiter) && x.lage != Lage::Disqualifiziert
                       && q.lage != Lage::Disqualifiziert;
            })) {
            gleich << QString::number(q.startnummer);
            kreuze = q.kreuze;
        }
    const QString wo = gleich.isEmpty() ? tr("Der Schnitt passt nicht mehr zum korrigierten Ergebnis.")
                                        : tr("Der Schnitt passt nicht mehr: Nr. %1 stehen mit %2 Kreuzen gleichauf, sind aber getrennt.")
                                              .arg(gleich.join(QStringLiteral(", ")))
                                              .arg(kreuze);
    return wo + u' ' + tr("Entweder „Hoffnungsrunde ändern …“ oder „Nächste Runde anlegen“ und die Runde mit Begründung behalten.");
}

QString Qualifikationstext::weiter() const
{
    const Turnier &t = m_t;
    const int ri = m_ri;
    const int schnitt = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? t.runden[static_cast<size_t>(ri)].schnitt : 0;
    if ((folgtHoffnungsrunde(t, ri) && !hoffnungsrundeWeichtAb(t, ri)) || (folgtKleinesFinale(t, ri) && !folgerundeWeichtAb(t, ri, schnitt, m_regeln)))
        return tr("Weiter zu: %1 ›").arg(anzeigeRunde(m_v, t, ri + 1));
    // Ohne Schnitt oder mit eigenem Ablauf (Kleines Finale, Hoffnungsrunde …) steht das Ziel noch nicht als End-/Zwischenrunde fest.
    if (schnitt < 2 || (!ablaufDesTurniers(t, m_regeln, false).implizit && !zielzahlphase(t, ri, m_regeln)))
        return tr("Nächste Runde anlegen ›");
    if (ri + 1 < static_cast<int>(t.runden.size()) && !folgerundeWeichtAb(t, ri, schnitt, m_regeln))
        return tr("Weiter zu: %1 ›").arg(anzeigeRunde(m_v, t, ri + 1)); // schon angelegt
    // Ziel wie in der Auswahl daneben: beste Einstufung dieser Paarzahl.
    const Schnittanalyse a = schnittanalyse(t, ri, m_regeln);
    const Schnittoption *beste = nullptr;
    for (const Schnittoption &o : a.optionen)
        if (o.paare == schnitt && (!beste || o.zulaessigkeit < beste->zulaessigkeit))
            beste = &o;
    if (!beste)
        return tr("Nächste Runde anlegen ›");
    return beste->ziel == Rundenziel::Endrunde ? tr("Endrunde anlegen ›") : tr("Zwischenrunde anlegen ›");
}

} // namespace tz
