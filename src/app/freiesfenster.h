// Freie Fenster: Turnier, Check-in, Videoausgabe, Druckdialog, Ligatabelle, Serienwertung. Sie bleiben Kinder des
// Hauptfensters und werden mit ihm abgebaut, haben für das Fenstersystem aber keinen Besitzer. Ein
// Fenster mit Besitzer hält Windows immer über ihm und führt es nicht in der Taskleiste.
//
// macOS ordnet solche Fenster ohnehin frei an; dort bleibt alles, wie Qt es vorgibt.
#pragma once

#include <QKeySequence>
#include <QList>

class QWidget;

namespace tz {

// Einmal vor dem ersten show().
void machFrei(QWidget *fenster);

// Die sichtbaren freien Fenster von `haupt`, in der Reihenfolge des Öffnens.
QList<QWidget *> freieFenster(const QWidget *haupt);

// Zeigen, aus der Taskleiste zurückholen, nach vorn. Ein freies Fenster bleibt auch dann vorn, wenn das
// Hauptfenster den Klick, der es geöffnet hat, erst danach zu Ende bearbeitet.
void holeNachVorn(QWidget *fenster);

// Holt aus jedem Fenster das Hauptfenster nach vorn (Menü „Fenster“).
inline QKeySequence hauptfensterKuerzel() { return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H); }

} // namespace tz
