#include "zeitplanachse.h"

#include "anzeigenamen.h"

#include <QStringList>

#include <cstdlib>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }

Achsenblock::Lauf lauf(const Prognosezeit &l)
{
    return l.stand == Prognosezeit::Stand::Laeuft    ? Achsenblock::Lauf::Laeuft
           : l.stand == Prognosezeit::Stand::Beendet ? Achsenblock::Lauf::Beendet
                                                     : Achsenblock::Lauf::Offen;
}
} // namespace

Zeitplanachse::Zeitplanachse(const Zeitplantexte &texte, const QList<Planhinweis> &hinweise)
    : m_t(texte), m_hinweise(hinweise), m_tag(QDate::fromString(texte.tag(), Qt::ISODate))
{
    // Farbe je Turnier nach der Lage in der Turnierliste: bleibt beim Verschieben gleich.
    for (const Turnier &t : texte.veranstaltung().turniere)
        m_farben.insert(t.id, static_cast<int>(m_farben.size()));
}

QList<Achsenspalte> Zeitplanachse::spalten() const
{
    QList<Achsenspalte> l;
    if (m_t.tag().isEmpty())
        return l;
    for (int fl : m_t.flaechen()) {
        QString titel = m_t.flaechenName(fl);
        if (const Zeitplantag *plan = m_t.plan(fl); plan && !plan->positionen.empty() && plan->beginn.empty())
            titel += tr(" – Beginn fehlt");
        Achsenspalte spalte{fl, titel, {}, m_t.istVerspaetet(fl)};
        if (const Flaechenverspaetung *f = m_t.verspaetung(fl))
            spalte.verspaetung = tr("%1 min").arg((f->minuten < 0 ? QStringLiteral("−") : f->minuten > 0 ? QStringLiteral("+") : QStringLiteral("±"))
                                                  + QString::number(std::abs(f->minuten)));
        l << spalte;
    }
    return l;
}

// Ohne Beginn eines Plans: Blöcke ab dem frühesten Beginn des Tages, Uhrzeiten zeigt die Tabelle nicht.
int Zeitplanachse::ersatzbeginn() const
{
    constexpr int kKeiner = 48 * 3600;
    int ersatz = kKeiner;
    for (const Zeitplantag &t : m_t.veranstaltung().zeitplan.tage)
        if (qs(t.tag) == m_t.tag() && !t.positionen.empty())
            if (const auto *x = m_t.rechnung().zeit(t.positionen.front().id); !x->start.empty())
                ersatz = std::min(ersatz, sekundenAmTag(x->start, m_tag));
    return ersatz == kKeiner ? 9 * 3600 : ersatz;
}

QList<Achsenblock> Zeitplanachse::bloecke() const
{
    QList<Achsenblock> l;
    if (m_t.tag().isEmpty())
        return l;
    const int ersatz = ersatzbeginn();
    const auto flaechen = m_t.flaechen();
    for (int s = 0; s < flaechen.size(); ++s) {
        const Zeitplantag *plan = m_t.plan(flaechen[s]);
        if (!plan)
            continue;
        int laufend = ersatz;
        for (const Zeitplanposition &p : plan->positionen)
            if (const auto b = block(p, s, laufend)) {
                laufend = b->start + b->dauer;
                l << *b;
            }
    }
    // Vorgezogene und nachgeholte Blöcke stehen dort, wo sie wirklich liegen.
    if (m_t.prognose())
        std::stable_sort(l.begin(), l.end(), [](const Achsenblock &a, const Achsenblock &b) {
            return std::pair(a.spalte, a.start) < std::pair(b.spalte, b.start);
        });
    return l;
}

// Leer: übersprungen, steht nur in der Tabelle.
std::optional<Achsenblock> Zeitplanachse::block(const Zeitplanposition &p, int spalte, int laufend) const
{
    const Planzeit &t = *m_t.rechnung().zeit(p.id);
    const Prognosezeit *l = m_t.lauf(p.id);
    if (l && l->stand == Prognosezeit::Stand::Beendet && l->start.empty())
        return std::nullopt;
    const bool frei = p.art == Positionsart::FreierBlock;
    Achsenblock b;
    b.id = p.id;
    b.spalte = spalte;
    b.titel = frei ? anzeigeBlocktitel(p.titel) : m_t.turnierName(p.turnierId);
    b.zeile = m_t.positionsName(p, &t);
    b.farbe = frei ? -1 : m_farben.value(p.turnierId);
    if (l)
        b.lauf = lauf(*l);
    setzeZeiten(b, p, t, laufend);
    b.fest = istFest(m_t.veranstaltung(), p.id) || b.lauf != Achsenblock::Lauf::Offen;
    b.entfallen = t.ohneRunde;

    QStringList h{b.zeile.isEmpty() ? b.titel : b.titel + QStringLiteral(", ") + b.zeile};
    h << zeittext(b, t);
    if (istRundenblock(p) && !t.ohneRunde)
        h << rundentext(t);
    if (!p.nichtVor.empty())
        h << tr("nicht vor %1").arg(qs(p.nichtVor));
    if (b.schatten)
        h << tr("veröffentlicht: %1").arg(planuhr(p.veroeffentlicht));
    setzeWarnungen(b, h);
    b.hinweis = h.join(QLatin1Char('\n'));
    return b;
}

void Zeitplanachse::setzeZeiten(Achsenblock &b, const Zeitplanposition &p, const Planzeit &t, int laufend) const
{
    const auto [von, bis] = m_t.zeiten(p.id);
    b.start = von.empty() ? laufend : sekundenAmTag(von, m_tag);
    b.dauer = von.empty() || bis.empty() ? t.dauer : sekundenAmTag(bis, m_tag) - b.start;
    if (p.veroeffentlicht.empty() || von.empty() || !qs(p.veroeffentlicht).startsWith(m_t.tag()))
        return;
    if (const int s = sekundenAmTag(p.veroeffentlicht, m_tag); std::abs(s - b.start) >= 60)
        b.schatten = s;
}

QString Zeitplanachse::zeittext(const Achsenblock &b, const Planzeit &t) const
{
    const auto [von, bis] = m_t.zeiten(b.id);
    if (von.empty())
        return tr("%1 Minuten").arg(minutenText(t.dauer));
    const Prognosezeit *l = m_t.lauf(b.id);
    return (b.lauf == Achsenblock::Lauf::Laeuft    ? tr("läuft seit %1, voraussichtlich bis %2")
            : b.lauf == Achsenblock::Lauf::Beendet ? tr("%1 bis %2, beendet")
            : l                                    ? tr("voraussichtlich %1 bis %2")
                                                   : tr("%1 bis %2")).arg(planuhr(von), planuhr(bis))
           + tr(", %1 Minuten").arg(minutenText(b.dauer)) + (l && l->geschaetzt ? tr(", Beginn geschätzt") : QString());
}

QString Zeitplanachse::rundentext(const Planzeit &t) const
{
    if (t.vorlaeufig)
        return tr("Noch zu wenige Meldungen: vorläufig mit der kürzesten Rundenfolge geplant");
    return (t.erwartet ? tr("etwa %1 Paare erwartet, %2 Gruppen, %3 Tänze") : tr("%1 Paare, %2 Gruppen, %3 Tänze"))
        .arg(t.paare).arg(t.gruppen).arg(t.taenze.size());
}

void Zeitplanachse::setzeWarnungen(Achsenblock &b, QStringList &hilfe) const
{
    for (const Planhinweis &x : m_hinweise) {
        if (x.positionId != b.id)
            continue;
        hilfe << QStringLiteral("⚠ ") + (x.text.isEmpty() ? tr("gleichzeitig mit einem anderen Turnier derselben Personen") : x.text);
        if (x.art > Planhinweis::Vorschlag)
            b.warnung = std::max(b.warnung, x.art == Planhinweis::Hart ? Achsenblock::Warnung::Hart : Achsenblock::Warnung::Weich);
    }
}

std::optional<int> Zeitplanachse::jetzt(const std::string &uhrzeit) const
{
    if (m_t.tag().isEmpty() || !m_t.prognose())
        return std::nullopt;
    const int sek = sekundenAmTag(uhrzeit, m_tag);
    return sek >= 0 && sek < 30 * 3600 ? std::optional(sek) : std::nullopt;
}

} // namespace tz
