// Was im Mehrplatzbetrieb von anderen Rechnern kommt, in die offene Veranstaltung übernehmen,
// und Turnierliste oder Flächen kurz für eine eigene Aktion halten.
#pragma once

#include "fensterzugang.h"

#include <QList>
#include <QStringList>

class QJsonObject;

namespace tz {

struct GesicherteEingabe;
struct Starter;
struct Teamaenderung;
struct Turnier;

class Netzuebernahme {
public:
    struct Wege {
        std::function<std::function<void()>()> merkeSeite; // das Ergebnis zeigt dieselbe Seite wieder
        std::function<void(int turnierId)> zeigeTurnierNeu; // überall, wo es gerade zu sehen ist
        std::function<void()> bearbeitetAusNetz;
        std::function<void()> abgleichen;
        std::function<void()> abgleichAnstossen; // entprellt
        std::function<void()> leisteNachziehen;
        std::function<void()> titelNachziehen;
        std::function<QString()> nurAnsichtText;
        std::function<bool(QString *fehler)> speichere; // ohne Datei: true
    };
    Netzuebernahme(const Fensterzugang &fenster, Wege wege);

    // Hauptrechner: Änderungen eines Sperrinhabers übernehmen, speichern und verteilen.
    bool turnier(const Turnier &t, const QString &von);
    bool kopfteil(const QString &bereich, const QJsonObject &teil, const QString &von, const QString &vonKennung, QString *fehler);
    void starter(const Starter &s);                                 // nachgemeldet, kommt vor seinem Turnier
    QStringList team(const Starter &team, const Teamaenderung &a); // wer sich nicht eintragen ließ
    // Arbeitsplatz: noch nicht übertragener Stand von vor einem Absturz oder Adresswechsel.
    void laufendes(const Turnier &t, const QList<Starter> &neueStarter);
    bool gesicherteEingabe(const GesicherteEingabe &e, QString *fehler);

    // Leer = gehalten (danach …Loslassen), sonst der Grund.
    QString turnierlisteHalten();
    void turnierlisteLoslassen();
    QString vorbereitungHalten(); // Turnierliste und Flächen
    void vorbereitungLoslassen();

private:
    Netzbetrieb *betrieb() const; // nullptr, solange der Mehrplatzbetrieb aus ist

    Fensterzugang m_f;
    Wege m_wege;
};

} // namespace tz
