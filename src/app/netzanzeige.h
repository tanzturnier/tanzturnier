// Entscheidungen der Netzanbindung ohne Oberfläche und ohne Texte. Getestet in tst_netzteile.
#pragma once

#include <QString>
#include <QStringList>

namespace tz {

struct Netzziel;

// Von selbst bereitstellen: was der Takt als Nächstes tut.
struct Netzschrittlage {
    bool auswahl = false;     // keine Veranstaltung offen
    bool vonSelbst = true;    // Einstellung
    bool gespeichert = false; // Datei vorhanden
    QString kennung;
    QString nichtVonSelbst;   // von Hand beendet oder läuft schon woanders
};
enum class Netzschritt { Geschlossen, Abgeschaltet, ErstSpeichern, NichtVonSelbst, Bereitstellen };
Netzschritt netzschritt(const Netzschrittlage &l);

struct Handadresse {
    QString rechner;
    quint16 port = 0; // 0: unbrauchbar
};
// „Rechner“ oder „Rechner:Port“
Handadresse zerlegeAdresse(const QString &eingabe, quint16 standardport);

// Womit die Suchliste eine Zeile wiedererkennt: Sie ist nach Namen sortiert, eine neu gefundene Veranstaltung verschiebt die Zeilen.
QString suchschluessel(const Netzziel &z);
// Zeile, die gewählt sein soll; -1: gewählte ist verschwunden oder mehrere zur Wahl, nichts vorwählen.
int suchvorwahl(const QStringList &schluessel, const QString &vorher);

} // namespace tz
