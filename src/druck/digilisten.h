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

} // namespace tz
