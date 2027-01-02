// Diagnose in der Oberfläche (ADR-36, docs/diagnose.md): Bedienspur für den
// Flugschreiber, „Hilfe → Problem melden“, „Verbindung prüfen“, Fernwartung, Hinweis
// nach einem Absturz und Versand der Berichte.
//
// Die Berichte liest jemand, der nicht dabei war. Was dafür gebraucht wird, sammelt
// das Programm selbst; am Rechner sitzen meist Leute ohne Computerkenntnisse.
#pragma once

#include "diagnose/bericht.h"
#include "diagnose/berichtsender.h"
#include "diagnose/verbindungsbefund.h"

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

class QMenu;

namespace tz {

class Hauptfenster;
class Netzbetrieb;
class ProblemDialog;

// Schwärzt das Element auf Bildschirmfotos für Berichte; bei Tabellen mit `spalte` >= 0
// nur diese Spalte. Für alles, was PINs oder Kopplungscodes zeigt.
void schwaerzeImBericht(QWidget *w, int spalte = -1);

// Alle sichtbaren Fenster des Programms, das aktive zuerst, geschwärzt.
QList<QImage> fensterbilder();

// „Verbindung prüfen“ von einer Stelle aus, die das Hauptfenster nicht kennt.
void zeigeVerbindungspruefung(QWidget *eltern);

class DiagnoseAnbindung final : public QObject {
    Q_OBJECT
public:
    explicit DiagnoseAnbindung(Hauptfenster *fenster);

    void baueMenue(QMenu *hilfe);
    void starte(); // nach dem Anzeigen des Fensters: Hinweis auf frühere Abstürze, liegen gebliebene Berichte senden
    void verbindeNetz(Netzbetrieb *b); // Protokolle anderer Rechner

    void meldeProblem();
    void pruefeVerbindung(QWidget *eltern = nullptr);
    void zeigeFernwartung();

    // Misst (höchstens etwa zwei Sekunden) und ruft dann `fertig`.
    void messeVerbindung(std::function<void(const QList<Befund> &)> fertig);
    // Dieselben Befunde ohne Adressen und Namen (KI-Assistent).
    void messeVerbindungOhneNamen(std::function<void(const QList<Befund> &)> fertig);

    struct Angaben {
        QString text, kontakt;
        QList<QImage> bilder;
        bool veranstaltung = false; // Veranstaltungsdatei mitschicken
    };
    // Sammelt alles ein, auch von den anderen Rechnern; `fertig` kommt nach höchstens zehn Sekunden.
    void stelleZusammen(const Angaben &a, std::function<void(const Bericht &)> fertig);
    Berichtsender &sender() { return m_sender; }
    static QString basis();

    ProblemDialog *offenerDialog() const; // Selbsttest

private:
    Bericht baueBericht(const Angaben &a, const QList<Befund> &befunde, const Dateiliste &andere) const;
    Verbindungslage lage() const;
    void messe(std::function<void(const Verbindungslage &)> fertig);
    QByteArray protokolleDiesesRechners() const;
    void sammleAndere(std::function<void(const Dateiliste &)> fertig);

    Hauptfenster *m_fenster;
    Berichtsender m_sender;
    QNetworkAccessManager m_netz;
    QPointer<Netzbetrieb> m_betrieb;
    QPointer<ProblemDialog> m_dialog;
    quint64 m_frage = 0;
};

} // namespace tz
