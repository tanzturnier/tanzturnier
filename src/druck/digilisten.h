// Druckstücke der digitalen Wertung: WR-PIN-Liste (R4) und Protokoll der
// digitalen Wertung je Runde (R17). Bewusst nicht im Listenkatalog
// (`Liste`, `erzeuge`): die Inhalte (PINs, Protokoll) liegen im Digi-Dienst
// des Moduls `server`, von dem `druck` nicht abhängen darf. Die App reicht
// die fertigen Angaben samt QR-Modulmatrix hinein; gedruckt wird wie überall
// nur über die Vorschau.
#pragma once

#include "druck/druck.h"

#include <QList>
#include <QString>

#include <vector>

namespace tz {

struct WrPinEintrag {
    QString kuerzel, name, pin;
    QString anmeldeUrl;                       // Inhalt des QR-Codes (Adresse mit Einmal-Token)
    std::vector<std::vector<bool>> qr;        // Modulmatrix, leer: ohne QR-Code
};

// Je Wertungsrichter eine Karte zum Ausschneiden (8 je A4-Blatt): Kürzel,
// Name, PIN und persönlicher QR-Code. `adresse`: Adresse für die Eingabe von
// Hand (z. B. "http://192.168.1.20:8080/digi"). `nurApp`: Werten im Browser ist
// aus; Karten ohne QR-Code, `adresse` dann für das Menü der Turnierleitung am Digi.
Dokument wrPinListe(const Veranstaltung &v, const QList<WrPinEintrag> &eintraege, const QString &adresse,
                    DruckSprache sprache = DruckSprache::Deutsch, bool nurApp = false);

struct DigiProtokollZeile {
    QString nr, zeit, art, wertungsrichter, text;
    bool hervorheben = false;                 // z. B. Entsperren und Korrektur
};

// Protokoll der digitalen Wertung als Liste (A4 quer). `turnierTitel`/`runde`
// leer: über alle Runden. `pruefung`: Ergebnis der Kettenprüfung,
// `datei`: Name der Protokolldatei.
Dokument digiProtokollListe(const Veranstaltung &v, const QString &turnierTitel, const QString &runde,
                            const QList<DigiProtokollZeile> &zeilen, const QString &pruefung, const QString &datei,
                            DruckSprache sprache = DruckSprache::Deutsch);

// Digital abgegebener Wertungsbogen eines Wertungsrichters für eine Runde.
struct DigiWertungsbogen {
    enum class Art { Kreuze, Plaetze, Absolut } art = Art::Kreuze;
    QString wertungsrichter;                  // „A  Anna Probe“
    QStringList taenze;
    QList<int> startnummern;
    // [Tanz][Starter]; Kreuze: nicht leer = angekreuzt, sonst der gedruckte Wert.
    QList<QStringList> werte;
    // Formation: Punkte je Wertungsgebiet, [Gebiet][Starter] wie `gebiete` (-1 = offen); leer = keine.
    QStringList gebiete;
    std::vector<std::vector<int>> punkte;
    QString abgegeben;                        // Uhrzeit der (letzten) Abgabe
    int pruefsumme = -1;                      // WDSF-Prüfsumme der Runde, -1 = keine
    std::vector<std::vector<int>> unterschrift; // wie Abschnitt::unterschriftStriche
};

// Je Wertungsrichter ein Block mit Wertungen, WDSF-Prüfsumme und Unterschrift.
Dokument digiWertungsboegen(const Veranstaltung &v, const QString &turnierTitel, const QString &runde,
                            const QList<DigiWertungsbogen> &boegen, DruckSprache sprache = DruckSprache::Deutsch);

// Abgleich der digitalen Wertung (Liste::DigiAbgleich): je Runde der zuletzt abgegebene Bogen gegen die gültigen
// Wertungen, dazu Korrekturen am Gerät. Vertraulich. Sprache aus dem Rahmen von `erzeuge`. `daten` leer: dieser
// Rechner hat keine Digi-Daten zum Turnier.
Dokument digiAbgleich(const Veranstaltung &v, int turnierIndex, const DigiVergleichsdaten *daten);

} // namespace tz
