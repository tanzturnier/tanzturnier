#include "ansichtssperre.h"

#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QEvent>
#include <QHeaderView>
#include <QKeyEvent>
#include <QScrollBar>
#include <QTabBar>

namespace tz {

bool Ansichtssperre::eventFilter(QObject *o, QEvent *e)
{
    switch (e->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
    case QEvent::Wheel:
    case QEvent::DragEnter:
    case QEvent::Drop:
    case QEvent::ContextMenu:
        break;
    default:
        return false;
    }
    auto *w = qobject_cast<QWidget *>(o);
    if (!w || !m_bereich || !(w == m_bereich || m_bereich->isAncestorOf(w)))
        return false;
    auto hat = [w, this](auto pruefe) {
        for (QWidget *x = w; x && x != m_bereich; x = x->parentWidget())
            if (pruefe(x))
                return true;
        return false;
    };
    if (hat([](QWidget *x) {
            return qobject_cast<QScrollBar *>(x) || qobject_cast<QTabBar *>(x) || qobject_cast<QHeaderView *>(x);
        }))
        return false;
    if (e->type() == QEvent::Wheel)
        return hat([](QWidget *x) {
                   return qobject_cast<QComboBox *>(x) || qobject_cast<QAbstractSpinBox *>(x)
                          || qobject_cast<QAbstractSlider *>(x);
               })
               && (!m_schlucken || m_schlucken(w, true));
    if (e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease) {
        const int k = static_cast<QKeyEvent *>(e)->key();
        const bool blaettern = k == Qt::Key_Up || k == Qt::Key_Down || k == Qt::Key_PageUp || k == Qt::Key_PageDown
                               || k == Qt::Key_Home || k == Qt::Key_End || k == Qt::Key_Tab || k == Qt::Key_Backtab;
        if (blaettern && hat([](QWidget *x) { return qobject_cast<QAbstractItemView *>(x) != nullptr; }))
            return false;
    }
    if (m_schlucken) {
        const bool druecken = e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick
                              || e->type() == QEvent::KeyPress || e->type() == QEvent::Drop
                              || e->type() == QEvent::Wheel || e->type() == QEvent::ContextMenu;
        return m_schlucken(w, druecken);
    }
    return true;
}

} // namespace tz
