#include "tabellenoptik.h"

#include "ablaufseite.h"
#include "runden.h"
#include "seiten.h"

#include <QApplication>
#include <QEvent>
#include <QHeaderView>
#include <QTableWidget>

namespace tz {

namespace {

class Tabellenfilter final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Polish)
            return false;
        auto *t = qobject_cast<QTableWidget *>(o);
        if (!t || dynamic_cast<ZettelTabelle *>(t) || dynamic_cast<KreuzTabelle *>(t) || dynamic_cast<WertungsTabelle *>(t))
            return false;
        t->setShowGrid(false);
        t->setAlternatingRowColors(true);
        t->setFrameShape(QFrame::NoFrame);
        QHeaderView *kopf = t->horizontalHeader();
        kopf->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        kopf->setHighlightSections(false);
        QHeaderView *zeilen = t->verticalHeader();
        if (!zeilen->isVisible())
            zeilen->setDefaultSectionSize(std::max(zeilen->defaultSectionSize(), t->fontMetrics().height() + 12));
        return false;
    }
};

} // namespace

void richteTabellenoptikEin()
{
    qApp->installEventFilter(new Tabellenfilter(qApp));
}

} // namespace tz
