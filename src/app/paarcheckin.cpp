#include "paarcheckin.h"

#include "anzeigenamen.h"
#include "checkintexte.h"
#include "namenstext.h"
#include "turniertitel.h"

#include "kern/doppelstart.h"
#include "kern/engine.h"
#include "kern/kombiniert.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/startnummern.h"

#include <QStringList>
#include <QUuid>

#include <algorithm>

namespace tz {

Paarcheckin::Paarcheckin(Veranstaltung &v, const Checkinbereich &b, int starterId)
    : m_v(v), m_entwurf(v), m_bereich(b), m_starter(starterId), m_zeilen(meldungenZumCheckin(v, b, starterId))
{
    if (const Starter *s = starter())
        m_buchBeimOeffnen = s->startbuch;
}

const Starter *Paarcheckin::starter() const { return findeStarter(m_entwurf, m_starter); }
const Meldung *Paarcheckin::meldung(const Checkinzeile &c) const { return meldungVon(turnier(c), m_starter); }

// ---------------------------------------------------------------------------
// Anwesenheit
// ---------------------------------------------------------------------------

bool Paarcheckin::darfSetzen(int zeile, Anwesenheit a) const
{
    if (zeile < 0 || zeile >= static_cast<int>(m_zeilen.size()))
        return false;
    const Checkinzeile &c = m_zeilen[static_cast<std::size_t>(zeile)];
    if (c.abgeschlossen)
        return false;
    const Meldung *m = meldung(c);
    return a != Anwesenheit::Anwesend || !m || m->anwesenheit != Anwesenheit::FehltEntschuldigt || m_entwurf.checkin.entschuldigteEinchecken;
}

bool Paarcheckin::entschuldigtGeblieben(const Checkinzeile &c) const
{
    const Meldung *m = meldung(c);
    return !c.abgeschlossen && c.anwesenheit != Anwesenheit::Anwesend && m && m->anwesenheit == Anwesenheit::FehltEntschuldigt;
}

// Weicht die Auswahl vom gespeicherten Stand ab (auch der Vorschlag „anwesend“
// beim Öffnen), steht „bisher offen“ da: So ist zu sehen, was erst mit dem Speichern gilt.
QString Paarcheckin::stand(const Checkinzeile &c) const
{
    if (wirdZurueckgenommen(c.turnier))
        return tr("wird zurückgenommen");
    const Meldung *m = meldung(c);
    if (!m || nachgemeldetZu(c.turnier) >= 0)
        return tr("nicht gespeichert");
    const QString seit = m->anwesenheit == Anwesenheit::Anwesend ? seitText(m->eingechecktUm) : QString();
    const QString stand = seit.isEmpty() ? zustandText(m->anwesenheit) : seit;
    return m->anwesenheit == c.anwesenheit ? stand : tr("bisher %1").arg(stand);
}

QString Paarcheckin::titel(const Checkinzeile &c) const
{
    const Turnier &t = turnier(c);
    QString name = titelMitTermin(m_entwurf, c.turnier);
    if (c.status == Meldestatus::Nachgemeldet)
        name += tr(" (nachgemeldet)");
    for (const Meldung &m : t.meldungen)
        if (m.starterId == m_starter)
            name += sonderstartZusatz(m.sonderstart);
    if (c.abgeschlossen)
        name += tr(" – abgeschlossen");
    else if (c.rundenAngelegt)
        name += tr(" – Runden schon angelegt");
    if (const Starter *s = starter())
        if (const Doppelstartbefund d = pruefeDoppelstart(m_entwurf, t, *s); d.doppelstart())
            name += tr(" – Doppelstart (eingestuft %1)").arg(QString::fromStdString(d.eigeneGruppe));
    return name;
}

// ---------------------------------------------------------------------------
// Nachmeldung
// ---------------------------------------------------------------------------

Sonderstart Paarcheckin::sonderstart(int turnier) const
{
    const auto so = m_sonderstarts.find(turnier);
    return so != m_sonderstarts.end() ? so->second : Sonderstart::Keine;
}

int Paarcheckin::nachgemeldetZu(int ort) const
{
    for (int i : m_nachmeldungen)
        if (meldeortIndex(m_entwurf, i) == ort)
            return i;
    return -1;
}

bool Paarcheckin::zuruecknehmbar(const Checkinzeile &c, bool auchVorgemerkte) const
{
    return c.status == Meldestatus::Nachgemeldet && nachgemeldetZu(c.turnier) < 0 && (auchVorgemerkte || !wirdZurueckgenommen(c.turnier));
}

Turnier &Paarcheckin::ziel(int turnier) { return meldeort(m_entwurf, m_entwurf.turniere[static_cast<std::size_t>(turnier)]); }

bool Paarcheckin::braeuchteNeueNummer(int turnier, Sonderstart art) const
{
    Veranstaltung probe = m_entwurf;
    return meldeNachImCheckin(probe, turnier, m_starter, nullptr, {}, art) > 0
           && wdsfNummerUnzulaessig(probe, meldeort(probe, probe.turniere[static_cast<std::size_t>(turnier)]), m_starter);
}

bool Paarcheckin::meldeNach(int turnier, Sonderstart art, QString *fehler)
{
    std::string f;
    if (meldeNachImCheckin(m_entwurf, turnier, m_starter, &f, {}, art) == 0) {
        if (fehler)
            *fehler = kernText(f);
        return false;
    }
    m_nachmeldungen.push_back(turnier);
    m_sonderstarts[turnier] = art;
    return true;
}

int Paarcheckin::freieNummer(int turnier)
{
    const Turnier &t = ziel(turnier);
    return wdsfNummerUnzulaessig(m_entwurf, t, m_starter) ? std::max(0, freieWdsfNummer(m_entwurf, t, m_starter)) : 0;
}

// Gilt die Nummer auch in einem Turnier, das ein anderer Rechner bearbeitet, lehnt speichere() bis zur
// Freigabe ab: vorher sagen.
QString Paarcheckin::nummernsperre(int turnier) const
{
    if (!m_bearbeitetVon)
        return {};
    const int ort = meldeortIndex(m_entwurf, turnier);
    for (int i = 0; i < static_cast<int>(m_entwurf.turniere.size()); ++i) {
        const Turnier &x = m_entwurf.turniere[static_cast<std::size_t>(i)];
        if ((i != ort && !gleicherNummernkreis(m_entwurf, x, m_entwurf.turniere[static_cast<std::size_t>(ort)])) || !meldungVon(x, m_starter))
            continue;
        if (const QString wer = m_bearbeitetVon(x.id); !wer.isEmpty())
            return tr("„%1“ wird gerade an %2 bearbeitet. Mit der neuen Nummer lässt sich erst speichern, wenn dort die "
                      "Seite verlassen ist.")
                .arg(anzeigeTitel(x, i), wer);
    }
    return {};
}

void Paarcheckin::setzeNummer(int turnier, int nummer)
{
    if (setzeStartnummer(m_entwurf, ziel(turnier), m_starter, nummer))
        m_umnummern[turnier] = nummer;
}

void Paarcheckin::schliesseNachmeldungAb(int turnier, Sonderstart art)
{
    for (Meldung &m : ziel(turnier).meldungen)
        if (m.starterId == m_starter)
            m.sonderstart = art;
    const std::vector<Checkinzeile> alt = m_zeilen;
    m_zeilen = meldungenZumCheckin(m_entwurf, m_bereich, m_starter);
    for (Checkinzeile &z : m_zeilen)
        for (const Checkinzeile &a : alt)
            if (a.turnier == z.turnier)
                z.anwesenheit = a.anwesenheit;
}

// ---------------------------------------------------------------------------
// Startbuch
// ---------------------------------------------------------------------------

int Paarcheckin::nachmeldeturnierEsv() const
{
    for (std::size_t i = 0; i < m_entwurf.turniere.size(); ++i) {
        const Turnier &t = m_entwurf.turniere[i];
        const Meldung *m = t.ausEsv && t.esvNachmeldung ? meldungZu(m_entwurf, t, m_starter) : nullptr;
        if (m && m->status == Meldestatus::Nachgemeldet)
            return static_cast<int>(i);
    }
    return -1;
}

bool Paarcheckin::gleicheMitEsvAb(const std::function<bool(Starter &, const Turnier &)> &uebernimm)
{
    Starter *s = findeStarter(m_entwurf, m_starter);
    const int i = nachmeldeturnierEsv();
    if (!s || i < 0 || !uebernimm(*s, m_entwurf.turniere[static_cast<std::size_t>(i)]))
        return false;
    m_ausEsv = uebernimm;
    return true;
}

bool Paarcheckin::erneuereAngaben()
{
    std::vector<int> turniere;
    for (const Checkinzeile &c : m_zeilen)
        turniere.push_back(c.turnier);
    auto neu = startbuchangaben(m_entwurf, turniere, m_starter);
    const bool gleicheZeilen = std::equal(neu.begin(), neu.end(), m_angaben.begin(), m_angaben.end(), [](const Startbuchangabe &a, const Startbuchangabe &b) {
        return a.art == b.art && a.startgruppe == b.startgruppe && a.gemeldeteKlasse == b.gemeldeteKlasse;
    });
    m_angaben = std::move(neu);
    return gleicheZeilen;
}

void Paarcheckin::trageStartbuchEin(int zeile, const std::string &klasse, int punkte, int platzierungen, const std::string &jetzt)
{
    Starter *s = findeStarter(m_entwurf, m_starter);
    if (!s)
        return;
    const Startbuchangabe &a = m_angaben[static_cast<std::size_t>(zeile)];
    Startbuchstand b;
    b.turnierart = a.art;
    b.startgruppe = a.startgruppe;
    b.startklasse = klasse;
    b.punkte = klasse.empty() ? -1 : punkte;
    b.platzierungen = klasse.empty() ? -1 : platzierungen;
    b.quelle = satz("Startbuch, vorgelegt beim Check-in");
    b.stand = jetzt;
    tz::trageStartbuchEin(*s, b);
}

static const Startbuchstand *buchstand(const std::vector<Startbuchstand> &buch, const Startbuchangabe &a)
{
    const auto x = std::find_if(buch.rbegin(), buch.rend(), [&a](const Startbuchstand &b) { return b.turnierart == a.art && b.startgruppe == a.startgruppe; });
    return x == buch.rend() ? nullptr : &*x;
}

// Was hier geändert wurde, gegen den Stand beim Öffnen; leere Klasse = Eintrag zurücknehmen.
std::vector<Paarcheckin::Startbuchaenderung> Paarcheckin::startbuchaenderungen() const
{
    std::vector<Startbuchaenderung> l;
    const Starter *neu = starter();
    for (const Startbuchangabe &a : m_angaben) {
        const Startbuchstand *n = neu ? buchstand(neu->startbuch, a) : nullptr;
        const Startbuchstand *v = buchstand(m_buchBeimOeffnen, a);
        const Startbuchstand vorher = v ? *v : Startbuchstand{};
        if (n && (!v || v->startklasse != n->startklasse || v->punkte != n->punkte || v->platzierungen != n->platzierungen)) {
            l.push_back({vorher, *n});
        } else if (!n && v) {
            Startbuchstand leer;
            leer.turnierart = a.art;
            leer.startgruppe = a.startgruppe;
            l.push_back({vorher, leer});
        }
    }
    return l;
}

// ---------------------------------------------------------------------------
// Speichern
// ---------------------------------------------------------------------------

bool Paarcheckin::speichere(const std::string &jetzt, QString *fehler)
{
    const auto ohneFehler = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return grund.isEmpty();
    };
    if (!ohneFehler(inzwischenGeaendert()))
        return false;
    Checkinbuchung anderswo;
    if (m_bearbeitetVon && !ohneFehler(anderswoBearbeitet(betroffeneTurniere(anderswo))))
        return false;
    Veranstaltung kandidat = m_v;
    QStringList f;
    trageNachmeldungenEin(kandidat, jetzt, f);
    trageAnwesenheitEin(kandidat, jetzt, f);
    trageStartbuecherEin(kandidat, f);
    if (!ohneFehler(f.join(QLatin1Char('\n'))))
        return false;
    if (!anderswo.eintraege.empty()) {
        anderswo.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        anderswo.zeitpunkt = jetzt;
        anderswo.starterId = m_starter;
        if (!ohneFehler(m_einordnen(anderswo)))
            return false;
    }
    uebernimm(std::move(kandidat));
    return true;
}

QString Paarcheckin::inzwischenGeaendert() const
{
    for (const Checkinzeile &c : m_zeilen)
        if (c.turnier >= static_cast<int>(m_v.turniere.size()) || m_v.turniere[static_cast<std::size_t>(c.turnier)].id != turnier(c).id)
            return tr("Die Turnierliste wurde geändert. Bitte den Paar-Dialog erneut öffnen.");
    // Ein Check-in-Platz im Netz kann dasselbe Paar inzwischen eingecheckt haben.
    for (const Checkinzeile &c : m_zeilen) {
        const Meldung *jetzt = meldungVon(m_v.turniere[static_cast<std::size_t>(c.turnier)], m_starter);
        const Meldung *gesehen = meldung(c);
        if (jetzt && gesehen && jetzt->anwesenheit != gesehen->anwesenheit && jetzt->anwesenheit != c.anwesenheit && nachgemeldetZu(c.turnier) < 0)
            return kernText("Der Check-in wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
    }
    return {};
}

// Bearbeitet ein anderer Rechner ein betroffenes Turnier, ginge die Eingabe mit seinem nächsten Stand verloren. Eine
// Anwesenheit übernimmt er über das Protokoll (`anderswo`); eine Nachmeldung oder andere Nummer nicht.
std::set<int> Paarcheckin::betroffeneTurniere(Checkinbuchung &anderswo) const
{
    std::set<int> betroffen;
    for (int i : m_nachmeldungen) {
        betroffen.insert(meldeortIndex(m_v, i));
        if (meldungVon(m_v.turniere[static_cast<std::size_t>(i)], m_starter)) // abgemeldet im Partner (ältere Datei): zieht um
            betroffen.insert(i);
    }
    for (int i : m_ruecknahmen)
        betroffen.insert(meldeortIndex(m_v, i));
    for (const Checkinzeile &c : m_zeilen) {
        const Turnier &x = m_v.turniere[static_cast<std::size_t>(c.turnier)];
        const Meldung *m = meldungVon(x, m_starter);
        if (wirdZurueckgenommen(c.turnier) || (m && m->anwesenheit == c.anwesenheit))
            continue;
        if (m && m_einordnen && !betroffen.count(c.turnier) && !m_bearbeitetVon(x.id).isEmpty())
            anderswo.eintraege.push_back({x.id, m->anwesenheit, c.anwesenheit, false, Sonderstart::Keine});
        else
            betroffen.insert(c.turnier);
    }
    for (const auto &[ziel, nummer] : m_umnummern)
        for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i)
            if (const Turnier &x = m_v.turniere[static_cast<std::size_t>(i)];
                gleicherNummernkreis(m_v, x, m_v.turniere[static_cast<std::size_t>(ziel)]) && meldungVon(x, m_starter))
                betroffen.insert(i);
    return betroffen;
}

QString Paarcheckin::anderswoBearbeitet(const std::set<int> &betroffen) const
{
    for (int i : betroffen) {
        const Turnier &x = m_v.turniere[static_cast<std::size_t>(i)];
        if (const QString wer = m_bearbeitetVon(x.id); !wer.isEmpty())
            return tr("„%1“ wird gerade an %2 bearbeitet. Nichts gespeichert: bitte dort die Seite verlassen und hier noch "
                      "einmal speichern.")
                .arg(anzeigeTitel(x, i), wer);
    }
    return {};
}

void Paarcheckin::trageNachmeldungenEin(Veranstaltung &kandidat, const std::string &jetzt, QStringList &fehler) const
{
    if (const int i = nachmeldeturnierEsv(); m_ausEsv && i >= 0)
        if (Starter *s = findeStarter(kandidat, m_starter))
            m_ausEsv(*s, m_entwurf.turniere[static_cast<std::size_t>(i)]);
    for (int i : m_nachmeldungen) {
        std::string e;
        if (meldeNachImCheckin(kandidat, i, m_starter, &e, jetzt, sonderstart(i)) == 0)
            fehler << kernText(e);
        const auto neu = m_umnummern.find(i);
        if (e.empty() && neu != m_umnummern.end()
            && !setzeStartnummer(kandidat, meldeort(kandidat, kandidat.turniere[static_cast<std::size_t>(i)]), m_starter, neu->second))
            fehler << tr("Die Startnummer %1 ist inzwischen vergeben. Bitte den Dialog schließen und neu öffnen.").arg(neu->second);
    }
    for (int i : m_ruecknahmen)
        if (const std::string e = nimmNachmeldungZurueck(kandidat, i, m_starter, jetzt); !e.empty())
            fehler << kernText(e);
}

void Paarcheckin::trageAnwesenheitEin(Veranstaltung &kandidat, const std::string &jetzt, QStringList &fehler) const
{
    for (const Checkinzeile &c : m_zeilen) {
        if (wirdZurueckgenommen(c.turnier))
            continue;
        const std::string e = checkeEin(kandidat, c.turnier, m_starter, c.anwesenheit, jetzt);
        if (!e.empty())
            fehler << anzeigeTitel(kandidat.turniere[static_cast<std::size_t>(c.turnier)], c.turnier) + QStringLiteral(": ") + kernText(e);
    }
}

void Paarcheckin::trageStartbuecherEin(Veranstaltung &kandidat, QStringList &fehler) const
{
    Starter *s = findeStarter(kandidat, m_starter);
    if (!s)
        return;
    for (const Startbuchaenderung &a : startbuchaenderungen()) {
        if (!startbuchUnveraendert(*s, a.vorher, a.neu)) {
            fehler << tr("Der Stand des Startbuchs wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
            return;
        }
        tz::trageStartbuchEin(*s, a.neu);
    }
}

void Paarcheckin::uebernimm(Veranstaltung &&kandidat)
{
    m_v = std::move(kandidat);
    m_entwurf = m_v;
    if (const Starter *s = starter())
        m_buchBeimOeffnen = s->startbuch;
    m_nachmeldungen.clear();
    m_ruecknahmen.clear();
    m_ausEsv = nullptr;
    m_sonderstarts.clear();
    m_umnummern.clear();
    m_zeilen = meldungenZumCheckin(m_v, m_bereich, m_starter);
}

// ---------------------------------------------------------------------------
// Buchung am Arbeitsplatz
// ---------------------------------------------------------------------------

Checkinbuchung Paarcheckin::buchung(const std::string &jetzt) const
{
    Checkinbuchung b;
    b.starterId = m_starter;
    b.zeitpunkt = jetzt;
    for (const Checkinzeile &c : m_zeilen) {
        const Turnier &t = turnier(c);
        const Meldung *m = meldung(c);
        const Anwesenheit vorher = m ? m->anwesenheit : Anwesenheit::Offen;
        if (const int zu = nachgemeldetZu(c.turnier); zu >= 0)
            b.eintraege.push_back({m_entwurf.turniere[static_cast<std::size_t>(zu)].id, Anwesenheit::Offen, Anwesenheit::Offen, true, sonderstart(zu)});
        if (wirdZurueckgenommen(c.turnier))
            b.eintraege.push_back({t.id, Anwesenheit::Offen, Anwesenheit::Offen, false, Sonderstart::Keine, true});
        else if (c.anwesenheit != vorher)
            b.eintraege.push_back({t.id, vorher, c.anwesenheit, false, Sonderstart::Keine});
    }
    for (const Startbuchaenderung &a : startbuchaenderungen()) {
        b.startbuch.push_back(a.neu);
        b.startbuchVorher.push_back(a.vorher);
    }
    if (!b.startbuch.empty() && b.eintraege.empty() && !m_zeilen.empty()) { // nur das Startbuch: Eine Buchung nennt immer ein Turnier.
        const Checkinzeile &c = m_zeilen.front();
        b.eintraege.push_back({turnier(c).id, c.anwesenheit, c.anwesenheit, false, Sonderstart::Keine});
    }
    return b;
}

static bool eintragSichtbar(const Veranstaltung &v, int starterId, const Checkinbuchung::Eintrag &e)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&e](const Turnier &x) { return x.id == e.turnierId; });
    if (t == v.turniere.end())
        return false;
    const Meldung *m = meldungVon(*t, starterId);
    const bool gemeldet = m && m->status != Meldestatus::Abgemeldet;
    return e.ruecknahme ? !gemeldet : gemeldet && (e.nachmeldung || m->anwesenheit == e.neu);
}

bool Paarcheckin::sichtbar(const Checkinbuchung &b) const
{
    if (const Starter *s = findeStarter(m_v, m_starter))
        for (const Startbuchstand &x : b.startbuch)
            if (std::find(s->startbuch.begin(), s->startbuch.end(), x) == s->startbuch.end() && !x.startklasse.empty())
                return false;
    return std::all_of(b.eintraege.begin(), b.eintraege.end(), [this](const Checkinbuchung::Eintrag &e) { return eintragSichtbar(m_v, m_starter, e); });
}

// Für den Druck gilt der Stand des Hauptrechners: Er vergibt die Nummer einer Nachmeldung.
void Paarcheckin::nachBuchung(const Checkinbuchung &b)
{
    if (m_bereich.turnier >= 0) { // Die Turnierliste kann sich inzwischen verschoben haben.
        const int id = m_entwurf.turniere[static_cast<std::size_t>(m_bereich.turnier)].id;
        const auto t = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
        if (t == m_v.turniere.end()) {
            m_zeilen.clear();
            return;
        }
        m_bereich.turnier = static_cast<int>(t - m_v.turniere.begin());
    }
    m_zeilen = meldungenZumCheckin(m_v, m_bereich, m_starter);
    for (Checkinzeile &c : m_zeilen)
        for (const Checkinbuchung::Eintrag &e : b.eintraege)
            if (!e.nachmeldung && !e.ruecknahme && e.turnierId == m_v.turniere[static_cast<std::size_t>(c.turnier)].id)
                c.anwesenheit = e.neu; // bestätigt, auch wenn der Stand noch unterwegs ist
}

} // namespace tz
