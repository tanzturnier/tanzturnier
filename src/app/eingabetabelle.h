#pragma once

#include <QAbstractItemDelegate>
#include <QTableWidget>

namespace tz {

// Tabelle, die beim Abtippen von allein weitergeht: Die Eingabetaste übernimmt
// den Wert (oder lässt ihn stehen) und meldet das Feld; wohin es weitergeht,
// entscheidet der Empfänger (Kreuzsummen, AJS-Zettel).
class EingabeTabelle : public QTableWidget {
    Q_OBJECT
public:
    using QTableWidget::QTableWidget;

signals:
    void eingabe(int zeile, int spalte);
    void blaettern(int richtung);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEditor(QWidget *editor, QAbstractItemDelegate::EndEditHint hinweis) override;
};

} // namespace tz
