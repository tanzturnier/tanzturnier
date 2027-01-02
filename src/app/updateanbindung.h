// Updates in der Oberfläche (ADR-30, docs/updates.md): Prüfung beim Start und
// über „Hilfe → Nach Updates suchen …“ (macOS: im Programmmenü), Rückfrage,
// Herunterladen mit Fortschritt, Installation mit Neustart. Pakete kommen möglichst
// von einem anderen Rechner im lokalen Netz und werden dorthin weitergegeben (ADR-33).
//
// Installiert wird nur, solange keine Veranstaltung offen ist: Während eines
// Turniers beendet sich das Programm nie für ein Update. Einzige Ausnahme ist ein
// Arbeitsplatz, dessen Hauptrechner eine andere Version vorgibt (ADR-34): Er trennt
// sich, installiert genau diese Version, auch eine ältere, und verbindet sich wieder.
#pragma once

#include "netzbetrieb.h"
#include "update/updateholer.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QDialog;
class QMenu;
class QProgressDialog;
class QMessageBox;
class QPushButton;
class QToolButton;

namespace tz {

class Hauptfenster;

class UpdateAnbindung final : public QObject {
    Q_OBJECT
public:
    explicit UpdateAnbindung(Hauptfenster *fenster);

    void baueMenue(QMenu *hilfe);
    // Still, wenn nichts Neues da ist oder das Internet fehlt. Aus mit
    // TANZTURNIER_KEIN_NETZ=1 oder abgewähltem Menüpunkt.
    void pruefeBeimStart();
    void pruefeVonHand();
    void zeigePakete(); // Übersicht: welche Pakete dieser Rechner weitergeben kann
    // Der Hauptrechner arbeitet mit dieser Version (Netzbetrieb::programmVorgabe).
    void vorgabe(const QString &version, bool vereinbar, bool schonVerbunden);

    // Digi-App für Android aus dem Vorrat, nie neuer als dieses Programm: Sonst könnte sie mehr verlangen, als es kann.
    std::optional<Updatespiegel::Datei> digiApp() const;

    static bool beimStart();
    static void setzeBeimStart(bool an);
    static bool teilen();
    void setzeTeilen(bool an);

private:
    void geprueft(const Updateauskunft &a);
    void zeige(const Updateauskunft &a);
    void biete(const Updateangebot &a);
    void lade(const Updateangebot &a, bool nurSpeichern = false);
    void zeigeLadestand();
    void zeigeVorrat();
    void speichere(const QString &paket);
    void installiere();
    void gescheitert(const QString &fehler);
    bool veranstaltungOffen() const;
    bool vorgabeGilt() const;
    QString geltendeVersion() const;
    void frageVorgabe();
    void bieteVorgabe(const Updateauskunft &a);
    QString vorgabeHinweis(bool selbst, const QString &grund) const;
    static void zaehleHerunter(QMessageBox &box, QPushButton *los);
    void verschiebeVorgabe();
    void verbindeWieder();

    Hauptfenster *m_fenster;
    Updatedienst m_dienst; // fragt den Server
    Updatespiegel m_spiegel;
    Updateholer m_holer;
    Updatevorrat m_vorrat;
    Updateauskunft m_serverantwort; // gilt, wenn auch die Nachbarn nichts wissen
    QPointer<Updateinstallation> m_installation;
    QPointer<QProgressDialog> m_fortschritt;
    // Download: Takt der Anzeige, Messung und letzter Stand
    QTimer m_takt;
    QElapsedTimer m_uhr;
    Ladetempo m_tempo;
    QString m_ladeversion;
    qint64 m_geladen = 0, m_gesamt = 0;
    std::optional<int> m_wartet; // auf den Download eines anderen Rechners, dessen Stand in Prozent
    bool m_ausNetz = false;
    bool m_nurSpeichern = false;
    bool m_vonHand = false;
    // Vorgabe des Hauptrechners, solange sie von der eigenen Version abweicht
    QString m_vorgabe;
    QString m_verschoben; // diese Vorgabe nicht noch einmal von selbst anbieten
    Netzziel m_ziel;      // dorthin zurück
    QTimer m_vorgabeTakt;
    QToolButton *m_vorratAnzeige; // Statusleiste
    QTimer m_vorratAus;           // „Alle Pakete liegen bereit“ wieder wegnehmen
    QPointer<QDialog> m_paketDialog;
    QElapsedTimer m_seitStart;
    bool m_vereinbar = true, m_schonVerbunden = false;
    bool m_fragtVorgabe = false;
    bool m_fuerVorgabe = false; // der laufende Download
};

} // namespace tz
