// Veranstaltung der ESV als neue Veranstaltung im Programm anlegen
// (docs/schnittstelle-esv.md Abschnitt 9, „Veranstaltung laden“).
//
// Zwei Teile: `EsvVeranstaltungslader` holt die Daten (nur lesend, in der
// Reihenfolge der Doku: Liste, Veranstaltung, Startliste), `veranstaltungAusEsv`
// baut daraus das Datenmodell. Übernommen werden Turnierstätte, Flächen,
// Turniere mit ESV-Turnier-ID, Wertungsrichter und Turnierleitung, Starter mit
// DTV-Nummern, Startbuch und Meldungen. Ergebnisse gibt es bei der ESV nicht
// zu lesen.
#pragma once

#include "esvclient.h"
#include "kern/modell.h"

namespace tz {

struct EsvVeranstaltungsdaten {
    EsvVeranstaltung veranstaltung;
    EsvStartliste startliste;
};

// Kann das Programm dieses Turnier führen? Einzelwettbewerbe Standard, Latein
// und Kombination; sonst steht in `grund`, warum nicht.
bool esvTurnierUebernehmbar(const EsvTurnier &t, QString *grund = nullptr);

// Schlüssel der ESV in die Begriffe des Programms (Regelwerksdatei dtv-tso-*.json).
QString esvStartgruppeLang(const QString &schluessel); // „Hgr“ → „Hauptgruppe“, „Jug/Hgr“ → „Jugend/Hauptgruppe“
QString esvTurnierartLang(const QString &schluessel);  // „Std“ → „Standard“; Unbekanntes bleibt
QString esvTurnierKurz(const EsvTurnier &t);           // „Hauptgruppe D Standard“

struct EsvImportbericht {
    int turniere = 0, starter = 0, meldungen = 0, wertungsrichter = 0;
    QStringList hinweise; // was nicht eins zu eins ging, als Sätze
};

// Neue Veranstaltung aus den Daten. `turniere`: ESV-Turnier-IDs, die
// übernommen werden sollen (leer = alle). Nicht übernehmbare bleiben weg und
// stehen im Bericht.
Veranstaltung veranstaltungAusEsv(const EsvVeranstaltungsdaten &daten, const QList<int> &turniere = {}, EsvImportbericht *bericht = nullptr);

class EsvVeranstaltungslader : public QObject {
    Q_OBJECT
public:
    explicit EsvVeranstaltungslader(EsvClient &client, QObject *eltern = nullptr);

    void ladeListe();
    void ladeDaten(int veranstaltung); // Veranstaltung und Startliste
    void abbrechen();                  // danach kommt kein Signal mehr

signals:
    void listeGeladen(const QList<tz::EsvVeranstaltungKurz> &liste);
    void datenGeladen(const tz::EsvVeranstaltungsdaten &daten);
    void fehlgeschlagen(const QString &text);

private:
    EsvClient &m_client;
    EsvVeranstaltungsdaten m_daten;
    int m_lauf = 0; // verwirft Antworten eines abgebrochenen Laufs
    int m_offen = 0;
};

} // namespace tz
