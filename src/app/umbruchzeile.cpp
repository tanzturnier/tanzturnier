#include "umbruchzeile.h"

#include <QResizeEvent>
#include <QStyle>
#include <QWidget>

#include <algorithm>

namespace tz {

Umbruchzeile::~Umbruchzeile() { qDeleteAll(m_teile); }

void Umbruchzeile::addSpacing(int breite)
{
    addItem(new QSpacerItem(breite, 0, QSizePolicy::Fixed, QSizePolicy::Minimum));
}

void Umbruchzeile::addStretch()
{
    addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding, QSizePolicy::Minimum));
}

int Umbruchzeile::abstand() const
{
    if (spacing() >= 0)
        return spacing();
    const QWidget *w = parentWidget();
    const int a = w ? w->style()->pixelMetric(QStyle::PM_LayoutHorizontalSpacing, nullptr, w) : -1;
    return a >= 0 ? a : 6; // -1: der Stil kennt nur Abstände je Paar von Elementen
}

QSize Umbruchzeile::sizeHint() const
{
    int breite = 0, hoehe = 0;
    for (const QLayoutItem *t : m_teile) {
        if (t->isEmpty() && t->widget())
            continue;
        const QSize g = t->sizeHint();
        breite += g.width() + (t->widget() ? abstand() : 0);
        hoehe = std::max(hoehe, g.height());
    }
    return {breite, hoehe};
}

QSize Umbruchzeile::minimumSize() const
{
    QSize g;
    for (const QLayoutItem *t : m_teile)
        if (t->widget() && !t->isEmpty())
            g = g.expandedTo(t->sizeHint());
    return g;
}

void Umbruchzeile::setGeometry(const QRect &r)
{
    QLayout::setGeometry(r);
    lege(r, true);
}

int Umbruchzeile::lege(const QRect &r, bool setzen) const
{
    const int luecke = abstand();
    int y = r.y();
    QList<QLayoutItem *> zeile;
    int breite = 0;
    const auto fertig = [&] {
        while (!zeile.isEmpty() && zeile.last()->spacerItem() && !zeile.last()->expandingDirections()) // Rand ohne Zwischenraum
            zeile.removeLast();
        int belegt = 0, hoehe = 0, dehnbar = 0;
        for (QLayoutItem *t : std::as_const(zeile)) {
            belegt += t->sizeHint().width() + (t->widget() ? luecke : 0);
            hoehe = std::max(hoehe, t->sizeHint().height());
            dehnbar += t->spacerItem() && t->expandingDirections();
        }
        const int rest = std::max(0, r.width() - (belegt - luecke));
        int x = r.x();
        for (QLayoutItem *t : std::as_const(zeile)) {
            const QSize g = t->sizeHint();
            if (t->spacerItem()) {
                x += g.width() + (t->expandingDirections() ? rest / dehnbar : 0);
                continue;
            }
            if (setzen) {
                const QRect platz(x, y + (hoehe - g.height()) / 2, std::min(g.width(), r.width()), g.height());
                t->setGeometry(QStyle::visualRect(parentWidget() ? parentWidget()->layoutDirection() : Qt::LeftToRight, r, platz));
            }
            x += g.width() + luecke;
        }
        y += hoehe;
        zeile.clear();
        breite = 0;
    };
    for (QLayoutItem *t : m_teile) {
        if (t->widget() && t->isEmpty())
            continue; // ausgeblendet
        const int b = t->sizeHint().width();
        if (t->widget() && breite > 0 && breite + b > r.width()) {
            fertig();
            y += luecke;
        }
        if (t->spacerItem() && zeile.isEmpty() && !t->expandingDirections())
            continue; // kein Einzug am Zeilenanfang
        zeile << t;
        breite += b + (t->widget() ? luecke : 0);
    }
    if (!zeile.isEmpty())
        fertig();
    return y - r.y();
}

Seitenstapel::Seitenstapel(QWidget *eltern) : QStackedWidget(eltern)
{
    connect(this, &QStackedWidget::currentChanged, this, [this] { updateGeometry(); });
}

QSize Seitenstapel::minimumSizeHint() const
{
    const QWidget *w = currentWidget();
    return w ? w->minimumSizeHint().expandedTo(w->minimumSize()) : QStackedWidget::minimumSizeHint();
}

QSize Umbruchtext::mitUmbruch(const QSize &s) const
{
    return isVisible() ? QSize(s.width(), heightForWidth(width())) : s; // vorher steht die Breite noch nicht fest
}

void Umbruchtext::resizeEvent(QResizeEvent *e)
{
    QLabel::resizeEvent(e);
    if (e->size().width() != e->oldSize().width())
        updateGeometry();
}

void Umbruchtext::showEvent(QShowEvent *e)
{
    QLabel::showEvent(e);
    updateGeometry();
}

void Umbruchtext::hideEvent(QHideEvent *e)
{
    QLabel::hideEvent(e);
    updateGeometry();
}

} // namespace tz
