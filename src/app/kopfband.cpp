#include "kopfband.h"

#include <QLinearGradient>
#include <QPainter>

namespace tz {

Kopfband::Kopfband(QWidget *eltern)
    : QWidget(eltern)
{
    // Schrift auf dem Band immer weiß: 5,4:1 auf der hellsten Stelle.
    setStyleSheet(QStringLiteral("QLabel { color: #ffffff; background: transparent; }"));
}

void Kopfband::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    QLinearGradient g(0, 0, width(), 0);
    g.setColorAt(0, QColor(0x0b, 0x1e, 0x54)); // Marineblau und Petrol wie mobil/…/Bausteine.kt
    g.setColorAt(1, QColor(0x00, 0x75, 0x7a));
    p.fillRect(rect(), g);
}

} // namespace tz
