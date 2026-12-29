#include "tabellenoptik.h"

#include "ablaufseite.h"
#include "gestaltung.h"
#include "runden.h"
#include "seiten.h"
#include "spaltenbreiten.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTreeWidget>

#include <typeinfo>

namespace tz {

namespace {

#ifdef Q_OS_WIN
// Qts Stil „windows11“ zeichnet auch ohne Gitter Spaltenlinien, jeweils auf dem
// letzten Pixel der Zelle; Windows 11 hat keine.
class OhneSpaltenlinien final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        p->save();
        p->setClipRect(option.rect.adjusted(0, 0, -1, 0), Qt::IntersectClip);
        QStyledItemDelegate::paint(p, option, index);
        p->restore();
    }
};
#endif

// Zeilenhöhe der Systemlisten; Qt nimmt sonst nur die Schrifthöhe.
class Listenzeile final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.setHeight(std::max(s.height(), option.fontMetrics.height() + 10));
        return s;
    }
};

class Tabellenfilter final : public QObject {
public:
    using QObject::QObject;

private:
#ifdef Q_OS_WIN
    // Fluent-Maße: Felder und Knöpfe 32 Pixel hoch, Knopftext mit Luft. Der
    // Qt-Stil „windows11“ zeichnet sie sonst so gedrungen wie unter Windows 10.
    // Editoren in Tabellenzellen und Felder mit fester Höhe bleiben.
    static void windowsMass(QWidget *w)
    {
        constexpr int hoehe = 32;
        auto *knopf = qobject_cast<QPushButton *>(w);
        if (!knopf && !qobject_cast<QLineEdit *>(w) && !qobject_cast<QComboBox *>(w) && !qobject_cast<QAbstractSpinBox *>(w))
            return;
        if (w->maximumHeight() < hoehe || w->minimumHeight() >= hoehe)
            return;
        for (QWidget *x = w->parentWidget(); x; x = x->parentWidget())
            if (qobject_cast<QAbstractItemView *>(x) || qobject_cast<QAbstractSpinBox *>(x) || qobject_cast<QComboBox *>(x))
                return;
        w->setMinimumHeight(hoehe);
        if (knopf && !knopf->text().isEmpty() && knopf->minimumWidth() == 0)
            knopf->setMinimumWidth(std::min(knopf->maximumWidth(), knopf->sizeHint().width() + 16));
    }
#endif

    static void richteDialogEin(QDialog *d)
    {
#ifdef Q_OS_WIN
        if (qobject_cast<QMessageBox *>(d))
            d->setFont(QApplication::font()); // eigene, kleinere Meldungsschrift von Windows
        else if (QLayout *l = d->layout(); l && l->contentsMargins().left() > 0 && l->contentsMargins().left() < 24)
            l->setContentsMargins(abstand::kWeit, abstand::kGruppe, abstand::kWeit, abstand::kGruppe);
#endif
#ifdef Q_OS_MACOS
        // Qt lässt Textfelder in Formularen auf dem Mac sonst auf Mindestbreite.
        for (QFormLayout *f : d->findChildren<QFormLayout *>())
            if (f->fieldGrowthPolicy() == QFormLayout::FieldsStayAtSizeHint)
                f->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
        for (QTextBrowser *t : d->findChildren<QTextBrowser *>())
            t->setFrameShape(QFrame::NoFrame);
        for (QTreeWidget *t : d->findChildren<QTreeWidget *>()) {
            t->setFrameShape(QFrame::NoFrame);
            t->setAlternatingRowColors(true);
        }
#endif
        // Nicht höher als der Bildschirm, sonst liegen die Knöpfe unten außerhalb.
        if (const QScreen *s = d->screen(); s && !d->isFullScreen() && !qobject_cast<QMessageBox *>(d)) {
            const QSize platz = s->availableGeometry().size() - QSize(16, 48);
            // Ohne eigene Größe misst Qt erst beim Anzeigen; ein resize() hier schaltet das ab.
            const QSize g = d->testAttribute(Qt::WA_Resized) ? d->size() : d->sizeHint();
            if (g.width() > platz.width() || g.height() > platz.height())
                d->resize(g.boundedTo(platz));
        }
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
#ifdef Q_OS_MACOS
        // Leere Tabellen: Qt zeichnet die Köpfe dort in der größeren Grundschrift, misst
        // sie aber schmaler („Anlass“, „überzahlt“ abgeschnitten). Breite darum vorgeben.
        if (e->type() == QEvent::Show)
            if (auto *k = qobject_cast<QHeaderView *>(o);
                k && k->orientation() == Qt::Horizontal && k->model() && k->model()->rowCount() == 0) {
                QFont f = QApplication::font();
                f.setBold(true);
                for (int i = 0; i < k->count(); ++i)
                    if (k->sectionResizeMode(i) == QHeaderView::ResizeToContents
                        && !k->model()->headerData(i, Qt::Horizontal, Qt::SizeHintRole).isValid()) {
                        const QString text = k->model()->headerData(i, Qt::Horizontal).toString();
                        k->model()->setHeaderData(i, Qt::Horizontal,
                                                  QSize(QFontMetrics(f).horizontalAdvance(text) + 14, k->sizeHint().height()),
                                                  Qt::SizeHintRole);
                    }
            }
#endif
        if (e->type() != QEvent::Polish)
            return false;
#ifdef Q_OS_WIN
        windowsMass(qobject_cast<QWidget *>(o));
        // Für Listen und Tabellen gibt Windows eine eigene, kleinere Schrift vor; Qt
        // stellt sie bei jedem Farbwechsel wieder her, darum hier am Widget.
        if (auto *l = qobject_cast<QAbstractItemView *>(o);
            l && !l->testAttribute(Qt::WA_SetFont) && !dynamic_cast<ZettelTabelle *>(l) && !dynamic_cast<KreuzTabelle *>(l)
            && !dynamic_cast<WertungsTabelle *>(l))
            l->setFont(QApplication::font());
        if (auto *b = qobject_cast<QTabBar *>(o))
            b->setDrawBase(false);
#endif
        if (auto *d = qobject_cast<QDialog *>(o))
            richteDialogEin(d);
        if (auto *l = qobject_cast<QListWidget *>(o); l && l->viewMode() == QListView::ListMode) {
            if (const QAbstractItemDelegate *d = l->itemDelegate(); d && typeid(*d) == typeid(QStyledItemDelegate))
                l->setItemDelegate(new Listenzeile(l));
#ifdef Q_OS_MACOS
            l->setFrameShape(QFrame::NoFrame);
            l->setAlternatingRowColors(true);
#endif
        }
        auto *t = qobject_cast<QTableWidget *>(o);
        if (!t || dynamic_cast<ZettelTabelle *>(t) || dynamic_cast<KreuzTabelle *>(t) || dynamic_cast<WertungsTabelle *>(t))
            return false;
        haltSpaltenLesbar(t);
        t->setShowGrid(false);
#ifdef Q_OS_WIN
        if (t->itemDelegate() && typeid(*t->itemDelegate()) == typeid(QStyledItemDelegate))
            t->setItemDelegate(new OhneSpaltenlinien(t));
#endif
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
