#pragma once

#include <QObject>
#include <QTimer>

#include <functional>
#include <memory>

namespace tz {

class Webserver;

// Hält den Rechner wach, solange ein Objekt davon besteht; `bildschirm`: auch die Bildschirme (Videoausgabe).
class Wachhalter {
public:
    explicit Wachhalter(bool bildschirm = true);
    ~Wachhalter();
    Wachhalter(const Wachhalter &) = delete;
    Wachhalter &operator=(const Wachhalter &) = delete;

private:
    struct Teil;
    std::unique_ptr<Teil> m;
};

// D3-1: Solange Digi-Runden freigegeben oder Gegenstellen verbunden sind, darf der Rechner nicht einschlafen.
bool mussWachBleiben(const Webserver &server, int arbeitsplaetze);

// Prüft den Bedarf regelmäßig und hält den Rechner so lange wach; der Bildschirm darf ausgehen.
class Wachbedarf : public QObject {
public:
    Wachbedarf(std::function<bool()> noetig, QObject *eltern = nullptr);
    void pruefe();

private:
    std::function<bool()> m_noetig;
    std::shared_ptr<void> m_wach;
    QTimer m_takt;
};
std::function<std::shared_ptr<void>()> &wachhalterFabrik(); // Tests; leer = Wachhalter ohne Bildschirm

// macOS drosselt Programme im Hintergrund (App Nap): Zeitgeber kommen dann Sekunden zu spät,
// Digis und Arbeitsplätze hielten den Rechner für tot. Gilt bis zum Programmende; der Rechner
// darf weiter in den Ruhezustand gehen. Auf anderen Systemen ohne Wirkung.
void verhindereDrosselung();

} // namespace tz
