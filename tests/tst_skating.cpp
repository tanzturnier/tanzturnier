// Tests für die Skating-/Majoritätsauswertung (src/kern/skating.*).
//
// Alle Testfälle mit Ausnahme der ausdrücklich als SELBST KONSTRUIERT
// gekennzeichneten stammen aus öffentlichen Quellen:
//
//   [TSO]  DTV Turnier- und Sportordnung, Anhang 2 "Majoritätssystem";
//          Abbildungsnummern nach der Fassung ab 01.01.2027 (S. 203–215),
//          Daten A–P am 2026-12-19 mit dieser Fassung verglichen: identisch
//          (Beispiele A–P), http://tso.turnierprotokoll.de/tso_anh2.htm
//   [DP]   dancepartner.com, "The Skating System" (Beispiele zu Rule 5–11 und
//          "Final Example")
//   [WIKI] Wikipedia, "Skating system" (en) bzw. "Skatingsystem" (de),
//          Abschnitt "Examples"/"Beispiele"
//
// Die Tabellen sind so abgeschrieben, wie sie in der Quelle stehen: eine Zeile
// je Paar (Startnummer im Kommentar), Spalten = Wertungsrichter bzw. Tänze.
// Die Umstellung auf die Ausrichtung der Schnittstelle erledigen die Helfer.

#include "kern/skating.h"
#include "kern/sonderfaelle.h"

#include <QString>
#include <QtTest>

#include <string>
#include <vector>

using tz::TanzWertungen;

namespace {

using Tabelle = std::vector<std::vector<double>>;     // [paar][tanz] wie in der Quelle
using Endrunde = std::vector<TanzWertungen>;          // [tanz][paar][wr]
using Plaetze = std::vector<double>;
using Regeln = std::vector<int>;

// [paar][tanz] → [tanz][paar]
Tabelle transponiere(const Tabelle &t)
{
    if (t.empty())
        return {};
    Tabelle r(t.front().size(), std::vector<double>(t.size()));
    for (size_t p = 0; p < t.size(); ++p)
        for (size_t d = 0; d < t[p].size(); ++d)
            r[d][p] = t[p][d];
    return r;
}

// Zeilen mit allen Wertungen eines Paares über alle Tänze hintereinander
// (TSO-Tabellen M, N, P: je Tanz die WR A–E) → [tanz][paar][wr]
Endrunde zerlege(const std::vector<std::vector<int>> &zeilen, int wrJeTanz)
{
    const size_t taenze = zeilen.front().size() / wrJeTanz;
    Endrunde r(taenze, TanzWertungen(zeilen.size()));
    for (size_t p = 0; p < zeilen.size(); ++p)
        for (size_t d = 0; d < taenze; ++d)
            r[d][p].assign(zeilen[p].begin() + d * wrJeTanz,
                           zeilen[p].begin() + (d + 1) * wrJeTanz);
    return r;
}

// Geteilt ist ein Platz, wenn ein anderes Paar denselben Platz hat.
bool istGeteilt(const Plaetze &plaetze, size_t paar)
{
    for (size_t i = 0; i < plaetze.size(); ++i)
        if (i != paar && plaetze[i] == plaetze[paar])
            return true;
    return false;
}

QString vergleiche(const Plaetze &ist, const Plaetze &soll, const char *was)
{
    if (ist.size() != soll.size())
        return QStringLiteral("%1: %2 statt %3 Einträge").arg(was).arg(ist.size()).arg(soll.size());
    QString fehler;
    for (size_t i = 0; i < soll.size(); ++i)
        if (ist[i] != soll[i])
            fehler += QStringLiteral("%1: Paar-Index %2 hat %3, erwartet %4\n")
                          .arg(was).arg(i).arg(ist[i]).arg(soll[i]);
    return fehler;
}

} // namespace

class TstSkating : public QObject
{
    Q_OBJECT

private slots:
    void einzeltanz_data();
    void einzeltanz();

    void platztabelle_data();
    void platztabelle();

    void endrunde_data();
    void endrunde();

    void regel11BleibtGeteilt();

    void pruefeEndrunde_data();
    void pruefeEndrunde();

    // Fälle aus docs/pruefung-regelkern.md, Anhang B
    void b1HalbePlaetzeInRegel10();
    void b5UngleichePaarzahlOhneAbsturz();
    void b7Robustheit();
    void b8Regel10Und11TeilweiseTrennung();
    void b10LiftPruefung();
};

// ---------------------------------------------------------------------------
// Regeln 5–8: ein einzelner Tanz über werteTanz
// ---------------------------------------------------------------------------

void TstSkating::einzeltanz_data()
{
    QTest::addColumn<TanzWertungen>("wertungen"); // [paar][wr]
    QTest::addColumn<Plaetze>("erwartet");

    // [TSO] Abbildung 1: Beispiel A – Regel 5
    QTest::newRow("TSO A (Regel 5)") << TanzWertungen{
        {1, 5, 1, 1, 2}, // 11
        {2, 2, 5, 4, 1}, // 21
        {3, 3, 3, 2, 3}, // 31
        {4, 4, 2, 3, 4}, // 41
        {5, 1, 4, 5, 5}, // 51
        {6, 6, 6, 6, 6}, // 61
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [TSO] Abbildung 2: Beispiel B – Regel 6
    QTest::newRow("TSO B (Regel 6)") << TanzWertungen{
        {1, 1, 1, 4, 4}, // 12
        {3, 2, 2, 1, 1}, // 22
        {2, 5, 5, 2, 2}, // 32
        {4, 3, 4, 5, 3}, // 42
        {5, 4, 3, 3, 5}, // 52
        {6, 6, 6, 6, 6}, // 62
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [TSO] Abbildung 3: Beispiel C – Regel 7a
    QTest::newRow("TSO C (Regel 7a)") << TanzWertungen{
        {1, 1, 1, 5, 5}, // 13
        {2, 2, 5, 1, 4}, // 23
        {5, 5, 2, 2, 2}, // 33
        {3, 3, 4, 6, 1}, // 43
        {4, 4, 3, 3, 3}, // 53
        {6, 6, 6, 4, 6}, // 63
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [TSO] Abbildung 4: Beispiel D – Regel 7b
    QTest::newRow("TSO D (Regel 7b)") << TanzWertungen{
        {2, 1, 5, 1, 1}, // 14
        {1, 2, 2, 5, 5}, // 24
        {5, 6, 1, 2, 2}, // 34
        {3, 3, 3, 3, 6}, // 44
        {4, 4, 4, 6, 4}, // 54
        {6, 5, 6, 4, 3}, // 64
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [TSO 2026] Beispiel D2 – Regel 7c und 7d (24 und 34 teilen 2./3.); in der
    // Fassung 2027 nicht mehr abgedruckt, Regel 7c/7d unverändert
    QTest::newRow("TSO D2 (Regel 7c/7d, geteilt)") << TanzWertungen{
        {2, 1, 5, 1, 1}, // 14
        {1, 2, 2, 5, 5}, // 24
        {5, 5, 1, 2, 2}, // 34
        {3, 3, 3, 3, 6}, // 44
        {4, 4, 4, 6, 4}, // 54
        {6, 6, 6, 4, 3}, // 64
    } << Plaetze{1, 2.5, 2.5, 4, 5, 6};

    // [TSO] Abbildung 5: Beispiel E – Regel 8
    QTest::newRow("TSO E (Regel 8)") << TanzWertungen{
        {1, 1, 3, 2, 3}, // 15
        {6, 5, 4, 1, 1}, // 25
        {2, 4, 1, 5, 5}, // 35
        {4, 2, 5, 6, 2}, // 45
        {5, 6, 2, 3, 4}, // 55
        {3, 3, 6, 4, 6}, // 65
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [WIKI] "Results with a Clear Majority for Each Place"
    QTest::newRow("WIKI klare Majorität") << TanzWertungen{
        {1, 1, 2, 1, 2}, // 11
        {2, 2, 1, 3, 1}, // 12
        {3, 3, 3, 2, 3}, // 13
    } << Plaetze{1, 2, 3};

    // [WIKI] "Multiple majorities"
    QTest::newRow("WIKI mehrere Majoritäten") << TanzWertungen{
        {1, 1, 1, 5, 2}, // 11
        {2, 3, 3, 1, 1}, // 12
        {3, 2, 2, 2, 5}, // 13
        {4, 4, 5, 3, 3}, // 14
        {5, 5, 4, 4, 4}, // 15
    } << Plaetze{1, 2, 3, 4, 5};

    // [WIKI] "No majority"
    QTest::newRow("WIKI keine Majorität") << TanzWertungen{
        {1, 1, 2, 2, 3}, // 11
        {2, 2, 1, 1, 2}, // 12
        {3, 3, 3, 3, 1}, // 13
    } << Plaetze{2, 1, 3};

    // [WIKI] "Shared places and wins with 2nd place"
    QTest::newRow("WIKI geteilte Plätze") << TanzWertungen{
        {1, 1, 3, 3, 4}, // 11
        {2, 2, 2, 2, 2}, // 12
        {3, 3, 4, 1, 1}, // 13
        {4, 4, 1, 4, 3}, // 14
    } << Plaetze{2.5, 1, 2.5, 4};

    // [WIKI] "Common mistakes"
    QTest::newRow("WIKI häufige Fehler") << TanzWertungen{
        {1, 1, 1, 2, 5}, // 11
        {2, 4, 5, 1, 2}, // 12
        {5, 2, 2, 5, 1}, // 13
        {3, 3, 3, 3, 3}, // 14
        {4, 5, 4, 4, 4}, // 15
    } << Plaetze{1, 2, 3, 4, 5};

    // [DP] Rule 5, Waltz 51–56 (die Quelle druckt die letzte Startnummer
    // versehentlich noch einmal als "55")
    QTest::newRow("DP Rule 5 (51-56)") << TanzWertungen{
        {1, 1, 1, 2, 1}, // 51
        {4, 2, 2, 1, 2}, // 52
        {3, 3, 3, 5, 4}, // 53
        {2, 4, 5, 4, 3}, // 54
        {5, 6, 4, 3, 5}, // 55
        {6, 5, 6, 6, 6}, // 56
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [DP] Rule 6, Waltz 61–66
    QTest::newRow("DP Rule 6 (61-66)") << TanzWertungen{
        {1, 1, 2, 1, 4, 2, 1}, // 61
        {6, 2, 1, 5, 2, 1, 2}, // 62
        {2, 4, 3, 3, 6, 3, 3}, // 63
        {3, 3, 5, 2, 1, 5, 4}, // 64
        {4, 5, 6, 4, 3, 6, 5}, // 65
        {5, 6, 4, 6, 5, 4, 6}, // 66
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [DP] Rule 7, Waltz 71–76
    QTest::newRow("DP Rule 7 (71-76)") << TanzWertungen{
        {3, 1, 6, 1, 1, 2, 1}, // 71
        {2, 2, 1, 5, 3, 1, 3}, // 72
        {1, 5, 4, 2, 2, 6, 2}, // 73
        {5, 4, 2, 4, 6, 5, 4}, // 74
        {4, 6, 3, 3, 5, 4, 6}, // 75
        {6, 3, 5, 6, 4, 3, 5}, // 76
    } << Plaetze{1, 2, 3, 4, 5, 6};

    // [DP] Rule 8, Waltz 81–86
    QTest::newRow("DP Rule 8 (81-86)") << TanzWertungen{
        {3, 3, 3, 2, 5, 2, 3}, // 81
        {4, 4, 4, 3, 2, 3, 2}, // 82
        {2, 2, 6, 6, 4, 1, 4}, // 83
        {1, 6, 1, 5, 1, 4, 6}, // 84
        {5, 5, 5, 1, 3, 6, 1}, // 85
        {6, 1, 2, 4, 6, 5, 5}, // 86
    } << Plaetze{1, 2, 3, 4, 5, 6};
}

void TstSkating::einzeltanz()
{
    QFETCH(TanzWertungen, wertungen);
    QFETCH(Plaetze, erwartet);

    // Abschrift plausibel: jeder WR vergibt jeden Platz genau einmal.
    QVERIFY(tz::pruefeEndrunde({wertungen}).empty());

    const QString fehler = vergleiche(tz::werteTanz(wertungen), erwartet, "Platz");
    QVERIFY2(fehler.isEmpty(), qPrintable(fehler));
}

// ---------------------------------------------------------------------------
// Regeln 9 und 10 auf fertigen Platztabellen, ohne Einzelwertungen
// ---------------------------------------------------------------------------

void TstSkating::platztabelle_data()
{
    QTest::addColumn<Tabelle>("tabelle");   // [paar][tanz]
    QTest::addColumn<Plaetze>("summen");    // Spalte "Summe" der Quelle
    QTest::addColumn<Plaetze>("erwartet");  // Spalte "Ergebnis"
    QTest::addColumn<Regeln>("regeln");     // 0 = nicht prüfen

    // [TSO] Abbildung 6: Beispiel F – Regel 9a
    QTest::newRow("TSO F (Regel 9a)") << Tabelle{
        {1, 2, 1, 2, 2}, // 16
        {3, 1, 2, 1, 4}, // 26
        {2, 3, 3, 3, 3}, // 36
        {4, 4, 4, 4, 1}, // 46
        {5, 5, 5, 5, 6}, // 56
        {6, 6, 6, 6, 5}, // 66
    } << Plaetze{8, 11, 14, 17, 26, 29} << Plaetze{1, 2, 3, 4, 5, 6}
      << Regeln{9, 9, 9, 9, 9, 9};

    // [TSO] Abbildung 7: Beispiel G – Regel 10a und 10d (nur vier Tänze)
    QTest::newRow("TSO G (Regel 10a/10d)") << Tabelle{
        {1, 1, 2, 5}, // 17
        {3, 3, 1, 2}, // 27
        {2, 5, 4, 4}, // 37
        {4, 2, 3, 6}, // 47
        {6, 6, 5, 1}, // 57
        {5, 4, 6, 3}, // 67
    } << Plaetze{9, 9, 15, 15, 18, 18} << Plaetze{1, 2, 4, 3, 6, 5}
      << Regeln{10, 10, 10, 10, 10, 10};

    // [TSO] Abbildung 8: Beispiel H – Regel 10b (erster Satz) und 10d
    QTest::newRow("TSO H (Regel 10b erster Satz)") << Tabelle{
        {3, 1, 1, 1, 1}, // 18
        {2, 2, 3, 2, 6}, // 28
        {1, 4, 2, 5, 3}, // 38
        {4, 5, 6, 4, 2}, // 48
        {5, 3, 5, 3, 5}, // 58
        {6, 6, 4, 6, 4}, // 68
    } << Plaetze{7, 15, 15, 21, 21, 26} << Plaetze{1, 2, 3, 4, 5, 6}
      << Regeln{9, 10, 10, 10, 10, 9};

    // [TSO] Abbildung 9: Beispiel J – Regel 10b (zweiter Satz) und 10d
    QTest::newRow("TSO J (Regel 10b zweiter Satz)") << Tabelle{
        {1, 1, 2, 3, 2}, // 19
        {3, 4, 1, 2, 1}, // 29
        {2, 2, 3, 1, 3}, // 39
        {6, 3, 4, 5, 5}, // 49
        {5, 5, 5, 4, 4}, // 59
        {4, 6, 6, 6, 6}, // 69
    } << Plaetze{9, 11, 11, 23, 23, 28} << Plaetze{1, 2, 3, 4, 5, 6}
      << Regeln{9, 10, 10, 10, 10, 9};

    // [TSO] Abbildung 10: Beispiel K – Regel 10c
    QTest::newRow("TSO K (Regel 10c)") << Tabelle{
        {2, 1, 5, 3, 2}, // 20
        {1, 2, 2, 6, 6}, // 30
        {6, 6, 1, 1, 3}, // 40
        {4, 4, 4, 4, 1}, // 50
        {5, 3, 3, 2, 4}, // 60
        {3, 5, 6, 5, 5}, // 70
    } << Plaetze{13, 17, 17, 17, 17, 24} << Plaetze{1, 2, 3, 4, 5, 6}
      << Regeln{9, 10, 10, 10, 10, 9};

    // Beispiele L1–L4: Regel 10 trennt nicht, die Quelle verweist auf Regel 11.
    // Ohne Einzelwertungen bleibt der Platz geteilt (Mittelwert).

    // [TSO] Abbildung 11: Beispiel L1 – Regel 10e1 (beide zwei Tänze gewonnen)
    QTest::newRow("TSO L1 (Regel 10e1)") << Tabelle{
        {1, 1, 2, 4, 5}, // 21
        {4, 4, 3, 1, 1}, // 31
        {2, 5, 4, 2, 2}, // 41
        {3, 6, 1, 3, 3}, // 51
        {5, 2, 5, 6, 4}, // 61
        {6, 3, 6, 5, 6}, // 71
    } << Plaetze{13, 13, 15, 16, 22, 26} << Plaetze{1.5, 1.5, 3, 4, 5, 6}
      << Regeln{0, 0, 9, 9, 9, 9};

    // [TSO] Abbildung 12: Beispiel L2 – Regel 10e2 (keiner hat einen Tanz gewonnen)
    QTest::newRow("TSO L2 (Regel 10e2)") << Tabelle{
        {3, 3, 4, 2, 2}, // 22
        {2, 2, 3, 4, 3}, // 32
        {1, 6, 1, 3, 4}, // 42
        {4, 4, 2, 5, 1}, // 52
        {5, 5, 5, 1, 6}, // 62
        {6, 1, 6, 6, 5}, // 72
    } << Plaetze{14, 14, 15, 16, 22, 24} << Plaetze{1.5, 1.5, 3, 4, 5, 6}
      << Regeln{0, 0, 9, 9, 9, 9};

    // [TSO] Abbildung 13: Beispiel L3 – Regel 10e3 (gleiche Anzahl und Summe)
    QTest::newRow("TSO L3 (Regel 10e3)") << Tabelle{
        {1, 1, 3, 1, 2}, // 23
        {2, 2, 1, 3, 3}, // 33
        {3, 3, 2, 2, 1}, // 43
        {4, 4, 5, 4, 6}, // 53
        {6, 6, 4, 5, 5}, // 63
        {5, 5, 6, 6, 4}, // 73
    // Summe von 53: Die Quelle (HTML und PDF, auch Fassung 2027) druckt 22, die Tanzplätze
    // 4+4+5+4+6 ergeben aber 23 – Rechenfehler in der Quelle, für den Platz
    // ohne Bedeutung (53 ist in beiden Fällen Vierter).
    } << Plaetze{8, 11, 11, 23, 26, 26} << Plaetze{1, 2.5, 2.5, 4, 5.5, 5.5}
      << Regeln{9, 0, 0, 9, 0, 0};

    // [TSO] Abbildung 14: Beispiel L4 – Regel 10e4 (keiner hat "2. oder besser");
    // im Quickstep teilen 64 und 74 den 5./6. Platz (5½)
    QTest::newRow("TSO L4 (Regel 10e4)") << Tabelle{
        {1, 1, 1, 1, 1},   // 24
        {3, 4, 3, 5, 3},   // 34
        {4, 3, 4, 3, 4},   // 44
        {6, 2, 5, 6, 2},   // 54
        {2, 5, 6, 2, 5.5}, // 64
        {5, 6, 2, 4, 5.5}, // 74
    } << Plaetze{5, 18, 18, 21, 20.5, 22.5} << Plaetze{1, 2.5, 2.5, 5, 4, 6}
      << Regeln{9, 0, 0, 9, 9, 9};

    // [DP] Rule 9, "Final Summary" 91–98
    QTest::newRow("DP Rule 9 (91-98)") << Tabelle{
        {1, 1, 1, 1, 1}, // 91
        {4, 2, 2, 2, 2}, // 92
        {2, 3, 3, 3, 3}, // 93
        {5, 5, 6, 4, 5}, // 94
        {3, 4, 5, 7, 7}, // 95
        {6, 7, 4, 5, 6}, // 96
        {7, 6, 7, 6, 4}, // 97
        {8, 8, 8, 8, 8}, // 98
    } << Plaetze{5, 12, 14, 25, 26, 28, 30, 40} << Plaetze{1, 2, 3, 4, 5, 6, 7, 8}
      << Regeln{9, 9, 9, 9, 9, 9, 9, 9};

    // [DP] Rule 10, erstes Beispiel 101–106 (W, T, F)
    QTest::newRow("DP Rule 10 (101-106, 3 Tänze)") << Tabelle{
        {1, 1, 3}, // 101
        {2, 2, 1}, // 102
        {6, 4, 2}, // 103
        {5, 3, 4}, // 104
        {4, 5, 5}, // 105
        {3, 6, 6}, // 106
    } << Plaetze{5, 5, 12, 12, 14, 15} << Plaetze{1, 2, 3, 4, 5, 6}
      << Regeln{10, 10, 10, 10, 9, 9};

    // [DP] Rule 10, zweites Beispiel 101–106 (W, T, F, Q; vier Paare mit 12)
    QTest::newRow("DP Rule 10 (101-106, 4 Tänze)") << Tabelle{
        {1, 6, 4, 1}, // 101
        {6, 2, 2, 2}, // 102
        {2, 1, 6, 3}, // 103
        {3, 4, 1, 4}, // 104
        {5, 3, 5, 5}, // 105
        {4, 5, 3, 6}, // 106
    } << Plaetze{12, 12, 12, 12, 18, 18} << Plaetze{1, 2, 3, 4, 5, 6}
      << Regeln{10, 10, 10, 10, 10, 10};

    // [DP] Rule 10, "another example" 101–107: 101 und 103 bleiben nach Regel 10
    // gleichauf ("R11" in der Quelle); ohne Einzelwertungen geteilt 5./6.
    QTest::newRow("DP Rule 10 (101-107, R11 offen)") << Tabelle{
        {7, 6, 5, 6, 5}, // 101
        {1, 3, 2, 1, 1}, // 102
        {5, 5, 6, 7, 6}, // 103
        {6, 7, 7, 5, 7}, // 104
        {4, 4, 3, 3, 3}, // 105
        {3, 2, 4, 4, 4}, // 106
        {2, 1, 1, 2, 2}, // 107
    } << Plaetze{29, 8, 29, 32, 17, 17, 8} << Plaetze{5.5, 1, 5.5, 7, 3, 4, 2}
      << Regeln{0, 10, 0, 9, 10, 10, 10};
}

void TstSkating::platztabelle()
{
    QFETCH(Tabelle, tabelle);
    QFETCH(Plaetze, summen);
    QFETCH(Plaetze, erwartet);
    QFETCH(Regeln, regeln);

    const auto plaetze = tz::werteSumme(transponiere(tabelle), {});
    QCOMPARE(plaetze.size(), erwartet.size());

    Plaetze summeIst, platzIst;
    for (const auto &p : plaetze) {
        summeIst.push_back(p.summe);
        platzIst.push_back(p.platz);
    }
    QString fehler = vergleiche(summeIst, summen, "Summe") + vergleiche(platzIst, erwartet, "Platz");
    for (size_t i = 0; i < plaetze.size(); ++i) {
        if (plaetze[i].geteilt != istGeteilt(erwartet, i))
            fehler += QStringLiteral("geteilt: Paar-Index %1 falsch\n").arg(i);
        if (regeln[i] != 0 && plaetze[i].regel != regeln[i])
            fehler += QStringLiteral("Regel: Paar-Index %1 hat %2, erwartet %3\n")
                          .arg(i).arg(plaetze[i].regel).arg(regeln[i]);
    }
    QVERIFY2(fehler.isEmpty(), qPrintable(fehler));
}

// ---------------------------------------------------------------------------
// Vollständige Endrunden mit Einzelwertungen (Regeln 5–11) über werteEndrunde
// ---------------------------------------------------------------------------

void TstSkating::endrunde_data()
{
    QTest::addColumn<Endrunde>("wertungen");
    QTest::addColumn<Tabelle>("tanzplaetze"); // [paar][tanz] wie in der Quelle
    QTest::addColumn<Plaetze>("erwartet");
    QTest::addColumn<Regeln>("regeln");

    // [TSO] Abbildung 15: Beispiel M – Regel 11a, 11b und 11c.
    // Wertungen: Tabelle "Wertungen der Wertungsrichter" (je Tanz WR A–E,
    // Tänze LW, T, WW, SL, Q); Tanzplätze und Ergebnis aus der Endausrechnung,
    // Regel 11 für 25/35 (um Platz 1) und 65/75 (um Platz 5).
    QTest::newRow("TSO M (Regel 11a-c)")
        << zerlege({
               {1, 1, 2, 5, 3, 1, 2, 2, 3, 4, 1, 1, 2, 2, 3, 2, 2, 5, 1, 5, 2, 6, 2, 6, 1}, // 25
               {2, 2, 5, 2, 5, 5, 3, 1, 2, 2, 3, 2, 1, 1, 2, 1, 1, 2, 5, 2, 1, 5, 1, 5, 2}, // 35
               {4, 5, 3, 1, 1, 3, 1, 3, 1, 3, 5, 3, 3, 6, 1, 5, 6, 3, 2, 3, 3, 2, 4, 2, 4}, // 45
               {3, 3, 6, 3, 6, 4, 4, 4, 4, 1, 2, 6, 6, 3, 4, 3, 3, 1, 3, 6, 5, 1, 5, 1, 3}, // 55
               {6, 6, 1, 4, 4, 2, 5, 5, 5, 5, 4, 4, 5, 5, 6, 6, 4, 6, 6, 4, 4, 4, 6, 3, 6}, // 65
               {5, 4, 4, 6, 2, 6, 6, 6, 6, 6, 6, 5, 4, 4, 5, 4, 5, 4, 4, 1, 6, 3, 3, 4, 5}, // 75
           }, 5)
        << Tabelle{
               {1, 1, 1.5, 2, 2}, // 25
               {2, 2, 1.5, 1, 1}, // 35
               {3, 3, 3, 4, 4},   // 45
               {4, 4, 4, 3, 3},   // 55
               {5, 5, 5.5, 6, 6}, // 65
               {6, 6, 5.5, 5, 5}, // 75
           }
        << Plaetze{2, 1, 3, 4, 6, 5} << Regeln{11, 11, 9, 9, 11, 11};

    // [TSO] Abbildung 16/17: Beispiel N – Regel 11b. 36/46/56 punktgleich für
    // Platz 2; Regel 10 setzt 56 auf Platz 4, Regel 11 trennt 36 und 46.
    QTest::newRow("TSO N (Regel 11b)")
        << zerlege({
               {1, 1, 2, 5, 3, 1, 2, 2, 3, 4, 1, 1, 1, 1, 1, 1, 1, 2, 5, 2, 1, 5, 1, 5, 2}, // 26
               {2, 2, 5, 2, 5, 5, 3, 1, 2, 2, 2, 3, 4, 5, 6, 5, 6, 3, 2, 3, 3, 2, 4, 2, 4}, // 36
               {3, 3, 6, 3, 6, 4, 4, 4, 4, 1, 3, 4, 5, 6, 2, 2, 2, 5, 1, 5, 2, 6, 2, 6, 1}, // 46
               {4, 5, 3, 1, 1, 3, 1, 3, 1, 3, 4, 5, 6, 2, 3, 3, 3, 1, 3, 6, 5, 1, 5, 1, 3}, // 56
               {6, 6, 1, 4, 4, 2, 5, 5, 5, 5, 5, 2, 2, 3, 4, 4, 5, 4, 4, 1, 6, 3, 3, 4, 5}, // 66
               {5, 4, 4, 6, 2, 6, 6, 6, 6, 6, 6, 6, 3, 4, 5, 6, 4, 6, 6, 4, 4, 4, 6, 3, 6}, // 76
           }, 5)
        << Tabelle{
               {1, 1, 1, 1, 1}, // 26
               {2, 2, 4, 4, 4}, // 36
               {4, 4, 4, 2, 2}, // 46
               {3, 3, 4, 3, 3}, // 56
               {5, 5, 2, 5, 5}, // 66
               {6, 6, 6, 6, 6}, // 76
           }
        << Plaetze{1, 2, 3, 4, 5, 6} << Regeln{9, 11, 11, 10, 9, 9};

    // [TSO] Abbildung 18/19: Beispiel P – Regel 11d. 37/47/57 nach Regel 10
    // gleichauf für Platz 2; Regel 11 gibt 37 Platz 2, danach trennt Regel 10
    // (zweite Anwendung) 47 und 57.
    QTest::newRow("TSO P (Regel 11d)")
        << zerlege({
               {2, 2, 5, 2, 5, 1, 2, 2, 3, 4, 1, 1, 1, 1, 1, 3, 3, 1, 3, 6, 2, 6, 2, 6, 1}, // 27
               {3, 3, 6, 3, 6, 3, 1, 3, 1, 3, 2, 3, 4, 5, 6, 1, 1, 2, 5, 2, 4, 4, 6, 3, 6}, // 37
               {4, 5, 3, 1, 1, 2, 5, 5, 5, 5, 3, 4, 5, 6, 2, 4, 5, 4, 4, 1, 1, 5, 1, 5, 2}, // 47
               {1, 1, 2, 5, 3, 4, 4, 4, 4, 1, 4, 5, 6, 2, 3, 5, 6, 3, 2, 3, 6, 3, 3, 4, 5}, // 57
               {6, 6, 1, 4, 4, 6, 6, 6, 6, 6, 5, 2, 2, 3, 4, 2, 2, 5, 1, 5, 5, 1, 5, 1, 4}, // 67
               {5, 4, 4, 6, 2, 5, 3, 1, 2, 2, 6, 6, 3, 4, 5, 6, 4, 6, 6, 4, 3, 2, 4, 2, 3}, // 77
           }, 5)
        << Tabelle{
               {2, 1, 1, 3, 2}, // 27
               {4, 3, 4, 1, 6}, // 37
               {3, 5, 4, 5, 1}, // 47
               {1, 4, 4, 4, 5}, // 57
               {5, 6, 2, 2, 4}, // 67
               {6, 2, 6, 6, 3}, // 77
           }
        << Plaetze{1, 2, 3, 4, 5, 6} << Regeln{9, 11, 10, 10, 9, 9};

    // [DP] Rule 11, Beispiel 111–115 (Waltz und Quickstep, 7 WR): 112 und 114
    // punktgleich für Platz 3, Regel 11 über 14 Wertungen gibt 114 den 3. Platz.
    QTest::newRow("DP Rule 11 (111-115)")
        << Endrunde{
               {
                   // Waltz
                   {1, 1, 1, 1, 1, 1, 1}, // 111
                   {5, 3, 5, 4, 3, 3, 3}, // 112
                   {4, 5, 4, 5, 5, 5, 4}, // 113
                   {3, 4, 3, 3, 4, 4, 5}, // 114
                   {2, 2, 2, 2, 2, 2, 2}, // 115
               },
               {
                   // Quickstep
                   {1, 1, 1, 1, 2, 1, 1}, // 111
                   {5, 3, 3, 4, 3, 4, 4}, // 112
                   {4, 5, 5, 5, 5, 5, 5}, // 113
                   {3, 4, 4, 3, 4, 3, 3}, // 114
                   {2, 2, 2, 2, 1, 2, 2}, // 115
               },
           }
        << Tabelle{
               {1, 1}, // 111
               {3, 4}, // 112
               {5, 5}, // 113
               {4, 3}, // 114
               {2, 2}, // 115
           }
        << Plaetze{1, 4, 5, 3, 2} << Regeln{9, 11, 9, 11, 9};

    // [DP] "Final Example" 111–118 (Foxtrot und Tango, 5 WR): drei Paarungen
    // nach Regel 11 (115/116, 111/118, 112/113), 117 nach Regel 10 auf Platz 8.
    QTest::newRow("DP Final Example (111-118)")
        << Endrunde{
               {
                   // Foxtrot
                   {2, 5, 6, 6, 4}, // 111
                   {6, 8, 1, 5, 7}, // 112
                   {8, 3, 2, 8, 8}, // 113
                   {7, 4, 3, 3, 2}, // 114
                   {1, 1, 5, 2, 6}, // 115
                   {4, 2, 4, 1, 1}, // 116
                   {5, 7, 8, 7, 3}, // 117
                   {3, 6, 7, 4, 5}, // 118
               },
               {
                   // Tango
                   {3, 6, 5, 5, 4}, // 111
                   {7, 8, 3, 8, 7}, // 112
                   {8, 5, 4, 6, 8}, // 113
                   {6, 3, 1, 3, 3}, // 114
                   {1, 1, 2, 4, 5}, // 115
                   {5, 2, 6, 2, 2}, // 116
                   {2, 7, 7, 7, 1}, // 117
                   {4, 4, 8, 1, 6}, // 118
               },
           }
        << Tabelle{
               {4, 5}, // 111
               {6, 8}, // 112
               {8, 6}, // 113
               {3, 3}, // 114
               {2, 1}, // 115
               {1, 2}, // 116
               {7, 7}, // 117
               {5, 4}, // 118
           }
        << Plaetze{4, 6, 7, 3, 1, 2, 8, 5} << Regeln{11, 11, 11, 9, 11, 11, 10, 11};
}

void TstSkating::endrunde()
{
    QFETCH(Endrunde, wertungen);
    QFETCH(Tabelle, tanzplaetze);
    QFETCH(Plaetze, erwartet);
    QFETCH(Regeln, regeln);

    // Abschrift plausibel: jeder WR vergibt in jedem Tanz jeden Platz genau einmal.
    QVERIFY(tz::pruefeEndrunde(wertungen).empty());

    const tz::Endergebnis e = tz::werteEndrunde(wertungen);
    const Tabelle tanzSoll = transponiere(tanzplaetze);
    QCOMPARE(e.tanzplaetze.size(), tanzSoll.size());

    QString fehler;
    for (size_t t = 0; t < tanzSoll.size(); ++t)
        fehler += vergleiche(e.tanzplaetze[t], tanzSoll[t],
                             qPrintable(QStringLiteral("Tanz %1").arg(t + 1)));

    QCOMPARE(e.plaetze.size(), erwartet.size());
    for (size_t i = 0; i < erwartet.size(); ++i) {
        const tz::Endplatz &p = e.plaetze[i];
        if (p.platz != erwartet[i])
            fehler += QStringLiteral("Platz: Paar-Index %1 hat %2, erwartet %3\n")
                          .arg(i).arg(p.platz).arg(erwartet[i]);
        if (p.regel != regeln[i])
            fehler += QStringLiteral("Regel: Paar-Index %1 hat %2, erwartet %3\n")
                          .arg(i).arg(p.regel).arg(regeln[i]);
        if (p.geteilt)
            fehler += QStringLiteral("geteilt: Paar-Index %1 unerwartet geteilt\n").arg(i);
        double summe = 0;
        for (double tp : tanzplaetze[i])
            summe += tp;
        if (p.summe != summe)
            fehler += QStringLiteral("Summe: Paar-Index %1 hat %2, erwartet %3\n")
                          .arg(i).arg(p.summe).arg(summe);
    }
    QVERIFY2(fehler.isEmpty(), qPrintable(fehler));
}

// ---------------------------------------------------------------------------
// SELBST KONSTRUIERT (keine Quelle): Gleichstand auch nach Regel 11.
// Paar 0 und Paar 1 haben spiegelbildliche Wertungen – jedes gewinnt einen Tanz
// mit 1-1-2, über beide Tänze haben beide je drei 1. und drei 2. Plätze.
// Regel 9 (Summe je 3), Regel 10 (je ein 1. Platz) und Regel 11 (gleiche
// Majorität, gleiche Summe in allen Spalten) trennen nicht; der Platz bleibt
// geteilt (1,5), entschieden zuletzt unter Regel 11.
// ---------------------------------------------------------------------------

void TstSkating::regel11BleibtGeteilt()
{
    const Endrunde wertungen{
        {
            {1, 1, 2}, // Paar 0
            {2, 2, 1}, // Paar 1
            {3, 3, 3}, // Paar 2
        },
        {
            {2, 2, 1}, // Paar 0
            {1, 1, 2}, // Paar 1
            {3, 3, 3}, // Paar 2
        },
    };
    QVERIFY(tz::pruefeEndrunde(wertungen).empty());

    const tz::Endergebnis e = tz::werteEndrunde(wertungen);
    QCOMPARE(e.plaetze.size(), size_t(3));

    QCOMPARE(e.tanzplaetze.at(0), (Plaetze{1, 2, 3}));
    QCOMPARE(e.tanzplaetze.at(1), (Plaetze{2, 1, 3}));

    for (int i = 0; i < 2; ++i) {
        QCOMPARE(e.plaetze[i].summe, 3.0);
        QCOMPARE(e.plaetze[i].platz, 1.5);
        QVERIFY(e.plaetze[i].geteilt);
        QCOMPARE(e.plaetze[i].regel, 11);
    }
    QCOMPARE(e.plaetze[2].platz, 3.0);
    QVERIFY(!e.plaetze[2].geteilt);
    QCOMPARE(e.plaetze[2].regel, 9);
}

// ---------------------------------------------------------------------------
// Eingabeprüfung pruefeEndrunde
// ---------------------------------------------------------------------------

void TstSkating::pruefeEndrunde_data()
{
    QTest::addColumn<Endrunde>("wertungen");
    QTest::addColumn<int>("anzahl");     // erwartete Zahl an Hinweisen
    QTest::addColumn<QString>("anfang"); // so muss der (einzige) Hinweis beginnen

    // Tanz 1 ist immer gültig, Fehler stecken in Tanz 2 bei WR 2 (Spalte 2).
    const TanzWertungen gueltig{
        {1, 2, 3},
        {2, 3, 1},
        {3, 1, 2},
    };

    QTest::newRow("gültig") << Endrunde{gueltig, gueltig} << 0 << QString();

    QTest::newRow("Platz doppelt") << Endrunde{gueltig,
                                               {
                                                   {1, 2, 3},
                                                   {2, 2, 1}, // WR 2: Platz 2 zweimal, Platz 3 fehlt
                                                   {3, 1, 2},
                                               }}
                                   << 1 << QStringLiteral("Tanz 2, WR 2: Platz 2");

    QTest::newRow("Wertung fehlt (0)") << Endrunde{gueltig,
                                                   {
                                                       {1, 2, 3},
                                                       {2, 0, 1},
                                                       {3, 1, 2},
                                                   }}
                                       << 1 << QStringLiteral("Tanz 2, WR 2:");

    QTest::newRow("Platz größer als n") << Endrunde{gueltig,
                                                    {
                                                        {1, 2, 3},
                                                        {2, 4, 1},
                                                        {3, 1, 2},
                                                    }}
                                        << 1 << QStringLiteral("Tanz 2, WR 2:");
}

void TstSkating::pruefeEndrunde()
{
    QFETCH(Endrunde, wertungen);
    QFETCH(int, anzahl);
    QFETCH(QString, anfang);

    const std::vector<std::string> hinweise = tz::pruefeEndrunde(wertungen);
    QCOMPARE(int(hinweise.size()), anzahl);
    if (anzahl > 0) {
        const QString hinweis = QString::fromStdString(hinweise.front());
        QVERIFY2(hinweis.startsWith(anfang), qPrintable(hinweis));
    }
}

void TstSkating::b1HalbePlaetzeInRegel10()
{
    // Tanzplätze [Tanz][A, B, C, D]; alle Summen 5.
    const auto p = tz::werteSumme({{1.5, 3, 1.5, 4}, {3.5, 2, 3.5, 1}}, {});
    QCOMPARE(int(p.size()), 4);
    QCOMPARE(p[3].platz, 1.0); // D: einziger Tanzsieg
    QCOMPARE(p[0].platz, 2.5); // A und C nach Regel 10 nicht zu trennen
    QCOMPARE(p[2].platz, 2.5);
    QCOMPARE(p[1].platz, 4.0);
}

void TstSkating::b5UngleichePaarzahlOhneAbsturz()
{
    const Endrunde w{{{1, 1, 1}, {2, 2, 2}}, {}};
    const tz::Endergebnis e = tz::werteEndrunde(w); // R1: darf nicht abstürzen
    QVERIFY(e.plaetze.empty());
    const auto h = tz::pruefeEndrunde(w);
    QCOMPARE(int(h.size()), 1);
    QVERIFY(QString::fromStdString(h.front()).contains(QStringLiteral("unvollständig")));
    // ungleich lange Zeilen
    QVERIFY(!tz::pruefeEndrunde({{{1, 1}, {2}}}).empty());
}

void TstSkating::b7Robustheit()
{
    const tz::Endergebnis eins = tz::werteEndrunde({{{1, 1, 1}}});
    QCOMPARE(eins.plaetze.front().platz, 1.0);
    QVERIFY(tz::werteEndrunde({}).plaetze.empty());
    const tz::Endergebnis fehlend = tz::werteEndrunde({{{1, 0, 1}, {2, 0, 2}}});
    QCOMPARE(fehlend.plaetze[0].platz, 1.0);
    QCOMPARE(fehlend.plaetze[1].platz, 2.0);
}

void TstSkating::b8Regel10Und11TeilweiseTrennung()
{
    const Endrunde w{
        {{1, 1, 1, 2, 1, 3}, {2, 3, 2, 1, 3, 2}, {3, 2, 3, 3, 2, 1}},
        {{1, 3, 3, 1, 1, 3}, {2, 2, 1, 3, 3, 2}, {3, 1, 2, 2, 2, 1}},
    };
    const tz::Endergebnis e = tz::werteEndrunde(w);
    QCOMPARE(e.tanzplaetze[0], (Plaetze{1, 2, 3}));
    QCOMPARE(e.tanzplaetze[1], (Plaetze{3, 2, 1}));
    QCOMPARE(e.plaetze[0].platz, 1.0); // A (Regel 11 gegen C)
    QCOMPARE(e.plaetze[2].platz, 2.0); // C
    QCOMPARE(e.plaetze[1].platz, 3.0); // B
}

void TstSkating::b10LiftPruefung()
{
    using tz::Endrundenlift;
    // ein Lift (WR 1 bei Paar 1), kein Ausfall
    QVERIFY(tz::pruefeEndrundeMitAusfaellen({{{4, 1, 1}, {1, 2, 2}, {2, 3, 3}, {3, 4, 4}}}, {}).empty());
    QVERIFY(tz::pruefeEndrundeMitAusfaellen({{{4, 1, 1}, {1, 2, 2}, {2, 3, 3}, {3, 4, 4}}}, {}, {{0, 0, 0}}).empty());
    // Lift plus Ausfall (Paar 5 ausgefallen): R3 – gültig, wenn der Lift bekannt ist
    const TanzWertungen mitAusfall{{5, 1, 1}, {1, 2, 2}, {2, 3, 3}, {3, 4, 4}, {5, 5, 5}};
    QCOMPARE(int(tz::pruefeEndrundeMitAusfaellen({mitAusfall}, {{4, 0}}).size()), 2);
    QVERIFY(tz::pruefeEndrundeMitAusfaellen({mitAusfall}, {{4, 0}}, {{0, 0, 0}}).empty());
    // zwei Lifts bei WR 1
    const TanzWertungen zweiLifts{{4, 1, 1}, {4, 2, 2}, {1, 3, 3}, {2, 4, 4}};
    QCOMPARE(int(tz::pruefeEndrundeMitAusfaellen({zweiLifts}, {}).size()), 2);
    QVERIFY(tz::pruefeEndrundeMitAusfaellen({zweiLifts}, {}, {{0, 0, 0}, {0, 1, 0}}).empty());
    // Ergebnis mit zwei schlechtesten Wertungen ist berechenbar
    QCOMPARE(int(tz::werteEndrunde({zweiLifts}).plaetze.size()), 4);
}

QTEST_APPLESS_MAIN(TstSkating)
#include "tst_skating.moc"
