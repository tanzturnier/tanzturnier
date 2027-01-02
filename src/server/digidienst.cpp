#include "digidienst.h"
#include "digifilm.h"
#include "monitorfolge.h"

#include "kern/qsatz.h"
#include "kern/satz.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/formation.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/phasenstand.h"
#include "kern/punktzettel.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QSet>
#include <QTimer>

#include <algorithm>
#include <set>
#include <tuple>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

// Englischer Tanzname, unbekannte Tänze unverändert.
QString tanzEnglisch(const std::string &tanz)
{
    const std::string e = englischerBegriff(tanz);
    return q(e.empty() ? tanz : e);
}

// Turnier und Runde deutsch und englisch; das Gerät wählt seine Sprache selbst.
void setzeNamen(QJsonObject &o, const Veranstaltung &v, const Turnier &t, int rundenIndex)
{
    const std::string titel = turnierTitel(t);
    o["turnier"] = q(titel);
    o["turnierEn"] = q(englischeBezeichnung(titel));
    o["rundenName"] = q(rundenName(t, rundenIndex));
    o["rundenNameEn"] = q(rundenNameEnglisch(t, rundenIndex, regelnDesTurniers(v, t)));
    if (const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(v, t)); b.eigeneWoerter()) { // sonst „Paare“
        o["starter"] = q(b.mehrzahl);
        o["starterEn"] = tanzEnglisch(b.mehrzahl);
    }
}

// Starterbezeichnung der Wettbewerbsart (Regel-Engine Schritt 8, kern/engine.h)
// in festen Texten eines Turniers; „Paar/Paare“ (Einzel) und ohne Turnier
// unverändert. Nur auf feste Texte vor .arg() anwenden.
QString starterSatz(const Veranstaltung &v, const Turnier *t, const QString &text)
{
    if (!t)
        return text;
    const Starterbezeichnung b = starterbezeichnung(*t, regelnDesTurniers(v, *t));
    if (b.standard())
        return text;
    return QString::fromStdString(mitStarterbezeichnung(text.toStdString(), b, false));
}

const Turnier *findeTurnier(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

Turnier *findeTurnier(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

const Runde *findeRunde(const Veranstaltung &v, int turnierId, int index, const Turnier **turnier = nullptr)
{
    const Turnier *t = findeTurnier(v, turnierId);
    if (turnier)
        *turnier = t;
    if (!t || index < 0 || index >= static_cast<int>(t->runden.size()))
        return nullptr;
    return &t->runden[static_cast<std::size_t>(index)];
}

int spalte(const std::vector<int> &ids, int id)
{
    const auto it = std::find(ids.begin(), ids.end(), id);
    return it == ids.end() ? -1 : static_cast<int>(it - ids.begin());
}

QJsonArray alsJson(const std::vector<int> &v)
{
    QJsonArray a;
    for (int x : v)
        a.append(x);
    return a;
}

QJsonArray alsJson(const std::vector<std::vector<int>> &v)
{
    QJsonArray a;
    for (const auto &zeile : v)
        a.append(alsJson(zeile));
    return a;
}

DigiDienst::Antwort fehlerAntwort(int status, const char *code, const QString &text)
{
    return {status, QJsonObject{{"fehler", QString::fromLatin1(code)}, {"text", text}}};
}

// Kennungen wie Spalten sortieren: "B" vor "AA".
bool kennungKleiner(const std::string &a, const std::string &b)
{
    return a.size() != b.size() ? a.size() < b.size() : a < b;
}

std::vector<int> zahlenAusJson(const QJsonValue &v, bool *ok)
{
    std::vector<int> r;
    for (const QJsonValue &x : v.toArray()) {
        if (!x.isDouble() || x.toDouble() != static_cast<double>(x.toInt()))
            *ok = false;
        r.push_back(x.toInt());
    }
    return r;
}

bool gleicheAjsEintraege(const std::vector<AjsEintrag> &a, const std::vector<AjsEintrag> &b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const AjsEintrag &x, const AjsEintrag &y) {
               return x.tanz == y.tanz && x.startnummer == y.startnummer && x.wertungsrichterId == y.wertungsrichterId
                      && x.wert1 == y.wert1 && x.wert2 == y.wert2 && x.wert3 == y.wert3 && x.wert4 == y.wert4 && x.wert5 == y.wert5;
           });
}

// Werte eines Paars auf einem AJS-Bogen, so viele, wie der Tanz verlangt; -1 = offen.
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

// Die Reihenfolge zählt nicht: Jeder Bogen trägt seine Lifts neu ein.
bool gleicheLifts(const std::vector<Liftwertung> &a, const std::vector<Liftwertung> &b)
{
    const auto sortiert = [](const std::vector<Liftwertung> &l) {
        std::multiset<std::tuple<int, std::string, int>> m;
        for (const Liftwertung &x : l)
            m.emplace(x.startnummer, x.tanz, x.wertungsrichterId);
        return m;
    };
    return sortiert(a) == sortiert(b);
}

// Ausgefallene Paare eines Tanzes (Runde::ausfaelle, ab diesem Tanz): für sie
// wird kein Wert verlangt (AJS: werteAjs zählt sie ab abTanz nicht).
std::set<int> ausgefalleneImTanz(const Runde &r, int tanz)
{
    std::set<int> s;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz <= tanz)
            s.insert(a.startnummer);
    return s;
}

} // namespace

// Startnummern mit „L“ in einem Tanz des Bogens.
static std::vector<int> liftsImTanz(const std::vector<std::vector<int>> &lifts, std::size_t tanz)
{
    return tanz < lifts.size() ? lifts[tanz] : std::vector<int>{};
}

// Letzter Platz eines Tanzes: Neben einem „L“, der schlechtesten Wertung (TSO F I 6.7.2), ist es der letzte der
// Runde, sonst die Zahl der Paare, die Plätze bekommen.
static int letzterPlatz(int n, int lifts, int starter)
{
    return lifts > 0 ? starter : n;
}

// Wie viele Paare teilen sich den Platz `letzter`, ein „L“ mitgezählt, wenn die übrigen der `n` Paare mit Platz
// genau 1 bis zur Zahl der übrigen haben? 0 = das Muster passt nicht.
static int mehrereLetzte(const std::vector<int> &plaetze, int n, int lifts, int letzter)
{
    const int k = static_cast<int>(std::count(plaetze.begin(), plaetze.end(), letzter));
    if (k < (lifts > 0 ? 1 : 2) || k >= n)
        return 0;
    for (int platz = 1; platz <= n - k; ++platz)
        if (std::count(plaetze.begin(), plaetze.end(), platz) != 1)
            return 0;
    return std::any_of(plaetze.begin(), plaetze.end(), [&](int x) { return x > n - k && x != letzter; }) ? 0 : k + lifts;
}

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

// Absolute Wertung: Wer ausgefallen ist, bleibt in seiner Gruppe, wertet aber nicht mehr.
static bool wertetNicht(const Runde *r, int wertungsrichterId)
{
    return r && istAjsRunde(*r) && ajsAusgefallen(r->ajs, wertungsrichterId);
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

// Hat nur das Wertungsgericht gewechselt (Ersatz auf demselben Platz) und bleibt jeder andere in seiner Gruppe?
static bool nurGerichtGewechselt(const std::string &alt, const std::string &neu)
{
    struct Teile {
        std::string rest;
        std::vector<std::set<std::string>> gruppen;
    };
    const auto teile = [](const std::string &s) {
        Teile t;
        const std::size_t von = s.find("|G"), bis = s.find("|T", von == std::string::npos ? 0 : von);
        if (von == std::string::npos || bis == std::string::npos)
            return t;
        t.rest = s.substr(0, von) + s.substr(bis);
        std::string id;
        for (std::size_t i = von + 2; i < bis; ++i) {
            if (s[i] == '[')
                t.gruppen.emplace_back();
            else if (s[i] == ',' && !t.gruppen.empty())
                t.gruppen.back().insert(std::exchange(id, {}));
            else if (s[i] != ']')
                id += s[i];
        }
        return t;
    };
    const Teile a = teile(alt), b = teile(neu);
    if (a.rest.empty() || a.rest != b.rest || a.gruppen.size() != b.gruppen.size())
        return false;
    for (std::size_t g = 0; g < a.gruppen.size(); ++g) {
        if (a.gruppen[g].size() != b.gruppen[g].size())
            return false;
        for (const std::string &id : a.gruppen[g])
            for (std::size_t h = 0; h < b.gruppen.size(); ++h)
                if (h != g && b.gruppen[h].count(id))
                    return false; // wertet jetzt andere Komponenten
    }
    return true;
}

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

bool trageBogenEin(Veranstaltung &v, const DigiBogen &b, std::string *fehler)
{
    const auto melde = [fehler](const char *text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    Turnier *t = findeTurnier(v, b.turnierId);
    if (!t || b.rundenIndex < 0 || b.rundenIndex >= static_cast<int>(t->runden.size()))
        return melde("Turnier oder Runde nicht gefunden");
    Runde &r = t->runden[static_cast<std::size_t>(b.rundenIndex)];
    if (r.startnummern != b.startnummern)
        return melde("Startnummern der Runde haben sich geändert");
    if (effektiveTaenze(*t, r) != b.taenze)
        return melde("Tänze der Runde haben sich geändert");
    const int j = spalte(effektiveWertungsrichter(*t, r), b.wertungsrichterId);
    if (j < 0)
        return melde("Wertungsrichter gehört nicht mehr zur Runde");
    const std::string zeit = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    if (b.tanz >= 0) {
        // AJS: Bogen eines Tanzes, Werte über setzeAjsWertung (Hundertstel).
        if (!istAjsRunde(r))
            return melde("Die Runde wird nicht mehr absolut gewertet");
        if (b.tanz >= static_cast<int>(b.taenze.size()) || b.werte.size() != 1 || b.werte[0].size() != r.startnummern.size())
            return melde("Bogen unvollständig");
        if (ajsGruppeVon(r.ajs, b.wertungsrichterId) < 0)
            return melde("Wertungsrichter gehört keiner Gruppe der Runde an");
        const std::size_t spalten = ajsSpalten(r.ajs, b.tanz, ajsGruppeVon(r.ajs, b.wertungsrichterId)).size();
        unterlagenVeraltet(*t);
        const std::set<int> aus = ausgefalleneImTanz(r, b.tanz);
        for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
            const std::vector<int> w = ajsBogenwerte(b, s, spalten);
            if (w[0] < 0 || aus.count(r.startnummern[s]))
                continue;
            const AjsEintrag *alt = ajsWertung(r.ajs, b.tanz, r.startnummern[s], b.wertungsrichterId);
            vermerkeKorrektur(*t, b.rundenIndex, zeit, wertungsfeld(v, *t, r, j, b.tanz, static_cast<int>(s)),
                              alt ? digiAjsText(r.ajs.regeln, {alt->wert1, alt->wert2, alt->wert3, alt->wert4, alt->wert5}) : satz("leer"), digiAjsText(r.ajs.regeln, w));
            setzeAjsWerte(r.ajs, b.tanz, r.startnummern[s], b.wertungsrichterId, w);
        }
        return true;
    }
    if (b.werte.size() != b.taenze.size())
        return melde("Bogen unvollständig");

    bool formPasst = r.wertungen.size() == b.taenze.size();
    for (const auto &tanz : r.wertungen)
        formPasst = formPasst && tanz.size() == r.startnummern.size()
                    && std::all_of(tanz.begin(), tanz.end(), [&](const std::vector<int> &z) {
                           return z.size() == effektiveWertungsrichter(*t, r).size();
                       });
    if (!formPasst)
        normalisiere(*t);

    unterlagenVeraltet(*t);
    for (std::size_t tanz = 0; tanz < b.werte.size(); ++tanz)
        for (std::size_t s = 0; s < b.werte[tanz].size() && s < r.startnummern.size(); ++s) {
            int &feld = r.wertungen[tanz][s][static_cast<std::size_t>(j)];
            const std::vector<int> neu = liftsImTanz(b.lifts, tanz);
            vermerkeKorrektur(*t, b.rundenIndex, zeit, wertungsfeld(v, *t, r, j, static_cast<int>(tanz), static_cast<int>(s)),
                              digiWertText(r, feld, feldIstLift(*t, r, static_cast<int>(tanz), static_cast<int>(s), j)),
                              digiWertText(r, b.werte[tanz][s], std::count(neu.begin(), neu.end(), r.startnummern[s]) > 0));
            feld = b.werte[tanz][s];
        }
    std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.wertungsrichterId == b.wertungsrichterId; });
    for (std::size_t tanz = 0; tanz < b.lifts.size() && tanz < b.taenze.size(); ++tanz)
        for (int nr : b.lifts[tanz])
            r.lifts.push_back({nr, b.taenze[tanz], b.wertungsrichterId});
    setzeZettelErfasst(r, b.wertungsrichterId, true);
    r.digitalAbgegeben.push_back(b.wertungsrichterId);
    return true;
}

bool istLokaleAdresse(const QHostAddress &a)
{
    if (a.isLoopback())
        return true;
    bool ok = false;
    const quint32 v4 = a.toIPv4Address(&ok); // auch ::ffff:127.0.0.1
    return ok && (v4 >> 24) == 127;
}

QStringList digiAdressen(quint16 port)
{
    QList<QPair<int, QString>> liste;
    for (const QNetworkInterface &nic : QNetworkInterface::allInterfaces()) {
        const auto f = nic.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : nic.addressEntries()) {
            const QHostAddress ip = e.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isLoopback() || ip.isLinkLocal())
                continue;
            const quint32 v = ip.toIPv4Address();
            int rang = 3;
            if ((v >> 16) == 0xC0A8)
                rang = 0; // 192.168.x.x
            else if ((v >> 24) == 10)
                rang = 1;
            else if ((v >> 20) == 0xAC1)
                rang = 2; // 172.16–31
            // VPN-Tunnel und virtuelle Adapter erreichen die Geräte im WLAN meist nicht.
            if ((f & QNetworkInterface::IsPointToPoint) || nic.type() == QNetworkInterface::Virtual)
                rang += 10;
            const QString url = QStringLiteral("http://%1:%2/digi").arg(ip.toString()).arg(port);
            if (std::none_of(liste.begin(), liste.end(), [&](const auto &p) { return p.second == url; }))
                liste.append({rang, url});
        }
    }
    std::stable_sort(liste.begin(), liste.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QStringList ergebnis;
    for (const auto &p : liste)
        ergebnis << p.second;
    return ergebnis;
}

DigiDienst::DigiDienst(QObject *eltern)
    : QObject(eltern)
    , m_uhr([] { return QDateTime::currentMSecsSinceEpoch(); })
    , m_takt(new QTimer(this))
{
    m_takt->setInterval(1000);
    connect(m_takt, &QTimer::timeout, this, &DigiDienst::pruefeVerbindungen);
    m_takt->start();
    // Entprellt schreiben: der Takt wird nur gestartet, wenn er nicht läuft,
    // damit Dauereingaben das Schreiben nicht immer weiter hinausschieben.
    m_ablageTakt = new QTimer(this);
    m_ablageTakt->setSingleShot(true);
    m_ablageTakt->setInterval(250);
    connect(m_ablageTakt, &QTimer::timeout, this, [this] {
        const QString vorher = ablageFehler();
        speichereAblage();
        if (ablageFehler() != vorher)
            emit statusGeaendert(); // Warnung am Turnierrechner zeigen oder wegnehmen
    });
}

DigiDienst::~DigiDienst()
{
    if (m_ablageTakt->isActive())
        speichereAblage();
}

QString zufallsKennung(int zeichen)
{
    // Ohne leicht verwechselbare Zeichen (0/O, 1/I/L).
    static const char kAlphabet[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    QString s;
    for (int i = 0; i < zeichen; ++i)
        s += QLatin1Char(kAlphabet[QRandomGenerator::system()->bounded(int(sizeof(kAlphabet) - 1))]);
    return s;
}

QString DigiDienst::zufallsToken(int zeichen) const
{
    return zufallsKennung(zeichen);
}

void DigiDienst::ergaenzePins()
{
    QSet<QString> vergeben;
    for (const QString &p : std::as_const(m_pins))
        vergeben.insert(p);
    const auto vorher = m_pins.size();
    for (const Wertungsrichter &w : m_veranstaltung.wertungsrichter) {
        if (m_pins.contains(w.id))
            continue;
        QString pin;
        do
            pin = QStringLiteral("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QLatin1Char('0'));
        while (vergeben.contains(pin));
        vergeben.insert(pin);
        m_pins.insert(w.id, pin);
    }
    if (m_pins.size() != vorher)
        geaendert();
}

void DigiDienst::zuruecksetzen()
{
    if (m_ablageTakt->isActive())
        speichereAblage(); // ausstehende Änderungen noch in die bisherige Datei
    m_ablageTakt->stop();
    m_ablagePfad.clear();
    m_ablageFehler.clear();
    m_schreibfehler = false;
    m_digisVon = m_rechner;
    m_protokollBefund.clear();
    m_protokoll.leere();
    m_fehlversuche.clear();
    m_pinFragen.clear();
    m_scheine.clear();
    m_digis.clear();
    m_pinTurniere.clear();
    m_freigaben.clear();
    m_boegen.clear();
    m_handstand.clear();
    m_countdowns.clear();
    m_sitzungen.clear();
    m_verdraengt.clear();
    m_beendet.clear();
    m_bindungen.clear();
    m_pins.clear();
    m_summenschluessel.clear();
    m_tokens.clear();
    m_veranstaltung = {};
    emit statusGeaendert();
}

void DigiDienst::setzeVeranstaltung(const Veranstaltung &v)
{
    pruefeHandaenderungen(v, m_bediener);
    m_veranstaltung = v;
    ergaenzePins();
    bool geaendert = false;
    for (DigiFreigabe &f : m_freigaben) {
        // Anderes Wertungsgericht, sonst dieselbe Runde: Die Freigabe folgt, alle übrigen werten ohne Unterbrechung weiter.
        const Turnier *t = nullptr;
        if (const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex, &t)) {
            DigiFreigabe neu = f;
            neu.wertungsrichterIds = effektiveWertungsrichter(*t, *r);
            if (const std::string jetzt = digiAjsAbdruck(*r); nurGerichtGewechselt(f.ajsAbdruck, jetzt))
                neu.ajsAbdruck = jetzt; // absolute Wertung: der Abdruck nennt die Gruppen mit ihren Wertungsrichtern
            if (neu.wertungsrichterIds != f.wertungsrichterIds && !neu.wertungsrichterIds.empty() && passtNoch(neu)) {
                f.wertungsrichterIds = neu.wertungsrichterIds;
                for (auto &[schluessel, b] : m_boegen) // die Bögen der übrigen gelten weiter
                    if (b.turnierId == f.turnierId && b.rundenIndex == f.rundenIndex && !b.ajsAbdruck.empty() && b.ajsAbdruck == f.ajsAbdruck
                        && std::find(neu.wertungsrichterIds.begin(), neu.wertungsrichterIds.end(), b.wertungsrichterId) != neu.wertungsrichterIds.end())
                        b.ajsAbdruck = neu.ajsAbdruck;
                f.ajsAbdruck = neu.ajsAbdruck;
                geaendert = true;
                QJsonObject d = rundenDaten(f.turnierId, f.rundenIndex, f.id);
                d["wertungsrichter"] = alsJson(f.wertungsrichterIds);
                protokolliere(QStringLiteral("freigabe_angepasst"),
                              QSATZ("%1: Freigabe %2 an das geänderte Wertungsgericht angepasst").arg(rundenText(f.turnierId, f.rundenIndex), f.id), d);
            }
        }
        const bool p = passtNoch(f);
        geaendert = geaendert || p != f.passt;
        f.passt = p;
    }
    for (const auto &[schluessel, b] : m_boegen)
        if (b.abgesendet)
            trageBogenEin(m_veranstaltung, b);
    if (geaendert)
        emit statusGeaendert();
    oeffneLaufendeRunden();
}

bool DigiDienst::wendeAn(Veranstaltung &v) const
{
    bool geaendert = false;
    for (const auto &[schluessel, b] : m_boegen) {
        if (!b.abgesendet)
            continue;
        const Veranstaltung vorher = v;
        if (trageBogenEin(v, b)) {
            const Runde *alt = findeRunde(vorher, b.turnierId, b.rundenIndex);
            const Runde *neu = findeRunde(v, b.turnierId, b.rundenIndex);
            geaendert = geaendert || !alt || alt->wertungen != neu->wertungen
                        || alt->erfassteZettel != neu->erfassteZettel || !gleicheLifts(alt->lifts, neu->lifts)
                        || !gleicheAjsEintraege(alt->ajs.wertungen, neu->ajs.wertungen);
        }
    }
    return geaendert;
}

bool DigiDienst::passtNoch(const DigiFreigabe &f) const
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex, &t);
    return r && r->startnummern == f.startnummern && effektiveTaenze(*t, *r) == f.taenze
           && effektiveWertungsrichter(*t, *r) == f.wertungsrichterIds && digiAjsAbdruck(*r) == f.ajsAbdruck
           && f.tanz < static_cast<int>(f.taenze.size()) && (f.tanz < 0) == f.ajsAbdruck.empty()
           && (f.bausteinAbdruck.empty() || schnappschussText(r->schnappschuss) == f.bausteinAbdruck);
}

const Runde *DigiDienst::runde(const DigiFreigabe &f) const
{
    return findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex);
}

bool DigiDienst::istEndrunde(const DigiFreigabe &f) const
{
    const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex);
    return r && istPlatzierungsrunde(*r);
}

int DigiDienst::kreuzvorgabe(const DigiFreigabe &f) const
{
    const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex);
    return r && istAuswahlrunde(*r) ? r->zuQualifizieren : 0;
}

bool DigiDienst::meldetPaare(const DigiFreigabe &f) const
{
    const Turnier *t = findeTurnier(m_veranstaltung, f.turnierId);
    return t && f.tanz < 0 && verbandDesTurniers(*t) == Verband::WDSF;
}

DigiDienst::Antwort DigiDienst::meldePaar(const QString &token, const QString &freigabeId, const QJsonObject &anfrage)
{
    Antwort fehler;
    Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const DigiFreigabe *f = freigabe(freigabeId);
    if (!f)
        return fehlerAntwort(404, "freigabe_unbekannt", QSATZ("Die Runde ist nicht (mehr) zur Wertung freigegeben."));
    const int wrId = s->wertungsrichterId;
    if (spalte(f->wertungsrichterIds, wrId) < 0 || wertetNicht(runde(*f), wrId))
        return fehlerAntwort(403, "nicht_eingeteilt", QSATZ("Sie sind für diese Runde nicht eingeteilt."));
    if (!f->passt)
        return fehlerAntwort(409, "runde_geaendert", QSATZ("Die Runde wurde am Turnierrechner geändert."));
    if (!meldetPaare(*f))
        return fehlerAntwort(409, "nicht_moeglich", QSATZ("Hier lässt sich kein Paar melden."));
    const int nr = anfrage["startnummer"].toInt();
    if (const std::string grund = paarFehltHindernis(*findeTurnier(m_veranstaltung, f->turnierId), f->rundenIndex, nr); !grund.empty())
        return fehlerAntwort(422, "startnummer", q(grund));
    QJsonObject d = rundenDaten(f->turnierId, f->rundenIndex, f->id);
    d["wertungsrichterId"] = wrId;
    d["startnummer"] = nr;
    protokolliere(QStringLiteral("paar_fehlt"),
                  QSATZ("%1, %2: Nr. %3 fehlt auf dem Bogen").arg(rundenText(f->turnierId, f->rundenIndex), wrText(wrId)).arg(nr), d);
    emit paarFehlt(f->turnierId, f->rundenIndex, wrId, nr);
    return {200, QJsonObject{{"gemeldet", true}, {"startnummer", nr}}};
}

bool DigiDienst::kreuzzahlFest(const DigiFreigabe &f) const
{
    const Turnier *t = findeTurnier(m_veranstaltung, f.turnierId);
    const Runde *r = runde(f);
    const int vorgabe = kreuzvorgabe(f);
    if (!t || !r || vorgabe <= 0 || verbandDesTurniers(*t) != Verband::WDSF) // nur WDSF
        return false;
    for (std::size_t i = 0; i < f.taenze.size(); ++i) {
        const std::set<int> aus = ausgefalleneImTanz(*r, static_cast<int>(i));
        if (std::count_if(f.startnummern.begin(), f.startnummern.end(), [&](int nr) { return !aus.count(nr); }) < vorgabe)
            return false;
    }
    return true;
}

QString DigiDienst::gibFrei(int turnierId, int rundenIndex, QString *fehler)
{
    const Runde *r = findeRunde(m_veranstaltung, turnierId, rundenIndex);
    if (!r || !istAjsRunde(*r))
        return gibTanzFrei(turnierId, rundenIndex, -1, fehler);
    // AJS: nächster noch nicht (passend) freigegebener Tanz.
    const Turnier *t = findeTurnier(m_veranstaltung, turnierId);
    const int n = static_cast<int>(effektiveTaenze(*t, *r).size());
    QString letzte;
    for (int i = 0; i < n; ++i) {
        const auto it = std::find_if(m_freigaben.cbegin(), m_freigaben.cend(), [&](const DigiFreigabe &f) {
            return f.turnierId == turnierId && f.rundenIndex == rundenIndex && f.tanz == i && f.passt && passtNoch(f);
        });
        if (it == m_freigaben.cend())
            return gibTanzFrei(turnierId, rundenIndex, i, fehler);
        letzte = it->id;
    }
    if (letzte.isEmpty())
        return gibTanzFrei(turnierId, rundenIndex, 0, fehler); // Fehlermeldung der Prüfungen
    return letzte;
}

QString DigiDienst::freigabeHindernis(int turnierId, int rundenIndex, int tanz) const
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_veranstaltung, turnierId, rundenIndex, &t);
    if (!r)
        return QSATZ("Turnier oder Runde nicht gefunden.");
    if (r->startnummern.empty())
        return starterSatz(m_veranstaltung, t, QSATZ("Die Runde hat noch keine Paare."));
    if (effektiveWertungsrichter(*t, *r).empty())
        return QSATZ("Der Runde sind keine Wertungsrichter zugeteilt.");
    if (effektiveTaenze(*t, *r).empty())
        return QSATZ("Die Runde hat keine Tänze.");
    if (istAjsRunde(*r)) {
        if (!r->ajs.regelnUnlesbar.empty() || !ajsVerfahrenUmgesetzt(r->ajs.regeln.verfahren))
            return QSATZ("Das AJS-Verfahren „%1“ der Runde ist in diesem Programm nicht umgesetzt.").arg(q(r->ajs.regeln.verfahren));
        if (const std::vector<std::string> maengel = pruefeAjsFestlegung(*t, *r); !maengel.empty())
            return QSATZ("AJS-Festlegung unvollständig: %1").arg(q(maengel.front()));
        if (tanz < 0 || tanz >= static_cast<int>(effektiveTaenze(*t, *r).size()))
            return QSATZ("Diesen Tanz gibt es in der Runde nicht.");
        return {};
    }
    if (tanz >= 0)
        return QSATZ("Nur absolut gewertete Runden (AJS) werden je Tanz freigegeben.");
    if (erfassungsart(*r) == Erfassungsart::Kreuze && r->eingabeart == Eingabeart::Kreuzsumme)
        return QSATZ("Digitale Wertung braucht Einzelkreuze, die Runde ist auf Kreuzsummen gestellt.");
    // Die Gruppe bestimmt, welche Gebiete ein Wertungsrichter am Gerät bepunktet.
    return q(wrGruppenHindernis(*t, *r));
}

void DigiDienst::oeffneLaufendeRunden()
{
    for (const Turnier &t : m_veranstaltung.turniere) {
        const int ri = t.ablauf.runde;
        if (!pinsFrei(t.id) || t.ablauf.schritt != Ablaufschritt::Wertung || ri < 0 || ri >= static_cast<int>(t.runden.size())
            || turnierstand(t).zustand != Turnierzustand::Laeuft)
            continue;
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (r.eingabeart == Eingabeart::Kreuzsumme)
            continue;
        if (!istAjsRunde(r)) {
            gibTanzFrei(t.id, ri, -1); // schon passend offen: ändert nichts
            continue;
        }
        // AJS: Den Takt der Tänze gibt die Turnierleitung vor, von selbst öffnet nur der Anfang.
        // Waren Tänze schon fertig (PIN-Freigabe zurückgenommen und neu erteilt), geht es beim ersten offenen weiter.
        if (std::any_of(m_freigaben.cbegin(), m_freigaben.cend(),
                        [&](const DigiFreigabe &f) { return f.turnierId == t.id && f.rundenIndex == ri; }))
            continue;
        const std::vector<int> ids = effektiveWertungsrichter(t, r);
        const int n = static_cast<int>(effektiveTaenze(t, r).size());
        for (int i = 0; i < n; ++i) {
            const bool fertig = std::all_of(ids.begin(), ids.end(), [&](int wr) {
                const DigiBogen *b = bogen(t.id, ri, wr, i);
                return wertetNicht(&r, wr) || (b && b->abgesendet);
            });
            if (gibTanzFrei(t.id, ri, i).isEmpty() || !fertig)
                break;
        }
    }
}

QString DigiDienst::gibTanzFrei(int turnierId, int rundenIndex, int tanz, QString *fehler)
{
    if (const QString grund = freigabeHindernis(turnierId, rundenIndex, tanz); !grund.isEmpty()) {
        if (fehler)
            *fehler = grund;
        return {};
    }
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_veranstaltung, turnierId, rundenIndex, &t);
    const bool ajs = istAjsRunde(*r);

    DigiFreigabe neu;
    neu.turnierId = turnierId;
    neu.rundenIndex = rundenIndex;
    neu.startnummern = r->startnummern;
    neu.taenze = effektiveTaenze(*t, *r);
    neu.wertungsrichterIds = effektiveWertungsrichter(*t, *r);
    neu.tanz = tanz;
    neu.ajsAbdruck = digiAjsAbdruck(*r);
    neu.bausteinAbdruck = schnappschussText(r->schnappschuss);
    // Schon passend freigegeben: bisherige ID. Nicht mehr passende Freigaben
    // der Runde (Runde geändert, anderes Verfahren) werden ersetzt.
    std::set<int> verwerfeTaenze; // AJS-Tänze mit geänderter Festlegung
    for (int i = 0; i < m_freigaben.size();) {
        const DigiFreigabe &f = m_freigaben[i];
        if (f.turnierId != turnierId || f.rundenIndex != rundenIndex) {
            ++i;
            continue;
        }
        const bool passend = f.passt && passtNoch(f);
        if (passend && f.tanz == tanz)
            return f.id;
        if (passend && (f.tanz < 0) == (tanz < 0)) {
            ++i; // anderer Tanz derselben AJS-Runde
            continue;
        }
        if (f.tanz >= 0 && f.ajsAbdruck != neu.ajsAbdruck)
            verwerfeTaenze.insert(f.tanz);
        protokolliere(QStringLiteral("freigabe_ersetzt"),
                      QSATZ("%1: Freigabe %2 ersetzt, die Runde wurde geändert").arg(rundenText(turnierId, rundenIndex), f.id),
                      rundenDaten(turnierId, rundenIndex, f.id));
        m_freigaben.removeAt(i);
    }
    neu.id = zufallsToken(8);
    // Bögen derselben Runde (bei AJS desselben Tanzes) behalten, solange sie
    // zum Fingerabdruck passen.
    for (auto it = m_boegen.begin(); it != m_boegen.end();) {
        DigiBogen &b = it->second;
        // Nur Paare dazugekommen (z. B. eins, das auf dem Bogen fehlte): Der offene Bogen wächst mit,
        // die bisherigen Wertungen bleiben, zu bestätigen ist neu.
        if (b.turnierId == turnierId && b.rundenIndex == rundenIndex && tanz < 0 && b.tanz < 0 && !b.abgesendet && b.taenze == neu.taenze
            && b.startnummern.size() < neu.startnummern.size()
            && std::all_of(b.startnummern.begin(), b.startnummern.end(), [&](int nr) { return spalte(neu.startnummern, nr) >= 0; })) {
            const auto erweitere = [&](std::vector<std::vector<int>> &zeilen, int leer) {
                for (auto &z : zeilen) {
                    std::vector<int> n(neu.startnummern.size(), leer);
                    for (std::size_t s = 0; s < z.size() && s < b.startnummern.size(); ++s)
                        n[static_cast<std::size_t>(spalte(neu.startnummern, b.startnummern[s]))] = z[s];
                    z = std::move(n);
                }
            };
            erweitere(b.werte, 0);
            erweitere(b.punkte, -1);
            b.startnummern = neu.startnummern;
            b.fest.clear();
            b.unterschrift.clear();
            ++b.revision;
            QJsonObject d = rundenDaten(turnierId, rundenIndex, neu.id);
            d["wertungsrichterId"] = b.wertungsrichterId;
            d["werte"] = alsJson(b.werte);
            protokolliere(QStringLiteral("bogen_angepasst"),
                          QSATZ("%1, %2: Bogen an die geänderte Paarliste angepasst").arg(rundenText(turnierId, rundenIndex), wrText(b.wertungsrichterId)), d);
        }
        // Ein Tanz fällt weg oder kommt wieder dazu (WDSF): Was für die übrigen Tänze gewertet ist, bleibt; zu bestätigen ist neu.
        // Punkte je Gebiet und Lifts hängen an der Stelle des Tanzes und gibt es dort nicht.
        else if (b.turnierId == turnierId && b.rundenIndex == rundenIndex && tanz < 0 && b.tanz < 0 && !b.abgesendet && b.taenze != neu.taenze
                 && b.startnummern == neu.startnummern && b.werte.size() == b.taenze.size() && b.punkte.empty() && b.lifts.empty()
                 && std::any_of(neu.taenze.begin(), neu.taenze.end(), [&](const std::string &x) { return std::find(b.taenze.begin(), b.taenze.end(), x) != b.taenze.end(); })) {
            std::vector<std::vector<int>> werte;
            for (const std::string &x : neu.taenze) {
                const auto alt = std::find(b.taenze.begin(), b.taenze.end(), x);
                werte.push_back(alt == b.taenze.end() ? std::vector<int>(neu.startnummern.size(), 0) : b.werte[static_cast<std::size_t>(alt - b.taenze.begin())]);
            }
            b.werte = std::move(werte);
            b.taenze = neu.taenze;
            b.fest.clear();
            b.unterschrift.clear();
            ++b.revision;
            QJsonObject d = rundenDaten(turnierId, rundenIndex, neu.id);
            d["wertungsrichterId"] = b.wertungsrichterId;
            d["werte"] = alsJson(b.werte);
            protokolliere(QStringLiteral("bogen_angepasst"),
                          QSATZ("%1, %2: Bogen an die geänderten Tänze angepasst").arg(rundenText(turnierId, rundenIndex), wrText(b.wertungsrichterId)), d);
        }
        if (b.turnierId == turnierId && b.rundenIndex == rundenIndex
            && (b.tanz == tanz || (b.tanz < 0) != (tanz < 0) || verwerfeTaenze.count(b.tanz))) {
            const bool behalten = b.tanz == tanz && b.startnummern == neu.startnummern && b.taenze == neu.taenze
                                  && b.ajsAbdruck == neu.ajsAbdruck
                                  && !verwerfeTaenze.count(b.tanz);
            if (behalten) {
                b.freigabeId = neu.id;
            } else {
                QJsonObject d = rundenDaten(turnierId, rundenIndex, b.freigabeId);
                d["wertungsrichterId"] = b.wertungsrichterId;
                d["startnummern"] = alsJson(b.startnummern);
                d["werte"] = alsJson(b.werte);
                if (b.tanz >= 0) {
                    d["tanz"] = b.tanz;
                    d["werte2"] = alsJson(b.werte2);
                }
                d["revision"] = b.revision;
                d["abgesendet"] = b.abgesendet;
                protokolliere(QStringLiteral("bogen_verworfen"),
                              starterSatz(m_veranstaltung, t,
                                          QSATZ("%1, %2: Bogen (Rev. %3) verworfen, Paare, Tänze oder Wertungsverfahren der "
                                             "Runde geändert"))
                                  .arg(rundenText(turnierId, rundenIndex), wrText(b.wertungsrichterId))
                                  .arg(b.revision),
                              d);
                it = m_boegen.erase(it);
                continue;
            }
        }
        ++it;
    }
    m_freigaben.append(neu);
    m_pinTurniere.insert(turnierId); // wer werten soll, muss sich anmelden können
    QJsonObject d = rundenDaten(turnierId, rundenIndex, neu.id);
    d["startnummern"] = alsJson(neu.startnummern);
    QJsonArray taenze;
    for (const auto &tz : neu.taenze)
        taenze.append(q(tz));
    d["taenze"] = taenze;
    d["wertungsrichter"] = alsJson(neu.wertungsrichterIds);
    if (ajs) {
        d["tanz"] = tanz;
        d["verfahren"] = q(r->ajs.regeln.verfahren);
        d["fassung"] = q(r->ajs.regeln.fassung);
        protokolliere(QStringLiteral("freigabe"),
                      starterSatz(m_veranstaltung, t, QSATZ("%1: %2 freigegeben (AJS %3, %4 Paare, %5 Wertungsrichter)"))
                          .arg(rundenText(turnierId, rundenIndex), q(neu.taenze[static_cast<std::size_t>(tanz)]),
                               q(r->ajs.regeln.fassung))
                          .arg(neu.startnummern.size())
                          .arg(neu.wertungsrichterIds.size()),
                      d);
    } else {
        protokolliere(QStringLiteral("freigabe"),
                      starterSatz(m_veranstaltung, t, QSATZ("%1 freigegeben (%2 Paare, %3 Tänze, %4 Wertungsrichter)"))
                                                      .arg(rundenText(turnierId, rundenIndex))
                                                      .arg(neu.startnummern.size())
                                                      .arg(neu.taenze.size())
                                                      .arg(neu.wertungsrichterIds.size()),
                      d);
    }
    geaendert(true);
    emit statusGeaendert();
    emit rundeFreigegeben(turnierId, rundenIndex, tanz);
    return neu.id;
}

void DigiDienst::sperre(int turnierId, int rundenIndex)
{
    bool gesperrt = false;
    for (int i = 0; i < m_freigaben.size();) {
        if (m_freigaben[i].turnierId == turnierId && m_freigaben[i].rundenIndex == rundenIndex) {
            protokolliere(QStringLiteral("sperre"), QSATZ("%1 gesperrt").arg(rundenText(turnierId, rundenIndex)),
                          rundenDaten(turnierId, rundenIndex, m_freigaben[i].id));
            m_freigaben.removeAt(i);
            gesperrt = true;
        } else {
            ++i;
        }
    }
    if (gesperrt) {
        geaendert(true);
        emit statusGeaendert();
    }
}

bool DigiDienst::entsperreBogen(int turnierId, int rundenIndex, int wertungsrichterId, const QString &begruendung,
                                const QString &wer, int tanz)
{
    if (begruendung.trimmed().isEmpty())
        return false;
    const auto it = m_boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz});
    if (it == m_boegen.end() || !it->second.abgesendet)
        return false;
    if (darfEntsperren && !darfEntsperren(it->second))
        return false;
    it->second.abgesendet = false;
    it->second.korrektur = true;
    ++it->second.revision; // R4-WT-2: daran ist eine wiederholte Abgabe von vorher zu erkennen
    it->second.fest.clear(); // alle Tänze wieder offen, danach neu unterschreiben
    it->second.unterschrift.clear();
    for (auto &[schluessel, bogen] : m_boegen) // AJS: die Prüfsumme gilt für die ganze Runde
        if (bogen.turnierId == turnierId && bogen.rundenIndex == rundenIndex && bogen.wertungsrichterId == wertungsrichterId)
            bogen.wdsfPruefsumme = -1;
    it->second.uebernommen = false;
    it->second.zeitpunkt = jetzt();
    m_pinTurniere.insert(turnierId); // das Digi ist zurückgegeben, der Wertungsrichter meldet sich neu an
    if (tanz >= 0)
        if (Turnier *t = findeTurnier(m_veranstaltung, turnierId);
            t && rundenIndex >= 0 && rundenIndex < static_cast<int>(t->runden.size()))
            entferneAjsDigiWerte(t->runden[static_cast<std::size_t>(rundenIndex)], wertungsrichterId, tanz);
    QJsonObject d = rundenDaten(turnierId, rundenIndex, it->second.freigabeId);
    d["wertungsrichterId"] = wertungsrichterId;
    d["wer"] = wer.trimmed();
    d["begruendung"] = begruendung.trimmed();
    d["revision"] = it->second.revision;
    d["pruefsumme"] = it->second.pruefsumme;
    QString tanzText;
    if (tanz >= 0) {
        d["tanz"] = tanz;
        if (tanz < static_cast<int>(it->second.taenze.size()))
            tanzText = QStringLiteral(" (") + q(it->second.taenze[static_cast<std::size_t>(tanz)]) + QLatin1Char(')');
    }
    protokolliere(QStringLiteral("entsperrt"),
                  QSATZ("%1, %2%3: zur Korrektur geöffnet von %4 – Begründung: %5")
                      .arg(rundenText(turnierId, rundenIndex), wrText(wertungsrichterId), tanzText,
                           wer.trimmed().isEmpty() ? QSATZ("(ohne Namen)") : wer.trimmed(), begruendung.trimmed()),
                  d);
    geaendert(true);
    emit bogenEntsperrt(turnierId, rundenIndex, wertungsrichterId, tanz, begruendung.trimmed(), wer.trimmed());
    emit statusGeaendert();
    oeffneLaufendeRunden(); // waren die PINs zurückgenommen, ist die Runde noch zu
    return true;
}

QList<DigiFreigabe> DigiDienst::freigaben() const { return m_freigaben; }

const DigiBogen *DigiDienst::bogen(int turnierId, int rundenIndex, int wertungsrichterId, int tanz) const
{
    const auto it = m_boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz});
    return it == m_boegen.end() ? nullptr : &it->second;
}

const DigiFreigabe *DigiDienst::freigabe(const QString &id) const
{
    for (const DigiFreigabe &f : m_freigaben)
        if (f.id == id)
            return &f;
    return nullptr;
}

void DigiDienst::erzeugePins()
{
    m_pins.clear();
    m_tokens.clear();
    m_scheine.clear();
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        m_verdraengt.insert(it.key(), it->wertungsrichterId);
    m_sitzungen.clear();
    ergaenzePins();
    protokolliere(QStringLiteral("pins_neu"), QSATZ("Neue PINs für alle Wertungsrichter, alle Geräte abgemeldet"), {});
    geaendert(true);
    emit statusGeaendert();
}

bool DigiDienst::setzePinFreigabe(int turnierId, bool frei, const QString &wer)
{
    const Turnier *t = findeTurnier(m_veranstaltung, turnierId);
    if (!t || pinsFrei(turnierId) == frei)
        return false;
    if (frei) {
        m_pinTurniere.insert(turnierId);
    } else {
        m_pinTurniere.remove(turnierId);
        m_scheine.clear();
    }
    protokolliere(frei ? QStringLiteral("pins_frei") : QStringLiteral("pins_gesperrt"),
                  (frei ? QSATZ("%1: PINs freigegeben von %2") : QSATZ("%1: PIN-Freigabe zurückgenommen von %2"))
                      .arg(q(t->titel), wer.trimmed()),
                  QJsonObject{{"turnierId", turnierId}, {"wer", wer.trimmed()}});
    if (!frei) // ohne PIN-Freigabe wertet niemand; die Bögen bleiben für die nächste Freigabe liegen
        for (const DigiFreigabe &f : freigaben())
            if (f.turnierId == turnierId)
                sperre(turnierId, f.rundenIndex);
    geaendert(true);
    emit statusGeaendert();
    if (frei)
        oeffneLaufendeRunden();
    return true;
}

std::vector<const Turnier *> DigiDienst::pinfreieTurniere(int wertungsrichterId) const
{
    std::vector<const Turnier *> liste;
    for (const Turnier &t : m_veranstaltung.turniere) {
        if (!pinsFrei(t.id))
            continue;
        const Turnierzustand z = turnierstand(t).zustand;
        if (z == Turnierzustand::Abgeschlossen || z == Turnierzustand::Ausgefallen)
            continue;
        // Runden können ein eigenes Wertungsgericht haben.
        const bool dabei = !wertungsrichterId || spalte(t.wertungsrichterIds, wertungsrichterId) >= 0
                           || std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) {
                                  return spalte(effektiveWertungsrichter(t, r), wertungsrichterId) >= 0;
                              });
        if (dabei)
            liste.push_back(&t);
    }
    return liste;
}

QJsonArray DigiDienst::offeneTurniere() const
{
    QJsonArray a;
    for (const Turnier *t : pinfreieTurniere()) {
        QString flaeche;
        for (const Flaeche &f : m_veranstaltung.flaechen)
            if (f.id == t->flaecheId)
                flaeche = q(f.halle.empty() ? f.kuerzel : f.kuerzel.empty() ? f.halle : f.halle + " · " + f.kuerzel);
        a.append(QJsonObject{{"id", t->id}, {"name", q(turnierTitel(*t))}, {"flaeche", flaeche}});
    }
    return a;
}

// --- Digi-App -----------------------------------------------------------------

QJsonObject DigiDienst::stelleScheinAus(int wertungsrichterId, const QString &geraet)
{
    const qint64 nun = jetzt();
    m_scheine.removeIf([nun](const auto &e) { return e->bis < nun; });
    const QString schein = zufallsToken(24);
    m_scheine.insert(schein, {wertungsrichterId, geraet, nun + 120000});
    QJsonArray turniere;
    for (const Turnier *t : pinfreieTurniere(wertungsrichterId))
        turniere.append(q(t->titel));
    const QJsonObject wr = wrJson(wertungsrichterId);
    return {{"gefunden", true}, {"schein", schein}, {"turniere", turniere},
            {"wr", QJsonObject{{"kennung", wr["kennung"]}, {"name", wr["name"]}}}};
}

int DigiDienst::Pinbremse::fehlversuch(qint64 nun, int grenze)
{
    fehler.removeIf([nun](qint64 t) { return nun - t > 60'000; });
    gueltig.removeIf([nun](const QHash<int, qint64>::iterator &x) { return nun - x.value() > 600'000; });
    fehler.append(nun);
    const int n = static_cast<int>(fehler.size());
    if (n >= grenze + gueltig.size()) {
        fehler.clear();
        gesperrtBis = nun + 30'000;
    }
    return n;
}

QJsonObject DigiDienst::fragePin(const QString &pin, const QString &geraet, const QHostAddress &von)
{
    const qint64 nun = jetzt();
    const QString adresse = von.toString();
    Pinbremse &bremse = m_pinFragen[adresse];
    if (bremse.gesperrtBis > nun)
        return {{"gefunden", false}, {"sekunden", int((bremse.gesperrtBis - nun + 999) / 1000)}};
    const QString p = pin.trimmed();
    const int wrId = p.isEmpty() || geraet.isEmpty() ? 0 : m_pins.key(p, 0);
    if (wrId && findeWertungsrichter(m_veranstaltung, wrId) && !pinfreieTurniere(wrId).empty()) {
        bremse.gueltig.insert(wrId, nun);
        return stelleScheinAus(wrId, geraet);
    }
    // Eine PIN für den anderen Saal ist kein Angriff: mehr Spielraum als bei der
    // Anmeldung, aber zu wenig zum Durchprobieren von einer Million PINs.
    bremse.fehlversuch(nun, 10);
    return {{"gefunden", false}};
}

QJsonObject DigiDienst::werteOhnePin(const QString &geraet)
{
    const int wrId = digiWertungsrichter(geraet);
    return wrId && digiFest(geraet) && bereit(wrId) ? stelleScheinAus(wrId, geraet) : QJsonObject{{"gefunden", false}};
}

bool DigiDienst::rundeFertig(int turnierId, int rundenIndex, int wertungsrichterId) const
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_veranstaltung, turnierId, rundenIndex, &t);
    if (!r)
        return false;
    const auto da = [&](int tanz) {
        const DigiBogen *b = bogen(turnierId, rundenIndex, wertungsrichterId, tanz);
        return b && b->abgesendet;
    };
    if (!istAjsRunde(*r))
        return da(-1);
    const int n = static_cast<int>(effektiveTaenze(*t, *r).size());
    for (int i = 0; i < n; ++i)
        if (!da(i))
            return false;
    return n > 0;
}

bool DigiDienst::bereit(int wertungsrichterId) const
{
    for (const Turnier *t : pinfreieTurniere(wertungsrichterId)) {
        bool freigegeben = false;
        for (const DigiFreigabe &f : m_freigaben) {
            if (f.turnierId != t->id)
                continue;
            freigegeben = true;
            if (f.passt && spalte(f.wertungsrichterIds, wertungsrichterId) >= 0 && !wertetNicht(runde(f), wertungsrichterId)
                && !rundeFertig(f.turnierId, f.rundenIndex, wertungsrichterId))
                return true;
        }
        if (!freigegeben)
            return true;
    }
    return false;
}

int DigiDienst::digiWertungsrichter(const QString &geraet) const
{
    for (auto it = m_bindungen.cbegin(); it != m_bindungen.cend(); ++it)
        if (it->geraet == geraet && findeWertungsrichter(m_veranstaltung, it.key()))
            return it.key();
    return 0;
}

QJsonObject DigiDienst::digiStand(const QString &geraet) const
{
    const int wrId = digiFest(geraet) ? digiWertungsrichter(geraet) : 0;
    const QJsonObject wr = wrId ? wrJson(wrId) : QJsonObject();
    QStringList freigaben;
    for (const DigiFreigabe &f : m_freigaben)
        freigaben << f.id + (f.passt ? QLatin1Char('+') : QLatin1Char('-'));
    return {{"turniere", offeneTurniere()},
            {"wr", wrId ? QJsonValue(QJsonObject{{"kennung", wr["kennung"]}, {"name", wr["name"]}}) : QJsonValue()},
            {"bereit", wrId && bereit(wrId)},
            {"name", m_digis.value(geraet).name},
            {"freigaben", freigaben.join(QLatin1Char(' '))}};
}

QString DigiDienst::digiText(const QString &geraet) const
{
    const Digi d = m_digis.value(geraet);
    return d.name.isEmpty() ? d.digi : d.name + QStringLiteral(" (") + d.digi + QLatin1Char(')');
}

void DigiDienst::digiZurueck(const QString &geraet)
{
    QList<Sitzung> offen;
    for (const Sitzung &s : std::as_const(m_sitzungen))
        if (s.geraet == geraet)
            offen << s;
    for (const Sitzung &s : std::as_const(offen))
        abmelden(s.token);
}

void DigiDienst::bindeDigi(const QString &geraet, const QString &digi, const QString &wer)
{
    Digi &d = m_digis[geraet];
    d.digi = digi;
    if (d.fest)
        return;
    d.fest = true;
    protokolliere(QStringLiteral("digi_gebunden"), QSATZ("Digi %1 fest an diesen Turnierrechner gebunden von %2").arg(digiText(geraet), wer.trimmed()),
                  QJsonObject{{"digi", digi}, {"name", d.name}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
}

bool DigiDienst::ordneDigiZu(const QString &geraet, const QString &digi, int wertungsrichterId, const QString &wer)
{
    if (geraet.isEmpty() || !findeWertungsrichter(m_veranstaltung, wertungsrichterId))
        return false;
    bindeDigi(geraet, digi, wer);
    m_bindungen.removeIf([&](const auto &e) { return e->geraet == geraet; });
    m_bindungen[wertungsrichterId] = Bindung{geraet, m_digis.value(geraet).name};
    protokolliere(QStringLiteral("digi_zugeordnet"), QSATZ("Digi %1 fest %2 zugeordnet von %3").arg(digiText(geraet), wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"digi", digi}, {"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::loeseDigi(const QString &geraet, const QString &grund)
{
    const auto it = m_digis.find(geraet);
    if (it == m_digis.end() || !it->fest)
        return false;
    it->fest = false;
    m_bindungen.removeIf([&](const auto &e) { return e->geraet == geraet; });
    protokolliere(QStringLiteral("digi_geloest"), QSATZ("Digi %1 nicht mehr fest an diesen Turnierrechner gebunden: %2").arg(digiText(geraet), grund.trimmed()),
                  QJsonObject{{"digi", it->digi}, {"grund", grund.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

void DigiDienst::benenneDigi(const QString &geraet, const QString &digi, const QString &name, const QString &wer)
{
    const QString neu = name.trimmed().left(40);
    Digi &d = m_digis[geraet];
    d.digi = digi;
    if (d.name == neu)
        return;
    d.name = neu;
    for (Bindung &b : m_bindungen)
        if (b.geraet == geraet)
            b.name = neu;
    protokolliere(QStringLiteral("digi_benannt"), QSATZ("Digi %1 heißt jetzt „%2“ (%3)").arg(digi, neu, wer.trimmed()),
                  QJsonObject{{"digi", digi}, {"name", neu}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
}

QString DigiDienst::geraetText(int wertungsrichterId, const QString &geraet) const
{
    const QString name = m_bindungen.value(wertungsrichterId).name;
    return name.isEmpty() ? geraet : geraet + QStringLiteral(" (") + name + QLatin1Char(')');
}

void DigiDienst::beendeSitzungenVon(int wertungsrichterId)
{
    QStringList tokens;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        if (it->wertungsrichterId == wertungsrichterId)
            tokens << it.key();
    for (const QString &token : std::as_const(tokens)) {
        m_beendet.insert(token, wertungsrichterId);
        m_sitzungen.remove(token);
    }
}

bool DigiDienst::beendeSitzung(int wertungsrichterId, const QString &wer)
{
    bool vorhanden = false;
    for (const Sitzung &s : m_sitzungen)
        vorhanden = vorhanden || s.wertungsrichterId == wertungsrichterId;
    if (!vorhanden)
        return false;
    beendeSitzungenVon(wertungsrichterId);
    protokolliere(QStringLiteral("sitzung_beendet"), QSATZ("%1: Sitzung beendet von %2").arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::erneuerePin(int wertungsrichterId, const QString &wer)
{
    if (!findeWertungsrichter(m_veranstaltung, wertungsrichterId))
        return false;
    QSet<QString> vergeben;
    for (const QString &p : std::as_const(m_pins))
        vergeben.insert(p);
    QString neu;
    do
        neu = QStringLiteral("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QLatin1Char('0'));
    while (vergeben.contains(neu));
    m_pins[wertungsrichterId] = neu;
    m_tokens[wertungsrichterId] = zufallsToken(16);
    beendeSitzungenVon(wertungsrichterId);
    protokolliere(QStringLiteral("pin_neu"), QSATZ("%1: neue PIN von %2").arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::verwirfEntwurf(int turnierId, int rundenIndex, int wertungsrichterId, const QString &begruendung,
                                const QString &wer, int tanz)
{
    if (begruendung.trimmed().isEmpty())
        return false;
    auto it = m_boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz});
    if (it == m_boegen.end() || it->second.abgesendet)
        return false;
    DigiBogen &b = it->second;
    b.revision += 1;
    b.verworfen += 1;
    b.fest.clear();
    b.gebiete.clear();
    b.punkte.clear();
    b.lifts.clear();
    b.werte.assign(b.tanz >= 0 ? 1 : b.taenze.size(), std::vector<int>(b.startnummern.size(), b.tanz >= 0 ? -1 : 0));
    b.werte2 = b.tanz >= 0 ? std::vector<std::vector<int>>(1, std::vector<int>(b.startnummern.size(), -1)) : std::vector<std::vector<int>>{};
    QJsonObject d = rundenDaten(turnierId, rundenIndex, b.freigabeId);
    d["wertungsrichterId"] = wertungsrichterId;
    d["tanz"] = tanz;
    d["revision"] = b.revision;
    d["verworfen"] = b.verworfen;
    d["wer"] = wer.trimmed();
    d["begruendung"] = begruendung.trimmed();
    protokolliere(QStringLiteral("entwurf_verworfen"), QSATZ("%1, %2: Entwurf verworfen von %3 – %4")
                      .arg(rundenText(turnierId, rundenIndex), wrText(wertungsrichterId), wer.trimmed(), begruendung.trimmed()), d);
    geaendert(true);
    emit entwurfGeaendert(turnierId, rundenIndex, wertungsrichterId, tanz);
    return true;
}

bool DigiDienst::bindeGeraet(int wertungsrichterId, const QString &name, const QString &wer, QString *fehler)
{
    for (const Sitzung &s : m_sitzungen) {
        if (s.wertungsrichterId != wertungsrichterId)
            continue;
        m_bindungen[wertungsrichterId] = Bindung{s.geraet, name.trimmed().left(80)};
        protokolliere(QStringLiteral("geraet_gebunden"), QSATZ("%1 an %2 gebunden von %3")
                          .arg(wrText(wertungsrichterId), geraetText(wertungsrichterId, s.geraet), wer.trimmed()),
                      QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"geraet", s.geraet},
                                  {"name", name.trimmed().left(80)}, {"wer", wer.trimmed()}});
        geaendert(true);
        emit statusGeaendert();
        return true;
    }
    if (fehler)
        *fehler = QSATZ("Der Wertungsrichter ist nicht angemeldet.");
    return false;
}

bool DigiDienst::loeseBindung(int wertungsrichterId, const QString &wer)
{
    if (!m_bindungen.remove(wertungsrichterId))
        return false;
    protokolliere(QStringLiteral("bindung_geloest"), QSATZ("Gerätebindung von %1 durch %2 gelöst")
                      .arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

bool DigiDienst::setzeGeraetename(int wertungsrichterId, const QString &name, const QString &wer)
{
    if (!m_bindungen.contains(wertungsrichterId))
        return false;
    m_bindungen[wertungsrichterId].name = name.trimmed().left(80);
    protokolliere(QStringLiteral("geraetename"), QSATZ("Gerätename für %1 von %2 geändert")
                      .arg(wrText(wertungsrichterId), wer.trimmed()),
                  QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"name", m_bindungen[wertungsrichterId].name},
                              {"wer", wer.trimmed()}});
    geaendert(true);
    emit statusGeaendert();
    return true;
}

DigiDienst::Antwort DigiDienst::verwaltungsAktion(const QJsonObject &anfrage)
{
    const QString aktion = anfrage["aktion"].toString();
    const int wr = anfrage["wertungsrichterId"].toInt();
    const QString wer = anfrage["wer"].toString().trimmed().left(100);
    const QString begruendung = anfrage["begruendung"].toString().trimmed().left(500);
    bool ok = false;
    QString fehler;
    if (aktion == QLatin1String("sitzung_beenden")) ok = beendeSitzung(wr, wer);
    else if (aktion == QLatin1String("neue_pin")) ok = erneuerePin(wr, wer);
    else if (aktion == QLatin1String("entwurf_verwerfen")) {
        if (begruendung.isEmpty()) return fehlerAntwort(422, "begruendung_fehlt", QSATZ("Eine Begründung ist erforderlich."));
        ok = verwirfEntwurf(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), wr, begruendung, wer,
                            anfrage["tanz"].toInt(-1));
    } else if (aktion == QLatin1String("binden")) ok = bindeGeraet(wr, anfrage["name"].toString(), wer, &fehler);
    else if (aktion == QLatin1String("loesen")) ok = loeseBindung(wr, wer);
    else if (aktion == QLatin1String("geraetename")) ok = setzeGeraetename(wr, anfrage["name"].toString(), wer);
    else if (aktion == QLatin1String("tanz_freigeben")) {
        const int tanz = anfrage["tanz"].toInt(-1);
        const QString id = tanz < 0 ? gibFrei(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), &fehler)
                                    : gibTanzFrei(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), tanz, &fehler);
        if (!id.isEmpty()) return {200, QJsonObject{{"ok", true}, {"freigabe", id}}};
    } else if (aktion == QLatin1String("pins_freigeben") || aktion == QLatin1String("pins_zuruecknehmen"))
        ok = setzePinFreigabe(anfrage["turnierId"].toInt(), aktion == QLatin1String("pins_freigeben"), wer);
    else if (aktion == QLatin1String("uhr_starten"))
        ok = starteUhr(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), anfrage["tanz"].toInt(-1), anfrage["sekunden"].toInt());
    else if (aktion == QLatin1String("uhr_stoppen")) {
        stoppeUhr(anfrage["turnierId"].toInt(), anfrage["runde"].toInt(), anfrage["tanz"].toInt(-1));
        ok = true;
    } else return fehlerAntwort(400, "aktion_unbekannt", QSATZ("Unbekannte Verwaltungsaktion."));
    if (!ok) return fehlerAntwort(404, "aktion_nicht_moeglich", fehler.isEmpty() ? QSATZ("Aktion nicht möglich.") : fehler);
    return {200, QJsonObject{{"ok", true}}};
}

QString DigiDienst::pin(int wertungsrichterId) const { return m_pins.value(wertungsrichterId); }

QString DigiDienst::anmeldeToken(int wertungsrichterId)
{
    if (!findeWertungsrichter(m_veranstaltung, wertungsrichterId))
        return {};
    QString &t = m_tokens[wertungsrichterId];
    if (t.isEmpty()) {
        t = zufallsToken(16);
        geaendert(); // gedruckte QR-Codes müssen einen Neustart überstehen
    }
    return t;
}

QJsonObject DigiDienst::wrJson(int wertungsrichterId) const
{
    const Wertungsrichter *w = findeWertungsrichter(m_veranstaltung, wertungsrichterId);
    return QJsonObject{{"id", wertungsrichterId},
                       {"kennung", w ? q(w->kennung) : QString()},
                       {"name", w ? q(w->name) : QString()},
                       {"sprache", q(w ? spracheDesWertungsrichters(m_veranstaltung, *w) : grundsprache(m_veranstaltung))}};
}

QString DigiDienst::spracheVorAnmeldung() const { return q(grundsprache(m_veranstaltung)); }

QJsonArray DigiDienst::pinListe() const
{
    std::vector<const Wertungsrichter *> liste;
    for (const Wertungsrichter &w : m_veranstaltung.wertungsrichter)
        liste.push_back(&w);
    std::stable_sort(liste.begin(), liste.end(),
                     [](const Wertungsrichter *a, const Wertungsrichter *b) { return kennungKleiner(a->kennung, b->kennung); });
    QJsonArray a;
    for (const Wertungsrichter *w : liste) {
        QJsonObject o = wrJson(w->id);
        o["pin"] = m_pins.value(w->id);
        a.append(o);
    }
    return a;
}

bool DigiDienst::starteUhr(int turnierId, int rundenIndex, int tanz, int sekunden)
{
    if (sekunden < 5 || sekunden > 600)
        return false;
    for (const DigiFreigabe &f : std::as_const(m_freigaben)) {
        if (f.turnierId != turnierId || f.rundenIndex != rundenIndex || f.tanz != tanz || !istAjs(f) || !f.passt)
            continue;
        const qint64 dauer = sekunden * qint64(1000);
        m_countdowns[{turnierId, rundenIndex, tanz}] = Countdown{jetzt() + dauer, dauer};
        emit statusGeaendert();
        return true;
    }
    return false;
}

void DigiDienst::stoppeUhr(int turnierId, int rundenIndex, int tanz)
{
    if (m_countdowns.erase({turnierId, rundenIndex, tanz}))
        emit statusGeaendert();
}

std::optional<qint64> DigiDienst::uhrRest(int turnierId, int rundenIndex, int tanz) const
{
    // Nach dem Ende bleibt „0:00“ noch stehen: Zeit zum Bestätigen.
    constexpr qint64 kNachlauf = 20000;
    const auto it = m_countdowns.find({turnierId, rundenIndex, tanz});
    if (it == m_countdowns.end() || it->second.ende - jetzt() < -kNachlauf)
        return std::nullopt;
    return it->second.ende - jetzt();
}

int DigiDienst::festStand(const DigiFreigabe &f, int tanz) const
{
    const Runde *r = runde(f);
    return 1 + kreuzvorgabe(f) + 1000 * (r ? static_cast<int>(ausgefalleneImTanz(*r, tanz).size()) : 0);
}

bool DigiDienst::leseUnterschrift(const QJsonObject &anfrage, std::vector<std::vector<int>> *ziel) const
{
    constexpr int kStriche = 200, kZahlen = 8000;
    ziel->clear();
    const QJsonArray striche = anfrage["unterschrift"].toArray();
    int zahlen = 0;
    if (striche.size() > kStriche)
        return false;
    for (const QJsonValue &v : striche) {
        const QJsonArray punkte = v.toArray();
        zahlen += static_cast<int>(punkte.size());
        if (punkte.isEmpty() || punkte.size() % 2 || zahlen > kZahlen)
            return false;
        std::vector<int> strich;
        for (int i = 0; i < punkte.size(); ++i) {
            const int x = punkte[i].toInt(-1);
            if (x < 0 || x > (i % 2 ? 300 : 1000))
                return false;
            strich.push_back(x);
        }
        ziel->push_back(std::move(strich));
    }
    return true;
}

int DigiDienst::wdsfPruefsummeDerRunde(const DigiFreigabe &f, int wertungsrichterId) const
{
    std::vector<std::pair<std::string, std::string>> texte;
    const auto name = [&](std::size_t i) { return tanzEnglisch(f.taenze[i]).toStdString(); };
    if (!istAjs(f)) {
        const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wertungsrichterId);
        if (!b || !b->abgesendet || b->werte.size() != f.taenze.size())
            return -1;
        const bool plaetze = istEndrunde(f);
        for (std::size_t i = 0; i < f.taenze.size(); ++i)
            texte.emplace_back(name(i), plaetze ? wdsfTextPlaetze(b->startnummern, b->werte[i]) : wdsfTextKreuze(b->startnummern, b->werte[i]));
        return wdsfPruefsumme(std::move(texte));
    }
    const Runde *r = runde(f);
    for (std::size_t i = 0; r && i < f.taenze.size(); ++i) {
        const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wertungsrichterId, static_cast<int>(i));
        if (!b || !b->abgesendet || b->werte.size() != 1)
            return -1;
        std::vector<std::vector<int>> spalten = b->werte;
        spalten.insert(spalten.end(), b->werte2.begin(), b->werte2.end());
        for (int nr : ausgefalleneImTanz(*r, static_cast<int>(i))) // zählen im Ergebnis nicht
            if (const int s = spalte(b->startnummern, nr); s >= 0 && s < static_cast<int>(spalten[0].size()))
                spalten[0][static_cast<std::size_t>(s)] = -1;
        texte.emplace_back(name(i), wdsfTextAjs(b->startnummern, spalten));
    }
    return r ? wdsfPruefsumme(std::move(texte)) : -1;
}

// Der Wertungsrichter erkennt einen Lift und wertet „L“ (TSO F I 6.7.2), in jeder Runde. WDSF und absolute
// Wertung kennen das nicht, bei Formationen sind es 0 Punkte in TQ (G I 17.6).
bool DigiDienst::liftErlaubt(const DigiFreigabe &f) const
{
    const Runde *r = runde(f);
    const Turnier *t = findeTurnier(m_veranstaltung, f.turnierId);
    return r && t && f.tanz < 0 && !r->einzelvortrag && regelnDesTurniers(m_veranstaltung, *t).regeln.schalter.liftVermerkDurchWr;
}

// „lifts“ der Anfrage: je Tanz die Startnummern mit L. Fehlt es (Digi-App ohne Liftwertung), bleibt der Stand am Turnierrechner.
bool DigiDienst::leseLifts(const DigiFreigabe &f, const QJsonObject &anfrage, std::vector<std::vector<int>> *lifts) const
{
    if (!liftErlaubt(f)) {
        lifts->clear();
        return true;
    }
    bool ok = true;
    if (anfrage.contains("lifts")) {
        const QJsonArray taenze = anfrage["lifts"].toArray();
        if (!taenze.isEmpty() && taenze.size() != static_cast<int>(f.taenze.size()))
            return false;
        lifts->clear();
        for (const QJsonValue &z : taenze)
            lifts->push_back(zahlenAusJson(z, &ok));
    }
    const Runde *r = runde(f);
    bool leer = true;
    for (std::size_t i = 0; i < lifts->size(); ++i) {
        std::vector<int> &z = (*lifts)[i];
        std::sort(z.begin(), z.end());
        z.erase(std::unique(z.begin(), z.end()), z.end());
        ok = ok && std::all_of(z.begin(), z.end(), [&](int nr) { return spalte(f.startnummern, nr) >= 0; });
        const std::set<int> aus = ausgefalleneImTanz(*r, static_cast<int>(i));
        std::erase_if(z, [&](int nr) { return aus.count(nr) > 0; });
        leer = leer && z.empty();
    }
    if (leer)
        lifts->clear(); // ohne Lift bleiben Protokoll und Prüfsumme, wie sie waren
    return ok;
}

int DigiDienst::fertigeTaenze(const DigiFreigabe &f, const std::vector<std::vector<int>> &werte, const std::vector<std::vector<int>> &lifts) const
{
    const Runde *r = runde(f);
    const bool endrunde = istEndrunde(f);
    const int vorgabe = kreuzvorgabe(f);
    const int n = static_cast<int>(f.startnummern.size());
    int fertig = 0, d = -1;
    for (const auto &tanz : werte) {
        ++d;
        if (endrunde) { // Plätze nur für die Paare, die diesen Tanz noch tanzen
            std::set<int> aus = r ? ausgefalleneImTanz(*r, d) : std::set<int>{};
            int mitL = 0;
            for (int nr : liftsImTanz(lifts, static_cast<std::size_t>(d)))
                mitL += aus.insert(nr).second ? 1 : 0;
            std::vector<int> plaetze;
            for (std::size_t s = 0; s < tanz.size() && s < f.startnummern.size(); ++s)
                if (!aus.count(f.startnummern[s]))
                    plaetze.push_back(tanz[s]);
            const int paare = static_cast<int>(plaetze.size());
            const std::set<int> verschieden(plaetze.begin(), plaetze.end());
            const bool jeEinmal = static_cast<int>(verschieden.size()) == paare && (paare == 0 || (*verschieden.begin() == 1 && *verschieden.rbegin() == paare));
            fertig += static_cast<int>(tanz.size()) == n && (jeEinmal || mehrereLetzte(plaetze, paare, mitL, letzterPlatz(paare, mitL, n)) > 0) ? 1 : 0;
        } else {
            const int kreuze = static_cast<int>(std::count(tanz.begin(), tanz.end(), 1));
            fertig += (vorgabe > 0 ? kreuze == vorgabe : kreuze > 0) ? 1 : 0;
        }
    }
    return fertig;
}

QJsonObject DigiDienst::status() const
{
    const qint64 nun = jetzt();
    QHash<int, const Sitzung *> jeWr;
    for (const Sitzung &s : m_sitzungen)
        jeWr.insert(s.wertungsrichterId, &s);
    const auto geraetJson = [&](int wrId) {
        QJsonObject o = wrJson(wrId);
        const Sitzung *s = jeWr.value(wrId, nullptr);
        o["angemeldet"] = s != nullptr;
        o["verbunden"] = s && s->verbunden;
        o["letzterKontakt"] = s ? QJsonValue(double(s->letzterKontakt)) : QJsonValue();
        o["sekundenSeitKontakt"] = s ? QJsonValue(double((nun - s->letzterKontakt) / 1000)) : QJsonValue();
        o["akku"] = s && s->akku >= 0 ? QJsonValue(s->akku) : QJsonValue();
        o["laedt"] = s && s->laedt >= 0 ? QJsonValue(s->laedt == 1) : QJsonValue();
        o["geraet"] = s ? s->geraet : QString();
        o["adresse"] = s ? s->adresse : QString();
        return o;
    };

    QJsonArray freigaben;
    for (const DigiFreigabe &f : m_freigaben) {
        const Turnier *t = nullptr;
        findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex, &t);
        QJsonArray wrs;
        for (int id : f.wertungsrichterIds) {
            if (wertetNicht(runde(f), id))
                continue;
            QJsonObject o = geraetJson(id);
            const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, id, f.tanz);
            if (istAjs(f)) {
                o["fertig"] = b && fehlendeAjsWerte(f, *b) == 0;
                o["fehlend"] = b ? fehlendeAjsWerte(f, *b) : static_cast<int>(f.startnummern.size()) * ajsVorgabe(f, id).werte;
                o["pruefsumme"] = b ? b->pruefsumme : QString();
                o["kurz"] = b ? kurzePruefsumme(b->pruefsumme) : QString();
            } else {
                o["fertig"] = b ? fertigeTaenze(f, b->werte, b->lifts) : 0;
                o["taenze"] = static_cast<int>(f.taenze.size());
            }
            o["abgesendet"] = b && b->abgesendet;
            o["uebernommen"] = b && b->uebernommen;
            o["wdsf"] = b ? b->wdsfPruefsumme : -1;
            o["unterschrieben"] = b && !b->unterschrift.empty();
            o["verworfen"] = b ? b->verworfen : 0;
            o["gebunden"] = m_bindungen.contains(id);
            o["geraetename"] = m_bindungen.value(id).name;
            o["warnungBestaetigt"] = b && b->abgesendet && b->warnungBestaetigt;
            wrs.append(o);
        }
        freigaben.append(QJsonObject{{"id", f.id},
                                     {"turnierId", f.turnierId},
                                     {"turnier", t ? q(turnierTitel(*t)) : QString()},
                                     {"runde", f.rundenIndex},
                                     {"rundenName", t && f.passt ? q(rundenName(*t, f.rundenIndex)) : QString()},
                                     {"art", istAjs(f) ? "ajs" : (istEndrunde(f) ? "plaetze" : "kreuze")},
                                     {"tanz", f.tanz},
                                     {"tanzName", istAjs(f) && f.tanz < static_cast<int>(f.taenze.size()) ? q(f.taenze[static_cast<std::size_t>(f.tanz)]) : QString()},
                                     {"dauer", istAjs(f) && runde(f) && f.passt ? ajsMusikdauer(*runde(f), f.tanz) : 0},
                                     {"uhrRestMs", [&] { const auto u = uhrRest(f.turnierId, f.rundenIndex, f.tanz); return u ? QJsonValue(double(*u)) : QJsonValue(); }()},
                                     {"passt", f.passt},
                                     {"wertungsrichter", wrs}});
    }
    QJsonArray alle;
    for (const QJsonValue &w : pinListe()) {
        QJsonObject o = geraetJson(w.toObject()["id"].toInt());
        alle.append(o);
    }
    return QJsonObject{{"version", kDigiSchnittstelle},
                       {"zeit", double(nun)},
                       {"freigaben", freigaben},
                       {"wertungsrichter", alle}};
}

DigiRundenstand DigiDienst::rundenstand(int turnierId, int rundenIndex) const
{
    DigiRundenstand stand;
    const Runde *r = findeRunde(m_veranstaltung, turnierId, rundenIndex);
    if (!r)
        return stand;

    QList<const DigiFreigabe *> relevante;
    for (const DigiFreigabe &f : m_freigaben)
        if (f.turnierId == turnierId && f.rundenIndex == rundenIndex && f.passt)
            relevante.append(&f);

    const Turnier *turnier = findeTurnier(m_veranstaltung, turnierId);
    if (!turnier)
        return stand;
    const int erwarteteTaenze = istAjsRunde(*r) ? static_cast<int>(effektiveTaenze(*turnier, *r).size()) : 1;
    int passendeFreigaben = 0;
    for (const DigiFreigabe *f : relevante) {
        if (istAjs(*f)) {
            ++passendeFreigaben;
            for (int wr : f->wertungsrichterIds)
                if (ajsGruppeVon(r->ajs, wr) >= 0 && !wertetNicht(r, wr)) {
                    ++stand.eingeteilt;
                    const DigiBogen *b = bogen(turnierId, rundenIndex, wr, f->tanz);
                    if (b && b->abgesendet && b->uebernommen)
                        ++stand.da;
                    if (b && b->korrektur)
                        stand.befunde << QSATZ("%1: Bogen von %2 ist zur Korrektur geöffnet.")
                                           .arg(q(f->taenze[static_cast<std::size_t>(f->tanz)]), wrText(wr));
                }
        } else {
            ++passendeFreigaben;
            for (int wr : f->wertungsrichterIds) {
                ++stand.eingeteilt;
                const DigiBogen *b = bogen(turnierId, rundenIndex, wr);
                if (b && b->abgesendet && b->uebernommen)
                    ++stand.da;
                if (b && b->warnungBestaetigt)
                    stand.befunde << QSATZ("%1: %2 statt Vorgabe (bestätigt).")
                                       .arg(wrText(wr), rundenText(turnierId, rundenIndex));
                if (b && b->korrektur)
                    stand.befunde << QSATZ("%1: Bogen ist zur Korrektur geöffnet.").arg(wrText(wr));
                if (b && b->abgesendet && !b->werte.empty())
                    if (const auto g = gebiete(*f, wr); !g.empty())
                        for (const QString &s : punktBefunde(*f, g, b->gebiete == g ? b->punkte : std::vector<std::vector<int>>{}, b->werte[0]))
                            stand.befunde << QSATZ("%1: %2").arg(wrText(wr), s);
            }
            // Lift (F I 6.7.2), auch vom Papier: ab der Mehrheit der Wertungsrichter muss disqualifiziert werden.
            for (const std::string &tanz : f->taenze)
                for (int nr : f->startnummern) {
                    const auto k = std::count_if(r->lifts.begin(), r->lifts.end(), [&](const Liftwertung &l) { return l.startnummer == nr && l.tanz == tanz; });
                    if (!k || r->einzelvortrag)
                        continue;
                    stand.befunde << (2 * k > static_cast<int>(f->wertungsrichterIds.size())
                                          ? QSATZ("%1, Nr. %2: %3 von %4 Wertungsrichtern werten Lift. Disqualifikation Pflicht (TSO F I 6.7.2).")
                                          : QSATZ("%1, Nr. %2: %3 von %4 Wertungsrichtern werten Lift."))
                                         .arg(q(tanz)).arg(nr).arg(k).arg(f->wertungsrichterIds.size());
                }
            // Lift-Verstoß (G I 17.6): die Mehrzahl der Wertungsrichter einer Gruppe gibt 0 Punkte in TQ.
            for (const Wrgruppe &g : r->wrGruppen)
                for (std::size_t s = 0; s < f->startnummern.size(); ++s) {
                    int null = 0;
                    for (int wr : g.wertungsrichterIds)
                        if (const DigiBogen *b = bogen(turnierId, rundenIndex, wr); b && b->abgesendet && b->gebiete == g.gebiete)
                            null += std::any_of(b->punkte.begin(), b->punkte.end(), [&](const auto &z) { return s < z.size() && z[s] == 0; });
                    if (2 * null > static_cast<int>(g.wertungsrichterIds.size()))
                        stand.befunde << QSATZ("Nr. %1: %2 von %3 Wertungsrichtern geben 0 Punkte in TQ (Lift). Disqualifikation prüfen (TSO G 17.6).")
                                             .arg(f->startnummern[s]).arg(null).arg(g.wertungsrichterIds.size());
                }
        }
    }
    stand.freigegeben = passendeFreigaben == erwarteteTaenze && passendeFreigaben > 0;
    stand.alleDa = stand.freigegeben && stand.eingeteilt > 0 && stand.da == stand.eingeteilt;
    return stand;
}

void DigiDienst::meldeAlleBoegenDa(int turnierId, int rundenIndex, bool weitergeleitet, const QString &grund)
{
    const DigiRundenstand s = rundenstand(turnierId, rundenIndex);
    QJsonObject d = rundenDaten(turnierId, rundenIndex, {});
    d["eingeteilt"] = s.eingeteilt;
    d["da"] = s.da;
    d["weitergeleitet"] = weitergeleitet;
    d["grund"] = grund;
    protokolliere(QStringLiteral("alle_boegen"),
                  QSATZ("%1: Alle Bögen da (%2/%3), %4")
                      .arg(rundenText(turnierId, rundenIndex)).arg(s.da).arg(s.eingeteilt)
                      .arg(weitergeleitet ? QSATZ("zur Auswertung weitergeleitet") : grund), d);
}

QJsonArray DigiDienst::rundenUebersicht() const
{
    QJsonArray a;
    for (const Turnier &t : m_veranstaltung.turniere)
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
            const Runde &r = t.runden[static_cast<std::size_t>(i)];
            QString freigabeId;
            bool passt = true;
            for (const DigiFreigabe &f : m_freigaben)
                if (f.turnierId == t.id && f.rundenIndex == i) {
                    freigabeId = f.id;
                    passt = f.passt;
                }
            QJsonObject o{{"turnierId", t.id},
                          {"turnier", q(turnierTitel(t))},
                          {"runde", i},
                          {"rundenName", q(rundenName(t, i))},
                          {"art", erfassungsartKennung(erfassungsart(r))},
                          {"paare", static_cast<int>(r.startnummern.size())},
                          {"digital", r.eingabe == Eingabeweg::Digital},
                          {"freigabe", freigabeId.isEmpty() ? QJsonValue() : QJsonValue(freigabeId)},
                          {"passt", passt},
                          {"pins", pinsFrei(t.id)}};
            // Starterbezeichnung (Schritt 8) nur, wenn sie von „Paare“ abweicht:
            // die Nutzlast für Einzel bleibt unverändert. Die Seite setzt den
            // Text über textContent ein (stammt aus einer Regeldatei).
            const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(m_veranstaltung, t));
            if (!b.standard())
                o["starter"] = q(b.mehrzahl);
            a.append(o);
        }
    return a;
}

void DigiDienst::pruefeVerbindungen()
{
    const qint64 nun = jetzt();
    bool geaendert = false;
    for (Sitzung &s : m_sitzungen) {
        const bool v = nun - s.letzterKontakt <= m_frist;
        geaendert = geaendert || v != s.verbunden;
        s.verbunden = v;
    }
    if (geaendert)
        emit statusGeaendert();
}

DigiDienst::Sitzung *DigiDienst::sitzung(const QString &token, Antwort *fehler)
{
    const auto it = m_sitzungen.find(token);
    if (it == m_sitzungen.end()) {
        *fehler = m_beendet.contains(token)
                      ? fehlerAntwort(401, "sitzung_beendet", QSATZ("Diese Sitzung wurde am Turnierrechner beendet."))
                      : m_verdraengt.contains(token)
                      ? fehlerAntwort(401, "verdraengt", QSATZ("Auf einem anderen Gerät angemeldet."))
                      : fehlerAntwort(401, "sitzung_unbekannt", QSATZ("Bitte neu anmelden."));
        return nullptr;
    }
    Sitzung &s = *it;
    s.letzterKontakt = jetzt();
    if (!s.verbunden) {
        s.verbunden = true;
        emit statusGeaendert();
    }
    return &s;
}

DigiDienst::Antwort DigiDienst::anmelden(const QJsonObject &anfrage, const QHostAddress &von)
{
    const qint64 nun = jetzt();
    const QString adresse = von.toString();
    Pinbremse &bremse = m_fehlversuche[adresse];
    if (bremse.gesperrtBis > nun) {
        Antwort a = fehlerAntwort(429, "zu_viele_versuche", QSATZ("Zu viele falsche Eingaben. Bitte kurz warten."));
        a.inhalt["sekunden"] = int((bremse.gesperrtBis - nun + 999) / 1000);
        protokolliere(QStringLiteral("anmeldung_abgewiesen"),
                      QSATZ("Anmeldeversuch von %1 während der Sperre abgewiesen").arg(adresse),
                      QJsonObject{{"adresse", adresse}, {"geraet", anfrage["geraet"].toString().left(64)}});
        return a;
    }
    const QString schein = anfrage["schein"].toString();
    const Schein ausgestellt = schein.isEmpty() ? Schein{} : m_scheine.value(schein);
    if (!schein.isEmpty() && (ausgestellt.bis < nun || !findeWertungsrichter(m_veranstaltung, ausgestellt.wertungsrichterId)))
        return fehlerAntwort(401, "schein_ungueltig", QSATZ("Bitte die PIN noch einmal eingeben."));
    // Mit Schein zählt die Kennung der App: Ein Gerät heißt überall gleich.
    const QString geraet = schein.isEmpty() ? anfrage["geraet"].toString().left(64) : ausgestellt.geraet;
    if (geraet.isEmpty())
        return fehlerAntwort(400, "geraet_fehlt", QSATZ("Gerätekennung fehlt."));

    const QString pin = anfrage["pin"].toString().trimmed();
    const QString token = anfrage["token"].toString().trimmed();
    int wrId = ausgestellt.wertungsrichterId;
    bool perToken = false;
    for (auto it = m_pins.cbegin(); it != m_pins.cend() && !wrId && !pin.isEmpty(); ++it)
        if (it.value() == pin)
            wrId = it.key();
    for (auto it = m_tokens.cbegin(); it != m_tokens.cend() && !wrId && !token.isEmpty(); ++it)
        if (it.value() == token) {
            wrId = it.key();
            perToken = true;
        }
    if (!wrId || !findeWertungsrichter(m_veranstaltung, wrId)) {
        const QString grund = perToken || !token.isEmpty() ? QStringLiteral("token_ungueltig")
                                                            : QStringLiteral("pin_falsch");
        const int versuch = bremse.fehlversuch(nun, 5);
        // Eingegebene PINs und Tokens nie ins Protokoll.
        protokolliere(QStringLiteral("anmeldung_fehlgeschlagen"),
                      QSATZ("Anmeldung abgelehnt (%1, %2. Fehlversuch) von %3, Gerät %4")
                          .arg(grund == QLatin1String("pin_falsch") ? QSATZ("PIN unbekannt") : QSATZ("QR-Code ungültig"))
                          .arg(versuch)
                          .arg(adresse, geraet),
                      QJsonObject{{"grund", grund}, {"versuch", versuch}, {"geraet", geraet}, {"adresse", adresse}});
        if (bremse.gesperrtBis > nun) {
            protokolliere(QStringLiteral("anmeldung_gesperrt"),
                          QSATZ("Adresse %1 nach %2 Fehlversuchen für 30 s gesperrt").arg(adresse).arg(versuch),
                          QJsonObject{{"adresse", adresse}, {"geraet", geraet}, {"sekunden", 30}});
        }
        return perToken || !token.isEmpty()
                   ? fehlerAntwort(401, "token_ungueltig", QSATZ("Der QR-Code ist nicht mehr gültig. Bitte PIN eingeben."))
                   : fehlerAntwort(401, "pin_falsch", QSATZ("PIN unbekannt."));
    }
    bremse.gueltig.insert(wrId, nun);

    if (const auto gebunden = m_bindungen.constFind(wrId); gebunden != m_bindungen.cend()
        && gebunden->geraet != geraet) {
        protokolliere(QStringLiteral("anmeldung_abgewiesen"),
                      QSATZ("%1: Anmeldung von gebundenem Gerät %2 abgewiesen (gebunden an %3)")
                          .arg(wrText(wrId), geraet, gebunden->geraet),
                      QJsonObject{{"wertungsrichterId", wrId}, {"geraet", geraet},
                                  {"gebundenesGeraet", gebunden->geraet}, {"grund", "gebunden"}});
        return fehlerAntwort(409, "geraet_gebunden", QSATZ("Dieser Wertungsrichter ist an ein anderes Gerät gebunden."));
    }

    // Schon auf einem anderen Gerät angemeldet? Erst nach Rückfrage verdrängen.
    QStringList bisherige;
    bool anderesGeraet = false, andererVerbunden = false;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        if (it->wertungsrichterId == wrId) {
            bisherige << it.key();
            if (it->geraet != geraet) {
                anderesGeraet = true;
                andererVerbunden = andererVerbunden || it->verbunden;
            }
        }
    if (anderesGeraet && !anfrage["ersetzen"].toBool()) {
        Antwort a = fehlerAntwort(409, "bereits_angemeldet",
                                  QSATZ("Dieser Wertungsrichter ist schon auf einem anderen Gerät angemeldet."));
        a.inhalt["wertungsrichter"] = wrJson(wrId);
        a.inhalt["andererVerbunden"] = andererVerbunden;
        return a;
    }
    for (const QString &alt : std::as_const(bisherige)) {
        const Sitzung vorher = m_sitzungen.value(alt);
        if (vorher.geraet != geraet) {
            m_verdraengt.insert(alt, wrId);
            protokolliere(QStringLiteral("verdraengt"),
                          QSATZ("%1: Gerät %2 (%3) durch Gerät %4 (%5) ersetzt")
                              .arg(wrText(wrId), vorher.geraet, vorher.adresse, geraet, adresse),
                          QJsonObject{{"wertungsrichterId", wrId},
                                      {"altesGeraet", vorher.geraet},
                                      {"alteAdresse", vorher.adresse},
                                      {"geraet", geraet},
                                      {"adresse", adresse}});
        }
        m_sitzungen.remove(alt);
    }
    if (perToken)
        m_tokens[wrId] = zufallsToken(16); // Einmal-Token verbraucht
    m_scheine.remove(schein);
    protokolliere(QStringLiteral("anmeldung"),
                  QSATZ("%1 angemeldet (%2) von %3, Gerät %4")
                      .arg(wrText(wrId), perToken ? QSATZ("QR-Code") : schein.isEmpty() ? QSATZ("PIN") : QSATZ("Digi-App"), adresse, geraet),
                  QJsonObject{{"wertungsrichterId", wrId},
                              {"weg", perToken ? "token" : schein.isEmpty() ? "pin" : "app"},
                              {"geraet", geraet},
                              {"adresse", adresse}});
    geaendert();

    Sitzung s;
    s.token = zufallsToken(32);
    s.wertungsrichterId = wrId;
    s.geraet = geraet;
    s.adresse = adresse;
    s.letzterKontakt = nun;
    m_sitzungen.insert(s.token, s);
    emit statusGeaendert();
    return {200, QJsonObject{{"version", kDigiSchnittstelle}, {"sitzung", s.token}, {"wertungsrichter", wrJson(wrId)}}};
}

DigiDienst::Antwort DigiDienst::abmelden(const QString &token)
{
    const Sitzung s = m_sitzungen.value(token);
    if (!m_sitzungen.remove(token))
        return fehlerAntwort(401, "sitzung_unbekannt", QSATZ("Bitte neu anmelden."));
    protokolliere(QStringLiteral("abmeldung"), QSATZ("%1 abgemeldet, Gerät %2").arg(wrText(s.wertungsrichterId), s.geraet),
                  QJsonObject{{"wertungsrichterId", s.wertungsrichterId}, {"geraet", s.geraet}, {"adresse", s.adresse}});
    geaendert();
    emit statusGeaendert();
    return {200, QJsonObject{{"abgemeldet", true}}};
}

DigiDienst::AjsVorgabe DigiDienst::ajsVorgabe(const DigiFreigabe &f, int wertungsrichterId) const
{
    AjsVorgabe v;
    const Runde *r = runde(f);
    if (!r || f.tanz < 0 || f.tanz >= static_cast<int>(r->ajs.tanzarten.size()))
        return v;
    v.gruppe = ajsGruppeVon(r->ajs, wertungsrichterId);
    v.solo = ajsTanzart(*r, f.tanz) == AjsTanzart::Solo;
    v.skating = ajsMitSkating(r->ajs.regeln);
    if (v.skating) {
        for (const AjsSpalte &s : ajsSpalten(r->ajs, f.tanz, v.gruppe))
            v.komponenten << q(s.kuerzel).replace(QLatin1Char('+'), QStringLiteral(" + "));
        v.werte = static_cast<int>(v.komponenten.size());
        return v;
    }
    if (r->ajs.regeln.immerZweiWerte && r->ajs.regeln.werteJeWrSolo != 2) { // Vorträge mit einem, drei, vier oder fünf Werten
        for (const AjsSpalte &s : ajsSpalten(r->ajs, f.tanz, v.gruppe))
            v.komponenten << q(s.kuerzel);
        v.werte = static_cast<int>(v.komponenten.size());
        return v;
    }
    v.werte = v.solo ? 2 : 1;
    QString komponenten = q(ajsKomponentenDerGruppe(r->ajs.regeln, v.gruppe, ajsTanzart(*r, f.tanz)));
    komponenten.remove(QStringLiteral(" (ein Wert)"));
    if (v.solo && komponenten.contains(QStringLiteral(" + ")))
        v.komponenten = komponenten.split(QStringLiteral(" + "), Qt::SkipEmptyParts);
    else if (!komponenten.isEmpty())
        v.komponenten = {komponenten};
    return v;
}

int DigiDienst::fehlendeAjsWerte(const DigiFreigabe &f, const DigiBogen &b) const
{
    const Runde *r = runde(f);
    if (!r || b.werte.size() != 1 || b.werte[0].size() != f.startnummern.size())
        return static_cast<int>(f.startnummern.size());
    const std::size_t spalten = static_cast<std::size_t>(ajsVorgabe(f, b.wertungsrichterId).werte);
    const std::set<int> aus = ausgefalleneImTanz(*r, f.tanz);
    int fehlend = 0;
    for (std::size_t i = 0; i < f.startnummern.size(); ++i) {
        if (aus.count(f.startnummern[i]))
            continue;
        const std::vector<int> w = ajsBogenwerte(b, i, spalten);
        fehlend += std::any_of(w.begin(), w.end(), [](int x) { return x < 0; });
    }
    return fehlend;
}

QStringList DigiDienst::unklareAjsWerte(const DigiFreigabe &f, int wertungsrichterId, const std::vector<int> &w1,
                                        const std::vector<std::vector<int>> &weitere) const
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex, &t);
    if (!r || !ajsMitSkating(r->ajs.regeln))
        return {};
    DigiBogen b;
    b.werte = {w1};
    b.werte2 = weitere;
    Runde probe = *r;
    const std::size_t spalten = static_cast<std::size_t>(ajsVorgabe(f, wertungsrichterId).werte);
    for (std::size_t s = 0; s < f.startnummern.size(); ++s)
        setzeAjsWerte(probe.ajs, f.tanz, f.startnummern[s], wertungsrichterId, ajsBogenwerte(b, s, spalten));
    QStringList l;
    for (const AjsUnklar &u : ajsUnklareWerte(*t, probe, wertungsrichterId, f.tanz))
        l << q(ajsUnklarText(probe.ajs, u)) + QLatin1Char('.');
    return l;
}

QString DigiDienst::pruefsummeVon(const DigiBogen &b, QJsonObject *bogenJson) const
{
    QJsonObject o{{"freigabe", b.freigabeId}, {"turnierId", b.turnierId}, {"runde", b.rundenIndex},
                  {"wertungsrichterId", b.wertungsrichterId}, {"startnummern", alsJson(b.startnummern)},
                  {"werte", alsJson(b.werte)}, {"revision", b.revision}};
    QJsonArray taenze;
    for (const auto &tanz : b.taenze)
        taenze.append(q(tanz));
    o["taenze"] = taenze;
    if (b.tanz >= 0) {
        o["tanz"] = b.tanz;
        o["werte2"] = alsJson(b.werte2);
    }
    if (bogenJson)
        *bogenJson = o;
    return QStringLiteral("sha256:")
           + QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(o).toJson(QJsonDocument::Compact),
                                                          QCryptographicHash::Sha256)
                                     .toHex());
}

bool DigiDienst::leseAjsWerte(const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                              std::vector<int> *w1, std::vector<std::vector<int>> *weitere, QString *fehler) const
{
    const Runde *r = runde(f);
    const AjsVorgabe vorgabe = ajsVorgabe(f, wertungsrichterId);
    if (!r || vorgabe.gruppe < 0) {
        *fehler = QSATZ("Wertungsrichter gehört keiner AJS-Gruppe an.");
        return false;
    }
    if (anfrage.contains("komponenten")) {
        QStringList erhalten;
        for (const QJsonValue &x : anfrage["komponenten"].toArray())
            erhalten << x.toString();
        if (erhalten != vorgabe.komponenten) {
            *fehler = QSATZ("Die angeforderten Komponenten gehören nicht zur eigenen Gruppe.");
            return false;
        }
    }
    const auto lese = [&](const QJsonValue &wert, std::vector<int> *ziel) {
        const QJsonArray zeile = wert.toArray();
        if (zeile.size() != static_cast<int>(f.startnummern.size()))
            return false;
        ziel->clear();
        for (const QJsonValue &x : zeile) {
            if (!x.isDouble() || x.toDouble() != x.toInt())
                return false;
            const int n = x.toInt();
            if (n != -1 && !pruefeAjsWert(n, r->ajs.regeln).empty())
                return false;
            ziel->push_back(n);
        }
        return true;
    };
    const QJsonArray werte = anfrage["werte"].toArray();
    if (werte.size() != 1 || !lese(werte[0], w1)) {
        *fehler = QSATZ("AJS-Bogen: Anzahl oder Werte des ersten Werts sind ungültig.");
        return false;
    }
    if (vorgabe.skating) {
        const QJsonArray zeilen = anfrage["werte2"].toArray();
        weitere->assign(static_cast<std::size_t>(vorgabe.werte - 1), {});
        bool ok = zeilen.size() == vorgabe.werte - 1;
        for (int k = 0; ok && k < zeilen.size(); ++k)
            ok = lese(zeilen[k], &(*weitere)[static_cast<std::size_t>(k)]);
        if (!ok)
            *fehler = QSATZ("AJS-Bogen: Es werden %1 Werte je Paar erwartet.").arg(vorgabe.werte);
        return ok;
    }
    if (vorgabe.werte > 2) { // je weiterem Kriterium eine Zeile
        const QJsonArray zeilen = anfrage["werte2"].toArray();
        weitere->assign(static_cast<std::size_t>(vorgabe.werte - 1), {});
        bool ok = zeilen.size() == vorgabe.werte - 1;
        for (int k = 0; ok && k < zeilen.size(); ++k)
            ok = lese(zeilen[k], &(*weitere)[static_cast<std::size_t>(k)]);
        if (!ok)
            *fehler = QSATZ("AJS-Bogen: Es werden %1 Werte je Paar erwartet.").arg(vorgabe.werte);
        return ok;
    }
    weitere->assign(1, std::vector<int>(f.startnummern.size(), -1));
    std::vector<int> *w2 = &weitere->front();
    if (!anfrage["werte2"].toArray().isEmpty()) { // die Seite schickt im Gruppentanz []
        if (!vorgabe.solo || vorgabe.werte < 2) {
            *fehler = QSATZ("Ein Gruppentanz hat keinen zweiten AJS-Wert.");
            return false;
        }
        const QJsonArray zweite = anfrage["werte2"].toArray();
        if (zweite.size() != 1 || !lese(zweite[0], w2)) {
            *fehler = QSATZ("AJS-Bogen: Anzahl oder Werte des zweiten Werts sind ungültig.");
            return false;
        }
    }
    return true;
}

QJsonObject DigiDienst::rundeFuerGeraet(const DigiFreigabe &f, int wertungsrichterId) const
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex, &t);
    QJsonObject o{{"freigabe", f.id},
                  {"turnierId", f.turnierId},
                  {"runde", f.rundenIndex},
                  {"passt", f.passt},
                  {"rundeFertig", rundeFertig(f.turnierId, f.rundenIndex, wertungsrichterId)},
                  {"startnummern", alsJson(f.startnummern)}};
    if (!f.passt || !r)
        return o;
    if (istAjs(f)) {
        const AjsVorgabe v = ajsVorgabe(f, wertungsrichterId);
        const QString name = q(f.taenze[static_cast<std::size_t>(f.tanz)]);
        // Heats der Auslosung: das Gerät zeigt nur den laufenden (Handbook 4.1).
        // Einzelvorträge (Formation) in Auftrittsfolge (WDSF CR F.7.6), eine Liste.
        QJsonArray gruppen;
        const std::vector<int> folge = r->einzelvortrag ? startfolge(*t, *r) : std::vector<int>{};
        if (folge.empty() && !r->auslosung.gruppen.empty() && auslosungPasst(*t, *r)) {
            const auto &g = r->auslosung.gruppen[std::min(static_cast<std::size_t>(f.tanz), r->auslosung.gruppen.size() - 1)];
            std::set<int> da;
            std::vector<std::vector<int>> heats;
            for (const auto &heat : g) {
                heats.emplace_back();
                for (int nr : heat)
                    if (spalte(r->startnummern, nr) >= 0 && da.insert(nr).second)
                        heats.back().push_back(nr);
                if (heats.back().empty())
                    heats.pop_back();
            }
            if (heats.empty())
                heats.emplace_back();
            for (int nr : r->startnummern) // nie ein Paar verschweigen
                if (!da.count(nr))
                    heats.back().push_back(nr);
            for (const auto &heat : heats)
                gruppen.append(alsJson(heat));
        } else {
            gruppen.append(alsJson(folge.empty() ? r->startnummern : folge));
        }
        QJsonArray ausgefallen;
        for (const Rundenausfall &a : r->ausfaelle)
            if (a.abTanz <= f.tanz)
                ausgefallen.append(a.startnummer);
        QJsonArray komponenten;
        for (const QString &x : v.komponenten)
            komponenten.append(x);
        QJsonObject aj{{"fassung", q(r->ajs.regeln.fassung)}, {"verfahren", q(r->ajs.regeln.verfahren)},
                       {"gruppe", v.gruppe}, {"komponenten", komponenten}, {"solo", v.solo}, {"werte", v.werte},
                       {"min", r->ajs.regeln.wertMin}, {"max", r->ajs.regeln.wertMax}, {"schritt", r->ajs.regeln.schritt}};
        if (v.skating) { // AJS 24: im Finale jeder Wert nur einmal, sonst so viele Kreuze je Wert
            aj["skating"] = true;
            aj["finale"] = istPlatzierungsrunde(*r);
            aj["verlangt"] = istPlatzierungsrunde(*r) ? 0 : r->zuQualifizieren;
        }
        // Volle Namen je Wert ([[{kuerzel, name}, …], …]); „nur Presentation“ gilt
        // für CP in den Gruppentänzen vor dem Finale (Handbook 4.1).
        QJsonArray namen;
        bool cp = false;
        for (const QString &x : v.komponenten) {
            QJsonArray eintrag;
            for (const QString &k : x.split(QStringLiteral(" + "), Qt::SkipEmptyParts)) {
                cp = cp || k == QLatin1String("CP");
                for (const AjsKomponentenregel &regel : r->ajs.regeln.komponenten)
                    if (q(regel.kuerzel) == k)
                        eintrag.append(QJsonObject{{"kuerzel", k}, {"name", q(regel.name)}});
            }
            namen.append(eintrag);
        }
        aj["komponentenNamen"] = namen;
        aj["nurPraesentation"] = cp && !v.solo && !istPlatzierungsrunde(*r);
        const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz);
        QJsonObject bj{{"fest", b ? alsJson(b->fest) : QJsonArray()},
                       {"wdsf", b ? b->wdsfPruefsumme : -1},
                       {"revision", b ? b->revision : 0},
                       {"werte", b ? alsJson(b->werte) : QJsonArray{QJsonValue(QJsonArray())}},
                       {"abgesendet", b && b->abgesendet},
                       {"korrektur", b && b->korrektur},
                       {"fertig", b && fehlendeAjsWerte(f, *b) == 0},
                       {"fehlend", b ? fehlendeAjsWerte(f, *b) : static_cast<int>(f.startnummern.size()) * v.werte},
                       {"pruefsumme", b ? b->pruefsumme : QString()},
                       {"kurz", b ? kurzePruefsumme(b->pruefsumme) : QString()},
                       {"verworfen", b ? b->verworfen : 0}};
        if (v.werte > 1) // bei einem Wert je Paar nähme die Prüfung eine zweite Zeile nicht an
            bj["werte2"] = b ? alsJson(b->werte2) : QJsonArray{QJsonValue(QJsonArray())};
        QJsonObject tanz{{"name", name}, {"nameEn", tanzEnglisch(f.taenze[static_cast<std::size_t>(f.tanz)])}, {"gruppen", gruppen}, {"ausgefallen", ausgefallen}};
        QJsonObject a{{"freigabe", f.id}, {"turnierId", f.turnierId}, {"runde", f.rundenIndex}, {"passt", f.passt}, {"rundeFertig", o["rundeFertig"]},
                      {"art", "ajs"}, {"tanz", f.tanz}, {"tanzName", name}, {"startnummern", alsJson(f.startnummern)},
                      {"taenze", QJsonArray{tanz}}, {"ajs", aj}, {"bogen", bj}};
        const int anzahl = static_cast<int>(f.taenze.size());
        a["taenzeGesamt"] = anzahl;
        // Unterschrift einmal je Runde: beim letzten Tanz und nach jeder Korrektur.
        a["unterschrift"] = f.tanz == anzahl - 1 || (b && b->korrektur);
        if (const auto rest = uhrRest(f.turnierId, f.rundenIndex, f.tanz))
            a["uhr"] = QJsonObject{{"restMs", double(*rest)}, {"dauerMs", double(m_countdowns.at({f.turnierId, f.rundenIndex, f.tanz}).dauer)}};
        setzeNamen(a, m_veranstaltung, *t, f.rundenIndex);
        return a;
    }
    // Freigaben je Tanz (AJS) sind oben behandelt: hier Plätze oder Kreuze.
    const bool plaetze = istPlatzierungsrunde(*r);
    setzeNamen(o, m_veranstaltung, *t, f.rundenIndex);
    o["art"] = plaetze ? "plaetze" : "kreuze";
    o["kreuzvorgabe"] = plaetze ? 0 : r->zuQualifizieren;
    if (kreuzzahlFest(f))
        o["kreuzzahlFest"] = true;
    if (!plaetze && r->begegnungen)
        o["begegnungen"] = true; // die Gruppen sind Paarungen: Ein Kreuz löst das des Gegners ab
    if (plaetze)
        o["mehrereLetzte"] = true; // Paare, die aufgehört haben zu tanzen, teilen sich den letzten Platz (WDSF 7.20, TSO F I 6.7.5)
    if (liftErlaubt(f))
        o["lift"] = true;
    if (meldetPaare(f) && !plaetze && !r->einzelvortrag)
        o["paarMelden"] = true;

    std::vector<int> sortiert = r->startnummern;
    std::sort(sortiert.begin(), sortiert.end());
    const bool mitAuslosung = !plaetze && auslosungPasst(*t, *r);
    QJsonArray taenze;
    for (std::size_t i = 0; i < f.taenze.size(); ++i) {
        QJsonArray gruppen;
        if (r->einzelvortrag) { // jeder tanzt allein: eine Liste in Startfolge statt Gruppen zu je einem Starter
            const std::vector<int> folge = startfolge(*t, *r);
            gruppen.append(alsJson(folge.size() == sortiert.size() ? folge : sortiert));
        } else if (mitAuslosung && !r->auslosung.gruppen.empty()) {
            const auto &g = r->auslosung.gruppen[std::min(i, r->auslosung.gruppen.size() - 1)];
            for (const auto &gruppe : g)
                gruppen.append(alsJson(gruppe));
        } else {
            gruppen.append(alsJson(sortiert));
        }
        QJsonArray ausgefallen;
        for (const Rundenausfall &a : r->ausfaelle)
            if (a.abTanz <= static_cast<int>(i))
                ausgefallen.append(a.startnummer);
        QJsonObject tz{{"name", q(f.taenze[i])}, {"nameEn", tanzEnglisch(f.taenze[i])}, {"gruppen", gruppen}, {"ausgefallen", ausgefallen}, {"stand", festStand(f, static_cast<int>(i))}};
        if (istSolotanz(*t, *r, static_cast<int>(i))) { // „Revised Format“ der WDSF: erst solo, dann in der Gruppe, eine Wertung
            tz["solo"] = true;
            if (const std::vector<int> folge = solofolge(*t, *r, static_cast<int>(i)); !folge.empty())
                tz["solofolge"] = alsJson(folge);
        }
        taenze.append(tz);
    }
    o["unterschrift"] = true;
    o["taenze"] = taenze;
    const std::vector<std::string> punktgebiete = gebiete(f, wertungsrichterId);
    if (punktgebiete.empty()) { // mit Punkten je Gebiet braucht niemand eine zweite Gedächtnisstütze
        o["merkpunkte"] = true;
        // Der Wertungsrichter darf Vorgemerkte auf einmal ankreuzen, auch bei der WDSF: 7.7 verbietet nur, dass sie von selbst
        // zu Kreuzen werden (Auslegung, Entscheidung des Nutzers 2027-01-01). Im Battle entscheidet jede Paarung für sich.
        if (!plaetze && !r->begegnungen)
            o["merkKreuze"] = true;
    } else {
        QJsonArray g;
        const Regelwerk &regeln = regelnDesTurniers(m_veranstaltung, *t);
        for (const std::string &k : punktgebiete)
            g.append(QJsonObject{{"kuerzel", q(k)}, {"name", q(gebietsname(k))}, {"null", nullErlaubt(k, *t, regeln)}});
        o["gebiete"] = g;
        o["punkteMax"] = kPunkteMax;
        const std::vector<int> folge = r->einzelvortrag ? startfolge(*t, *r) : std::vector<int>{};
        o["folge"] = alsJson(folge.size() == r->startnummern.size() ? folge : sortiert);
    }
    if (const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wertungsrichterId); b && b->freigabeId == f.id)
        o["bogen"] = QJsonObject{{"revision", b->revision},
                                 {"werte", alsJson(b->werte)},
                                 {"abgesendet", b->abgesendet},
                                 {"korrektur", b->korrektur},
                                 {"fest", alsJson(b->fest)},
                                 {"wdsf", b->wdsfPruefsumme},
                                 {"verworfen", b->verworfen},
                                 {"fertig", fertigeTaenze(f, b->werte, b->lifts)},
                                 {"lifts", alsJson(b->lifts)}};
    else
        o["bogen"] = QJsonValue();
    if (const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wertungsrichterId);
        b && b->freigabeId == f.id && !punktgebiete.empty() && b->gebiete == punktgebiete) {
        QJsonObject bj = o["bogen"].toObject();
        bj["punkte"] = alsJson(b->punkte);
        o["bogen"] = bj;
    }
    return o;
}

QString DigiDienst::vorgabe(int wertungsrichterId) const
{
    enum Rang { Begonnen, Korrektur, Offen, Geaendert, Erledigt, Keine };
    QString id;
    Rang bester = Keine;
    for (const DigiFreigabe &f : m_freigaben) {
        const Turnier *t = nullptr;
        const Runde *r = findeRunde(m_veranstaltung, f.turnierId, f.rundenIndex, &t);
        if (spalte(f.wertungsrichterIds, wertungsrichterId) < 0 || wertetNicht(r, wertungsrichterId))
            continue;
        const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz);
        Rang rang = Offen;
        if (b && b->abgesendet)
            rang = Erledigt;
        else if (!f.passt)
            rang = Geaendert;
        else if (b && b->revision > 0)
            rang = b->korrektur ? Korrektur : Begonnen;
        else if (r && !istAjsRunde(*r) && zettelErfasst(*t, *r, wertungsrichterId))
            rang = Erledigt; // vom Papier erfasst
        if (rang < bester || (rang == Erledigt && bester == Erledigt)) {
            bester = rang;
            id = f.id;
        }
    }
    return id;
}

DigiDienst::Antwort DigiDienst::auftrag(const QString &token, int akku, int laedt)
{
    Antwort fehler;
    Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const int wrId = s->wertungsrichterId;
    if ((akku >= 0 && akku != s->akku) || (laedt >= 0 && laedt != s->laedt)) {
        s->akku = akku >= 0 ? std::min(akku, 100) : s->akku;
        s->laedt = laedt >= 0 ? laedt : s->laedt;
        emit statusGeaendert();
    }
    QJsonArray runden;
    for (const DigiFreigabe &f : m_freigaben)
        if (spalte(f.wertungsrichterIds, wrId) >= 0 && !wertetNicht(runde(f), wrId)) {
            QJsonObject r = rundeFuerGeraet(f, wrId);
            // Stammt der Stand von diesem Gerät? Sonst hat ein anderes weitergewertet
            // (Tausch), und dessen Stand geht älteren Eingaben von hier vor.
            if (const DigiBogen *b = bogen(f.turnierId, f.rundenIndex, wrId, f.tanz); b && r["bogen"].isObject()) {
                QJsonObject o = r["bogen"].toObject();
                o["eigen"] = b->geraet == s->geraet;
                r["bogen"] = o;
            }
            runden.append(r);
        }
    // WDSF 7.23: Prüfsummen aller abgegebenen Runden, auch nach einem Gerätetausch und nach dem Ende der Freigabe.
    std::map<std::pair<int, int>, int> summen;
    for (const auto &[schluessel, b] : m_boegen)
        if (b.wertungsrichterId == wrId && b.abgesendet && b.wdsfPruefsumme >= 0)
            summen[{b.turnierId, b.rundenIndex}] = b.wdsfPruefsumme;
    QJsonArray pruefsummen;
    for (const auto &[ort, zahl] : summen) {
        const Turnier *t = findeTurnier(m_veranstaltung, ort.first);
        if (!t || ort.second < 0 || static_cast<std::size_t>(ort.second) >= t->runden.size())
            continue;
        QJsonObject o{{"turnierId", ort.first}, {"runde", ort.second}, {"zahl", zahl}};
        setzeNamen(o, m_veranstaltung, *t, ort.second);
        pruefsummen.append(o);
    }
    return {200, QJsonObject{{"version", kDigiSchnittstelle},
                             {"pruefsummen", pruefsummen},
                             {"wertungsrichter", wrJson(wrId)},
                             {"veranstaltung", q(m_veranstaltung.titel)},
                             {"veranstaltungskennung", q(m_veranstaltung.kennung.empty() ? m_veranstaltung.datumVon : m_veranstaltung.kennung)}, // unterscheidet liegen gebliebene Bögen früherer Turniere
                             {"vorgabe", vorgabe(wrId)}, // nur diese Runde zeigt das Gerät; die übrigen braucht es zum Nachsenden und für die Prüfsumme
                             {"runden", runden}}};
}

std::vector<std::string> DigiDienst::gebiete(const DigiFreigabe &f, int wertungsrichterId) const
{
    const Runde *r = runde(f);
    return r && f.taenze.size() == 1 ? wertungsgebiete(*r, wertungsrichterId) : std::vector<std::string>{};
}

bool DigiDienst::lesePunkte(const DigiFreigabe &f, const QJsonObject &anfrage, const std::vector<std::string> &gebiete,
                            std::vector<std::vector<int>> *punkte) const
{
    punkte->clear();
    // Vor einer neuen Losung der WR-Gruppen erfasst: andere Gebiete, die Punkte gelten nicht mehr.
    const QJsonArray namen = anfrage["gebiete"].toArray();
    std::vector<std::string> erfasst;
    for (const QJsonValue &n : namen)
        erfasst.push_back(n.toString().toStdString());
    if (gebiete.empty() || erfasst != gebiete)
        return true;
    bool ok = true;
    for (const QJsonValue &z : anfrage["punkte"].toArray())
        punkte->push_back(zahlenAusJson(z, &ok));
    if (punkte->empty())
        return ok;
    const Turnier *t = findeTurnier(m_veranstaltung, f.turnierId);
    std::vector<bool> null;
    for (const std::string &g : gebiete)
        null.push_back(t && nullErlaubt(g, *t, regelnDesTurniers(m_veranstaltung, *t)));
    return ok && punkteGueltig(*punkte, null, static_cast<int>(f.startnummern.size()));
}

QStringList DigiDienst::punktBefunde(const DigiFreigabe &f, const std::vector<std::string> &gebiete,
                                     const std::vector<std::vector<int>> &punkte, const std::vector<int> &werte) const
{
    QStringList l;
    if (gebiete.empty())
        return l;
    const Runde *r = runde(f);
    for (const std::string &s : pruefePunktzettel(f.startnummern, r ? ausgefalleneImTanz(*r, 0) : std::set<int>{}, punkte, werte, istEndrunde(f)))
        l << q(s);
    return l;
}

bool DigiDienst::leseWerte(const DigiFreigabe &f, const QJsonObject &anfrage, std::vector<std::vector<int>> *werte,
                           QString *fehler) const
{
    const QJsonArray taenze = anfrage["werte"].toArray();
    const int n = static_cast<int>(f.startnummern.size());
    const bool endrunde = istEndrunde(f);
    if (taenze.size() != static_cast<int>(f.taenze.size())) {
        *fehler = QSATZ("Anzahl der Tänze passt nicht.");
        return false;
    }
    werte->clear();
    for (const QJsonValue &tv : taenze) {
        const QJsonArray zeile = tv.toArray();
        if (zeile.size() != n) {
            *fehler = starterSatz(m_veranstaltung, findeTurnier(m_veranstaltung, f.turnierId),
                                  QSATZ("Anzahl der Paare passt nicht."));
            return false;
        }
        std::vector<int> z;
        for (const QJsonValue &w : zeile) {
            const int x = w.toInt(-1);
            if (!w.isDouble() || x < 0 || x > (endrunde ? n : 1)) {
                *fehler = QSATZ("Ungültiger Wert.");
                return false;
            }
            z.push_back(x);
        }
        werte->push_back(std::move(z));
    }
    return true;
}

DigiDienst::Antwort DigiDienst::oeffneFilmVon(const QString &token, const QJsonObject &anfrage)
{
    Antwort fehler;
    const Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const int wrId = s->wertungsrichterId;
    const QByteArray film = QByteArray::fromBase64(anfrage["film"].toString().toLatin1(), QByteArray::Base64UrlEncoding);
    const QByteArray kennung = filmKennungAus(film);
    if (kennung.isEmpty())
        return fehlerAntwort(422, "film_ungueltig", QSATZ("Der QR-Film ist beschädigt. Bitte noch einmal scannen."));
    // Meist ist die Sitzung des alten Geräts gerade durch diese Anmeldung verdrängt worden.
    QString alte;
    int von = 0;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend() && !von; ++it)
        if (filmKennung(it.key()) == kennung) {
            alte = it.key();
            von = it->wertungsrichterId;
        }
    for (const auto *liste : {&m_verdraengt, &m_beendet})
        for (auto it = liste->cbegin(); it != liste->cend() && !von; ++it)
            if (filmKennung(it.key()) == kennung) {
                alte = it.key();
                von = it.value();
            }
    if (!von)
        return fehlerAntwort(404, "film_unbekannt", QSATZ("Der QR-Film gehört nicht zu diesem Turnierrechner."));
    if (von != wrId) {
        protokolliere(QStringLiteral("film_abgewiesen"), QSATZ("%1: QR-Film von %2 abgewiesen").arg(wrText(wrId), wrText(von)),
                      QJsonObject{{"wertungsrichterId", wrId}, {"filmVon", von}, {"geraet", s->geraet}});
        return fehlerAntwort(403, "film_fremd", QSATZ("Der QR-Film gehört einem anderen Wertungsrichter."));
    }
    const std::optional<QJsonObject> inhalt = oeffneFilm(film, alte);
    if (!inhalt)
        return fehlerAntwort(422, "film_ungueltig", QSATZ("Der QR-Film ist beschädigt. Bitte noch einmal scannen."));
    const int boegen = static_cast<int>((*inhalt)["boegen"].toArray().size());
    protokolliere(QStringLiteral("film"), QSATZ("%1: QR-Film mit %2 Bögen auf Gerät %3 gelesen").arg(wrText(wrId)).arg(boegen).arg(s->geraet),
                  QJsonObject{{"wertungsrichterId", wrId}, {"boegen", boegen}, {"geraet", s->geraet}});
    return {200, QJsonObject{{"inhalt", *inhalt}}};
}

DigiDienst::Antwort DigiDienst::speichereEntwurf(const QString &token, const QString &freigabeId,
                                                 const QJsonObject &anfrage)
{
    // Gleiche Prüfungen wie beim Absenden, aber ohne Vollständigkeitsprüfung
    // und ohne Sperre; ältere Revisionen werden ignoriert.
    QJsonObject a = anfrage;
    a["_entwurf"] = true;
    return sendeAb(token, freigabeId, a);
}

// R4-WT-2: Abgabe von vor der Freigabe zur Korrektur (die Quittung ging verloren). „abgesendet“ kennt auch ein älteres
// Programm am Gerät: Es sendet nicht weiter und öffnet den Bogen beim nächsten Abgleich.
static bool alteAbgabe(const DigiBogen *b, int revision, bool nurEntwurf)
{
    return b && !nurEntwurf && b->korrektur && revision < b->revision;
}

DigiDienst::Antwort DigiDienst::sendeAbAjs(Sitzung &s, const DigiFreigabe &f, const QJsonObject &anfrage, bool nurEntwurf)
{
    std::vector<int> w1;
    std::vector<std::vector<int>> weitere; // AJS 3.0 eine Zeile, AJS 24 keine bis drei, Vorträge bis zu vier
    QString text;
    if (!leseAjsWerte(f, s.wertungsrichterId, anfrage, &w1, &weitere, &text))
        return fehlerAntwort(422, "werte_ungueltig", text);
    const int tanz = f.tanz;
    const Schluessel schluessel{f.turnierId, f.rundenIndex, s.wertungsrichterId, tanz};
    auto it = m_boegen.find(schluessel);
    const int revision = anfrage["revision"].toInt();
    if (it != m_boegen.end() && it->second.abgesendet) {
        if (!nurEntwurf && it->second.werte.size() == 1 && it->second.werte[0] == w1 && it->second.werte2 == weitere)
            return {200, QJsonObject{{"abgesendet", true}, {"wiederholt", true}, {"revision", it->second.revision},
                                     {"pruefsumme", it->second.pruefsumme}, {"kurz", kurzePruefsumme(it->second.pruefsumme)},
                                     {"wdsf", it->second.wdsfPruefsumme}}};
        return fehlerAntwort(409, "abgesendet", QSATZ("Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner."));
    }
    if (nurEntwurf && it != m_boegen.end() && revision <= it->second.revision)
        return {200, QJsonObject{{"revision", it->second.revision}, {"veraltet", true}}};
    if (it != m_boegen.end() && anfrage.contains("verworfen") && anfrage["verworfen"].toInt() < it->second.verworfen)
        return fehlerAntwort(409, "entwurf_verworfen", QSATZ("Der Entwurf wurde am Turnierrechner verworfen."));
    if (alteAbgabe(it == m_boegen.end() ? nullptr : &it->second, revision, nurEntwurf))
        return fehlerAntwort(409, "abgesendet", QSATZ("Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner."));
    bool gueltig = true;
    std::vector<int> fest = zahlenAusJson(anfrage["fest"], &gueltig);
    std::vector<std::vector<int>> unterschrift;
    if (!gueltig || (!fest.empty() && fest.size() != f.startnummern.size()) || !leseUnterschrift(anfrage, &unterschrift))
        return fehlerAntwort(422, "werte_ungueltig", QSATZ("Bestätigung oder Unterschrift ist ungültig."));
    // AJS 24: Bestätigt heißt dort nur „gewertet“. Die Werte des Tanzes stehen zueinander, deshalb bleiben sie bis zum Absenden änderbar.
    const bool aenderbar = ajsVorgabe(f, s.wertungsrichterId).skating;
    if (!aenderbar && it != m_boegen.end() && it->second.fest.size() == f.startnummern.size() && it->second.werte.size() == 1
        && it->second.werte2.size() == weitere.size()) {
        const DigiBogen &alt = it->second;
        fest.resize(f.startnummern.size());
        for (std::size_t i = 0; i < fest.size(); ++i) {
            if (!alt.fest[i])
                continue;
            if (alt.werte[0][i] != w1[i] || std::any_of(weitere.begin(), weitere.end(), [&, k = std::size_t(0)](const std::vector<int> &z) mutable {
                    const std::vector<int> &vorher = alt.werte2[k++];
                    return i >= vorher.size() || i >= z.size() || vorher[i] != z[i];
                }))
                return fehlerAntwort(409, "tanz_bestaetigt", QSATZ("Bestätigte Wertungen sind fest. Änderungen nur nach Freigabe am Turnierrechner."));
            fest[i] = 1;
        }
    }
    if (!nurEntwurf) {
        const Runde *r = runde(f);
        DigiBogen probe;
        if (it != m_boegen.end())
            probe = it->second;
        probe.startnummern = f.startnummern;
        probe.werte = {w1};
        probe.werte2 = weitere;
        probe.wertungsrichterId = s.wertungsrichterId;
        const int fehlend = fehlendeAjsWerte(f, probe);
        if (fehlend > 0) {
            QJsonArray meldungen;
            meldungen.append(QSATZ("%1 Werte fehlen.").arg(fehlend));
            DigiDienst::Antwort a = fehlerAntwort(422, "unvollstaendig", QSATZ("Der AJS-Bogen ist noch nicht vollständig."));
            a.inhalt["meldungen"] = meldungen;
            return a;
        }
        if (const QStringList unklar = unklareAjsWerte(f, s.wertungsrichterId, w1, weitere); !unklar.isEmpty()) {
            DigiDienst::Antwort a = fehlerAntwort(422, "unklar", unklar.front());
            a.inhalt["meldungen"] = QJsonArray::fromStringList(unklar);
            return a;
        }
        if (r && it != m_boegen.end() && it->second.abgesendet == false && ajsBogenStehtImModell(*r, it->second))
            return fehlerAntwort(409, "runde_geaendert", QSATZ("Die Wertung wurde am Turnierrechner bereits manuell erfasst."));
        if (pruefeAbgabe) {
            const QString grund = pruefeAbgabe(f, s.wertungsrichterId);
            if (!grund.isEmpty())
                return fehlerAntwort(409, "runde_geaendert", grund);
        }
    }
    if (it == m_boegen.end())
        it = m_boegen.emplace(schluessel, DigiBogen{}).first;
    DigiBogen &b = it->second;
    const DigiBogen vorher = b;
    b.freigabeId = f.id;
    b.turnierId = f.turnierId;
    b.rundenIndex = f.rundenIndex;
    b.wertungsrichterId = s.wertungsrichterId;
    b.startnummern = f.startnummern;
    b.taenze = f.taenze;
    b.tanz = tanz;
    b.ajsAbdruck = f.ajsAbdruck;
    b.werte = {w1};
    b.werte2 = weitere;
    b.fest = fest;
    b.revision = std::max(b.revision, revision);
    b.zeitpunkt = jetzt();
    b.geraet = s.geraet;
    if (nurEntwurf) {
        protokolliere(QStringLiteral("entwurf"), QSATZ("%1, %2: AJS-Entwurf Rev. %3").arg(rundenText(f.turnierId, f.rundenIndex), wrText(s.wertungsrichterId)).arg(b.revision),
                      rundenDaten(f.turnierId, f.rundenIndex, f.id));
        geaendert();
        emit entwurfGeaendert(b.turnierId, b.rundenIndex, b.wertungsrichterId, tanz);
        return {200, QJsonObject{{"revision", b.revision}, {"fertig", fehlendeAjsWerte(f, b) == 0}, {"fehlend", fehlendeAjsWerte(f, b)}}};
    }
    b.abgesendet = true;
    const bool korrektur = b.korrektur;
    b.korrektur = false;
    b.unterschrift = unterschrift;
    const int wdsf = wdsfPruefsummeDerRunde(f, s.wertungsrichterId);
    for (auto &[k, bogen] : m_boegen)
        if (bogen.turnierId == f.turnierId && bogen.rundenIndex == f.rundenIndex && bogen.wertungsrichterId == s.wertungsrichterId)
            bogen.wdsfPruefsumme = wdsf; // Prüfsumme der ganzen Runde
    QJsonObject bogenJson;
    b.pruefsumme = pruefsummeVon(b, &bogenJson);
    if (!sichereAbgabe(b, vorher))
        return fehlerAntwort(503, "nicht_gespeichert", QSATZ("Der Turnierrechner kann die Wertung nicht speichern."));
    QJsonObject d = rundenDaten(f.turnierId, f.rundenIndex, f.id);
    d["wertungsrichterId"] = s.wertungsrichterId;
    d["tanz"] = tanz;
    d["bogen"] = bogenJson;
    d["pruefsumme"] = b.pruefsumme;
    d["kurz"] = kurzePruefsumme(b.pruefsumme); // die der WDSF steht nur verschlüsselt in der Ablage
    d["unterschrieben"] = !b.unterschrift.empty();
    protokolliere(korrektur ? QStringLiteral("ajs_korrektur") : QStringLiteral("ajs_absendung"),
                  QSATZ("%1, %2: AJS-Bogen für Tanz %3 Rev. %4 – Prüfsumme %5")
                      .arg(rundenText(f.turnierId, f.rundenIndex), wrText(s.wertungsrichterId)).arg(tanz + 1).arg(b.revision)
                      .arg(kurzePruefsumme(b.pruefsumme)), d);
    m_handstand.erase({b.turnierId, b.rundenIndex, b.wertungsrichterId, tanz});
    trageBogenEin(m_veranstaltung, b);
    emit bogenAbgesendet(b.turnierId, b.rundenIndex, b.wertungsrichterId, tanz);
    emit statusGeaendert();
    return {200, QJsonObject{{"abgesendet", true}, {"revision", b.revision}, {"fertig", true},
                             {"pruefsumme", b.pruefsumme}, {"kurz", kurzePruefsumme(b.pruefsumme)},
                             {"wdsf", b.wdsfPruefsumme}}};
}

DigiDienst::Antwort DigiDienst::sendeAb(const QString &token, const QString &freigabeId, const QJsonObject &anfrage)
{
    const bool nurEntwurf = anfrage["_entwurf"].toBool(); // nur intern über speichereEntwurf gesetzt
    Antwort fehler;
    Sitzung *s = sitzung(token, &fehler);
    if (!s)
        return fehler;
    const int wrId = s->wertungsrichterId;
    const DigiFreigabe *f = freigabe(freigabeId);
    if (!f)
        return fehlerAntwort(404, "freigabe_unbekannt", QSATZ("Die Runde ist nicht (mehr) zur Wertung freigegeben."));
    if (spalte(f->wertungsrichterIds, wrId) < 0 || wertetNicht(runde(*f), wrId))
        return fehlerAntwort(403, "nicht_eingeteilt", QSATZ("Sie sind für diese Runde nicht eingeteilt."));
    if (anfrage.contains("wertungsrichterId") && anfrage["wertungsrichterId"].toInt() != wrId)
        return fehlerAntwort(403, "fremde_spalte", QSATZ("Es kann nur die eigene Wertung abgegeben werden."));
    if (!f->passt)
        return fehlerAntwort(409, "runde_geaendert", QSATZ("Die Runde wurde am Turnierrechner geändert."));
    if (istAjs(*f))
        return sendeAbAjs(*s, *f, anfrage, nurEntwurf);

    std::vector<std::vector<int>> werte;
    QString text;
    if (!leseWerte(*f, anfrage, &werte, &text))
        return fehlerAntwort(422, "werte_ungueltig", text);
    const std::vector<std::string> punktgebiete = gebiete(*f, wrId);
    std::vector<std::vector<int>> punkte;
    if (!lesePunkte(*f, anfrage, punktgebiete, &punkte))
        return fehlerAntwort(422, "werte_ungueltig", QSATZ("Ungültiger Wert."));
    const Schluessel schluessel{f->turnierId, f->rundenIndex, wrId, -1};
    auto it = m_boegen.find(schluessel);
    std::vector<std::vector<int>> lifts = it != m_boegen.end() ? it->second.lifts : std::vector<std::vector<int>>{};
    if (!leseLifts(*f, anfrage, &lifts))
        return fehlerAntwort(422, "werte_ungueltig", QSATZ("Ungültiger Wert."));
    // „L“ steht an der Stelle des Kreuzes (F I 6.7.2: „so gibt er in seiner Wertung ein L“).
    for (std::size_t i = 0; i < werte.size(); ++i)
        for (int nr : liftsImTanz(lifts, i))
            if (const int s = spalte(f->startnummern, nr); s >= 0)
                werte[i][static_cast<std::size_t>(s)] = 0;
    // Endrunde: Wer den Tanz nicht mehr tanzt (F I 6.7.5) oder ein „L“ hat (6.7.2), bekommt keinen Platz; die übrigen teilen sich 1 bis n.
    std::vector<int> paareImTanz(werte.size(), static_cast<int>(f->startnummern.size()));
    if (istEndrunde(*f))
        if (const Runde *lr = runde(*f))
            for (std::size_t i = 0; i < werte.size(); ++i) {
                std::set<int> ohne = ausgefalleneImTanz(*lr, static_cast<int>(i));
                for (int nr : liftsImTanz(lifts, i))
                    ohne.insert(nr);
                for (int nr : ohne)
                    if (const int s = spalte(f->startnummern, nr); s >= 0) {
                        werte[i][static_cast<std::size_t>(s)] = 0;
                        --paareImTanz[i];
                    }
            }

    if (it != m_boegen.end() && it->second.abgesendet) {
        if (!nurEntwurf && it->second.werte == werte && it->second.lifts == lifts)
            return {200, QJsonObject{{"abgesendet", true}, {"wiederholt", true}, {"revision", it->second.revision},
                                     {"wdsf", it->second.wdsfPruefsumme}}};
        return fehlerAntwort(409, "abgesendet",
                             QSATZ("Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner."));
    }
    const int revision = anfrage["revision"].toInt();
    if (nurEntwurf && it != m_boegen.end() && revision <= it->second.revision)
        return {200, QJsonObject{{"revision", it->second.revision}, {"veraltet", true}}};

    if (it != m_boegen.end() && anfrage.contains("verworfen") && anfrage["verworfen"].toInt() < it->second.verworfen)
        return fehlerAntwort(409, "entwurf_verworfen", QSATZ("Der Entwurf wurde am Turnierrechner verworfen."));
    if (alteAbgabe(it == m_boegen.end() ? nullptr : &it->second, revision, nurEntwurf))
        return fehlerAntwort(409, "abgesendet", QSATZ("Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner."));
    bool gueltig = true;
    std::vector<int> fest = zahlenAusJson(anfrage["fest"], &gueltig);
    std::vector<std::vector<int>> unterschrift;
    if (!gueltig || (!fest.empty() && fest.size() != f->taenze.size()) || !leseUnterschrift(anfrage, &unterschrift))
        return fehlerAntwort(422, "werte_ungueltig", QSATZ("Bestätigung oder Unterschrift ist ungültig."));
    if (it != m_boegen.end() && it->second.freigabeId == f->id && it->second.fest.size() == f->taenze.size()
        && it->second.werte.size() == werte.size()) {
        const DigiBogen &alt = it->second;
        fest.resize(f->taenze.size());
        for (std::size_t i = 0; i < fest.size(); ++i) {
            if (!alt.fest[i] || alt.fest[i] != festStand(*f, static_cast<int>(i)))
                continue; // offen, oder Vorgabe/Ausfälle haben sich seither geändert
            if (alt.werte[i] != werte[i] || liftsImTanz(alt.lifts, i) != liftsImTanz(lifts, i) || (!punkte.empty() && alt.gebiete == punktgebiete && alt.punkte != punkte))
                return fehlerAntwort(409, "tanz_bestaetigt", QSATZ("Bestätigte Wertungen sind fest. Änderungen nur nach Freigabe am Turnierrechner."));
            fest[i] = alt.fest[i];
        }
    }

    // Battle: In jeder Paarung bekommt nur einer das Kreuz. Geräte ohne diese Regel dürfen so weder bestätigen noch absenden.
    QJsonArray beide;
    const Turnier *bt = nullptr;
    if (const Runde *br = findeRunde(m_veranstaltung, f->turnierId, f->rundenIndex, &bt); br && br->begegnungen && !istEndrunde(*f) && !br->auslosung.gruppen.empty())
        for (std::size_t i = 0; i < werte.size(); ++i) {
            const std::set<int> weg = ausgefalleneImTanz(*br, static_cast<int>(i));
            for (const std::vector<int> &p : br->auslosung.gruppen[std::min(i, br->auslosung.gruppen.size() - 1)]) {
                int kreuze = 0;
                for (int nr : p)
                    if (const int s = spalte(f->startnummern, nr); s >= 0 && !weg.count(nr))
                        kreuze += werte[i][static_cast<std::size_t>(s)] == 1;
                if (kreuze > 1) {
                    beide.append(QSATZ("Nr. %1 gegen Nr. %2: nur einer bekommt das Kreuz.").arg(p.front()).arg(p.back()));
                    if (i < fest.size())
                        fest[i] = 0;
                }
            }
        }
    if (!nurEntwurf && !beide.isEmpty()) {
        Antwort a = fehlerAntwort(422, "kreuzzahl", QSATZ("In jeder Begegnung bekommt genau einer das Kreuz."));
        a.inhalt["meldungen"] = beide;
        return a;
    }

    bool warnung = false;
    if (!nurEntwurf) {
        QJsonArray meldungen;
        const int vorgabe = kreuzvorgabe(*f);
        bool plaetzeFalsch = false;
        for (std::size_t i = 0; i < werte.size(); ++i) {
            const QString tanz = q(f->taenze[i]);
            const int n = paareImTanz[i];
            if (istEndrunde(*f)) {
                // Haben mehrere aufgehört zu tanzen, bekommen sie alle den letzten Platz, die übrigen 1 bis n ohne Lücke (WDSF 7.20, TSO F I 6.7.5).
                // Gerechnet wird erst, wenn die Turnierleitung den Ausfall einträgt.
                const int mitL = static_cast<int>(liftsImTanz(lifts, i).size()); // ohne Ausgefallene, siehe leseLifts()
                const int letzter = letzterPlatz(n, mitL, static_cast<int>(f->startnummern.size()));
                if (const int k = mehrereLetzte(werte[i], n, mitL, letzter); k > 0) {
                    meldungen.append((mitL > 0 ? QSATZ("%1: Platz %2 für %3 Paare, Lift mitgezählt: ohne Lift nur, wer aufgehört hat zu tanzen.")
                                               : QSATZ("%1: Platz %2 für %3 Paare, die aufgehört haben zu tanzen.")).arg(tanz).arg(letzter).arg(k));
                    continue;
                }
                const int hinten = mitL > 0 ? static_cast<int>(std::count(werte[i].begin(), werte[i].end(), letzter)) : 0;
                const auto vorher = meldungen.size();
                for (int x : werte[i])
                    if (x > n && x != letzter)
                        meldungen.append(QSATZ("%1: Platz %2 gibt es nicht, nur 1 bis %3.").arg(tanz).arg(x).arg(n));
                for (int platz = 1; platz <= n; ++platz) {
                    const auto k = std::count(werte[i].begin(), werte[i].end(), platz);
                    if (k > 1 || (k == 0 && platz <= std::max(1, n - hinten)))
                        meldungen.append(k == 0 ? QSATZ("%1: Platz %2 fehlt.").arg(tanz).arg(platz)
                                                : QSATZ("%1: Platz %2 ist %3-mal vergeben.").arg(tanz).arg(platz).arg(k));
                }
                plaetzeFalsch = plaetzeFalsch || meldungen.size() > vorher;
            } else if (vorgabe > 0) {
                const auto k = std::count(werte[i].begin(), werte[i].end(), 1);
                if (k != vorgabe)
                    meldungen.append(QSATZ("%1: %2 statt %3 Kreuze.").arg(tanz).arg(k).arg(vorgabe));
            }
        }
        if (plaetzeFalsch) {
            Antwort a = fehlerAntwort(422, "plaetze", QSATZ("Jeder Platz muss je Tanz genau einmal vergeben sein."));
            a.inhalt["meldungen"] = meldungen;
            return a;
        }
        if (!meldungen.isEmpty() && kreuzzahlFest(*f)) {
            Antwort a = fehlerAntwort(422, "kreuzzahl", QSATZ("Bei diesem Turnier muss die Kreuzzahl genau stimmen."));
            a.inhalt["meldungen"] = meldungen;
            return a;
        }
        // DTV-Zertifizierung 1.9.2: Kreuze (Plätze) gegen die Summen über die Wertungsgebiete.
        const bool kreuzzahl = !meldungen.isEmpty();
        // Digi-Apps ohne Punkteingabe schicken „gebiete“ nicht mit: Den Hinweis bekommt dann nur die Turnierleitung (rundenstand).
        if (anfrage.contains("gebiete"))
            for (const QString &s : punktBefunde(*f, punktgebiete, punkte, werte[0]))
                meldungen.append(s);
        // Wer schon nicht angetreten ist, kann kein Kreuz bekommen haben: verrutscht oder verzählt. Fällt ein Paar erst später
        // aus, bleibt der Zettel, wie er abgegeben ist.
        bool nichtDa = false;
        if (const Runde *kr = istEndrunde(*f) ? nullptr : runde(*f))
            for (const Rundenausfall &a : kr->ausfaelle)
                if (const int s = spalte(f->startnummern, a.startnummer); a.art != Ausfallart::Disqualifikation && a.abTanz <= 0 && s >= 0)
                    if (const auto k = std::count_if(werte.begin(), werte.end(), [s](const std::vector<int> &z) { return z[static_cast<std::size_t>(s)] == 1; }); k > 0) {
                        meldungen.append(k == 1 ? QSATZ("Nr. %1 tanzt in dieser Runde nicht. Das Kreuz dafür zählt im Ergebnis nicht.").arg(a.startnummer)
                                                : QSATZ("Nr. %1 tanzt in dieser Runde nicht. %2 Kreuze dafür zählen im Ergebnis nicht.").arg(a.startnummer).arg(k));
                        nichtDa = true;
                    }
        if (!meldungen.isEmpty() && !anfrage["bestaetigt"].toBool()) {
            Antwort a = fehlerAntwort(409, "warnung", kreuzzahl && istEndrunde(*f) ? QSATZ("Mehrere Paare auf dem letzten Platz.")
                                                      : kreuzzahl ? QSATZ("Kreuzzahl weicht von der Vorgabe ab.")
                                                      : nichtDa ? QSATZ("Kreuz für ein Paar, das nicht tanzt.")
                                                                : QSATZ("Die Wertung passt nicht zu den Punkten."));
            a.inhalt["warnungen"] = meldungen;
            return a;
        }
        warnung = !meldungen.isEmpty();
    }

    if (!nurEntwurf && pruefeAbgabe) {
        const QString grund = pruefeAbgabe(*f, wrId);
        if (!grund.isEmpty())
            return fehlerAntwort(409, "runde_geaendert", grund);
    }
    if (it == m_boegen.end())
        it = m_boegen.emplace(schluessel, DigiBogen{}).first;
    DigiBogen &b = it->second;
    const bool gleicheForm = b.freigabeId == f->id && b.werte.size() == f->taenze.size()
                             && std::all_of(b.werte.begin(), b.werte.end(), [&](const std::vector<int> &z) {
                                    return z.size() == f->startnummern.size();
                                });
    const int fertigVorher = gleicheForm ? fertigeTaenze(*f, b.werte, b.lifts) : -1;
    // Änderung je Zelle für das Protokoll: Tanz, Startnummer, alt → neu.
    QJsonArray aenderungen;
    int gesetzt = 0;
    for (std::size_t i = 0; i < werte.size(); ++i)
        for (std::size_t s2 = 0; s2 < werte[i].size(); ++s2) {
            const int alt = gleicheForm ? b.werte[i][s2] : 0;
            gesetzt += werte[i][s2] != 0;
            if (alt != werte[i][s2])
                aenderungen.append(QJsonObject{{"tanz", q(f->taenze[i])},
                                               {"startnummer", f->startnummern[s2]},
                                               {"alt", alt},
                                               {"neu", werte[i][s2]}});
            const int nr = f->startnummern[s2];
            const auto hat = [nr](const std::vector<int> &l) { return std::count(l.begin(), l.end(), nr) > 0; };
            if (const bool lift = hat(liftsImTanz(lifts, i)); lift != hat(liftsImTanz(b.lifts, i)))
                aenderungen.append(QJsonObject{{"tanz", q(f->taenze[i])}, {"startnummer", nr}, {"lift", lift}});
        }
    const DigiBogen vorher = b;
    b.freigabeId = f->id;
    b.turnierId = f->turnierId;
    b.rundenIndex = f->rundenIndex;
    b.wertungsrichterId = wrId;
    b.startnummern = f->startnummern;
    b.taenze = f->taenze;
    b.werte = werte;
    b.gebiete = punkte.empty() ? std::vector<std::string>{} : punktgebiete;
    b.punkte = punkte;
    b.lifts = lifts;
    b.fest = fest;
    b.revision = std::max(b.revision, revision);
    b.zeitpunkt = jetzt();
    b.geraet = s->geraet;
    const int fertig = fertigeTaenze(*f, werte, lifts);
    QJsonObject d = rundenDaten(f->turnierId, f->rundenIndex, f->id);
    d["wertungsrichterId"] = wrId;
    d["geraet"] = s->geraet;
    d["adresse"] = s->adresse;
    d["revision"] = b.revision;
    d["gesetzt"] = gesetzt;
    d["aenderungen"] = aenderungen;
    const auto zellen = [&] {
        QStringList teile;
        for (const QJsonValue &a : std::as_const(aenderungen)) {
            const QJsonObject o = a.toObject();
            if (o.contains("lift")) {
                teile << (o["lift"].toBool() ? QSATZ("%1 Nr. %2: L") : QSATZ("%1 Nr. %2: L zurückgenommen")).arg(o["tanz"].toString()).arg(o["startnummer"].toInt());
                continue;
            }
            teile << QSATZ("%1 Nr. %2: %3→%4")
                         .arg(o["tanz"].toString())
                         .arg(o["startnummer"].toInt())
                         .arg(o["alt"].toInt())
                         .arg(o["neu"].toInt());
        }
        return teile.isEmpty() ? QSATZ("keine Zelle geändert") : teile.join(QStringLiteral(", "));
    };
    if (nurEntwurf) {
        protokolliere(QStringLiteral("entwurf"), QSATZ("%1, %2: Entwurf Rev. %3, %4 Werte gesetzt – %5")
                                                     .arg(rundenText(f->turnierId, f->rundenIndex), wrText(wrId))
                                                     .arg(b.revision)
                                                     .arg(gesetzt)
                                                     .arg(zellen()),
                      d);
        geaendert();
        emit entwurfGeaendert(b.turnierId, b.rundenIndex, wrId, b.tanz);
        if (fertig != fertigVorher)
            emit statusGeaendert();
        return {200, QJsonObject{{"revision", b.revision}, {"fertig", fertig}}}; // warum ein Tanz offen bleibt, sagt das Absenden
    }
    b.abgesendet = true;
    b.warnungBestaetigt = warnung;
    b.unterschrift = unterschrift;
    b.wdsfPruefsumme = wdsfPruefsummeDerRunde(*f, wrId);
    const bool korrektur = b.korrektur;
    b.korrektur = false;
    if (!sichereAbgabe(b, vorher))
        return fehlerAntwort(503, "nicht_gespeichert", QSATZ("Der Turnierrechner kann die Wertung nicht speichern."));
    // Vollständiger Bogen mit Prüfsumme über genau diese Angaben.
    QJsonObject bogenJson{{"freigabe", b.freigabeId},
                          {"turnierId", b.turnierId},
                          {"runde", b.rundenIndex},
                          {"wertungsrichterId", wrId},
                          {"startnummern", alsJson(b.startnummern)},
                          {"werte", alsJson(b.werte)},
                          {"revision", b.revision}};
    QJsonArray taenze;
    for (const auto &tanz : b.taenze)
        taenze.append(q(tanz));
    bogenJson["taenze"] = taenze;
    if (!b.punkte.empty()) { // sonst unverändert, die Prüfsumme bleibt vergleichbar
        QJsonArray g;
        for (const std::string &x : b.gebiete)
            g.append(q(x));
        bogenJson["gebiete"] = g;
        bogenJson["punkte"] = alsJson(b.punkte);
    }
    if (!b.lifts.empty())
        bogenJson["lifts"] = alsJson(b.lifts);
    const QString pruefsumme = QStringLiteral("sha256:")
                               + QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(bogenJson).toJson(
                                                                                  QJsonDocument::Compact),
                                                                              QCryptographicHash::Sha256)
                                                         .toHex());
    d["bogen"] = bogenJson;
    d["pruefsumme"] = pruefsumme;
    d["warnungBestaetigt"] = warnung; // die Prüfsumme der WDSF steht nur verschlüsselt in der Ablage
    d["unterschrieben"] = !b.unterschrift.empty();
    protokolliere(korrektur ? QStringLiteral("korrektur") : QStringLiteral("absendung"),
                  QSATZ("%1, %2: %3 Rev. %4%5 – %6 – Prüfsumme %7")
                      .arg(rundenText(f->turnierId, f->rundenIndex), wrText(wrId),
                           korrektur ? QSATZ("Korrektur abgesendet") : QSATZ("Bogen abgesendet"))
                      .arg(b.revision)
                      .arg(warnung ? QSATZ(" (Abweichung bestätigt)") : QString(), zellen(), pruefsumme.left(19)),
                  d);
    const int turnierId = b.turnierId, rundenIndex = b.rundenIndex, wdsf = b.wdsfPruefsumme;
    m_handstand.erase({turnierId, rundenIndex, wrId, -1}); // ab jetzt gilt der neue Bogen
    trageBogenEin(m_veranstaltung, b);
    emit bogenAbgesendet(turnierId, rundenIndex, wrId, -1);
    emit statusGeaendert();
    return {200, QJsonObject{{"abgesendet", true}, {"revision", b.revision}, {"fertig", fertig}, {"wdsf", wdsf}}};
}

} // namespace tz
