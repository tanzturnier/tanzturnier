// Formularseite aus Systemelementen (macOS: SwiftUI-Form, Windows: WinUI 3).
// Die Seite beschreibt ihre Felder einmal als JSON; gezeichnet wird je System.
// Ohne Umsetzung liefert erzeuge() nullptr, dann gelten die Qt-Felder.
//
// {"ueberschrift" (nur macOS, sonst zeigt sie Qt),
//  "gruppen":[{"id","titel","fuss","felder":[
//    {"id","art","titel","wert","aktiv","platzhalter","optionen":[{"wert","titel"}]}]}]}
// art: "text", "datum" (ISO; platzhalter = frühester Tag), "zeit" (HH:mm), "wahl",
// "schalter" (0/1), "knopf" (wert = Beschriftung), "hinweis", "warnung"
// Befüllt wird es in der Regel über FormSpiegel (formspiegel.h).
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

class QWidget;

namespace tz {

class NativFormular : public QObject {
    Q_OBJECT
public:
    static NativFormular *erzeuge(QWidget *eltern);

    virtual QWidget *ansicht() = 0;
    // Felder mit noch nicht zugestellter Eingabe behalten ihren Wert.
    virtual void setzeInhalt(const QJsonObject &inhalt) = 0;
    // Nur für die Sichtprüfung (optikfotos): klickt ins erste Textfeld und ersetzt
    // danach dessen Text, auf dem Weg des Systems statt über die eigenen Signale.
    // Dazwischen muss der Aufrufer die Ereignisschleife laufen lassen.
    virtual bool probeKlicken() { return true; }
    virtual bool probeTippen(const QString &text) = 0;

signals:
    void betreten(const QString &id); // Feld hat den Fokus bekommen
    void verlassen(const QString &id);
    void geaendert(const QString &id, const QString &wert);
    void gedrueckt(const QString &id);

protected:
    using QObject::QObject;
};

} // namespace tz
