#include "radsperre.h"

#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QEvent>

namespace tz {

namespace {

bool inRollbereich(const QWidget *feld)
{
    for (const QWidget *w = feld; w && !w->isWindow(); w = w->parentWidget())
        if (qobject_cast<const QAbstractScrollArea *>(w->parentWidget()))
            return true;
    return false;
}

class Radsperren final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Wheel || !(qobject_cast<QComboBox *>(o) || qobject_cast<QAbstractSpinBox *>(o))
            || !inRollbereich(static_cast<QWidget *>(o)))
            return false;
        e->ignore(); // weiter an das Elternfenster, also an die Liste
        return true;
    }
};

} // namespace

bool Radsperre::eventFilter(QObject *, QEvent *e)
{
    if (e->type() != QEvent::Wheel)
        return false;
    e->ignore(); // weiter an das Elternfenster
    return true;
}

void richteRadsperreEin()
{
    qApp->installEventFilter(new Radsperren(qApp));
}

} // namespace tz
