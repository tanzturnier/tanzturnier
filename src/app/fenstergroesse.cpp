#include "fenstergroesse.h"

#include "systemfarben.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QLayout>
#include <QMainWindow>
#include <QScreen>
#include <QScrollArea>

#include <algorithm>

namespace tz {

namespace {

constexpr int kTitelleiste = 40; // Vor dem Anzeigen ist der Rahmen noch unbekannt.

class Groessenfilter final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::LayoutRequest)
            if (auto *d = qobject_cast<QDialog *>(o))
                wachse(d, false);
        // Gleich in der richtigen Höhe: Wächst das Fenster erst nach dem Anzeigen, hat das System den Platz schon für die
        // alte Höhe gewählt; unter X11 lag es dann bei jedem Öffnen woanders.
        if (e->type() == QEvent::Show && !e->spontaneous())
            if (auto *d = qobject_cast<QDialog *>(o))
                wachse(d, true);
        // Der Selbsttest läuft auf einem kleinen Ersatzbildschirm und braucht die vollen Größen.
        if (e->type() == QEvent::Show && !e->spontaneous() && QGuiApplication::platformName() != QLatin1String("offscreen"))
            if (qobject_cast<QDialog *>(o) || qobject_cast<QMainWindow *>(o))
                begrenzeAufBildschirm(static_cast<QWidget *>(o));
        return false;
    }

private:
    // Um wie viel rollbare Inhalte (rollbar mit `ganzOeffnen`) höher sind als ihr Platz. Nach dem Öffnen zählt nur, was
    // dazugekommen ist: Ein von Hand kleiner gezogenes Fenster bleibt klein.
    static int verdeckt(QDialog *d, bool oeffnen)
    {
        static constexpr char kGemerkt[] = "ganzeHoehe";
        int summe = 0;
        for (QScrollArea *r : d->findChildren<QScrollArea *>()) {
            QWidget *w = r->widget();
            if (!r->property(kGanzOeffnen).toBool() || !w || !w->layout() || !w->isVisible())
                continue;
            w->layout()->activate();
            const int ganz = w->layout()->hasHeightForWidth() ? w->layout()->totalHeightForWidth(r->viewport()->width()) : w->sizeHint().height();
            const int vorher = oeffnen ? 0 : r->property(kGemerkt).toInt();
            r->setProperty(kGemerkt, ganz);
            summe += std::clamp(ganz - r->viewport()->height(), 0, std::max(0, ganz - vorher));
        }
        return summe;
    }

    static void wachse(QDialog *d, bool oeffnen)
    {
        QLayout *l = d->layout();
        if (!l || !d->isWindow() || !d->isVisible() || d->isMaximized() || d->isFullScreen())
            return;
        l->activate(); // sonst gelten noch die alten Maße der inneren Layouts
        // Ohne umbrechenden Text hält Qt die Mindesthöhe selbst ein.
        const int mindestens = l->hasHeightForWidth() ? std::max(d->height(), l->totalMinimumHeightForWidth(d->width())) : d->height();
        const int bedarf = mindestens + verdeckt(d, oeffnen);
        const QRect platz = d->screen()->availableGeometry();
        // Beim Öffnen ist der Rahmen noch unbekannt.
        const int rahmen = oeffnen ? std::max(kTitelleiste, d->frameGeometry().height() - d->height()) : d->frameGeometry().height() - d->height();
        const int hoehe = std::min({bedarf, d->maximumHeight(), platz.height() - rahmen});
        static constexpr char kZuletzt[] = "hoeheZuletzt";
        const int vorher = d->property(kZuletzt).toInt();
        if (hoehe > d->height())
            d->resize(d->width(), hoehe);
        d->setProperty(kZuletzt, d->height());
        // R2-FL-3: Auch wenn Qt selbst vergrößert hat (Mindesthöhe), rückt das Fenster nach.
        if (d->height() <= vorher)
            return;
        if (oeffnen)
            return; // den Platz wählen danach QDialog und das System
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

void zentriere(QWidget *fenster)
{
    if (QLayout *l = fenster->layout())
        l->activate(); // wächst jetzt auf die Mindestgröße, nicht erst nach dem Anzeigen
    begrenzeAufBildschirm(fenster);
    fenster->winId(); // erst mit dem Systemfenster ist die Titelleiste bekannt
    QRect rahmen = fenster->frameGeometry();
    rahmen.moveCenter(fenster->screen()->availableGeometry().center());
    fenster->move(rahmen.topLeft());
}

void richteFenstergroesseEin()
{
    qApp->installEventFilter(new Groessenfilter(qApp));
}

} // namespace tz
