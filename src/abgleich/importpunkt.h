// Ein Punkt im Bericht nach einer Übernahme aus ESV oder WDSF: oben ein kurzer Satz
// (was fehlt, was ist zu tun), die Einzelheiten erst auf Wunsch.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

struct Importpunkt {
    QString text;             // leer: steht nur unter den Einzelheiten
    QStringList einzelheiten; // je Turnier, Starter … eine Zeile; leer = der Text sagt alles
};

// Bis zu drei beim Namen, darüber nur die Anzahl (`mehrere`, schon mit Zahl).
inline QString importNennung(const QStringList &namen, const QString &mehrere)
{
    return namen.size() <= 3 ? namen.join(QStringLiteral(", ")) : mehrere;
}

// Alles zu einem Punkt als ein Text, eine Zeile je Einzelheit.
inline QString importText(const Importpunkt &p)
{
    QStringList z = p.einzelheiten;
    if (!p.text.isEmpty())
        z.prepend(p.text);
    return z.join(QLatin1Char('\n'));
}

} // namespace tz
