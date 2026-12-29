// Check-in-Liste mit Codes: je Turniertag die Paare (Name, Verein,
// Startnummern) und die eingesetzten Wertungsrichter, jeweils mit einem
// Code 128 zum Einscannen ins Suchfeld des Check-ins. Freie Seiten (A4 hoch),
// weil eine Listentabelle keine Strichcodes kennt.
#include "druck.h"
#include "intern.h"

#include "kern/qsatz.h"
#include "kern/checkin.h"
#include "kern/stammdaten.h"
#include "kern/strichcode.h"

#include <algorithm>

namespace tz {

using namespace druckintern;

namespace {

constexpr double kLinks = 15;      // mm
constexpr double kRechts = 195;
constexpr double kOben = 32;       // erste Zeile
constexpr double kUnten = 282;
constexpr double kZeile = 19;      // Zeilenhöhe
constexpr double kModulMm = 0.38;  // Modulbreite (≥ 0,3 mm für übliche Handscanner)
constexpr double kCodeHoechstens = 70;
constexpr int kLinksBuendig = 0x0081; // Qt::AlignLeft | Qt::AlignVCenter

struct Eintrag {
    QString name, verein, nummern, code;
    bool ueberschrift = false;     // Zwischenzeile „Wertungsrichter“
};

FreiesFeld text(double x, double y, double b, double h, const QString &t, double punkt, bool fett = false,
                int ausrichtung = kLinksBuendig)
{
    FreiesFeld f;
    f.x = x;
    f.y = y;
    f.b = b;
    f.h = h;
    f.text = t;
    f.punkt = punkt;
    f.fett = fett;
    f.ausrichtung = ausrichtung;
    return f;
}

void seitenkopf(FreieSeite &s, const Veranstaltung &v, const QString &tag, int seite)
{
    s.felder << text(kLinks, 10, kRechts - kLinks, 8,
                     tx("Check-in-Liste mit Codes – %1%2")
                         .arg(datum(tag.toStdString()), seite > 1 ? tx(" (Seite %1)").arg(seite) : QString()),
                     14, true);
    s.felder << text(kLinks, 18, kRechts - kLinks, 6, q(v.titel), 10);
    s.felder << text(kLinks, 24, kRechts - kLinks, 5,
                     tx("Code mit dem Handscanner ins Suchfeld des Check-ins scannen; der Dialog öffnet sich sofort."),
                     8);
}

void zeile(FreieSeite &s, const Eintrag &e, double y)
{
    if (e.ueberschrift) {
        s.felder << text(kLinks, y + 6, kRechts - kLinks, 7, e.name, 12, true);
        return;
    }
    // Rechts bleiben bis zu 70 mm für den Code.
    s.felder << text(kLinks, y + 1, 105, 6, e.name, 11, true);
    s.felder << text(kLinks, y + 7, 105, 5, e.verein, 9);
    s.felder << text(kLinks, y + 12.2, 105, 5.5, e.nummern, 11);
    const std::vector<bool> module = code128Module(code128BWerte(e.code.toStdString()));
    if (!module.empty()) {
        const double breite = std::min(kCodeHoechstens, static_cast<double>(module.size()) * kModulMm);
        FreiesFeld c;
        c.x = kRechts - breite;
        c.y = y + 1.5;
        c.b = breite;
        c.h = 11;
        c.striche = module;
        s.felder << c;
        s.felder << text(kRechts - breite, y + 12.8, breite, 4, e.code, 8, false, 0x0084);
    }
    FreiesFeld linie;
    linie.x = kLinks;
    linie.y = y;
    linie.b = kRechts - kLinks;
    linie.h = kZeile - 0.5;
    linie.linie = true;
    s.felder << linie;
}

QList<Eintrag> eintraegeDesTages(const Veranstaltung &v, const std::string &tag)
{
    QList<Eintrag> l;
    const Checkinbereich b{tag, -1};
    std::vector<std::pair<int, const Starter *>> paare;
    for (const Starter &s : v.starter) {
        const auto zeilen = meldungenZumCheckin(v, b, s.id);
        if (zeilen.empty())
            continue;
        int kleinste = zeilen.front().startnummer;
        for (const Checkinzeile &z : zeilen)
            kleinste = std::min(kleinste, z.startnummer);
        paare.emplace_back(kleinste, &s);
    }
    std::stable_sort(paare.begin(), paare.end(), [](const auto &a, const auto &c) { return a.first < c.first; });
    for (const auto &[nr, s] : paare) {
        std::vector<int> nummern;
        for (const Checkinzeile &z : meldungenZumCheckin(v, b, s->id))
            nummern.push_back(z.startnummer);
        std::sort(nummern.begin(), nummern.end());
        nummern.erase(std::unique(nummern.begin(), nummern.end()), nummern.end());
        QStringList n;
        for (int x : nummern)
            n << QString::number(x);
        l << Eintrag{q(anzeigename(*s)), q(s->verein.name), // Codeliste ohne Equality-Kennzeichen (frei gesetzt, keine Legende)
                      tx("Nr. ") + n.join(QStringLiteral(", ")),
                     q(checkincodeStarter(v, s->id)), false};
    }
    const auto wr = wertungsrichterZumCheckin(v, tag);
    if (!wr.empty())
        l << Eintrag{tx("Wertungsrichter"), {}, {}, {}, true};
    for (const WrCheckinzeile &z : wr) {
        const Wertungsrichter *w = findeWertungsrichter(v, z.wertungsrichterId);
        if (!w)
            continue;
        l << Eintrag{q(w->name), q(w->verein.name), tx("WR %1").arg(q(w->kennung)),
                     q(checkincodeWertungsrichter(v, w->id)), false};
    }
    return l;
}

} // namespace

Dokument checkinListeMitCodes(const Veranstaltung &v, const std::string &tag, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    Dokument d = kopf(v, -1, Liste::CheckinCodes);
    std::vector<std::string> tage;
    if (!tag.empty())
        tage.push_back(tag);
    else
        tage = turniertage(v);
    for (const std::string &t : tage) {
        const QList<Eintrag> eintraege = eintraegeDesTages(v, t);
        if (eintraege.isEmpty())
            continue;
        FreieSeite s;
        int seite = 1;
        seitenkopf(s, v, q(t), seite);
        double y = kOben;
        for (const Eintrag &e : eintraege) {
            if (y + kZeile > kUnten) {
                d.freieSeiten << s;
                s = {};
                seitenkopf(s, v, q(t), ++seite);
                y = kOben;
            }
            zeile(s, e, y);
            y += kZeile;
        }
        d.freieSeiten << s;
    }
    if (d.freieSeiten.isEmpty())
        d.fehler = tag.empty() ? QSATZ("An keinem Turniertag sind Paare gemeldet oder Wertungsrichter eingesetzt.")
                               : QSATZ("An diesem Tag sind keine Paare gemeldet und keine Wertungsrichter eingesetzt.");
    return d;
}

} // namespace tz
