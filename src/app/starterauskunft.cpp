#include "starterauskunft.h"

#include "anzeigenamen.h"
#include "turniertitel.h"

#include "kern/doppelstart.h"
#include "kern/equality.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"
#include "kern/startnummern.h"

#include <algorithm>

namespace tz {

QString Starterauskunft::mitTurnier(int turnier, const std::string &hinweis) const
{
    const QString text = kernText(hinweis);
    return m_v.turniere.size() > 1 ? anzeigeTitel(m_v.turniere[static_cast<std::size_t>(turnier)], turnier) + QStringLiteral(": ") + text : text;
}

QStringList Starterauskunft::equalityHinweise() const
{
    QStringList zeilen;
    const Turnier *erstes = nullptr;
    for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(i)];
        const Meldung *m = meldungVon(t, m_s.id);
        if (!m)
            continue;
        erstes = erstes ? erstes : &t;
        for (const std::string &h : zulassungshinweise(m_v, t, m_s, m->startnummer, false))
            zeilen << mitTurnier(i, h);
    }
    // Mindestalter ist nicht erfasst: bei jeder Meldung bestätigen lassen.
    if (erstes)
        if (const std::string a = mindestalterHinweis(m_v, *erstes); !a.empty())
            zeilen << QString::fromStdString(a);
    return zeilen;
}

QStringList Starterauskunft::doppelstartHinweise() const
{
    QStringList zeilen;
    for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(i)];
        if (const Meldung *m = meldungVon(t, m_s.id); m && startet(*m))
            for (const std::string &h : doppelstarthinweise(m_v, t, m_s, m->startnummer))
                zeilen << mitTurnier(i, h);
    }
    return zeilen;
}

QString Starterauskunft::startbuchText(const Startbuchstand &b) const
{
    const auto zahl = [](int n) { return n < 0 ? QStringLiteral("–") : QString::number(n); };
    return tr("Startbuch %1, %2: %3-Klasse, %4 Punkte, %5 Platzierungen. Bei einem Partnerwechsel erlöschen Punkte und Platzierungen.")
        .arg(anzeigeBezeichnung(QString::fromStdString(b.turnierart)), anzeigeBezeichnung(QString::fromStdString(b.startgruppe)),
             QString::fromStdString(b.startklasse), zahl(b.punkte), zahl(b.platzierungen));
}

QStringList Starterauskunft::hinweise() const
{
    QStringList zeilen;
    if (istEquality(m_s))
        zeilen << equalityHinweise();
    zeilen << doppelstartHinweise();
    for (const Startbuchstand &b : m_s.startbuch)
        if (mitStartbuchregel(m_v, b))
            zeilen << startbuchText(b);
    return zeilen;
}

bool Starterauskunft::mitStartbuch() const
{
    return std::any_of(m_s.startbuch.begin(), m_s.startbuch.end(), [this](const Startbuchstand &b) { return mitStartbuchregel(m_v, b); });
}

QString Starterauskunft::teilnahmeAbgelehnt(int turnier, bool melden) const
{
    const Turnier &gewaehlt = m_v.turniere[static_cast<std::size_t>(turnier)];
    const Turnier &ort = m_v.turniere[static_cast<std::size_t>(meldeortIndex(m_v, turnier))]; // kombiniert: das führende
    const Meldung *gemeldet = meldungZu(m_v, gewaehlt, m_s.id);
    if (const std::string grund = aenderungGesperrt(m_v, ort); !grund.empty())
        return kernText(grund);
    if (melden)
        return gemeldet ? QString() : kernText(nachmeldungGesperrt(m_v, gewaehlt, m_s.id));
    if (const std::string grund = teilnahmeGesperrt(m_v, ort, m_s.id); !grund.empty())
        return kernText(grund);
    if (gemeldet && gemeldet->ausEsv)
        return tr("Diese Meldung kommt aus der Startliste der ESV. Bitte in der Startliste des Turniers, Spalte „Meldung“, abmelden.");
    return {};
}

bool setzeEinheitlicheNummer(Veranstaltung &v, Starter &s, int nummer)
{
    Turnier *gemeldet = nullptr;
    for (Turnier &t : v.turniere)
        if (meldungVon(t, s.id))
            gemeldet = &t;
    if (nummer == 0 && gemeldet)
        return false;
    // Frei in allen Turnieren, in denen er gemeldet ist (und veranstaltungsweit).
    if (nummer != 0 && !startnummerFrei(v, Turnier{}, nummer, s.id))
        return false;
    if (gemeldet)
        return setzeStartnummer(v, *gemeldet, s.id, nummer);
    s.globaleNummer = nummer;
    return true;
}

} // namespace tz
