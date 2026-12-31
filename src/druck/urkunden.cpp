// Startnummern und Urkunden: frei gesetzte Blätter (Dokument::freieSeiten).
// Eigenes, ruhiges Layout; keine Vorlagen Dritter.

#include "druck.h"
#include "intern.h"
#include "kern/ajs.h"
#include "kern/verfahren.h"

#include "kern/auswertung.h"
#include "kern/errechnetekombination.h"
#include "kern/qsatz.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/regelfassung.h"
#include "kern/stichrunde.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz {

using namespace druckintern;

namespace {

constexpr double kA4Breite = 210, kA4Hoehe = 297;

FreiesFeld feld(double x, double y, double b, double h, const QString &text, double punkt, bool fett = false,
                int ausrichtung = 0x0084)
{
    FreiesFeld f;
    f.x = x;
    f.y = y;
    f.b = b;
    f.h = h;
    f.text = text;
    f.punkt = punkt;
    f.fett = fett;
    f.ausrichtung = ausrichtung;
    return f;
}

FreiesFeld linie(double x, double y, double b)
{
    FreiesFeld f;
    f.x = x;
    f.y = y - 1;
    f.b = b;
    f.h = 1;
    f.linie = true;
    return f;
}

// Felder eines Startnummernblatts im Bereich (0, oben) – (breite, oben + hoehe).
void startnummernFelder(FreieSeite &s, double oben, double breite, double hoehe, int nummer, const QString &kopfText,
                        const QString &fussText)
{
    const double rand = 8;
    const double band = hoehe * 0.08;
    if (!kopfText.isEmpty())
        s.felder << feld(rand, oben + rand, breite - 2 * rand, band, kopfText, 0);
    if (!fussText.isEmpty())
        s.felder << feld(rand, oben + hoehe - rand - band, breite - 2 * rand, band, fussText, 0);
    const double y0 = oben + rand + (kopfText.isEmpty() ? 0 : band);
    const double y1 = oben + hoehe - rand - (fussText.isEmpty() ? 0 : band);
    s.felder << feld(rand, y0, breite - 2 * rand, y1 - y0, QString::number(nummer), 0, true);
}

// Feste Startnummern-Vorlagen. WDSF: „WDSF Number Cards“ (Stand 2027-01-01,
// Anhang zu Rule D.4). Maßgeblich sind die Millimeter
// der Zeichnungen; die Punktgrößen im Text (320/380 pt) ergeben sie nicht.
//   large 21 × 15 cm: Ziffern 125–135 hoch, 55–60 breit, 1 und 7 40–60
//   small 17 × 13 cm: Ziffern 110–120 hoch, 45–50 breit, 1 und 7 35–50
//   Abstand mindestens 6, Strichstärke 10–20 (ergibt sich aus der Schrift)
// Mit Werbefläche kommen oben 30 bzw. 20 mm dazu (21 × 18, 17 × 15 cm).
// „large“ liegt auf A5 quer (Rule D.4.4: höchstens DIN A5), zwei je A4-Blatt.
struct Nummernvorlage {
    double breite, hoehe; // Karte
    double rand;          // links und rechts
    Ziffernmass ziffern;
    bool kopfUndFuss;     // auf WDSF-Karten steht nur die Nummer
    double werbung = 0;   // Höhe der Werbefläche oben, in `hoehe` enthalten
};

Nummernvorlage nummernvorlage(const std::string &kennung)
{
    const Ziffernmass klein{115, 47.5, 45, 50, 35, 8, 6}, gross{130, 57.5, 55, 60, 40, 9, 6};
    if (kennung == kNummerWdsfKinder)
        return {170, 130, 5, klein, false};
    if (kennung == kNummerWdsfKinderWerbung)
        return {170, 150, 5, klein, false, 20};
    if (kennung == kNummerWdsfWerbung)
        return {kA4Breite, 180, 8, gross, false, 30};
    return {kA4Breite, 148, 8, gross, kennung == kNummerStandard};
}

FreiesFeld schnittrahmen(double x, double y, double b, double h)
{
    FreiesFeld f;
    f.x = x;
    f.y = y;
    f.b = b;
    f.h = h;
    f.rahmen = true;
    f.strichMm = 0.1;
    return f;
}

// Eine Karte mit der linken oberen Ecke (x, y); hoehe weicht bei halbem A4 von der Karte ab.
void vorlagenFelder(FreieSeite &s, const Nummernvorlage &vl, double x, double y, double hoehe, int nummer,
                    const QString &kopfText, const QString &fussText, const LayoutBild *werbebild)
{
    if (vl.werbung > 0) { // Bild, sonst Text; leer für vorbedrucktes Papier
        const double oben = 5, unten = 1;
        FreiesFeld w = feld(x + vl.rand, y + oben, vl.breite - 2 * vl.rand, vl.werbung - oben - unten, kopfText, 0, true);
        if (werbebild) {
            w.text.clear();
            w.bild = QByteArray::fromBase64(QByteArray::fromStdString(werbebild->daten));
        }
        if (werbebild || !kopfText.isEmpty())
            s.felder << w;
        y += vl.werbung;
        hoehe -= vl.werbung;
    }
    const bool kopfZeile = vl.kopfUndFuss && !kopfText.isEmpty(), fussZeile = vl.kopfUndFuss && !fussText.isEmpty();
    const double b = vl.breite - 2 * vl.rand;
    const double zeileRand = 4.5, zeile = 5.5;
    if (kopfZeile)
        s.felder << feld(x + vl.rand, y + zeileRand, b, zeile, kopfText, 0);
    if (fussZeile)
        s.felder << feld(x + vl.rand, y + hoehe - zeileRand - zeile, b, zeile, fussText, 0);
    FreiesFeld f = feld(x + vl.rand, y, b, hoehe, QString::number(nummer), 0, true);
    f.ziffern = vl.ziffern;
    if (kopfZeile || fussZeile)
        f.ziffern.hoehe = 125; // Platz für die Zeilen
    s.felder << f;
}

// Startnummernwahl für den Auftrag: Auftrag, sonst Veranstaltung, sonst Standardvorlage.
std::string startnummernWahl(const Veranstaltung &v, const Startnummernauftrag &a)
{
    const std::string wahl = a.layout.isEmpty() ? v.startnummernLayout : a.layout.toStdString();
    return gueltigeStartnummernWahl(v.layouts, wahl) ? wahl : kNummerStandard;
}

// Das für den Auftrag geltende Layout oder nullptr (feste Ausgabe).
const Layout *gewaehltesLayout(const Veranstaltung &v, const QString &auftrag, const std::string &vorgabe, LayoutArt art)
{
    if (auftrag == kFesteAusgabe)
        return nullptr;
    const Layout *l = findeLayout(v.layouts, auftrag.isEmpty() ? vorgabe : auftrag.toStdString());
    return l && l->art == art ? l : nullptr;
}

QString personName(const Person &p) { return (q(p.vorname) + QLatin1Char(' ') + q(p.nachname)).trimmed(); }

// Starter zu einer Nummer: je Turnier über die Meldung, sonst die globale Nummer.
const Starter *starterZurNummer(const Veranstaltung &v, int turnierIndex, int nummer)
{
    if (turnierIndex >= 0 && turnierIndex < static_cast<int>(v.turniere.size()))
        return starterMitNummer(v, v.turniere[static_cast<std::size_t>(turnierIndex)], nummer);
    for (const Starter &s : v.starter)
        if (s.globaleNummer == nummer)
            return &s;
    return nullptr;
}

void starterWerte(QHash<QString, QString> &w, const Starter *st, int nummer)
{
    QString n1, n2;
    if (st) {
        if (st->art == StarterArt::Team && !st->teamname.empty())
            n1 = q(st->teamname);
        else
            n1 = personName(st->partner);
        if (st->art == StarterArt::Paar)
            n2 = personName(st->partnerin);
    }
    w[QStringLiteral("name1")] = n1;
    w[QStringLiteral("name2")] = n2;
    w[QStringLiteral("paar")] = st ? q(anzeigename(*st)) : tx("Nr. %1").arg(nummer); // Urkunde ohne Equality-Kennzeichen
    w[QStringLiteral("verein")] = st ? q(st->verein.name) : QString();
    w[QStringLiteral("startnummer")] = QString::number(nummer);
}

QString klasseText(const Turnier &t)
{
    QStringList teile;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *x : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!x->empty())
            teile << q(*x);
    return bezeichnung(teile.join(QLatin1Char(' ')));
}

// Turnierleiter des Turniers; hat ein gemeinsam getanztes keinen eigenen, der des führenden.
const Funktionaer *turnierleiterVon(const Veranstaltung &v, const Turnier &t)
{
    if (const Funktionaer *tl = findeFunktionaer(v, t.rollen.turnierleiterId))
        return tl;
    const Turnier *f = fuehrendesTurnier(v, t);
    return f ? findeFunktionaer(v, f->rollen.turnierleiterId) : nullptr;
}

// Gemeinsame Werte einer Urkunde (im Sprachrahmen des Aufrufers).
QHash<QString, QString> urkundenGrundwerte(const Veranstaltung &v, const Turnier &t)
{
    QHash<QString, QString> w;
    const Funktionaer *tl = turnierleiterVon(v, t);
    const QString tag = datum(t.datum.empty() ? v.datumVon : t.datum);
    QString ortDatum = q(v.turnierstaette.ort);
    if (!tag.isEmpty())
        ortDatum += (ortDatum.isEmpty() ? QString() : tx(", den ")) + tag;
    w[QStringLiteral("veranstaltung")] = q(v.titel);
    w[QStringLiteral("turnier")] = bezeichnung(turnierBezeichnung(t));
    w[QStringLiteral("klasse")] = klasseText(t);
    w[QStringLiteral("datum")] = tag;
    w[QStringLiteral("ort")] = q(v.turnierstaette.ort);
    w[QStringLiteral("ortdatum")] = ortDatum;
    w[QStringLiteral("turnierleiter")] = tl ? q(tl->name) : QString();
    w[QStringLiteral("turnierleiterzeile")] = tx(q(leiterbezeichnung(t))) + (tl ? QStringLiteral(": ") + q(tl->name) : QString());
    return w;
}

// Werte für ein Paar; person 0 = Paar, 1 = Partner, 2 = Partnerin.
void urkundenPaarwerte(QHash<QString, QString> &w, const Starter *st, int nummer, const Platzbereich *platz, int person)
{
    starterWerte(w, st, nummer);
    if (platz && !platz->ohnePlatz()) {
        w[QStringLiteral("platz")] = platzAusgabe(platzText(*platz));
        w[QStringLiteral("platzzeile")] = englisch() ? tx("Platz %1").arg(platzAusgabe(platzText(*platz)))
                                                     : q(platzText(*platz)) + QStringLiteral(" Platz");
    } else {
        w[QStringLiteral("platz")] = QString();
        w[QStringLiteral("platzzeile")] = QString();
    }
    const QString name1 = w.value(QStringLiteral("name1")), name2 = w.value(QStringLiteral("name2"));
    if (person == 1 && !name1.isEmpty())
        w[QStringLiteral("name")] = name1;
    else if (person == 2 && !name2.isEmpty())
        w[QStringLiteral("name")] = name2;
    else
        w[QStringLiteral("name")] = w.value(QStringLiteral("paar"));
}

// Blatt in der Blattgröße des Layouts an Dokument und Seiten übertragen.
void setzeBlatt(Dokument &d, const Layout &l)
{
    double b = 0, h = 0;
    layoutSeitenmass(l, b, h);
    d.seiteBreiteMm = b;
    d.seiteHoeheMm = h;
    d.querformat = b > h;
}

} // namespace

QHash<QString, QString> urkundenWerte(const Veranstaltung &v, int turnierIndex, int startnummer, int person,
                                      DruckSprache sprache)
{
    const Sprachrahmen rahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    if (turnierIndex < 0 || turnierIndex >= static_cast<int>(v.turniere.size()))
        return beispielWerte(LayoutArt::Urkunde, sprache);
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    QHash<QString, QString> w = urkundenGrundwerte(v, t);
    const Turnierendstand stand = endstandDesTurniers(v, t);
    const Gesamtergebnis &g = stand.ergebnis;
    const Platzbereich *platz = nullptr;
    for (const auto &z : g.zeilen)
        if (z.startnummer == startnummer)
            platz = &z.platz;
    const Starter *st = starterMitNummer(v, *stand.getanzt, startnummer);
    urkundenPaarwerte(w, st, startnummer, platz, person);
    w[QStringLiteral("verein")] = vereinOderNation(t, st);
    return w;
}

QHash<QString, QString> startnummernWerte(const Veranstaltung &v, int turnierIndex, int nummer, const QString &kopf,
                                          const QString &fuss, DruckSprache sprache, int starterId)
{
    const Sprachrahmen rahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    QHash<QString, QString> w;
    starterWerte(w, starterId > 0 ? findeStarter(v, starterId) : starterZurNummer(v, turnierIndex, nummer), nummer);
    w[QStringLiteral("kopf")] = kopf;
    w[QStringLiteral("fuss")] = fuss;
    w[QStringLiteral("veranstaltung")] = q(v.titel);
    w[QStringLiteral("ort")] = q(v.turnierstaette.ort);
    const Turnier *t = turnierIndex >= 0 && turnierIndex < static_cast<int>(v.turniere.size())
                           ? &v.turniere[static_cast<std::size_t>(turnierIndex)]
                           : nullptr;
    w[QStringLiteral("turnier")] = t ? bezeichnung(turnierBezeichnung(*t)) : QString();
    w[QStringLiteral("klasse")] = t ? klasseText(*t) : QString();
    w[QStringLiteral("datum")] = datum(t && !t->datum.empty() ? t->datum : v.datumVon);
    return w;
}

namespace {

// Ein Blatt je Nummer und Starter. Veranstaltungsweit können Paar und Solist dieselbe
// Nummer tragen (getrennte Nummernkreise): dann zwei Blätter, erst alle Paare, dann die
// Einzelstarter, dann die Teams, bei Nummern je Turniertag nach Tagen.
struct Nummernblatt {
    int nummer = 0;
    int starterId = 0;
    QString vermerk; // Tag und Starterart, wo die Nummer allein nicht eindeutig ist
};
std::vector<Nummernblatt> nummernblaetter(const Veranstaltung &v, const Startnummernauftrag &a)
{
    std::map<std::tuple<std::string, int, int, int>, Nummernblatt> n;
    const bool alleTurniere = a.turnierIndex < 0;
    const bool jeTag = v.startnummernModus == StartnummernModus::JeTag;
    const bool jeTurnier = v.startnummernModus == StartnummernModus::JeTurnier;
    // Je Turnier vergeben und alle gewählt: ein Blatt je Meldung, nach Turnieren.
    const auto kreis = [&](const Turnier &t) {
        return jeTurnier ? QStringLiteral("%1").arg(&t - v.turniere.data(), 5, 10, QLatin1Char('0')).toStdString()
                         : jeTag ? nummerntag(v, t) : std::string();
    };
    // Welche Starterarten tragen die Nummer (am Tag)?
    std::map<std::pair<std::string, int>, std::set<StarterArt>> arten;
    if (v.startnummernModus != StartnummernModus::JeTurnier)
        for (const Turnier &t : v.turniere)
            for (const Meldung &m : t.meldungen)
                if (const Starter *s = findeStarter(v, m.starterId); s && m.status != Meldestatus::Abgemeldet)
                    arten[{jeTag ? nummerntag(v, t) : std::string(), m.startnummer}].insert(s->art);
    const auto blatt = [&](const Turnier &t, const Meldung &m) {
        QStringList vermerk;
        const std::string tag = jeTag ? nummerntag(v, t) : std::string();
        if (jeTag)
            vermerk << datum(tag);
        if (jeTurnier && alleTurniere)
            vermerk << kurzTitel(t, static_cast<int>(&t - v.turniere.data()));
        const Starter *s = findeStarter(v, m.starterId);
        if (const auto x = arten.find({tag, m.startnummer}); s && x != arten.end() && x->second.size() > 1)
            vermerk << (s->art == StarterArt::Paar ? tx("Paar") : s->art == StarterArt::Einzel ? tx("Einzel") : tx("Team"));
        return Nummernblatt{m.startnummer, m.starterId, vermerk.join(QStringLiteral(" · "))};
    };
    auto nimm = [&](const Turnier &t) {
        for (const Meldung &m : t.meldungen) {
            if (m.startnummer <= 0 || m.status == Meldestatus::Abgemeldet)
                continue;
            if (a.auswahl == Startnummernauftrag::Auswahl::NurAnwesende && m.anwesenheit != Anwesenheit::Anwesend)
                continue;
            if (a.auswahl == Startnummernauftrag::Auswahl::Bereich && (m.startnummer < a.von || m.startnummer > a.bis))
                continue;
            if (a.auswahl == Startnummernauftrag::Auswahl::Einzeln && m.startnummer != a.nummer)
                continue;
            if (!alleTurniere) {
                n.emplace(std::tuple(std::string(), 0, m.startnummer, 0), blatt(t, m));
                continue;
            }
            const Starter *s = findeStarter(v, m.starterId);
            n.emplace(std::tuple(kreis(t), s ? static_cast<int>(s->art) : 0, m.startnummer,
                                 m.starterId),
                      blatt(t, m));
        }
    };
    if (alleTurniere)
        for (const Turnier &t : v.turniere) {
            if (a.tag.empty() || nummerntag(v, t) == a.tag)
                nimm(t);
        }
    else if (a.turnierIndex < static_cast<int>(v.turniere.size()))
        nimm(v.turniere[static_cast<std::size_t>(a.turnierIndex)]);
    std::vector<Nummernblatt> l;
    for (const auto &[schluessel, b] : n)
        l.push_back(b);
    return l;
}

} // namespace

std::vector<int> startnummernFuer(const Veranstaltung &v, const Startnummernauftrag &a)
{
    std::vector<int> l;
    for (const Nummernblatt &b : nummernblaetter(v, a))
        l.push_back(b.nummer);
    return l;
}

std::vector<int> nummernAusserhalbWdsf(const Veranstaltung &v, const Startnummernauftrag &a)
{
    std::vector<int> aus;
    const std::string wahl = startnummernWahl(v, a);
    if (istWdsfVorlage(wahl))
        for (int nr : startnummernFuer(v, a))
            // Einstellige Nummern gelten nur, wenn sie aus einem von der WDSF übernommenen Turnier kommen.
            if (nr > 999
                || (nr < 10 && std::none_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) {
                        return !t.wdsfNummer.empty()
                               && (a.turnierIndex < 0 || &t == &v.turniere[static_cast<std::size_t>(a.turnierIndex)])
                               && std::any_of(t.meldungen.begin(), t.meldungen.end(),
                                              [nr](const Meldung &m) { return m.startnummer == nr; });
                    })))
                aus.push_back(nr);
    return aus;
}

Dokument startnummern(const Veranstaltung &v, const Startnummernauftrag &a)
{
    const Sprachrahmen sprachrahmen(a.sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, a.turnierIndex);
    Dokument d = kopf(v, a.turnierIndex < 0 ? 0 : a.turnierIndex, Liste::Startnummern);
    if (a.turnierIndex < 0) {
        d.fehler.clear();
        d.turnier.clear();
    }
    if (!d.fehler.isEmpty())
        return d;
    std::vector<Nummernblatt> nummern;
    for (const Nummernblatt &b : nummernblaetter(v, a))
        for (int k = 0; k < std::max(1, a.kopien); ++k)
            nummern.push_back(b);
    if (nummern.empty()) {
        d.fehler = QStringLiteral("Keine Startnummern für diese Auswahl.");
        return d;
    }
    const auto fuss = [&](const Nummernblatt &b) {
        return a.fuss.isEmpty() || b.vermerk.isEmpty() ? a.fuss + b.vermerk : a.fuss + QStringLiteral(" · ") + b.vermerk;
    };
    d.kennung = a.a5 ? QStringLiteral("startnummern-a5") : QStringLiteral("startnummern-a4");
    const std::string wahl = startnummernWahl(v, a);
    if (istStartnummernVorlage(wahl)) {
        const Nummernvorlage vl = nummernvorlage(wahl);
        d.kennung = wahl == kNummerStandard ? QStringLiteral("startnummern-a5")
                    : QStringLiteral("startnummern-") + QString::fromStdString(wahl).section(QLatin1Char(':'), 1);
        const LayoutBild *werbebild = findeLayoutBild(v.layoutBilder, v.startnummernWerbebild);
        if (!a.a5) { // eine Karte je Blatt, Blatt in Kartengröße
            d.seiteBreiteMm = vl.breite;
            d.seiteHoeheMm = vl.hoehe;
            d.querformat = true;
            for (const Nummernblatt &b : nummern) {
                FreieSeite s;
                vorlagenFelder(s, vl, 0, 0, vl.hoehe, b.nummer, a.kopf, fuss(b), werbebild);
                d.freieSeiten << s;
            }
            return d;
        }
        // Zwei Karten je A4 hoch: volle Blattbreite wird in der Mitte geschnitten, kleinere am Rahmen.
        d.querformat = false;
        const bool halbesBlatt = vl.breite > kA4Breite - 1;
        if (vl.werbung > 0) { // zwei übereinander sind höher als A4: eine je Blatt
            for (const Nummernblatt &b : nummern) {
                FreieSeite s;
                const double y = halbesBlatt ? 0 : (kA4Hoehe - vl.hoehe) / 2;
                if (halbesBlatt) {
                    s.felder << linie(0, vl.hoehe, kA4Breite); // Schnittkante
                } else {
                    s.felder << schnittrahmen((kA4Breite - vl.breite) / 2, y, vl.breite, vl.hoehe);
                }
                vorlagenFelder(s, vl, (kA4Breite - vl.breite) / 2, y, vl.hoehe, b.nummer, a.kopf, fuss(b), werbebild);
                d.freieSeiten << s;
            }
            return d;
        }
        const double hoehe = halbesBlatt ? kA4Hoehe / 2 : vl.hoehe;
        const double x = (kA4Breite - vl.breite) / 2;
        for (std::size_t i = 0; i < nummern.size(); i += 2) {
            FreieSeite s;
            for (std::size_t k = i; k < std::min(i + 2, nummern.size()); ++k) {
                const double y = static_cast<double>(k - i) * kA4Hoehe / 2 + (kA4Hoehe / 2 - hoehe) / 2;
                if (!halbesBlatt) {
                    s.felder << schnittrahmen(x, y, vl.breite, hoehe);
                } else if (k > i) {
                    s.felder << linie(0, kA4Hoehe / 2 + 0.5, kA4Breite); // Schnittkante
                }
                vorlagenFelder(s, vl, x, y, hoehe, nummern[k].nummer, a.kopf, fuss(nummern[k]), werbebild);
            }
            d.freieSeiten << s;
        }
        return d;
    }
    if (const Layout *l = gewaehltesLayout(v, QString::fromStdString(wahl), {}, LayoutArt::Startnummer)) {
        double lb = 0, lh = 0;
        layoutSeitenmass(*l, lb, lh);
        auto blatt = [&](const Nummernblatt &b) {
            return layoutSeite(*l, v.layoutBilder,
                               startnummernWerte(v, a.turnierIndex, b.nummer, a.kopf, fuss(b), a.sprache, b.starterId), a.sprache);
        };
        // Halbes A4 (A5 quer) mit „zwei je Blatt“: oben und unten auf A4 hoch, Schnittkante dazwischen.
        if (a.a5 && lb <= kA4Breite + 0.01 && lh <= kA4Hoehe / 2 + 0.01) {
            d.querformat = false;
            // Ein mitgedruckter Hintergrund gehört zur Hälfte, nicht aufs ganze Blatt.
            auto haelfte = [&](FreieSeite &ziel, FreieSeite teil, double oben) {
                if (!teil.bildDaten.isEmpty()) {
                    FreiesFeld hg;
                    hg.y = oben;
                    hg.b = lb;
                    hg.h = lh;
                    hg.bild = teil.bildDaten;
                    hg.bildFuellt = true;
                    ziel.felder << hg;
                }
                for (FreiesFeld f : teil.felder) {
                    f.y += oben;
                    ziel.felder << f;
                }
            };
            for (std::size_t i = 0; i < nummern.size(); i += 2) {
                FreieSeite s;
                haelfte(s, blatt(nummern[i]), 0);
                if (i + 1 < nummern.size()) {
                    s.felder << linie(0, kA4Hoehe / 2 + 0.5, kA4Breite);
                    haelfte(s, blatt(nummern[i + 1]), kA4Hoehe / 2);
                }
                d.freieSeiten << s;
            }
        } else {
            setzeBlatt(d, *l);
            for (const Nummernblatt &b : nummern)
                d.freieSeiten << blatt(b);
        }
        return d;
    }
    d.querformat = !a.a5; // A5 quer: zwei Hälften auf A4 hoch
    if (a.a5) {
        for (std::size_t i = 0; i < nummern.size(); i += 2) {
            FreieSeite s;
            startnummernFelder(s, 0, kA4Breite, kA4Hoehe / 2, nummern[i].nummer, a.kopf, fuss(nummern[i]));
            if (i + 1 < nummern.size()) {
                s.felder << linie(0, kA4Hoehe / 2 + 0.5, kA4Breite); // Schnittkante
                startnummernFelder(s, kA4Hoehe / 2, kA4Breite, kA4Hoehe / 2, nummern[i + 1].nummer, a.kopf, fuss(nummern[i + 1]));
            }
            d.freieSeiten << s;
        }
    } else {
        for (const Nummernblatt &b : nummern) {
            FreieSeite s;
            startnummernFelder(s, 0, kA4Hoehe, kA4Breite, b.nummer, a.kopf, fuss(b));
            d.freieSeiten << s;
        }
    }
    return d;
}

namespace {

// Die errechnete Kombination wie ein Turnier: Titel, Meldungen und Ergebnis, dazu
// Datum und Turnierleiter vom späteren der beiden Turniere (dort steht das Ergebnis fest).
struct Kombinationsturnier {
    int index = -1; // das spätere Turnier
    Turnier turnier;
    Gesamtergebnis ergebnis;
    QString fehler;
};
Kombinationsturnier kombinationsturnier(const Veranstaltung &v, int id)
{
    Kombinationsturnier r;
    const ErrechneteKombination *k = findeErrechneteKombination(v, id);
    if (!k) {
        r.fehler = QSATZ("Diese Kombination gibt es nicht mehr.");
        return r;
    }
    const Kombinationsergebnis e = errechneteKombination(v, *k);
    if (!e.hindernis.empty()) {
        r.fehler = q(e.hindernis);
        return r;
    }
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        const Turnier &t = v.turniere[i];
        if (t.id != k->standardId && t.id != k->lateinId)
            continue;
        if (r.index < 0 || std::tie(v.turniere[static_cast<std::size_t>(r.index)].datum, v.turniere[static_cast<std::size_t>(r.index)].uhrzeit)
                               < std::tie(t.datum, t.uhrzeit))
            r.index = static_cast<int>(i);
    }
    const Turnier &spaeter = v.turniere[static_cast<std::size_t>(r.index)];
    Turnier &t = r.turnier;
    t.titel = kombinationstitel(v, *k);
    t.wettbewerbsart = spaeter.wettbewerbsart;
    t.turnierform = spaeter.turnierform;
    t.startgruppe = spaeter.startgruppe;
    t.startklasse = spaeter.startklasse;
    t.turnierart = "Kombination";
    t.datum = spaeter.datum;
    t.rollen = spaeter.rollen;
    for (const Kombinationszeile &z : e.zeilen) {
        Meldung m;
        m.starterId = z.starterId;
        m.startnummer = z.nummerStandard;
        t.meldungen.push_back(m);
        Ergebniszeile x;
        x.startnummer = z.nummerStandard;
        x.platz = z.p.platz;
        r.ergebnis.zeilen.push_back(x);
    }
    return r;
}

} // namespace

Dokument urkunden(const Veranstaltung &v, const Urkundenauftrag &auftrag)
{
    Urkundenauftrag a = auftrag;
    const Sprachrahmen sprachrahmen(a.sprache);
    Kombinationsturnier kombi;
    if (a.kombination > 0) {
        kombi = kombinationsturnier(v, a.kombination);
        if (!kombi.fehler.isEmpty()) {
            Dokument d;
            d.kennung = eintrag(Liste::Urkunden).kennung;
            d.fehler = kombi.fehler;
            return d;
        }
        a.turnierIndex = kombi.index;
    }
    const Bezeichnungsrahmen bezeichnungsrahmen(v, a.turnierIndex);
    Dokument d = kopf(v, a.turnierIndex, Liste::Urkunden);
    if (!d.fehler.isEmpty())
        return d;
    if (a.kombination > 0)
        d.turnier = bezeichnung(q(kombi.turnier.titel));
    const Turnier &t = a.kombination > 0 ? kombi.turnier : v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Urkundeneinstellung &e = a.eigeneDarstellung ? a.darstellung : v.urkunden;
    // Gemeinsam getanzte Turniere: jedes mit seinen Paaren und Plätzen (TSO F I 7.1.10).
    const Turnierendstand stand = a.kombination > 0 ? Turnierendstand{&t, false, kombi.ergebnis} : endstandDesTurniers(v, t);
    const Gesamtergebnis &g = stand.ergebnis;
    const Turnier &getanzt = *stand.getanzt;
    const int endrunde = indexDerPlatzierungsrunde(getanzt);
    bool endrundeGewertet = a.kombination > 0; // steht fest, sonst gäbe es kein Ergebnis
    for (const auto &z : g.zeilen)
        endrundeGewertet = endrundeGewertet || (z.letzteRunde == endrunde && endrunde >= 0 && !z.platz.ohnePlatz());
    if (stand.kombiniert) // die Endrunde kann ganz dem anderen Turnier gehören
        endrundeGewertet = !g.zeilen.empty() && endrunde >= 0 && werteRunde(getanzt, getanzt.runden[static_cast<std::size_t>(endrunde)]).auswertbar;
    if (a.kombination <= 0 && istSichtung(getanzt)) {
        d.fehler = QSATZ("Eine Sichtung vergibt keine Plätze, Urkunden mit Platz gibt es nicht. Die Klassen stehen in der Ergebnisliste.");
        return d;
    }
    if (!endrundeGewertet) {
        d.fehler = QStringLiteral("Urkunden gibt es erst mit dem Ergebnis der Endrunde.");
        return d;
    }
    // Eine angesetzte, noch offene Stichrunde entscheidet Plätze mit: vorher keine Urkunde mit Platz.
    if (a.kombination <= 0)
        for (const Stichrunde &s : getanzt.stichrunden)
            if (aendertPlaetze(s) && !werteStichrundeImTurnier(getanzt, s, regelnDesTurniers(v, getanzt)).auswertbar) {
                d.fehler = s.zweck == Stichrundenzweck::Qualifikation
                               ? QSATZ("Die Platzierungsrunde zur Qualifikation ist noch nicht ausgewertet; das Endergebnis steht noch nicht fest.")
                               : QSATZ("Die Stichrunde um Platz %1 ist noch nicht ausgewertet; das Endergebnis steht "
                                       "noch nicht fest.").arg(std::max(1, s.platzVon));
                return d;
            }
    if (a.kombination <= 0 && stichrundeUmPlatzEins(getanzt, regelnDesTurniers(v, getanzt)).siegerDisqualifiziert) {
        d.fehler = QSATZ("Der Sieger ist disqualifiziert. Zuerst tanzen die beiden Nächsten um Platz 1; bis dahin steht das Endergebnis nicht fest.");
        return d;
    }
    const Funktionaer *tl = turnierleiterVon(v, t);
    QString ortDatum = q(v.turnierstaette.ort);
    const QString tag = datum(t.datum.empty() ? v.datumVon : t.datum);
    if (!tag.isEmpty())
        ortDatum += (ortDatum.isEmpty() ? QString() : tx(", den ")) + tag;
    const Layout *layout = gewaehltesLayout(v, a.layout, v.urkundenLayout, LayoutArt::Urkunde);
    const QHash<QString, QString> grundwerte = urkundenGrundwerte(v, t);
    if (layout)
        setzeBlatt(d, *layout);
    for (const auto &z : g.zeilen) {
        if (z.platz.ohnePlatz() || z.status == Ergebnisstatus::Disqualifiziert)
            continue;
        switch (a.auswahl) {
        case Urkundenauftrag::Auswahl::Alle: break;
        case Urkundenauftrag::Auswahl::Endrunde:
            if (z.letzteRunde != endrunde && !gehoertZurSiegerehrung(stand, z)) // errechnete Kombination: ohne Runden, alle
                continue;
            break;
        case Urkundenauftrag::Auswahl::Plaetze:
            if (z.platz.von < a.von || z.platz.von > a.bis)
                continue;
            break;
        case Urkundenauftrag::Auswahl::Einzeln:
            if (z.startnummer != a.startnummer)
                continue;
            break;
        }
        const Starter *st = starterMitNummer(v, getanzt, z.startnummer);
        // 2 je Paar (Nutzerentscheidung 2026-12-20): zweimal dasselbe Blatt mit beiden Namen,
        // eines für jede Person des Paares. Einzelstarter und Teams bekommen eines.
        const int stueck = a.jePaar == 2 && st && st->art == StarterArt::Paar ? 2 : 1;
        if (layout) {
            QHash<QString, QString> w = grundwerte;
            urkundenPaarwerte(w, st, z.startnummer, &z.platz, 0);
            w[QStringLiteral("verein")] = vereinOderNation(t, st);
            const FreieSeite seite = layoutSeite(*layout, v.layoutBilder, w, a.sprache);
            for (int i = 0; i < stueck; ++i)
                d.freieSeiten << seite;
            continue;
        }
        {
            const QString name = st ? q(anzeigename(*st)) : tx("Nr. %1").arg(z.startnummer); // ohne Kennzeichen
            const QString verein = vereinOderNation(t, st);
            const QString platzZeile = englisch() ? tx("Platz %1").arg(platzAusgabe(platzText(z.platz)))
                                                  : q(platzText(z.platz)) + QStringLiteral(" Platz");
            FreieSeite s;
            const double l = e.aufVordruck ? e.linksMm : 25, r = e.aufVordruck ? e.rechtsMm : 25;
            const double b = kA4Breite - l - r;
            double y = e.aufVordruck ? e.obenMm : 40;
            if (!e.aufVordruck) {
                FreiesFeld rahmen;
                rahmen.x = 12;
                rahmen.y = 12;
                rahmen.b = kA4Breite - 24;
                rahmen.h = kA4Hoehe - 24;
                rahmen.rahmen = true;
                s.felder << rahmen;
                s.bildPfad = q(e.bildPfad);
                s.felder << feld(l, y, b, 22, tx("Urkunde"), 40, true);
                y += 34;
            }
            s.felder << feld(l, y, b, 10, q(v.titel), 16);
            y += 13;
            s.felder << feld(l, y, b, 10, bezeichnung(turnierBezeichnung(t)), 14);
            y += 24;
            s.felder << feld(l, y, b, 22, platzZeile, 36, true);
            y += 32;
            s.felder << feld(l, y, b, 12, name, 20, true);
            y += 15;
            if (!verein.isEmpty())
                s.felder << feld(l, y, b, 9, verein, 14);
            y += 50;
            s.felder << feld(l, y, b / 2 - 5, 8, ortDatum, 11, false, 0x0001 | 0x0080); // links, unten
            s.felder << linie(l + b / 2 + 5, y + 8, b / 2 - 5);
            s.felder << feld(l + b / 2 + 5, y + 9, b / 2 - 5, 6,
                             tx(q(leiterbezeichnung(t))) + (tl ? QStringLiteral(": ") + q(tl->name) : QString()), 9);
            for (int i = 0; i < stueck; ++i)
                d.freieSeiten << s;
        }
    }
    if (d.freieSeiten.isEmpty())
        d.fehler = mitBezeichnung(QStringLiteral("Keine Paare für diese Auswahl."));
    return d;
}

} // namespace tz
