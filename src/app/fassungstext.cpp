#include "fassungstext.h"

#include "anzeigenamen.h"

#include "kern/ablauf.h"
#include "kern/engine.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

QString Fassungstext::info() const
{
    QString info = herkunft();
    const bool mitWdsf = std::any_of(m_v.turniere.begin(), m_v.turniere.end(),
                                     [](const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; });
    const Fassungswahl wdsf = waehleFassungFuerDatum(Verband::WDSF, bezugsdatum(m_v));
    if (mitWdsf && wdsf.ersatz && wdsfFassung(m_v) == wdsf.kennung)
        info += u' ' + tr("WDSF: %1").arg(kernText(wdsf.hinweis));
    for (const Verband vb : verbaendeDerVeranstaltung(m_v)) {
        const Regelwerk &rw = regelnDerVeranstaltung(m_v, vb);
        if (rw.fehlt)
            info += nichtGeladen(vb, rw);
        else if ((vb == Verband::DTV || vb == Verband::TAF) && rw.eigen())
            info += u' ' + tr("Eigene Fassung: Listen und Bericht tragen „%1“.").arg(kernText(regelwerkVermerk(rw)));
    }
    return info;
}

QString Fassungstext::herkunft() const
{
    const Fassungswahl vorgabe = waehleFassungFuerDatum(Verband::DTV, bezugsdatum(m_v));
    if (tsoFassung(m_v) != vorgabe.kennung)
        return tr("Abweichend von der Vorgabe aus dem Datum (%1).").arg(qs(fassungsName(Verband::DTV, vorgabe.kennung)));
    // „Solange es kein aktuelles Regelwerk gibt, gilt das letzte vorhandene“
    // (Nutzer, 2026-12-19): ruhiger Hinweis, kein Sperrgrund.
    const QString text = tr("Vorgabe aus dem Datum der Veranstaltung.");
    return vorgabe.ersatz ? text + u' ' + kernText(vorgabe.hinweis) : text;
}

QString Fassungstext::nichtGeladen(Verband verband, const Regelwerk &rw) const
{
    const std::string letzte = neuesteFassung(verband);
    QString text = u' ' + tr("Die gespeicherte Fassung „%1“ (%2) ist nicht geladen; die Prüfung bleibt gesperrt.")
                              .arg(qs(rw.fassung), QLatin1String(verbandKennung(verband)));
    if (!letzte.empty())
        text += u' ' + tr("Zum bewussten Umstellen steht die letzte vorhandene Fassung %1 zur Auswahl.")
                           .arg(qs(fassungsName(verband, letzte)));
    return text;
}

QString Fassungstext::zusammenfassung() const
{
    if (m_v.turniere.empty())
        return tr("Noch keine Turniere. Über das Menü „Turnier“ → „Neues Turnier“ oder auf der Seite „Turniere“ anlegen.");
    std::size_t meldungen = 0;
    for (const Turnier &t : m_v.turniere)
        meldungen += t.meldungen.size();
    return tr("%1 Turnier(e) · %2 Starter in der zentralen Liste · %3 Meldungen · %4 Wertungsrichter · "
              "%5 Fläche(n) · %6 Wertungspanel(s)")
        .arg(m_v.turniere.size())
        .arg(m_v.starter.size())
        .arg(meldungen)
        .arg(m_v.wertungsrichter.size())
        .arg(m_v.flaechen.size())
        .arg(m_v.panels.size());
}

bool Fassungstext::gespeicherterStandFaelltWeg(Verband verband) const
{
    const Fassungsfelder &feld = fassungsfelder(verband);
    if ((m_v.regelwerk.*feld.inhalt).empty())
        return false;
    const std::string &summe = m_v.regelwerk.*feld.pruefsumme;
    const Regelwerk *installiert = findeRegelwerk(verband, fassungDerVeranstaltung(m_v, verband));
    return !installiert || installiert->pruefsumme != summe;
}

QString Fassungstext::standFaelltWeg(Verband verband) const
{
    return tr("Der in der Datei gespeicherte Stand von „%1“ weicht von der installierten Fassung ab oder ist nicht "
              "installiert. Er entfällt beim Umstellen und lässt sich danach nicht mehr auswählen.")
        .arg(qs(fassungsName(verband, fassungDerVeranstaltung(m_v, verband))));
}

std::optional<Fassungstext::Datumswechsel> Fassungstext::datumswechsel(Verband verband, const std::string &neuVon) const
{
    const std::string neu = fassungFuerDatum(verband, neuVon);
    if (neuVon == m_v.datumVon || fassungFuerDatum(verband, m_v.datumVon) == neu)
        return std::nullopt; // keine Fassungsgrenze überschritten
    const std::string bisher = fassungDerVeranstaltung(m_v, verband);
    if (neu.empty() || neu == bisher)
        return std::nullopt;
    // Nur fragen, wenn die Veranstaltung Turniere dieses Verbands hat (Schritt 8,
    // Kleinfund 5b). Ohne solche Turniere wirkt die Fassung noch nirgends: sie
    // folgt still dem Datum wie beim Anlegen, außer ein gespeicherter Stand
    // (eigene oder abweichende Fassung) fiele weg – dann bleibt sie.
    const bool betroffen = std::any_of(m_v.turniere.begin(), m_v.turniere.end(),
                                       [verband](const Turnier &t) { return verbandDesTurniers(t) == verband; });
    const bool standWeg = gespeicherterStandFaelltWeg(verband);
    if ((!betroffen && standWeg) || !fassungswechselGesperrt(m_v, verband).empty())
        return std::nullopt; // ein abgeschlossenes Turnier behält seine Fassung
    if (!betroffen)
        return Datumswechsel{neu, {}};
    QString text = tr("Das neue Datum fällt unter %1. Soll die Veranstaltung nach %1 statt nach %2 laufen?")
                       .arg(qs(fassungsName(verband, neu)), qs(fassungsName(verband, bisher)));
    if (standWeg)
        text += QStringLiteral("\n\n") + standFaelltWeg(verband);
    return Datumswechsel{neu, text};
}

} // namespace tz
