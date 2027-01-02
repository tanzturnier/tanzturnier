#include "auslosungseingabe.h"

#include "anzeigenamen.h"
#include "sprache.h"

#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QDateTime>

#include <algorithm>

namespace tz {

static QString nummern(const std::vector<int> &l, const QString &trenner)
{
    QStringList s;
    for (int x : l)
        s << QString::number(x);
    return s.join(trenner);
}

QString Losungstext::herkunft(const QString &fehlerfarbe) const
{
    if (!da())
        return tr("Noch keine Auslosung. Gruppenzahl wählen und „Auslosen“, oder eine externe Auslosung übernehmen.");
    const char *const herkuenfte[] = {"", "ausgelost", "von Hand angepasst", "extern übernommen"};
    QString info = tr(herkuenfte[static_cast<int>(m_r.auslosung.herkunft)]);
    if (m_r.auslosung.herkunft == Losherkunft::Ausgelost)
        info = !m_r.auslosung.jeTanz && m_r.auslosung.startwert == 0 ? tr("feste Gruppen nach Startnummer")
                                                                   : info + tr(" (Startwert %1)").arg(m_r.auslosung.startwert);
    const QDateTime z = QDateTime::fromString(QString::fromStdString(m_r.auslosung.zeitpunkt), Qt::ISODate);
    if (z.isValid())
        info += tr(" am %1").arg(z.toString(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm"))));
    if (!passt())
        info = tr("<span style='color:%1'><b>Passt nicht mehr zum Starterfeld</b></span> – %2. "
                  "Anpassen oder neu auslosen.").arg(fehlerfarbe, info);
    return info;
}

bool Losungstext::solo() const
{
    return !m_r.einzelvortrag && hatSolotaenze(m_t, m_r);
}

QStringList Losungstext::spalten() const
{
    std::size_t gruppen = 0;
    for (const auto &tanz : m_r.auslosung.gruppen)
        gruppen = std::max(gruppen, tanz.size());
    QStringList l;
    for (std::size_t g = 0; g < gruppen; ++g)
        l << (solo() ? QStringLiteral("%1.") : tr("Gruppe %1")).arg(g + 1);
    return l;
}

QStringList Losungstext::taenze() const
{
    const auto &namen = effektiveTaenze(m_t, m_r);
    QStringList l;
    for (std::size_t d = 0; d < m_r.auslosung.gruppen.size(); ++d)
        l << (d < namen.size() ? anzeigeTanz(namen[d]) : tr("Tanz %1").arg(d + 1));
    return l;
}

QStringList Losungstext::zeile(int tanz) const
{
    const bool gemeinsam = solo() && !istSoloauftritt(m_t, m_r, tanz);
    QStringList l;
    for (const auto &gruppe : m_r.auslosung.gruppen[static_cast<std::size_t>(tanz)])
        l << (gemeinsam ? tr("alle") : nummern(gruppe, QStringLiteral(", ")));
    return l;
}

QString Losungstext::startnummern() const
{
    std::vector<int> n = antretendePaare(m_r);
    std::sort(n.begin(), n.end());
    return nummern(n, QStringLiteral(", "));
}

QString Losungstext::eingabetext(int tanz) const
{
    if (!da() || tanz >= static_cast<int>(m_r.auslosung.gruppen.size()))
        return {};
    QStringList zeilen;
    for (const auto &g : m_r.auslosung.gruppen[static_cast<std::size_t>(tanz)])
        zeilen << nummern(g, QStringLiteral(" "));
    return zeilen.join(u'\n');
}

// Je Auftritt eine Startnummer, auch wenn alle in einer Zeile stehen
static std::vector<std::vector<int>> vereinzelt(const std::vector<std::vector<int>> &gruppen)
{
    std::vector<std::vector<int>> einzeln;
    for (const auto &g : gruppen)
        for (int nr : g)
            einzeln.push_back({nr});
    return einzeln;
}

static std::vector<std::string> pruefe(const Runde &r, const Auslosung &a, const std::vector<std::string> &taenze, bool alleGleich)
{
    const int nt = static_cast<int>(taenze.size());
    std::vector<std::string> hinweise = pruefeAuslosung(a, antretendePaare(r), nt, alleGleich ? std::vector<std::string>(taenze.size(), "Alle Tänze") : taenze);
    if (alleGleich && !hinweise.empty()) // Meldungen nicht je Tanz wiederholen
        hinweise.resize(hinweise.size() / static_cast<size_t>(std::max(1, nt)));
    if (hinweise.empty() && istDuellfinale(r))
        if (const std::string h = duellHindernis(a); !h.empty())
            hinweise.push_back(h);
    return hinweise;
}

std::vector<std::string> leseAuslosung(const Turnier &t, const Runde &r, const QStringList &textJeTanz, bool alleGleich, Auslosung &ergebnis)
{
    const auto &taenze = effektiveTaenze(t, r);
    const int nt = static_cast<int>(taenze.size());
    std::vector<std::string> hinweise;
    std::vector<std::vector<std::vector<int>>> jeTanz;
    for (int d = 0; d < (alleGleich ? 1 : nt); ++d) {
        std::vector<std::string> zeilen;
        for (const QString &z : textJeTanz.value(d).split(QLatin1Char('\n')))
            zeilen.push_back(z.toStdString());
        std::vector<std::string> f;
        const auto gruppen = leseGruppenZeilen(zeilen, &f);
        jeTanz.push_back(r.einzelvortrag ? vereinzelt(gruppen) : gruppen); // vor dem Sortieren der Gruppen
        for (const auto &x : f)
            hinweise.push_back((alleGleich ? std::string() : taenze[static_cast<size_t>(d)] + ", ") + x);
    }
    ergebnis = baueAuslosung(jeTanz, nt, alleGleich);
    return hinweise.empty() ? pruefe(r, ergebnis, taenze, alleGleich) : hinweise;
}

} // namespace tz
