#include "netz/rollenautomat.h"

#include <QMap>

#include <algorithm>

namespace tz::netz {

Rollenautomat::Rollenautomat(QString eigeneKennung, QString veranstaltung, const Uhr &uhr,
                             Zeiten zeiten)
    : m_ich(std::move(eigeneKennung)), m_veranstaltung(std::move(veranstaltung)), m_uhr(uhr),
      m_zeiten(zeiten)
{
}

bool Rollenautomat::lebt(const HauptrechnerInfo &h) const
{
    return m_uhr.jetztMs() - h.zuletztMs < m_zeiten.hauptrechnerVerlorenMs;
}

void Rollenautomat::aufraeumen() const
{
    for (auto it = m_gesehen.begin(); it != m_gesehen.end();) {
        if (!lebt(it.value()))
            it = m_gesehen.erase(it);
        else
            ++it;
    }
}

void Rollenautomat::ankuendigungEmpfangen(const Ankuendigung &a, const QString &adresse)
{
    if (a.veranstaltung != m_veranstaltung || a.rechner == m_ich || a.amtszeit == 0)
        return;
    if (a.abschied()) {
        // Nur für den Konflikt: Ein Arbeitsplatz merkt es an der Verbindung.
        if (m_binHauptrechner) {
            m_gesehen.remove(a.rechner);
            if (m_abloesende.value(a.rechner) <= a.amtszeit)
                m_abloesende.remove(a.rechner);
        }
        return;
    }
    HauptrechnerInfo h;
    h.rechner = a.rechner;
    h.name = a.rechnerName;
    h.adresse = adresse;
    h.port = a.port;
    h.amtszeit = a.amtszeit;
    h.stand = a.stand;
    h.nimmtAn = a.nimmtAn;
    h.fingerabdruck = a.fingerabdruck;
    lebenszeichen(h);
}

void Rollenautomat::lebenszeichen(const HauptrechnerInfo &info)
{
    if (info.rechner == m_ich || info.amtszeit == 0)
        return;
    HauptrechnerInfo h = info;
    h.zuletztMs = m_uhr.jetztMs();
    m_gesehen.insert(h.rechner, h);
    m_hoechste = std::max(m_hoechste, h.amtszeit);
    if (m_binHauptrechner && h.amtszeit > m_eigeneAmtszeit) {
        m_abgeloest = true; // spätere Ernennung eines anderen Rechners
        m_abloesende.insert(h.rechner, h.amtszeit);
    }
    if (m_binHauptrechner && h.amtszeit == m_eigeneAmtszeit)
        m_zwilling = true; // doppelte Ernennung
}

void Rollenautomat::kenneAmtszeit(quint64 amtszeit)
{
    m_hoechste = std::max(m_hoechste, amtszeit);
    if (m_binHauptrechner && amtszeit > m_eigeneAmtszeit) {
        m_abgeloest = true;
        m_abloesende.insert(QString(), amtszeit); // von wem, ist nicht bekannt
    }
}

Rolle Rollenautomat::rolle() const
{
    aufraeumen();
    if (m_binHauptrechner) {
        if (m_abgeloest || m_zwilling)
            return Rolle::Konflikt;
        for (const HauptrechnerInfo &h : std::as_const(m_gesehen))
            if (h.amtszeit >= m_eigeneAmtszeit)
                return Rolle::Konflikt;
        return Rolle::Hauptrechner;
    }
    int mitHoechster = 0;
    for (const HauptrechnerInfo &h : std::as_const(m_gesehen))
        if (h.amtszeit == m_hoechste)
            ++mitHoechster;
    if (mitHoechster == 0)
        return Rolle::Getrennt;
    return mitHoechster == 1 ? Rolle::Arbeitsplatz : Rolle::Konflikt;
}

std::optional<HauptrechnerInfo> Rollenautomat::gefolgterHauptrechner() const
{
    if (rolle() != Rolle::Arbeitsplatz)
        return std::nullopt;
    for (const HauptrechnerInfo &h : std::as_const(m_gesehen))
        if (h.amtszeit == m_hoechste)
            return h;
    return std::nullopt;
}

QList<HauptrechnerInfo> Rollenautomat::andereHauptrechner() const
{
    aufraeumen();
    QList<HauptrechnerInfo> l;
    const auto gefolgt = m_binHauptrechner ? std::nullopt : gefolgterHauptrechner();
    for (const HauptrechnerInfo &h : std::as_const(m_gesehen))
        if (!gefolgt || gefolgt->rechner != h.rechner)
            l.append(h);
    std::sort(l.begin(), l.end(), [](const auto &x, const auto &y) {
        return x.amtszeit != y.amtszeit ? x.amtszeit > y.amtszeit : x.rechner < y.rechner;
    });
    return l;
}

Rollenautomat::Ernennung Rollenautomat::ernennen(bool trotzAktivemHauptrechner)
{
    aufraeumen();
    if (!trotzAktivemHauptrechner) {
        for (const HauptrechnerInfo &h : std::as_const(m_gesehen))
            if (h.amtszeit == m_hoechste)
                return Ernennung::AndererHauptrechnerAktiv;
    }
    m_hoechste = std::max(m_hoechste, m_eigeneAmtszeit) + 1;
    m_eigeneAmtszeit = m_hoechste;
    m_binHauptrechner = true;
    m_abgeloest = false;
    m_abloesende.clear();
    m_zwilling = false;
    return Ernennung::Ernannt;
}

void Rollenautomat::zuruecktreten()
{
    m_binHauptrechner = false;
    m_abgeloest = false;
    m_abloesende.clear();
    m_zwilling = false;
    m_eigeneAmtszeit = 0;
}

void Netzuebersicht::ankuendigungEmpfangen(const Ankuendigung &a, const QString &adresse)
{
    const QString schluessel = a.veranstaltung + QLatin1Char('|') + a.rechner;
    if (a.abschied()) {
        m_eintraege.remove(schluessel);
        return;
    }
    m_eintraege.insert(schluessel, Eintrag{a, adresse, m_uhr.jetztMs()});
}

QList<GefundeneVeranstaltung> Netzuebersicht::veranstaltungen() const
{
    QMap<QString, GefundeneVeranstaltung> je;
    const qint64 jetzt = m_uhr.jetztMs();
    for (const Eintrag &e : m_eintraege) {
        if (jetzt - e.zuletztMs >= m_zeiten.hauptrechnerVerlorenMs)
            continue;
        GefundeneVeranstaltung &g = je[e.a.veranstaltung];
        g.kennung = e.a.veranstaltung;
        g.name = e.a.veranstaltungName;
        g.datum = e.a.veranstaltungDatum;
        HauptrechnerInfo h;
        h.rechner = e.a.rechner;
        h.name = e.a.rechnerName;
        h.adresse = e.adresse;
        h.port = e.a.port;
        h.amtszeit = e.a.amtszeit;
        h.stand = e.a.stand;
        h.nimmtAn = e.a.nimmtAn;
        h.fingerabdruck = e.a.fingerabdruck;
        h.programm = e.a.programm;
        h.protokoll = e.a.protokoll;
        h.zuletztMs = e.zuletztMs;
        g.hauptrechner.append(h);
    }
    QList<GefundeneVeranstaltung> l = je.values();
    std::sort(l.begin(), l.end(), [](const auto &x, const auto &y) {
        return x.name != y.name ? x.name < y.name : x.kennung < y.kennung;
    });
    return l;
}

} // namespace tz::netz
