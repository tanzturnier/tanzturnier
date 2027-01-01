#include "freiesfenster.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QTimer>
#include <QWindow>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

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

// Liegt das Hauptfenster vorn? Unter Windows hat die Liste links einen eigenen Tastaturfokus, den Qt
// nicht kennt; dort zählt zusätzlich, was das System als vorderstes Fenster nennt.
bool liegtVorn(const QWidget *haupt)
{
    if (QGuiApplication::focusWindow() && QGuiApplication::focusWindow() == haupt->windowHandle())
        return true;
#ifdef Q_OS_WIN
    return haupt->windowHandle() && GetForegroundWindow() == reinterpret_cast<HWND>(haupt->windowHandle()->winId());
#else
    return false;
#endif
}

// Ein Doppelklick im Hauptfenster öffnet das Fenster schon beim Drücken. Danach arbeitet das System den
// Klick im Hauptfenster noch zu Ende ab und kann es dabei wieder nach vorn holen. Kurz nach dem Öffnen
// geht das neue Fenster deshalb noch einmal davor. Klickt jemand in dieser Zeit selbst in das
// Hauptfenster, oder liegt ein anderes Fenster oder Programm vorn, bleibt alles, wie es ist.
class Vornhalter final : public QObject {
public:
    explicit Vornhalter(QObject *eltern) : QObject(eltern)
    {
        m_takt.setInterval(50);
        connect(&m_takt, &QTimer::timeout, this, [this] { pruefe(); });
    }

    void halte(QWidget *fenster)
    {
        m_fenster = fenster;
        m_haupt = fenster->parentWidget() ? fenster->parentWidget()->window() : nullptr;
        if (!istFrei(fenster) || !m_haupt)
            return lasse();
        m_rest = 12; // 0,6 s
        m_takt.start();
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::MouseButtonPress && o->isWidgetType() && m_haupt && static_cast<QWidget *>(o)->window() == m_haupt)
            lasse();
        return false;
    }

private:
    void lasse()
    {
        m_takt.stop();
        qApp->removeEventFilter(this);
    }

    void pruefe()
    {
        if (!m_fenster || !m_haupt || !m_fenster->isVisible() || m_fenster->isMinimized())
            return lasse();
        if (liegtVorn(m_haupt) && !QApplication::activeModalWidget() && !QApplication::activePopupWidget()) {
            m_fenster->raise();
            m_fenster->activateWindow();
        }
        if (--m_rest <= 0)
            lasse();
    }

    QTimer m_takt;
    QPointer<QWidget> m_fenster, m_haupt;
    int m_rest = 0;
};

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
    static QPointer<Vornhalter> halter;
    if (!halter)
        halter = new Vornhalter(qApp);
    halter->halte(fenster); // das Hauptfenster selbst beendet ein laufendes Halten
}

} // namespace tz
