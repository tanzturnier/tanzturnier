// Wächter (docs/diagnose.md): ein zweiter Prozess desselben Programms ohne Fenster.
// Er bekommt jede Sekunde ein Lebenszeichen. Reißt die Verbindung ohne Abschied ab,
// ist das Programm abgestürzt; bleibt das Lebenszeichen aus, hängt es. Dabei zählt nur
// Zeit, in der das Programm überhaupt lief: Ein Nebenfaden zählt in `puls.dat` hoch.
// Steht auch er, hat das System das Programm angehalten oder gedrosselt. In beiden
// Fällen stellt er den Bericht zusammen und schickt ihn, auch wenn niemand das
// Programm noch einmal startet.
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

class QFile;
class QProcess;

namespace tz {

// Im Programm. Startet den Wächter, richtet den Absturzfang ein und verabschiedet
// sich im Destruktor. Setzt Flugschreiber::starte voraus.
class Bewacht : public QObject {
    Q_OBJECT
public:
    explicit Bewacht(const QString &version, QObject *eltern = nullptr);
    ~Bewacht() override;
    void abmelden(); // Sitzung des Benutzers endet: Was jetzt folgt, ist kein Absturz

    static constexpr auto kSchalter = "--waechter";

private:
    void sende(const char *zeile);
    void starteNebenpuls();
    void beendeNebenpuls();
    std::unique_ptr<QProcess> m_prozess;
    QTimer m_puls;
    std::unique_ptr<QFile> m_pulsdatei;
    std::thread m_nebenfaden;
    std::mutex m_sperre;
    std::condition_variable m_wecker;
    bool m_schluss = false;
};

// Bricht Qt schon beim Anlegen von QApplication ab (qFatal, etwa ohne Plattform-Plugin), gibt es
// noch keinen Wächter. Dieses Objekt lebt nur so lange: Es legt erst im Abbruch den Lauf an und
// startet einen losgelösten Wächter, der berichtet. Gilt auch für Prüfläufe. Die Namen von
// Organisation und Programm müssen vorher gesetzt sein.
class Startwache {
public:
    explicit Startwache(const QString &version);
    ~Startwache();
    Startwache(const Startwache &) = delete;
    Startwache &operator=(const Startwache &) = delete;
};

// Der zweite Prozess: läuft bis zum Ende des Programms. `argumente` wie von Bewacht
// übergeben. Rückgabe = Exit-Code.
int waechterProzess(int argc, char *argv[], const QString &version);

} // namespace tz
