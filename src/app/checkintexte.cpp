#include "checkintexte.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "turniertitel.h"

#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/startnummern.h"

#include <algorithm>
#include <map>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
QString zahlOderStrich(int n) { return n >= 0 ? QString::number(n) : QStringLiteral("–"); }
} // namespace

QString zustandText(Anwesenheit a)
{
    switch (a) {
    case Anwesenheit::Offen: return QObject::tr("offen");
    case Anwesenheit::Anwesend: return QObject::tr("anwesend");
    case Anwesenheit::FehltEntschuldigt: return QObject::tr("fehlt entschuldigt");
    case Anwesenheit::FehltUnentschuldigt: return QObject::tr("fehlt unentschuldigt");
    }
    return {};
}

QString seitText(const std::string &iso)
{
    const std::string u = uhrzeitAus(iso);
    return u.empty() ? QString() : QObject::tr("anwesend %1").arg(qs(u));
}

QString wrZustandText(WrAnwesenheit z, const std::string &seit)
{
    switch (z) {
    case WrAnwesenheit::Anwesend: {
        const QString t = seitText(seit);
        return t.isEmpty() ? QObject::tr("anwesend") : t;
    }
    case WrAnwesenheit::Abgemeldet: return QObject::tr("abgemeldet");
    case WrAnwesenheit::Offen: break;
    }
    return QObject::tr("offen");
}

QString isoDatumText(const std::string &iso)
{
    if (iso.size() >= 10)
        return qs(iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4));
    return qs(iso);
}

QString fehlenText(int n) { return n == 1 ? QObject::tr("1 fehlt") : QObject::tr("%1 fehlen").arg(n); }

QString verbandsnummern(const Starter &s)
{
    QStringList l;
    for (const std::string *id : {&s.partner.dtvId, &s.partnerin.dtvId, &s.partner.wdsfId, &s.partnerin.wdsfId, &s.paarId, &s.wdsfKennung})
        if (!id->empty())
            l << qs(*id);
    l.removeDuplicates();
    return l.join(QStringLiteral(", "));
}

QString titelMitTermin(const Veranstaltung &v, int turnier)
{
    const Turnier &t = v.turniere[static_cast<size_t>(turnier)];
    QStringList l{anzeigeTitel(t, turnier)};
    if (!t.datum.empty() && turniertage(v).size() > 1)
        l << tagFilterText(t.datum);
    if (!t.uhrzeit.empty())
        l << qs(t.uhrzeit);
    return l.join(QStringLiteral(", "));
}

QStringList bedenkenTexte(const Veranstaltung &v, int turnier, int starterId, Sonderstart art)
{
    QStringList l;
    for (const std::string &x : nachmeldeBedenken(v, turnier, starterId, art))
        l << kernText(x);
    return l;
}

// ---------------------------------------------------------------------------
// Startbuch-Kontrolle
// ---------------------------------------------------------------------------

QString Startbuchtext::grenze(const Startbuchsektion &s)
{
    if (s.grenzePunkte < 0 && s.grenzePlatzierungen < 0)
        return tr("nicht bekannt");
    const QString text = tr("%1 Punkte, %2 Platzierungen").arg(zahlOderStrich(s.grenzePunkte), zahlOderStrich(s.grenzePlatzierungen));
    return s.grenzeBisPlatz > 0 ? text + tr(" (Platz 1–%1)").arg(s.grenzeBisPlatz) : text;
}

QStringList Startbuchtext::zeile(const Startbuchsektion &s)
{
    const auto buch = [&s](const QString &wert) { return s.daten ? wert : QStringLiteral("–"); };
    return {qs(s.turnierart), qs(s.gemeldeteKlasse), buch(qs(s.stand.startklasse)), buch(zahlOderStrich(s.stand.punkte)),
            buch(zahlOderStrich(s.stand.platzierungen)), grenze(s)};
}

QString Startbuchtext::quellen() const
{
    QStringList quellen;
    for (const Startbuchsektion &s : m_p.sektionen) {
        if (s.daten)
            quellen << tr("%1: Buchdaten aus %2, Stand %3")
                           .arg(qs(s.turnierart), s.stand.quelle.empty() ? tr("unbekannter Quelle") : kernText(s.stand.quelle),
                                s.stand.stand.empty() ? tr("unbekannt") : isoDatumText(s.stand.stand));
        if (!s.grenzeQuelle.empty())
            quellen << tr("%1: Grenze nach %2").arg(qs(s.turnierart), kernText(s.grenzeQuelle));
    }
    return quellen.join(QLatin1Char('\n'));
}

// Je Sektion der dringendste.
QString Startbuchtext::hinweise() const
{
    QStringList hinweise;
    for (Startbuchhinweis h : {Startbuchhinweis::KeineDaten, Startbuchhinweis::KlasseWeichtAb, Startbuchhinweis::AufstiegErfuellt}) {
        QStringList sektionen;
        for (const Startbuchsektion &s : m_p.sektionen)
            if (s.hinweis == h)
                sektionen << qs(s.turnierart);
        if (sektionen.isEmpty())
            continue;
        QString text = sektionen.join(QStringLiteral(", ")) + QStringLiteral(": ") + kernText(startbuchhinweisText(h));
        if (h == Startbuchhinweis::KeineDaten)
            text += QLatin1Char(' ') + tr("Die Klasse im Buch mit der gemeldeten vergleichen; weicht sie ab, die Turnierleitung fragen.");
        hinweise << text;
    }
    return hinweise.join(QLatin1Char('\n'));
}

// ---------------------------------------------------------------------------
// Trefferliste
// ---------------------------------------------------------------------------

Checkinliste::Checkinliste(const Veranstaltung &v, const Checkinbereich &b, const QString &text, bool nurOffene, bool mitStartgeld)
    : m_v(v), m_bereich(b), m_mitStartgeld(mitStartgeld)
{
    const bool alle = text.trimmed().isEmpty();
    std::vector<Checkintreffer> treffer = alle ? alleImBereich() : sucheZumCheckin(v, b, text.toStdString());
    m_aehnlich = !alle && !treffer.empty() && treffer.front().aehnlich;
    if (nurOffene)
        m_ausgeblendet = std::erase_if(treffer, [this](const Checkintreffer &t) { return erledigt(t); });
    m_aehnlich = m_aehnlich && !treffer.empty();
    for (const Checkintreffer &t : treffer)
        m_zeilen.push_back(t.wertungsrichterId ? richterzeile(t) : starterzeile(t));
}

std::vector<Checkintreffer> Checkinliste::alleImBereich() const
{
    std::vector<Checkintreffer> treffer;
    for (const Starter &s : m_v.starter) {
        Checkintreffer t;
        t.starterId = s.id;
        for (const Checkinzeile &z : meldungenZumCheckin(m_v, m_bereich, s.id))
            t.startnummern.push_back(z.startnummer);
        if (t.startnummern.empty())
            continue;
        std::sort(t.startnummern.begin(), t.startnummern.end());
        t.startnummern.erase(std::unique(t.startnummern.begin(), t.startnummern.end()), t.startnummern.end());
        treffer.push_back(t);
    }
    sortiereTreffer(m_v, treffer);
    return treffer;
}

// Ein gescannter Code öffnet immer, auch wenn das Paar schon da ist.
bool Checkinliste::erledigt(const Checkintreffer &t) const
{
    if (t.perCode || t.wertungsrichterId)
        return false;
    const auto zeilen = meldungenZumCheckin(m_v, m_bereich, t.starterId);
    return std::none_of(zeilen.begin(), zeilen.end(), [](const Checkinzeile &z) { return z.anwesenheit == Anwesenheit::Offen; });
}

Trefferzeile Checkinliste::richterzeile(const Checkintreffer &t) const
{
    const Wertungsrichter *w = findeWertungsrichter(m_v, t.wertungsrichterId);
    std::string seit;
    const WrAnwesenheit z = wrAnwesenheit(m_v, t.wertungsrichterId, checkintag(m_v, m_bereich), &seit);
    Trefferzeile zeile;
    zeile.id = t.wertungsrichterId;
    zeile.wertungsrichter = true;
    zeile.spalten = {w ? qs(w->kennung) : QString(), w ? tr("Wertungsrichter %1").arg(qs(w->name)) : QString(),
                     w ? qs(vereinOderNation(w->verein)) : QString(), kernText(t.hinweis), wrZustandText(z, seit)};
    return zeile;
}

static QString nameImCheckin(const Starter &s)
{
    return s.gesperrt ? Checkinliste::tr("(gesperrt) %1").arg(paarName(s)) : paarName(s);
}

Trefferzeile Checkinliste::starterzeile(const Checkintreffer &t)
{
    const Starter *s = findeStarter(m_v, t.starterId);
    QStringList nr;
    for (int n : t.startnummern)
        nr << QString::number(n);
    QString nummern = kernText(t.hinweis);
    if (t.hinweis.empty())
        nummern = s ? verbandsnummern(*s) : QString();
    Trefferzeile zeile;
    zeile.id = t.starterId;
    zeile.spalten = {nr.join(QStringLiteral(", ")), s ? nameImCheckin(*s) : QString(), s ? qs(vereinOderNation(s->verein)) : QString(),
                     nummern, standText(t.starterId)};
    if (m_mitStartgeld) {
        const Cent offen = startgeldDesStarters(m_v, t.starterId).offen;
        zeile.startgeld = offen > 0 ? anzeigeZahl(betragText(offen)) : tr("–");
    }
    if (s)
        zeile.artUndTag = artUndTag(*s, t);
    return zeile;
}

// Eine Sprechweise (UX-Prüfung B13): „offen“, „anwesend 18:16“, bei
// gemischtem Stand mehrerer Meldungen „1 von 2 anwesend“.
QString Checkinliste::standText(int starterId) const
{
    const std::vector<Checkinzeile> zeilen = meldungenZumCheckin(m_v, m_bereich, starterId);
    if (zeilen.empty())
        return QStringLiteral("–");
    const Anwesenheit erster = zeilen.front().anwesenheit;
    if (!std::all_of(zeilen.begin(), zeilen.end(), [erster](const Checkinzeile &c) { return c.anwesenheit == erster; })) {
        const auto da = std::count_if(zeilen.begin(), zeilen.end(), [](const Checkinzeile &c) { return c.anwesenheit == Anwesenheit::Anwesend; });
        return tr("%1 von %2 anwesend").arg(da).arg(zeilen.size());
    }
    if (erster != Anwesenheit::Anwesend)
        return zustandText(erster);
    std::string frueheste;
    for (const Checkinzeile &c : zeilen)
        if (!c.eingechecktUm.empty() && (frueheste.empty() || c.eingechecktUm < frueheste))
            frueheste = c.eingechecktUm;
    const QString seit = seitText(frueheste);
    return seit.isEmpty() ? zustandText(Anwesenheit::Anwesend) : seit;
}

static QString artText(StarterArt art)
{
    switch (art) {
    case StarterArt::Paar: return Checkinliste::tr("Paar");
    case StarterArt::Einzel: return Checkinliste::tr("Einzel");
    default: return Checkinliste::tr("Team");
    }
}

QString Checkinliste::artUndTag(const Starter &s, const Checkintreffer &t)
{
    m_arten.insert(s.art);
    std::map<std::string, int> eigene; // Tag → Nummer
    for (const Checkinzeile &c : meldungenZumCheckin(m_v, m_bereich, t.starterId)) {
        const Turnier &x = m_v.turniere[static_cast<size_t>(c.turnier)];
        const Meldung *m = meldungVon(x, t.starterId);
        eigene.emplace(nummerntag(m_v, x), m ? m->startnummer : 0);
        m_tage.insert(nummerntag(m_v, x));
    }
    // Je Tag eine andere Nummer: dazuschreiben, welche wann gilt.
    const bool jeTag = m_v.startnummernModus == StartnummernModus::JeTag && t.startnummern.size() > 1;
    QStringList teile{artText(s.art)};
    for (const auto &[tag, n] : eigene)
        teile << (jeTag ? tr("%1: Nr. %2").arg(tagFilterText(tag)).arg(n) : tagFilterText(tag));
    return teile.join(QStringLiteral(", "));
}

// B25: Spalte „IDs“ nur, wenn mindestens ein Wert vorhanden ist.
bool Checkinliste::mitNummern() const
{
    return std::any_of(m_zeilen.begin(), m_zeilen.end(), [](const Trefferzeile &z) { return !z.spalten[3].trimmed().isEmpty(); });
}

// Wen nur der Haken ausblendet, der ist gemeldet: Mit „Nichts gefunden“ schickte ihn der Helfer zur Turnierleitung (R4-CH-1).
QString Checkinliste::leerhinweis() const
{
    return m_ausgeblendet > 0 ? tr("„Nur offene“ blendet hier aus, wer schon eingecheckt oder als fehlend vermerkt ist (%1). Zum Anzeigen den Haken entfernen.").arg(m_ausgeblendet)
                              : tr("Nichts gefunden. Schreibweise prüfen oder „Alle Tage“ wählen. Wer nicht gemeldet ist, mit einem anderen Partner startet oder "
                                   "mit falschem Namen oder Verein geführt wird, geht zur Turnierleitung: Neue Paare und Stammdaten werden am Hauptrechner "
                                   "erfasst, danach findet die Suche sie hier.");
}

} // namespace tz
