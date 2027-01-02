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

int Umbruchzeile::legeZeile(QList<QLayoutItem *> zeile, int y, const QRect &r, bool setzen) const
{
    const int luecke = abstand();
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
    return hoehe;
}

int Umbruchzeile::lege(const QRect &r, bool setzen) const
{
    const int luecke = abstand();
    int y = r.y();
    QList<QLayoutItem *> zeile;
    int breite = 0;
    const auto fertig = [&] {
        y += legeZeile(zeile, y, r, setzen);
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

Kurztext::Kurztext(const QString &text, Qt::TextElideMode wo, QWidget *eltern) : QLabel(text, eltern), m_voll(text), m_wo(wo)
{
    setTextFormat(Qt::PlainText);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setAccessibleName(text);
}

void Kurztext::setzeText(const QString &text, const QString &sprechblase)
{
    m_sprechblase = sprechblase;
    if (text != m_voll) {
        m_voll = text;
        setAccessibleName(text);
        updateGeometry();
    }
    kuerze();
}

void Kurztext::kuerze()
{
    const QString kurz = fontMetrics().elidedText(m_voll, m_wo, contentsRect().width());
    if (kurz != text())
        setText(kurz);
    setToolTip(kurz == m_voll ? QString() : m_sprechblase.isEmpty() ? m_voll : m_sprechblase);
}

void Kurztext::resizeEvent(QResizeEvent *e)
{
    QLabel::resizeEvent(e);
    kuerze();
}

void Kurztext::changeEvent(QEvent *e)
{
    QLabel::changeEvent(e);
    if (e->type() == QEvent::FontChange && testAttribute(Qt::WA_Resized))
        kuerze();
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
