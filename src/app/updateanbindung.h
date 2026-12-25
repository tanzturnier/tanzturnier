// Updates in der Oberfläche (ADR-30, docs/updates.md): Prüfung beim Start und
// über „Hilfe → Nach Updates suchen …“ (macOS: im Programmmenü), Rückfrage,
// Herunterladen mit Fortschritt, Installation mit Neustart.
//
// Installiert wird nur, solange keine Veranstaltung offen ist: Während eines
// Turniers beendet sich das Programm nie für ein Update.
#pragma once

#include "update/update.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QMenu;
class QProgressDialog;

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

    static bool beimStart();
    static void setzeBeimStart(bool an);

private:
    void geprueft(const Updateauskunft &a);
    void biete(const Updateangebot &a);
    void lade(const Updateangebot &a);
    void zeigeLadestand();
    void installiere();
    void gescheitert(const QString &fehler);
    bool veranstaltungOffen() const;

    Hauptfenster *m_fenster;
    Updatedienst m_dienst;
    QPointer<Updateinstallation> m_installation;
    QPointer<QProgressDialog> m_fortschritt;
    // Download: Takt der Anzeige, Messung und letzter Stand
    QTimer m_takt;
    QElapsedTimer m_uhr;
    Ladetempo m_tempo;
    QString m_ladeversion;
    qint64 m_geladen = 0, m_gesamt = 0;
    bool m_vonHand = false;
};

} // namespace tz
