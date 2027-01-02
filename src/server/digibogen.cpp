#include "digibogen.h"
#include "digihilfen.h"
#include "digiregeln.h"
#include "digitexte.h"

#include "daten/wdsfpruefsumme.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>

#include <algorithm>

namespace tz {

using namespace digi;

QString kurzePruefsumme(const QString &pruefsumme)
{
    // 27 Zeichen ohne 0/O, 1/I/L, 5/S, 8/B; 16 Stellen ≈ 76 Bit der ersten
    // 80 Bit (fortgesetzte Division, die niedrigsten Stellen zählen).
    static const char kAlphabet[] = "234679ACDEFGHJKMNPQRTUVWXYZ";
    constexpr int kBasis = static_cast<int>(sizeof(kAlphabet) - 1);
    QString hex = pruefsumme.trimmed();
    if (hex.startsWith(QLatin1String("sha256:")))
        hex = hex.mid(7);
    const QByteArray roh = QByteArray::fromHex(hex.toLatin1());
    if (roh.size() < 10)
        return {};
    std::vector<int> zahl; // Basis 256, höchstwertiges Byte zuerst
    for (int i = 0; i < 10; ++i)
        zahl.push_back(static_cast<unsigned char>(roh[i]));
    QString stellen;
    for (int n = 0; n < 16; ++n) {
        int rest = 0;
        for (int &ziffer : zahl) {
            const int wert = rest * 256 + ziffer;
            ziffer = wert / kBasis;
            rest = wert % kBasis;
        }
        stellen.prepend(QLatin1Char(kAlphabet[rest]));
    }
    return stellen.mid(0, 4) + QLatin1Char('-') + stellen.mid(4, 4) + QLatin1Char('-') + stellen.mid(8, 4)
           + QLatin1Char('-') + stellen.mid(12, 4);
}

int ajsMusikdauer(const Runde &r, int tanz)
{
    if (istPlatzierungsrunde(r))
        return ajsTanzart(r, tanz) == AjsTanzart::Solo ? 65 : 105;
    return r.startnummern.size() <= 14 ? 105 : 110; // Halbfinale (bis 14 Paare), Viertelfinale
}

std::string digiAjsAbdruck(const Runde &r)
{
    if (!istAjsRunde(r))
        return {};
    const AjsRegeln &g = r.ajs.regeln;
    std::string s = g.verfahren + "|" + g.fassung + "|" + std::to_string(g.wertMin) + "|" + std::to_string(g.wertMax) + "|"
                    + std::to_string(g.schritt) + "|" + (r.ajs.regelnUnlesbar.empty() ? "" : "unlesbar") + "|G";
    for (const auto &gruppe : r.ajs.gruppen) {
        s += "[";
        for (int id : gruppe)
            s += std::to_string(id) + ",";
        s += "]";
    }
    s += "|T";
    for (AjsTanzart a : r.ajs.tanzarten)
        s += a == AjsTanzart::Solo ? "s" : "g";
    s += "|K";
    for (const AjsKomponentenregel &k : g.komponenten)
        s += k.kuerzel + ":" + std::to_string(k.gruppe) + ":" + std::to_string(k.wert) + ",";
    if (ajsMitSkating(g)) // andere Kriterien oder Kreuze: anderer Bogen
        s += "|S" + std::to_string(r.ajs.kriterien) + ":" + std::to_string(istPlatzierungsrunde(r) ? 0 : r.zuQualifizieren);
    return s;
}

namespace digi {

std::vector<int> ajsBogenwerte(const DigiBogen &b, std::size_t starter, std::size_t spalten)
{
    std::vector<int> w(spalten, -1);
    for (std::size_t k = 0; k < spalten; ++k) {
        const std::vector<int> *zeile = k == 0 ? (b.werte.empty() ? nullptr : &b.werte[0]) : k - 1 < b.werte2.size() ? &b.werte2[k - 1] : nullptr;
        if (zeile && starter < zeile->size())
            w[k] = (*zeile)[starter];
    }
    return w;
}

// Angaben, die jeder Bogen nennt.
static QJsonObject bogenKopf(const DigiBogen &b)
{
    return QJsonObject{{"freigabe", b.freigabeId}, {"turnierId", b.turnierId}, {"runde", b.rundenIndex},
                       {"wertungsrichterId", b.wertungsrichterId}, {"startnummern", alsJson(b.startnummern)},
                       {"werte", alsJson(b.werte)}, {"revision", b.revision}, {"taenze", alsJson(b.taenze)}};
}

QJsonObject ajsBogenJson(const DigiBogen &b)
{
    QJsonObject o = bogenKopf(b);
    if (b.tanz >= 0) {
        o["tanz"] = b.tanz;
        o["werte2"] = alsJson(b.werte2);
    }
    return o;
}

QJsonObject bogenJson(const DigiBogen &b)
{
    QJsonObject o = bogenKopf(b);
    if (!b.punkte.empty()) { // sonst unverändert, die Prüfsumme bleibt vergleichbar
        o["gebiete"] = alsJson(b.gebiete);
        o["punkte"] = alsJson(b.punkte);
    }
    if (!b.lifts.empty())
        o["lifts"] = alsJson(b.lifts);
    return o;
}

QString pruefsummeUeber(const QJsonObject &bogen)
{
    return QStringLiteral("sha256:")
           + QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(bogen).toJson(QJsonDocument::Compact),
                                                          QCryptographicHash::Sha256)
                                     .toHex());
}

int wdsfPruefsummeDerRunde(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId)
{
    std::vector<std::pair<std::string, std::string>> texte;
    const auto name = [&](std::size_t i) { return tanzEnglisch(f.taenze[i]).toStdString(); };
    if (!istAjs(f)) {
        const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId);
        if (!b || !b->abgesendet || b->werte.size() != f.taenze.size())
            return -1;
        const bool plaetze = istEndrunde(s.veranstaltung, f);
        for (std::size_t i = 0; i < f.taenze.size(); ++i)
            texte.emplace_back(name(i), plaetze ? wdsfTextPlaetze(b->startnummern, b->werte[i]) : wdsfTextKreuze(b->startnummern, b->werte[i]));
        return wdsfPruefsumme(std::move(texte));
    }
    const Runde *r = findeRunde(s.veranstaltung, f);
    for (std::size_t i = 0; r && i < f.taenze.size(); ++i) {
        const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId, static_cast<int>(i));
        if (!b || !b->abgesendet || b->werte.size() != 1)
            return -1;
        std::vector<std::vector<int>> spalten = b->werte;
        spalten.insert(spalten.end(), b->werte2.begin(), b->werte2.end());
        for (int nr : ausgefalleneImTanz(*r, static_cast<int>(i))) // zählen im Ergebnis nicht
            if (const int i = spalte(b->startnummern, nr); i >= 0 && i < static_cast<int>(spalten[0].size()))
                spalten[0][static_cast<std::size_t>(i)] = -1;
        texte.emplace_back(name(i), wdsfTextAjs(b->startnummern, spalten));
    }
    return r ? wdsfPruefsumme(std::move(texte)) : -1;
}

} // namespace digi

bool ajsBogenStehtImModell(const Runde &r, const DigiBogen &b)
{
    if (!istAjsRunde(r) || b.tanz < 0 || b.werte.size() != 1 || r.startnummern != b.startnummern)
        return false;
    const std::size_t spalten = ajsSpalten(r.ajs, b.tanz, ajsGruppeVon(r.ajs, b.wertungsrichterId)).size();
    for (std::size_t s = 0; s < b.startnummern.size() && s < b.werte[0].size(); ++s) {
        if (b.werte[0][s] < 0)
            continue;
        const AjsEintrag *e = ajsWertung(r.ajs, b.tanz, b.startnummern[s], b.wertungsrichterId);
        const std::vector<int> w = ajsBogenwerte(b, s, spalten);
        for (std::size_t k = 0; k < spalten; ++k)
            if (!e || ajsWert(e, static_cast<int>(k)) != w[k])
                return false;
    }
    return true;
}

void entferneAjsDigiWerte(Runde &r, int wertungsrichterId, int tanz)
{
    std::erase_if(r.ajs.wertungen, [&](const AjsEintrag &e) {
        return e.wertungsrichterId == wertungsrichterId && (tanz < 0 || e.tanz == tanz);
    });
}

// Wortlaut wie bei der Erfassung vom Papier, damit eine Korrektur nach dem Rundenende einen Vermerk ergibt.
static std::string digiWertText(const Runde &r, int wert, bool lift = false)
{
    if (istPlatzierungsrunde(r))
        return platzwertText(lift ? -1 : wert);
    return lift ? platzwertText(-1) : kreuzText(wert > 0);
}

static std::string digiAjsText(const AjsRegeln &g, const std::vector<int> &werte)
{
    std::string s;
    for (std::size_t k = 0; k < werte.size(); ++k)
        if (k == 0 || werte[k] >= 0)
            s += (k ? " / " : "") + (werte[k] < 0 ? satz("leer") : ajsWertText(werte[k], g));
    return s;
}

void nimmBogenHeraus(Veranstaltung &v, int turnierId, int ri, int wertungsrichterId, int tanz, const std::string &zeit,
                     const std::string &begruendung, const std::string &wer)
{
    Turnier *t = findeTurnier(v, turnierId);
    if (!t || ri < 0 || ri >= static_cast<int>(t->runden.size()))
        return;
    Runde &r = t->runden[static_cast<std::size_t>(ri)];
    const int j = spalte(effektiveWertungsrichter(*t, r), wertungsrichterId);
    if (j < 0)
        return;
    // Jede Öffnung steht mit Grund im Turnierbericht; die geänderten Werte erst nach dem Rundenende (vermerkeKorrektur).
    const Wertungsrichter *w = findeWertungsrichter(v, wertungsrichterId);
    const auto &taenze = effektiveTaenze(*t, r);
    const std::string name = (w ? w->kennung + " " + w->name : std::to_string(wertungsrichterId))
                             + (tanz >= 0 && tanz < static_cast<int>(taenze.size()) ? ", " + taenze[static_cast<std::size_t>(tanz)] : std::string());
    if (r.beendet.empty()) {
        vermerke(*t, zeit, "Wertungsgericht", satz("%1: Digi-Zettel von %2 zur Korrektur geöffnet (%3). Begründung: %4",
                                                   rundenName(*t, ri), name, wer.empty() ? std::string("–") : wer, begruendung));
    } else {
        vermerke(*t, zeit, "Wertungsgericht", satz("%1: Digi-Zettel von %2 nach dem Rundenende zur Korrektur geöffnet (%3). Begründung: %4",
                                                   rundenName(*t, ri), name, wer.empty() ? std::string("–") : wer, begruendung));
        unterlagenVeraltet(*t);
    }
    if (tanz >= 0) {
        for (std::size_t s = 0; s < r.startnummern.size(); ++s)
            if (const AjsEintrag *e = ajsWertung(r.ajs, tanz, r.startnummern[s], wertungsrichterId))
                vermerkeKorrektur(*t, ri, zeit, wertungsfeld(v, *t, r, j, tanz, static_cast<int>(s)), digiAjsText(r.ajs.regeln, {e->wert1, e->wert2, e->wert3, e->wert4, e->wert5}), satz("leer"));
        entferneAjsDigiWerte(r, wertungsrichterId, tanz);
        return;
    }
    for (std::size_t d = 0; d < r.wertungen.size(); ++d)
        for (std::size_t s = 0; s < r.wertungen[d].size(); ++s)
            if (j < static_cast<int>(r.wertungen[d][s].size())) {
                int &feld = r.wertungen[d][s][static_cast<std::size_t>(j)];
                const bool lift = feldIstLift(*t, r, static_cast<int>(d), static_cast<int>(s), j);
                vermerkeKorrektur(*t, ri, zeit, wertungsfeld(v, *t, r, j, static_cast<int>(d), static_cast<int>(s)), digiWertText(r, feld, lift), digiWertText(r, 0));
                feld = 0;
            }
    std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.wertungsrichterId == wertungsrichterId; });
    setzeZettelErfasst(r, wertungsrichterId, false); // auch einzeln übernommene Tanzzettel
}

static bool melde(std::string *fehler, const char *text)
{
    if (fehler)
        *fehler = text;
    return false;
}

// AJS: Bogen eines Tanzes, Werte über setzeAjsWertung (Hundertstel).
static bool trageAjsEin(const Veranstaltung &v, Turnier &t, const DigiBogen &b, int j, const std::string &zeit, std::string *fehler)
{
    Runde &r = t.runden[static_cast<std::size_t>(b.rundenIndex)];
    if (!istAjsRunde(r))
        return melde(fehler, "Die Runde wird nicht mehr absolut gewertet");
    if (b.tanz >= static_cast<int>(b.taenze.size()) || b.werte.size() != 1 || b.werte[0].size() != r.startnummern.size())
        return melde(fehler, "Bogen unvollständig");
    if (ajsGruppeVon(r.ajs, b.wertungsrichterId) < 0)
        return melde(fehler, "Wertungsrichter gehört keiner Gruppe der Runde an");
    const std::size_t spalten = ajsSpalten(r.ajs, b.tanz, ajsGruppeVon(r.ajs, b.wertungsrichterId)).size();
    unterlagenVeraltet(t);
    const std::set<int> aus = ausgefalleneImTanz(r, b.tanz);
    for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
        const std::vector<int> w = ajsBogenwerte(b, s, spalten);
        if (w[0] < 0 || aus.count(r.startnummern[s]))
            continue;
        const AjsEintrag *alt = ajsWertung(r.ajs, b.tanz, r.startnummern[s], b.wertungsrichterId);
        vermerkeKorrektur(t, b.rundenIndex, zeit, wertungsfeld(v, t, r, j, b.tanz, static_cast<int>(s)),
                          alt ? digiAjsText(r.ajs.regeln, {alt->wert1, alt->wert2, alt->wert3, alt->wert4, alt->wert5}) : satz("leer"), digiAjsText(r.ajs.regeln, w));
        setzeAjsWerte(r.ajs, b.tanz, r.startnummern[s], b.wertungsrichterId, w);
    }
    return true;
}

static bool wertungenPassen(const Turnier &t, const Runde &r, const DigiBogen &b)
{
    return r.wertungen.size() == b.taenze.size() && std::all_of(r.wertungen.begin(), r.wertungen.end(), [&](const auto &tanz) {
               return tanz.size() == r.startnummern.size()
                      && std::all_of(tanz.begin(), tanz.end(), [&](const std::vector<int> &z) {
                             return z.size() == effektiveWertungsrichter(t, r).size();
                         });
           });
}

// Kreuze oder Plätze der ganzen Runde, dazu die Lifts.
static void trageRundeEin(const Veranstaltung &v, Turnier &t, const DigiBogen &b, int j, const std::string &zeit)
{
    Runde &r = t.runden[static_cast<std::size_t>(b.rundenIndex)];
    if (!wertungenPassen(t, r, b))
        normalisiere(t);

    unterlagenVeraltet(t);
    for (std::size_t tanz = 0; tanz < b.werte.size(); ++tanz)
        for (std::size_t s = 0; s < b.werte[tanz].size() && s < r.startnummern.size(); ++s) {
            int &feld = r.wertungen[tanz][s][static_cast<std::size_t>(j)];
            const std::vector<int> neu = liftsImTanz(b.lifts, tanz);
            vermerkeKorrektur(t, b.rundenIndex, zeit, wertungsfeld(v, t, r, j, static_cast<int>(tanz), static_cast<int>(s)),
                              digiWertText(r, feld, feldIstLift(t, r, static_cast<int>(tanz), static_cast<int>(s), j)),
                              digiWertText(r, b.werte[tanz][s], std::count(neu.begin(), neu.end(), r.startnummern[s]) > 0));
            feld = b.werte[tanz][s];
        }
    std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.wertungsrichterId == b.wertungsrichterId; });
    for (std::size_t tanz = 0; tanz < b.lifts.size() && tanz < b.taenze.size(); ++tanz)
        for (int nr : b.lifts[tanz])
            r.lifts.push_back({nr, b.taenze[tanz], b.wertungsrichterId});
    setzeZettelErfasst(r, b.wertungsrichterId, true);
    r.digitalAbgegeben.push_back(b.wertungsrichterId);
}

bool trageBogenEin(Veranstaltung &v, const DigiBogen &b, std::string *fehler)
{
    Turnier *t = findeTurnier(v, b.turnierId);
    if (!t || b.rundenIndex < 0 || b.rundenIndex >= static_cast<int>(t->runden.size()))
        return melde(fehler, "Turnier oder Runde nicht gefunden");
    const Runde &r = t->runden[static_cast<std::size_t>(b.rundenIndex)];
    if (r.startnummern != b.startnummern)
        return melde(fehler, "Startnummern der Runde haben sich geändert");
    if (effektiveTaenze(*t, r) != b.taenze)
        return melde(fehler, "Tänze der Runde haben sich geändert");
    const int j = spalte(effektiveWertungsrichter(*t, r), b.wertungsrichterId);
    if (j < 0)
        return melde(fehler, "Wertungsrichter gehört nicht mehr zur Runde");
    const std::string zeit = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    if (b.tanz >= 0)
        return trageAjsEin(v, *t, b, j, zeit, fehler);
    if (b.werte.size() != b.taenze.size())
        return melde(fehler, "Bogen unvollständig");
    trageRundeEin(v, *t, b, j, zeit);
    return true;
}

} // namespace tz
