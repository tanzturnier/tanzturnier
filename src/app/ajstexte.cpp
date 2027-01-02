#include "ajstexte.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ajsskating.h"
#include "kern/formation.h"
#include "kern/regelwerk.h"
#include "kern/verfahren.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

static QString qs(const std::string &s) { return QString::fromStdString(s); }

QString kernzeilen(const std::vector<std::string> &l)
{
    QStringList r;
    for (const auto &s : l)
        r << kernText(s);
    return r.join(u'\n');
}

// --- Festlegung ---

AjsFestlegung::AjsFestlegung(const Turnier &t, int runde, const Regelwerk &regelwerk)
    : m_t(t)
    , m_ri(runde)
    , m_regelwerk(regelwerk)
    , m_r(t.runden[static_cast<std::size_t>(runde)])
    , m_ajs(istAjsRunde(m_r))
    , m_regeln(m_ajs ? m_r.ajs.regeln : ajsRegelnFuer(regelwerk, t, runde))
{
    const auto typ = ajsRundentypImTurnier(m_regeln, t, runde);
    m_toleranz = ajsToleranzvorgabe(m_regeln, t.turnierform, typ);
    m_kriterien = ajsKriterienvorgabe(m_regeln, t.turnierform, typ);
}

bool AjsFestlegung::auswahl() const
{
    return skating() && !istPlatzierungsrunde(m_r);
}

bool AjsFestlegung::vorschlagSinnvoll() const
{
    return !skating() && (m_regeln.gruppen.size() != 1 || (m_ajs && !pruefeAjsFestlegung(m_t, m_r).empty()));
}

std::vector<std::string> AjsFestlegung::fassungen() const
{
    std::vector<std::string> l = ajsFassungen(m_regelwerk, m_t, m_ri);
    if (m_ajs && std::find(l.begin(), l.end(), m_regeln.fassung) == l.end())
        l.insert(l.begin(), m_regeln.fassung);
    return l;
}

QString AjsFestlegung::geltung() const
{
    QString geltung = kernText(ajsVorgesehen(m_regelwerk, m_t, m_ri).text);
    if (skating())
        geltung += auswahl() ? tr(" Die höchsten Werte jedes Wertungsrichters werden zu Kreuzen, gezählt wird die Summe der Kreuze.")
                           : tr(" Die Werte jedes Wertungsrichters werden zu Plätzen, gerechnet wird nach dem Skatingsystem.");
    if (skating())
        return geltung + tr(" Vorläufig: Die WDSF hat dazu noch keine Regelschrift veröffentlicht. Bitte vor der Runde mit der Chairperson abstimmen.");
    if (const QString eigenes = verfahren(); !eigenes.isEmpty())
        return eigenes;
    if (m_toleranz.chairperson)
        geltung += tr(" Toleranz und Zahl der Wertungsrichter legt die Chairperson fest (keine WDSF-Vorgabe): bitte "
                      "ausdrücklich wählen.");
    else if (m_toleranz.geltung && m_toleranz.hundertstel > 0)
        geltung += tr(" Vorgabe der Toleranz: %1 (Chairperson's Handbook 4.2); eine Abweichung wird im Ausdruck vermerkt.")
                       .arg(anzeigeZahl(ajsToleranzText(m_toleranz.hundertstel)));
    return geltung;
}

// Verfahren ohne Toleranzfenster: Der eigene Text ersetzt die Geltung der AJS.
QString AjsFestlegung::verfahren() const
{
    if (ajsBuchstaben(m_regeln))
        return tr("Jeder Wertungsrichter gibt Punkte und den Besten einen Buchstaben (A, B, C, D, sonst X). Daraus entsteht die Setzliste.");
    if (ajsEinstufung(m_regeln))
        return m_regeln.klassenAbProzent.empty() ? tr("Jeder Wertungsrichter nennt je Starter eine Klasse. Es gilt die höchste, für die mehr als die Hälfte ist.")
                                                  : tr("Alle Punkte werden addiert, die Summe entscheidet über die Klasse.");
    if (ajsNotensumme(m_regeln))
        return tr("Jeder Wertungsrichter gibt für jeden Auftritt eine Note, die Noten werden addiert. Die kleinste Summe gewinnt.");
    return {};
}

QString AjsFestlegung::ohneToleranz() const
{
    return m_toleranz.chairperson ? tr("– Chairperson legt fest –") : tr("– bitte wählen –");
}

QString AjsFestlegung::toleranz(int x) const
{
    return anzeigeZahl(ajsToleranzText(x)) + (m_toleranz.geltung && x == m_toleranz.hundertstel ? tr(" (Vorgabe)") : QString());
}

QString AjsFestlegung::kriterien(int n) const
{
    AjsRunde probe = m_r.ajs;
    probe.kriterien = n;
    probe.tanzarten.clear(); // Gruppentanz
    QStringList k;
    for (const AjsSpalte &x : ajsSpalten(probe, 0))
        k << qs(x.kuerzel);
    return QStringLiteral("%1 (%2)").arg(n).arg(k.join(QStringLiteral(" · "))) + (n == m_kriterien ? tr(" – Vorgabe") : QString());
}

QString AjsFestlegung::stand() const
{
    if (!m_ajs)
        return tr("Die Runde wird mit Kreuzen bzw. Skating gewertet.");
    if (const std::vector<std::string> f = pruefeAjsFestlegung(m_t, m_r); !f.empty())
        return kernzeilen(f);
    if (ajsBuchstaben(m_regeln) || ajsEinstufung(m_regeln))
        return tr("Festlegung vollständig.");
    if (ajsNotensumme(m_regeln))
        return tr("Festlegung vollständig: Notensumme.");
    return tr("Festlegung vollständig: AJS %1, Verfahren %2.").arg(qs(m_regeln.fassung), qs(m_regeln.verfahren));
}

std::optional<int> AjsFestlegung::weiter() const
{
    if (const Phase *p = punkteschnittphase(m_t, m_ri, m_regelwerk))
        return punkteschnittVorschlag(*p, gestarteteDerRunde(m_r));
    if (auswahl() && m_r.zuQualifizieren > 0)
        return m_r.zuQualifizieren;
    const int n = static_cast<int>(m_r.startnummern.size());
    if (n < 2)
        return std::nullopt;
    return std::min(n - 1, std::max(2, n / 2));
}

// --- Ergebnis ---

AjsErgebnistext::AjsErgebnistext(const Veranstaltung &v, const Turnier &t, const Runde &r)
    : m_v(v)
    , m_t(t)
    , m_r(r)
    , m_e(werteAjsRunde(t, r))
{
}

QStringList AjsErgebnistext::kopf() const
{
    QStringList kopf{tr("Platz"), tr("Nr.")};
    for (const auto &tanz : effektiveTaenze(m_t, m_r))
        kopf << anzeigeTanz(tanz);
    kopf << (m_e.art == AjsErgebnisart::Kreuze ? tr("Kreuze") : m_e.art == AjsErgebnisart::Plaetze ? tr("Summe der Plätze") : ajsEinstufung(m_r.ajs.regeln) ? tr("Klasse") : tr("Gesamt"));
    return kopf;
}

QStringList AjsErgebnistext::zeile(int z) const
{
    const AjsPaarergebnis &p = paar(z);
    QStringList l{qs(platzText(p.platz)) + (p.disqualifiziert ? tr(" (D)") : p.gewertetBis >= 0 ? tr(" (Rückzug)") : QString()),
                  QString::number(p.startnummer)};
    for (const AjsTanzergebnis &tanz : p.taenze)
        l << anzeigeZahl(ajsTanzText(m_e, tanz));
    return l << gesamt(p);
}

QString AjsErgebnistext::hinweise() const
{
    if (!m_e.auswertbar)
        return tr("Noch nicht auswertbar:\n") + starterText(m_v, m_t, kernzeilen(m_e.fehler));
    return m_e.hinweise.empty() ? QString() : starterText(m_v, m_t, kernzeilen(m_e.hinweise));
}

// Letzte Spalte des Ergebnisses: Punkte, Kreuze oder die Summe der Tanzplätze mit der entscheidenden Regel.
QString AjsErgebnistext::gesamt(const AjsPaarergebnis &p) const
{
    if (m_e.art != AjsErgebnisart::Plaetze)
        return anzeigeZahl(ajsErgebnisText(m_e, p));
    if (p.letzter)
        return {};
    const QString summe = anzeigeZahl(QString::number(p.skating.summe).replace(QLatin1Char('.'), QLatin1Char(',')).toStdString());
    return p.skating.regel > 9 ? tr("%1 (Regel %2)").arg(summe).arg(p.skating.regel) : summe;
}

QString AjsErgebnistext::aufschluesselung(int z) const
{
    if (!m_e.auswertbar || z < 0 || z >= zeilenzahl())
        return {};
    const AjsPaarergebnis &p = paar(z);
    if (m_e.art != AjsErgebnisart::Punkte)
        return skating(p);
    return ajsBuchstaben(m_r.ajs.regeln) || ajsEinstufung(m_r.ajs.regeln) ? stufen(p) : punkte(p);
}

QString AjsErgebnistext::tanzname(std::size_t d) const
{
    const auto &taenze = effektiveTaenze(m_t, m_r);
    return (d < taenze.size() ? anzeigeTanz(taenze[d]) : QString::number(d + 1))
           + (istAjsSolotanz(m_r, static_cast<int>(d)) ? tr(" (Solo)") : QString());
}

std::map<int, QString> AjsErgebnistext::kennungen() const
{
    std::map<int, QString> kennung;
    for (const auto &w : m_v.wertungsrichter)
        kennung[w.id] = qs(w.kennung.empty() ? w.name : w.kennung);
    return kennung;
}

QString AjsErgebnistext::skating(const AjsPaarergebnis &p) const
{
    const bool kreuze = m_e.art == AjsErgebnisart::Kreuze;
    std::map<int, QString> kennung = kennungen();
    QStringList l;
    l << starterText(m_v, m_t, kreuze ? tr("Paar %1: Platz %2, %3 Kreuze") : tr("Paar %1: Platz %2, Summe der Plätze %3"))
             .arg(p.startnummer).arg(qs(platzText(p.platz)), gesamt(p));
    for (std::size_t d = 0; d < p.taenze.size(); ++d) {
        const AjsTanzergebnis &te = p.taenze[d];
        const QString name = tanzname(d);
        l << QString();
        if (te.komponenten.empty()) {
            l << tr("%1: nicht getanzt").arg(name);
            continue;
        }
        l << (kreuze ? tr("%1: %2 Kreuze") : tr("%1: Platz %2")).arg(name, anzeigeZahl(ajsTanzText(m_e, te)));
        for (const AjsKomponentenergebnis &k : te.komponenten) {
            QStringList w;
            for (std::size_t i = 0; i < k.werte.size(); ++i)
                w << QStringLiteral("%1 %2%3").arg(kennung[k.wertungsrichterIds[i]], anzeigeZahl(ajsWertText(k.werte[i], m_r.ajs.regeln)),
                                                   kreuze ? (k.stimmen[i] ? QStringLiteral(" ✕") : QString()) : QStringLiteral(" → %1").arg(k.stimmen[i]));
            l << QStringLiteral("  %1: %2").arg(qs(k.kuerzel), w.join(QStringLiteral("  ")));
        }
    }
    return l.join(u'\n');
}

// Je Spalte, was jeder Wertungsrichter gab
QString AjsErgebnistext::stufen(const AjsPaarergebnis &p) const
{
    std::map<int, QString> kennung = kennungen();
    QStringList l;
    l << starterText(m_v, m_t, ajsEinstufung(m_r.ajs.regeln) ? tr("Paar %1: %2") : tr("Paar %1: Platz %2, Buchstaben %3 (%4 Stück), Summe der Punkte %5"))
             .arg(p.startnummer).arg(ajsEinstufung(m_r.ajs.regeln) ? qs(p.klasse) : qs(platzText(p.platz)));
    if (ajsBuchstaben(m_r.ajs.regeln))
        l.back() = l.back().arg(anzeigeZahl(ajsPunkteText(p.gesamt))).arg(p.buchstaben).arg(p.punktsumme / 100);
    if (p.redance > 0)
        l << tr("Platz %1 im Redance").arg(p.redance);
    for (const AjsTanzergebnis &te : p.taenze)
        for (std::size_t k = 0; k < te.komponenten.size() && k < m_r.ajs.regeln.komponenten.size(); ++k) {
            QStringList w;
            for (std::size_t i = 0; i < te.komponenten[k].werte.size(); ++i)
                w << QStringLiteral("%1 %2").arg(kennung[te.komponenten[k].wertungsrichterIds[i]], anzeigeZahl(ajsWertText(te.komponenten[k].werte[i], m_r.ajs.regeln, m_r.ajs.regeln.komponenten[k].wert)));
            l << QStringLiteral("  %1: %2").arg(qs(m_r.ajs.regeln.komponenten[k].name), w.join(QStringLiteral("  ")));
        }
    return l.join(u'\n');
}

QString AjsErgebnistext::punkte(const AjsPaarergebnis &p) const
{
    const auto &taenze = effektiveTaenze(m_t, m_r);
    QStringList l;
    l << starterText(m_v, m_t, tr("Paar %1: Platz %2, %3 Punkte (Toleranz %4)"))
             .arg(p.startnummer)
             .arg(qs(platzText(p.platz)), anzeigeZahl(ajsPunkteText(p.gesamt)), anzeigeZahl(ajsToleranzText(m_r.ajs.toleranz)));
    for (std::size_t d = 0; d < p.taenze.size(); ++d) {
        const AjsTanzergebnis &te = p.taenze[d];
        l << QString();
        l << tr("%1%2: %3").arg(d < taenze.size() ? anzeigeTanz(taenze[d]) : QString::number(d + 1),
                                istAjsSolotanz(m_r, static_cast<int>(d)) ? tr(" (Solo)") : QString(), anzeigeZahl(ajsPunkteText(te.summe)));
        for (const AjsKomponentenergebnis &k : te.komponenten) {
            QStringList w;
            for (std::size_t i = 0; i < k.werte.size(); ++i)
                w << (k.gestrichen[i] ? QStringLiteral("[%1]") : QStringLiteral("%1")).arg(anzeigeZahl(ajsWertText(k.werte[i])));
            l << tr("  %1: Median %2, Werte %3 → %4%5")
                     .arg(qs(k.kuerzel), anzeigeZahl(ajsPunkteText(k.median2 * 5)), w.join(QStringLiteral(" ")), anzeigeZahl(ajsPunkteText(k.ergebnis)),
                          k.rueckfall ? tr(" (kein Wert im Fenster: Mittel aller)") : QString());
        }
        if (kAjsAbzugSichtbar && te.abzug)
            l << tr("  Abzug der Chairperson: −%1").arg(anzeigeZahl(ajsPunkteText(te.abzug)));
    }
    l << QString() << tr("[ ] = außerhalb des Toleranzfensters gestrichen");
    return l.join(u'\n');
}

} // namespace tz
