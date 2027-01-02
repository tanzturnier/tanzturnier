// Daten der digitalen Wertung ohne Dienst und Netz: Freigaben, Bögen und der Stand, aus dem die freien Funktionen
// (digiregeln.h, digieingabe.h, digiauftrag.h, digiuebersicht.h) ihre Antworten bilden. Den Stand hält DigiDienst.
#pragma once

#include "kern/modell.h"

#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace tz {

// Freigegebene Runde mit Fingerabdruck.
struct DigiFreigabe {
    QString id; // vom Server vergeben, neu bei jeder neuen Freigabe, übersteht Neustarts
    int turnierId = 0;
    int rundenIndex = 0;
    std::vector<int> startnummern;
    std::vector<std::string> taenze;
    std::vector<int> wertungsrichterIds;
    bool passt = true; // false: Runde wurde am Turnierrechner geändert
    // --- Absolute Wertung (AJS, additiv 2026-12-20) ---
    // AJS-Runden werden je Tanz freigegeben: eine Freigabe je Tanz mit dessen
    // Index; -1 = ganze Runde (Kreuz- und Platzrunden wie bisher).
    int tanz = -1;
    // Fingerabdruck der AJS-Festlegung (Verfahren, Fassung, Raster, Gruppen,
    // Tanzarten, Komponenten); leer bei Kreuz- und Platzrunden.
    std::string ajsAbdruck;
    // --- Regel-Engine Schritt 6 (2026-12-21, additiv) ---
    // Schnappschuss der Bausteine der Runde bei der Freigabe (schnappschussText,
    // kern/phasenstand.h). Ändert er sich danach, passt die Freigabe nicht mehr
    // (heute setzt ihn nur der Lader bei Altdateien; später die Engine). Leer = nicht geprüft (Runde ohne Schnappschuss oder
    // Freigabe aus einem älteren Stand der Digi-Ablage). Nur am Turnierrechner;
    // die Geräte sehen ihn nicht (kDigiSchnittstelle unverändert).
    std::string bausteinAbdruck;
};

// Wertungsbogen eines Wertungsrichters für eine Freigabe.
// werte[tanz][starter] in der Reihenfolge von DigiFreigabe::startnummern:
// Kreuzrunde 1/0, Endrunde Platz 1..n (0 = offen).
struct DigiBogen {
    QString freigabeId;
    int turnierId = 0;
    int rundenIndex = 0;
    int wertungsrichterId = 0;
    std::vector<int> startnummern;
    std::vector<std::string> taenze;
    std::vector<std::vector<int>> werte;
    int revision = 0;
    bool abgesendet = false;
    bool warnungBestaetigt = false; // Kreuzzahl abweichend, ausdrücklich bestätigt
    qint64 zeitpunkt = 0;           // ms seit Epoche, letzte Änderung
    QString geraet;                 // Gerätekennung der letzten Änderung
    bool korrektur = false;         // nach Entsperren geöffnet, nächste Abgabe ist eine Korrektur
    // --- additiv 2026-12-20 ---
    // AJS: Bogen eines Tanzes (Index), werte[0][starter] = erster Wert in
    // Hundertsteln, werte2[0][starter] = zweiter Wert im Solotanz; -1 = offen.
    // AJS 24: werte2 trägt die weiteren Werte, je Zeile einer (keine bis drei Zeilen).
    // -1 = ganze Runde (Kreuz/Platz).
    int tanz = -1;
    std::vector<std::vector<int>> werte2;
    QString pruefsumme;             // "sha256:…" des zuletzt abgesendeten Bogens (Vergleich: kurzePruefsumme)
    bool uebernommen = false;       // laut Oberfläche ins Veranstaltungsmodell übernommen
    int verworfen = 0;              // Zähler „Entwurf am Turnierrechner verworfen“
    std::string ajsAbdruck;         // AJS-Festlegung, unter der die Werte erfasst wurden
    // --- WDSF-Gerätevorgaben (additiv 2026-12-25, docs/anforderungen-wdsf.md Abschnitt 7) ---
    // Vom Wertungsrichter bestätigt und damit fest. Kreuze/Plätze: je Tanz der
    // Stand der Runde bei der Bestätigung (festStand), 0 = offen; ändert sich der
    // Stand (Ausfall, andere Kreuzzahl), ist der Tanz wieder offen. AJS: je
    // Startnummer 1/0, damit eine geänderte Heat-Einteilung nichts verschiebt.
    std::vector<int> fest;
    // Unterschrift am Gerät: je Strich x0,y0,x1,y1 … im Feld 1000 × 300; leer = keine.
    std::vector<std::vector<int>> unterschrift;
    // Punkte je Wertungsgebiet (additiv 2026-12-26, kern/punktzettel.h): [Gebiet][Starter],
    // -1 = offen; `gebiete` nennt die Zeilen. Leer = Runde ohne Gebiete oder Gerät ohne Punkteingabe.
    std::vector<std::string> gebiete;
    std::vector<std::vector<int>> punkte;
    // „L“ je Tanz (additiv 2026-12-28, TSO F I 6.7.2): Startnummern aufsteigend. In der Endrunde haben diese
    // Paare keinen Platz (0), in Vor- und Zwischenrunden ändert L die Kreuze nicht. Leer = kein Lift.
    std::vector<std::vector<int>> lifts;
    int wdsfPruefsumme = -1;        // 0..9999 beim Absenden, -1 = keine (AJS: erst mit dem letzten Tanz)
};

// Stand einer freigegebenen Runde für „alle Bögen da“ und die Weiterleitung
// zur Auswertung (DigiDienst::rundenstand).
struct DigiRundenstand {
    bool freigegeben = false;  // Runde (bei AJS: jeder Tanz) freigegeben und passend
    int eingeteilt = 0;        // erwartete Bögen (AJS: Wertungsrichter × Tänze)
    int da = 0;                // davon abgesendet und übernommen
    bool alleDa = false;
    QStringList befunde;       // Plausibilitätsbefunde (Kreuzzahl, bestätigte Abweichung, offene Korrektur)
};

// Antwort auf eine Geräteanfrage: HTTP-Status und JSON-Inhalt.
struct DigiAntwort {
    int status = 200;
    QJsonObject inhalt;
};

using DigiSchluessel = std::tuple<int, int, int, int>; // Turnier, Runde, WR, AJS-Tanz (-1 = ganze Runde)

// Was fachlich zählt: die Veranstaltung, wie der Dienst sie kennt, die freigegebenen Runden und alle Bögen.
struct DigiStand {
    Veranstaltung veranstaltung;
    QList<DigiFreigabe> freigaben;
    std::map<DigiSchluessel, DigiBogen> boegen;
    QSet<int> pinTurniere; // Turniere mit freigegebenen PINs

    const DigiBogen *bogen(int turnierId, int rundenIndex, int wertungsrichterId, int tanz = -1) const
    {
        const auto it = boegen.find({turnierId, rundenIndex, wertungsrichterId, tanz});
        return it == boegen.end() ? nullptr : &it->second;
    }
};

} // namespace tz
