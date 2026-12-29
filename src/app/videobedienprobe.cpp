// Bedienprobe für `--video-bedienen SOCKEL`: öffnet das Steuerfenster der
// Videoausgabe mit erfundenen Beispieldaten und lässt sich darüber bedienen wie
// von einem Menschen – mit Maus und Tastatur auf Bildpunkten, nicht über
// Funktionen. Zurück kommt ein Bild aller offenen Fenster. Damit prüft ein
// Tester den Vorlageneditor, der nur sieht, was auch der Nutzer sieht.
// Gesteuert wird mit werkzeuge/video-bedienen.py.
#include "videoausgabe.h"

#include "demo.h"

#include <QApplication>
#include <QCursor>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPolygon>
#include <QScreen>
#include <QTimer>
#include <QWidget>
#include <QWindow>

#include <qpa/qwindowsysteminterface.h>

#include <algorithm>
#include <memory>

namespace tz {

namespace {

constexpr int kTitelhoehe = 26;

// Offene Fenster von hinten nach vorn: Dialoge vor ihrem Fenster, das aktive Fenster mit den
// seinen vor den übrigen, Menüs und Sprechblasen ganz vorn.
QList<QWidget *> fensterstapel()
{
    QList<QWidget *> f;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->windowHandle() && w->width() > 1)
            f << w;
    // Nach dem Besitzer, nicht nach dem Elternfenster: Freie Fenster haben keinen (freiesfenster.h).
    const auto wurzel = [](const QWindow *w) {
        while (w && w->transientParent())
            w = w->transientParent();
        return w;
    };
    const QWidget *aktiv = QApplication::activeWindow();
    const QWindow *vorn = aktiv ? wurzel(aktiv->windowHandle()) : nullptr;
    const auto rang = [&](QWidget *w) {
        int tiefe = 0;
        for (const QWindow *e = w->windowHandle()->transientParent(); e; e = e->transientParent())
            ++tiefe;
        if (w->windowType() == Qt::ToolTip)
            return 1000000;
        if (w->windowType() == Qt::Popup)
            return 10000 + tiefe;
        return tiefe * 10 + (w->isActiveWindow() ? 5 : 0) + (vorn && wurzel(w->windowHandle()) == vorn ? 500 : 0) + (w->isModal() ? 1000 : 0);
    };
    std::stable_sort(f.begin(), f.end(), [&](QWidget *a, QWidget *b) { return rang(a) < rang(b); });
    return f;
}

QWidget *fensterAn(const QPoint &p)
{
    const QList<QWidget *> f = fensterstapel();
    for (auto it = f.crbegin(); it != f.crend(); ++it)
        if ((*it)->windowType() != Qt::ToolTip && (*it)->geometry().contains(p))
            return *it;
    return nullptr;
}

class Bedienung : public QObject {
public:
    explicit Bedienung(QWidget *erstes)
        : m_erstes(erstes)
    {
    }

    QJsonObject fuehreAus(const QJsonObject &o)
    {
        const QString was = o.value(QLatin1String("was")).toString();
        const QPoint p(o.value(QLatin1String("x")).toInt(), o.value(QLatin1String("y")).toInt());
        const Qt::KeyboardModifiers mit = modifikatoren(o.value(QLatin1String("mit")).toString());
        if (was == QLatin1String("zeige")) {
            bewege(p, mit);
        } else if (was == QLatin1String("klick") || was == QLatin1String("doppelklick") || was == QLatin1String("rechtsklick")) {
            const Qt::MouseButton k = was == QLatin1String("rechtsklick") ? Qt::RightButton : Qt::LeftButton;
            bewege(p, mit);
            druecke(p, k, mit);
            if (was == QLatin1String("doppelklick"))
                QTimer::singleShot(60, this, [this, p, k, mit] { doppelt(p, k, mit); }); // nach dem ersten Klick
        } else if (was == QLatin1String("ziehe")) {
            const QPoint bis(o.value(QLatin1String("x2")).toInt(), o.value(QLatin1String("y2")).toInt());
            bewege(p, mit);
            m_ziel = fensterAn(p);
            maus(p, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress, mit);
            for (int i = 1; i <= 12; ++i)
                maus(p + (bis - p) * i / 12, Qt::LeftButton, Qt::NoButton, QEvent::MouseMove, mit);
            maus(bis, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease, mit);
            m_ziel = nullptr;
        } else if (was == QLatin1String("rad")) {
            if (QWidget *w = fensterAn(p)) {
                bewege(p, mit);
                QWindowSystemInterface::handleWheelEvent(w->windowHandle(), p - w->geometry().topLeft(), p, QPoint(),
                                                         QPoint(0, -120 * o.value(QLatin1String("n")).toInt()), mit);
            }
        } else if (was == QLatin1String("tippe")) {
            holeNachVorn();
            for (const QChar c : o.value(QLatin1String("text")).toString())
                taste(c == QLatin1Char('\n') ? Qt::Key_Return : Qt::Key_unknown, Qt::NoModifier, c == QLatin1Char('\n') ? QStringLiteral("\r") : QString(c));
        } else if (was == QLatin1String("taste")) {
            const QKeySequence s(o.value(QLatin1String("text")).toString(), QKeySequence::PortableText);
            if (s.isEmpty() || s[0].key() == Qt::Key_unknown)
                return {{"fehler", QStringLiteral("unbekannte Taste")}};
            holeNachVorn();
            taste(s[0].key(), s[0].keyboardModifiers(), QString());
        } else if (was == QLatin1String("ende")) {
            QCoreApplication::exit(0);
        } else if (was != QLatin1String("foto")) {
            return {{"fehler", QStringLiteral("unbekannter Befehl %1").arg(was)}};
        }
        return {};
    }

    // Ohne Fensterverwaltung ist nach dem Schließen eines Menüs kein Fenster mehr aktiv; am Rechner wäre es das vorderste.
    static void holeNachVorn()
    {
        if (QApplication::activePopupWidget() || QApplication::activeWindow())
            return;
        const QList<QWidget *> f = fensterstapel();
        for (auto it = f.crbegin(); it != f.crend(); ++it)
            if ((*it)->windowType() != Qt::ToolTip && (*it)->windowType() != Qt::Popup) {
                (*it)->activateWindow();
                QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
                return;
            }
    }

    QJsonObject foto(const QString &pfad) const
    {
        holeNachVorn();
        const QSize schirm = QGuiApplication::primaryScreen()->size();
        QImage b(schirm, QImage::Format_RGB32);
        b.fill(QColor(58, 92, 120));
        QPainter p(&b);
        QJsonArray titel;
        for (QWidget *w : fensterstapel()) {
            // Ohne Fensterverwaltung liegen neue Fenster oben am Rand: Platz für die Titelleiste schaffen.
            if (w->windowType() != Qt::ToolTip && w->windowType() != Qt::Popup && w->geometry().top() < kTitelhoehe)
                w->move(std::max(8, w->x()), kTitelhoehe + 4);
            const QRect g = w->geometry();
            if (w->windowType() != Qt::ToolTip && w->windowType() != Qt::Popup) {
                const QRect t(g.left(), g.top() - kTitelhoehe, g.width(), kTitelhoehe);
                p.fillRect(t, w->isActiveWindow() ? QColor(222, 222, 226) : QColor(180, 180, 184));
                p.setPen(Qt::black);
                p.drawText(t, Qt::AlignCenter, w->windowTitle());
                titel << w->windowTitle();
            }
            p.drawPixmap(g.topLeft(), w->grab());
            p.setPen(QColor(60, 60, 60));
            p.drawRect(g.adjusted(-1, -1, 0, 0));
        }
        // Mauszeiger, damit zu sehen ist, wohin die letzte Eingabe ging.
        QPolygon pfeil({QPoint(0, 0), QPoint(0, 17), QPoint(4, 13), QPoint(7, 19), QPoint(10, 18), QPoint(7, 12), QPoint(12, 12)});
        pfeil.translate(m_maus);
        p.setPen(Qt::white);
        p.setBrush(Qt::black);
        p.drawPolygon(pfeil);
        p.end();
        if (!b.save(pfad))
            return {{"fehler", QStringLiteral("Bild lässt sich nicht schreiben: %1").arg(pfad)}};
        return {{"fenster", titel}};
    }

private:
    static Qt::KeyboardModifiers modifikatoren(const QString &s)
    {
        Qt::KeyboardModifiers m;
        m.setFlag(Qt::ShiftModifier, s.contains(QLatin1String("Shift")));
        m.setFlag(Qt::ControlModifier, s.contains(QLatin1String("Ctrl")));
        m.setFlag(Qt::AltModifier, s.contains(QLatin1String("Alt")));
        return m;
    }
    void maus(const QPoint &p, Qt::MouseButtons gedrueckt, Qt::MouseButton k, QEvent::Type art, Qt::KeyboardModifiers mit)
    {
        m_maus = p;
        QWidget *w = m_ziel ? m_ziel.data() : fensterAn(p);
        if (!w || !w->windowHandle())
            return;
        // Ein Klick holt sein Fenster nach vorn, wie am Rechner auch.
        if (art == QEvent::MouseButtonPress && w->windowType() != Qt::Popup && !w->isActiveWindow() && !QApplication::activeModalWidget()
            && !QApplication::activePopupWidget()) {
            w->raise();
            w->activateWindow();
        }
        QWindowSystemInterface::handleMouseEvent(w->windowHandle(), p - w->geometry().topLeft(), p, gedrueckt, k, art, mit);
    }
    void bewege(const QPoint &p, Qt::KeyboardModifiers mit)
    {
        QCursor::setPos(p);
        maus(p + QPoint(1, 0), Qt::NoButton, Qt::NoButton, QEvent::MouseMove, mit);
        maus(p, Qt::NoButton, Qt::NoButton, QEvent::MouseMove, mit);
    }
    void druecke(const QPoint &p, Qt::MouseButton k, Qt::KeyboardModifiers mit)
    {
        maus(p, k, k, QEvent::MouseButtonPress, mit);
        maus(p, Qt::NoButton, k, QEvent::MouseButtonRelease, mit);
    }
    // Offscreen macht Qt aus zwei schnellen Klicks keinen Doppelklick; das Fenster bekommt ihn deshalb fertig.
    void doppelt(const QPoint &p, Qt::MouseButton k, Qt::KeyboardModifiers mit)
    {
        const QPointer<QWidget> w = fensterAn(p);
        if (!w || !w->windowHandle())
            return;
        QMouseEvent e(QEvent::MouseButtonDblClick, p - w->geometry().topLeft(), p, k, k, mit);
        QCoreApplication::sendEvent(w->windowHandle(), &e);
        if (w)
            maus(p, Qt::NoButton, k, QEvent::MouseButtonRelease, mit);
    }
    void taste(int k, Qt::KeyboardModifiers mit, const QString &text)
    {
        QWidget *a = QApplication::activeModalWidget() ? QApplication::activeModalWidget() : QApplication::activeWindow();
        QWindow *w = a ? a->window()->windowHandle() : nullptr;
        QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyPress, k, mit, text);
        QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyRelease, k, mit, text);
    }

    QPointer<QWidget> m_erstes, m_ziel;
    QPoint m_maus;
};

} // namespace

int starteVideoBedienung(const QString &sockel)
{
    Veranstaltung v = druckDemo();
    VideoSteuerung st(v);
    st.setzeTurnier(0);
    st.move(40, 60);
    st.show();
    st.activateWindow();
    Bedienung bedienung(&st);
    QLocalServer::removeServer(sockel);
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(sockel)) {
        qWarning("%s", qPrintable(server.errorString()));
        return 1;
    }
    QObject::connect(&server, &QLocalServer::newConnection, &server, [&] {
        QLocalSocket *s = server.nextPendingConnection();
        QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        QObject::connect(s, &QLocalSocket::readyRead, s, [s, &bedienung] {
            if (!s->canReadLine())
                return;
            const QJsonObject o = QJsonDocument::fromJson(s->readLine()).object();
            QJsonObject aus = bedienung.fuehreAus(o);
            // Eingaben laufen über die Ereignisschleife; das Bild entsteht danach.
            QTimer::singleShot(std::clamp(o.value(QLatin1String("warte")).toInt(400), 0, 60000), s, [s, o, aus, &bedienung]() mutable {
                const QJsonObject f = bedienung.foto(o.value(QLatin1String("bild")).toString());
                for (auto it = f.begin(); it != f.end(); ++it)
                    aus.insert(it.key(), it.value());
                s->write(QJsonDocument(aus).toJson(QJsonDocument::Compact) + '\n');
                s->flush();
            });
        });
    });
    return QCoreApplication::exec();
}

} // namespace tz
