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
// Auf welchen Blättern eine Startnummer steht und mit welchem Vermerk.
class Nummernsammlung {
public:
    Nummernsammlung(const Veranstaltung &v, const Startnummernauftrag &a)
        : v_(v), a_(a), alleTurniere_(a.turnierIndex < 0), jeTag_(v.startnummernModus == StartnummernModus::JeTag),
          jeTurnier_(v.startnummernModus == StartnummernModus::JeTurnier)
    {
        if (!jeTurnier_)
            for (const Turnier &t : v.turniere)
                for (const Meldung &m : t.meldungen)
                    if (const Starter *s = findeStarter(v, m.starterId); s && m.status != Meldestatus::Abgemeldet)
                        arten_[{tag(t), m.startnummer}].insert(s->art);
    }
    void nimm(const Turnier &t);
    std::vector<Nummernblatt> blaetter() const
    {
        std::vector<Nummernblatt> l;
        for (const auto &[schluessel, b] : blaetter_)
            l.push_back(b);
        return l;
    }

private:
    std::string tag(const Turnier &t) const { return jeTag_ ? nummerntag(v_, t) : std::string(); }
    int index(const Turnier &t) const { return static_cast<int>(&t - v_.turniere.data()); }
    // Je Turnier vergeben und alle gewählt: ein Blatt je Meldung, nach Turnieren.
    std::string kreis(const Turnier &t) const
    {
        return jeTurnier_ ? QStringLiteral("%1").arg(&t - v_.turniere.data(), 5, 10, QLatin1Char('0')).toStdString() : tag(t);
    }
    bool gewaehlt(const Meldung &m) const;
    Nummernblatt blatt(const Turnier &t, const Meldung &m) const;

    const Veranstaltung &v_;
    const Startnummernauftrag &a_;
    const bool alleTurniere_, jeTag_, jeTurnier_;
    // Welche Starterarten tragen die Nummer (am Tag)?
    std::map<std::pair<std::string, int>, std::set<StarterArt>> arten_;
    std::map<std::tuple<std::string, int, int, int>, Nummernblatt> blaetter_;
};

bool Nummernsammlung::gewaehlt(const Meldung &m) const
{
    if (m.startnummer <= 0 || m.status == Meldestatus::Abgemeldet)
        return false;
    switch (a_.auswahl) {
    case Startnummernauftrag::Auswahl::NurAnwesende: return m.anwesenheit == Anwesenheit::Anwesend;
    case Startnummernauftrag::Auswahl::Bereich: return m.startnummer >= a_.von && m.startnummer <= a_.bis;
    case Startnummernauftrag::Auswahl::Einzeln: return m.startnummer == a_.nummer;
    default: return true;
    }
}

Nummernblatt Nummernsammlung::blatt(const Turnier &t, const Meldung &m) const
{
    QStringList vermerk;
    if (jeTag_)
        vermerk << datum(tag(t));
    if (jeTurnier_ && alleTurniere_)
        vermerk << kurzTitel(t, index(t));
    const Starter *s = findeStarter(v_, m.starterId);
    if (const auto x = arten_.find({tag(t), m.startnummer}); s && x != arten_.end() && x->second.size() > 1)
        vermerk << (s->art == StarterArt::Paar ? tx("Paar") : s->art == StarterArt::Einzel ? tx("Einzel") : tx("Team"));
    return Nummernblatt{m.startnummer, m.starterId, vermerk.join(QStringLiteral(" · "))};
}

void Nummernsammlung::nimm(const Turnier &t)
{
    for (const Meldung &m : t.meldungen) {
        if (!gewaehlt(m))
            continue;
        if (!alleTurniere_) {
            blaetter_.emplace(std::tuple(std::string(), 0, m.startnummer, 0), blatt(t, m));
            continue;
        }
        const Starter *s = findeStarter(v_, m.starterId);
        blaetter_.emplace(std::tuple(kreis(t), s ? static_cast<int>(s->art) : 0, m.startnummer, m.starterId), blatt(t, m));
    }
}

std::vector<Nummernblatt> nummernblaetter(const Veranstaltung &v, const Startnummernauftrag &a)
{
    Nummernsammlung n(v, a);
    if (a.turnierIndex >= 0) {
        if (a.turnierIndex < static_cast<int>(v.turniere.size()))
            n.nimm(v.turniere[static_cast<std::size_t>(a.turnierIndex)]);
        return n.blaetter();
    }
    for (const Turnier &t : v.turniere)
        if (a.tag.empty() || nummerntag(v, t) == a.tag)
            n.nimm(t);
    return n.blaetter();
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

namespace {

// Fußzeile der Startnummer: Text des Auftrags und der Vermerk des Blatts (Tag, Turnier, Starterart).
QString nummernfuss(const Startnummernauftrag &a, const Nummernblatt &b)
{
    return a.fuss.isEmpty() || b.vermerk.isEmpty() ? a.fuss + b.vermerk : a.fuss + QStringLiteral(" · ") + b.vermerk;
}

// Startnummern nach einer festen Vorlage.
class Vorlagendruck {
public:
    Vorlagendruck(const Veranstaltung &v, const Startnummernauftrag &a, const Nummernvorlage &vl)
        : a_(a), vl_(vl), werbebild_(findeLayoutBild(v.layoutBilder, v.startnummernWerbebild))
    {
    }
    QList<FreieSeite> einzelnInKartengroesse(const std::vector<Nummernblatt> &nummern) const;
    QList<FreieSeite> einzelnAufA4(const std::vector<Nummernblatt> &nummern) const;
    QList<FreieSeite> zweiJeA4(const std::vector<Nummernblatt> &nummern) const;

private:
    // Volle Blattbreite wird in der Mitte geschnitten, kleinere Karten am Rahmen.
    bool halbesBlatt() const { return vl_.breite > kA4Breite - 1; }
    void karte(FreieSeite &s, double x, double y, double hoehe, const Nummernblatt &b) const
    {
        vorlagenFelder(s, vl_, x, y, hoehe, b.nummer, a_.kopf, nummernfuss(a_, b), werbebild_);
    }

    const Startnummernauftrag &a_;
    const Nummernvorlage &vl_;
    const LayoutBild *werbebild_;
};

QList<FreieSeite> Vorlagendruck::einzelnInKartengroesse(const std::vector<Nummernblatt> &nummern) const
{
    QList<FreieSeite> seiten;
    for (const Nummernblatt &b : nummern) {
        FreieSeite s;
        karte(s, 0, 0, vl_.hoehe, b);
        seiten << s;
    }
    return seiten;
}

QList<FreieSeite> Vorlagendruck::einzelnAufA4(const std::vector<Nummernblatt> &nummern) const
{
    QList<FreieSeite> seiten;
    const double x = (kA4Breite - vl_.breite) / 2, y = halbesBlatt() ? 0 : (kA4Hoehe - vl_.hoehe) / 2;
    for (const Nummernblatt &b : nummern) {
        FreieSeite s;
        if (halbesBlatt()) {
            s.felder << linie(0, vl_.hoehe, kA4Breite); // Schnittkante
        } else {
            s.felder << schnittrahmen(x, y, vl_.breite, vl_.hoehe);
        }
        karte(s, x, y, vl_.hoehe, b);
        seiten << s;
    }
    return seiten;
}

QList<FreieSeite> Vorlagendruck::zweiJeA4(const std::vector<Nummernblatt> &nummern) const
{
    QList<FreieSeite> seiten;
    const double hoehe = halbesBlatt() ? kA4Hoehe / 2 : vl_.hoehe;
    const double x = (kA4Breite - vl_.breite) / 2;
    for (std::size_t i = 0; i < nummern.size(); i += 2) {
        FreieSeite s;
        for (std::size_t k = i; k < std::min(i + 2, nummern.size()); ++k) {
            const double y = static_cast<double>(k - i) * kA4Hoehe / 2 + (kA4Hoehe / 2 - hoehe) / 2;
            if (!halbesBlatt()) {
                s.felder << schnittrahmen(x, y, vl_.breite, hoehe);
            } else if (k > i) {
                s.felder << linie(0, kA4Hoehe / 2 + 0.5, kA4Breite); // Schnittkante
            }
            karte(s, x, y, hoehe, nummern[k]);
        }
        seiten << s;
    }
    return seiten;
}

void setzeNachVorlage(Dokument &d, const Veranstaltung &v, const Startnummernauftrag &a, const std::string &wahl,
                      const std::vector<Nummernblatt> &nummern)
{
    const Nummernvorlage vl = nummernvorlage(wahl);
    d.kennung = wahl == kNummerStandard ? QStringLiteral("startnummern-a5")
                : QStringLiteral("startnummern-") + QString::fromStdString(wahl).section(QLatin1Char(':'), 1);
    const Vorlagendruck druck(v, a, vl);
    if (!a.a5) { // eine Karte je Blatt, Blatt in Kartengröße
        d.seiteBreiteMm = vl.breite;
        d.seiteHoeheMm = vl.hoehe;
        d.querformat = true;
        d.freieSeiten = druck.einzelnInKartengroesse(nummern);
        return;
    }
    // Zwei Karten je A4 hoch; mit Werbung sind zwei übereinander höher als A4: eine je Blatt.
    d.querformat = false;
    d.freieSeiten = vl.werbung > 0 ? druck.einzelnAufA4(nummern) : druck.zweiJeA4(nummern);
}

// Halbes Blatt ab `oben`. Ein mitgedruckter Hintergrund gehört zur Hälfte, nicht aufs ganze Blatt.
void setzeHaelfte(FreieSeite &ziel, const FreieSeite &teil, double oben, double breite, double hoehe)
{
    if (!teil.bildDaten.isEmpty()) {
        FreiesFeld hg;
        hg.y = oben;
        hg.b = breite;
        hg.h = hoehe;
        hg.bild = teil.bildDaten;
        hg.bildFuellt = true;
        ziel.felder << hg;
    }
    for (FreiesFeld f : teil.felder) {
        f.y += oben;
        ziel.felder << f;
    }
}

void setzeNachLayout(Dokument &d, const Veranstaltung &v, const Startnummernauftrag &a, const Layout &l,
                     const std::vector<Nummernblatt> &nummern)
{
    double lb = 0, lh = 0;
    layoutSeitenmass(l, lb, lh);
    const auto blatt = [&](const Nummernblatt &b) {
        return layoutSeite(l, v.layoutBilder,
                           startnummernWerte(v, a.turnierIndex, b.nummer, a.kopf, nummernfuss(a, b), a.sprache, b.starterId), a.sprache);
    };
    // Halbes A4 (A5 quer) mit „zwei je Blatt“: oben und unten auf A4 hoch, Schnittkante dazwischen.
    if (!a.a5 || lb > kA4Breite + 0.01 || lh > kA4Hoehe / 2 + 0.01) {
        setzeBlatt(d, l);
        for (const Nummernblatt &b : nummern)
            d.freieSeiten << blatt(b);
        return;
    }
    d.querformat = false;
    for (std::size_t i = 0; i < nummern.size(); i += 2) {
        FreieSeite s;
        setzeHaelfte(s, blatt(nummern[i]), 0, lb, lh);
        if (i + 1 < nummern.size()) {
            s.felder << linie(0, kA4Hoehe / 2 + 0.5, kA4Breite);
            setzeHaelfte(s, blatt(nummern[i + 1]), kA4Hoehe / 2, lb, lh);
        }
        d.freieSeiten << s;
    }
}

// Ohne Vorlage und Layout: A4 quer oder zwei Hälften (A5 quer) auf A4 hoch.
void setzeSchlicht(Dokument &d, const Startnummernauftrag &a, const std::vector<Nummernblatt> &nummern)
{
    d.querformat = !a.a5;
    if (!a.a5) {
        for (const Nummernblatt &b : nummern) {
            FreieSeite s;
            startnummernFelder(s, 0, kA4Hoehe, kA4Breite, b.nummer, a.kopf, nummernfuss(a, b));
            d.freieSeiten << s;
        }
        return;
    }
    for (std::size_t i = 0; i < nummern.size(); i += 2) {
        FreieSeite s;
        startnummernFelder(s, 0, kA4Breite, kA4Hoehe / 2, nummern[i].nummer, a.kopf, nummernfuss(a, nummern[i]));
        if (i + 1 < nummern.size()) {
            s.felder << linie(0, kA4Hoehe / 2 + 0.5, kA4Breite); // Schnittkante
            startnummernFelder(s, kA4Hoehe / 2, kA4Breite, kA4Hoehe / 2, nummern[i + 1].nummer, a.kopf, nummernfuss(a, nummern[i + 1]));
        }
        d.freieSeiten << s;
    }
}

} // namespace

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
    d.kennung = a.a5 ? QStringLiteral("startnummern-a5") : QStringLiteral("startnummern-a4");
    const std::string wahl = startnummernWahl(v, a);
    if (istStartnummernVorlage(wahl))
        setzeNachVorlage(d, v, a, wahl, nummern);
    else if (const Layout *l = gewaehltesLayout(v, QString::fromStdString(wahl), {}, LayoutArt::Startnummer))
        setzeNachLayout(d, v, a, *l, nummern);
    else
        setzeSchlicht(d, a, nummern);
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

namespace {

// Ergebnis, aus dem die Urkunden entstehen.
struct Urkundenstand {
    Turnierendstand stand;
    bool errechnet = false; // errechnete Kombination: ohne Runden
    int endrunde = -1;

    bool endrundeGewertet() const
    {
        if (errechnet)
            return true; // steht fest, sonst gäbe es kein Ergebnis
        const auto &zeilen = stand.ergebnis.zeilen;
        const Turnier &t = *stand.getanzt;
        if (stand.kombiniert) // die Endrunde kann ganz dem anderen Turnier gehören
            return !zeilen.empty() && endrunde >= 0 && werteRunde(t, t.runden[static_cast<std::size_t>(endrunde)]).auswertbar;
        return std::any_of(zeilen.begin(), zeilen.end(),
                           [&](const auto &z) { return z.letzteRunde == endrunde && endrunde >= 0 && !z.platz.ohnePlatz(); });
    }
};

// Warum es (noch) keine Urkunden gibt; leer = es gibt welche.
QString urkundenhindernis(const Veranstaltung &v, const Urkundenstand &u)
{
    const Turnier &t = *u.stand.getanzt;
    if (!u.errechnet && istSichtung(t))
        return QSATZ("Eine Sichtung vergibt keine Plätze, Urkunden mit Platz gibt es nicht. Die Klassen stehen in der Ergebnisliste.");
    if (!u.endrundeGewertet())
        return QStringLiteral("Urkunden gibt es erst mit dem Ergebnis der Endrunde.");
    // Eine offene Stichrunde entscheidet Plätze mit: vorher keine Urkunde mit Platz.
    return u.errechnet ? QString() : q(stichrundeHaeltErgebnisAuf(t, regelnDesTurniers(v, t)));
}

bool urkundeGewaehlt(const Urkundenauftrag &a, const Urkundenstand &u, const Ergebniszeile &z)
{
    if (z.platz.ohnePlatz() || z.status == Ergebnisstatus::Disqualifiziert)
        return false;
    switch (a.auswahl) {
    case Urkundenauftrag::Auswahl::Alle: return true;
    case Urkundenauftrag::Auswahl::Endrunde: return z.letzteRunde == u.endrunde || gehoertZurSiegerehrung(u.stand, z); // errechnete Kombination: ohne Runden, alle
    case Urkundenauftrag::Auswahl::Plaetze: return z.platz.von >= a.von && z.platz.von <= a.bis;
    case Urkundenauftrag::Auswahl::Einzeln: return z.startnummer == a.startnummer;
    }
    return true;
}

// Was auf jeder Urkunde eines Turniers gleich ist.
struct Urkundentext {
    QString veranstaltung, turnier, ortDatum, leiter;
};

Urkundentext urkundentext(const Veranstaltung &v, const Turnier &t)
{
    const Funktionaer *tl = turnierleiterVon(v, t);
    QString ortDatum = q(v.turnierstaette.ort);
    const QString tag = datum(t.datum.empty() ? v.datumVon : t.datum);
    if (!tag.isEmpty())
        ortDatum += (ortDatum.isEmpty() ? QString() : tx(", den ")) + tag;
    return {q(v.titel), bezeichnung(turnierBezeichnung(t)), ortDatum,
            tx(q(leiterbezeichnung(t))) + (tl ? QStringLiteral(": ") + q(tl->name) : QString())};
}

QString platzzeile(const Platzbereich &platz)
{
    return englisch() ? tx("Platz %1").arg(platzAusgabe(platzText(platz))) : q(platzText(platz)) + QStringLiteral(" Platz");
}

// Zahl der Urkunden: 2 je Paar (Nutzerentscheidung 2026-12-20) ist zweimal dasselbe Blatt mit beiden
// Namen, eines für jede Person des Paares. Einzelstarter und Teams bekommen eines.
int urkundenJeStarter(const Urkundenauftrag &a, const Starter *st)
{
    return a.jePaar == 2 && st && st->art == StarterArt::Paar ? 2 : 1;
}

// Urkunde ohne eigenes Layout, auf weißem Papier oder auf einem Vordruck.
FreieSeite schlichteUrkunde(const Urkundeneinstellung &e, const Urkundentext &text, const QString &name, const QString &verein, const QString &platz)
{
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
    s.felder << feld(l, y, b, 10, text.veranstaltung, 16);
    y += 13;
    s.felder << feld(l, y, b, 10, text.turnier, 14);
    y += 24;
    s.felder << feld(l, y, b, 22, platz, 36, true);
    y += 32;
    s.felder << feld(l, y, b, 12, name, 20, true);
    y += 15;
    if (!verein.isEmpty())
        s.felder << feld(l, y, b, 9, verein, 14);
    y += 50;
    s.felder << feld(l, y, b / 2 - 5, 8, text.ortDatum, 11, false, 0x0001 | 0x0080); // links, unten
    s.felder << linie(l + b / 2 + 5, y + 8, b / 2 - 5);
    s.felder << feld(l + b / 2 + 5, y + 9, b / 2 - 5, 6, text.leiter, 9);
    return s;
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
    // Gemeinsam getanzte Turniere: jedes mit seinen Paaren und Plätzen (TSO F I 7.1.10).
    Urkundenstand u{a.kombination > 0 ? Turnierendstand{&t, false, kombi.ergebnis} : endstandDesTurniers(v, t), a.kombination > 0};
    const Turnier &getanzt = *u.stand.getanzt;
    u.endrunde = indexDerPlatzierungsrunde(getanzt);
    d.fehler = urkundenhindernis(v, u);
    if (!d.fehler.isEmpty())
        return d;
    const Urkundentext text = urkundentext(v, t);
    const Layout *layout = gewaehltesLayout(v, a.layout, v.urkundenLayout, LayoutArt::Urkunde);
    const QHash<QString, QString> grundwerte = urkundenGrundwerte(v, t);
    if (layout)
        setzeBlatt(d, *layout);
    for (const auto &z : u.stand.ergebnis.zeilen) {
        if (!urkundeGewaehlt(a, u, z))
            continue;
        const Starter *st = starterMitNummer(v, getanzt, z.startnummer);
        FreieSeite seite;
        if (layout) {
            QHash<QString, QString> w = grundwerte;
            urkundenPaarwerte(w, st, z.startnummer, &z.platz, 0);
            w[QStringLiteral("verein")] = vereinOderNation(t, st);
            seite = layoutSeite(*layout, v.layoutBilder, w, a.sprache);
        } else {
            const QString name = st ? q(anzeigename(*st)) : tx("Nr. %1").arg(z.startnummer); // ohne Kennzeichen
            seite = schlichteUrkunde(a.eigeneDarstellung ? a.darstellung : v.urkunden, text, name, vereinOderNation(t, st), platzzeile(z.platz));
        }
        d.freieSeiten << QList<FreieSeite>(urkundenJeStarter(a, st), seite);
    }
    if (d.freieSeiten.isEmpty())
        d.fehler = mitBezeichnung(QStringLiteral("Keine Paare für diese Auswahl."));
    return d;
}

} // namespace tz
