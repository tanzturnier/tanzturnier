#include "freiesfenster.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QPointer>
#include <QWindow>

namespace tz {

namespace {

constexpr const char *kFrei = "tzFreiesFenster";

bool istFrei(const QWidget *w) { return w->property(kFrei).toBool(); }

#ifndef Q_OS_MACOS
// Das freie Fenster, zu dem `w` gehört (es selbst oder ein Dialog davor), sonst nullptr. Es zählt der
// Besitzer, nicht das Elternfenster: Rückfragen kommen auch aus einem umgehängten Dialog.
const QWindow *freieWurzel(const QWindow *w)
{
    while (w && !w->property(kFrei).toBool())
        w = w->transientParent();
    return w;
}

// Qt trägt den Besitzer beim Anlegen des Systemfensters ein und gibt ihn beim Anzeigen weiter. Das
// Ereignis Show liegt dazwischen, auch wenn das Systemfenster neu angelegt wurde.
class Besitzerfilter final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Show || e->spontaneous() || !o->isWidgetType())
            return false;
        auto *w = static_cast<QWidget *>(o);
        if (!w->isWindow() || !w->windowHandle())
            return false;
        QWindow *fenster = w->windowHandle();
        if (istFrei(w)) {
            fenster->setProperty(kFrei, true);
            fenster->setTransientParent(nullptr);
            return false;
        }
        // Ein Dialog des Hauptfensters, der aus einem freien Fenster heraus aufgeht, gehört vor
        // dieses. Sonst käme das Hauptfenster mit nach vorn und läge nach dem Schließen darüber.
        // Nur der Besitzer wechselt: Gelöscht wird der Dialog weiter mit seinem Elternfenster.
        if (!qobject_cast<QDialog *>(w) || !w->parentWidget())
            return false;
        const QWidget *aktiv = QApplication::activeModalWidget(); // darüber muss jeder weitere Dialog
        if (!aktiv || aktiv == w)
            aktiv = QApplication::activeWindow();
        QWindow *vorn = aktiv && aktiv != w && aktiv->isVisible() ? aktiv->windowHandle() : nullptr;
        if (const QWindow *wurzel = freieWurzel(vorn); wurzel && wurzel != freieWurzel(fenster))
            fenster->setTransientParent(vorn);
        return false;
    }
};
#endif

} // namespace

void machFrei(QWidget *fenster)
{
    fenster->setProperty(kFrei, true);
#ifndef Q_OS_MACOS
    static QPointer<Besitzerfilter> filter;
    if (!filter) {
        filter = new Besitzerfilter(qApp);
        qApp->installEventFilter(filter);
    }
    // Dialoge hält auch X11 über den übrigen Fenstern. Als Fenster haben sie dazu alle Knöpfe der Titelleiste.
    fenster->setWindowFlags(Qt::Window);
    // Das Programm endet wie bisher mit dem Hauptfenster, auch wenn noch eines offen ist.
    fenster->setAttribute(Qt::WA_QuitOnClose, false);
#endif
}

QList<QWidget *> freieFenster(const QWidget *haupt)
{
    QList<QWidget *> l;
    for (QWidget *w : haupt->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
        if (istFrei(w) && w->isVisible())
            l << w;
    return l;
}

void holeNachVorn(QWidget *fenster)
{
    if (fenster->isMinimized())
        fenster->setWindowState(fenster->windowState() & ~Qt::WindowMinimized);
    fenster->show();
    fenster->raise();
    fenster->activateWindow();
}

} // namespace tz
