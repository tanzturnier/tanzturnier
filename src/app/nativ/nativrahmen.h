// Nativer Fensterrahmen: Seitenleiste und Werkzeugleiste aus dem Baukasten des
// Systems (macOS: SwiftUI/AppKit, Windows: WinUI 3). Die Arbeitsseiten rechts
// bleiben vorerst Qt. Ohne Umsetzung für das System (Linux, Offscreen,
// Selbsttest) liefert erzeuge() nullptr, dann gilt die Qt-Navigation.
//
// Datenweg: Das Hauptfenster schickt den Stand der Navigation als JSON, der
// Rahmen meldet Bedienung über Signale zurück. Fachlogik liegt nur im
// Hauptfenster, nie im nativen Teil.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

class QMainWindow;
class QWidget;

namespace tz {

class NativRahmen : public QObject {
    Q_OBJECT
public:
    static NativRahmen *erzeuge(QMainWindow *fenster);

    // Seitenleiste als Qt-Widget zum Einsetzen in das Fensterlayout.
    virtual QWidget *seitenleiste() = 0;
    // {"titel", "auswahl",
    //  "filter":[{"id","titel","wahl","optionen":[Text]}],
    //  "abschnitte":[{"id","titel","symbol","klappbar","offen","fuss","eintraege":
    //   [{"id","titel","symbol","zusatz","hinweis","zustand"}]}]}
    // fuss: steht fest am unteren Rand der Leiste.
    virtual void setzeStand(const QJsonObject &stand) = 0;
    // Sichtbare Teile der Werkzeugleiste ("digis", "checkin", "drucken", "suche").
    // Was gerade nichts bewirken kann, wird nicht gezeigt. Ohne Werkzeugleiste
    // (Windows: Suche in der Seitenleiste) gibt es nichts zu tun.
    virtual void zeigeAktionen(const QStringList &) {}
    // Nach dem ersten Anzeigen des Fensters: Werkzeugleiste, Titelleiste, Material.
    virtual void richteFensterEin() = 0;
    // Höhe, die Titel- und Werkzeugleiste über den Arbeitsseiten verdecken.
    virtual int obererRand() const { return 0; }

signals:
    void gewaehlt(const QString &id);
    void geoeffnet(const QString &id); // Doppelklick
    void geklappt(const QString &id, bool offen); // Abschnitt auf- oder zugeklappt
    void gefiltert(const QString &id, int index);
    void gesucht(const QString &text);
    void aktion(const QString &name);  // "drucken", "checkin", "digis"

protected:
    using QObject::QObject;
};

} // namespace tz
