// Testhilfe: meldet die mitgelieferten Regeldateien (regelwerk/*.json) an und
// bietet Kurzformen, die eine Fassung über ihre Kennung wählen ("2026",
// "2027"; leer = neueste mitgelieferte). Der Kern selbst kennt nur
// `const Regelwerk &` – die Kurzformen lösen die Kennung über den Katalog auf,
// sodass jeder Test zugleich die Regeldatei prüft.
#pragma once

#include "daten/regelwerkdatei.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/fundstellen.h"
#include "kern/gesamtergebnis.h"
#include "kern/qualifikation.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/sonderfaelle.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef TZ_REGELWERK_ORDNER
#error "TZ_REGELWERK_ORDNER fehlt (tests/CMakeLists.txt)"
#endif

namespace tz {

// Meldet die Regeldateien genau einmal an („construct on first use“).
// Früher geschah das in einer inline-Variablen bei der statischen
// Initialisierung vor main(); unter MSVC (Windows ARM64) stürzten genau die
// Tests mit dieser Hilfe ohne jede Ausgabe ab. Jetzt läuft die Anmeldung erst
// beim Anlegen der QCoreApplication (Q_COREAPP_STARTUP_FUNCTION unten) bzw.
// beim ersten tso() – nie während der statischen Initialisierung.
inline bool meldeTestRegelwerkeAn()
{
    static const bool ok = [] {
        const QString ordner = QStringLiteral(TZ_REGELWERK_ORDNER);
        const QFileInfo fi(ordner);
        if (!fi.isDir()) {
            std::fprintf(stderr, "Regelwerk: Ordner %s nicht gefunden oder nicht lesbar (TZ_REGELWERK_ORDNER)\n",
                         qPrintable(QDir::toNativeSeparators(ordner)));
            std::fflush(stderr);
            return false;
        }
        // Vorab-Zeile: stürzt das Laden ab, zeigt das Protokoll wenigstens, wo.
        std::fprintf(stderr, "Regelwerk: lade Regeldateien aus %s\n", qPrintable(QDir::toNativeSeparators(ordner)));
        std::fflush(stderr);
        QStringList m;
        const int n = meldeMitgelieferteRegelwerkeAn(&m, ordner);
#ifdef TZ_WDSF_REVISION7
        // „WDSF 2027“ im Stand vor AJS 24 (Revision 7, Vorgabe AJS 3.0). So steht es in
        // jeder vorher angelegten Veranstaltung: Diese Tests halten fest, dass AJS 3.0
        // unverändert rechnet und bedient wird.
        meldeMitgelieferteRegelwerkeAn(&m, QStringLiteral(TZ_WDSF_REVISION7));
#endif
        for (const QString &x : m)
            std::fprintf(stderr, "Regelwerk: %s\n", qPrintable(x));
        if (n == 0)
            std::fprintf(stderr, "Regelwerk: keine Regeldatei aus %s angemeldet\n", qPrintable(QDir::toNativeSeparators(ordner)));
        std::fflush(stderr);
        return n > 0 && m.isEmpty();
    }();
    return ok;
}

inline const Regelwerk &tso(const std::string &kennung = {})
{
    meldeTestRegelwerkeAn();
    const std::string k = kennung.empty() ? neuesteFassung(Verband::DTV) : kennung;
    const Regelwerk *r = findeRegelwerk(Verband::DTV, k);
    if (!r) {
        std::fprintf(stderr, "Regelwerk DTV „%s“ nicht geladen (Ordner %s)\n", k.c_str(),
                     qPrintable(QDir::toNativeSeparators(QStringLiteral(TZ_REGELWERK_ORDNER))));
        std::fflush(stderr);
        std::abort();
    }
    return *r;
}
// AJS 24 aus der mitgelieferten Regeldatei, auch wo TZ_WDSF_REVISION7 AJS 3.0 zur Vorgabe macht.
inline AjsRegeln ajs24Regeln()
{
    AjsRegeln a;
    QStringList fehler;
    QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json"));
    if (!f.open(QIODevice::ReadOnly)
        || !leseAjsRegeln(QJsonDocument::fromJson(f.readAll()).object()["regeln"].toObject()["ajs"].toObject(), a, &fehler))
        qFatal("AJS 24 nicht lesbar: %s", qPrintable(fehler.join(QLatin1Char(' '))));
    return a;
}

// tso("2027"): ohne std::string-Temporäre, sonst hält GCC 13 die zurückgegebene
// Referenz für baumelnd (-Wdangling-reference). Das Regelwerk lebt bis Programmende.
inline const Regelwerk &tso(const char *kennung) { return tso(std::string(kennung)); }

// --- Kurzformen mit Fassungskennung ---------------------------------------
inline std::vector<GeplanteRunde> schlageRundenfolgeVor(int p, bool gl = true, const std::string &k = {})
{
    return schlageRundenfolgeVor(p, gl, tso(k));
}
inline int kreuzvorgabeErsteRunde(int p, const std::string &k = {}) { return kreuzvorgabeErsteRunde(p, tso(k)); }
inline std::string pruefeSternchen(const std::string &f, int p, int g, const std::string &k = {})
{
    return pruefeSternchen(f, p, g, tso(k));
}
inline Pausenvorgabe pausenvorgabe(const Turnier &t, int ri, const std::string &k = {}) { return pausenvorgabe(t, ri, tso(k)); }
inline std::vector<Pruefhinweis> pruefeSchrittbegrenzung(const Turnier &t, const std::string &k = {})
{
    return pruefeSchrittbegrenzung(t, tso(k));
}
inline Schnittanalyse schnittanalyse(const Turnier &t, int ri, const std::string &k = {}) { return schnittanalyse(t, ri, tso(k)); }
inline bool legeErsteRundeAn(Turnier &t, bool nurAnwesende, std::string *f = nullptr, const std::string &k = {})
{
    return legeErsteRundeAn(t, nurAnwesende, tso(k), f);
}
inline bool legeNaechsteRundeAn(Turnier &t, int ri, int n, Rundenart art, std::string *f = nullptr, const std::string &k = {})
{
    return legeNaechsteRundeAn(t, ri, n, art, tso(k), f);
}
inline Rundenart zielFuerSchnitt(const Turnier &t, int ri, int p, const std::string &k = {})
{
    return zielFuerSchnitt(t, ri, p, tso(k));
}
inline Stichrundenergebnis werteStichrunde(const std::vector<TanzWertungen> &w, const std::vector<int> &sn, int frei, int taenze,
                                           const std::string &k = {})
{
    return werteStichrunde(w, sn, frei, taenze, tso(k));
}
inline NaechsteRunde bestimmeNaechsteRunde(const Vorrundenergebnis &e, int teiler, const Rundenlage &l, const std::string &k = {})
{
    return bestimmeNaechsteRunde(e, teiler, l, tso(k));
}
inline Kreuzauswertung werteKreuzrunde(const Turnier &t, int ri, const std::string &k = {}) { return werteKreuzrunde(t, ri, tso(k)); }
inline std::vector<int> qualifizierte(const Turnier &t, int ri, const std::string &k = {}) { return qualifizierte(t, ri, tso(k)); }
inline Schnittanalyse analysiereSchnitte(const Vorrundenergebnis &e, int teiler, const Schnittrahmen &r, const std::string &k = {})
{
    return analysiereSchnitte(e, teiler, r, tso(k));
}
inline int hoechstzahlZwischenrunden(int paare, const std::string &k = {}) { return hoechstzahlZwischenrunden(paare, tso(k)); }
inline std::string gleichstandPlatzEinsHinweis(const std::string &k) { return gleichstandPlatzEinsHinweis(tso(k)); }
inline std::string gleichstandPlatzEinsVermerk(const std::string &k) { return gleichstandPlatzEinsVermerk(tso(k)); }
inline std::string fundstelle(const std::string &k, Fundstelle f) { return fundstelle(tso(k), f); }
inline std::string tsoFundstelle(const std::string &k, Fundstelle f) { return tsoFundstelle(tso(k), f); }
inline bool regelGilt(const std::string &k, Fundstelle f) { return regelGilt(tso(k), f); }
inline std::string geschlagenHinweis(const std::string &k) { return geschlagenHinweis(tso(k)); }
inline std::vector<Pruefhinweis> pruefeWertungsrichterAusfall(int v, int a, int s, const std::string &k = {})
{
    return pruefeWertungsrichterAusfall(v, a, s, tso(k));
}
inline Ersatzpruefung pruefeWertungsrichterErsatz(bool b, bool c, const std::string &k = {})
{
    return pruefeWertungsrichterErsatz(b, c, tso(k));
}
inline WrZahlPruefung pruefeWertungsrichterzahl(int n, const std::vector<int> &z, bool g, const std::string &name,
                                                const std::string &k = {})
{
    return pruefeWertungsrichterzahl(n, z, g, name, tso(k));
}
inline void bestaetigeGenehmigungWrZahl(Turnier &t, const std::string &j, const std::string &d, const std::string &k)
{
    bestaetigeGenehmigungWrZahl(t, j, d, tso(k));
}

} // namespace tz

// Anmeldung vor dem ersten Testfall, aber erst in main():
// - QTEST_MAIN/QTEST_GUILESS_MAIN: sobald die (Core-)Application steht
//   (Q_COREAPP_STARTUP_FUNCTION; die Registrierung ist nur ein Eintrag in
//   Qts Startliste und greift auf nichts Eigenes zu);
// - QTEST_APPLESS_MAIN (ohne Application): als erste Anweisung in main();
//   dafür wird das Makro hier über Qts QTEST_MAIN_WRAPPER neu definiert
//   (<QTest> ist oben schon eingebunden, die Test-Datei nutzt das Makro am Ende).
inline void tzTestRegelwerkeBeimStart() { tz::meldeTestRegelwerkeAn(); }
Q_COREAPP_STARTUP_FUNCTION(tzTestRegelwerkeBeimStart)

#ifdef QTEST_APPLESS_MAIN
#undef QTEST_APPLESS_MAIN
#endif
#define QTEST_APPLESS_MAIN(TestObject) QTEST_MAIN_WRAPPER(TestObject, tz::meldeTestRegelwerkeAn();)
