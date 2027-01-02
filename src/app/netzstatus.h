// Was die Oberfläche über den Zustand des Netzbetriebs sagt: Ampel, Statuszeile, Konflikttext und Rechnerliste. Reine Funktionen
// über eine Momentaufnahme (Netzlage), damit sie sich ohne Netz prüfen lassen (tst_netzteile). Die Aufnahme macht
// Netzbetrieb::lage(). Texte im Übersetzungskontext von Netzbetrieb.
#pragma once

#include "netzbetrieb.h"

#include <QList>
#include <QString>

#include <optional>

namespace tz {

struct Netzlage {
    struct Platz { // verbundener Arbeitsplatz
        QString kennung;
        QString name;
        QString programm;
    };
    Netzbetrieb::Modus modus = Netzbetrieb::Modus::Aus;
    bool nimmtTeil = false;
    netz::Rolle rolle = netz::Rolle::Getrennt;
    netz::Ampelfarbe ampel = netz::Ampelfarbe::Rot; // wie das Netzmodul sie meldet; anzuzeigen ist ampelVon()
    QString veranstaltung;                          // Name
    QString eigeneKennung, eigenerName, eigenesProgramm;
    QString hauptrechnerName;                       // dem dieser Rechner folgt
    Netzziel ziel;                                  // Arbeitsplatz: womit verbunden wurde
    QString programmHauptrechner;
    QList<netz::HauptrechnerInfo> imNetz;           // alle, die diese Veranstaltung ankündigen
    // Aus dem Rollenautomaten; ohne ihn bleibt `automat` false.
    bool automat = false;
    std::optional<QString> gefolgt; // Kennung
    QList<netz::HauptrechnerInfo> andere;
    quint64 eigeneAmtszeit = 0, hoechsteAmtszeit = 0;
    std::optional<QList<Platz>> arbeitsplaetze;     // nur mit laufendem Dienst
    // Nur für Statuszeile und Rechnerliste gefüllt.
    QList<netz::Sperre> sperren;
    int nichtUebertragen = 0;
    quint64 eigenerStand = 0;
    bool angemeldet = false;
    std::optional<quint64> standHauptrechner;       // nur mit Verbindung
    qint64 sperreVerfaelltAbMs = 0;
};

QList<netz::HauptrechnerInfo> weitereHauptrechner(const Netzlage &l);
QList<netz::HauptrechnerInfo> abgeloesteHauptrechner(const Netzlage &l);
netz::Ampelfarbe ampelVon(const Netzlage &l);
QString abloesungText(const Netzlage &l);
QString statusText(const Netzlage &l);
QString konfliktText(const Netzlage &l);
// `v`: am Hauptrechner die bereitgestellte Veranstaltung (Namen der Turniere), sonst nullptr.
QList<Netzbetrieb::Rechnerzeile> rechnerliste(const Netzlage &l, const Veranstaltung *v);

} // namespace tz
