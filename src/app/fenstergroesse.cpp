#include "fenstergroesse.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QLayout>
#include <QMainWindow>
#include <QScreen>

#include <algorithm>

namespace tz {

namespace {

class Groessenfilter final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::LayoutRequest)
            if (auto *d = qobject_cast<QDialog *>(o))
                wachse(d);
        // Der Selbsttest läuft auf einem kleinen Ersatzbildschirm und braucht die vollen Größen.
        if (e->type() == QEvent::Show && !e->spontaneous() && QGuiApplication::platformName() != QLatin1String("offscreen"))
            if (qobject_cast<QDialog *>(o) || qobject_cast<QMainWindow *>(o))
                begrenzeAufBildschirm(static_cast<QWidget *>(o));
        return false;
    }

private:
    static void wachse(QDialog *d)
    {
        QLayout *l = d->layout();
        if (!l || !d->isWindow() || !d->isVisible() || d->isMaximized() || d->isFullScreen())
            return;
        // Ohne umbrechenden Text hält Qt die Mindesthöhe selbst ein.
        if (!l->hasHeightForWidth())
            return;
        l->activate(); // sonst gelten noch die alten Maße der inneren Layouts
        const QRect platz = d->screen()->availableGeometry();
        const int rahmen = d->frameGeometry().height() - d->height();
        const int hoehe = std::min({l->totalMinimumHeightForWidth(d->width()), d->maximumHeight(), platz.height() - rahmen});
        if (hoehe <= d->height())
            return;
        d->resize(d->width(), hoehe);
        // Die Knöpfe unten müssen erreichbar bleiben.
        const int ueber = d->frameGeometry().bottom() - platz.bottom();
        if (ueber > 0)
            d->move(d->x(), std::max(platz.top(), d->y() - ueber));
    }
};

} // namespace

void begrenzeAufBildschirm(QWidget *fenster)
{
    if (!fenster->isWindow() || fenster->isMaximized() || fenster->isFullScreen())
        return;
    constexpr int kTitelleiste = 40; // Vor dem Anzeigen ist der Rahmen noch unbekannt.
    const QRect platz = fenster->screen()->availableGeometry().adjusted(0, 0, 0, -kTitelleiste);
    if (fenster->width() > platz.width() || fenster->height() > platz.height())
        fenster->resize(fenster->size().boundedTo(platz.size()));
    if (!fenster->testAttribute(Qt::WA_Moved))
        return; // das System wählt den Platz
    const QPoint p(std::max(platz.left(), std::min(fenster->x(), platz.right() + 1 - fenster->width())),
                   std::max(platz.top(), std::min(fenster->y(), platz.bottom() + 1 - fenster->height())));
    if (p != fenster->pos())
        fenster->move(p);
}

void richteFenstergroesseEin()
{
    qApp->installEventFilter(new Groessenfilter(qApp));
}

} // namespace tz
