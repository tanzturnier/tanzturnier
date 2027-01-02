// Startgeld im Druck (2026-12-20): Quittung je Starter und Abrechnung der
// Veranstaltung. Keine eigene Rechnung: Soll, bezahlt, offen und die
// Verteilung auf Turniere kommen aus kern/startgeld (berechneStartgeld,
// startgeldDesStarters), die Buchungen aus Veranstaltung::zahlungen.
//
// Festlegungen:
// - Keine Unterschriftslinie (Ergebnis- und Kassenbelege werden nicht vor Ort
//   unterschrieben); die Quittung nennt stattdessen Rechner, Benutzer und die
//   Kennung jeder Buchung.
// - Rücknahmen bleiben sichtbar: die zurückgenommene Buchung mit Vermerk
//   „zurückgenommen“, die Gegenbuchung mit „Rücknahme von #n“.
// - Beträge in der Drucksprache: Deutsch wie betragText („1.234,50 €“),
//   Englisch „€1,234.50“; negative mit „−“.
// - Zeitpunkte der Buchungen so, wie sie gespeichert sind (ISO 8601), ohne
//   Umrechnung der Zeitzone.
// - Die Abrechnung ist immer druckbar (auch ohne Startgeld: Nullsummen mit
//   Hinweis), die Quittung nur für einen vorhandenen Starter mit Soll oder
//   Buchung.
#include "druck.h"
#include "intern.h"

#include "kern/checkin.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"

#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <map>

namespace tz {

using namespace druckintern;

namespace {

QString sg(const char *deutsch) { return txk("Startgeld", deutsch); }

// Betrag in der Sprache des Rahmens.
QString betrag(Cent c)
{
    if (!englisch())
        return q(betragText(c));
    const bool negativ = c < 0;
    const unsigned long long b = negativ ? 0ULL - static_cast<unsigned long long>(c) : static_cast<unsigned long long>(c);
    QString euro = QString::number(b / 100);
    for (int p = static_cast<int>(euro.size()) - 3; p > 0; p -= 3)
        euro.insert(p, u',');
    const unsigned long long cent = b % 100;
    return (negativ ? QStringLiteral("\u2212") : QString()) + QStringLiteral("\u20AC") + euro + u'.'
           + (cent < 10 ? QStringLiteral("0") : QString()) + QString::number(cent);
}

QString zahlart(Zahlart a)
{
    switch (a) {
    case Zahlart::Bar: return sg("bar");
    case Zahlart::Ueberweisung: return sg("Überweisung");
    case Zahlart::Sonstige: return sg("sonstige");
    }
    return {};
}

QString buchungszeit(const std::string &iso)
{
    const QDateTime z = QDateTime::fromString(q(iso), Qt::ISODate);
    return z.isValid() ? zeitpunkt(z, sprache()) : q(iso);
}

// Kurz für das Journal (Querformat, viele Spalten): „19.12. 09:40“ / „19 Dec, 09:40“.
QString kurzzeit(const std::string &iso)
{
    const QDateTime z = QDateTime::fromString(q(iso), Qt::ISODate);
    if (!z.isValid())
        return q(iso);
    return englisch() ? QLocale(QLocale::English).toString(z, QStringLiteral("d MMM, HH:mm"))
                      : z.toString(QStringLiteral("dd.MM. HH:mm"));
}

QString kassiertVon(const Zahlung &z)
{
    QString s = q(z.rechner);
    if (!z.benutzer.empty())
        s += (s.isEmpty() ? QString() : QStringLiteral(" ")) + QStringLiteral("(%1)").arg(q(z.benutzer));
    return s;
}

QString starterName(const Veranstaltung &v, int starterId)
{
    const Starter *s = findeStarter(v, starterId);
    if (!s)
        return sg("(Starter %1 gelöscht)").arg(starterId);
    return paar(*s);
}

QString vereinVon(const Veranstaltung &v, int starterId)
{
    const Starter *s = findeStarter(v, starterId);
    return s ? q(tz::vereinOderNation(s->verein)) : QString();
}

QString startnummernVon(const StartgeldStarter &s)
{
    QStringList nr;
    for (const StartgeldMeldung &m : s.meldungen)
        if (m.status != Meldestatus::Abgemeldet && !nr.contains(QString::number(m.startnummer)))
            nr << QString::number(m.startnummer);
    return nr.join(QStringLiteral(", "));
}

QString gebuehrText(const Turnier &t, const StartgeldMeldung &m)
{
    if (m.status == Meldestatus::Abgemeldet)
        return sg("abgemeldet");
    switch (m.art) {
    case Gebuehrart::Befreit: return sg("befreit");
    case Gebuehrart::Abweichend: return sg("abweichender Betrag");
    case Gebuehrart::Vorgabe: break;
    }
    if (m.status == Meldestatus::Nachgemeldet && t.nachmeldezuschlag > 0)
        return sg("Startgeld mit Nachmeldezuschlag");
    return sg("Startgeld");
}

// Laufende Nummer (#1, #2 …) jeder Buchung eines Starters in Buchungsreihenfolge.
std::map<std::string, int> belegnummern(const std::vector<const Zahlung *> &l)
{
    std::map<std::string, int> m;
    for (std::size_t i = 0; i < l.size(); ++i)
        m[l[i]->kennung] = static_cast<int>(i) + 1;
    return m;
}

QString buchungsvermerk(const Veranstaltung &v, const Zahlung &z, const std::map<std::string, int> *nummern)
{
    QStringList teile;
    if (!z.ruecknahmeVon.empty()) {
        const auto it = nummern ? nummern->find(z.ruecknahmeVon) : std::map<std::string, int>::const_iterator{};
        if (nummern && it != nummern->end())
            teile << sg("Rücknahme von #%1").arg(it->second);
        else if (const Zahlung *o = findeZahlung(v, z.ruecknahmeVon)) // Journal: Zeitpunkt der zurückgenommenen
            teile << sg("Rücknahme der Buchung vom %1").arg(kurzzeit(o->zeitpunkt));
        else
            teile << sg("Rücknahme");
    } else if (istZurueckgenommen(v, z.kennung)) {
        teile << sg("zurückgenommen");
    } else if (nochRuecknehmbar(v, z.kennung) < z.betrag) {
        teile << sg("teilweise erstattet");
    }
    if (!z.vermerk.empty())
        teile << q(z.vermerk);
    return teile.join(QStringLiteral("; "));
}

Abschnitt summenTabelle(const QString &ueberschrift, const QList<QPair<QString, Cent>> &zeilen, int hervorheben = -1)
{
    Abschnitt a;
    a.ueberschrift = ueberschrift;
    a.spalten = {{QString(), 3}, {sg("Betrag"), 1.4, true}};
    a.hoechstBreiteMm = 110;
    a.zusammenhalten = true;
    for (int i = 0; i < zeilen.size(); ++i) {
        Zeile z;
        z.zellen << zeilen[i].first << betrag(zeilen[i].second);
        z.hervorheben = i == hervorheben;
        a.zeilen << z;
    }
    return a;
}

} // namespace

// --- Quittung ------------------------------------------------------------------

Dokument startgeldquittung(const Veranstaltung &v, int starterId, DruckSprache spracheWahl)
{
    const Sprachrahmen sprachrahmen(spracheWahl);
    Dokument d = kopf(v, -1, Liste::StartgeldAbrechnung);
    d.liste = sg("Startgeldquittung");
    d.kennung = QStringLiteral("startgeld-quittung");
    d.querformat = false;
    const Starter *starter = findeStarter(v, starterId);
    if (!starter) {
        d.fehler = QStringLiteral("Starter %1 gibt es nicht.").arg(starterId);
        return d;
    }
    const StartgeldStarter s = startgeldDesStarters(v, starterId);
    const auto buchungen = zahlungenDesStarters(v, starterId);
    if (s.soll == 0 && buchungen.empty()) {
        d.fehler = QStringLiteral("Für dieses Paar gibt es weder Startgeld noch Buchungen.");
        return d;
    }
    // Eigene Zeilen über die ganze Breite (die Angaben im Kopf teilen halb und kürzen lange Namen).
    Abschnitt wer;
    wer.kopfzeilen << sg("Starter") + QStringLiteral(": ") + paar(*starter)
                   << sg("Verein") + QStringLiteral(": ") + q(tz::vereinOderNation(starter->verein))
                   << sg("Startnummer") + QStringLiteral(": ") + startnummernVon(s);
    d.abschnitte << wer;

    Abschnitt meldungen;
    meldungen.ueberschrift = sg("Meldungen");
    meldungen.spalten = {{sg("Turnier"), 4.6}, {sg("Nr."), 0.7, true}, {sg("Gebühr"), 3.0},
                         {sg("Soll"), 1.4, true}, {sg("bezahlt"), 1.4, true}, {sg("offen"), 1.4, true}};
    for (const StartgeldMeldung &m : s.meldungen) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(m.turnier)];
        meldungen.zeilen.append({{kurzTitel(t, m.turnier), QString::number(m.startnummer), gebuehrText(t, m),
                                  betrag(m.soll), betrag(m.bezahlt), m.offen ? betrag(m.offen) : QString()}});
    }
    meldungen.hinweise << sg("Ein Paar zahlt einmal für alle seine Meldungen; „bezahlt“ je Meldung ist der Anteil "
                             "der Zahlungen in der Reihenfolge der Turniere.");
    d.abschnitte << meldungen;

    Abschnitt buch;
    buch.ueberschrift = sg("Buchungen");
    const auto nummern = belegnummern(buchungen);
    if (buchungen.empty()) {
        buch.kopfzeilen << sg("Noch keine Zahlung gebucht.");
    } else {
        buch.spalten = {{QStringLiteral("#"), 0.5, true}, {sg("Datum"), 2.6}, {sg("Zahlart"), 2.0},
                        {sg("Betrag"), 1.6, true},       {sg("Vermerk"), 5.3}};
        for (const Zahlung *z : buchungen)
            buch.zeilen.append({{QString::number(nummern.at(z->kennung)), buchungszeit(z->zeitpunkt), zahlart(z->art),
                                 betrag(z->betrag), buchungsvermerk(v, *z, &nummern)}});
    }
    d.abschnitte << buch;

    if (!buchungen.empty()) {
        // Eigene Tabelle: die volle Kennung (UUID) und Rechner/Benutzer brauchen Breite.
        Abschnitt kennungen;
        kennungen.ueberschrift = sg("Kennung der Buchungen");
        kennungen.spalten = {{QStringLiteral("#"), 0.5, true}, {sg("Kennung"), 5.2}, {sg("Kassiert von"), 6.3}};
        for (const Zahlung *z : buchungen)
            kennungen.zeilen.append({{QString::number(nummern.at(z->kennung)), q(z->kennung), kassiertVon(*z)}});
        d.abschnitte << kennungen;
    }

    QList<QPair<QString, Cent>> summe{{sg("Soll gesamt"), s.soll}, {sg("bezahlt (Zahlungen abzüglich Rücknahmen)"), s.bezahlt},
                                      {sg("offen"), s.offen}};
    if (s.ueberzahlt > 0)
        summe << QPair<QString, Cent>{sg("überzahlt"), s.ueberzahlt};
    Abschnitt stand = summenTabelle(sg("Stand"), summe, 2);
    stand.hinweise << sg("Maschinell erstellter Beleg; gültig ohne Unterschrift.");
    d.abschnitte << stand;
    ergaenzeEqualityLegende(v, -1, spracheWahl, d);
    return d;
}

// --- Abrechnung ------------------------------------------------------------------

namespace druckintern {

namespace {

// Je Turnier Soll, Zahlungen und Offenes mit Summenzeile; `zugeteilt`: Zahlungen, die einem Turnier zugeordnet sind.
Abschnitt startgeldJeTurnier(const Veranstaltung &v, const Startgeldabrechnung &a, Cent &zugeteilt)
{
    Abschnitt turniere;
    turniere.ueberschrift = sg("Je Turnier");
    turniere.spalten = {{sg("Turnier"), 5},          {sg("Meldungen"), 1.4, true}, {sg("davon offen"), 1.4, true},
                        {sg("Soll"), 1.6, true},     {sg("bezahlt"), 1.6, true},   {sg("offen"), 1.6, true}};
    int meldungen = 0, offeneMeldungen = 0;
    for (const StartgeldTurnier &t : a.turniere) {
        turniere.zeilen.append({{kurzTitel(v.turniere[static_cast<std::size_t>(t.turnier)], t.turnier),
                                 QString::number(t.meldungen), QString::number(t.offeneMeldungen), betrag(t.soll),
                                 betrag(t.bezahlt), betrag(t.offen)}});
        zugeteilt += t.bezahlt;
        meldungen += t.meldungen;
        offeneMeldungen += t.offeneMeldungen;
    }
    Zeile summe;
    summe.zellen << sg("Summe") << QString::number(meldungen) << QString::number(offeneMeldungen) << betrag(a.gesamt.soll)
                 << betrag(zugeteilt) << betrag(a.gesamt.offen);
    summe.hervorheben = true;
    turniere.zeilen << summe;
    turniere.hinweise << sg("Meldungen ohne Abmeldungen. „bezahlt“ je Turnier: Zahlungen eines Paares füllen seine "
                            "Meldungen in der Reihenfolge der Turniere, jede bis zu ihrem Soll.");
    if (a.gesamt.soll == 0 && v.zahlungen.empty())
        turniere.hinweise << sg("Für diese Veranstaltung ist kein Startgeld festgelegt und nichts gebucht.");
    return turniere;
}

// Einnahmen nach Zahlart, je Tag oder je Kasse (R2-KW-4): was an dem Tag bzw. an dem Platz eingenommen wurde.
template <typename Name>
Abschnitt kassenTabelle(const QString &ueberschrift, const QString &kopfspalte, const std::map<std::string, StartgeldSumme> &gruppen, Name name)
{
    Abschnitt t;
    t.ueberschrift = ueberschrift;
    t.spalten = {{kopfspalte, 5},             {sg("bar"), 1.6, true},      {sg("Überweisung"), 1.8, true},
                 {sg("sonstige"), 1.6, true}, {sg("Summe"), 1.6, true}};
    for (const auto &[schluessel, x] : gruppen)
        t.zeilen.append({{name(schluessel), betrag(x.bar), betrag(x.ueberweisung), betrag(x.sonstige), betrag(x.bezahlt)}});
    return t;
}

Abschnitt startgeldJeVerein(const std::vector<StartgeldVerein> &vereine)
{
    Abschnitt t;
    t.ueberschrift = sg("Je Verein");
    t.spalten = {{sg("Verein"), 5},           {sg("Anzahl"), 1.2, true}, {sg("Soll"), 1.6, true},
                 {sg("bezahlt"), 1.6, true}, {sg("offen"), 1.6, true}};
    for (const StartgeldVerein &x : vereine)
        t.zeilen.append({{x.verein.empty() ? sg("ohne Verein") : q(x.verein), QString::number(x.starter), betrag(x.soll),
                          betrag(x.bezahlt), betrag(x.offen)}});
    return t;
}

// Starter mit offenem Betrag bzw. mit Überzahlung.
Abschnitt starterTabelle(const Veranstaltung &v, const Startgeldabrechnung &a, const QString &ueberschrift, bool ueberzahlt)
{
    Abschnitt t;
    t.ueberschrift = ueberschrift;
    t.spalten = {{sg("Nr."), 0.8, true}, {sg("Paar"), 6.0}, {sg("Verein"), 4.5}, {sg("Soll"), 1.2, true},
                 {sg("bezahlt"), 1.2, true}, {ueberzahlt ? sg("überzahlt") : sg("offen"), 1.2, true}};
    for (const StartgeldStarter &s : a.starter) {
        const Cent wert = ueberzahlt ? s.ueberzahlt : s.offen;
        if (wert <= 0)
            continue;
        t.zeilen.append({{startnummernVon(s), starterName(v, s.starterId), vereinVon(v, s.starterId),
                          betrag(s.soll), betrag(s.bezahlt), betrag(wert)}});
    }
    return t;
}

Abschnitt buchungsjournal(const Veranstaltung &v)
{
    std::vector<const Zahlung *> l;
    for (const Zahlung &z : v.zahlungen)
        l.push_back(&z);
    // Chronologisch nach dem gespeicherten Zeitpunkt (ISO 8601), sonst Buchungsreihenfolge.
    std::stable_sort(l.begin(), l.end(), [](const Zahlung *x, const Zahlung *y) {
        const QDateTime za = QDateTime::fromString(q(x->zeitpunkt), Qt::ISODate);
        const QDateTime zb = QDateTime::fromString(q(y->zeitpunkt), Qt::ISODate);
        if (za.isValid() && zb.isValid())
            return za < zb;
        return x->zeitpunkt < y->zeitpunkt;
    });
    Abschnitt j;
    j.ueberschrift = sg("Buchungsjournal");
    j.neueSeite = true;
    // Kassiert von und Vermerk haben Vorrang; sehr lange Paarnamen kürzt der Druck (wie in den Listen).
    j.spalten = {{sg("Datum"), 1.9},   {sg("Nr."), 0.8, true},    {sg("Paar"), 3.0},
                 {sg("Zahlart"), 1.6}, {sg("Betrag"), 1.2, true}, {sg("Kassiert von"), 5.0},
                 {sg("Vermerk"), 5.0}};
    for (const Zahlung *z : l) {
        const StartgeldStarter s = startgeldDesStarters(v, z->starterId);
        j.zeilen.append({{kurzzeit(z->zeitpunkt), startnummernVon(s), starterName(v, z->starterId),
                          zahlart(z->art), betrag(z->betrag), kassiertVon(*z), buchungsvermerk(v, *z, nullptr)}});
    }
    j.hinweise << sg("Alle Buchungen in zeitlicher Reihenfolge; Rücknahmen als Gegenbuchung mit negativem Betrag. "
                     "Die Kennung jeder Buchung steht auf der Quittung des Paares.");
    return j;
}

} // namespace

Dokument startgeldabrechnungInhalt(const Veranstaltung &v, bool mitJournal)
{
    Dokument d = kopf(v, -1, Liste::StartgeldAbrechnung);
    const Startgeldabrechnung a = berechneStartgeld(v);
    const StartgeldSumme &g = a.gesamt;
    Cent zugeteilt = 0;
    d.abschnitte << startgeldJeTurnier(v, a, zugeteilt);
    d.abschnitte << summenTabelle(sg("Gesamt"),
                                  {{sg("Soll"), g.soll},
                                   {sg("bezahlt, den Turnieren zugeordnet"), zugeteilt},
                                   {sg("Überzahlungen"), g.ueberzahlt},
                                   {sg("Kasse gesamt (alle Buchungen)"), g.bezahlt},
                                   {sg("offen"), g.offen}},
                                  3);
    d.abschnitte.last().hinweise << sg("Kasse gesamt = bezahlt (den Turnieren zugeordnet) + Überzahlungen.")
                                 << sg("%1 Paare mit offenem Betrag.").arg(g.starterMitOffen);

    d.abschnitte << summenTabelle(sg("Kasse nach Zahlart"),
                                    {{sg("bar"), g.bar},
                                     {sg("Überweisung"), g.ueberweisung},
                                     {sg("sonstige"), g.sonstige},
                                     {sg("Summe"), g.bar + g.ueberweisung + g.sonstige}},
                                  3);
    if (!v.zahlungen.empty()) {
        d.abschnitte << kassenTabelle(sg("Einnahmen je Tag"), sg("Datum"), a.jeTag, [](const std::string &tag) {
            const QDate x = QDate::fromString(q(tag), Qt::ISODate);
            return x.isValid() ? x.toString(QStringLiteral("dd.MM.yyyy")) : q(tag);
        });
        d.abschnitte << kassenTabelle(sg("Einnahmen je Kasse"), sg("Kassiert von"), a.jeKasse,
                                      [](const std::string &k) { return q(k); });
    }
    if (!a.vereine.empty())
        d.abschnitte << startgeldJeVerein(a.vereine);

    Abschnitt offen = starterTabelle(v, a, sg("Offene Beträge"), false);
    if (offen.zeilen.isEmpty()) {
        offen.spalten.clear();
        offen.kopfzeilen << sg("Keine offenen Beträge.");
    }
    d.abschnitte << offen;
    if (Abschnitt ueber = starterTabelle(v, a, sg("Überzahlungen"), true); !ueber.zeilen.isEmpty()) {
        ueber.hinweise << sg("Überzahlungen sind keinem Turnier zugeordnet.");
        d.abschnitte << ueber;
    }
    if (mitJournal && !v.zahlungen.empty())
        d.abschnitte << buchungsjournal(v);
    d.abschnitte.last().hinweise << sg("Abrechnung ohne Unterschrift; maßgeblich sind die gespeicherten Buchungen.");
    return d;
}

} // namespace druckintern

Dokument startgeldabrechnung(const Veranstaltung &v, bool mitJournal, DruckSprache spracheWahl)
{
    const Sprachrahmen sprachrahmen(spracheWahl);
    Dokument d = startgeldabrechnungInhalt(v, mitJournal);
    d.sprache = spracheWahl;
    ergaenzeEqualityLegende(v, -1, spracheWahl, d);
    return d;
}

} // namespace tz
