// Rechenbausteine mit Kennung@Version (kern/verfahren.h, Regel-Engine-Entwurf
// Schritt 1, 2026-12-21): Katalog, Ablehnung unbekannter Kennungen, Hüllen
// rechnen wie die direkten Aufrufe, und die statische Prüfung, dass Vergleiche
// mit Wertungsverfahren:: und Rundenart::Endrunde außerhalb von kern/verfahren*
// nicht zunehmen.
#include "testregelwerk.h"

#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/auswertung.h"
#include "kern/gesamtergebnis.h"
#include "kern/rundenablauf.h"
#include "kern/skating.h"
#include "kern/verfahren.h"

#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QtTest>

#include <cmath>
#include <numeric>
#include <random>

#ifndef TZ_QUELLEN
#error "TZ_QUELLEN fehlt (tests/CMakeLists.txt)"
#endif
#ifndef TZ_AJS_DATEN
#error "TZ_AJS_DATEN fehlt (tests/CMakeLists.txt)"
#endif

using namespace tz;

namespace {

// Obergrenzen der statischen Prüfung (Stand 2026-12-21 nach Schritt 5; nach
// Schritt 2: 14 in src, davon 7 in src/kern; nach Schritt 1: 90/26; davor
// 95/31). Schritt 5 hat die Zielart neuer Runden (ablaufrunden.cpp, ajs.cpp) und die
// geplanten Runden der Rundenseite auf die Phase der Engine umgestellt. Übrig
// sind ESV-Zuordnung, Namen je Rundenart, die Verfahrenswahl der Ablaufseite
// und das Speichern des AJS-Blocks (Schritt 6 und 8). Gezählt werden Vergleiche (==, !=, case)
// mit Wertungsverfahren::… oder Rundenart::Endrunde in src/**/*.cpp|h ohne
// Kommentare und ohne src/kern/verfahren*. Die Zahl darf nur sinken: wer eine
// Weiche entfernt, senkt die Grenze mit; eine neue Weiche gehört in
// kern/verfahren (Entwurf 5.1).
constexpr int kVergleicheHoechstens = 7;
constexpr int kVergleicheImKernHoechstens = 1;

std::vector<std::vector<std::vector<int>>> zufallsPlaetze(std::mt19937 &z, int taenze, int paare, int wr)
{
    std::vector<std::vector<std::vector<int>>> w(static_cast<std::size_t>(taenze),
                                                 std::vector<std::vector<int>>(static_cast<std::size_t>(paare),
                                                                               std::vector<int>(static_cast<std::size_t>(wr))));
    for (int d = 0; d < taenze; ++d)
        for (int k = 0; k < wr; ++k) {
            std::vector<int> p(static_cast<std::size_t>(paare));
            std::iota(p.begin(), p.end(), 1);
            std::shuffle(p.begin(), p.end(), z);
            for (int s = 0; s < paare; ++s)
                w[static_cast<std::size_t>(d)][static_cast<std::size_t>(s)][static_cast<std::size_t>(k)] = p[static_cast<std::size_t>(s)];
        }
    return w;
}

Turnier turnierMit(Runde r, int taenze, int wr)
{
    Turnier t;
    for (int d = 0; d < taenze; ++d)
        t.taenze.push_back("Tanz " + std::to_string(d + 1));
    for (int k = 1; k <= wr; ++k)
        t.wertungsrichterIds.push_back(k);
    t.runden.push_back(std::move(r));
    return t;
}

Runde endrunde(std::mt19937 &z, int taenze, int paare, int wr)
{
    Runde r;
    r.art = Rundenart::Endrunde;
    for (int s = 0; s < paare; ++s)
        r.startnummern.push_back(100 + s);
    r.wertungen = zufallsPlaetze(z, taenze, paare, wr);
    return r;
}

Runde kreuzrunde(std::mt19937 &z, int taenze, int paare, int wr, bool alleZettel)
{
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.zuQualifizieren = paare / 2;
    for (int s = 0; s < paare; ++s)
        r.startnummern.push_back(200 + s);
    std::bernoulli_distribution kreuz(0.5);
    r.wertungen.assign(static_cast<std::size_t>(taenze),
                       std::vector<std::vector<int>>(static_cast<std::size_t>(paare), std::vector<int>(static_cast<std::size_t>(wr))));
    for (auto &tanz : r.wertungen)
        for (auto &zeile : tanz)
            for (int &x : zeile)
                x = kreuz(z) ? 1 : 0;
    if (alleZettel)
        for (int k = 1; k <= wr; ++k)
            r.erfassteZettel.push_back(k);
    r.zettelstandBekannt = true;
    return r;
}

int hundertstel(double punkte) { return static_cast<int>(std::lround(punkte * 100)); }
int wrId(const QString &kennung) { return kennung.at(0).unicode() - 'A' + 1; }

// AJS-Runde aus einem Testvektor (tests/daten/ajs/testvektoren.json, erfunden),
// gleicher Aufbau wie in tst_ajs.
Runde ajsRundeAus(const QJsonObject &v, const Regelwerk &wdsf)
{
    Runde r;
    r.art = Rundenart::Zwischenrunde;
    r.verfahren = Wertungsverfahren::Ajs;
    AjsRunde &a = r.ajs;
    a.regeln = wdsf.regeln.ajs;
    a.toleranz = hundertstel(v.value(QStringLiteral("toleranz")).toDouble());
    a.gruppen.resize(2);
    const QJsonObject komp = v.value(QStringLiteral("komponenten")).toObject();
    for (auto it = komp.begin(); it != komp.end(); ++it) {
        a.gruppen[it.value().toString() == QLatin1String("TQ+PS") ? 0 : 1].push_back(wrId(it.key()));
        r.wertungsrichterIds.push_back(wrId(it.key()));
    }
    for (const auto &x : v.value(QStringLiteral("tanzarten")).toArray())
        a.tanzarten.push_back(x.toString() == QLatin1String("solo") ? AjsTanzart::Solo : AjsTanzart::Gruppe);
    for (const auto &x : v.value(QStringLiteral("startnummern")).toArray())
        r.startnummern.push_back(x.toInt());
    const QJsonArray taenze = v.value(QStringLiteral("wertungen")).toArray();
    for (int ti = 0; ti < taenze.size(); ++ti) {
        r.taenze.push_back("Tanz " + std::to_string(ti + 1));
        const QJsonObject t = taenze[ti].toObject();
        for (auto p = t.begin(); p != t.end(); ++p) {
            const QJsonObject m = p.value().toObject();
            for (auto w = m.begin(); w != m.end(); ++w) {
                if (w.value().isArray())
                    setzeAjsWertung(a, ti, p.key().toInt(), wrId(w.key()), hundertstel(w.value().toArray()[0].toDouble()),
                                    hundertstel(w.value().toArray()[1].toDouble()));
                else
                    setzeAjsWertung(a, ti, p.key().toInt(), wrId(w.key()), hundertstel(w.value().toDouble()));
            }
        }
    }
    return r;
}

// --- Alter Weg (Stand vor Schritt 1), übernommen aus auswertung.cpp und
// rundenablauf.cpp: Vergleich alter/neuer Weg nach Entwurf 5.2. Ohne Regelwerk
// (kein „aufruecken“, dieser Zweig ist unverändert geblieben).
// Seit 2026-12-26 zählen nie gestartete Paare nicht zum Starterfeld (nieGestartet): vor dem alten Rechenweg herausnehmen.
template <class Werte> void ohneNieGestartete(const Turnier &t, std::vector<int> &nummern, Werte &werte)
{
    for (std::size_t i = nummern.size(); i-- > 0;)
        if (nieGestartet(t, nummern[i])) {
            nummern.erase(nummern.begin() + static_cast<std::ptrdiff_t>(i));
            werte.erase(werte.begin() + static_cast<std::ptrdiff_t>(i));
        }
}

Gesamtergebnis gesamtergebnisAlt(const Turnier &t)
{
    std::vector<Rundenteilnahme> runden;
    for (const Runde &r : t.runden) {
        Rundenteilnahme x;
        x.startnummern = r.startnummern;
        if (r.verfahren == Wertungsverfahren::Ajs) {
            const AjsAuswertung e = werteAjsRunde(t, r);
            if (!e.auswertbar)
                break;
            x.endrunde = r.art == Rundenart::Endrunde;
            for (const AjsPaarergebnis &p : e.paare) {
                if (x.endrunde)
                    x.endplaetze.push_back(p.platz.von);
                else
                    x.kreuze.push_back(p.letzter ? 0 : p.gesamt);
            }
        } else if (r.art == Rundenart::Endrunde) {
            const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
            if (!e.auswertbar)
                break;
            x.endrunde = true;
            for (const Endplatz &p : e.ergebnis.plaetze)
                x.endplaetze.push_back(p.platz);
        } else {
            x.kreuze = kreuzsummenDerRunde(r);
        }
        if (x.endrunde) // seit 2026-12-30 auch in der direkten Endrunde
            ohneNieGestartete(t, x.startnummern, x.endplaetze);
        else
            ohneNieGestartete(t, x.startnummern, x.kreuze);
        runden.push_back(x);
    }
    return setzeGesamtergebnis(runden, disqualifizierte(t), annahmen().endrundeDisqualifiziertBleibtLetzter);
}

std::vector<AusgeschiedenesPaar> ausgeschiedenePaareAlt(const Turnier &t, int ri)
{
    std::vector<AusgeschiedenesPaar> aus;
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return aus;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<int> spaeter = nummernSpaetererRunden(t, ri);
    if (r.art == Rundenart::Endrunde)
        return aus;
    const bool ajsRunde = r.verfahren == Wertungsverfahren::Ajs;
    const AjsAuswertung ajs = ajsRunde ? werteAjsRunde(t, r) : AjsAuswertung{};
    const bool ohneKreuze = ajsRunde ? !ajs.auswertbar : !kreuzeLiegenVor(r);
    std::vector<int> summen = kreuzsummenDerRunde(r);
    if (ajsRunde && ajs.auswertbar)
        for (std::size_t i = 0; i < summen.size() && i < ajs.paare.size(); ++i)
            summen[i] = ajs.paare[i].gesamt;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        const int nr = r.startnummern[i];
        if (std::binary_search(spaeter.begin(), spaeter.end(), nr) || nieGestartet(t, nr))
            continue;
        AusgeschiedenesPaar p;
        p.startnummer = nr;
        p.kreuze = i < summen.size() ? summen[i] : 0;
        // Schritt 8 (Kleinfund 5a, bewusst geändert): AJS-Rückzug vor der Runde/DQ
        // steht hinten (Schlüssel 0) wie im Gesamtergebnis, nicht nach den Punkten.
        if (ajsRunde && ajs.auswertbar && i < ajs.paare.size() && ajs.paare[i].letzter)
            p.kreuze = 0;
        if (ohneKreuze) {
            p.kreuze = -1;
            p.ohneKreuze = true;
        }
        aus.push_back(p);
    }
    // Seit 2026-12-25 neu: Disqualifizierte stehen (außer bei der WDSF) ohne Platz am Ende (C 19.1).
    std::vector<AusgeschiedenesPaar> ohnePlatz;
    if (verbandDesTurniers(t) != Verband::WDSF) {
        const std::vector<int> dq = disqualifizierteBis(t, ri);
        for (std::size_t i = 0; i < aus.size();)
            if (std::binary_search(dq.begin(), dq.end(), aus[i].startnummer)) {
                ohnePlatz.push_back(aus[i]);
                aus.erase(aus.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
    }
    std::sort(aus.begin(), aus.end(), [](const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) {
        if (a.kreuze != b.kreuze)
            return a.kreuze > b.kreuze;
        return a.startnummer < b.startnummer;
    });
    const int erster = static_cast<int>(static_cast<std::ptrdiff_t>(spaeter.size()) - std::count_if(spaeter.begin(), spaeter.end(), [&](int n) { return nieGestartet(t, n); })) + 1;
    for (std::size_t i = 0; i < aus.size();) {
        std::size_t j = i;
        while (j < aus.size() && aus[j].kreuze == aus[i].kreuze)
            ++j;
        for (std::size_t k = i; k < j; ++k) {
            aus[k].platzVon = erster + static_cast<int>(i);
            aus[k].platzBis = erster + static_cast<int>(j) - 1;
        }
        i = j;
    }
    std::sort(ohnePlatz.begin(), ohnePlatz.end(), [](const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) {
        return a.kreuze != b.kreuze ? a.kreuze > b.kreuze : a.startnummer < b.startnummer;
    });
    aus.insert(aus.end(), ohnePlatz.begin(), ohnePlatz.end());
    return aus;
}

QString gesamtText(const Gesamtergebnis &g)
{
    QStringList l;
    for (const Ergebniszeile &z : g.zeilen)
        l << QStringLiteral("%1:%2-%3 r%4 k%5 e%6 s%7 g%8")
                 .arg(z.startnummer).arg(z.platz.von).arg(z.platz.bis).arg(z.letzteRunde).arg(z.kreuze)
                 .arg(z.endplatz).arg(static_cast<int>(z.status)).arg(z.geschlagen);
    for (const std::string &h : g.hinweise)
        l << QString::fromStdString(h);
    return l.join(u'\n');
}

QString ausText(const std::vector<AusgeschiedenesPaar> &a)
{
    QStringList l;
    for (const AusgeschiedenesPaar &p : a)
        l << QStringLiteral("%1:%2 %3-%4 %5").arg(p.startnummer).arg(p.kreuze).arg(p.platzVon).arg(p.platzBis).arg(p.ohneKreuze);
    return l.join(u'\n');
}

// Endrunde mit den ersten `paare` Startnummern einer Runde, eigene Tänze und WR.
Runde endrundeAus(std::mt19937 &z, const std::vector<int> &nummern, int paare)
{
    Runde r = endrunde(z, 2, paare, 5);
    r.startnummern.assign(nummern.begin(), nummern.begin() + paare);
    r.taenze = {"A", "B"};
    r.wertungsrichterIds = {11, 12, 13, 14, 15};
    return r;
}

} // namespace

class TestVerfahren : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void katalogKennungen()
    {
        std::vector<std::string> kennungen;
        for (const Auswertungsbaustein &b : auswertungsbausteine()) {
            kennungen.push_back(b.kennung);
            QVERIFY2(b.werte && b.unvollstaendig, b.kennung);
            QVERIFY(b.version >= 1);
            QVERIFY(std::string(b.bezeichnung).size() > 0 && std::string(b.grundlage).size() > 0);
            // Kennung = Familie@Version; einzige Ausnahme der Altname ajs-3 (Entwurf 4.6).
            if (std::string(b.kennung) == kAjs3) {
                QCOMPARE(std::string(b.familie), std::string("ajs"));
                QCOMPARE(b.version, 1);
            } else {
                QCOMPARE(std::string(b.kennung), std::string(b.familie) + "@" + std::to_string(b.version));
            }
            QCOMPARE(findeAuswertung(b.kennung), &b);
        }
        const std::vector<std::string> soll{kKreuzsumme, kSkating, kMajoritaet, kAjs3, kAjs24, kNotensumme, kBuchstaben, kEinstufung};
        QCOMPARE(kennungen, soll);
        QCOMPARE(findeAuswertung(kKreuzsumme)->erfassung.art, Erfassungsart::Kreuze);
        QCOMPARE(findeAuswertung(kSkating)->erfassung.art, Erfassungsart::Plaetze);
        QCOMPARE(findeAuswertung(kMajoritaet)->erfassung.art, Erfassungsart::Plaetze);
        QCOMPARE(findeAuswertung(kAjs3)->erfassung.art, Erfassungsart::AjsWerte);
        // Nur Platzbausteine rechnen auf einer Tabelle ohne Runde (Stichrunde).
        QVERIFY(findeAuswertung(kSkating)->werteTabelle && findeAuswertung(kMajoritaet)->werteTabelle);
        QVERIFY(!findeAuswertung(kKreuzsumme)->werteTabelle && !findeAuswertung(kAjs3)->werteTabelle);
    }

    void unbekannteKennungAbgelehnt()
    {
        for (const char *k : {"", "skating", "skating@2", "Skating@1", "skating@1 ", "kreuze", "ajs-4", "ajs@1", "majoritaet@0"})
            QVERIFY2(!findeAuswertung(k), k);
        const std::string m = bausteinFehlt("ziffernsumme@1");
        QVERIFY(m.find("ziffernsumme@1") != std::string::npos && m.find("nicht umgesetzt") != std::string::npos);
        QVERIFY(!bausteinFehlt("").empty());
        // Vokabular der Regeldatei (Schema 1, regeln.verfahren)
        QCOMPARE(auswertungAusRegeldatei("skating"), findeAuswertung(kSkating));
        QCOMPARE(auswertungAusRegeldatei("kreuze"), findeAuswertung(kKreuzsumme));
        QVERIFY(!auswertungAusRegeldatei("keine"));
        QVERIFY(!auswertungAusRegeldatei("orakel"));
        QVERIFY(!auswertungAusRegeldatei(""));
        // Die AJS-Liste kommt aus demselben Katalog.
        QCOMPARE(ajsVerfahrenListe(), (std::vector<std::string>{kAjs3, kAjs24, kNotensumme, kBuchstaben, kEinstufung}));
        QVERIFY(ajsVerfahrenUmgesetzt(kAjs3));
        QVERIFY(!ajsVerfahrenUmgesetzt("ajs-4"));
        QVERIFY(!ajsVerfahrenUmgesetzt(kSkating));
    }

    // Die Hüllen istAjsRunde/istKreuzrunde (über erfassungsart) entsprechen in allen
    // Kombinationen den bisherigen Ausdrücken.
    void erfassungWieBisher()
    {
        for (Rundenart art : {Rundenart::Vorrunde, Rundenart::Zwischenrunde, Rundenart::Endrunde})
            for (Wertungsverfahren v : {Wertungsverfahren::Kreuze, Wertungsverfahren::Ajs}) {
                Runde r;
                r.art = art;
                r.verfahren = v;
                const bool ajsAlt = v == Wertungsverfahren::Ajs;
                const bool kreuzAlt = art != Rundenart::Endrunde && v != Wertungsverfahren::Ajs;
                QCOMPARE(istAjsRunde(r), ajsAlt);
                QCOMPARE(erfassungsart(r) == Erfassungsart::Kreuze, kreuzAlt);
                QCOMPARE(erfassungsart(r) == Erfassungsart::Plaetze, !ajsAlt && !kreuzAlt);
                const std::string soll = ajsAlt ? kAjs3 : kreuzAlt ? kKreuzsumme : kSkating;
                QCOMPARE(auswertungskennung(r), soll); // AJS ohne Verfahrensangabe: ajs-3 wie werteAjs
                r.ajs.regeln.verfahren = "ajs-4";
                QCOMPARE(auswertungskennung(r), ajsAlt ? std::string("ajs-4") : soll);
                QCOMPARE(auswertungDerRunde(r) == nullptr, ajsAlt);
            }
    }

    void skatingWieDirekt()
    {
        std::mt19937 z(4711);
        for (int fall = 0; fall < 60; ++fall) {
            const int taenze = 1 + fall % 5, paare = 2 + fall % 7, wr = 3 + 2 * (fall % 4);
            Turnier t = turnierMit(endrunde(z, taenze, paare, wr), taenze, wr);
            const Runde &r = t.runden.front();
            const Endrundenauswertung direkt = werteEndrundeImTurnier(t, r);
            const Rundenergebnis e = werteRunde(t, r);
            QCOMPARE(e.kennung, std::string(kSkating));
            QCOMPARE(e.art, Ergebnisart::Platz);
            QVERIFY(direkt.auswertbar);
            QCOMPARE(e.auswertbar, direkt.auswertbar);
            QCOMPARE(e.vollstaendig, direkt.vollstaendig);
            QCOMPARE(e.fehler, direkt.fehler);
            QCOMPARE(e.starter.size(), direkt.ergebnis.plaetze.size());
            for (std::size_t i = 0; i < e.starter.size(); ++i) {
                QCOMPARE(e.starter[i].startnummer, r.startnummern[i]);
                QCOMPARE(e.starter[i].endplatz, direkt.ergebnis.plaetze[i].platz);
            }
            QVERIFY(findeAuswertung(kSkating)->unvollstaendig(t, r).empty());
            // Tabellenrechnung (Stichrunde) = werteEndrunde
            const Endergebnis a = findeAuswertung(kSkating)->werteTabelle(r.wertungen);
            const Endergebnis b = werteEndrunde(r.wertungen);
            QCOMPARE(a.tanzplaetze, b.tanzplaetze);
            QCOMPARE(a.plaetze.size(), b.plaetze.size());
            for (std::size_t i = 0; i < a.plaetze.size(); ++i) {
                QCOMPARE(a.plaetze[i].platz, b.plaetze[i].platz);
                QCOMPARE(a.plaetze[i].regel, b.plaetze[i].regel);
                QCOMPARE(a.plaetze[i].geteilt, b.plaetze[i].geteilt);
            }
        }
        // Unvollständig: gleich wie direkt, nicht auswertbar, Grund genannt.
        Turnier t = turnierMit(endrunde(z, 2, 4, 5), 2, 5);
        t.runden.front().wertungen[1][2][3] = 0;
        const Rundenergebnis e = werteRunde(t, t.runden.front());
        QVERIFY(!e.auswertbar && !e.vollstaendig && e.starter.empty());
        QVERIFY(!findeAuswertung(kSkating)->unvollstaendig(t, t.runden.front()).empty());
    }

    void kreuzsummeWieDirekt()
    {
        std::mt19937 z(815);
        for (int fall = 0; fall < 40; ++fall) {
            const int taenze = 1 + fall % 5, paare = 2 + fall % 30, wr = 3 + fall % 9;
            const bool alle = fall % 3 != 0;
            Turnier t = turnierMit(kreuzrunde(z, taenze, paare, wr, alle), taenze, wr);
            const Runde &r = t.runden.front();
            const Rundenergebnis e = werteRunde(t, r);
            QCOMPARE(e.kennung, std::string(kKreuzsumme));
            QCOMPARE(e.art, Ergebnisart::Rangschluessel);
            QVERIFY(e.auswertbar);
            QCOMPARE(e.vollstaendig, kreuzrundeUnvollstaendig(t, r).empty());
            QCOMPARE(e.vollstaendig, alle);
            QCOMPARE(e.liegtVor, kreuzeLiegenVor(r));
            QCOMPARE(findeAuswertung(kKreuzsumme)->unvollstaendig(t, r), kreuzrundeUnvollstaendig(t, r));
            const std::vector<int> summen = kreuzsummenDerRunde(r);
            QCOMPARE(e.starter.size(), summen.size());
            for (std::size_t i = 0; i < summen.size(); ++i) {
                QCOMPARE(e.starter[i].startnummer, r.startnummern[i]);
                QCOMPARE(e.starter[i].rangschluessel, summen[i]);
                QVERIFY(!e.starter[i].letzter);
            }
        }
    }

    void majoritaetWieWerteTanz()
    {
        std::mt19937 z(1234);
        for (int fall = 0; fall < 40; ++fall) {
            const int paare = 2 + fall % 8, wr = 3 + 2 * (fall % 4);
            const TanzWertungen w = zufallsPlaetze(z, 1, paare, wr).front();
            QCOMPARE(werteMajoritaet(w), werteTanz(w));
            const Endergebnis tab = findeAuswertung(kMajoritaet)->werteTabelle({w});
            QCOMPARE(tab.tanzplaetze.size(), std::size_t(1));
            QCOMPARE(tab.tanzplaetze.front(), werteTanz(w));
            for (std::size_t i = 0; i < tab.plaetze.size(); ++i)
                QCOMPARE(tab.plaetze[i].platz, tab.tanzplaetze.front()[i]);
            // Runde mit einem Tanz (Vortrag): Plätze nach Regeln 5–8.
            Runde r;
            r.art = Rundenart::Endrunde;
            for (int s = 0; s < paare; ++s)
                r.startnummern.push_back(300 + s);
            r.wertungen = {w};
            const Turnier t = turnierMit(r, 1, wr);
            const Rundenergebnis e = findeAuswertung(kMajoritaet)->werte(t, t.runden.front());
            QCOMPARE(e.kennung, std::string(kMajoritaet));
            QVERIFY(e.auswertbar);
            const std::vector<double> soll = werteTanz(w);
            QCOMPARE(e.starter.size(), soll.size());
            for (std::size_t i = 0; i < soll.size(); ++i)
                QCOMPARE(e.starter[i].endplatz, soll[i]);
        }
        // Mehr als ein Tanz: klare Ablehnung statt Skating.
        const Turnier t = turnierMit(endrunde(z, 3, 5, 5), 3, 5);
        const Rundenergebnis e = findeAuswertung(kMajoritaet)->werte(t, t.runden.front());
        QVERIFY(!e.auswertbar && e.starter.empty());
        QVERIFY(!e.fehler.empty() && e.fehler.back().find(kMajoritaet) != std::string::npos);
        QVERIFY(findeAuswertung(kMajoritaet)->werteTabelle(t.runden.front().wertungen).plaetze.empty());
    }

    void ajsWieDirekt()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
        QFile f(QStringLiteral(TZ_AJS_DATEN));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonArray vektoren = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("vektoren")).toArray();
        QVERIFY(!vektoren.isEmpty());
        int ausgewertet = 0;
        for (const auto &v : vektoren) {
            for (Rundenart art : {Rundenart::Zwischenrunde, Rundenart::Endrunde}) {
                Runde runde = ajsRundeAus(v.toObject(), *wdsf);
                runde.art = art;
                const Turnier t = turnierMit(runde, 0, 0);
                const Runde &r = t.runden.front();
                const AjsAuswertung direkt = werteAjsRunde(t, r);
                const Rundenergebnis e = werteRunde(t, r);
                QCOMPARE(e.kennung, std::string(kAjs3));
                QCOMPARE(e.art, art == Rundenart::Endrunde ? Ergebnisart::Platz : Ergebnisart::Rangschluessel);
                QCOMPARE(e.auswertbar, direkt.auswertbar);
                QCOMPARE(e.vollstaendig, direkt.vollstaendig);
                QCOMPARE(e.fehler, direkt.fehler);
                QCOMPARE(e.hinweise, direkt.hinweise);
                QCOMPARE(e.starter.size(), direkt.paare.size());
                for (std::size_t i = 0; i < e.starter.size(); ++i) {
                    QCOMPARE(e.starter[i].startnummer, direkt.paare[i].startnummer);
                    QCOMPARE(e.starter[i].rangschluessel, direkt.paare[i].gesamt);
                    QCOMPARE(e.starter[i].endplatz, static_cast<double>(direkt.paare[i].platz.von));
                    QCOMPARE(e.starter[i].letzter, direkt.paare[i].letzter);
                }
                ausgewertet += direkt.auswertbar;
            }
        }
        QVERIFY(ausgewertet > 0);

        // Unbekanntes Verfahren: nicht gerechnet, auch nicht als Kreuze oder Skating;
        // die bisherige AJS-Auswertung meldet weiter ihren eigenen Grund.
        // Ein Baustein, der nicht zur Erfassung passt, gilt wie ein fehlender.
        {
            Runde fremd = ajsRundeAus(vektoren.first().toObject(), *wdsf);
            fremd.ajs.regeln.verfahren = kKreuzsumme;
            const Turnier t = turnierMit(fremd, 0, 0);
            QVERIFY(!auswertungDerRunde(t.runden.front()));
            const Rundenergebnis e = werteRunde(t, t.runden.front());
            QVERIFY(!e.auswertbar && e.starter.empty());
            QCOMPARE(e.fehler, std::vector<std::string>{bausteinFehlt(kKreuzsumme)});
            QVERIFY(gesamtergebnisOhneStichrunden(t, nullptr).zeilen.empty());
        }
        Runde runde = ajsRundeAus(vektoren.first().toObject(), *wdsf);
        runde.ajs.regeln.verfahren = "ajs-4";
        for (Rundenart art : {Rundenart::Zwischenrunde, Rundenart::Endrunde}) {
            runde.art = art;
            const Turnier t = turnierMit(runde, 0, 0);
            const Runde &r = t.runden.front();
            QVERIFY(!auswertungDerRunde(r));
            const Rundenergebnis e = werteRunde(t, r);
            QCOMPARE(e.kennung, std::string("ajs-4"));
            QVERIFY(!e.auswertbar && !e.liegtVor && e.starter.empty());
            QCOMPARE(e.fehler, std::vector<std::string>{bausteinFehlt("ajs-4")});
            const AjsAuswertung direkt = werteAjsRunde(t, r);
            QVERIFY(!direkt.auswertbar);
            QVERIFY(direkt.fehler.front().find("nicht umgesetzt") != std::string::npos);
            const Endrundenauswertung end = werteEndrundeImTurnier(t, r);
            QVERIFY(!end.auswertbar);
            QCOMPARE(end.fehler, direkt.fehler);
            // Gesamtergebnis und Ausgeschiedene behandeln sie wie bisher als nicht ausgewertet.
            QVERIFY(gesamtergebnisOhneStichrunden(t, nullptr).zeilen.empty());
        }
    }

    // Kreuz- und Skating-Runden: Gesamtergebnis und Ausgeschiedene über den
    // Baustein gleich wie auf dem alten Weg.
    void gesamtergebnisWieAlterWegKreuzeSkating()
    {
        std::mt19937 z(2027);
        for (int fall = 0; fall < 40; ++fall) {
            const int paare = 7 + fall % 20, wr = 3 + 2 * (fall % 4);
            Turnier t = turnierMit(kreuzrunde(z, 3, paare, wr, fall % 5 != 0), 3, wr);
            if (fall % 7 == 0)
                t.runden.front().ausfaelle.push_back({t.runden.front().startnummern[1], 0, Ausfallart::NichtAngetreten, false, {}});
            Runde end = endrundeAus(z, t.runden.front().startnummern, 6);
            if (fall % 4 == 0)
                end.wertungen[1][2][3] = 0; // unvollständig: Folge endet vor der Endrunde
            if (fall % 6 == 0)
                end.ausfaelle.push_back({end.startnummern[4], 1, Ausfallart::Disqualifikation, false, "Test"});
            t.runden.push_back(end);
            QCOMPARE(gesamtText(gesamtergebnisOhneStichrunden(t, nullptr)), gesamtText(gesamtergebnisAlt(t)));
            QCOMPARE(ausText(ausgeschiedenePaare(t, 0)), ausText(ausgeschiedenePaareAlt(t, 0)));
        }
    }

    // AJS-Runden mit Rückzug vor der Runde und Disqualifikation (Schlüssel
    // „letzter“), als Zwischenrunde vor einer Skating-Endrunde und als Endrunde.
    void gesamtergebnisWieAlterWegAjs()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        QFile f(QStringLiteral(TZ_AJS_DATEN));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonArray vektoren = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("vektoren")).toArray();
        std::mt19937 z(99);
        int mitLetztem = 0;
        for (const auto &v : vektoren) {
            Runde ajs = ajsRundeAus(v.toObject(), *wdsf);
            const int n = static_cast<int>(ajs.startnummern.size());
            if (n < 4)
                continue;
            for (int variante = 0; variante < 4; ++variante) {
                Runde r0 = ajs;
                if (variante & 1) {
                    r0.ausfaelle.push_back({r0.startnummern[static_cast<std::size_t>(n - 1)], 0, Ausfallart::NichtAngetreten, false, {}});
                    // Disqualifikation nach dem ersten Tanz: letzter trotz Punkten
                    const int abTanz = r0.taenze.size() > 1 ? 1 : 0;
                    r0.ausfaelle.push_back({r0.startnummern[static_cast<std::size_t>(n - 2)], abTanz, Ausfallart::Disqualifikation, false, "Test"});
                }
                if (variante & 2)
                    r0.ajs.regeln.verfahren = variante == 2 ? "ajs-4" : kKreuzsumme; // nicht rechnen
                // AJS-Zwischenrunde, danach Skating-Endrunde mit den ersten Paaren
                Turnier t;
                t.runden.push_back(r0);
                t.runden.push_back(endrundeAus(z, r0.startnummern, std::min(3, n - 2)));
                const AjsAuswertung a = werteAjsRunde(t, t.runden.front());
                for (const AjsPaarergebnis &p : a.paare)
                    mitLetztem += p.letzter;
                QCOMPARE(gesamtText(gesamtergebnisOhneStichrunden(t, nullptr)), gesamtText(gesamtergebnisAlt(t)));
                QCOMPARE(ausText(ausgeschiedenePaare(t, 0)), ausText(ausgeschiedenePaareAlt(t, 0)));
                if (variante & 2)
                    QVERIFY(gesamtergebnisOhneStichrunden(t, nullptr).zeilen.empty());
                // AJS als einzige Runde (Endrunde)
                Turnier e;
                e.runden.push_back(r0);
                e.runden.front().art = Rundenart::Endrunde;
                QCOMPARE(gesamtText(gesamtergebnisOhneStichrunden(e, nullptr)), gesamtText(gesamtergebnisAlt(e)));
            }
        }
        QVERIFY(mitLetztem > 0);
    }

    // Stichrunde über skating@1 = werteEndrunde.
    void stichrundeUeberSkating()
    {
        const Regelwerk *dtv = findeRegelwerk(Verband::DTV, "2027");
        QVERIFY(dtv);
        std::mt19937 z(77);
        for (int fall = 0; fall < 30; ++fall) {
            const int taenze = 1 + fall % 5, paare = 2 + fall % 4, wr = 3 + 2 * (fall % 3);
            const auto w = zufallsPlaetze(z, taenze, paare, wr);
            std::vector<int> nummern;
            for (int s = 0; s < paare; ++s)
                nummern.push_back(10 + s);
            const Stichrundenergebnis s = werteStichrunde(w, nummern, 1, taenze, *dtv);
            const Endergebnis b = werteEndrunde(w);
            QCOMPARE(s.auswertung.tanzplaetze, b.tanzplaetze);
            QCOMPARE(s.auswertung.plaetze.size(), b.plaetze.size());
            for (std::size_t i = 0; i < b.plaetze.size(); ++i) {
                QCOMPARE(s.auswertung.plaetze[i].platz, b.plaetze[i].platz);
                QCOMPARE(s.auswertung.plaetze[i].regel, b.plaetze[i].regel);
            }
        }
    }

    // Platzierung (Schritt 2): heute aus Rundenart::Endrunde, unabhängig von der
    // Erfassung; letzte Platzierungsrunde, „erreicht“ und „ausgewertet“.
    void platzierungsabfragen()
    {
        std::mt19937 z(7);
        Runde vr = kreuzrunde(z, 2, 8, 3, true);
        Runde er = endrunde(z, 2, 4, 3);
        QVERIFY(istAuswahlrunde(vr) && !istPlatzierungsrunde(vr));
        QVERIFY(istPlatzierungsrunde(er) && !istAuswahlrunde(er));
        Runde ajsEnd = er;
        ajsEnd.verfahren = Wertungsverfahren::Ajs;
        QVERIFY(istPlatzierungsrunde(ajsEnd)); // Phase, nicht Erfassung
        Runde ajsZw = vr;
        ajsZw.verfahren = Wertungsverfahren::Ajs;
        QVERIFY(istAuswahlrunde(ajsZw));

        Turnier leer;
        QCOMPARE(indexDerPlatzierungsrunde(leer), -1);
        QVERIFY(!platzierungsrunde(leer));
        QVERIFY(!platzierungErreicht(leer));
        QVERIFY(!platzierungAusgewertet(leer));

        Turnier t = turnierMit(vr, 2, 3);
        QCOMPARE(indexDerPlatzierungsrunde(t), -1);
        QVERIFY(!platzierungErreicht(t));
        t.runden.push_back(er);
        QCOMPARE(indexDerPlatzierungsrunde(t), 1);
        QCOMPARE(platzierungsrunde(t), &t.runden[1]);
        QVERIFY(platzierungErreicht(t));
        QCOMPARE(platzierungAusgewertet(t), werteEndrundeImTurnier(t, t.runden[1]).auswertbar);
        QVERIFY(platzierungAusgewertet(t));
        t.runden[1].wertungen[0][0][0] = 0; // ein Platz fehlt
        QVERIFY(platzierungErreicht(t));
        QVERIFY(!platzierungAusgewertet(t));
        t.runden.push_back(vr); // danach noch eine Auswahlrunde (Altdatei): nicht erreicht
        QVERIFY(!platzierungErreicht(t));
        QCOMPARE(indexDerPlatzierungsrunde(t), 1);

        QCOMPARE(QString(erfassungsartKennung(Erfassungsart::Kreuze)), QStringLiteral("kreuze"));
        QCOMPARE(QString(erfassungsartKennung(Erfassungsart::Plaetze)), QStringLiteral("plaetze"));
        QCOMPARE(QString(erfassungsartKennung(Erfassungsart::AjsWerte)), QStringLiteral("ajs"));
    }

    // Statische Prüfung (Entwurf 5.1): Vergleiche mit Wertungsverfahren:: und
    // Rundenart::Endrunde außerhalb von kern/verfahren* nehmen nicht zu.
    void vergleicheNehmenNichtZu()
    {
        const QRegularExpression vergleich(QStringLiteral(
            "(==|!=)\\s*(Wertungsverfahren::\\w+|Rundenart::Endrunde)\\b"
            "|(Wertungsverfahren::\\w+|Rundenart::Endrunde)\\s*(==|!=)"
            "|case\\s+(Wertungsverfahren::\\w+|Rundenart::Endrunde)\\b"));
        const QString wurzel = QStringLiteral(TZ_QUELLEN);
        int gesamt = 0, kern = 0;
        QStringList funde;
        QDirIterator it(wurzel, {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString pfad = it.next();
            const QString rel = pfad.mid(wurzel.size() + 1);
            if (rel.startsWith(QLatin1String("kern/verfahren")))
                continue;
            QFile f(pfad);
            QVERIFY(f.open(QIODevice::ReadOnly));
            int hier = 0;
            for (const QByteArray &zeile : f.readAll().split('\n')) {
                QString z = QString::fromUtf8(zeile);
                const int kommentar = static_cast<int>(z.indexOf(QStringLiteral("//")));
                if (kommentar >= 0)
                    z = z.left(kommentar);
                for (auto m = vergleich.globalMatch(z); m.hasNext(); m.next())
                    ++hier;
            }
            if (hier) {
                gesamt += hier;
                kern += rel.startsWith(QLatin1String("kern/")) ? hier : 0;
                funde << QStringLiteral("%1 %2").arg(hier).arg(rel);
            }
        }
        funde.sort();
        qInfo().noquote() << "Vergleiche gesamt" << gesamt << "(höchstens" << kVergleicheHoechstens << "), im Kern" << kern
                          << "(höchstens" << kVergleicheImKernHoechstens << ")";
        QVERIFY2(gesamt <= kVergleicheHoechstens, qPrintable(funde.join(u'\n')));
        QVERIFY2(kern <= kVergleicheImKernHoechstens, qPrintable(funde.join(u'\n')));
        QVERIFY(gesamt > 0); // Pfad stimmt
    }
};

QTEST_GUILESS_MAIN(TestVerfahren)
#include "tst_verfahren.moc"
