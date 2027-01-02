#include "seitensperre.h"

namespace tz {

// Lebenszyklus „vorerst“: angefordert wird bei der ersten Eingabe (Klick,
// Taste) auf einer Seite mit Sperrbereich – robuster als der Fokus, der auch
// beim bloßen Blättern wandert. Am Hauptrechner kommt die Antwort sofort,
// die Eingabe geht bei Erteilung durch. Am Arbeitsplatz wird die erste
// Eingabe geschluckt, bis die Antwort da ist.
bool Seitensperre::eingabe(const Seitenlage &seite, bool anfordern)
{
    const QString &b = seite.bereich;
    if (b.isEmpty())
        return seite.nurAnsicht;
    if (seite.nurAnsicht && !seite.bearbeitbar)
        return true; // Runden-/Ergebnisseite am Arbeitsplatz weiter nur Ansicht
    if (m_bereich == b && m_wege.haelt(b))
        return false;
    if (!anfordern || (m_angefragt && m_bereich == b))
        return true;
    verlasse(b);
    m_bereich = b;
    m_angefragt = true;
    m_wege.anfordern(b); // kann beantwortet() schon aufrufen: danach neu nachsehen
    if (m_angefragt && seite.arbeitsplatz)
        m_wege.hinweisGeaendert();
    return !(m_bereich == b && m_wege.haelt(b));
}

bool Seitensperre::beantwortet(const QString &bereich, bool erteilt)
{
    if (bereich != m_bereich)
        return false;
    m_angefragt = false;
    if (!erteilt)
        m_bereich.clear(); // die Seite hält nichts (mehr)
    return true;
}

void Seitensperre::gibAb()
{
    if (m_bereich.isEmpty())
        return;
    const QString b = m_bereich;
    m_bereich.clear();
    m_angefragt = false;
    m_wege.freigeben(b);
    m_wege.hinweisGeaendert();
}

void Seitensperre::verlasse(const QString &jetzigerBereich)
{
    if (!m_bereich.isEmpty() && m_bereich != jetzigerBereich)
        gibAb();
}

Seitenhinweis Seitensperre::hinweis(const Seitenlage &seite, const QString &name, const QString &bei) const
{
    const QString &b = seite.bereich;
    if (seite.abgeloest)
        return {tr("Nur Ansicht: Ein anderer Rechner ist jetzt Hauptrechner dieser Veranstaltung. Hier die Bereitstellung beenden (Menü Netzwerk)."), true};
    if (b.isEmpty())
        return {};
    if (!bei.isEmpty())
        return {tr("Wird gerade an Rechner „%1“ bearbeitet – nur Ansicht").arg(bei), true};
    if (!seite.nurAnsicht || !seite.bearbeitbar)
        return {};
    if (m_bereich == b && m_wege.haelt(b))
        return {tr("%1: Sie bearbeiten sie an diesem Rechner; Änderungen gehen an den Hauptrechner.").arg(name)};
    if (m_bereich == b && m_angefragt)
        return {tr("Bearbeiten wird beim Hauptrechner angefragt …")};
    return {tr("Zum Bearbeiten in die Seite klicken – der Hauptrechner gibt sie dann für diesen Rechner frei.")};
}

QString Seitensperre::ablehnung(const QString &name, const QString &bei)
{
    return bei.isEmpty() ? tr("%1 kann an diesem Rechner gerade nicht bearbeitet werden.").arg(name)
                         : tr("%1 wird gerade an Rechner „%2“ bearbeitet – nur Ansicht.").arg(name, bei);
}

} // namespace tz
