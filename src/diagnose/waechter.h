// Wächter (docs/diagnose.md): ein zweiter Prozess desselben Programms ohne Fenster.
// Er bekommt jede Sekunde ein Lebenszeichen. Reißt die Verbindung ohne Abschied ab,
// ist das Programm abgestürzt; bleibt das Lebenszeichen aus, hängt es. In beiden
// Fällen stellt er den Bericht zusammen und schickt ihn, auch wenn niemand das
// Programm noch einmal startet.
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

#include <memory>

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
    std::unique_ptr<QProcess> m_prozess;
    QTimer m_puls;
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
