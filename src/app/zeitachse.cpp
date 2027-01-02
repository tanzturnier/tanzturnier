#include "zeitachse.h"
#include "gestaltung.h"
#include "systemfarben.h"

#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QHelpEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

constexpr double kKopf = 30;       // Kopfzeile mit den Flächen
constexpr double kAchse = 50;      // Uhrzeiten links
constexpr double kMindesthoehe = 17; // eine Textzeile; kurze Blöcke schieben die folgenden so wenig wie nötig
constexpr double kSpalteMindestens = 140;
constexpr double kLuft = 10;       // damit die erste Uhrzeit unter der Kopfzeile lesbar bleibt
constexpr double kRand = 5;        // greifbarer unterer Rand
constexpr int kRaster = 5 * 60;    // freie Dauern in 5 Minuten

QScrollArea *rollbereich(const QWidget *w)
{
    for (QWidget *p = w->parentWidget(); p; p = p->parentWidget())
        if (auto *s = qobject_cast<QScrollArea *>(p))
            return s;
    return nullptr;
}

QString uhrtext(int s) { return QStringLiteral("%1:%2").arg(s / 3600 % 24, 2, 10, QLatin1Char('0')).arg(s / 60 % 60, 2, 10, QLatin1Char('0')); }

bool warnt(const Achsenblock &b) { return b.warnung != Achsenblock::Warnung::Keine; }
QColor warnfarbe(const Achsenblock &b) { return farbe(b.warnung == Achsenblock::Warnung::Hart ? Farbrolle::Fehler : Farbrolle::Wartet); }

// Zeichen zusätzlich zur Farbe.
QString blockzeichen(const Achsenblock &b)
{
    if (b.lauf == Achsenblock::Lauf::Laeuft)
        return QStringLiteral("▶");
    if (b.lauf == Achsenblock::Lauf::Beendet)
        return QStringLiteral("✓");
    return warnt(b) ? QStringLiteral("⚠") : QStringLiteral("●");
}

QColor zeichenfarbe(const Achsenblock &b, const QPalette &pal)
{
    if (b.lauf == Achsenblock::Lauf::Laeuft)
        return pal.color(QPalette::Text);
    return warnt(b) && b.lauf == Achsenblock::Lauf::Offen ? warnfarbe(b) : farbe(Farbrolle::Gedaempft);
}

} // namespace

QColor zeitplanfarbe(int index, bool kraeftig)
{
    static constexpr int toene[] = {210, 30, 145, 325, 265, 50, 185, 0, 90, 295};
    const int ton = toene[index % static_cast<int>(std::size(toene))];
    const bool dunkel = dunkelModus();
    if (kraeftig)
        return QColor::fromHsl(ton, 150, dunkel ? 150 : 105);
    return QColor::fromHsl(ton, dunkel ? 70 : 150, dunkel ? 62 : 226);
}

Zeitachse::Zeitachse(QWidget *eltern) : QWidget(eltern)
{
    setObjectName(QStringLiteral("zeitachse"));
    setAccessibleName(tr("Zeitachse"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAcceptDrops(true);
    connect(Farbschema::instanz(), &Farbschema::geaendert, this, qOverload<>(&QWidget::update));
}

void Zeitachse::setzeDaten(const QList<Achsenspalte> &spalten, const QList<Achsenblock> &bloecke)
{
    m_spalten = spalten;
    m_bloecke = bloecke;
    m_ziehBlock = -1;
    m_groesse = false;
    m_ziel.reset();
    m_auswahl.removeIf([&](int id) {
        return std::none_of(m_bloecke.begin(), m_bloecke.end(), [id](const Achsenblock &b) { return b.id == id; });
    });
    if (!m_bloecke.isEmpty()) {
        int von = 48 * 3600, bis = 0;
        for (const Achsenblock &b : std::as_const(m_bloecke)) {
            von = std::min({von, b.start, b.schatten.value_or(b.start)});
            bis = std::max(bis, b.start + b.dauer);
        }
        m_von = von / 3600 * 3600;
        m_bis = std::max(m_von + 2 * 3600, (bis + 1800 + 3599) / 3600 * 3600);
    } else {
        m_von = 9 * 3600;
        m_bis = 18 * 3600;
    }
    ordne();
    update();
}

void Zeitachse::setzeAuswahl(const QList<int> &ids)
{
    if (ids == m_auswahl)
        return;
    m_auswahl = ids;
    if (!ids.isEmpty())
        if (const QRectF r = blockRechteck(ids.first()); !r.isEmpty())
            if (QScrollArea *s = rollbereich(this))
                s->ensureVisible(static_cast<int>(r.center().x()), static_cast<int>(r.top()), 20, 60);
    update();
}

void Zeitachse::zoome(double faktor)
{
    // Die Mitte des sichtbaren Ausschnitts bleibt stehen.
    QScrollArea *s = rollbereich(this);
    const double hoehe = s ? s->viewport()->height() : height();
    const double mitte = s ? s->verticalScrollBar()->value() + hoehe / 2 : 0;
    const double minute = (mitte - kKopf) / m_masstab;
    m_masstab = std::clamp(m_masstab * faktor, 1.0, 12.0);
    ordne();
    if (s)
        s->verticalScrollBar()->setValue(static_cast<int>(minute * m_masstab + kKopf - hoehe / 2));
    update();
}

double Zeitachse::yVon(double sekunden) const { return kKopf + kLuft + (sekunden - m_von) / 60.0 * m_masstab; }

void Zeitachse::setzeJetzt(std::optional<int> sekunden)
{
    if (m_jetzt == sekunden)
        return;
    m_jetzt = sekunden;
    update();
}

void Zeitachse::rolleZuJetzt()
{
    if (QScrollArea *s = rollbereich(this); s && m_jetzt) // ein Drittel vom oberen Rand
        s->verticalScrollBar()->setValue(static_cast<int>(yVon(*m_jetzt)) - s->viewport()->height() / 3);
}

double Zeitachse::spaltenbreite() const
{
    return m_spalten.isEmpty() ? 0 : std::max(kSpalteMindestens, (width() - kAchse) / m_spalten.size());
}

void Zeitachse::ordne()
{
    m_rechtecke.clear();
    QList<double> unten(m_spalten.size(), kKopf);
    m_hoehe = yVon(m_bis);
    for (const Achsenblock &b : std::as_const(m_bloecke)) {
        const double oben = std::max(yVon(b.start), unten[b.spalte]);
        const double ende = std::max(oben + kMindesthoehe, yVon(b.start + b.dauer));
        m_rechtecke.append(QRectF(kAchse + b.spalte * spaltenbreite() + 3, oben, spaltenbreite() - 6, ende - oben));
        unten[b.spalte] = ende;
        m_hoehe = std::max(m_hoehe, ende + 30);
    }
    const QSize s(static_cast<int>(kAchse + m_spalten.size() * kSpalteMindestens), static_cast<int>(m_hoehe));
    if (minimumSize() != s) {
        setMinimumSize(s);
        updateGeometry();
    }
}

QSize Zeitachse::sizeHint() const { return minimumSize(); }

QRectF Zeitachse::blockRechteck(int id) const
{
    for (qsizetype i = 0; i < m_bloecke.size(); ++i)
        if (m_bloecke[i].id == id)
            return m_rechtecke[i];
    return {};
}

int Zeitachse::blockBei(const QPointF &p) const
{
    for (qsizetype i = 0; i < m_rechtecke.size(); ++i)
        if (m_rechtecke[i].contains(p))
            return static_cast<int>(i);
    return -1;
}

bool Zeitachse::amUnterenRand(int i, const QPointF &p) const
{
    return i >= 0 && !m_bloecke[i].fest && !m_bloecke[i].entfallen && m_rechtecke[i].bottom() - p.y() <= kRand;
}

std::optional<Zeitachse::Ziel> Zeitachse::zielBei(const QPointF &p) const
{
    if (m_spalten.isEmpty() || p.x() < kAchse)
        return std::nullopt;
    Ziel z;
    z.spalte = std::min(static_cast<int>((p.x() - kAchse) / spaltenbreite()), static_cast<int>(m_spalten.size()) - 1);
    z.y = kKopf + 2;
    for (qsizetype i = 0; i < m_bloecke.size(); ++i) {
        if (m_bloecke[i].spalte != z.spalte)
            continue;
        if (m_rechtecke[i].center().y() > p.y()) {
            z.vorId = m_bloecke[i].id;
            z.y = m_rechtecke[i].top();
            return z;
        }
        z.y = m_rechtecke[i].bottom();
    }
    return z;
}

// --- Zeichnen ------------------------------------------------------------------

void Zeitachse::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    ordne();
}

void Zeitachse::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().color(QPalette::Base));
    maleRaster(p);
    maleSchatten(p);
    for (qsizetype i = 0; i < m_bloecke.size(); ++i)
        maleBlock(p, i);
    if (m_jetzt && *m_jetzt >= m_von && yVon(*m_jetzt) < height())
        maleJetzt(p);
    if (m_ziel)
        maleZiel(p);
    maleKopf(p);
}

void Zeitachse::maleRaster(QPainter &p) const
{
    const QColor linie = randfarbe(Farbrolle::Keine);
    // Stundenlinien, bei genug Platz auch Viertelstunden.
    const QFontMetricsF fm(font());
    const int schritt = m_masstab >= 2.0 ? 900 : 1800;
    for (int s = m_von; s <= m_bis || yVon(s) < height(); s += schritt) {
        const double y = std::round(yVon(s)) + 0.5;
        const bool stunde = s % 3600 == 0;
        QColor f = linie;
        f.setAlphaF(stunde ? 1.0f : 0.4f);
        p.setPen(f);
        p.drawLine(QPointF(kAchse, y), QPointF(width(), y));
        if (stunde) {
            p.setPen(farbe(Farbrolle::Gedaempft));
            p.drawText(QRectF(0, y - fm.height() / 2, kAchse - 8, fm.height()), Qt::AlignRight | Qt::AlignVCenter,
                       QStringLiteral("%1:00").arg(s / 3600 % 24, 2, 10, QLatin1Char('0')));
        }
    }
    p.setPen(linie);
    for (int i = 0; i <= m_spalten.size(); ++i) {
        const double x = std::round(kAchse + i * spaltenbreite()) + 0.5;
        p.drawLine(QPointF(x, 0), QPointF(x, height()));
    }
}

// Veröffentlichte Zeiten als Schatten hinter den Blöcken.
void Zeitachse::maleSchatten(QPainter &p) const
{
    const QColor text = palette().color(QPalette::Text);
    for (const Achsenblock &b : std::as_const(m_bloecke)) {
        if (!b.schatten || b.entfallen)
            continue;
        QColor f = text;
        f.setAlpha(26);
        p.setBrush(f);
        f.setAlpha(110);
        p.setPen(QPen(f, 1, Qt::DashLine));
        p.drawRoundedRect(QRectF(kAchse + b.spalte * spaltenbreite() + 1, yVon(*b.schatten), spaltenbreite() - 2,
                                 std::max(kMindesthoehe, b.dauer / 60.0 * m_masstab)), 4, 4);
    }
}

QPen Zeitachse::rahmen(const Achsenblock &b) const
{
    if (m_auswahl.contains(b.id))
        return QPen(akzentfarbe(), 2.5);
    if (b.lauf == Achsenblock::Lauf::Laeuft)
        return QPen(palette().color(QPalette::Text), 2);
    return warnt(b) ? QPen(warnfarbe(b), 1.5) : QPen(randfarbe(Farbrolle::Keine), 1);
}

void Zeitachse::maleBlock(QPainter &p, qsizetype i) const
{
    const Achsenblock &b = m_bloecke[i];
    const bool gezogen = m_groesse && m_ziehBlock == i; // am unteren Rand
    QRectF r = m_rechtecke[i];
    if (gezogen)
        r.setHeight(std::max(kMindesthoehe, m_neueDauer / 60.0 * m_masstab));
    r.adjust(0, 0.5, 0, -0.5);
    const QColor streifen = b.farbe < 0 ? farbe(Farbrolle::Gedaempft) : zeitplanfarbe(b.farbe, true);
    QPainterPath form;
    form.addRoundedRect(r, 4, 4);
    QColor fuellung = b.farbe < 0 ? flaechenfarbe(Farbrolle::Keine) : zeitplanfarbe(b.farbe, false);
    if (b.lauf == Achsenblock::Lauf::Beendet) { // blass; der Haken sagt es zusätzlich
        p.fillPath(form, palette().color(QPalette::Base));
        fuellung.setAlphaF(0.45f);
    }
    p.fillPath(form, fuellung);
    p.save();
    p.setClipPath(form);
    p.fillRect(QRectF(r.left(), r.top(), 4, r.height()), streifen);
    p.restore();
    p.setBrush(Qt::NoBrush);
    p.setPen(rahmen(b));
    p.drawPath(form);
    QRectF t = r.adjusted(9, 1, -5, -1);
    if (warnt(b) || b.fest)
        t.setRight(t.right() - maleZeichen(p, b, t));
    maleText(p, b, t, r.right() - 5, gezogen);
}

// Rechts oben im Block; liefert den Platz, den das Zeichen braucht.
double Zeitachse::maleZeichen(QPainter &p, const Achsenblock &b, const QRectF &t) const
{
    const QFontMetricsF fm(font());
    QFont fett = font();
    fett.setBold(true);
    p.setFont(fett);
    p.setPen(zeichenfarbe(b, palette()));
    const QString z = blockzeichen(b);
    p.drawText(QRectF(t.left(), t.top(), t.width(), std::min(t.height(), fm.height() + 2)),
               Qt::AlignRight | Qt::AlignVCenter, z);
    return fm.horizontalAdvance(z) + 6;
}

// `rechts`: so weit reicht die zweite Zeile, unter dem Zeichen hindurch.
void Zeitachse::maleText(QPainter &p, const Achsenblock &b, const QRectF &t, double rechts, bool gezogen) const
{
    const QFontMetricsF fm(font());
    p.setPen(b.entfallen ? farbe(Farbrolle::Gedaempft) : palette().color(QPalette::Text));
    QFont f = font();
    f.setStrikeOut(b.entfallen);
    const QString uhr = uhrtext(b.start);
    const QString kopf = gezogen ? tr("%1  %2 min").arg(uhr).arg(m_neueDauer / 60) : uhr;
    const bool zweizeilig = t.height() >= 2 * fm.height() && !b.zeile.isEmpty();
    QFont fettBlock = f;
    fettBlock.setBold(true);
    const double zeilenhoehe = std::min(t.height(), fm.height() + 2);
    const QRectF z1(t.left(), t.top(), t.width(), zeilenhoehe);
    // Zwei Zeilen: oben das Turnier, darunter Uhrzeit und Runde. Sonst alles in einer.
    QRectF zeitzeile = z1;
    if (zweizeilig) {
        p.setFont(fettBlock);
        p.drawText(z1, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(fettBlock).elidedText(b.titel, Qt::ElideRight, z1.width()));
        zeitzeile = QRectF(t.left(), t.top() + fm.height(), rechts - t.left(), zeilenhoehe);
    }
    p.setFont(f);
    p.drawText(zeitzeile, Qt::AlignLeft | Qt::AlignVCenter, kopf);
    const double ab = fm.horizontalAdvance(kopf) + 8;
    const QString rest = zweizeilig ? b.zeile : b.zeile.isEmpty() ? b.titel : b.zeile + QStringLiteral(" · ") + b.titel;
    if (!zweizeilig)
        p.setFont(fettBlock);
    p.drawText(zeitzeile.adjusted(ab, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetricsF(p.font()).elidedText(rest, Qt::ElideRight, std::max(0.0, zeitzeile.width() - ab)));
}

// Jetzt-Linie mit Uhrzeit in der Zeitleiste.
void Zeitachse::maleJetzt(QPainter &p) const
{
    const QFontMetricsF fm(font());
    QFont fett = font();
    fett.setBold(true);
    const QColor f = farbe(Farbrolle::Fehler);
    const double y = std::round(yVon(*m_jetzt)) + 0.5;
    p.setPen(QPen(f, 2));
    p.drawLine(QPointF(kAchse, y), QPointF(width(), y));
    p.setFont(fett);
    const QRectF marke(2, y - fm.height() / 2 - 1, kAchse - 4, fm.height() + 2);
    QPainterPath schild;
    schild.addRoundedRect(marke, 3, 3);
    p.fillPath(schild, f);
    p.setPen(palette().color(QPalette::Base));
    p.drawText(marke, Qt::AlignCenter, uhrtext(*m_jetzt));
}

// Einfügemarke
void Zeitachse::maleZiel(QPainter &p) const
{
    const QColor f = m_grund.isEmpty() ? akzentfarbe() : farbe(Farbrolle::Fehler);
    const double x = kAchse + m_ziel->spalte * spaltenbreite();
    p.setPen(QPen(f, 3, m_grund.isEmpty() ? Qt::SolidLine : Qt::DashLine));
    p.drawLine(QPointF(x + 2, m_ziel->y), QPointF(x + spaltenbreite() - 2, m_ziel->y));
    if (!m_grund.isEmpty()) {
        p.setFont(font());
        QRectF k = QFontMetricsF(font()).boundingRect(QRectF(0, 0, spaltenbreite() - 24, 400), Qt::TextWordWrap, m_grund);
        k.moveTopLeft(QPointF(x + 12, m_ziel->y + 8));
        const QRectF kasten = k.adjusted(-6, -4, 6, 4);
        p.fillRect(kasten, palette().color(QPalette::Base));
        p.fillRect(kasten, flaechenfarbe(Farbrolle::Fehler));
        p.setPen(f);
        p.drawRect(kasten);
        p.drawText(k, Qt::TextWordWrap, m_grund);
    }
}

// Kopfzeile, beim Rollen immer oben.
void Zeitachse::maleKopf(QPainter &p) const
{
    const QPalette pal = palette();
    const QColor linie = randfarbe(Farbrolle::Keine);
    QFont fett = font();
    fett.setBold(true);
    QScrollArea *rollen = rollbereich(this);
    const double oben = rollen ? rollen->verticalScrollBar()->value() : 0;
    p.fillRect(QRectF(0, oben, width(), kKopf), pal.color(QPalette::Window));
    p.setPen(linie);
    p.drawLine(QPointF(0, oben + kKopf - 0.5), QPointF(width(), oben + kKopf - 0.5));
    p.setFont(fett);
    for (int i = 0; i < m_spalten.size(); ++i) {
        const Achsenspalte &s = m_spalten[i];
        QRectF feld(kAchse + i * spaltenbreite() + 6, oben, spaltenbreite() - 12, kKopf);
        if (!s.verspaetung.isEmpty()) { // groß, rechts neben dem Namen der Fläche
            const QFont gross = schrift(fett, Schriftstufe::Titel, true);
            const double breite = QFontMetricsF(gross).horizontalAdvance(s.verspaetung);
            p.setFont(gross);
            p.setPen(s.verspaetet ? farbe(Farbrolle::Wartet) : pal.color(QPalette::WindowText));
            p.drawText(feld, Qt::AlignRight | Qt::AlignVCenter, s.verspaetung);
            feld.setRight(feld.right() - breite - 8);
            p.setFont(fett);
        }
        p.setPen(pal.color(QPalette::WindowText));
        p.drawText(feld, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(fett).elidedText(s.titel, Qt::ElideRight, feld.width()));
    }
    if (hasFocus()) {
        p.setPen(QPen(akzentfarbe(), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(0.5, oben + 0.5, width() - 1, (rollen ? rollen->viewport()->height() : height()) - 1));
    }
}

// --- Maus und Tasten --------------------------------------------------------------

void Zeitachse::waehle(int id, bool dazu)
{
    QList<int> neu = dazu ? m_auswahl : QList<int>();
    if (dazu && neu.contains(id))
        neu.removeAll(id);
    else if (id != 0)
        neu.append(id);
    if (neu == m_auswahl)
        return;
    m_auswahl = neu;
    update();
    emit auswahlGeaendert();
}

void Zeitachse::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton && e->button() != Qt::RightButton)
        return;
    const int i = blockBei(e->position());
    m_einzelnBeimLoslassen = false;
    if (i < 0) {
        waehle(0, e->modifiers() & Qt::ControlModifier);
        return;
    }
    const int id = m_bloecke[i].id;
    const bool dazu = e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier);
    if (dazu)
        waehle(id, true);
    else if (!m_auswahl.contains(id))
        waehle(id, false);
    else
        m_einzelnBeimLoslassen = m_auswahl.size() > 1; // erst beim Loslassen, sonst ließe sich die Gruppe nicht ziehen
    if (e->button() != Qt::LeftButton || dazu)
        return;
    m_gedrueckt = e->position();
    m_ziehBlock = i;
    m_neueDauer = m_bloecke[i].dauer;
    m_groesse = amUnterenRand(i, e->position());
}

void Zeitachse::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton) || m_ziehBlock < 0) {
        const int i = blockBei(e->position());
        setCursor(i < 0 ? Qt::ArrowCursor : amUnterenRand(i, e->position()) ? Qt::SizeVerCursor : Qt::OpenHandCursor);
        return;
    }
    const Achsenblock &b = m_bloecke[m_ziehBlock];
    if (m_groesse) {
        if (b.farbe >= 0)
            return; // Runden: Dauer ist berechnet, beim Loslassen öffnet sich die Übersteuerung
        const double minuten = b.dauer / 60.0 + (e->position().y() - m_gedrueckt.y()) / m_masstab;
        m_neueDauer = std::max(kRaster, static_cast<int>(std::lround(minuten * 60 / kRaster)) * kRaster);
        update();
        return;
    }
    if ((e->position() - m_gedrueckt).manhattanLength() < QApplication::startDragDistance() || b.fest)
        return;
    beginneZiehen();
}

void Zeitachse::beginneZiehen()
{
    const Achsenblock b = m_bloecke[m_ziehBlock];
    QStringList ids;
    for (const Achsenblock &x : std::as_const(m_bloecke)) // Reihenfolge des Plans
        if (m_auswahl.contains(x.id))
            ids << QString::number(x.id);
    m_ziehBlock = -1;
    m_einzelnBeimLoslassen = false;
    auto *daten = new QMimeData;
    daten->setData(kZeitplanMime, "p:" + ids.join(QLatin1Char(',')).toUtf8());
    const QString text = ids.size() > 1 ? tr("%1 Blöcke").arg(ids.size())
                                        : b.zeile.isEmpty() ? b.titel : b.titel + QStringLiteral(" – ") + b.zeile;
    const QSize g(std::min(320, fontMetrics().horizontalAdvance(text) + 20), fontMetrics().height() + 10);
    QPixmap bild(g * devicePixelRatioF());
    bild.setDevicePixelRatio(devicePixelRatioF());
    bild.fill(b.farbe < 0 ? palette().color(QPalette::Button) : zeitplanfarbe(b.farbe, false));
    QPainter p(&bild);
    p.setFont(font());
    p.setPen(palette().color(QPalette::Text));
    p.drawText(QRect(QPoint(10, 0), QSize(g.width() - 20, g.height())), Qt::AlignVCenter,
               fontMetrics().elidedText(text, Qt::ElideRight, g.width() - 20));
    p.end();
    auto *zug = new QDrag(this);
    zug->setMimeData(daten);
    zug->setPixmap(bild);
    zug->exec(Qt::MoveAction);
}

void Zeitachse::mouseReleaseEvent(QMouseEvent *e)
{
    const int i = std::exchange(m_ziehBlock, -1);
    if (e->button() != Qt::LeftButton || i < 0)
        return;
    const Achsenblock b = m_bloecke[i];
    if (std::exchange(m_groesse, false)) {
        if (b.farbe >= 0)
            emit bearbeiten(b.id);
        else if (m_neueDauer != b.dauer)
            emit dauerGezogen(b.id, m_neueDauer);
        update();
        return;
    }
    if (std::exchange(m_einzelnBeimLoslassen, false)) {
        m_auswahl.clear();
        waehle(b.id, false);
    }
}

void Zeitachse::mouseDoubleClickEvent(QMouseEvent *e)
{
    m_ziehBlock = -1;
    m_groesse = false;
    if (const int i = blockBei(e->position()); i >= 0 && e->button() == Qt::LeftButton)
        emit bearbeiten(m_bloecke[i].id);
}

void Zeitachse::contextMenuEvent(QContextMenuEvent *e)
{
    m_ziehBlock = -1;
    int id = 0;
    QPoint wo = e->globalPos();
    if (e->reason() == QContextMenuEvent::Mouse) {
        if (const int i = blockBei(e->pos()); i >= 0)
            id = m_bloecke[i].id;
    } else if (!m_auswahl.isEmpty()) {
        id = m_auswahl.first();
        wo = mapToGlobal(blockRechteck(id).center().toPoint());
    }
    if (id != 0)
        emit menueGewuenscht(id, wo);
}

// Nachbar in derselben Spalte, ohne Auswahl der erste Block; -1 = keiner.
int Zeitachse::darueber(int i, int richtung) const
{
    const int neu = i < 0 ? 0 : i + richtung;
    if (neu < 0 || neu >= m_bloecke.size() || (i >= 0 && m_bloecke[neu].spalte != m_bloecke[i].spalte))
        return -1;
    return neu;
}

// Nächster Block auf gleicher Höhe in der Nachbarspalte; -1 = keiner.
int Zeitachse::daneben(int i, int richtung) const
{
    if (i < 0)
        return -1;
    const int spalte = m_bloecke[i].spalte + richtung;
    int neu = -1;
    double abstand = 1e9;
    for (qsizetype k = 0; k < m_bloecke.size(); ++k)
        if (const double a = std::abs(m_rechtecke[k].top() - m_rechtecke[i].top()); m_bloecke[k].spalte == spalte && a < abstand) {
            abstand = a;
            neu = static_cast<int>(k);
        }
    return neu;
}

void Zeitachse::keyPressEvent(QKeyEvent *e)
{
    const int aktuell = m_auswahl.isEmpty() ? 0 : m_auswahl.last();
    int i = -1;
    for (qsizetype k = 0; k < m_bloecke.size(); ++k)
        if (m_bloecke[k].id == aktuell)
            i = static_cast<int>(k);
    int neu = -1;
    switch (e->key()) {
    case Qt::Key_Up: neu = darueber(i, -1); break;
    case Qt::Key_Down: neu = darueber(i, 1); break;
    case Qt::Key_Left: neu = daneben(i, -1); break;
    case Qt::Key_Right: neu = daneben(i, 1); break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_F2:
        if (i >= 0)
            emit bearbeiten(m_bloecke[i].id);
        return;
    default: QWidget::keyPressEvent(e); return;
    }
    if (neu < 0)
        return;
    const int id = m_bloecke[neu].id;
    if (e->modifiers() & Qt::ShiftModifier) {
        if (!m_auswahl.contains(id))
            waehle(id, true);
    } else {
        waehle(id, false);
    }
    if (QScrollArea *s = rollbereich(this))
        s->ensureVisible(static_cast<int>(m_rechtecke[neu].center().x()), static_cast<int>(m_rechtecke[neu].center().y()), 20, 60);
}

void Zeitachse::wheelEvent(QWheelEvent *e)
{
    if (!(e->modifiers() & Qt::ControlModifier)) {
        QWidget::wheelEvent(e);
        return;
    }
    zoome(e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15);
    e->accept();
}

bool Zeitachse::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *h = static_cast<QHelpEvent *>(e);
        const int i = blockBei(h->pos());
        if (i >= 0)
            QToolTip::showText(h->globalPos(), m_bloecke[i].hinweis, this, m_rechtecke[i].toRect());
        else
            QToolTip::hideText();
        return true;
    }
    if (e->type() == QEvent::ParentChange || e->type() == QEvent::Show)
        if (QScrollArea *s = rollbereich(this)) // Kopfzeile steht fest
            connect(s->verticalScrollBar(), &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update), Qt::UniqueConnection);
    return QWidget::event(e);
}

// --- Ablegen ----------------------------------------------------------------------

void Zeitachse::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasFormat(kZeitplanMime))
        e->acceptProposedAction();
}

void Zeitachse::dragMoveEvent(QDragMoveEvent *e)
{
    if (!e->mimeData()->hasFormat(kZeitplanMime))
        return;
    if (QScrollArea *s = rollbereich(this)) // am Rand mitrollen
        s->ensureVisible(e->position().toPoint().x(), e->position().toPoint().y(), 0, 40);
    const auto z = zielBei(e->position());
    if (z != m_ziel) { // nur bei neuer Stelle prüfen, das rechnet den ganzen Plan
        m_grund = z && m_pruefung ? m_pruefung(e->mimeData()->data(kZeitplanMime), m_spalten[z->spalte].flaecheId, z->vorId)
                                  : QString();
        m_ziel = z;
        update();
    }
    e->setAccepted(m_ziel && m_grund.isEmpty());
}

void Zeitachse::dragLeaveEvent(QDragLeaveEvent *)
{
    m_ziel.reset();
    m_grund.clear();
    update();
}

void Zeitachse::dropEvent(QDropEvent *e)
{
    const auto z = zielBei(e->position());
    const QByteArray daten = e->mimeData()->data(kZeitplanMime);
    const bool erlaubt = z && !daten.isEmpty() && (!m_pruefung || m_pruefung(daten, m_spalten[z->spalte].flaecheId, z->vorId).isEmpty());
    m_ziel.reset();
    m_grund.clear();
    update();
    if (!erlaubt)
        return;
    e->acceptProposedAction();
    // Erst nach dem Ende des Ziehens: Die Seite kann nachfragen (Dialog).
    const int flaeche = m_spalten[z->spalte].flaecheId, vor = z->vorId;
    QMetaObject::invokeMethod(this, [this, daten, flaeche, vor] { emit abgelegt(daten, flaeche, vor); }, Qt::QueuedConnection);
}

} // namespace tz
