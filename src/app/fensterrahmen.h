// Aufbau des Hauptfensters: links die Seitenleiste (nativ oder Qt), rechts Arbeitsseiten oder Auswahl
// der Veranstaltungen, darunter die Statuszeile. Mit nativem Rahmen (nativ/nativrahmen.h) steht sie unter der Seite.
#pragma once

#include <QObject>
#include <QString>

#include <functional>

class QMainWindow;
class QStackedWidget;
class QStatusBar;
class QVBoxLayout;
class QWidget;

namespace tz {

class NativRahmen;
class Seitenleiste;

class Fensterrahmen final : public QObject {
public:
    Fensterrahmen(QMainWindow *fenster, Seitenleiste *leiste);

    // aktion: Knopf der nativen Werkzeugleiste („digis“, „checkin“, „drucken“)
    void baueArbeitsteiler(QWidget *seitenRahmen, std::function<void(const QString &)> aktion);
    void baueZentral(QWidget *seitenRahmen, QWidget *auswahl);
    void richteEin(QWidget *seitenkopf, QWidget *auswahl); // nach dem ersten Anzeigen des Fensters

    bool nativ() const { return m_rahmen; }
    QStatusBar *statuszeile() const { return m_statuszeile; } // nullptr = die des QMainWindow
    bool zeigt(const QWidget *seite) const;
    bool zeigtArbeit() const { return zeigt(m_arbeit); }
    void zeigeArbeit();
    void zeige(QWidget *seite);
    bool steht() const { return m_zentral; }
    void zeigeAktionen(bool offen); // Werkzeugleiste; offen: eine Veranstaltung ist geöffnet

private:
    void baueNativeStatuszeile(QVBoxLayout *seitenLayout, QVBoxLayout *zentralLayout);

    QMainWindow *m_fenster;
    Seitenleiste *m_leiste;
    NativRahmen *m_rahmen = nullptr; // nullptr = Qt-Navigation
    QWidget *m_arbeit = nullptr;
    QStackedWidget *m_zentral = nullptr;
    QStatusBar *m_statuszeile = nullptr;
};

} // namespace tz
