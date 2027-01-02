#include "digihandstand.h"
#include "digihilfen.h"
#include "digitexte.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/qsatz.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QJsonArray>

#include <algorithm>
#include <set>

namespace tz::digi {

namespace {

std::vector<int> zahlenAus(const QJsonValue &v)
{
    std::vector<int> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(x.toInt());
    return r;
}

std::vector<std::vector<int>> tabelleAus(const QJsonValue &v)
{
    std::vector<std::vector<int>> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(zahlenAus(x));
    return r;
}

DigiAbgabe abgabeVon(const DigiBogen &b)
{
    return {b.rundenIndex, b.wertungsrichterId, b.tanz, b.zeitpunkt, b.uebernommen, b.startnummern, b.taenze, b.werte, b.werte2, b.lifts, b.punkte};
}

// Vollständiger Bogen eines Eintrags „absendung“ oder „korrektur“.
DigiAbgabe abgabeAus(const QJsonObject &o)
{
    const QJsonObject b = o["bogen"].toObject();
    DigiAbgabe a;
    a.runde = o["runde"].toInt();
    a.wertungsrichterId = o["wertungsrichterId"].toInt();
    a.tanz = b["tanz"].toInt(-1);
    a.ms = o["ms"].toInteger();
    a.startnummern = zahlenAus(b["startnummern"]);
    for (const QJsonValue &x : b["taenze"].toArray())
        a.taenze.push_back(x.toString().toStdString());
    a.werte = tabelleAus(b["werte"]);
    a.werte2 = tabelleAus(b["werte2"]);
    a.lifts = tabelleAus(b["lifts"]);
    a.punkte = tabelleAus(b["punkte"]);
    a.nr = o["nr"].toInteger();
    return a;
}

bool gleicherInhalt(const DigiAbgabe &a, const DigiAbgabe &b)
{
    return a.startnummern == b.startnummern && a.taenze == b.taenze && a.werte == b.werte && a.werte2 == b.werte2 && a.lifts == b.lifts;
}

QJsonObject wertJson(const DigiWert &w)
{
    QJsonObject o{{"wert", w.wert}};
    if (w.wert2 >= 0)
        o["wert2"] = w.wert2;
    if (w.wert3 >= 0)
        o["wert3"] = w.wert3;
    if (w.wert4 >= 0)
        o["wert4"] = w.wert4;
    if (w.wert5 >= 0)
        o["wert5"] = w.wert5;
    if (w.lift)
        o["lift"] = true;
    return o;
}

DigiWert wertAus(const QJsonValue &v) { return {v["wert"].toInt(), v["wert2"].toInt(-1), v["lift"].toBool(), v["wert3"].toInt(-1), v["wert4"].toInt(-1), v["wert5"].toInt(-1)}; }

std::vector<DigiZelle> zellenAus(const QJsonObject &o)
{
    std::vector<DigiZelle> l;
    for (const QJsonValue &z : o["aenderungen"].toArray())
        l.push_back({z["tanz"].toInt(), z["startnummer"].toInt(), wertAus(z["alt"]), wertAus(z["neu"])});
    return l;
}

QString wertText(const Runde &r, const DigiWert &w)
{
    if (istAjsRunde(r)) {
        const auto eins = [&](int x) { return QString::fromStdString(x < 0 ? satz("leer") : ajsWertText(x, r.ajs.regeln)); };
        QStringList l{eins(w.wert)};
        for (int x : {w.wert2, w.wert3, w.wert4, w.wert5})
            if (x >= 0)
                l << eins(x);
        return l.join(QStringLiteral(" / "));
    }
    if (istPlatzierungsrunde(r))
        return QString::fromStdString(platzwertText(w.lift ? -1 : w.wert));
    return QString::fromStdString(kreuzText(w.wert > 0)) + (w.lift ? QStringLiteral(", L") : QString());
}

bool istAbgabe(const QString &art)
{
    return art == QLatin1String("absendung") || art == QLatin1String("korrektur") || art == QLatin1String("ajs_absendung")
           || art == QLatin1String("ajs_korrektur");
}

} // namespace

Handstaende handstaendeAus(const QList<QJsonObject> &protokoll)
{
    Handstaende hand;
    for (const QJsonObject &o : protokoll) {
        const QString art = o["art"].toString();
        const DigiSchluessel k{o["turnierId"].toInt(), o["runde"].toInt(), o["wertungsrichterId"].toInt(), o["tanz"].toInt(-1)};
        if (istAbgabe(art))
            hand.erase(k);
        else if (art == QLatin1String("runde_ersetzt"))
            std::erase_if(hand, [&](const auto &h) {
                return std::get<0>(h.first) == std::get<0>(k) && std::get<1>(h.first) == std::get<1>(k);
            });
        else if (art == QLatin1String("handaenderung"))
            for (const DigiZelle &z : zellenAus(o))
                hand[k][{z.tanz, z.startnummer}] = z.neu;
    }
    return hand;
}

// --- Ersetzte Runden -------------------------------------------------------------------------------------------

static bool ohneWertung(const Runde &r)
{
    return r.erfassteZettel.empty() && r.erfassteTanzzettel.empty() && r.ajs.wertungen.empty()
           && std::all_of(r.wertungen.begin(), r.wertungen.end(), [](const auto &tanz) {
                  return std::all_of(tanz.begin(), tanz.end(), [](const auto &s) { return std::all_of(s.begin(), s.end(), [](int w) { return w == 0; }); });
              });
}

static bool rundeErsetzt(const Runde *alt, const Runde *neu, int boegen)
{
    if (!alt || ohneWertung(*alt))
        return false; // schon vorher nicht da, etwa Datei älter als der Digi-Zustand: nichts wegwerfen
    // Alles auf einmal leer: neu angelegt. Bei einem einzelnen Bogen mit gleichem Feld kann er auch gelöscht sein.
    return !neu || (ohneWertung(*neu) && (boegen > 1 || neu->startnummern != alt->startnummern));
}

QList<Protokolleintrag> trenneErsetzteRunden(DigiStand &s, Handstaende &hand, const Veranstaltung &neu)
{
    std::map<std::pair<int, int>, int> uebernommen;
    for (const auto &[schluessel, b] : s.boegen)
        if (b.abgesendet && b.uebernommen)
            ++uebernommen[{b.turnierId, b.rundenIndex}];
    QList<Protokolleintrag> eintraege;
    for (const auto &[k, anzahl] : uebernommen) {
        const auto [turnierId, ri] = k;
        if (!rundeErsetzt(findeRunde(s.veranstaltung, turnierId, ri), findeRunde(neu, turnierId, ri), anzahl))
            continue;
        QJsonObject d = rundenDaten(s.veranstaltung, turnierId, ri, {});
        d["boegen"] = anzahl;
        eintraege.append({QStringLiteral("runde_ersetzt"),
                          QSATZ("%1 storniert oder neu angelegt: %2 abgegebene Bögen gehören zur bisherigen Runde").arg(rundenText(s.veranstaltung, turnierId, ri)).arg(anzahl), d});
        const auto dieserRunde = [&](const auto &x) { return std::get<0>(x.first) == k.first && std::get<1>(x.first) == k.second; };
        std::erase_if(s.boegen, [&](const auto &x) { return dieserRunde(x) && x.second.abgesendet; });
        std::erase_if(hand, dieserRunde);
    }
    return eintraege;
}

// --- Änderungen am Turnierrechner ------------------------------------------------------------------------------

static bool zuPruefen(const Turnier *t, const Runde *r, const DigiBogen &b, bool beimLaden)
{
    // Beim Öffnen ganz ohne Wertung: Die Datei ist älter als der Digi-Zustand, der Bogen wird gleich nachgeholt.
    return r && r->eingabe == Eingabeweg::Digital && bogenVergleichbar(*t, *r, abgabeVon(b))
           && (!beimLaden || wertungVorhanden(*t, *r, b.wertungsrichterId, b.tanz));
}

// Unterschiede zwischen Bogen und Runde, die noch nicht festgehalten sind.
static std::vector<DigiZelle> neueUnterschiede(const Turnier &t, const Runde &r, const DigiAbgabe &a, const Handstand &bekannt)
{
    std::vector<DigiZelle> jetzt = bogenGegenRunde(t, r, a), neu;
    // Zurück auf den abgegebenen Wert: steht nicht unter den Unterschieden.
    for (const auto &[feld, wert] : bekannt) {
        const auto &[tanz, nr] = feld;
        if (std::any_of(jetzt.begin(), jetzt.end(), [&, tz = tanz, n = nr](const DigiZelle &z) { return z.tanz == tz && z.startnummer == n; })
            || spalte(r.startnummern, nr) < 0)
            continue;
        if (const auto w = bogenwert(a, tanz, nr))
            jetzt.push_back({tanz, nr, *w, *w});
    }
    for (DigiZelle z : jetzt) {
        if (const auto f = bekannt.find({z.tanz, z.startnummer}); f != bekannt.end())
            z.alt = f->second;
        if (z.alt != z.neu)
            neu.push_back(z);
    }
    return neu;
}

static Protokolleintrag handeintrag(const DigiStand &s, const Runde &r, const DigiBogen &b, const std::vector<DigiZelle> &zellen, const Handpruefung &p)
{
    QJsonArray aenderungen;
    QStringList text;
    for (const DigiZelle &z : zellen) {
        aenderungen.append(QJsonObject{{"tanz", z.tanz}, {"startnummer", z.startnummer}, {"alt", wertJson(z.alt)}, {"neu", wertJson(z.neu)}});
        text << QStringLiteral("%1 Nr. %2: %3 → %4")
                    .arg(QString::fromStdString(b.taenze[static_cast<std::size_t>(z.tanz)]))
                    .arg(z.startnummer)
                    .arg(wertText(r, z.alt), wertText(r, z.neu));
    }
    const QString wer = p.wer.trimmed();
    QJsonObject d = rundenDaten(s.veranstaltung, b.turnierId, b.rundenIndex, b.freigabeId);
    d["wertungsrichterId"] = b.wertungsrichterId;
    if (b.tanz >= 0)
        d["tanz"] = b.tanz;
    d["revision"] = b.revision;
    d["wer"] = wer;
    d["beimLaden"] = p.beimLaden;
    if (!p.begruendung.trimmed().isEmpty())
        d["begruendung"] = p.begruendung.trimmed();
    d["aenderungen"] = aenderungen;
    const QString runde = rundenText(s.veranstaltung, b.turnierId, b.rundenIndex), wr = wrText(s.veranstaltung, b.wertungsrichterId);
    return {QStringLiteral("handaenderung"),
            p.beimLaden ? QSATZ("%1, %2: Beim Öffnen weicht die Wertung vom abgegebenen Bogen ab – %3").arg(runde, wr, text.join(QStringLiteral("; ")))
                        : QSATZ("%1, %2: abgegebene Wertung am Turnierrechner geändert (%3) – %4")
                              .arg(runde, wr, wer.isEmpty() ? QSATZ("(ohne Namen)") : wer, text.join(QStringLiteral("; "))),
            d};
}

QList<Protokolleintrag> handaenderungen(const DigiStand &s, Handstaende &hand, const Veranstaltung &v, const Handpruefung &p)
{
    QList<Protokolleintrag> eintraege;
    for (const auto &[schluessel, b] : s.boegen) {
        if (!b.abgesendet || !b.uebernommen)
            continue;
        const Turnier *t = nullptr;
        const Runde *r = findeRunde(v, b.turnierId, b.rundenIndex, &t);
        if (!zuPruefen(t, r, b, p.beimLaden))
            continue;
        const auto bekannt = hand.find(schluessel);
        const std::vector<DigiZelle> neu = neueUnterschiede(*t, *r, abgabeVon(b), bekannt == hand.end() ? Handstand{} : bekannt->second);
        if (neu.empty())
            continue;
        for (const DigiZelle &z : neu)
            hand[schluessel][{z.tanz, z.startnummer}] = z.neu;
        eintraege.append(handeintrag(s, *r, b, neu, p));
    }
    return eintraege;
}

// --- Ausdruck --------------------------------------------------------------------------------------------------

// Bögen, die zu einer früheren Fassung der Runde gehören; wr < 0: alle der Runde.
static void trenne(DigiVergleichsdaten &v, int runde, int wr, int tanz)
{
    const auto gehoert = [&](const auto &x) { return x.runde == runde && (wr < 0 || (x.wertungsrichterId == wr && x.tanz == tanz)); };
    std::set<std::pair<int, int>> boegen;
    for (const DigiAbgabe &a : v.abgaben)
        if (gehoert(a))
            boegen.insert({a.wertungsrichterId, a.tanz});
    v.ausErsetztenRunden += static_cast<int>(boegen.size());
    std::erase_if(v.abgaben, gehoert);
    std::erase_if(v.ereignisse, gehoert);
}

static auto letzteAbgabe(DigiVergleichsdaten &v, int runde, int wr, int tanz)
{
    return std::find_if(v.abgaben.rbegin(), v.abgaben.rend(),
                        [=](const DigiAbgabe &x) { return x.runde == runde && x.wertungsrichterId == wr && x.tanz == tanz; });
}

static void nimmEintrag(DigiVergleichsdaten &v, const QJsonObject &o)
{
    const QString art = o["art"].toString();
    const int runde = o["runde"].toInt(), wr = o["wertungsrichterId"].toInt(), tanz = o["tanz"].toInt(-1);
    if (istAbgabe(art)) {
        v.abgaben.push_back(abgabeAus(o));
    } else if (art == QLatin1String("runde_ersetzt")) {
        trenne(v, runde, -1, -1);
    } else if (art == QLatin1String("bogen_verworfen")) {
        trenne(v, runde, wr, tanz);
    } else if (art == QLatin1String("uebernahme")) {
        if (const auto a = letzteAbgabe(v, runde, wr, tanz); a != v.abgaben.rend())
            a->uebernommen = o["uebernommen"].toBool();
    } else if (art == QLatin1String("entsperrt") || art == QLatin1String("handaenderung")) {
        const bool hand = art == QLatin1String("handaenderung");
        v.ereignisse.push_back({hand ? DigiEreignis::Art::Handaenderung : DigiEreignis::Art::Entsperrt, runde, wr, tanz, o["ms"].toInteger(),
                                o["wer"].toString().toStdString(), o["begruendung"].toString().toStdString(), o["beimLaden"].toBool(),
                                hand ? zellenAus(o) : std::vector<DigiZelle>{}, o["nr"].toInteger()});
    }
}

DigiVergleichsdaten vergleichsdaten(const DigiStand &s, const QList<QJsonObject> &protokoll, int turnierId)
{
    DigiVergleichsdaten v;
    for (const QJsonObject &o : protokoll)
        if (o["turnierId"].toInt(-1) == turnierId)
            nimmEintrag(v, o);
    // Der Digi-Zustand ist beim Absenden zuerst gesichert: Fehlt der Eintrag im Protokoll, gilt der Bogen trotzdem.
    for (const auto &[schluessel, b] : s.boegen) {
        if (b.turnierId != turnierId || !b.abgesendet)
            continue;
        const DigiAbgabe a = abgabeVon(b);
        if (const auto letzte = letzteAbgabe(v, a.runde, a.wertungsrichterId, a.tanz); letzte == v.abgaben.rend() || !gleicherInhalt(*letzte, a))
            v.abgaben.push_back(a);
    }
    return v;
}

} // namespace tz::digi
