// Mehrplatz 2a, Arbeitsplatz „nur Ansicht“: schluckt Eingaben im
// Arbeitsbereich. Erlaubt bleiben Rollen, Reiter, Spaltenköpfe und das
// Blättern in Listen mit den Pfeiltasten.
// 2026-12-21: `schlucken` entscheidet je Eingabe (Sperrbereiche im Netz,
// Seitenbereiche::eingabe); Argument: true bei Drücken (Anfordern erlaubt),
// false bei Loslassen. Ohne Rückruf wird jede Eingabe geschluckt.
#pragma once

#include <QObject>
#include <QPointer>
#include <QWidget>

#include <functional>
#include <utility>

namespace tz {

class Ansichtssperre final : public QObject {
public:
    Ansichtssperre(QWidget *bereich, QObject *eltern, std::function<bool(QWidget *, bool)> schlucken = {})
        : QObject(eltern), m_bereich(bereich), m_schlucken(std::move(schlucken))
    {
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QPointer<QWidget> m_bereich;
    std::function<bool(QWidget *, bool)> m_schlucken;
};

} // namespace tz
