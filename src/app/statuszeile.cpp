#include "statuszeile.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/testmodus.h"

namespace tz {

QString Statustext::regelsatz(const std::string &deutsch) const { return regelText(m_v, m_t, kernText(deutsch)); }

const Runde *Statustext::runde() const
{
    const int i = m_t.ablauf.runde;
    return i < 0 || i >= static_cast<int>(m_t.runden.size()) ? nullptr : &m_t.runden[static_cast<std::size_t>(i)];
}

void Statustext::setze(Statuszeile &s, const char *zustand, const QString &wort, const QString &text) const
{
    s.zustand = QString::fromLatin1(zustand);
    s.wort = wort;
    s.text = text;
}

void Statustext::abgeschlossen(Statuszeile &s, const Ablaufkontext &k) const
{
    // Die gespeicherte Datei ist noch nicht übermittelt; das sagt sonst nichts mehr.
    const Abschlusslage lage = abschlusslageImTurnier(m_v, m_t, k.abschluss);
    if ((lage.esvNoetig && !lage.esvErstellt) || !lage.esvPartnerOffen.empty())
        setze(s, "wartet", tr("Wartet"), tr("Abgeschlossen · ESV-Ergebnisdatei noch nicht gespeichert"));
    else
        setze(s, "erledigt", tr("Erledigt"),
              lage.esvNoetig && !istTestveranstaltung(m_v) ? tr("Abgeschlossen · ESV-Datei hochladen und in der ESV signieren")
                                                           : tr("Das Turnier ist abgeschlossen."));
}

void Statustext::bereit(Statuszeile &s, const Hindernis &hindernis, const Lage &lage) const
{
    const Ablaufschritt schritt = m_t.ablauf.schritt;
    // In den übrigen Schritten steht die Zahl schon in der Überschrift, Tabelle oder Auswahl.
    const bool mitStand = schritt == Ablaufschritt::Checkin || schritt == Ablaufschritt::Wertung || schritt == Ablaufschritt::Turnierende;
    setze(s, "bereit", tr("Bereit"), mitStand ? regelsatz(hindernis.stand) : QString());
    if (runde() && schritt == Ablaufschritt::Rundenermittlung && !losungOhneCheckinOffen(m_t, *runde()).empty()) // „Weiter“ fragt nach
        setze(s, "wartet", tr("Wartet"), tr("Noch nicht ausgelost"));
    if (lage.paareOffen || lage.summenFalsch) // geht weiter, ist aber noch nicht fertig
        setze(s, "wartet", tr("Wartet"), s.text);
    if (lage.summenFalsch) {
        const Summenkontrolle k = kreuzsummenkontrolle(m_t, *runde());
        s.text = tr("Kreuze: %1 von %2").arg(k.summe).arg(k.soll);
    }
}

Statuszeile Statustext::zeile(const Ablaufkontext &k, const Hindernis &hindernis, const Lage &lage) const
{
    const bool zu = m_t.ablauf.zustand == Ablaufzustand::Abgeschlossen;
    const bool ausgefallen = m_t.ablauf.zustand == Ablaufzustand::Ausgefallen;
    // Die Überschrift nennt die Runde schon („Vorrunde: 3 von 50 Zetteln …“ → „3 von 50 Zetteln …“).
    QString grund = regelsatz(hindernis.text);
    if (const QString vorn = anzeigeRundenname(QString::fromStdString(rundenName(m_t, m_t.ablauf.runde))) + QStringLiteral(": ");
        runde() && grund.startsWith(vorn))
        grund = grund.mid(vorn.size());
    Statuszeile s;
    if (zu)
        abgeschlossen(s, k);
    else if (ausgefallen)
        setze(s, "hinweis", tr("Ausgefallen"), grund);
    else if (hindernis.art == Hindernisart::Wartet)
        setze(s, "wartet", tr("Wartet"), grund);
    else if (hindernis.art == Hindernisart::Blockiert)
        setze(s, "blockiert", tr("Blockiert"), grund);
    else
        bereit(s, hindernis, lage);
    if (m_t.ablauf.schritt == Ablaufschritt::Wertung && !lage.zettelAbweichung.isEmpty() && !zu)
        setze(s, "wartet", tr("Wartet"), lage.zettelAbweichung);
    s.ansage = s.text.isEmpty() ? s.wort : s.wort + QStringLiteral(": ") + s.text;
    // Die Zahl steht groß im Kopf; neben „Weiter“ bleibt nur, was sie nicht sagt.
    s.mitZahl = hindernis.soll > 0 && !zu && !ausgefallen;
    if (s.mitZahl && (s.text == grund || s.text == regelsatz(hindernis.stand)))
        s.text = regelsatz(hindernis.rest);
    return s;
}

} // namespace tz
