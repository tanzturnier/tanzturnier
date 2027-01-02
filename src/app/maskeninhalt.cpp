#include "maskeninhalt.h"

#include "anzeigenamen.h"
#include "ergebniszeilen.h"
#include "namenstext.h"

#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/sonderfaelle.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

Maskenart maskenart(const Runde &r)
{
    if (erfassungsart(r) == Erfassungsart::Plaetze)
        return Maskenart::Plaetze;
    return r.eingabeart == Eingabeart::Kreuzsumme ? Maskenart::Summen : Maskenart::Kreuze;
}

bool platzDoppelt(const Turnier &t, const Runde &r, int tanz, int starter, int spalte)
{
    if (tanz < 0 || tanz >= static_cast<int>(r.wertungen.size()))
        return false;
    const auto &zeilen = r.wertungen[static_cast<std::size_t>(tanz)];
    const auto platz = [&](int s) { // 0: keiner, der zählt
        const auto &z = zeilen[static_cast<std::size_t>(s)];
        return spalte < static_cast<int>(z.size()) && !feldIstLift(t, r, tanz, s, spalte) && !feldDurchAusfall(r, tanz, s) ? z[static_cast<std::size_t>(spalte)] : 0;
    };
    const int x = starter < static_cast<int>(zeilen.size()) ? platz(starter) : 0;
    for (int s = 0; x > 0 && s < static_cast<int>(zeilen.size()); ++s)
        if (s != starter && platz(s) == x)
            return true;
    return false;
}

std::vector<int> maskenfolge(const Turnier &t, const Runde &r)
{
    const int n = static_cast<int>(r.startnummern.size());
    std::vector<int> folge;
    if (r.einzelvortrag)
        for (int nr : startfolge(t, r))
            if (const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), nr); it != r.startnummern.end())
                folge.push_back(static_cast<int>(it - r.startnummern.begin()));
    if (static_cast<int>(folge.size()) != n) {
        folge.resize(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            folge[static_cast<std::size_t>(i)] = i;
    }
    return folge;
}

static bool summenzettelAngefangen(const Turnier &t, const Runde &r, int id)
{
    return !summenzettelErfasst(t, r, id)
           && std::any_of(r.startnummern.begin(), r.startnummern.end(), [&](int nr) { return zettelsumme(r, id, nr) >= 0; });
}

static bool tanzzettelAngefangen(const Turnier &t, const Runde &r, int id, int spalte, int tanz)
{
    const auto &zeilen = r.wertungen[static_cast<std::size_t>(tanz)];
    return tanzzettelzustand(t, r, id, tanz) == Zettelzustand::Offen
           && std::any_of(zeilen.begin(), zeilen.end(), [spalte](const auto &z) { return spalte < static_cast<int>(z.size()) && z[static_cast<std::size_t>(spalte)] != 0; });
}

Maskenanfang maskenanfang(const Turnier &t, const Runde &r)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    const int nt = static_cast<int>(effektiveTaenze(t, r).size()), nw = static_cast<int>(ids.size());
    const bool summen = maskenart(r) == Maskenart::Summen;
    const int tanzzahl = summen ? 1 : std::min(nt, static_cast<int>(r.wertungen.size()));
    for (int tanz = 0; tanz < tanzzahl; ++tanz)
        for (int w = 0; w < nw; ++w) {
            const int id = ids[static_cast<std::size_t>(w)];
            if (summen ? summenzettelAngefangen(t, r, id) : tanzzettelAngefangen(t, r, id, w, tanz))
                return {tanz, w};
        }
    int tanz = 0;
    while (!summen && tanz + 1 < nt && tanzzustand(t, r, tanz) != Zettelzustand::Offen)
        ++tanz;
    return {tanz, -1};
}

Maskeninhalt::Maskeninhalt(const Veranstaltung &v, const Turnier &t, const Runde &r, int tanz)
    : m_v(v)
    , m_t(t)
    , m_r(r)
    , m_tanz(tanz)
    , m_art(maskenart(r))
    , m_ids(effektiveWertungsrichter(t, r))
    , m_nt(static_cast<int>(effektiveTaenze(t, r).size()))
{
}

bool Maskeninhalt::rechnen() const
{
    return m_art == Maskenart::Plaetze && m_r.gleichstandGruppe.empty();
}

int Maskeninhalt::hoechstwert() const
{
    return m_art == Maskenart::Plaetze ? static_cast<int>(m_r.startnummern.size()) : m_nt;
}

QStringList Maskeninhalt::spalten() const
{
    const auto leute = richterDerRunde(m_v, m_t, m_r);
    QStringList kopf;
    for (int w = 0; w < static_cast<int>(m_ids.size()); ++w)
        kopf << kennungText(leute, w);
    if (m_art != Maskenart::Plaetze) {
        kopf << (m_art == Maskenart::Kreuze ? tr("Kreuze") : tr("Kreuzsumme"));
    } else if (rechnen()) {
        for (int c = 1; c <= static_cast<int>(m_r.startnummern.size()); ++c)
            kopf << (c == 1 ? QStringLiteral("1") : QStringLiteral("1–%1").arg(c));
        kopf << tr("Platz") << tr("Summe");
    }
    return kopf;
}

QString Maskeninhalt::kennungen() const
{
    const auto leute = richterDerRunde(m_v, m_t, m_r);
    QString l;
    for (int w = 0; w < static_cast<int>(m_ids.size()); ++w)
        l += kennungText(leute, w).left(1).toUpper();
    return l;
}

bool Maskeninhalt::spalteFertig(int spalte) const
{
    if (spalte < 0 || spalte >= static_cast<int>(m_ids.size()))
        return false;
    const int id = m_ids[static_cast<std::size_t>(spalte)];
    return m_art == Maskenart::Summen ? summenzettelErfasst(m_t, m_r, id) : tanzzettelzustand(m_t, m_r, id, m_tanz) != Zettelzustand::Offen;
}

int Maskeninhalt::kreuze(int spalte) const
{
    int n = 0;
    if (m_tanz < static_cast<int>(m_r.wertungen.size()))
        for (const auto &zeile : m_r.wertungen[static_cast<std::size_t>(m_tanz)])
            n += spalte < static_cast<int>(zeile.size()) && zeile[static_cast<std::size_t>(spalte)] != 0;
    return n;
}

int Maskeninhalt::summe(int spalte) const
{
    int n = 0;
    for (int nr : m_r.startnummern)
        n += std::max(0, zettelsumme(m_r, m_ids[static_cast<std::size_t>(spalte)], nr));
    return n;
}

bool Maskeninhalt::ausgefallen(int starter) const
{
    return feldDurchAusfall(m_r, m_art == Maskenart::Summen ? 0 : m_tanz, starter);
}

int Maskeninhalt::wertung(int starter, int spalte) const
{
    if (m_tanz >= static_cast<int>(m_r.wertungen.size()))
        return 0;
    const auto &tanz = m_r.wertungen[static_cast<std::size_t>(m_tanz)];
    const auto s = static_cast<std::size_t>(starter), w = static_cast<std::size_t>(spalte);
    return s < tanz.size() && w < tanz[s].size() ? tanz[s][w] : 0;
}

QString Maskeninhalt::zelle(int starter, int spalte, bool strich) const
{
    if (m_art == Maskenart::Summen) {
        const int x = zettelsumme(m_r, m_ids[static_cast<std::size_t>(spalte)], m_r.startnummern[static_cast<std::size_t>(starter)]);
        return x < 0 ? QString() : QString::number(x);
    }
    const int x = wertung(starter, spalte);
    if (m_art == Maskenart::Kreuze)
        return x ? QStringLiteral("✕") : strich || spalteFertig(spalte) ? QStringLiteral("–") : QString();
    if (feldIstLift(m_t, m_r, m_tanz, starter, spalte))
        return QStringLiteral("L");
    return x > 0 ? QString::number(x) : QString();
}

bool Maskeninhalt::doppelt(int starter, int spalte) const
{
    return m_art == Maskenart::Plaetze && wertung(starter, spalte) > 0 && platzDoppelt(m_t, m_r, m_tanz, starter, spalte);
}

void Maskeninhalt::rechne() const
{
    m_summen.assign(m_r.startnummern.size(), 0);
    for (int i = 0; i < m_nt; ++i) {
        Tanzrechnung x = rechneTanz(m_t, m_r, i);
        for (std::size_t s = 0; s < x.plaetze.size(); ++s)
            m_summen[s] += x.plaetze[s];
        if (i == m_tanz)
            m_rechnung = std::move(x);
    }
}

QString Maskeninhalt::mehrheit(int starter, int platz) const
{
    if (m_rechnung.spalten.empty())
        return {};
    const Majoritaetszelle &m = m_rechnung.spalten[static_cast<std::size_t>(starter)][static_cast<std::size_t>(platz)];
    if (m.entschieden)
        return QStringLiteral("–");
    if (m.anzahl == 0)
        return {};
    return m.mitSumme ? QStringLiteral("%1 (%2)").arg(m.anzahl).arg(m.summe) : QString::number(m.anzahl);
}

QStringList Maskeninhalt::rechnung(int starter) const
{
    const auto st = static_cast<std::size_t>(starter);
    if (m_art == Maskenart::Kreuze) {
        int n = 0;
        for (int w = 0; w < static_cast<int>(m_ids.size()); ++w)
            n += wertung(starter, w) != 0;
        return {QString::number(n)};
    }
    if (m_art == Maskenart::Summen)
        return {st < m_r.kreuzsummen.size() && m_r.kreuzsummen[st] >= 0 ? QString::number(m_r.kreuzsummen[st]) : QString()};
    if (!rechnen())
        return {};
    if (m_summen.empty())
        rechne();
    QStringList l;
    for (int c = 0; c < static_cast<int>(m_r.startnummern.size()); ++c)
        l << mehrheit(starter, c);
    const auto &plaetze = m_rechnung.plaetze;
    l << (plaetze.empty() || plaetze[st] <= 0 ? QString() : zahlText(plaetze[st]));
    l << (m_summen[st] > 0 ? zahlText(m_summen[st]) : QString());
    return l;
}

int Maskeninhalt::spaltensumme(int spalte) const
{
    if (m_art == Maskenart::Summen)
        return summe(spalte);
    int n = 0;
    for (int s = 0; s < static_cast<int>(m_r.startnummern.size()); ++s)
        n += wertung(s, spalte) != 0;
    return n;
}

// Wie beim Zettel: Zwischenstand im Spaltenkopf, rot erst, wenn es falsch ist.
Maskeninhalt::Spaltenstand Maskeninhalt::spaltenstand(int spalte) const
{
    const QString kopf = kennungText(richterDerRunde(m_v, m_t, m_r), spalte);
    const int id = m_ids[static_cast<std::size_t>(spalte)];
    if (m_art == Maskenart::Plaetze) {
        const bool falsch = tanzzettelzustand(m_t, m_r, id, m_tanz) == Zettelzustand::Fehlerhaft;
        return {falsch ? QStringLiteral("⚠ ") + kopf : kopf, falsch};
    }
    const bool summen = m_art == Maskenart::Summen;
    const int soll = m_r.zuQualifizieren * (summen ? m_nt : 1), ist = spaltensumme(spalte);
    const bool fehltZuRecht = summen && !m_r.ausfaelle.empty();
    const bool voll = summen ? summenzettelVoll(m_r, id) : spalteFertig(spalte);
    return {tr("%1\n%2 von %3").arg(kopf).arg(ist).arg(soll), ist > soll || (voll && ist != soll && !fehltZuRecht)};
}

QString Maskeninhalt::voriger(int spalte) const
{
    return m_art == Maskenart::Plaetze || (m_art == Maskenart::Kreuze && spalte == 0) ? tr("‹ Voriger Tanz") : tr("‹ Voriger WR");
}

QString Maskeninhalt::naechster(int spalte) const
{
    const bool letzterZettel = spalte + 1 >= static_cast<int>(m_ids.size()), letzterTanz = m_tanz + 1 >= m_nt;
    return m_art == Maskenart::Plaetze || (m_art == Maskenart::Kreuze && letzterZettel && !letzterTanz) ? tr("Nächster Tanz ›") : tr("Nächster WR ›");
}

bool Maskeninhalt::hatVorigen(int spalte) const
{
    return (m_art != Maskenart::Summen && m_tanz > 0) || (m_art != Maskenart::Plaetze && spalte > 0);
}

Maskeninhalt::Stand Maskeninhalt::stand(int spalte, const QString &nichtDa, bool zweifel, bool geaendert) const
{
    switch (m_art) {
    case Maskenart::Kreuze:
        return kreuzstand(spalte, nichtDa, zweifel, geaendert);
    case Maskenart::Summen:
        return summenstand(spalte, nichtDa, zweifel);
    case Maskenart::Plaetze:
        break;
    }
    return platzstand();
}

Maskeninhalt::Stand Maskeninhalt::kreuzstand(int spalte, const QString &nichtDa, bool zweifel, bool geaendert) const
{
    const int k = kreuze(spalte), soll = m_r.zuQualifizieren;
    const bool stimmt = k == soll && k > 0 && nichtDa.isEmpty() && !zweifel;
    if (!nichtDa.isEmpty())
        return {QStringLiteral("⚠ ") + nichtDa, stimmt};
    if (k > soll)
        return {QStringLiteral("⚠ ") + tr("%1 Kreuze statt %2.").arg(k).arg(soll), stimmt};
    if (stimmt && (geaendert || !spalteFertig(spalte)))
        return {tr("✓ Kreuzzahl stimmt. Eingabe übernimmt den Zettel."), stimmt};
    return {tr("x, 1, + oder * = Kreuz · -, 0 oder / = kein Kreuz · Bild ab/auf = nächster/voriger Wertungsrichter · Alt+Kennung holt einen Zettel"), stimmt};
}

Maskeninhalt::Stand Maskeninhalt::summenstand(int spalte, const QString &nichtDa, bool zweifel) const
{
    const int ist = summe(spalte), soll = m_r.zuQualifizieren * m_nt;
    const bool stimmt = spalteFertig(spalte) && nichtDa.isEmpty() && !zweifel && (ist == soll || (!m_r.ausfaelle.empty() && ist < soll));
    if (!nichtDa.isEmpty())
        return {QStringLiteral("⚠ ") + nichtDa, stimmt};
    if (stimmt)
        return {tr("✓ Summe stimmt. ") + tr("Eingabe geht weiter."), stimmt};
    return {tr("Summe der Kreuze je Paar, wie sie auf dem Zettel steht (0 bis %1) · Bild ab/auf = nächster/voriger Wertungsrichter").arg(m_nt), stimmt};
}

Maskeninhalt::Stand Maskeninhalt::platzstand() const
{
    QStringList maengel;
    const auto leute = richterDerRunde(m_v, m_t, m_r);
    for (int w = 0; w < static_cast<int>(m_ids.size()); ++w)
        for (const Zettelmangel &m : zettelmaengel(m_t, m_r, m_ids[static_cast<std::size_t>(w)]))
            if (m.tanz == m_tanz)
                maengel << kennungText(leute, w) + QStringLiteral(": ") + kernText(platzmaengelText(m));
    const bool stimmt = tanzzustand(m_t, m_r, m_tanz) == Zettelzustand::Fertig;
    if (!maengel.isEmpty())
        return {QStringLiteral("⚠ ") + maengel.join(QStringLiteral(" · ")), stimmt};
    if (stimmt)
        return {tr("✓ Tanz vollständig. ") + tr("Eingabe geht weiter."), stimmt};
    return {tr("Plätze 1 bis %1 · L = Lift · Rücktaste = letzte Eingabe zurück · Bild ab/auf = nächster/voriger Tanz").arg(m_r.startnummern.size()), stimmt};
}

} // namespace tz
