#include "eingabetabelle.h"

#include <QKeyEvent>

namespace tz {

void EingabeTabelle::keyPressEvent(QKeyEvent *e)
{
    if (state() != QAbstractItemView::EditingState) {
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
            if (currentRow() >= 0 && !e->isAutoRepeat()) // gehaltene Taste läuft nicht durch die Tabelle
                emit eingabe(currentRow(), currentColumn());
            return; // nicht an den Dialog: dort schlösse die Taste das Fenster
        }
        if (e->key() == Qt::Key_PageDown || e->key() == Qt::Key_PageUp) {
            emit blaettern(e->key() == Qt::Key_PageDown ? 1 : -1);
            return;
        }
    }
    QTableWidget::keyPressEvent(e);
}

void EingabeTabelle::closeEditor(QWidget *editor, QAbstractItemDelegate::EndEditHint hinweis)
{
    const int z = currentRow(), s = currentColumn();
    QTableWidget::closeEditor(editor, hinweis);
    if (hinweis == QAbstractItemDelegate::SubmitModelCache && z >= 0)
        emit eingabe(z, s);
}

} // namespace tz
