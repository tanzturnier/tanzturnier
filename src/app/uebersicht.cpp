#include "uebersicht.h"

#include "ablaufseite.h"
#include "anzeigenamen.h"

#include "gestaltung.h"
#include "kopfband.h"
#include "sprache.h"
#include "hauptfenster.h"
#include "systemfarben.h"
#include "umbruchzeile.h"

#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "kern/rundenablauf.h"
#include "kern/startgeld.h"

#include <QApplication>
#include <QFrame>
#include <QGridLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

namespace tz {

namespace {

// Füllfarben der Balken, je Modus geprüft (Farbfehlsichtigkeit, Kontrast).
QColor blau() { return dunkelModus() ? QColor(0x33, 0x8c, 0xed) : QColor(0x17, 0x69, 0xaa); }
QColor gruen() { return dunkelModus() ? QColor(0x2f, 0x9e, 0x5b) : QColor(0x20, 0x7a, 0x45); }
QColor spur(const QColor &c)
{
    QColor s = c;
    s.setAlpha(dunkelModus() ? 70 : 45);
    return s;
}

// So lange vor dem geplanten Beginn fällt ein Turnier mit offenen Paaren unter „Als Nächstes“ auf.
constexpr int kKnappMinuten = 30;

struct Balkenteil {
    double wert = 0;
    QColor farbe;
};

struct Balkenzeile {
    QString text;
    QString zusatz;           // zweite Zeile, gedämpft
    QString wert;             // rechts
    std::vector<Balkenteil> teile;
    double gesamt = 0;        // Länge der Spur; 0 = kein Balken
    bool spurSichtbar = true; // Anteil (Spur) oder Menge (ohne Spur)
    QString hinweis;
    std::function<void()> klick;
    Farbrolle rolle = Farbrolle::Keine; // Wartet: Zeile hervorheben
};

// Zeilen aus Beschriftung, waagerechtem Balken und Wert. Nur Zeichnung; die
// Werte stehen immer als Text daneben, Farbe trägt nie allein die Aussage.
class Balkenliste final : public QWidget {
public:
    explicit Balkenliste(std::vector<Balkenzeile> zeilen) : m_zeilen(std::move(zeilen))
    {
        setMouseTracking(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        QStringList vorlesen;
        for (const Balkenzeile &z : m_zeilen) {
            m_zweizeilig = m_zweizeilig || !z.zusatz.isEmpty();
            vorlesen << z.text + QStringLiteral(": ") + z.wert;
        }
        setAccessibleName(vorlesen.join(QStringLiteral("; ")));
    }
    QSize sizeHint() const override { return {320, hoehe() * static_cast<int>(m_zeilen.size())}; }
    QSize minimumSizeHint() const override { return {240, sizeHint().height()}; }

protected:
    void maleHintergrund(QPainter &p, const QRect &r, const Balkenzeile &z, bool unterMaus) const
    {
        if (z.rolle != Farbrolle::Keine) {
            p.setPen(Qt::NoPen);
            p.setBrush(flaechenfarbe(z.rolle));
            p.drawRoundedRect(r.adjusted(0, 1, 0, -1), 4, 4);
            p.setBrush(farbe(z.rolle));
            p.drawRect(QRect(r.left(), r.top() + 1, 3, r.height() - 2));
        }
        if (z.klick && unterMaus) {
            p.setPen(Qt::NoPen);
            p.setBrush(flaechenfarbe(Farbrolle::Keine));
            p.drawRoundedRect(r, 5, 5);
        }
    }

    void maleText(QPainter &p, const QRect &r, const Balkenzeile &z, int breite, const QFont &klein) const
    {
        const QFontMetrics fm(font());
        QRect text = r.adjusted(6, 0, 0, 0);
        text.setWidth(breite);
        p.setFont(font());
        p.setPen(palette().color(QPalette::Text));
        if (m_zweizeilig && !z.zusatz.isEmpty()) {
            const int halb = r.top() + hoehe() / 2;
            p.drawText(QRect(text.left(), halb - fm.height(), text.width(), fm.height()), Qt::AlignVCenter,
                       fm.elidedText(z.text, Qt::ElideRight, text.width()));
            p.setFont(klein);
            p.setPen(farbe(z.rolle == Farbrolle::Keine ? Farbrolle::Gedaempft : z.rolle));
            p.drawText(QRect(text.left(), halb, text.width(), fm.height()), Qt::AlignVCenter,
                       QFontMetrics(klein).elidedText(z.zusatz, Qt::ElideRight, text.width()));
            p.setFont(font());
        } else {
            p.drawText(text, Qt::AlignVCenter, fm.elidedText(z.text, Qt::ElideRight, text.width()));
        }
    }

    void maleBalken(QPainter &p, const QRectF &bahn, const Balkenzeile &z) const
    {
        if (z.spurSichtbar) {
            p.setPen(Qt::NoPen);
            p.setBrush(spur(z.teile.empty() ? blau() : z.teile.front().farbe));
            p.drawRoundedRect(bahn, 4, 4);
        }
        double x = bahn.left();
        for (const Balkenteil &t : z.teile) {
            if (t.wert <= 0)
                continue;
            const double b = bahn.width() * t.wert / z.gesamt;
            const bool letztes = x + b >= bahn.right() - 1;
            p.setPen(Qt::NoPen);
            p.setBrush(t.farbe);
            p.drawRoundedRect(QRectF(x, bahn.top(), std::max(3.0, b - (letztes ? 0 : 2)), bahn.height()), 4, 4);
            x += b;
        }
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QFontMetrics fm(font());
        QFont klein = font();
        klein.setPointSizeF(schriftgroesse(Schriftstufe::Klein));
        int wertBreite = 0;
        bool balken = false;
        for (const Balkenzeile &z : m_zeilen) {
            wertBreite = std::max(wertBreite, fm.horizontalAdvance(z.wert));
            balken = balken || z.gesamt > 0;
        }
        // Lange Titel (z. B. „Adult Latein (WDSF World Championship)“) bekommen Platz vom Balken,
        // solange diesem eine brauchbare Mindestbreite bleibt; erst danach wird gekürzt.
        int textBedarf = 0;
        for (const Balkenzeile &z : m_zeilen)
            textBedarf = std::max({textBedarf, fm.horizontalAdvance(z.text), QFontMetrics(klein).horizontalAdvance(z.zusatz)});
        const int mindestBalken = std::max(72, static_cast<int>(width() * 0.15));
        const int textGrenze = width() - wertBreite - 20 - mindestBalken;
        const int textBreite = balken ? std::max(std::min(textBedarf + 22, textGrenze), std::min(static_cast<int>(width() * 0.46), textGrenze))
                                      : width() - wertBreite - 12;
        for (int i = 0; i < static_cast<int>(m_zeilen.size()); ++i) {
            const Balkenzeile &z = m_zeilen[static_cast<size_t>(i)];
            const QRect r(0, i * hoehe(), width(), hoehe());
            maleHintergrund(p, r, z, i == m_unterMaus);
            maleText(p, r, z, textBreite - 14, klein);
            p.setPen(palette().color(QPalette::Text));
            p.drawText(r.adjusted(0, 0, -6, 0), Qt::AlignVCenter | Qt::AlignRight, z.wert);
            if (z.gesamt <= 0)
                continue;
            const QRectF bahn(textBreite, r.center().y() - 4, width() - textBreite - wertBreite - 20, 9);
            maleBalken(p, bahn, z);
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const int i = zeileBei(e->position().toPoint());
        if (i == m_unterMaus)
            return;
        m_unterMaus = i;
        setCursor(i >= 0 && m_zeilen[static_cast<size_t>(i)].klick ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    void leaveEvent(QEvent *) override
    {
        m_unterMaus = -1;
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        const int i = zeileBei(e->position().toPoint());
        if (e->button() == Qt::LeftButton && i >= 0 && m_zeilen[static_cast<size_t>(i)].klick) {
            // Der Klick kann die Seite neu bauen und dieses Widget löschen.
            const auto klick = m_zeilen[static_cast<size_t>(i)].klick;
            QTimer::singleShot(0, window(), klick);
        }
    }
    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip) {
            const auto *h = static_cast<QHelpEvent *>(e);
            const int i = zeileBei(h->pos());
            QToolTip::showText(h->globalPos(), i >= 0 ? m_zeilen[static_cast<size_t>(i)].hinweis : QString(), this);
            return true;
        }
        return QWidget::event(e);
    }

private:
    int hoehe() const { return QFontMetrics(font()).height() * (m_zweizeilig ? 2 : 1) + 12; }
    int zeileBei(const QPoint &p) const
    {
        const int i = p.y() / hoehe();
        return p.y() >= 0 && i < static_cast<int>(m_zeilen.size()) ? i : -1;
    }
    std::vector<Balkenzeile> m_zeilen;
    bool m_zweizeilig = false;
    int m_unterMaus = -1;
};

QLabel *beschriftung(const QString &text, Schriftstufe stufe, bool halbfett, bool gedaempft, bool kuerzen = false)
{
    QLabel *l = kuerzen ? new Kurztext(text) : new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setStyleSheet(QStringLiteral("font-size: %1; font-weight: %2; background: transparent; border: none;%3")
                         .arg(schriftmass(stufe))
                         .arg(halbfett ? 600 : 400)
                         .arg(gedaempft ? QStringLiteral(" color: %1;").arg(farbe(Farbrolle::Gedaempft).name()) : QString()));
    return l;
}

QFrame *karte(const QString &titel, QVBoxLayout **inhalt)
{
    auto *k = new QFrame;
    k->setObjectName(QStringLiteral("karte"));
    k->setStyleSheet(QStringLiteral("QFrame#karte { background: palette(base); border: 1px solid %1; border-radius: 8px; }"
                                    "QFrame#karte[klickbar=\"true\"]:hover, QFrame#karte[klickbar=\"true\"]:focus { border-color: %2; }")
                         .arg(randfarbe(Farbrolle::Keine).name(), blau().name()));
    auto *l = new QVBoxLayout(k);
    l->setContentsMargins(abstand::kMittel, abstand::kMittel, abstand::kMittel, abstand::kMittel);
    l->setSpacing(abstand::kKlein);
    if (!titel.isEmpty())
        l->addWidget(beschriftung(titel, Schriftstufe::Text, true, false));
    *inhalt = l;
    return k;
}

// Kachel, die auf Klick oder Leertaste/Eingabe etwas öffnet.
class Klickflaeche final : public QObject {
public:
    Klickflaeche(QWidget *w, std::function<void()> klick) : QObject(w), m_klick(std::move(klick))
    {
        w->setCursor(Qt::PointingHandCursor);
        w->setFocusPolicy(Qt::TabFocus);
        w->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        auto *w = static_cast<QWidget *>(o);
        const int taste = e->type() == QEvent::KeyPress ? static_cast<QKeyEvent *>(e)->key() : 0;
        const bool maus = e->type() == QEvent::MouseButtonRelease
                          && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton
                          && w->rect().contains(static_cast<QMouseEvent *>(e)->position().toPoint());
        if (!maus && taste != Qt::Key_Space && taste != Qt::Key_Return && taste != Qt::Key_Enter)
            return false;
        QTimer::singleShot(0, w->window(), m_klick); // der Klick kann die Kachel löschen
        return true;
    }

private:
    std::function<void()> m_klick;
};

QFrame *kachel(const QString &name, const QString &wert, const QString &zusatz)
{
    QVBoxLayout *l = nullptr;
    QFrame *k = karte(QString(), &l);
    l->setSpacing(0);
    l->addWidget(beschriftung(name, Schriftstufe::Klein, false, true, true));
    l->addWidget(beschriftung(wert, Schriftstufe::Zahl, true, false));
    l->addWidget(beschriftung(zusatz, Schriftstufe::Klein, false, true, true));
    k->setAccessibleName(name + QStringLiteral(": ") + wert + QLatin1Char(' ') + zusatz);
    return k;
}

QWidget *kachelreihe(const QList<QFrame *> &kacheln)
{
    auto *w = new QWidget;
    w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(abstand::kMittel);
    for (QFrame *k : kacheln)
        l->addWidget(k, 1);
    return w;
}

// Große Zahl mit zwei Textzeilen daneben, für das Kopfband.
QWidget *bandzahl(const QString &zahl, const QString &text, const QString &zusatz)
{
    auto *w = new QWidget;
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(abstand::kKlein);
    l->addWidget(beschriftung(zahl, Schriftstufe::Zahl, true, false));
    auto *zeilen = new QVBoxLayout;
    zeilen->setSpacing(0);
    zeilen->addStretch();
    if (!text.isEmpty())
        zeilen->addWidget(beschriftung(text, Schriftstufe::Text, true, false, true));
    if (!zusatz.isEmpty())
        zeilen->addWidget(beschriftung(zusatz, Schriftstufe::Text, false, false, true));
    zeilen->addStretch();
    l->addLayout(zeilen);
    return w;
}

// Eine Angabe der ruhigen Zeile unter dem Band; mit Klick endet sie auf „›“.
QLabel *randangabe(const QString &name, const QString &wert, const QString &zusatz, std::function<void()> klick = {},
                   const QString &hinweis = {})
{
    auto *l = new QLabel(QStringLiteral("<span style='color:%1'>%2</span> <b>%3</b> <span style='color:%1'>%4%5</span>")
                             .arg(farbe(Farbrolle::Gedaempft).name(), name.toHtmlEscaped(), wert.toHtmlEscaped(),
                                  zusatz.toHtmlEscaped(), klick ? QStringLiteral(" ›") : QString()));
    l->setTextFormat(Qt::RichText);
    l->setToolTip(hinweis);
    l->setAccessibleName(name + QStringLiteral(": ") + wert + QLatin1Char(' ') + zusatz);
    if (klick) {
        l->setStyleSheet(QStringLiteral("QLabel { border-bottom: 1px solid transparent; }"
                                        "QLabel:hover, QLabel:focus { border-bottom: 1px solid %1; }").arg(blau().name()));
        new Klickflaeche(l, std::move(klick));
    }
    return l;
}

// Karte eines laufenden Turniers: links was und wo, rechts groß der Stand, darunter der Balken.
struct Laufkarte {
    QString titel;
    QString ort;     // Runde und Fläche
    QString schritt; // was jetzt zu tun ist; leer, solange Wertungen fehlen
    QString zahl;
    QString einheit;
    Anteil stand;    // gesamt 0 = kein Balken
};

QFrame *laufkarte(const Laufkarte &d, std::function<void()> klick, const QString &hinweis)
{
    QVBoxLayout *l = nullptr;
    QFrame *k = karte(QString(), &l);
    k->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    k->setProperty("klickbar", true);
    k->setToolTip(hinweis);
    QStringList vorlesen{d.titel, d.ort, d.schritt, d.zahl + QLatin1Char(' ') + d.einheit};
    vorlesen.removeAll(QString());
    k->setAccessibleName(vorlesen.join(QStringLiteral(", ")));
    auto *oben = new QHBoxLayout;
    oben->setSpacing(abstand::kGruppe);
    l->addLayout(oben);
    auto *links = new QVBoxLayout;
    links->setSpacing(abstand::kEng);
    links->addWidget(beschriftung(d.titel, Schriftstufe::Titel, true, false, true));
    auto *zeile = new QHBoxLayout;
    zeile->setSpacing(abstand::kKlein);
    if (!d.schritt.isEmpty()) {
        auto *s = beschriftung(d.schritt, Schriftstufe::Text, true, false);
        setzeTextrolle(s, Farbrolle::Aktiv, true);
        zeile->addWidget(s);
    }
    zeile->addWidget(beschriftung(d.ort, Schriftstufe::Text, false, true, true), 1);
    links->addLayout(zeile);
    links->addStretch();
    oben->addLayout(links, 1);
    auto *rechts = new QVBoxLayout;
    rechts->setSpacing(0);
    rechts->addWidget(beschriftung(d.zahl, d.stand.gesamt > 0 ? Schriftstufe::Zahl : Schriftstufe::Titel, true, false), 0, Qt::AlignRight);
    if (!d.einheit.isEmpty())
        rechts->addWidget(beschriftung(d.einheit, Schriftstufe::Klein, false, true), 0, Qt::AlignRight);
    rechts->addStretch();
    oben->addLayout(rechts);
    if (d.stand.gesamt > 0) {
        const QColor c = d.stand.fertig >= d.stand.gesamt ? gruen() : blau();
        auto *balken = new QFrame;
        balken->setFixedHeight(6);
        const double anteil = std::clamp(double(d.stand.fertig) / d.stand.gesamt, 0.0, 1.0);
        const QColor s = spur(c);
        const QString hell = QStringLiteral("rgba(%1, %2, %3, %4)").arg(s.red()).arg(s.green()).arg(s.blue()).arg(s.alpha());
        balken->setStyleSheet(anteil >= 1   ? QStringLiteral("border-radius: 3px; background: %1;").arg(c.name())
                              : anteil <= 0 ? QStringLiteral("border-radius: 3px; background: %1;").arg(hell)
                                            : QStringLiteral("border-radius: 3px; background: qlineargradient(x1:0, y1:0, x2:1, y2:0, "
                                                             "stop:0 %1, stop:%2 %1, stop:%3 %4, stop:1 %4);")
                                                  .arg(c.name()).arg(anteil, 0, 'f', 4).arg(std::min(anteil + 0.0005, 1.0), 0, 'f', 4).arg(hell));
        l->addWidget(balken);
    }
    new Klickflaeche(k, std::move(klick));
    return k;
}

// Legende der Standfarben: Farbfeld und Name, Text in Textfarbe.
QLabel *standLegende()
{
    auto *l = new QLabel(QObject::tr("<span style='color:%1'>■</span> erledigt &nbsp;&nbsp; "
                                     "<span style='color:%2'>■</span> läuft &nbsp;&nbsp; "
                                     "<span style='color:%3'>■</span> offen")
                             .arg(gruen().name(), blau().name(), randfarbe(Farbrolle::Keine).name()));
    l->setTextFormat(Qt::RichText);
    return l;
}

QString laufenText(int n)
{
    return n == 1 ? QObject::tr("1 läuft") : QObject::tr("%1 laufen").arg(n);
}

Balkenzeile standZeile(const QString &name, const Standgruppe &g)
{
    Balkenzeile z;
    z.text = name;
    z.wert = QObject::tr("%1 von %2").arg(g.erledigt).arg(g.gesamt());
    z.gesamt = g.gesamt();
    z.spurSichtbar = false;
    z.teile = {{double(g.erledigt), gruen()}, {double(g.ohneTurnierende + g.laufen), blau()}, {double(g.offen), randfarbe(Farbrolle::Keine)}};
    z.hinweis = QObject::tr("%1: %2 erledigt, %3, %4 offen").arg(name).arg(g.erledigt).arg(laufenText(g.laufen)).arg(g.offen)
                + (g.ohneTurnierende ? QObject::tr(", %1 Turnierende offen").arg(g.ohneTurnierende) : QString())
                + (g.ausgefallen ? QObject::tr(", %1 ausgefallen").arg(g.ausgefallen) : QString());
    return z;
}

QString tagName(const std::string &iso)
{
    const QDate d = QDate::fromString(QString::fromStdString(iso), Qt::ISODate);
    return d.isValid() ? anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM."))) : QObject::tr("Ohne Datum");
}

QString plural(int n, const QString &eins, const QString &viele)
{
    return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? eins : viele);
}

// Eine Menge im Vergleich zur größten; ohne Spur, weil es kein Ziel gibt.
Balkenzeile mengenzeile(const QString &name, int zahl, int groesste, const QString &menge)
{
    Balkenzeile z;
    z.text = name;
    z.wert = QString::number(zahl);
    z.gesamt = groesste;
    z.spurSichtbar = false;
    z.teile = {{double(zahl), blau()}};
    z.hinweis = UebersichtSeite::tr("%1: %2").arg(name, menge);
    return z;
}

QWidget *listeOder(std::vector<Balkenzeile> zeilen, const QString &leer)
{
    if (zeilen.empty())
        return beschriftung(leer, Schriftstufe::Text, false, true);
    return new Balkenliste(std::move(zeilen));
}

QFrame *mengenkarte(const QString &titel, std::vector<Balkenzeile> zeilen, const QString &leer)
{
    QVBoxLayout *k = nullptr;
    QFrame *f = karte(titel, &k);
    k->addWidget(listeOder(std::move(zeilen), leer));
    k->addStretch();
    return f;
}

void fuegeFortschrittAn(QVBoxLayout *l, const QString &titel, std::vector<Balkenzeile> zeilen)
{
    QVBoxLayout *k = nullptr;
    QFrame *f = karte(titel, &k);
    k->addWidget(new Balkenliste(std::move(zeilen)));
    k->addWidget(standLegende());
    f->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    l->addWidget(f);
    l->addSpacing(abstand::kEng);
}

} // namespace

UebersichtSeite::UebersichtSeite(Kontext &k, QWidget *eltern) : Seite(k, eltern)
{
    auto *l = new QVBoxLayout(this);
    l->setSpacing(0);
    m_band = new Kopfband(this);
    auto *bandLayout = new QVBoxLayout(m_band);
    bandLayout->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
    l->addWidget(m_band);
    m_rollen = new QScrollArea;
    m_rollen->setWidgetResizable(true);
    m_rollen->setFrameShape(QFrame::NoFrame);
    m_rollen->viewport()->setAutoFillBackground(false);
    l->addWidget(m_rollen, 1);
    m_takt = new QTimer(this);
    m_takt->setSingleShot(true);
    connect(m_takt, &QTimer::timeout, this, [this] {
        if (QApplication::mouseButtons() != Qt::NoButton)
            m_takt->start(300); // nicht zwischen Drücken und Loslassen neu bauen
        else if (isVisible())
            baue();
    });
    // Uhrzeitabhängiges (überfällig) auch ohne Eingabe nachführen.
    auto *minute = new QTimer(this);
    connect(minute, &QTimer::timeout, this, [this] {
        merkeVerbindung();
        nachziehen();
        emit minuteVergangen();
    });
    minute->start(60'000);
    connect(Farbschema::instanz(), &Farbschema::geaendert, this, &UebersichtSeite::nachziehen);
}

void UebersichtSeite::zeige(int)
{
    baue();
}

void UebersichtSeite::nachziehen()
{
    if (isVisible() && !m_takt->isActive())
        m_takt->start(300);
}

void UebersichtSeite::setzeFilter(const Uebersichtsfilter &f, const QString &text)
{
    if (f.tag == m_filter.tag && f.flaecheId == m_filter.flaecheId && text == m_filterText)
        return;
    m_filter = f;
    m_filterText = text;
    nachziehen();
}

QString UebersichtSeite::flaechenName(int id) const
{
    for (const Flaeche &f : m_k.v->flaechen)
        if (f.id == id) {
            const QString k = QString::fromStdString(f.kuerzel).trimmed();
            return tr("Fläche %1").arg(k.isEmpty() ? QString::number(f.id) : k);
        }
    return tr("Ohne Fläche");
}

void UebersichtSeite::setzeVerbunden(std::function<bool()> verbunden)
{
    m_verbunden = std::move(verbunden);
    m_letzteVerbindung = {};
    merkeVerbindung();
    nachziehen();
}

void UebersichtSeite::merkeVerbindung()
{
    if (m_verbunden && m_verbunden())
        m_letzteVerbindung = QDateTime::currentDateTime();
}

std::function<void()> UebersichtSeite::beiKlick(int turnier, void (UebersichtSeite::*signal)(int))
{
    const int id = m_k.v->turniere[static_cast<size_t>(turnier)].id;
    return [this, id, signal] {
        const auto &ts = m_k.v->turniere;
        if (const auto it = std::ranges::find(ts, id, &Turnier::id); it != ts.end())
            emit (this->*signal)(static_cast<int>(it - ts.begin()));
    };
}

// Die Teile des Inhalts. Lebt nur, solange die Seite gebaut wird: Klicks dürfen nichts davon festhalten.
struct UebersichtSeite::Teile {
    Q_DECLARE_TR_FUNCTIONS(tz::UebersichtSeite)
public:
    Teile(UebersichtSeite &s, const Uebersicht &u);
    QWidget *vorbereitung() const;
    QWidget *turniertag() const;

private:
    // Vorbereitung
    QWidget *umfang() const;
    Balkenzeile angabe(const QString &name, const Angabe &a, void (UebersichtSeite::*signal)(int)) const;
    QFrame *wasFehlt() const;
    QFrame *groessteTurniere() const;
    QFrame *groessteVereine() const;
    QFrame *jeTagUndFlaeche() const;
    // Turniertag
    QLayout *kennzahlen() const;
    QString naechsterSchritt(const Turnier &t, const Wertungsstand &a, bool ohneEnde) const;
    QString laufort(const Turnier &t, const Wertungsstand &a) const;
    static void setzeZahl(Laufkarte &karteDaten, const Wertungsstand &a);
    Laufkarte laufkarteZu(int i) const;
    QVBoxLayout *laufende() const;
    QString beginn(const Turnier &t, int offen, Farbrolle &rolle) const;
    void fuelleNaechste(Balkenzeile &z, int i) const;
    QFrame *naechsteKarte() const;
    void fuegeFortschritteAn(QVBoxLayout *l) const;

    UebersichtSeite &m_s;
    const Uebersicht &m_u;
    const Veranstaltung &m_v;
    std::vector<int> m_imGang; // laufende und danach die mit Ergebnis, denen das Turnierende fehlt: Siegerehrung, Unterlagen, Freigabe im Saal
    QString m_oeffnet;
};

UebersichtSeite::Teile::Teile(UebersichtSeite &s, const Uebersicht &u)
    : m_s(s), m_u(u), m_v(*s.m_k.v), m_imGang(u.laufende),
      m_oeffnet(s.m_verbunden ? tr("Klick zeigt die Turnierdaten") : tr("Klick öffnet das Turnierfenster"))
{
    m_imGang.insert(m_imGang.end(), u.ohneTurnierende.begin(), u.ohneTurnierende.end());
}

void UebersichtSeite::baue()
{
    merkeVerbindung();
    m_turniertag = istTurniertag(*m_k.v);
    const std::string zeit = jetzt().toString(QStringLiteral("yyyy-MM-ddTHH:mm")).toStdString();
    const std::string aktuell = aktuellerTag(*m_k.v, turnierdatum(jetzt()).toString(Qt::ISODate).toStdString());
    Uebersichtsfilter filter = m_filter;
    if (m_turniertag && filter.tag.empty())
        filter.tag = aktuell;
    Uebersicht u = berechneUebersicht(*m_k.v, filter, zeit);
    m_tag = filter.tag;
    m_reste = 0;
    if (m_turniertag) {
        // Alles gilt für den aktuellen Tag, nur der Vergleich der Tage nicht.
        const Uebersicht alle = berechneUebersicht(*m_k.v, {{}, m_filter.flaecheId});
        u.jeTag = alle.jeTag;
        for (const Standgruppe &g : alle.jeTag)
            if (!g.tag.empty() && g.tag < aktuell)
                m_reste += g.offen + g.laufen + g.ohneTurnierende;
    }
    zeigeBand(u, kopfzeile(filter, aktuell));
    const int rollstand = m_rollen->verticalScrollBar()->value();
    QWidget *inhalt = m_turniertag ? Teile(*this, u).turniertag() : Teile(*this, u).vorbereitung();
    inhalt->setObjectName(QStringLiteral("uebersichtInhalt"));
    m_rollen->setWidget(inhalt); // löscht den bisherigen Inhalt
    inhalt->setAutoFillBackground(false); // setWidget schaltet es ein; es gilt der Fenstergrund
    inhalt->layout()->activate();
    m_rollen->verticalScrollBar()->setValue(rollstand);
}

// Was die Seite zeigt und von wann: „Turniertag … · Stand 10:15 Uhr · nur …“.
QString UebersichtSeite::kopfzeile(const Uebersichtsfilter &filter, const std::string &aktuell) const
{
    const bool getrennt = m_verbunden && !m_verbunden();
    QString zeile = !m_turniertag          ? tr("Vorbereitung")
                    : filter.tag > aktuell ? tr("Vorschau %1").arg(tagName(filter.tag))
                    : filter.tag < aktuell ? tr("Rückblick %1").arg(tagName(filter.tag))
                                           : tr("Turniertag %1").arg(tagName(filter.tag));
    if (getrennt) {
        zeile += QStringLiteral(" · ")
                 + (m_letzteVerbindung.isValid()
                        ? tr("⚠ keine Verbindung, Stand von %1 Uhr").arg(m_letzteVerbindung.toString(QStringLiteral("HH:mm")))
                        : tr("⚠ keine Verbindung zum Hauptrechner"));
    }
    if (m_turniertag) {
        if (!getrennt)
            zeile += QStringLiteral(" · ") + tr("Stand %1 Uhr").arg(jetzt().toString(QStringLiteral("HH:mm")));
    } else {
        const QDate von = QDate::fromString(QString::fromStdString(m_k.v->datumVon), Qt::ISODate);
        const qint64 tage = von.isValid() ? jetzt().date().daysTo(von) : -1;
        if (tage == 0) // die Tage davor stehen groß im Band
            zeile += QStringLiteral(" · ") + tr("beginnt heute");
    }
    if (!m_filterText.isEmpty() && !(m_turniertag && filter.flaecheId < 0)) // der Tag steht schon da
        zeile += QStringLiteral(" · ") + tr("nur %1").arg(m_filterText);
    return zeile;
}

QWidget *UebersichtSeite::fortschrittszahl(const Uebersicht &u) const
{
    QStringList stand{laufenText(u.laufen), tr("%1 offen").arg(u.offen)};
    if (!u.ohneTurnierende.empty())
        stand << tr("%1 Turnierende offen").arg(u.ohneTurnierende.size());
    if (u.ausgefallen)
        stand << tr("%1 ausgefallen").arg(u.ausgefallen);
    return bandzahl(tr("%1 von %2").arg(u.erledigt).arg(u.gesamt()), tr("Turniere erledigt"), stand.join(QStringLiteral(", ")));
}

QWidget *UebersichtSeite::verspaetungszahl(const Uebersicht &u) const
{
    const int m = u.verspaetung;
    QString text;
    if (u.verspaetungAusZeitplan)
        text = tr("gegen den veröffentlichten Zeitplan");
    else if (m < 5)
        text = tr("nach dem letzten Beginn");
    else if (u.faelligesTurnier >= 0)
        text = tr("%1 fällig").arg(anzeigeTitel(m_k.v->turniere[static_cast<size_t>(u.faelligesTurnier)], u.faelligesTurnier));
    else
        text = tr("beim letzten Beginn");
    if (m >= 5 && m_k.v->flaechen.size() > 1)
        text = flaechenName(u.verspaetungFlaeche) + QStringLiteral(": ") + text;
    const QString zahl = m <= -5 ? tr("%1 min früher").arg(-m) : m < 5 ? tr("im Plan") : tr("+%1 min").arg(m);
    return bandzahl(m >= 15 ? QStringLiteral("⚠ ") + zahl : zahl, m >= 5 ? tr("Verspätung") : tr("Zeitplan"), text);
}

// Oben Veranstaltung und Zeit, darunter groß: am Turniertag Fortschritt und Verspätung, vorher die Tage bis zum Beginn.
void UebersichtSeite::zeigeBand(const Uebersicht &u, const QString &zeit)
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(abstand::kKlein);
    auto *oben = new QHBoxLayout;
    oben->setSpacing(abstand::kGruppe);
    const QString titel = QString::fromStdString(m_k.v->titel).trimmed();
    oben->addWidget(beschriftung(titel.isEmpty() ? tr("Übersicht") : titel, Schriftstufe::Titel, true, false, true));
    oben->addStretch();
    oben->addWidget(beschriftung(zeit, Schriftstufe::Text, false, false, true));
    l->addLayout(oben);

    auto *unten = new QHBoxLayout;
    unten->setSpacing(abstand::kWeit);
    if (m_turniertag) {
        unten->addWidget(fortschrittszahl(u));
        unten->addStretch();
        if (u.zeitplanBekannt)
            unten->addWidget(verspaetungszahl(u));
        l->addLayout(unten);
    } else if (const QDate von = QDate::fromString(QString::fromStdString(m_k.v->datumVon), Qt::ISODate);
               von.isValid() && von > jetzt().date()) {
        const qint64 tage = jetzt().date().daysTo(von);
        unten->addWidget(bandzahl(QString::number(tage), tage == 1 ? tr("Tag bis zum Beginn") : tr("Tage bis zum Beginn"),
                                  tagName(m_k.v->datumVon)));
        unten->addStretch();
        l->addLayout(unten);
    }
    delete m_bandinhalt;
    m_bandinhalt = w;
    m_band->layout()->addWidget(w);
}

QWidget *UebersichtSeite::Teile::umfang() const
{
    const int anzahl = m_u.gesamt();
    QList<QFrame *> kacheln{
        kachel(tr("Turniere"), QString::number(anzahl),
               plural(static_cast<int>(m_u.jeTag.size()), tr("Tag"), tr("Tage")) + QStringLiteral(", ")
                   + plural(static_cast<int>(m_v.flaechen.size()), tr("Fläche"), tr("Flächen"))),
        kachel(tr("Starts"), QString::number(m_u.starts),
               anzahl ? tr("im Schnitt %1 je Turnier").arg(anzeigeLocale().toString(double(m_u.starts) / anzahl, 'f', 1)) : QString()),
        kachel(tr("Starter"), QString::number(m_u.starter), tr("aus %1").arg(plural(m_u.vereine, tr("Verein"), tr("Vereinen")))),
        kachel(tr("Wertungsrichter"), QString::number(m_u.wertungsrichter), tr("zugeteilt"))};
    if (m_u.startgeldSoll > 0)
        kacheln << kachel(tr("Startgeld"), anzeigeZahl(betragText(m_u.startgeldSoll)),
                          tr("davon offen %1").arg(anzeigeZahl(betragText(m_u.startgeldOffen))));
    return kachelreihe(kacheln);
}

// Nennt die ersten betroffenen Turniere; der Klick öffnet das erste davon.
Balkenzeile UebersichtSeite::Teile::angabe(const QString &name, const Angabe &a, void (UebersichtSeite::*signal)(int)) const
{
    Balkenzeile z;
    const int fehlt = static_cast<int>(a.fehlt.size());
    z.text = name;
    QStringList namen;
    for (int i : a.fehlt)
        namen << anzeigeTitel(m_v.turniere[static_cast<size_t>(i)], i);
    z.zusatz = a.gesamt == 0 ? tr("noch keine Turniere")
               : fehlt == 0  ? tr("vollständig")
               : fehlt <= 2  ? tr("fehlt: %1").arg(namen.join(QStringLiteral(", ")))
                             : tr("fehlt: %1 und %2 weitere").arg(namen.first()).arg(fehlt - 1);
    z.wert = tr("%1 von %2").arg(a.fertig).arg(a.gesamt);
    z.gesamt = std::max(a.gesamt, 1);
    z.teile = {{double(a.fertig), fehlt == 0 ? gruen() : blau()}};
    if (fehlt > 0) {
        z.hinweis = tr("Fehlt bei:\n%1\nKlick öffnet „%2“").arg(namen.join(QLatin1Char('\n')), namen.first());
        z.klick = m_s.beiKlick(a.fehlt.front(), signal);
    }
    return z;
}

QFrame *UebersichtSeite::Teile::wasFehlt() const
{
    QVBoxLayout *k = nullptr;
    QFrame *bereit = karte(tr("Was noch fehlt"), &k);
    using S = UebersichtSeite;
    k->addWidget(new Balkenliste({angabe(tr("Startzeit"), m_u.mitUhrzeit, &S::turnierGewuenscht),
                                  angabe(tr("Fläche"), m_u.mitFlaeche, &S::turnierGewuenscht),
                                  angabe(tr("Wertungsgericht (mindestens drei)"), m_u.mitWertungsgericht, &S::wertungsrichterGewuenscht),
                                  angabe(tr("Turnierleiter"), m_u.mitTurnierleiter, &S::turnierGewuenscht),
                                  angabe(tr("Meldungen"), m_u.mitMeldungen, &S::turnierGewuenscht)}));
    auto *pruefen = new QPushButton(tr("Veranstaltung prüfen …"));
    pruefen->setObjectName(QStringLiteral("veranstaltungPruefen"));
    pruefen->setToolTip(tr("Alle Turniere auf Unstimmigkeiten durchgehen: Starter, Klassen, Wertungsrichter, Zeitplan"));
    pruefen->setEnabled(m_u.gesamt() > 0);
    QObject::connect(pruefen, &QPushButton::clicked, &m_s, &UebersichtSeite::pruefungGewuenscht);
    k->addWidget(pruefen, 0, Qt::AlignLeft);
    k->addStretch();
    return bereit;
}

QFrame *UebersichtSeite::Teile::groessteTurniere() const
{
    std::vector<Balkenzeile> zeilen;
    std::vector<std::pair<int, int>> starts; // Starts, Turnier
    for (int i : m_u.turniere)
        if (const int n = checkinStand(m_v.turniere[static_cast<size_t>(i)]).gesamt; n > 0)
            starts.emplace_back(n, i);
    std::stable_sort(starts.begin(), starts.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (size_t n = 0; n < std::min<size_t>(starts.size(), 8); ++n) {
        const auto [zahl, i] = starts[n];
        Balkenzeile z = mengenzeile(anzeigeTitel(m_v.turniere[static_cast<size_t>(i)], i), zahl, starts.front().first, plural(zahl, tr("Start"), tr("Starts")));
        z.klick = m_s.beiKlick(i, &UebersichtSeite::turnierGewuenscht);
        zeilen.push_back(std::move(z));
    }
    return mengenkarte(tr("Größte Turniere nach Starts"), std::move(zeilen), tr("Noch keine Meldungen."));
}

QFrame *UebersichtSeite::Teile::groessteVereine() const
{
    std::vector<Balkenzeile> zeilen;
    for (size_t n = 0; n < std::min<size_t>(m_u.startsJeVerein.size(), 6); ++n) {
        const auto &[name, zahl] = m_u.startsJeVerein[n];
        zeilen.push_back(mengenzeile(QString::fromStdString(name), zahl, m_u.startsJeVerein.front().second, plural(zahl, tr("Start"), tr("Starts"))));
    }
    return mengenkarte(tr("Vereine mit den meisten Starts"), std::move(zeilen), tr("Noch keine Meldungen."));
}

QFrame *UebersichtSeite::Teile::jeTagUndFlaeche() const
{
    std::vector<Balkenzeile> zeilen;
    int groesste = 1;
    for (const auto *gruppen : {&m_u.jeTag, &m_u.jeFlaeche})
        for (const Standgruppe &g : *gruppen)
            groesste = std::max(groesste, g.gesamt());
    auto menge = [&](const QString &name, const Standgruppe &g) {
        zeilen.push_back(mengenzeile(name, g.gesamt(), groesste, plural(g.gesamt(), tr("Turnier"), tr("Turniere"))));
    };
    for (const Standgruppe &g : m_u.jeTag)
        menge(tagName(g.tag), g);
    for (const Standgruppe &g : m_u.jeFlaeche)
        menge(m_s.flaechenName(g.flaecheId), g);
    return mengenkarte(tr("Turniere je Tag und Fläche"), std::move(zeilen), tr("Noch keine Turniere."));
}

QWidget *UebersichtSeite::Teile::vorbereitung() const
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
    l->setSpacing(abstand::kMittel);
    l->addWidget(umfang());

    auto *raster = new QGridLayout;
    raster->setSpacing(abstand::kMittel);
    raster->setColumnStretch(0, 1);
    raster->setColumnStretch(1, 1);
    l->addLayout(raster);

    raster->addWidget(wasFehlt(), 0, 0);
    raster->addWidget(groessteTurniere(), 0, 1);
    raster->addWidget(groessteVereine(), 1, 0);
    raster->addWidget(jeTagUndFlaeche(), 1, 1);
    l->addStretch();
    return w;
}

// Kennzahlen des Tages in einer Zeile.
QLayout *UebersichtSeite::Teile::kennzahlen() const
{
    UebersichtSeite *s = &m_s; // der Klick kommt, wenn es diese Teile nicht mehr gibt
    const Checkinstand &da = m_u.eingecheckt;
    QStringList anwesenheit;
    if (da.fehlen)
        anwesenheit << (da.fehlen == 1 ? tr("1 fehlt") : tr("%1 fehlen").arg(da.fehlen));
    anwesenheit << (da.offen() ? tr("%1 noch offen").arg(da.offen()) : tr("alle geklärt"));
    auto *rand = new Umbruchzeile;
    rand->setSpacing(abstand::kWeit);
    rand->addWidget(randangabe(tr("Eingecheckt"), tr("%1 von %2").arg(da.fertig).arg(da.gesamt), anwesenheit.join(QStringLiteral(", ")),
                               [s] { emit s->checkinGewuenscht(QString::fromStdString(s->m_tag)); }, tr("Klick öffnet den Check-in")));
    rand->addWidget(randangabe(tr("Nachmeldungen"), QString::number(m_u.nachmeldungen), tr("von %1").arg(plural(m_u.starts, tr("Start"), tr("Starts")))));
    if (m_u.startgeldSoll > 0)
        rand->addWidget(randangabe(tr("Startgeld offen"), anzeigeZahl(betragText(m_u.startgeldOffen)),
                                   tr("von %1").arg(anzeigeZahl(betragText(m_u.startgeldSoll))),
                                   [s] { emit s->startgeldGewuenscht(); }, tr("Klick öffnet das Startgeld")));
    rand->addStretch();
    return rand;
}

// Nächster Schritt, wenn die Wertungen da sind.
QString UebersichtSeite::Teile::naechsterSchritt(const Turnier &t, const Wertungsstand &a, bool ohneEnde) const
{
    if (!a.vollstaendig() || a.art == Wertungsstand::Art::Stichrunde)
        return ohneEnde ? tr("Turnierende offen") : QString();
    const Ablaufschritt schritt = t.ablauf.schritt;
    const std::size_t offen = schritt == Ablaufschritt::Turnierende && a.vollstaendig()
                                  ? offenePunkteImTurnier(m_v, t, AblaufSeite::kontextFuer(m_v, &t, m_s.m_k.regelwerk).abschluss).size() : 0;
    if (offen > 0)
        return offen == 1 ? tr("Abschluss: 1 Punkt offen") : tr("Abschluss: %1 Punkte offen").arg(offen);
    if (schritt == Ablaufschritt::Turnierende)
        return tr("bereit zum Abschließen");
    if (schritt == Ablaufschritt::Endrundenergebnis)
        return tr("Ergebnis prüfen");
    if (ohneEnde)
        return tr("Turnierende offen");
    return schritt == Ablaufschritt::Qualifikation ? tr("nächste Runde festlegen") : tr("bereit zum Auswerten");
}

QString UebersichtSeite::Teile::laufort(const Turnier &t, const Wertungsstand &a) const
{
    const int letzte = static_cast<int>(t.runden.size()) - 1;
    QStringList zusatz;
    if (t.datum != m_s.m_tag && !t.datum.empty())
        zusatz << anzeigeLocale().toString(QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate), datumsmuster(QStringLiteral("ddd dd.MM.")));
    if (a.art == Wertungsstand::Art::Stichrunde)
        zusatz << tr("Stichrunde");
    else if (letzte >= 0)
        zusatz << anzeigeRunde(m_v, t, letzte) + tr(" mit %1").arg(t.runden.back().startnummern.size());
    if (t.flaecheId)
        zusatz << m_s.flaechenName(t.flaecheId);
    return zusatz.join(QStringLiteral(" · "));
}

// Wie viel erfasst ist, neben dem Balken der Karte.
void UebersichtSeite::Teile::setzeZahl(Laufkarte &karteDaten, const Wertungsstand &a)
{
    using Art = Wertungsstand::Art;
    if (a.gesamt > 0)
        karteDaten.zahl = tr("%1 von %2").arg(a.fertig).arg(a.gesamt);
    switch (a.art) {
    case Art::Keine: karteDaten.zahl = tr("im Check-in"); break;
    case Art::Ajs:
        if (a.gesamt == 0) {
            karteDaten.zahl = tr("unvollständig");
            break;
        }
        [[fallthrough]];
    case Art::Zettel:
    case Art::Stichrunde: karteDaten.einheit = tr("Zettel erfasst"); break;
    case Art::Kreuzsummen: karteDaten.einheit = tr("Summen erfasst"); break;
    case Art::Unbekannt: karteDaten.zahl = tr("Wertungen da"); break;
    }
}

Laufkarte UebersichtSeite::Teile::laufkarteZu(int i) const
{
    const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
    const Wertungsstand a = wertungsStand(t);
    const bool ohneEnde = std::ranges::find(m_u.ohneTurnierende, i) != m_u.ohneTurnierende.end();
    Laufkarte karteDaten;
    karteDaten.titel = anzeigeTitelMitForm(m_v, t, i);
    karteDaten.schritt = naechsterSchritt(t, a, ohneEnde);
    karteDaten.ort = laufort(t, a);
    karteDaten.stand = a;
    setzeZahl(karteDaten, a);
    return karteDaten;
}

// Links die laufenden Turniere als Karten: Darauf schaut die Turnierleitung zuerst.
QVBoxLayout *UebersichtSeite::Teile::laufende() const
{
    auto *laufend = new QVBoxLayout;
    laufend->setSpacing(abstand::kKlein);
    laufend->addWidget(beschriftung(tr("Läuft jetzt"), Schriftstufe::Text, true, false));
    for (int i : m_imGang)
        laufend->addWidget(laufkarte(laufkarteZu(i), m_s.beiKlick(i, &UebersichtSeite::turnierGewuenscht), m_oeffnet));
    if (m_imGang.empty()) {
        QVBoxLayout *k = nullptr;
        QFrame *leer = karte(QString(), &k);
        leer->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        k->addWidget(beschriftung(tr("Gerade läuft kein Turnier."), Schriftstufe::Text, false, true));
        laufend->addWidget(leer);
    }
    return laufend;
}

// Uhrzeit des Turniers. Kurz vor dem Beginn (oder danach) noch Paare offen: nur diese Zeilen fallen auf (`rolle`).
QString UebersichtSeite::Teile::beginn(const Turnier &t, int offen, Farbrolle &rolle) const
{
    const QDateTime geplant(QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate),
                            QTime::fromString(QString::fromStdString(t.uhrzeit), QStringLiteral("HH:mm")));
    if (!geplant.isValid() || t.uhrzeit.empty())
        return {};
    if (geplant.date() != m_s.jetzt().date())
        return anzeigeLocale().toString(geplant, QStringLiteral("ddd HH:mm"));
    const qint64 minuten = geplant.secsTo(m_s.jetzt()) / 60;
    if (minuten >= -kKnappMinuten && offen > 0)
        rolle = Farbrolle::Wartet;
    const QString uhrzeit = QString::fromStdString(t.uhrzeit);
    return minuten >= 5 ? tr("%1 ⚠ seit %2 min fällig").arg(uhrzeit).arg(minuten) : uhrzeit;
}

void UebersichtSeite::Teile::fuelleNaechste(Balkenzeile &z, int i) const
{
    const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
    const Checkinstand a = checkinStand(t);
    z.text = anzeigeTitelMitForm(m_v, t, i);
    QStringList zusatz;
    if (const QString uhr = beginn(t, a.offen(), z.rolle); !uhr.isEmpty())
        zusatz << uhr;
    if (t.flaecheId)
        zusatz << m_s.flaechenName(t.flaecheId);
    if (z.rolle != Farbrolle::Keine) // zuletzt, weil am ehesten gekürzt: steckt auch im Wert rechts
        zusatz << tr("%1 offen").arg(a.offen());
    if (a.fehlen)
        zusatz << (a.fehlen == 1 ? tr("1 fehlt") : tr("%1 fehlen").arg(a.fehlen));
    z.zusatz = zusatz.join(QStringLiteral(" · "));
    z.wert = tr("%1 von %2").arg(a.fertig).arg(a.gesamt);
    z.gesamt = std::max(a.gesamt, 1);
    z.teile = {{double(a.fertig), a.offen() == 0 ? gruen() : blau()}};
    z.hinweis = m_oeffnet;
    z.klick = m_s.beiKlick(i, &UebersichtSeite::turnierGewuenscht);
}

QFrame *UebersichtSeite::Teile::naechsteKarte() const
{
    QVBoxLayout *k = nullptr;
    QFrame *naechste = karte(QString(), &k);
    std::vector<Balkenzeile> zeilen;
    for (size_t n = 0; n < std::min<size_t>(m_u.naechste.size(), 6); ++n)
        fuelleNaechste(zeilen.emplace_back(), m_u.naechste[n]);
    k->addWidget(listeOder(std::move(zeilen), m_u.laufen                      ? tr("Alle Turniere sind begonnen.")
                                              : m_u.gesamt() == 0             ? tr("Keine Turniere.")
                                              : !m_u.ohneTurnierende.empty() ? tr("Alle Turniere haben ein Ergebnis; Turnierende noch offen.")
                                                                             : tr("Alle Turniere sind erledigt.")));
    if (m_u.naechste.size() > 6)
        k->addWidget(beschriftung(tr("und %1 weitere").arg(m_u.naechste.size() - 6), Schriftstufe::Klein, false, true));
    k->addStretch();
    naechste->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    return naechste;
}

void UebersichtSeite::Teile::fuegeFortschritteAn(QVBoxLayout *l) const
{
    if (m_u.gesamt() == 0)
        return;
    std::vector<Balkenzeile> zeilen;
    for (const Standgruppe &g : m_u.jeFlaeche)
        zeilen.push_back(standZeile(m_s.flaechenName(g.flaecheId), g));
    fuegeFortschrittAn(l, tr("Fortschritt je Fläche"), std::move(zeilen));
    if (m_u.jeTag.size() < 2)
        return;
    zeilen.clear();
    for (const Standgruppe &g : m_u.jeTag)
        zeilen.push_back(standZeile(tagName(g.tag), g));
    fuegeFortschrittAn(l, tr("Fortschritt je Tag"), std::move(zeilen));
}

QWidget *UebersichtSeite::Teile::turniertag() const
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
    l->setSpacing(abstand::kMittel);
    l->addLayout(kennzahlen());
    if (m_s.m_reste > 0) {
        auto *reste = beschriftung(m_s.m_reste == 1 ? tr("⚠ Ein Turnier eines früheren Tages ist nicht abgeschlossen.")
                                                : tr("⚠ %1 Turniere früherer Tage sind nicht abgeschlossen.").arg(m_s.m_reste), Schriftstufe::Text, true, false);
        setzeTextrolle(reste, Farbrolle::Wartet, true);
        l->addWidget(reste);
    }

    auto *raster = new QGridLayout;
    raster->setSpacing(abstand::kMittel);
    raster->setColumnStretch(0, 4);
    raster->setColumnStretch(1, 3);
    l->addLayout(raster);

    QVBoxLayout *laufend = laufende();
    raster->addLayout(laufend, 0, 0);
    auto *danach = new QVBoxLayout;
    danach->setSpacing(abstand::kKlein);
    // Läuft nichts, rückt „Als Nächstes“ in die breite Spalte; rechts bleibt der Fortschritt.
    QVBoxLayout *spalte = m_imGang.empty() ? laufend : danach;
    if (m_imGang.empty())
        spalte->addSpacing(abstand::kEng);
    spalte->addWidget(beschriftung(tr("Als Nächstes · eingecheckt"), Schriftstufe::Text, true, false));
    spalte->addWidget(naechsteKarte());
    if (spalte == danach)
        danach->addSpacing(abstand::kEng);
    fuegeFortschritteAn(danach);
    laufend->addStretch();
    danach->addStretch();
    raster->addLayout(danach, 0, 1);
    l->addStretch();
    return w;
}

} // namespace tz
