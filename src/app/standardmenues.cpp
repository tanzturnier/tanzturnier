#include "standardmenues.h"

#include "freiesfenster.h"

#include <QApplication>
#include <QCoreApplication>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMetaObject>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

// Standardbefehle, weitergereicht an das Eingabefeld mit dem Fokus.
void baueBearbeitenmenue(QMainWindow *fenster)
{
    QMenu *m = fenster->menuBar()->addMenu(Texte::tr("&Bearbeiten"));
    auto befehl = [fenster, m](const QString &text, QKeySequence::StandardKey taste, const char *slot) {
        QAction *a = m->addAction(text, taste, fenster, [slot] {
            if (QWidget *w = QApplication::focusWidget(); w && w->metaObject()->indexOfSlot(slot) >= 0)
                QMetaObject::invokeMethod(w, QByteArray(slot).chopped(2).constData());
        });
        // Nur aktiv, wenn das Feld den Befehl kennt; sonst bekäme z. B. eine
        // Tabelle ihre Tastendrücke nicht mehr.
        auto pruefe = [a, slot](QWidget *, QWidget *neu) {
            a->setEnabled(neu && neu->metaObject()->indexOfSlot(slot) >= 0);
        };
        pruefe(nullptr, QApplication::focusWidget());
        QObject::connect(qApp, &QApplication::focusChanged, a, pruefe);
    };
    befehl(Texte::tr("&Widerrufen"), QKeySequence::Undo, "undo()");
    befehl(Texte::tr("Wieder&holen"), QKeySequence::Redo, "redo()");
    m->addSeparator();
    befehl(Texte::tr("&Ausschneiden"), QKeySequence::Cut, "cut()");
    befehl(Texte::tr("&Kopieren"), QKeySequence::Copy, "copy()");
    befehl(Texte::tr("&Einfügen"), QKeySequence::Paste, "paste()");
    m->addSeparator();
    befehl(Texte::tr("A&lles auswählen"), QKeySequence::SelectAll, "selectAll()");
}

// Menü „Fenster“ mit den offenen Fenstern.
void baueFenstermenue(QMainWindow *fenster)
{
#ifdef Q_OS_MACOS
    QMenu *m = fenster->menuBar()->addMenu(Texte::tr("Fenster"));
    m->addAction(Texte::tr("Im Dock ablegen"), QKeySequence(Qt::CTRL | Qt::Key_M), fenster, [] {
        if (QWidget *w = QApplication::activeWindow())
            w->showMinimized();
    });
    m->addAction(Texte::tr("Zoomen"), fenster, [] {
        if (QWidget *w = QApplication::activeWindow())
            w->isMaximized() ? w->showNormal() : w->showMaximized();
    });
    m->addSeparator();
#else
    QMenu *m = fenster->menuBar()->addMenu(Texte::tr("&Fenster"));
#endif
    m->setObjectName(QStringLiteral("fenstermenue"));
    QAction *haupt = m->addAction(Texte::tr("&Hauptfenster"), hauptfensterKuerzel(), fenster, [fenster] { holeNachVorn(fenster); });
    haupt->setShortcutContext(Qt::ApplicationShortcut); // aus jedem Fenster; diese Menüleiste hat nur das Hauptfenster
    haupt->setCheckable(true);
    QObject::connect(m, &QMenu::aboutToShow, fenster, [fenster, m, haupt] {
        haupt->setChecked(fenster->isActiveWindow());
        const QList<QAction *> alle = m->actions();
        for (qsizetype i = alle.indexOf(haupt) + 1; i < alle.size(); ++i)
            delete alle.at(i);
        for (QWidget *w : freieFenster(fenster)) {
            QString titel = w->windowTitle().remove(QStringLiteral("[*]"));
            QAction *a = m->addAction(titel.replace(QLatin1Char('&'), QLatin1String("&&")), w, [w] { holeNachVorn(w); });
            a->setCheckable(true);
            a->setChecked(w->isActiveWindow());
        }
    });
}

} // namespace tz
