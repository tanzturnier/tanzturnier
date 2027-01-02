#include "zweabgleich.h"

#include <algorithm>
#include <string>
#include <vector>

namespace tz {

void Zweabgleich::zaehle(const Antwort &a)
{
    if (a.gefunden || a.unbekannt)
        ++m_erledigt;
    else if (m_fehler.isEmpty())
        m_fehler = a.fehler;
}

static std::vector<std::string> sortiert(std::vector<std::string> l)
{
    std::sort(l.begin(), l.end());
    return l;
}

QStringList Zweabgleich::abweichungen(const Wertungsrichter &vorher, const Wertungsrichter &jetzt, const Antwort &a)
{
    QStringList felder;
    if (jetzt.name != vorher.name)
        felder << tr("Name bisher %1").arg(QString::fromStdString(vorher.name));
    if (jetzt.verein.name != vorher.verein.name || jetzt.verein.ltv != vorher.verein.ltv)
        felder << tr("Verein");
    if (jetzt.verein.nation != vorher.verein.nation)
        felder << tr("Nation");
    if (a.gefunden && !a.ohneLizenz && !vorher.esvLizenzen.abgerufen.empty()
        && sortiert(jetzt.esvLizenzen.lizenzen) != sortiert(vorher.esvLizenzen.lizenzen))
        felder << tr("Lizenzen");
    return felder;
}

void Zweabgleich::vergleiche(const QString &dtvId, const Wertungsrichter &vorher, const Wertungsrichter &jetzt, const Antwort &a)
{
    const QString name = QString::fromStdString(jetzt.name);
    if (const QStringList felder = abweichungen(vorher, jetzt, a); !felder.isEmpty())
        m_anders << QStringLiteral("%1 (%2)").arg(name, felder.join(QStringLiteral(", ")));
    if (a.unbekannt)
        m_unbekannt << QStringLiteral("%1 (%2)").arg(name, dtvId);
    else if (a.gefunden && a.ohneLizenz)
        m_ohneLizenz << name;
}

QString Zweabgleich::fortschritt() const { return tr("Frage die ESV: %1 von %2 …").arg(m_erledigt).arg(m_gesamt); }

QList<Zweabgleich::Gruppe> Zweabgleich::gruppen() const
{
    QList<Gruppe> l{{tr("Vom Export abweichend, es gilt die ESV: %1."), m_anders},
                    {tr("Der ESV unbekannt: %1."), m_unbekannt},
                    {tr("Laut ESV ohne Lizenz: %1."), m_ohneLizenz}};
    l.removeIf([](const Gruppe &g) { return g.namen.isEmpty(); });
    return l;
}

QString Zweabgleich::ergebnis() const
{
    constexpr int kHoechstens = 8; // alle stehen im Hinweis zur Meldung
    QStringList t{m_fehler.isEmpty() ? tr("ESV: %1 Personen anhand der DTV-ID geprüft.").arg(m_erledigt)
                                     : tr("Die Prüfung bei der ESV ist nicht vollständig (%1 von %2): %3").arg(m_erledigt).arg(m_gesamt).arg(m_fehler)};
    for (const Gruppe &g : gruppen()) {
        QString kurz = g.namen.mid(0, kHoechstens).join(QStringLiteral("; "));
        if (g.namen.size() > kHoechstens)
            kurz += QLatin1Char(' ') + tr("und %1 weitere").arg(g.namen.size() - kHoechstens);
        t << g.satz.arg(kurz);
    }
    return t.join(QLatin1Char(' '));
}

QString Zweabgleich::einzelheiten() const
{
    QStringList alles;
    for (const Gruppe &g : gruppen())
        alles << g.satz.arg(QLatin1Char('\n') + g.namen.join(QLatin1Char('\n')));
    return alles.join(QStringLiteral("\n\n"));
}

} // namespace tz
