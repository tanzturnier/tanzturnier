// Expertenmodus: blendet Funktionen ein, die leicht falsch verstanden werden. Je Rechner gespeichert, Vorgabe aus.
// Freischalten: im Fenster „Über Tanzturnier“ siebenmal auf die Versionsnummer klicken (docs/expertenmodus.md).
#pragma once

#include <QObject>

#include <functional>

namespace tz {

class Expertenmodus : public QObject {
    Q_OBJECT
public:
    static Expertenmodus &instanz();
signals:
    void geaendert(); // offene Fenster zeigen bzw. verbergen ihre Knöpfe sofort
};

bool expertenmodus();
void setzeExpertenmodus(bool an);
// Rückfrage vor dem Einschalten; leer = Dialog (die Tests setzen eine eigene).
std::function<bool(const QString &text)> &expertenfrageErsatz();

} // namespace tz
