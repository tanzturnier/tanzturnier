#include "systemfarben.h"

#include <QAbstractButton>
#include <QEvent>
#include <QIconEngine>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QApplication>
#include <QEvent>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QStyleHints>
#include <QStyle>
#include <QTimer>
#include <QWidget>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

// Farbtabelle: je Rolle hell / dunkel. Neutrale Töne kommen aus der Palette.
struct Eintrag {
    QRgb hell;
    QRgb dunkel;
};

Eintrag eintrag(Farbrolle r)
{
    switch (r) {
    case Farbrolle::Fehler: return {0xb3261e, 0xf2a59f};
    case Farbrolle::Erfolg: return {0x207a45, 0x7dd3a0};
    case Farbrolle::Wartet: return {0x9a6700, 0xe8b54a};
    case Farbrolle::Hinweis: return {0x496a8a, 0xa8c4e0};
    case Farbrolle::Aktiv: return {0x0e4f85, 0x8cc4f0};
    case Farbrolle::Gedaempft: return {0x5f6873, 0xa0a8b3};
    case Farbrolle::Keine: break;
    }
    return {0x1b1f24, 0xe6e8eb};
}

QPalette palette()
{
    return QApplication::palette();
}

// a nach b mischen, anteil 0 … 1.
QColor mische(const QColor &a, const QColor &b, double anteil)
{
    const double c = 1.0 - anteil;
    return QColor::fromRgbF(static_cast<float>(a.redF() * c + b.redF() * anteil),
                            static_cast<float>(a.greenF() * c + b.greenF() * anteil),
                            static_cast<float>(a.blueF() * c + b.blueF() * anteil));
}

const char *const kRolle = "tzFarbrolle";
const char *const kArt = "tzFarbart"; // 0 = Text, 1 = Band
const char *const kFett = "tzFett";
const char *const kAbstand = "tzAbstand";

void wendeAn(QWidget *w)
{
    const QVariant rv = w->property(kRolle);
    if (!rv.isValid())
        return;
    const auto r = static_cast<Farbrolle>(rv.toInt());
    const bool fett = w->property(kFett).toBool();
    QString stil;
    if (w->property(kArt).toInt() == 1) {
        stil = QStringLiteral("QLabel { background: %1; color: %2; padding: 4px %3px;%4 }")
                   .arg(flaechenfarbe(r).name(), farbe(r).name())
                   .arg(w->property(kAbstand).toInt())
                   .arg(fett ? QStringLiteral(" font-weight: 600;") : QString());
    } else {
        if (r != Farbrolle::Keine)
            stil = QStringLiteral("color: %1;").arg(farbe(r).name());
        if (fett)
            stil += QStringLiteral(" font-weight: 600;");
    }
    if (w->styleSheet() != stil)
        w->setStyleSheet(stil);
}

} // namespace

bool dunkelModus()
{
    switch (QGuiApplication::styleHints()->colorScheme()) {
    case Qt::ColorScheme::Dark: return true;
    case Qt::ColorScheme::Light: return false;
    case Qt::ColorScheme::Unknown: break;
    }
    const QPalette p = palette();
    return p.color(QPalette::Window).lightness() < p.color(QPalette::WindowText).lightness();
}

QColor farbe(Farbrolle r)
{
    if (r == Farbrolle::Keine)
        return palette().color(QPalette::Text);
    const Eintrag e = eintrag(r);
    return QColor::fromRgb(dunkelModus() ? e.dunkel : e.hell);
}

QColor flaechenfarbe(Farbrolle r)
{
    const QPalette p = palette();
    const QColor basis = p.color(QPalette::Base);
    if (r == Farbrolle::Keine || r == Farbrolle::Gedaempft)
        return mische(basis, p.color(QPalette::Text), dunkelModus() ? 0.07 : 0.035);
    return mische(basis, farbe(r), dunkelModus() ? 0.18 : 0.08);
}

QColor randfarbe(Farbrolle r)
{
    const QPalette p = palette();
    const QColor basis = p.color(QPalette::Base);
    if (r == Farbrolle::Keine || r == Farbrolle::Gedaempft)
        return mische(basis, p.color(QPalette::Text), dunkelModus() ? 0.22 : 0.16);
    return mische(basis, farbe(r), 0.45);
}

QColor akzentfarbe()
{
    const QColor a = palette().color(QPalette::Accent);
    if (a.isValid() && a.alpha() > 0)
        return a;
    return dunkelModus() ? QColor(0x6c, 0xb4, 0xee) : QColor(0x17, 0x69, 0xaa);
}

double kontrast(const QColor &a, const QColor &b)
{
    auto helligkeit = [](const QColor &c) {
        auto linear = [](double x) { return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); };
        return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
    };
    const double x = helligkeit(a), y = helligkeit(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

Knopffarben hauptaktionsfarben(const QColor &akzent)
{
    const QColor weiss(Qt::white), dunkel(0x1b, 0x1f, 0x24);
    if (kontrast(akzent, weiss) < 2.5) // Gelb, Hellblau: abgedunkelt wäre es eine andere Farbe
        return {akzent, dunkel};
    QColor flaeche = akzent;
    for (int i = 0; i < 20 && kontrast(flaeche, weiss) < 4.5; ++i)
        flaeche = mische(flaeche, QColor(Qt::black), 0.05);
    return {flaeche, weiss};
}

void setzeHauptaktion(QWidget *knopf, bool an)
{
    if (knopf->property("hauptaktion").toBool() == an)
        return;
    knopf->setProperty("hauptaktion", an);
    knopf->style()->unpolish(knopf);
    knopf->style()->polish(knopf);
    knopf->updateGeometry();
}

QColor markierung(Farbrolle r, int alpha)
{
    QColor c = farbe(r);
    c.setAlpha(alpha);
    return c;
}

QColor akzentMarkierung(int alpha)
{
    QColor c = akzentfarbe();
    c.setAlpha(alpha);
    return c;
}

QString htmlFarbe(Farbrolle r)
{
    return farbe(r).name();
}

QIcon farbpunkt(Farbrolle r, bool hohl)
{
    static QHash<int, QIcon> cache;
    const QColor c = farbe(r);
    const int schluessel = static_cast<int>(c.rgb() & 0xffffff) ^ (hohl ? 0x1000000 : 0);
    if (const auto it = cache.constFind(schluessel); it != cache.constEnd())
        return *it;
    const qreal dpr = 2.0;
    QPixmap bild(QSize(12, 12) * dpr);
    bild.setDevicePixelRatio(dpr);
    bild.fill(Qt::transparent);
    QPainter p(&bild);
    p.setRenderHint(QPainter::Antialiasing);
    if (hohl) {
        p.setPen(QPen(c, 1.4));
        p.setBrush(Qt::NoBrush);
    } else {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
    }
    p.drawEllipse(QRectF(2, 2, 8, 8));
    p.end();
    const QIcon icon(bild);
    cache.insert(schluessel, icon);
    return icon;
}

namespace {
// Gezeichnet statt Bilddatei: folgt so der Textfarbe (hell, dunkel, gesperrt) und jeder Auflösung.
// Die Zeichnung selbst füllt ein Feld von 16 × 16.
class Symbolmaler : public QIconEngine {
public:
    using Zeichnung = void (*)(QPainter &);
    explicit Symbolmaler(Zeichnung z) : m_zeichne(z) {}

    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        const QColor c = QApplication::palette().color(mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active,
                                                       QPalette::ButtonText);
        const qreal seite = std::min(rect.width(), rect.height());
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.center().x() + 0.5 - seite / 2, rect.center().y() + 0.5 - seite / 2);
        p->scale(seite / 16, seite / 16);
        p->setPen(QPen(c, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        m_zeichne(*p);
        p->restore();
    }
    QPixmap pixmap(const QSize &groesse, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap bild(groesse);
        bild.fill(Qt::transparent);
        QPainter p(&bild);
        paint(&p, QRect(QPoint(0, 0), groesse), mode, state);
        return bild;
    }
    QIconEngine *clone() const override { return new Symbolmaler(*this); }

private:
    Zeichnung m_zeichne;
};

void zeichneDrucker(QPainter &p)
{
    p.drawPolyline(QPolygonF({{4.5, 5.5}, {4.5, 1.7}, {11.5, 1.7}, {11.5, 5.5}}));         // Papier oben
    p.drawPolyline(QPolygonF({{4.5, 11.5}, {1.7, 11.5}, {1.7, 5.5}, {14.3, 5.5}, {14.3, 11.5}, {11.5, 11.5}})); // Gehäuse
    p.drawRect(QRectF(4.5, 9, 7, 5.3));                                                    // Ausdruck
}

void zeichneAuge(QPainter &p)
{
    QPainterPath lid(QPointF(1.2, 8));
    lid.quadTo(8, -0.6, 14.8, 8);
    lid.quadTo(8, 16.6, 1.2, 8);
    p.drawPath(lid);
    p.drawEllipse(QPointF(8, 8), 2.2, 2.2);
}
} // namespace

void setzeDrucksymbol(QAbstractButton *knopf)
{
    knopf->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::DocumentPrint, QIcon(new Symbolmaler(zeichneDrucker))));
}

void setzeVorschausymbol(QAbstractButton *knopf) { knopf->setIcon(QIcon(new Symbolmaler(zeichneAuge))); }

QString statuszeichen(const QString &schluessel)
{
    if (schluessel == QLatin1String("bereit"))
        return QStringLiteral("○ ");
    if (schluessel == QLatin1String("wartet"))
        return QStringLiteral("◷ ");
    if (schluessel == QLatin1String("blockiert"))
        return QStringLiteral("⚠ ");
    if (schluessel == QLatin1String("erledigt"))
        return QStringLiteral("✓ ");
    if (schluessel == QLatin1String("hinweis"))
        return QStringLiteral("⊘ ");
    return {};
}

void setzeTextrolle(QWidget *w, Farbrolle r, bool fett)
{
    if (!w)
        return;
    Farbschema::instanz(); // wacht ab der ersten Rolle
    w->setProperty(kRolle, static_cast<int>(r));
    w->setProperty(kArt, 0);
    w->setProperty(kFett, fett);
    wendeAn(w);
}

void setzeBandrolle(QWidget *w, Farbrolle r, bool fett, int abstand)
{
    if (!w)
        return;
    Farbschema::instanz();
    w->setProperty(kRolle, static_cast<int>(r));
    w->setProperty(kArt, 1);
    w->setProperty(kFett, fett);
    w->setProperty(kAbstand, abstand);
    wendeAn(w);
}

void alsSheet(QWidget *dialog)
{
#ifdef Q_OS_MACOS
    if (dialog && dialog->parentWidget())
        dialog->setWindowModality(Qt::WindowModal);
#else
    Q_UNUSED(dialog);
#endif
}

namespace {
class Rollbereich final : public QScrollArea {
public:
    using QScrollArea::QScrollArea;
    // Der Inhalt darf erst beim Anzeigen gemessen werden, er wird oft später gefüllt.
    QSize minimumSizeHint() const override
    {
        const int b = widget() ? widget()->minimumSizeHint().width() + verticalScrollBar()->sizeHint().width() : 0;
        return {b, 160};
    }
    QSize sizeHint() const override
    {
        const QSize s = widget() ? widget()->sizeHint() : QSize();
        return {s.width() + verticalScrollBar()->sizeHint().width(), s.height()};
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == widget() && e->type() == QEvent::LayoutRequest)
            updateGeometry();
        return QScrollArea::eventFilter(o, e);
    }
};

class Hinweisrolle final : public QScrollArea {
public:
    explicit Hinweisrolle(QLabel *text)
    {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidgetResizable(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        const bool zu = text->isHidden();
        setWidget(text);
        text->setAutoFillBackground(false); // setWidget() schaltet das ein
        viewport()->setAutoFillBackground(false);
        setVisible(!zu);
        passeAn();
    }
    QSize minimumSizeHint() const override
    {
        return {widget() ? widget()->minimumSizeHint().width() + verticalScrollBar()->sizeHint().width() : 0, minimumHeight()};
    }
    QSize sizeHint() const override { return minimumSizeHint(); }

protected:
    bool event(QEvent *e) override
    {
        const bool r = QScrollArea::event(e);
        if (e->type() == QEvent::LayoutRequest) // anderer Text, ohne dass der Hinweis dazwischen verborgen war
            passeAn();
        return r;
    }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == widget()) {
            if (e->type() == QEvent::ShowToParent || e->type() == QEvent::HideToParent)
                setVisible(e->type() == QEvent::ShowToParent);
            if (e->type() == QEvent::LayoutRequest || e->type() == QEvent::ShowToParent)
                passeAn();
        }
        return QScrollArea::eventFilter(o, e);
    }
    void resizeEvent(QResizeEvent *e) override
    {
        QScrollArea::resizeEvent(e);
        passeAn();
    }

private:
    void passeAn()
    {
        // Mit der ganzen Breite gemessen: Passt der Text so, braucht es keinen Balken.
        const int ganz = std::max(0, widget()->heightForWidth(width())); // ohne Breite oder Umbruch: -1
        const int hoechstens = widget()->fontMetrics().lineSpacing() * 13 / 2; // die halbe Zeile zeigt, dass es weitergeht
        setFocusPolicy(ganz > hoechstens ? Qt::TabFocus : Qt::NoFocus); // mit den Pfeiltasten rollen
        setFixedHeight(std::min(ganz, hoechstens));
    }
};
} // namespace

QScrollArea *rollbarerHinweis(QLabel *text) { return new Hinweisrolle(text); }

QScrollArea *rollbar(QWidget *inhalt, bool ganzOeffnen)
{
    auto *r = new Rollbereich;
    r->setFrameShape(QFrame::NoFrame);
    r->setWidgetResizable(true);
    r->setWidget(inhalt);
    inhalt->setAutoFillBackground(false); // setWidget() schaltet das ein
    r->viewport()->setAutoFillBackground(false);
    if (ganzOeffnen)
        r->setProperty(kGanzOeffnen, true);
    return r;
}

QString mitMenuenamen(QString text)
{
#ifdef Q_OS_MACOS
    text.replace(QStringLiteral("Datei →"), QStringLiteral("Ablage →"));
#endif
    return text;
}

Farbschema *Farbschema::instanz()
{
    static Farbschema *s = nullptr;
    if (!s && qApp) {
        s = new Farbschema(qApp);
    }
    return s;
}

void Farbschema::einrichten()
{
    // Nur zum Prüfen und für Bildschirmfotos: Farbschema für diese App erzwingen,
    // ohne die Systemeinstellung zu ändern.
    const QString vorgabe = qEnvironmentVariable("TANZTURNIER_FARBSCHEMA").trimmed().toLower();
    if (vorgabe == QLatin1String("dunkel"))
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    else if (vorgabe == QLatin1String("hell"))
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
    instanz();
}

Farbschema::Farbschema(QObject *eltern) : QObject(eltern)
{
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Farbschema::planen);
    qApp->installEventFilter(this);
}

bool Farbschema::eventFilter(QObject *o, QEvent *e)
{
    if (o == qApp && e->type() == QEvent::ApplicationPaletteChange)
        planen();
    return QObject::eventFilter(o, e);
}

// Gesammelt und verzögert: setStyleSheet löst selbst Stil- und Palettenereignisse aus.
void Farbschema::planen()
{
    if (m_geplant)
        return;
    m_geplant = true;
    QTimer::singleShot(0, this, &Farbschema::anwenden);
}

void Farbschema::anwenden()
{
    m_geplant = false;
    const QList<QWidget *> alle = QApplication::allWidgets();
    for (QWidget *w : alle)
        if (w->property(kRolle).isValid())
            wendeAn(w);
    emit geaendert();
}

} // namespace tz
