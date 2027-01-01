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

// Windows kennt je Programmfaden nur eine Einstellung, kein Zählen: Die zweite Anforderung überschriebe die erste, und die
// erste Freigabe höbe alle auf (R4-VA-1). Der Zähler setzt nach jedem Schritt, was die noch offenen zusammen brauchen.
class Wachzaehler {
public:
    enum class Zustand { Frei, Rechner, RechnerUndBildschirm };
    explicit Wachzaehler(std::function<void(Zustand)> setze) : m_setze(std::move(setze)) {}
    void nimm(bool bildschirm);
    void gib(bool bildschirm);

private:
    void setze() const;
    std::function<void(Zustand)> m_setze;
    int m_rechner = 0, m_bildschirm = 0; // Anforderungen ohne und mit Bildschirm
};

// D3-1: Solange Digi-Runden freigegeben, Gegenstellen verbunden oder Check-in-Terminals in Betrieb sind, darf der Rechner nicht einschlafen.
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
