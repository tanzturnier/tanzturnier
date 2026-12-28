#include "uebersicht.h"

#include "anzeigenamen.h"

#include "gestaltung.h"
#include "sprache.h"
#include "hauptfenster.h"
#include "systemfarben.h"

#include "kern/stammdaten.h"
#include "kern/rundenablauf.h"
#include "kern/startgeld.h"

#include <QApplication>
#include <QFrame>
#include <QGridLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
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
            if (z.klick && i == m_unterMaus) {
                p.setPen(Qt::NoPen);
                p.setBrush(flaechenfarbe(Farbrolle::Keine));
                p.drawRoundedRect(r, 5, 5);
            }
            QRect text = r.adjusted(6, 0, 0, 0);
            text.setWidth(textBreite - 14);
            p.setFont(font());
            p.setPen(palette().color(QPalette::Text));
            if (m_zweizeilig && !z.zusatz.isEmpty()) {
                const int halb = r.top() + hoehe() / 2;
                p.drawText(QRect(text.left(), halb - fm.height(), text.width(), fm.height()), Qt::AlignVCenter,
                           fm.elidedText(z.text, Qt::ElideRight, text.width()));
                p.setFont(klein);
                p.setPen(farbe(Farbrolle::Gedaempft));
                p.drawText(QRect(text.left(), halb, text.width(), fm.height()), Qt::AlignVCenter,
                           QFontMetrics(klein).elidedText(z.zusatz, Qt::ElideRight, text.width()));
                p.setFont(font());
            } else {
                p.drawText(text, Qt::AlignVCenter, fm.elidedText(z.text, Qt::ElideRight, text.width()));
            }
            p.setPen(palette().color(QPalette::Text));
            p.drawText(r.adjusted(0, 0, -6, 0), Qt::AlignVCenter | Qt::AlignRight, z.wert);
            if (z.gesamt <= 0)
                continue;
            const QRectF bahn(textBreite, r.center().y() - 4, width() - textBreite - wertBreite - 20, 9);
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

QLabel *beschriftung(const QString &text, Schriftstufe stufe, bool halbfett, bool gedaempft)
{
    auto *l = new QLabel(text);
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
    k->setStyleSheet(QStringLiteral("QFrame#karte { background: palette(base); border: 1px solid %1; border-radius: 8px; }")
                         .arg(randfarbe(Farbrolle::Keine).name()));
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

QFrame *kachel(const QString &name, const QString &wert, const QString &zusatz, Farbrolle rolle = Farbrolle::Keine,
               std::function<void()> klick = {}, const QString &hinweis = {})
{
    QVBoxLayout *l = nullptr;
    QFrame *k = karte(QString(), &l);
    if (klick)
        new Klickflaeche(k, std::move(klick));
    k->setToolTip(hinweis);
    l->setSpacing(0);
    l->addWidget(beschriftung(name, Schriftstufe::Klein, false, true));
    l->addWidget(beschriftung(wert, Schriftstufe::Zahl, true, false));
    auto *z = beschriftung(zusatz, Schriftstufe::Klein, false, true);
    if (rolle != Farbrolle::Keine)
        setzeTextrolle(z, rolle, true);
    l->addWidget(z);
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
    z.teile = {{double(g.erledigt), gruen()}, {double(g.laufen), blau()}, {double(g.offen), randfarbe(Farbrolle::Keine)}};
    z.hinweis = QObject::tr("%1: %2 erledigt, %3, %4 offen").arg(name).arg(g.erledigt).arg(laufenText(g.laufen)).arg(g.offen)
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

} // namespace

UebersichtSeite::UebersichtSeite(Kontext &k, QWidget *eltern) : Seite(k, eltern)
{
    auto *l = new QVBoxLayout(this);
    m_kopf = ueberschrift(tr("Übersicht"));
    l->addWidget(m_kopf);
    m_unterzeile = new QLabel;
    m_unterzeile->setObjectName(QStringLiteral("hinweis"));
    l->addWidget(m_unterzeile);
    m_rollen = new QScrollArea;
    m_rollen->setWidgetResizable(true);
    m_rollen->setFrameShape(QFrame::NoFrame);
    m_rollen->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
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
        if (tage == 0)
            zeile += QStringLiteral(" · ") + tr("beginnt heute");
        else if (tage > 0)
            zeile += QStringLiteral(" · ") + (tage == 1 ? tr("noch 1 Tag") : tr("noch %1 Tage").arg(tage));
    }
    if (!m_filterText.isEmpty() && !(m_turniertag && filter.flaecheId < 0)) // der Tag steht schon da
        zeile += QStringLiteral(" · ") + tr("nur %1").arg(m_filterText);
    m_unterzeile->setText(zeile);
    const int rollstand = m_rollen->verticalScrollBar()->value();
    QWidget *inhalt = m_turniertag ? baueTurniertag(u) : baueVorbereitung(u);
    inhalt->setObjectName(QStringLiteral("uebersichtInhalt"));
    m_rollen->setWidget(inhalt); // löscht den bisherigen Inhalt
    inhalt->setAutoFillBackground(false); // setWidget schaltet es ein; es gilt der Fenstergrund
    inhalt->layout()->activate();
    m_rollen->verticalScrollBar()->setValue(rollstand);
}

QWidget *UebersichtSeite::baueVorbereitung(const Uebersicht &u)
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, abstand::kKlein, 0, abstand::kKlein);
    l->setSpacing(abstand::kMittel);
    const int anzahl = u.gesamt();
    QList<QFrame *> kacheln{
        kachel(tr("Turniere"), QString::number(anzahl),
               plural(static_cast<int>(u.jeTag.size()), tr("Tag"), tr("Tage")) + QStringLiteral(", ")
                   + plural(static_cast<int>(m_k.v->flaechen.size()), tr("Fläche"), tr("Flächen"))),
        kachel(tr("Starts"), QString::number(u.starts),
               anzahl ? tr("im Schnitt %1 je Turnier").arg(anzeigeLocale().toString(double(u.starts) / anzahl, 'f', 1)) : QString()),
        kachel(tr("Starter"), QString::number(u.starter), tr("aus %1").arg(plural(u.vereine, tr("Verein"), tr("Vereinen")))),
        kachel(tr("Wertungsrichter"), QString::number(u.wertungsrichter), tr("zugeteilt"))};
    if (u.startgeldSoll > 0)
        kacheln << kachel(tr("Startgeld"), anzeigeZahl(betragText(u.startgeldSoll)),
                          tr("davon offen %1").arg(anzeigeZahl(betragText(u.startgeldOffen))));
    l->addWidget(kachelreihe(kacheln));

    auto *raster = new QGridLayout;
    raster->setSpacing(abstand::kMittel);
    raster->setColumnStretch(0, 1);
    raster->setColumnStretch(1, 1);
    l->addLayout(raster);

    QVBoxLayout *k = nullptr;
    QFrame *bereit = karte(tr("Was noch fehlt"), &k);
    // Nennt die ersten betroffenen Turniere; der Klick öffnet das erste davon.
    auto punkt = [this](const QString &name, const Angabe &a, void (UebersichtSeite::*signal)(int)) {
        Balkenzeile z;
        const int fehlt = static_cast<int>(a.fehlt.size());
        z.text = name;
        QStringList namen;
        for (int i : a.fehlt)
            namen << anzeigeTitel(m_k.v->turniere[static_cast<size_t>(i)], i);
        z.zusatz = a.gesamt == 0 ? tr("noch keine Turniere")
                   : fehlt == 0  ? tr("vollständig")
                   : fehlt <= 2  ? tr("fehlt: %1").arg(namen.join(QStringLiteral(", ")))
                                 : tr("fehlt: %1 und %2 weitere").arg(namen.first()).arg(fehlt - 1);
        z.wert = tr("%1 von %2").arg(a.fertig).arg(a.gesamt);
        z.gesamt = std::max(a.gesamt, 1);
        z.teile = {{double(a.fertig), fehlt == 0 ? gruen() : blau()}};
        if (fehlt > 0) {
            z.hinweis = tr("Fehlt bei:\n%1\nKlick öffnet „%2“").arg(namen.join(QLatin1Char('\n')), namen.first());
            z.klick = beiKlick(a.fehlt.front(), signal);
        }
        return z;
    };
    using S = UebersichtSeite;
    k->addWidget(new Balkenliste({punkt(tr("Startzeit"), u.mitUhrzeit, &S::turnierGewuenscht),
                                  punkt(tr("Fläche"), u.mitFlaeche, &S::turnierGewuenscht),
                                  punkt(tr("Wertungsgericht (mindestens drei)"), u.mitWertungsgericht, &S::wertungsrichterGewuenscht),
                                  punkt(tr("Turnierleiter"), u.mitTurnierleiter, &S::turnierGewuenscht),
                                  punkt(tr("Meldungen"), u.mitMeldungen, &S::turnierGewuenscht)}));
    k->addStretch();
    raster->addWidget(bereit, 0, 0);

    QFrame *groesse = karte(tr("Größte Turniere nach Starts"), &k);
    std::vector<std::pair<int, int>> starts; // Starts, Turnier
    for (int i : u.turniere)
        if (const int n = checkinStand(m_k.v->turniere[static_cast<size_t>(i)]).gesamt; n > 0)
            starts.emplace_back(n, i);
    std::stable_sort(starts.begin(), starts.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<Balkenzeile> zeilen;
    for (size_t n = 0; n < std::min<size_t>(starts.size(), 8); ++n) {
        const auto [zahl, i] = starts[n];
        Balkenzeile z;
        z.text = anzeigeTitel(m_k.v->turniere[static_cast<size_t>(i)], i);
        z.wert = QString::number(zahl);
        z.gesamt = starts.front().first;
        z.spurSichtbar = false;
        z.teile = {{double(zahl), blau()}};
        z.hinweis = tr("%1: %2").arg(z.text, plural(zahl, tr("Start"), tr("Starts")));
        z.klick = beiKlick(i, &UebersichtSeite::turnierGewuenscht);
        zeilen.push_back(std::move(z));
    }
    k->addWidget(zeilen.empty() ? static_cast<QWidget *>(beschriftung(tr("Noch keine Meldungen."), Schriftstufe::Text, false, true))
                                : new Balkenliste(std::move(zeilen)));
    k->addStretch();
    raster->addWidget(groesse, 0, 1);

    QFrame *vereine = karte(tr("Vereine mit den meisten Starts"), &k);
    zeilen.clear();
    for (size_t n = 0; n < std::min<size_t>(u.startsJeVerein.size(), 6); ++n) {
        const auto &[name, zahl] = u.startsJeVerein[n];
        Balkenzeile z;
        z.text = QString::fromStdString(name);
        z.wert = QString::number(zahl);
        z.gesamt = u.startsJeVerein.front().second;
        z.spurSichtbar = false;
        z.teile = {{double(zahl), blau()}};
        z.hinweis = tr("%1: %2").arg(z.text, plural(zahl, tr("Start"), tr("Starts")));
        zeilen.push_back(std::move(z));
    }
    k->addWidget(zeilen.empty() ? static_cast<QWidget *>(beschriftung(tr("Noch keine Meldungen."), Schriftstufe::Text, false, true))
                                : new Balkenliste(std::move(zeilen)));
    k->addStretch();
    raster->addWidget(vereine, 1, 0);

    QFrame *plan = karte(tr("Turniere je Tag und Fläche"), &k);
    zeilen.clear();
    int groesste = 1;
    for (const auto *gruppen : {&u.jeTag, &u.jeFlaeche})
        for (const Standgruppe &g : *gruppen)
            groesste = std::max(groesste, g.gesamt());
    auto menge = [&](const QString &name, const Standgruppe &g) {
        Balkenzeile z;
        z.text = name;
        z.wert = QString::number(g.gesamt());
        z.gesamt = groesste;
        z.spurSichtbar = false;
        z.teile = {{double(g.gesamt()), blau()}};
        z.hinweis = tr("%1: %2").arg(name, plural(g.gesamt(), tr("Turnier"), tr("Turniere")));
        zeilen.push_back(std::move(z));
    };
    for (const Standgruppe &g : u.jeTag)
        menge(tagName(g.tag), g);
    for (const Standgruppe &g : u.jeFlaeche)
        menge(flaechenName(g.flaecheId), g);
    k->addWidget(zeilen.empty() ? static_cast<QWidget *>(beschriftung(tr("Noch keine Turniere."), Schriftstufe::Text, false, true))
                                : new Balkenliste(std::move(zeilen)));
    k->addStretch();
    raster->addWidget(plan, 1, 1);
    l->addStretch();
    return w;
}

QWidget *UebersichtSeite::baueTurniertag(const Uebersicht &u)
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, abstand::kKlein, 0, abstand::kKlein);
    l->setSpacing(abstand::kMittel);
    const int anzahl = u.gesamt();

    QString plan = tr("–"), planText = tr("noch kein Beginn erfasst");
    Farbrolle planRolle = Farbrolle::Keine;
    if (u.zeitplanBekannt) {
        const int m = u.verspaetung;
        const QString flaeche = m_k.v->flaechen.size() > 1 ? flaechenName(u.verspaetungFlaeche) : QString();
        plan = m <= -5 ? tr("%1 min früher").arg(-m) : m < 5 ? tr("im Plan") : tr("+%1 min").arg(m);
        if (u.verspaetungAusZeitplan)
            planText = tr("gegen den veröffentlichten Zeitplan");
        else if (m < 5)
            planText = tr("nach dem letzten Beginn");
        else if (u.faelligesTurnier >= 0)
            planText = tr("%1 fällig").arg(anzeigeTitel(m_k.v->turniere[static_cast<size_t>(u.faelligesTurnier)], u.faelligesTurnier));
        else
            planText = tr("beim letzten Beginn");
        if (m >= 5 && !flaeche.isEmpty())
            planText = flaeche + QStringLiteral(": ") + planText;
        if (m >= 15) {
            planText.prepend(QStringLiteral("⚠ "));
            planRolle = Farbrolle::Wartet;
        }
    }
    QStringList stand{laufenText(u.laufen), tr("%1 offen").arg(u.offen)};
    if (!u.ohneTurnierende.empty())
        stand << tr("%1 ohne Turnierende").arg(u.ohneTurnierende.size());
    if (u.ausgefallen)
        stand << tr("%1 ausgefallen").arg(u.ausgefallen);
    const Checkinstand &da = u.eingecheckt;
    QStringList anwesenheit;
    if (da.fehlen)
        anwesenheit << (da.fehlen == 1 ? tr("1 fehlt") : tr("%1 fehlen").arg(da.fehlen));
    anwesenheit << (da.offen() ? tr("%1 noch offen").arg(da.offen()) : tr("alle geklärt"));
    QList<QFrame *> kacheln{
        kachel(tr("Turniere erledigt"), tr("%1 von %2").arg(u.erledigt).arg(anzahl), stand.join(QStringLiteral(", "))),
        kachel(tr("Eingecheckt"), tr("%1 von %2").arg(da.fertig).arg(da.gesamt), anwesenheit.join(QStringLiteral(", ")),
               Farbrolle::Keine, [this] { emit checkinGewuenscht(QString::fromStdString(m_tag)); }, tr("Klick öffnet den Check-in")),
        kachel(tr("Zeitplan"), plan, planText, planRolle),
        kachel(tr("Nachmeldungen"), QString::number(u.nachmeldungen), tr("von %1").arg(plural(u.starts, tr("Start"), tr("Starts"))))};
    if (u.startgeldSoll > 0)
        kacheln << kachel(tr("Startgeld offen"), anzeigeZahl(betragText(u.startgeldOffen)),
                          tr("von %1").arg(anzeigeZahl(betragText(u.startgeldSoll))), Farbrolle::Keine,
                          [this] { emit startgeldGewuenscht(); }, tr("Klick öffnet das Startgeld"));
    l->addWidget(kachelreihe(kacheln));
    if (m_reste > 0) {
        auto *reste = beschriftung(m_reste == 1 ? tr("⚠ Ein Turnier eines früheren Tages ist nicht abgeschlossen.")
                                                : tr("⚠ %1 Turniere früherer Tage sind nicht abgeschlossen.").arg(m_reste), Schriftstufe::Text, true, false);
        setzeTextrolle(reste, Farbrolle::Wartet, true);
        l->addWidget(reste);
    }

    auto *raster = new QGridLayout;
    raster->setSpacing(abstand::kMittel);
    raster->setColumnStretch(0, 1);
    raster->setColumnStretch(1, 1);
    l->addLayout(raster);

    const QString oeffnet = m_verbunden ? tr("Klick zeigt die Turnierdaten") : tr("Klick öffnet das Turnierfenster");
    QVBoxLayout *k = nullptr;
    QFrame *laeuft = karte(tr("Läuft jetzt · erfasste Wertungen"), &k);
    std::vector<Balkenzeile> zeilen;
    // Danach die mit Ergebnis, denen das Turnierende fehlt: Siegerehrung, Unterlagen, Freigabe im Saal.
    std::vector<int> imGang = u.laufende;
    imGang.insert(imGang.end(), u.ohneTurnierende.begin(), u.ohneTurnierende.end());
    for (int i : imGang) {
        const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
        const Wertungsstand a = wertungsStand(t);
        using Art = Wertungsstand::Art;
        Balkenzeile z;
        z.text = anzeigeTitelMitForm(*m_k.v, t, i);
        const int letzte = static_cast<int>(t.runden.size()) - 1;
        QStringList zusatz;
        const bool ohneEnde = std::find(u.ohneTurnierende.begin(), u.ohneTurnierende.end(), i) != u.ohneTurnierende.end();
        // Nächster Schritt, wenn die Wertungen da sind.
        const Ablaufschritt schritt = t.ablauf.schritt;
        if (a.vollstaendig() && a.art != Art::Stichrunde)
            zusatz << (schritt == Ablaufschritt::Turnierende         ? tr("bereit zum Abschließen")
                       : schritt == Ablaufschritt::Endrundenergebnis ? tr("Ergebnis prüfen")
                       : ohneEnde                                    ? tr("Turnierende offen")
                       : schritt == Ablaufschritt::Qualifikation     ? tr("nächste Runde festlegen")
                                                                     : tr("bereit zum Auswerten"));
        else if (ohneEnde)
            zusatz << tr("Turnierende offen");
        if (t.datum != m_tag && !t.datum.empty())
            zusatz << anzeigeLocale().toString(QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate), datumsmuster(QStringLiteral("ddd dd.MM.")));
        if (a.art == Art::Stichrunde)
            zusatz << tr("Stichrunde");
        else if (letzte >= 0)
            zusatz << anzeigeRunde(t, letzte) + tr(" mit %1").arg(t.runden.back().startnummern.size());
        if (t.flaecheId)
            zusatz << flaechenName(t.flaecheId);
        z.zusatz = zusatz.join(QStringLiteral(" · "));
        switch (a.art) {
        case Art::Keine: z.wert = tr("im Check-in"); break;
        case Art::Ajs:
            if (a.gesamt == 0) {
                z.wert = tr("unvollständig");
                break;
            }
            [[fallthrough]];
        case Art::Zettel:
        case Art::Stichrunde: z.wert = tr("%1 von %2 Zetteln").arg(a.fertig).arg(a.gesamt); break;
        case Art::Kreuzsummen: z.wert = tr("%1 von %2 Summen").arg(a.fertig).arg(a.gesamt); break;
        case Art::Unbekannt: z.wert = tr("Wertungen da"); break;
        }
        z.gesamt = a.gesamt;
        z.teile = {{double(a.fertig), a.vollstaendig() ? gruen() : blau()}};
        z.hinweis = oeffnet;
        z.klick = beiKlick(i, &UebersichtSeite::turnierGewuenscht);
        zeilen.push_back(std::move(z));
    }
    k->addWidget(zeilen.empty() ? static_cast<QWidget *>(beschriftung(tr("Gerade läuft kein Turnier."), Schriftstufe::Text, false, true))
                                : new Balkenliste(std::move(zeilen)));
    k->addStretch();
    raster->addWidget(laeuft, 0, 0);

    QFrame *naechste = karte(tr("Als Nächstes · eingecheckt"), &k);
    zeilen.clear();
    for (size_t n = 0; n < std::min<size_t>(u.naechste.size(), 6); ++n) {
        const int i = u.naechste[n];
        const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
        const Checkinstand a = checkinStand(t);
        Balkenzeile z;
        z.text = anzeigeTitelMitForm(*m_k.v, t, i);
        QStringList zusatz;
        const QDateTime geplant(QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate),
                                QTime::fromString(QString::fromStdString(t.uhrzeit), QStringLiteral("HH:mm")));
        if (geplant.isValid() && !t.uhrzeit.empty()) {
            const qint64 minuten = geplant.secsTo(jetzt()) / 60;
            if (geplant.date() != jetzt().date())
                zusatz << anzeigeLocale().toString(geplant, QStringLiteral("ddd HH:mm"));
            else if (minuten >= 5)
                zusatz << tr("%1 ⚠ seit %2 min fällig").arg(QString::fromStdString(t.uhrzeit)).arg(minuten);
            else
                zusatz << QString::fromStdString(t.uhrzeit);
        }
        if (t.flaecheId)
            zusatz << flaechenName(t.flaecheId);
        if (a.fehlen)
            zusatz << (a.fehlen == 1 ? tr("1 fehlt") : tr("%1 fehlen").arg(a.fehlen));
        z.zusatz = zusatz.join(QStringLiteral(" · "));
        z.wert = tr("%1 von %2").arg(a.fertig).arg(a.gesamt);
        z.gesamt = std::max(a.gesamt, 1);
        z.teile = {{double(a.fertig), a.offen() == 0 ? gruen() : blau()}};
        z.hinweis = oeffnet;
        z.klick = beiKlick(i, &UebersichtSeite::turnierGewuenscht);
        zeilen.push_back(std::move(z));
    }
    k->addWidget(zeilen.empty() ? static_cast<QWidget *>(beschriftung(u.laufen        ? tr("Alle Turniere sind begonnen.")
                                                                      : anzahl == 0 ? tr("Keine Turniere.")
                                                                      : !u.ohneTurnierende.empty() ? tr("Alle Turniere haben ein Ergebnis; Turnierende noch offen.")
                                                                                    : tr("Alle Turniere sind erledigt."), Schriftstufe::Text, false, true))
                                : new Balkenliste(std::move(zeilen)));
    if (u.naechste.size() > 6)
        k->addWidget(beschriftung(tr("und %1 weitere").arg(u.naechste.size() - 6), Schriftstufe::Klein, false, true));
    k->addStretch();
    raster->addWidget(naechste, 0, 1);

    auto fortschritt = [&](const QString &titel, const std::vector<Standgruppe> &gruppen, auto name) {
        QFrame *f = karte(titel, &k);
        std::vector<Balkenzeile> z;
        for (const Standgruppe &g : gruppen)
            z.push_back(standZeile(name(g), g));
        k->addWidget(new Balkenliste(std::move(z)));
        k->addWidget(standLegende());
        k->addStretch();
        return f;
    };
    if (anzahl > 0) {
        const bool tage = u.jeTag.size() > 1;
        raster->addWidget(fortschritt(tr("Fortschritt je Fläche"), u.jeFlaeche,
                                      [this](const Standgruppe &g) { return flaechenName(g.flaecheId); }), 1, 0, 1, tage ? 1 : 2);
        if (tage)
            raster->addWidget(fortschritt(tr("Fortschritt je Tag"), u.jeTag,
                                          [](const Standgruppe &g) { return tagName(g.tag); }), 1, 1);
    }
    l->addStretch();
    return w;
}

} // namespace tz
