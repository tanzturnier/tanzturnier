// Editor für Videovorlagen (siehe videoeditor.h).
#include "videoeditor.h"

#include "videoausgabe.h"

#include "grafikordnerdialog.h"
#include "systemmeldung.h"
#include "umbruchzeile.h"
#include "videosaetze.h"

#include <QAction>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QLocale>
#include <QRegularExpression>
#include <QUndoCommand>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {
// Reihenfolge der Reiter rechts
constexpr int kReiterElement = 0, kReiterBewegung = 1, kReiterStil = 3;
}

namespace {

constexpr double kRasterB = 1920.0, kRasterH = 1080.0;
constexpr double kHaltMs = 700.0; // so lange steht das Bild beim Abspielen

QIcon farbmuster(const QColor &c)
{
    QPixmap m(18, 18);
    m.fill(Qt::white);
    QPainter p(&m);
    p.fillRect(QRect(0, 0, 9, 9), QColor(190, 190, 190));
    p.fillRect(QRect(9, 9, 9, 9), QColor(190, 190, 190));
    p.fillRect(m.rect(), c);
    p.setPen(QColor(90, 90, 90));
    p.drawRect(m.rect().adjusted(0, 0, -1, -1));
    return QIcon(m);
}

QDoubleSpinBox *zahl(double von, double bis, double schritt, const QString &einheit = QString(), int stellen = 0)
{
    auto *z = new QDoubleSpinBox;
    z->setRange(von, bis);
    z->setSingleStep(schritt);
    z->setDecimals(stellen);
    z->setSuffix(einheit);
    z->setKeyboardTracking(false);
    return z;
}

} // namespace

// Feste Farbe oder eine Farbe des Stils.
class Farbwahl : public QWidget {
public:
    explicit Farbwahl(const QString &titel, QWidget *eltern = nullptr)
        : QWidget(eltern)
        , m_titel(titel)
    {
        auto *l = new QHBoxLayout(this);
        l->setContentsMargins(0, 0, 0, 0);
        m_art = new QComboBox;
        m_art->setAccessibleName(titel);
        m_art->addItem(VideoEditor::tr("Eigene Farbe"), QString());
        m_art->addItem(VideoEditor::tr("Stil: Balken links"), QStringLiteral("balkenVon"));
        m_art->addItem(VideoEditor::tr("Stil: Balken rechts"), QStringLiteral("balkenBis"));
        m_art->addItem(VideoEditor::tr("Stil: Akzent"), QStringLiteral("akzent"));
        m_art->addItem(VideoEditor::tr("Stil: Schrift"), QStringLiteral("text"));
        m_art->addItem(VideoEditor::tr("Stil: Schrift, blasser"), QStringLiteral("blass"));
        m_art->addItem(VideoEditor::tr("Stil: Dunkel"), QStringLiteral("dunkel"));
        m_art->addItem(VideoEditor::tr("Stil: Zeile, heller"), QStringLiteral("zeileHell"));
        m_art->addItem(VideoEditor::tr("Stil: Zeile, hervorgehoben"), QStringLiteral("hervor"));
        m_art->addItem(VideoEditor::tr("Stil: Platte des Logos"), QStringLiteral("logoplatte"));
        m_art->addItem(VideoEditor::tr("Stil: Farbe des Platzes"), QStringLiteral("platz"));
        m_art->addItem(VideoEditor::tr("Stil: Schrift auf Platzfarbe"), QStringLiteral("platztext"));
        m_art->setToolTip(VideoEditor::tr("Farben des Stils ändern sich mit, wenn der Stil geändert wird.\n"
                                          "„Farbe des Platzes“: Gold, Silber, Bronze, sonst Blau."));
        m_knopf = new QPushButton(VideoEditor::tr("Farbe …"));
        l->addWidget(m_art, 1);
        l->addWidget(m_knopf);
        connect(m_art, &QComboBox::activated, this, [this] {
            if (m_art->currentData().toString().isEmpty()) // weiter mit der Farbe, die gerade gilt
                m_f.farbe = gilt();
            m_f.stil = m_art->currentData().toString();
            zeige();
            if (geaendert)
                geaendert(m_f);
        });
        connect(m_knopf, &QPushButton::clicked, this, [this] {
            const QColor c = QColorDialog::getColor(gilt(), this, m_titel, QColorDialog::ShowAlphaChannel);
            if (!c.isValid())
                return;
            m_f.farbe = c;
            m_f.stil.clear(); // eine gewählte Farbe löst die des Stils ab
            m_art->setCurrentIndex(0);
            zeige();
            if (geaendert)
                geaendert(m_f);
        });
    }
    void setze(const Vorlagenfarbe &f)
    {
        m_f = f;
        const QSignalBlocker sperre(m_art);
        m_art->setCurrentIndex(std::max(0, m_art->findData(f.stil)));
        zeige();
    }
    std::function<void(const Vorlagenfarbe &)> geaendert;
    std::function<QColor(const Vorlagenfarbe &)> aufgeloest; // Farbe des Stils, wie sie gezeichnet wird

private:
    QColor gilt() const { return !m_f.stil.isEmpty() && aufgeloest ? aufgeloest(m_f) : m_f.farbe; }
    void zeige()
    {
        m_knopf->setIcon(farbmuster(gilt()));
    }
    QString m_titel;
    Vorlagenfarbe m_f;
    QComboBox *m_art;
    QPushButton *m_knopf;
};

// Zeichenfläche: die Einblendung, wie sie hinausgeht, darüber Rahmen und Griffe der Elemente.
class VideoEditorFlaeche : public QWidget {
public:
    explicit VideoEditorFlaeche(VideoEditor *e)
        : QWidget(e)
        , m_e(e)
    {
        setMinimumSize(400, 225); // größer passt der Editor nicht auf 1280 Punkte
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        setAccessibleName(VideoEditor::tr("Zeichenfläche"));
    }

    QRectF bildflaeche() const
    {
        const double k = std::min(width() / kRasterB, height() / kRasterH);
        const QSizeF g(kRasterB * k, kRasterH * k);
        return QRectF((width() - g.width()) / 2, (height() - g.height()) / 2, g.width(), g.height());
    }
    QPointF insRaster(const QPointF &p) const
    {
        const QRectF b = bildflaeche();
        return QPointF((p.x() - b.left()) * kRasterB / b.width(), (p.y() - b.top()) * kRasterH / b.height());
    }
    QRectF ausRaster(const QRectF &r) const
    {
        const QRectF b = bildflaeche();
        const double k = b.width() / kRasterB;
        return QRectF(b.left() + r.left() * k, b.top() + r.top() * k, r.width() * k, r.height() * k);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().color(QPalette::Mid));
        const QRectF b = bildflaeche();
        switch (m_e->hintergrund()) {
        case 0: { // Schachbrett: hier scheint das Kamerabild durch
            const double f = std::max(8.0, b.width() / 80);
            p.save();
            p.setClipRect(b);
            p.fillRect(b, QColor(118, 118, 118));
            for (int y = 0; y * f < b.height(); ++y)
                for (int x = y % 2; x * f < b.width(); x += 2)
                    p.fillRect(QRectF(b.left() + x * f, b.top() + y * f, f, f), QColor(150, 150, 150));
            p.restore();
            break;
        }
        case 1: p.fillRect(b, m_e->gestaltung().keyfarbe); break;
        case 2: p.fillRect(b, Qt::black); break;
        default: p.fillRect(b, QColor(214, 222, 230)); break;
        }
        const double dpr = devicePixelRatioF();
        QImage bild = m_e->bild((b.size() * dpr).toSize(), m_e->spielzeit());
        bild.setDevicePixelRatio(dpr);
        p.drawImage(b.topLeft(), bild);
        if (m_e->hilfslinien())
            zeichneSicherheitsraender(p, b);
        const Vorlagenlayout *l = m_e->layout();
        if (!l || m_e->spielzeit() >= 0)
            return;
        // Rahmen aller sichtbaren Elemente, die Auswahl mit Griffen.
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setBrush(Qt::NoBrush);
        const QList<int> gewaehlt = m_e->gewaehlte();
        for (int i = 0; i < l->elemente.size(); ++i) {
            if (gewaehlt.contains(i) && gewaehlt.size() == 1)
                continue;
            if (!m_e->istZuSehen(i))
                continue;
            p.setPen(QPen(gewaehlt.contains(i) ? QColor(255, 210, 0) : QColor(255, 255, 255, 150), 1, Qt::DotLine));
            p.drawRect(ausRaster(m_e->rahmenVon(i)).adjusted(0, 0, -1, -1));
        }
        if (m_gummi) {
            p.setPen(QPen(QColor(0, 120, 215), 1));
            p.setBrush(QColor(0, 120, 215, 50));
            p.drawRect(QRectF(ausRaster(QRectF(m_start, m_ende).normalized())));
        }
        if (gewaehlt.isEmpty())
            return;
        const QRectF r = ausRaster(m_e->rahmen());
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0), 3));
        p.drawRect(r);
        p.setPen(QPen(QColor(255, 210, 0), 1));
        p.drawRect(r);
        p.setPen(Qt::black);
        for (const QPointF &g : griffe(r)) {
            p.fillRect(QRectF(g.x() - 5, g.y() - 5, 10, 10), QColor(255, 210, 0));
            p.drawRect(QRectF(g.x() - 5, g.y() - 5, 10, 10));
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        setFocus();
        m_griff = -1;
        m_zieht = m_gedrueckt = m_gummi = false;
        m_einzeln = -1;
        if (e->button() != Qt::LeftButton || !m_e->aktuell())
            return;
        m_e->zeigeStand();
        m_start = m_ende = insRaster(e->position());
        // Ohne eigenes Layout: Der Klick auf die mitgelieferte Einblendung macht sie beweglich.
        if (!m_e->layout()) {
            if (istRandstueck(m_e->einblendung()) || !m_e->bausteinInhalt().contains(m_start))
                return;
            m_e->beginneLayout(false);
            m_e->waehle(0);
        }
        const bool dazu = e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier);
        const QList<int> vorher = m_e->gewaehlte();
        if (!vorher.isEmpty() && !dazu) {
            const QList<QPointF> g = griffe(ausRaster(m_e->rahmen()));
            for (int i = 0; i < g.size(); ++i)
                if (QLineF(g.at(i), e->position()).length() <= 8)
                    m_griff = i;
        }
        if (m_griff < 0) {
            const int treffer = elementAn(m_start);
            if (treffer < 0) { // ins Leere: Auswahl weg, Rahmen aufziehen
                if (!dazu)
                    m_e->waehle(-1);
                m_gummi = true;
                return;
            }
            const QList<int> gruppe = m_e->gruppeVon(treffer);
            if (dazu) {
                QList<int> neu = vorher;
                const bool drin = vorher.contains(treffer);
                for (const int i : gruppe) {
                    neu.removeAll(i);
                    if (!drin)
                        neu << i;
                }
                m_e->waehleMehrere(neu, drin ? -1 : treffer);
                return;
            }
            if (vorher.contains(treffer)) {
                if (vorher.size() > 1)
                    m_einzeln = treffer; // erst beim Loslassen ohne Ziehen
            } else if (vorher.size() == 1 && gruppe.contains(vorher.first())) {
                m_e->waehle(treffer); // schon in der Gruppe unterwegs
            } else {
                m_e->waehleMehrere(gruppe, treffer);
            }
        }
        if (m_e->gewaehlte().isEmpty())
            return;
        m_feld = m_e->rahmen();
        m_gedrueckt = true;
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_gummi) {
            m_ende = insRaster(e->position());
            update();
            return;
        }
        if (!m_gedrueckt || !m_e->layout() || m_e->gewaehlte().isEmpty()) {
            zeigeMauszeiger(e->position());
            return;
        }
        const QPointF d = insRaster(e->position()) - m_start;
        if (!m_zieht && std::abs(d.x()) + std::abs(d.y()) < 3)
            return;
        if (!m_zieht) {
            m_zieht = true;
            m_e->beginneZiehen();
        }
        const bool frei = e->modifiers() & Qt::AltModifier;
        QRectF r = m_feld;
        if (m_griff < 0) {
            r.translate(d);
            if (!frei)
                r.moveTo(raste(r.left(), r.width(), kRasterB, 96), raste(r.top(), r.height(), kRasterH, 54));
        } else {
            // Griffe: 0 lo, 1 o, 2 ro, 3 r, 4 ru, 5 u, 6 lu, 7 l
            const bool links = m_griff == 0 || m_griff == 6 || m_griff == 7, rechts = m_griff >= 2 && m_griff <= 4;
            const bool oben = m_griff <= 2, unten = m_griff >= 4 && m_griff <= 6;
            const auto kante = [frei](double x) { return frei ? x : std::round(x / 4) * 4; };
            if (links)
                r.setLeft(std::min(kante(m_feld.left() + d.x()), r.right() - 8));
            if (rechts)
                r.setRight(std::max(kante(m_feld.right() + d.x()), r.left() + 8));
            if (oben)
                r.setTop(std::min(kante(m_feld.top() + d.y()), r.bottom() - 8));
            if (unten)
                r.setBottom(std::max(kante(m_feld.bottom() + d.y()), r.top() + 8));
            // Ein Bild behält sein Verhältnis nur an den Ecken; die Griffe an den Seiten ändern das Feld frei.
            const bool ecke = (links || rechts) && (oben || unten);
            if (m_e->proportional() || (ecke && m_e->istBild())) { // die Breite bestimmt, an den Griffen oben und unten die Höhe
                const double v = m_feld.height() / std::max(1.0, m_feld.width());
                if (!links && !rechts)
                    r.setWidth(r.height() / v);
                const double h = r.width() * v;
                if (oben && !unten)
                    r.setTop(r.bottom() - h);
                else
                    r.setHeight(h);
            }
        }
        m_e->zieheRahmen(r);
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (m_gummi) {
            m_gummi = false;
            const QRectF r = QRectF(m_start, m_ende).normalized();
            QList<int> drin;
            if (const Vorlagenlayout *l = m_e->layout(); l && r.width() + r.height() > 8)
                for (int i = 0; i < l->elemente.size(); ++i)
                    if (m_e->istZuSehen(i) && r.intersects(m_e->rahmenVon(i)))
                        for (const int k : m_e->gruppeVon(i))
                            if (!drin.contains(k))
                                drin << k;
            if (!drin.isEmpty())
                m_e->waehleMehrere(drin);
            update();
        } else if (m_zieht) {
            m_e->beendeZiehen();
        } else if (m_einzeln >= 0) {
            m_e->waehle(m_einzeln);
        }
        m_gedrueckt = m_zieht = false;
        m_griff = m_einzeln = -1;
    }

    // Doppelklick auf einen Text: gleich schreiben.
    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        const int treffer = m_e->layout() && e->button() == Qt::LeftButton ? elementAn(insRaster(e->position())) : -1;
        m_gedrueckt = m_zieht = m_gummi = false;
        m_griff = m_einzeln = -1;
        if (treffer < 0)
            return;
        m_e->waehle(treffer);
        m_e->bearbeiteText();
    }

    void keyPressEvent(QKeyEvent *e) override
    {
        const Vorlagenlayout *l = m_e->layout();
        if (l && e->matches(QKeySequence::Paste)) {
            m_e->fuegeKopieEin();
            return;
        }
        if (l && e->matches(QKeySequence::SelectAll)) {
            QList<int> alle;
            for (int i = 0; i < l->elemente.size(); ++i)
                alle << i;
            m_e->waehleMehrere(alle);
            return;
        }
        if (!l || m_e->auswahl() < 0 || m_e->auswahl() >= l->elemente.size()) {
            QWidget::keyPressEvent(e);
            return;
        }
        if (e->matches(QKeySequence::Copy)) {
            m_e->kopiere();
            return;
        }
        if (e->key() == Qt::Key_D && e->modifiers() == Qt::ControlModifier) {
            m_e->dupliziere();
            return;
        }
        const double schritt = e->modifiers() & Qt::ShiftModifier ? 10 : 1;
        QPointF d;
        switch (e->key()) {
        case Qt::Key_Left: d.setX(-schritt); break;
        case Qt::Key_Right: d.setX(schritt); break;
        case Qt::Key_Up: d.setY(-schritt); break;
        case Qt::Key_Down: d.setY(schritt); break;
        case Qt::Key_Delete:
        case Qt::Key_Backspace: m_e->loescheAuswahl(); return;
        default: QWidget::keyPressEvent(e); return;
        }
        m_e->verschiebe(d);
    }

private:
    static QList<QPointF> griffe(const QRectF &r)
    {
        return {r.topLeft(), QPointF(r.center().x(), r.top()), r.topRight(), QPointF(r.right(), r.center().y()),
                r.bottomRight(), QPointF(r.center().x(), r.bottom()), r.bottomLeft(), QPointF(r.left(), r.center().y())};
    }
    // Oberstes sichtbares Element unter dem Punkt; der Baustein zählt nur, wenn sonst nichts dort liegt.
    int elementAn(const QPointF &p) const
    {
        const Vorlagenlayout *l = m_e->layout();
        if (!l)
            return -1;
        int baustein = -1;
        for (int i = static_cast<int>(l->elemente.size()) - 1; i >= 0; --i) {
            if (!m_e->istZuSehen(i) || !m_e->rahmenVon(i).contains(p))
                continue;
            if (l->elemente.at(i).art != Elementart::Baustein)
                return i;
            baustein = i;
        }
        return baustein;
    }
    // Auf 4 Rasterpunkte; Kanten und Mitte fangen sich am Sicherheitsrand und an der Bildmitte.
    static double raste(double x, double groesse, double ganz, double rand)
    {
        for (const double ziel : {rand, ganz - rand - groesse, (ganz - groesse) / 2, 0.0, ganz - groesse})
            if (std::abs(x - ziel) <= 6)
                return ziel;
        return std::round(x / 4) * 4;
    }
    void zeigeMauszeiger(const QPointF &pos)
    {
        const Vorlagenlayout *l = m_e->layout();
        Qt::CursorShape form = Qt::ArrowCursor;
        if (!l) {
            if (m_e->aktuell() && !istRandstueck(m_e->einblendung()) && m_e->bausteinInhalt().contains(insRaster(pos)))
                form = Qt::SizeAllCursor;
        } else {
            const QList<QPointF> g = m_e->gewaehlte().isEmpty() ? QList<QPointF>() : griffe(ausRaster(m_e->rahmen()));
            const Qt::CursorShape formen[] = {Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor,
                                              Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor};
            for (int i = 0; i < g.size(); ++i)
                if (QLineF(g.at(i), pos).length() <= 8)
                    form = formen[i];
            if (form == Qt::ArrowCursor && elementAn(insRaster(pos)) >= 0)
                form = Qt::SizeAllCursor;
        }
        setCursor(form);
    }

    VideoEditor *m_e;
    QPointF m_start, m_ende;
    QRectF m_feld; // Rahmen der Auswahl beim Drücken
    int m_griff = -1, m_einzeln = -1;
    bool m_gedrueckt = false, m_zieht = false, m_gummi = false;
};

// Rückgängig über ganze Zustände: Vorlagen sind klein, Bilder werden geteilt.
class VideoEditor::Befehl : public QUndoCommand {
public:
    Befehl(VideoEditor *e, Zustand vorher, Zustand nachher, const QString &text, QString schluessel)
        : QUndoCommand(text)
        , m_e(e)
        , m_vorher(std::move(vorher))
        , m_nachher(std::move(nachher))
        , m_schluessel(std::move(schluessel))
    {
    }
    void undo() override { m_e->setzeZustand(m_vorher); }
    void redo() override { m_e->setzeZustand(m_nachher); }
    int id() const override { return 1; }
    // Dasselbe Feld mehrmals hintereinander geändert: ein Schritt.
    bool mergeWith(const QUndoCommand *o) override
    {
        const auto *b = static_cast<const Befehl *>(o);
        if (m_schluessel.isEmpty() || b->m_schluessel != m_schluessel)
            return false;
        m_nachher = b->m_nachher;
        return true;
    }

private:
    VideoEditor *m_e;
    Zustand m_vorher, m_nachher;
    QString m_schluessel;
};

VideoEditor::VideoEditor(const QList<Videovorlage> &vorlagen, const QString &gewaehlt, const Videogestaltung &basis, QWidget *eltern)
    : QDialog(eltern)
    , m_bild(Videobild::Paar)
    , m_basis(basis)
{
    setWindowTitle(tr("Videovorlagen"));
    setWindowFlag(Qt::WindowMaximizeButtonHint);
    m_basis.vorlage.reset();
    m_z.vorlagen = vorlagen;
    m_z.bild = m_bild;
    m_z.kennung = gewaehlt;
    if (!gezeigt())
        m_z.kennung.clear();
    m_anfang = m_z;
    m_verlauf = new QUndoStack(this);
    m_takt = new QTimer(this);
    m_takt->setInterval(16);
    connect(m_takt, &QTimer::timeout, this, [this] {
        m_spielzeit += 16;
        const double auf = videouebergangDauer(Videoszene(), szene());
        if (m_spielzeit > auf + kHaltMs + videouebergangDauer(szene(), Videoszene())) {
            m_spielzeit = -1;
            m_takt->stop();
            m_abspielen->setText(tr("&Abspielen"));
        }
        const QSignalBlocker sperre(m_zeit);
        m_zeit->setValue(m_spielzeit < 0 ? m_zeit->maximum() : std::min(m_zeit->maximum(), static_cast<int>(m_spielzeit)));
        m_flaeche->update();
    });

    auto *haupt = new QVBoxLayout(this);
    auto *teiler = new QSplitter(Qt::Horizontal);
    haupt->addWidget(teiler, 1);

    auto *links = new QWidget;
    baueLinks(links);
    teiler->addWidget(links);

    // Mitte: Zeichenfläche, darunter Abspielen und Hinweise.
    auto *mitte = new QWidget;
    auto *ml = new QVBoxLayout(mitte);
    ml->setContentsMargins(0, 0, 0, 0);
    m_flaeche = new VideoEditorFlaeche(this);
    m_flaeche->setObjectName(QStringLiteral("zeichenflaeche"));
    // Über dem Bild steht immer, was gerade geht, mit dem nächsten Schritt als Knopf.
    auto *anleitung = new QHBoxLayout;
    m_anleitung = new QLabel;
    m_anleitung->setWordWrap(true);
    m_anleitung->setMinimumHeight(fontMetrics().lineSpacing() * 3);
    m_anleitungKnopf = new QPushButton;
    connect(m_anleitungKnopf, &QPushButton::clicked, this, [this] {
        if (m_anleitungTut)
            m_anleitungTut();
    });
    anleitung->addWidget(m_anleitung, 1);
    anleitung->addWidget(m_anleitungKnopf);
    ml->addLayout(anleitung);
    ml->addWidget(m_flaeche, 1);
    auto *leiste = new QHBoxLayout;
    m_abspielen = new QPushButton(tr("&Abspielen"));
    m_abspielen->setToolTip(tr("Auftritt, Stand und Abgang der Einblendung zeigen"));
    connect(m_abspielen, &QPushButton::clicked, this, [this] { spiele(); });
    m_zeit = new QSlider(Qt::Horizontal);
    m_zeit->setAccessibleName(tr("Zeitpunkt im Auftritt"));
    m_zeit->setToolTip(tr("Zeitpunkt im Auftritt; ganz rechts steht das fertige Bild"));
    connect(m_zeit, &QSlider::valueChanged, this, [this](int ms) {
        m_takt->stop();
        m_abspielen->setText(tr("&Abspielen"));
        m_spielzeit = ms >= m_zeit->maximum() ? -1 : ms;
        m_flaeche->update();
    });
    m_hgWahl = new QComboBox;
    m_hgWahl->setAccessibleName(tr("Hintergrund der Zeichenfläche"));
    m_hgWahl->setToolTip(tr("Nur zum Ansehen hier im Editor; auf Sendung steht dahinter das Kamerabild."));
    m_hgWahl->addItems({tr("Durchsichtig"), tr("Key-Farbe"), tr("Schwarz"), tr("Hell")});
    connect(m_hgWahl, &QComboBox::currentIndexChanged, this, [this] { m_flaeche->update(); });
    m_linien = new QCheckBox(tr("Sicherheitsränder"));
    m_linien->setChecked(true);
    m_linien->setToolTip(tr("Hilfslinien nur hier im Editor, sie werden nicht gesendet. Weiß: 3,5 % Rand, gelb: 5 % Rand. Schrift gehört in den gelben Rahmen."));
    connect(m_linien, &QCheckBox::toggled, this, [this] { m_flaeche->update(); });
    m_lang = new QCheckBox(tr("Lange Namen"));
    m_lang->setToolTip(tr("Beispieldaten mit sehr langen Namen: zeigt, ob Texte kleiner werden oder gekürzt sind"));
    connect(m_lang, &QCheckBox::toggled, this, [this] { zustandGeaendert(); });
    leiste->addWidget(m_abspielen);
    leiste->addWidget(m_zeit, 1);
    ml->addLayout(leiste);
    auto *ansicht = new Umbruchzeile;
    ansicht->addWidget(new QLabel(tr("Hintergrund:")));
    ansicht->addWidget(m_hgWahl);
    ansicht->addWidget(m_linien);
    ansicht->addWidget(m_lang);
    m_beispielzeilen = new QSpinBox;
    m_beispielzeilen->setRange(0, 40);
    m_beispielzeilen->setSpecialValueText(tr("Zeilen wie Demo"));
    m_beispielzeilen->setPrefix(tr("Zeilen: "));
    m_beispielzeilen->setAccessibleName(tr("Zeilen der Beispieldaten"));
    m_beispielzeilen->setToolTip(tr("Beispieldaten mit so vielen Zeilen (Paare, Nummern, Felder): zeigt, ob eine volle oder eine knappe Tafel ins Bild passt"));
    connect(m_beispielzeilen, &QSpinBox::valueChanged, this, [this] { zustandGeaendert(); });
    ansicht->addWidget(m_beispielzeilen);
    m_rand = new QCheckBox(tr("Tafel und Uhr"));
    m_rand->setToolTip(tr("Zeigt die stehende Tafel mit Tanz und Runde oben links und die kleine Uhr oben rechts dazu,\n"
                          "wo das Programm sie neben dieser Einblendung zeigt: So fällt auf, was ihnen im Weg steht."));
    connect(m_rand, &QCheckBox::toggled, this, [this] { zustandGeaendert(); });
    ansicht->addWidget(m_rand);
    ml->addLayout(ansicht);
    m_hinweis = new QLabel;
    m_hinweis->setWordWrap(true);
    m_hinweis->setMinimumHeight(fontMetrics().lineSpacing() * 4); // Platz lassen, damit das Bild bei Hinweisen nicht springt
    m_hinweis->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    ml->addWidget(m_hinweis);
    teiler->addWidget(mitte);

    // Rechts: Eigenschaften.
    m_reiter = new QTabWidget;
    const auto rollbar = [](QWidget *w) {
        auto *s = new QScrollArea;
        s->setWidgetResizable(true);
        s->setFrameShape(QFrame::NoFrame);
        s->setWidget(w);
        return s;
    };
    m_reiter->addTab(rollbar(baueElementseite()), tr("Element"));
    m_reiter->addTab(rollbar(baueBewegungsseite()), tr("Bewegung"));
    m_reiter->addTab(rollbar(baueLayoutseite()), tr("Einblendung"));
    m_reiter->addTab(rollbar(baueStilseite()), tr("Stil"));
    // Anfangs so breit, dass nichts abgeschnitten ist: der breiteste Reiter samt Rollbalken. Als Mindestbreite
    // passte der Editor nicht auf 1280 Punkte; schmaler rollen die Reiter.
    int breite = 460;
    for (int i = 0; i < m_reiter->count(); ++i)
        if (const auto *s = qobject_cast<QScrollArea *>(m_reiter->widget(i)))
            breite = std::max(breite, s->widget()->minimumSizeHint().width() + style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 16);
    teiler->addWidget(m_reiter);
    teiler->setStretchFactor(0, 0);
    teiler->setStretchFactor(1, 1);
    teiler->setStretchFactor(2, 0);

    auto *unten = new QHBoxLayout;
    auto *zurueck = new QPushButton(tr("&Rückgängig"));
    auto *wieder = new QPushButton(tr("&Wiederholen"));
    zurueck->setShortcut(QKeySequence::Undo);
    wieder->setShortcut(QKeySequence::Redo);
    zurueck->setEnabled(false);
    wieder->setEnabled(false);
    connect(zurueck, &QPushButton::clicked, m_verlauf, &QUndoStack::undo);
    connect(wieder, &QPushButton::clicked, m_verlauf, &QUndoStack::redo);
    connect(m_verlauf, &QUndoStack::canUndoChanged, zurueck, &QWidget::setEnabled);
    connect(m_verlauf, &QUndoStack::canRedoChanged, wieder, &QWidget::setEnabled);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen und schließen"));
    knoepfe->button(QDialogButtonBox::Ok)->setToolTip(tr("Vorlagen in die Veranstaltung übernehmen und die gezeigte wählen"));
    knoepfe->button(QDialogButtonBox::Ok)->setAutoDefault(false);
    knoepfe->button(QDialogButtonBox::Ok)->setDefault(false);
    knoepfe->button(QDialogButtonBox::Cancel)->setText(tr("Abbrechen"));
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &VideoEditor::reject);
    unten->addWidget(zurueck);
    unten->addWidget(wieder);
    unten->addStretch(1);
    unten->addWidget(knoepfe);
    haupt->addLayout(unten);
    // Die Eingabetaste gehört den Feldern, kein Knopf soll sie abbekommen.
    for (QPushButton *k : findChildren<QPushButton *>())
        k->setAutoDefault(false);

    resize(1500, 940);
    const int linksBreite = links->minimumSizeHint().width() * 7 / 5; // nicht sizeHint(): alle Knöpfe in einer Zeile
    teiler->setSizes({linksBreite, std::max(1, width() - linksBreite - breite), breite});
    zustandGeaendert();
}

VideoEditor::~VideoEditor()
{
    // Schließt das Programm bei offenem Editor, gibt ein Textfeld erst hier den Fokus ab
    // und meldet seine Änderung. Das muss geschehen, solange m_z noch lebt.
    hide();
}

// --- Aufbau --------------------------------------------------------------------

void VideoEditor::baueLinks(QWidget *w)
{
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    auto *vTitel = new QLabel(tr("&Vorlagen"));
    m_vorlagenliste = new QListWidget;
    vTitel->setBuddy(m_vorlagenliste);
    m_vorlagenliste->setMaximumHeight(140);
    connect(m_vorlagenliste, &QListWidget::currentRowChanged, this, [this](int zeile) {
        if (!m_laden && zeile >= 0)
            zeigeVorlage(m_vorlagenliste->item(zeile)->data(Qt::UserRole).toString());
    });
    l->addWidget(vTitel);
    l->addWidget(m_vorlagenliste);
    auto *vk = new QGridLayout;
    auto knopf = [](const QString &text, const QString &tipp) {
        auto *k = new QPushButton(text);
        k->setToolTip(tipp);
        k->setAutoDefault(false);
        return k;
    };
    auto *neu = knopf(tr("&Neu"), tr("Neue Vorlage, die aussieht wie der Auslieferungszustand"));
    auto *kopie = knopf(tr("Kopieren"), tr("Die gezeigte Vorlage kopieren"));
    auto *name = knopf(tr("Umbenennen …"), QString());
    auto *weg = knopf(tr("Löschen"), tr("Die gezeigte Vorlage löschen"));
    auto *laden = knopf(tr("Datei laden …"), tr("Vorlage aus einer Datei (*.tzvideo) dazunehmen"));
    auto *speichern = knopf(tr("Als Datei speichern …"), tr("Die gezeigte Vorlage samt Bildern und Schriften in eine Datei schreiben"));
    connect(neu, &QPushButton::clicked, this, [this] { legeVorlageAn(); });
    connect(kopie, &QPushButton::clicked, this, [this] { kopiereVorlage(); });
    connect(weg, &QPushButton::clicked, this, [this] { loescheVorlage(); });
    connect(name, &QPushButton::clicked, this, [this] {
        if (!aktuell())
            return;
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("Vorlage umbenennen"), tr("Name:"), QLineEdit::Normal, aktuell()->name, &ok);
        if (ok && !n.trimmed().isEmpty())
            benenneUm(n.trimmed());
    });
    connect(laden, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Videovorlage laden"), vorlagenOrdner(),
                                                          tr("Videovorlagen (*.%1)").arg(QLatin1String(kVideovorlageEndung)));
        QString fehler;
        if (!pfad.isEmpty() && !ladeDatei(pfad, &fehler))
            Systemmeldung::warning(this, tr("Videovorlage laden"), fehler);
    });
    connect(speichern, &QPushButton::clicked, this, [this] {
        if (!aktuell())
            return;
        QString name = aktuell()->name;
        name.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("-"));
        QString pfad = QFileDialog::getSaveFileName(this, tr("Videovorlage speichern"),
                                                    QDir(vorlagenOrdner()).filePath(name + QLatin1Char('.') + QLatin1String(kVideovorlageEndung)),
                                                    tr("Videovorlagen (*.%1)").arg(QLatin1String(kVideovorlageEndung)));
        if (pfad.isEmpty())
            return;
        if (!pfad.endsWith(QLatin1Char('.') + QLatin1String(kVideovorlageEndung), Qt::CaseInsensitive))
            pfad += QLatin1Char('.') + QLatin1String(kVideovorlageEndung);
        QString fehler;
        if (!speichereDatei(pfad, &fehler)) {
            Systemmeldung::warning(this, tr("Videovorlage speichern"), fehler);
            return;
        }
        m_meldung = tr("✓ Gespeichert: %1").arg(QDir::toNativeSeparators(pfad));
        if (const QStringList f = nichtMitgegebeneSchriften(*aktuell()); !f.isEmpty())
            m_meldung += QLatin1Char('\n')
                + tr("Zum Weitergeben: Die Schrift „%1“ steckt nicht in der Datei. Auf einem Rechner ohne sie erscheint die mitgelieferte Schrift.")
                      .arg(f.join(QStringLiteral("“, „")));
        m_hinweis->setText(hinweise());
    });
    vk->addWidget(neu, 0, 0);
    vk->addWidget(kopie, 0, 1);
    vk->addWidget(name, 1, 0);
    vk->addWidget(weg, 1, 1);
    vk->addWidget(laden, 2, 0);
    vk->addWidget(speichern, 2, 1);
    l->addLayout(vk);
    auto *ordner = knopf(tr("Grafiken aus Ordner …"), tr("Fertige PNG-Grafiken eines Ordners als neue Vorlage einlesen"));
    connect(ordner, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getExistingDirectory(this, tr("Ordner mit Grafiken wählen"), vorlagenOrdner());
        if (!pfad.isEmpty())
            leseOrdner(pfad);
    });
    vk->addWidget(ordner, 3, 0, 1, 2);
    m_kopie = kopie;
    m_nurEigene << name << weg << speichern;

    auto *bTitel = new QLabel(tr("&Einblendungen"));
    m_bilderliste = new QListWidget;
    bTitel->setBuddy(m_bilderliste);
    m_bilderliste->setToolTip(tr("Ein Punkt hinter dem Namen: Diese Einblendung hat in der Vorlage ein eigenes Layout."));
    for (const Videobild b : vorlagenEinblendungen()) {
        auto *i = new QListWidgetItem(einblendungsname(b));
        i->setData(Qt::UserRole, static_cast<int>(b));
        m_bilderliste->addItem(i);
    }
    connect(m_bilderliste, &QListWidget::currentRowChanged, this, [this](int zeile) {
        if (!m_laden && zeile >= 0)
            zeigeEinblendung(static_cast<Videobild>(m_bilderliste->item(zeile)->data(Qt::UserRole).toInt()));
    });
    l->addWidget(bTitel);
    l->addWidget(m_bilderliste, 2);

    auto *eTitel = new QLabel(tr("E&lemente dieser Einblendung (vorn zuerst)"));
    m_elementliste = new QListWidget;
    m_elementliste->setSelectionMode(QAbstractItemView::ExtendedSelection);
    eTitel->setBuddy(m_elementliste);
    connect(m_elementliste, &QListWidget::itemSelectionChanged, this, [this] {
        if (m_laden)
            return;
        QList<int> welche;
        for (const QListWidgetItem *i : m_elementliste->selectedItems())
            welche << i->data(Qt::UserRole).toInt();
        const QListWidgetItem *jetzt = m_elementliste->currentItem();
        waehleMehrere(welche, jetzt ? jetzt->data(Qt::UserRole).toInt() : -1);
    });
    l->addWidget(eTitel);
    l->addWidget(m_elementliste, 2);
    auto *ek = new Umbruchzeile;
    auto *plus = new QToolButton;
    plus->setText(tr("Hinzufügen"));
    plus->setPopupMode(QToolButton::InstantPopup);
    auto *menue = new QMenu(plus);
    const auto eintrag = [this, menue](const QString &text, Elementart a, bool mitHintergrund = false) {
        menue->addAction(text, this, [this, a, mitHintergrund] { fuegeNeuEin(a, mitHintergrund); });
    };
    eintrag(tr("Text mit farbigem Hintergrund"), Elementart::Text, true);
    eintrag(tr("Text"), Elementart::Text);
    eintrag(tr("Farbige Fläche"), Elementart::Flaeche);
    menue->addAction(tr("Bild …"), this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Bild wählen"), QString(), tr("Bilder (*.png *.jpg *.jpeg *.bmp *.webp)"));
        if (pfad.isEmpty())
            return;
        if (!layout())
            beginneLayout(false);
        QString fehler;
        if (!fuegeBildEin(pfad, &fehler))
            Systemmeldung::warning(this, tr("Bild wählen"), fehler);
    });
    eintrag(tr("Flagge des Paars"), Elementart::Flagge);
    eintrag(tr("Logo aus dem Reiter „Stil“"), Elementart::Logo);
    eintrag(elementartName(Elementart::Baustein), Elementart::Baustein);
    plus->setMenu(menue);
    auto *loeschen = knopf(tr("Entfernen"), tr("Gewähltes Element entfernen (Entf)"));
    auto *vor = knopf(tr("Nach vorn"), QString());
    auto *hinter = knopf(tr("Nach hinten"), QString());
    connect(loeschen, &QPushButton::clicked, this, [this] { loescheAuswahl(); });
    connect(vor, &QPushButton::clicked, this, [this] { ebene(1); });
    connect(hinter, &QPushButton::clicked, this, [this] { ebene(-1); });
    ek->addWidget(plus);
    ek->addWidget(loeschen);
    ek->addWidget(vor);
    ek->addWidget(hinter);
    auto *doppelt = knopf(tr("Duplizieren"), tr("Gewähltes Element noch einmal, leicht versetzt (%1)").arg(QKeySequence(Qt::CTRL | Qt::Key_D).toString(QKeySequence::NativeText)));
    auto *kopieren = knopf(tr("Kopieren"), tr("Gewähltes Element merken (%1), um es hier, in einer anderen Einblendung\n"
                                              "oder in einer anderen Vorlage einzufügen").arg(QKeySequence(QKeySequence::Copy).toString(QKeySequence::NativeText)));
    m_einfuegen = knopf(tr("Einfügen"), tr("Gemerktes Element in diese Einblendung einfügen (%1)").arg(QKeySequence(QKeySequence::Paste).toString(QKeySequence::NativeText)));
    connect(doppelt, &QPushButton::clicked, this, [this] { dupliziere(); });
    connect(kopieren, &QPushButton::clicked, this, [this] { kopiere(); });
    connect(m_einfuegen, &QPushButton::clicked, this, [this] { fuegeKopieEin(); });
    ek->addWidget(doppelt);
    ek->addWidget(kopieren);
    ek->addWidget(m_einfuegen);
    l->addLayout(ek);
    m_nurEigene << plus;
    m_nurElement << loeschen << vor << hinter << doppelt << kopieren;
}

QWidget *VideoEditor::baueElementseite()
{
    m_elementseite = new QWidget;
    auto *aussen = new QVBoxLayout(m_elementseite);
    m_keinElement = new QLabel;
    m_keinElement->setWordWrap(true);
    aussen->addWidget(m_keinElement);
    auto *kasten = new QWidget;
    m_elementkasten = kasten;
    auto *f = new QFormLayout(kasten);
    f->setContentsMargins(0, 0, 0, 0);
    aussen->addWidget(kasten);
    aussen->addStretch(1);

    m_name = new QLineEdit;
    m_name->setPlaceholderText(tr("Name in der Liste"));
    connect(m_name, &QLineEdit::editingFinished, this, [this] {
        if (!m_laden)
            aendereElement(tr("Name"), [n = m_name->text()](Vorlagenelement &e) { e.name = n; }, QString(), true);
    });
    f->addRow(tr("Name:"), m_name);

    auto *lage = new QHBoxLayout;
    m_x = zahl(-4000, 4000, 4);
    m_y = zahl(-4000, 4000, 4);
    m_b = zahl(1, 8000, 4);
    m_h = zahl(1, 8000, 4);
    m_x->setAccessibleName(tr("Links"));
    m_y->setAccessibleName(tr("Oben"));
    m_b->setAccessibleName(tr("Breite"));
    m_h->setAccessibleName(tr("Höhe"));
    for (QDoubleSpinBox *z : {m_x, m_y, m_b, m_h}) {
        connect(z, &QDoubleSpinBox::valueChanged, this, [this] {
            if (m_laden || !layout() || auswahl() < 0)
                return;
            const QRectF r(m_x->value(), m_y->value(), m_b->value(), m_h->value());
            if (layout()->elemente.at(auswahl()).art == Elementart::Baustein)
                setzeRahmen(r);
            else
                setzeFeld(auswahl(), r);
        });
    }
    lage->addWidget(m_x);
    lage->addWidget(m_y);
    f->addRow(tr("Links, oben:"), lage);
    auto *groesse = new QHBoxLayout;
    groesse->addWidget(m_b);
    groesse->addWidget(m_h);
    f->addRow(tr("Breite, Höhe:"), groesse);

    m_deckkraft = new QSpinBox;
    m_deckkraft->setRange(0, 100);
    m_deckkraft->setSuffix(tr(" %"));
    m_deckkraft->setToolTip(tr("Unter 100 % scheint das Kamerabild durch. Das geht sauber nur über NDI, OMT oder SDI mit Key und Fill,\n"
                               "nicht über eine Key-Farbe."));
    connect(m_deckkraft, &QSpinBox::valueChanged, this, [this](int v) {
        if (!m_laden)
            aendereElement(tr("Deckkraft"), [v](Vorlagenelement &e) { e.deckkraft = v / 100.0; }, QStringLiteral("deckkraft"));
    });
    f->addRow(tr("Deckkraft:"), m_deckkraft);
    m_nichtBaustein << m_deckkraft << f->labelForField(m_deckkraft);

    // Fläche
    m_farbe = new Farbwahl(tr("Farbe der Fläche"));
    m_farbe->geaendert = [this](const Vorlagenfarbe &c) { aendereElement(tr("Farbe"), [c](Vorlagenelement &e) { e.farbe = c; }); };
    f->addRow(tr("Farbe:"), m_farbe);
    m_mitVerlauf = new QCheckBox(tr("Verlauf nach"));
    m_farbeBis = new Farbwahl(tr("Zweite Farbe des Verlaufs"));
    m_farbeBis->geaendert = [this](const Vorlagenfarbe &c) { aendereElement(tr("Verlauf"), [c](Vorlagenelement &e) { e.farbeBis = c; }); };
    m_senkrecht = new QCheckBox(tr("von oben nach unten"));
    connect(m_mitVerlauf, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereElement(tr("Verlauf"), [an](Vorlagenelement &e) { e.verlauf = an; });
    });
    connect(m_senkrecht, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereElement(tr("Verlauf"), [an](Vorlagenelement &e) { e.verlaufSenkrecht = an; });
    });
    f->addRow(m_mitVerlauf, m_farbeBis);
    f->addRow(QString(), m_senkrecht);
    m_radius = zahl(0, 500, 2);
    m_radius->setToolTip(tr("Runde Ecken haben eine geglättete Kante und brauchen deshalb NDI, OMT oder SDI mit Key und Fill."));
    connect(m_radius, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Ecken"), [v](Vorlagenelement &e) { e.radius = v; }, QStringLiteral("radius"));
    });
    f->addRow(tr("Runde Ecken:"), m_radius);
    m_mindestbreite = zahl(0, 1920, 2);
    m_mindestbreite->setSpecialValueText(tr("fest"));
    m_mindestbreite->setToolTip(tr("Größer als 0: Die Fläche wird so schmal, wie die Texte in ihr es zulassen, aber nicht schmaler als dieser Wert.\n"
                                   "Das gezeichnete Feld ist dann die größte Breite, die linke Kante bleibt stehen."));
    connect(m_mindestbreite, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Breite nach Text"), [v](Vorlagenelement &e) { e.mindestbreite = v; });
    });
    m_fuerFlaeche << m_farbe << f->labelForField(m_farbe) << m_mitVerlauf << m_farbeBis << m_senkrecht << m_radius << f->labelForField(m_radius);

    // Text
    m_text = new QLineEdit;
    m_text->setToolTip(tr("Fester Text und Platzhalter in geschweiften Klammern, zum Beispiel „Nr. {Startnummer}“"));
    connect(m_text, &QLineEdit::editingFinished, this, [this] {
        if (!m_laden)
            aendereElement(tr("Text"), [this, t = ohneKlarnamen(m_text->text(), m_bild)](Vorlagenelement &e) { setzeText(e, t); }, QStringLiteral("text"));
    });
    connect(m_text, &QLineEdit::textEdited, this, [this](const QString &t) { // schon beim Tippen im Bild
        aendereElement(tr("Text"), [this, x = ohneKlarnamen(t, m_bild)](Vorlagenelement &e) { setzeText(e, x); }, QStringLiteral("text"));
    });
    f->addRow(tr("Text:"), m_text);
    m_platzhalter = new QComboBox;
    m_platzhalter->setAccessibleName(tr("Angabe aus dem Turnier einsetzen"));
    m_platzhalter->setToolTip(tr("Setzt eine Angabe ein, die das Programm auf Sendung selbst ausfüllt, etwa Name oder Uhrzeit.\n"
                                 "Im Textfeld steht dafür ein Wort in geschweiften Klammern."));
    connect(m_platzhalter, &QComboBox::activated, this, [this](int i) {
        if (i <= 0)
            return;
        // Steht im Feld nur eine Angabe (oder der Beispieltext), tritt die neue an ihre Stelle.
        static const QRegularExpression eine(QStringLiteral("^\\{[^{}]+\\}$"));
        if (eine.match(m_text->text().trimmed()).hasMatch() || m_text->text() == tr("Ihr Text"))
            m_text->selectAll();
        m_text->insert(QLatin1Char('{') + platzhalterKlarname(m_platzhalter->itemData(i).toString(), m_bild) + QLatin1Char('}'));
        m_platzhalter->setCurrentIndex(0);
        aendereElement(tr("Text"), [this, t = ohneKlarnamen(m_text->text(), m_bild)](Vorlagenelement &e) { setzeText(e, t); });
    });
    m_textZeigt = new QLabel;
    m_textZeigt->setWordWrap(true);
    m_textZeigt->setMinimumWidth(260); // sonst rechnet das Formular mit vielen kurzen Zeilen
    f->addRow(QString(), m_textZeigt);
    f->addRow(QString(), m_platzhalter);
    m_stilschrift = new QCheckBox(tr("Schrift wie im Stil"));
    m_schrift = new QFontComboBox;
    m_schrift->setAccessibleName(tr("Schrift des Textes"));
    connect(m_stilschrift, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereElement(tr("Schrift"), [an, fam = m_schrift->currentFont().family()](Vorlagenelement &e) { e.schrift = an ? QString() : fam; });
    });
    connect(m_schrift, &QFontComboBox::currentFontChanged, this, [this](const QFont &x) {
        if (!m_laden)
            aendereElement(tr("Schrift"), [fam = x.family()](Vorlagenelement &e) { e.schrift = fam; });
    });
    f->addRow(m_stilschrift, m_schrift);
    m_groesse = zahl(8, 600, 2);
    m_kleinste = zahl(8, 600, 2);
    m_kleinste->setToolTip(tr("Passt der Text nicht, wird die Schrift bis hierhin kleiner. Danach nimmt das Programm die kürzere\n"
                              "Fassung des Namens, und erst zuletzt kürzt es mit „…“."));
    connect(m_groesse, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            setzeSchriftgroesse(v);
    });
    connect(m_kleinste, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Kleinste Schrift"), [v](Vorlagenelement &e) { e.kleinste = std::min(v, e.groesse); }, QStringLiteral("kleinste"));
    });
    auto *gz = new QHBoxLayout;
    gz->addWidget(m_groesse);
    gz->addWidget(new QLabel(tr("kleinste:")));
    gz->addWidget(m_kleinste);
    f->addRow(tr("Größe:"), gz);
    auto *schnitt = new QHBoxLayout;
    m_fett = new QCheckBox(tr("fett"));
    m_kursiv = new QCheckBox(tr("kursiv"));
    m_versalien = new QCheckBox(tr("Großbuchstaben"));
    m_zweizeilig = new QCheckBox(tr("zwei Zeilen"));
    m_zweizeilig->setToolTip(tr("Passt der Text auch klein nicht in eine Zeile, steht er in zwei."));
    const auto haken = [this](QCheckBox *k, bool Vorlagenelement::*feld, const QString &text) {
        connect(k, &QCheckBox::toggled, this, [this, feld, text](bool an) {
            if (!m_laden)
                aendereElement(text, [feld, an](Vorlagenelement &e) { e.*feld = an; });
        });
    };
    haken(m_fett, &Vorlagenelement::fett, tr("Schriftschnitt"));
    haken(m_kursiv, &Vorlagenelement::kursiv, tr("Schriftschnitt"));
    haken(m_versalien, &Vorlagenelement::versalien, tr("Großbuchstaben"));
    haken(m_zweizeilig, &Vorlagenelement::zweizeilig, tr("Zwei Zeilen"));
    schnitt->addWidget(m_fett);
    schnitt->addWidget(m_kursiv);
    schnitt->addWidget(m_versalien);
    schnitt->addWidget(m_zweizeilig);
    schnitt->addStretch(1);
    auto *schnittw = new QWidget;
    schnittw->setLayout(schnitt);
    schnitt->setContentsMargins(0, 0, 0, 0);
    f->addRow(QString(), schnittw);
    m_ausrichtung = new QComboBox;
    m_ausrichtung->addItems({tr("links"), tr("Mitte"), tr("rechts")});
    connect(m_ausrichtung, &QComboBox::activated, this, [this](int i) { aendereElement(tr("Ausrichtung"), [i](Vorlagenelement &e) { e.ausrichtung = i; }); });
    f->addRow(tr("Ausrichtung:"), m_ausrichtung);
    m_spaltenbreite = zahl(0, 1920, 2);
    m_spaltenbreite->setSpecialValueText(tr("ganzes Feld"));
    m_spaltenbreite->setToolTip(tr("Für einen Text, der nur {Alle Zahlen} oder {Alle Spaltenköpfe} enthält: Keine Spalte wird breiter als dieser Wert.\n"
                                   "Bei wenigen Spalten stehen sie dann nach der Ausrichtung links, mittig oder rechts im Feld."));
    connect(m_spaltenbreite, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Spaltenbreite"), [v](Vorlagenelement &e) { e.spaltenbreite = v; });
    });
    m_textfarbe = new Farbwahl(tr("Farbe der Schrift"));
    m_textfarbe->geaendert = [this](const Vorlagenfarbe &c) { aendereElement(tr("Schriftfarbe"), [c](Vorlagenelement &e) { e.textfarbe = c; }); };
    f->addRow(tr("Schriftfarbe:"), m_textfarbe);
    auto *gzw = f->labelForField(gz);
    m_fuerText << m_text << f->labelForField(m_text) << m_platzhalter << m_stilschrift << m_schrift << m_groesse << m_kleinste << gzw
               << schnittw << m_ausrichtung << f->labelForField(m_ausrichtung) << m_textfarbe << f->labelForField(m_textfarbe);
    for (int i = 0; i < gz->count(); ++i)
        if (QWidget *w = gz->itemAt(i)->widget())
            m_fuerText << w;

    // Bild
    m_bildwahl = new QPushButton(tr("Anderes Bild …"));
    connect(m_bildwahl, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Bild wählen"), QString(), tr("Bilder (*.png *.jpg *.jpeg *.bmp *.webp)"));
        if (pfad.isEmpty())
            return;
        QString fehler, kennung;
        aendere(tr("Bild"), [&](Zustand &z) {
            Videovorlage *v = bearbeitbar(z);
            Vorlagenlayout *l = layoutIn(z);
            if (!v || !l || z.auswahl < 0 || z.auswahl >= l->elemente.size())
                return;
            kennung = nimmBildAuf(*v, pfad, &fehler);
            if (!kennung.isEmpty())
                l->elemente[z.auswahl].bild = kennung;
        });
        if (kennung.isEmpty() && !fehler.isEmpty())
            Systemmeldung::warning(this, tr("Bild wählen"), fehler);
    });
    f->addRow(tr("Bild:"), m_bildwahl);
    m_einpassen = new QComboBox;
    m_einpassen->addItems({tr("ganz zeigen"), tr("Feld füllen, Ränder abschneiden"), tr("auf das Feld strecken")});
    connect(m_einpassen, &QComboBox::activated, this,
            [this](int i) { aendereElement(tr("Einpassen"), [i](Vorlagenelement &e) { e.einpassen = static_cast<Einpassen>(i); }); });
    f->addRow(tr("Einpassen:"), m_einpassen);
    m_fuerBild << m_bildwahl << f->labelForField(m_bildwahl) << m_einpassen << f->labelForField(m_einpassen);

    for (Farbwahl *w : {m_farbe, m_farbeBis, m_textfarbe})
        w->aufgeloest = [this](const Vorlagenfarbe &c) {
            const Videoszene s = szene();
            return vorlagenfarbeAls(c, mitStil(m_basis, aktuell()), s.zeilen.isEmpty() ? s.rang : s.zeilen.first().rang);
        };
    // Selten gebraucht, erst auf Wunsch zu sehen
    m_mehr = new QToolButton;
    m_mehr->setText(tr("Weitere Einstellungen"));
    m_mehr->setCheckable(true);
    m_mehr->setArrowType(Qt::RightArrow);
    m_mehr->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_mehr->setAutoRaise(true);
    connect(m_mehr, &QToolButton::toggled, this, [this](bool an) {
        m_mehr->setArrowType(an ? Qt::DownArrow : Qt::RightArrow);
        ladeEigenschaften();
    });
    f->addRow(m_mehr);
    f->addRow(tr("Mindestbreite:"), m_mindestbreite);
    f->addRow(tr("Spalten bis:"), m_spaltenbreite);
    m_fuerFlaeche << m_mindestbreite << f->labelForField(m_mindestbreite);
    m_fuerText << m_spaltenbreite << f->labelForField(m_spaltenbreite);
    m_fuerMehr << m_mindestbreite << f->labelForField(m_mindestbreite) << m_spaltenbreite << f->labelForField(m_spaltenbreite);

    // Für alle außer dem Baustein
    auto *bed = new QHBoxLayout;
    m_bedingung = new QComboBox;
    m_bedingung->addItems({tr("immer"), tr("nur wenn gefüllt:"), tr("nur wenn leer:")});
    m_bedingungFeld = new QComboBox;
    m_bedingungFeld->setAccessibleName(tr("Platzhalter der Bedingung"));
    connect(m_bedingung, &QComboBox::activated, this, [this](int i) {
        aendereElement(tr("Zeigen"), [i, feld = m_bedingungFeld->currentData().toString()](Vorlagenelement &e) {
            e.bedingung = static_cast<Zeigebedingung>(i);
            if (e.bedingungFeld.isEmpty())
                e.bedingungFeld = feld;
        }, QString(), true);
    });
    connect(m_bedingungFeld, &QComboBox::activated, this, [this](int i) {
        aendereElement(tr("Zeigen"), [feld = m_bedingungFeld->itemData(i).toString()](Vorlagenelement &e) { e.bedingungFeld = feld; }, QString(), true);
    });
    bed->addWidget(m_bedingung);
    bed->addWidget(m_bedingungFeld, 1);
    auto *bedw = new QWidget;
    bedw->setLayout(bed);
    bed->setContentsMargins(0, 0, 0, 0);
    f->addRow(tr("Zeigen:"), bedw);
    m_jeZeile = new QCheckBox(tr("einmal je Zeile der Liste"));
    m_jeZeile->setToolTip(tr("Wiederholt das Element für jede Zeile (Paar, Nummer, Feld), versetzt um den Abstand im Reiter „Einblendung“.\n"
                             "Platzhalter wie {links}, {mitte} und {rechts} gelten dann für die jeweilige Zeile."));
    connect(m_jeZeile, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereElement(tr("Je Zeile"), [an](Vorlagenelement &e) {
                e.jeZeile = an;
                if (an)
                    e.nachZeilen = false;
            }, QString(), true);
    });
    f->addRow(QString(), m_jeZeile);
    m_nachZeilen = new QCheckBox(tr("unter der letzten Zeile"));
    m_nachZeilen->setToolTip(tr("Das Element steht einmal, versetzt, als wäre es die nächste Zeile: für eine Legende oder einen Abschluss,\n"
                                "der mit der Länge der Liste wandert. Gesetzt wird es an der Stelle der ersten Zeile."));
    connect(m_nachZeilen, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereElement(tr("Unter der letzten Zeile"), [an](Vorlagenelement &e) { e.nachZeilen = an; }, QString(), true);
    });
    f->addRow(QString(), m_nachZeilen);
    // Lange Einträge dürfen die Spalte nicht breiter machen, als sie ist.
    for (QComboBox *k : std::initializer_list<QComboBox *>{m_platzhalter, m_schrift, m_bedingungFeld, m_farbe->findChild<QComboBox *>(),
                                                          m_farbeBis->findChild<QComboBox *>(), m_textfarbe->findChild<QComboBox *>()}) {
        k->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        k->setMinimumContentsLength(10);
        k->setMinimumWidth(80);
        k->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    m_nichtBaustein << m_mehr << bedw << f->labelForField(bedw) << m_jeZeile << m_nachZeilen;
    m_fuerMehr << bedw << f->labelForField(bedw) << m_jeZeile << m_nachZeilen;
    return m_elementseite;
}

QWidget *VideoEditor::baueBewegungsseite()
{
    auto *w = new QWidget;
    auto *aussen = new QVBoxLayout(w);
    auto *erklaerung = new QLabel(tr("Der Auftritt des gewählten Elements. Beim Abgang läuft dieselbe Bewegung schnell rückwärts. "
                                     "Die mitgelieferte Einblendung bringt ihre eigene Bewegung mit."));
    erklaerung->setWordWrap(true);
    aussen->addWidget(erklaerung);
    auto *kasten = new QWidget;
    auto *f = new QFormLayout(kasten);
    f->setContentsMargins(0, 0, 0, 0);
    aussen->addWidget(kasten, 1);
    m_nurElement << kasten;
    m_bewegung = new QComboBox;
    m_bewegung->addItems({tr("keine"), tr("aufwischen"), tr("hereinschieben"), tr("einblenden"), tr("frei (für Geübte)")});
    m_bewegung->setToolTip(tr("Aufwischen und Hereinschieben bewegen nur deckende Flächen und gehen auch über eine Key-Farbe.\n"
                              "Einblenden braucht NDI, OMT oder SDI mit Key und Fill."));
    connect(m_bewegung, &QComboBox::activated, this, [this](int i) {
        if (i == static_cast<int>(Bewegungsart::Frei)) {
            bewegungFrei();
            return;
        }
        aendereAuswahl(tr("Bewegung"), [i](Vorlagenelement &e) { e.bewegung = static_cast<Bewegungsart>(i); });
    });
    f->addRow(tr("Bewegung:"), m_bewegung);
    m_richtung = new QComboBox;
    m_richtung->addItems({tr("von links"), tr("von rechts"), tr("von oben"), tr("von unten"), tr("aus der Mitte")});
    connect(m_richtung, &QComboBox::activated, this,
            [this](int i) { aendereAuswahl(tr("Richtung"), [i](Vorlagenelement &e) { e.richtung = static_cast<Richtung>(i); }); });
    f->addRow(tr("Richtung:"), m_richtung);
    m_verzoegerung = zahl(0, kVorlageBewegungMax, 20, tr(" ms"));
    m_dauer = zahl(0, kVorlageBewegungMax, 20, tr(" ms"));
    connect(m_verzoegerung, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereAuswahl(tr("Beginn"), [v](Vorlagenelement &e) { e.verzoegerung = v; }, QStringLiteral("verzoegerung"));
    });
    connect(m_dauer, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereAuswahl(tr("Dauer"), [v](Vorlagenelement &e) { e.dauer = v; }, QStringLiteral("dauer"));
    });
    f->addRow(tr("Beginnt nach:"), m_verzoegerung);
    f->addRow(tr("Dauert:"), m_dauer);
    m_frei = new QPushButton(tr("In Stützpunkte umwandeln"));
    m_frei->setToolTip(tr("Schreibt die gewählte Bewegung als Stützpunkte aus, die sich einzeln ändern lassen"));
    connect(m_frei, &QPushButton::clicked, this, [this] { bewegungFrei(); });
    f->addRow(QString(), m_frei);

    m_keyframes = new QTableWidget(0, 6);
    m_keyframes->setHorizontalHeaderLabels({tr("ms"), tr("→ x"), tr("↓ y"), tr("Deckkraft %"), tr("Sichtbar %"), tr("Weg")});
    m_keyframes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_keyframes->verticalHeader()->setVisible(false);
    m_keyframes->setToolTip(tr("Je Zeile ein Zeitpunkt des Auftritts: Versatz im Raster, Deckkraft und der Teil, der von der gewählten\n"
                               "Richtung aus schon sichtbar ist. Dazwischen bewegt sich das Element auf dem gewählten Weg."));
    const auto lies = [this] {
        QList<Vorlagenkeyframe> k;
        for (int z = 0; z < m_keyframes->rowCount(); ++z) {
            const auto wert = [this, z](int s) { return m_keyframes->item(z, s) ? QLocale().toDouble(m_keyframes->item(z, s)->text()) : 0.0; };
            Vorlagenkeyframe x;
            x.ms = std::clamp(wert(0), 0.0, kVorlageStuetzpunktMax);
            x.dx = wert(1);
            x.dy = wert(2);
            x.deckkraft = std::clamp(wert(3) / 100, 0.0, 1.0);
            x.aufgedeckt = std::clamp(wert(4) / 100, 0.0, 1.0);
            if (const auto *box = qobject_cast<QComboBox *>(m_keyframes->cellWidget(z, 5)))
                x.kurve = static_cast<Kurve>(box->currentIndex());
            k << x;
        }
        std::stable_sort(k.begin(), k.end(), [](const Vorlagenkeyframe &a, const Vorlagenkeyframe &b) { return a.ms < b.ms; });
        return k;
    };
    // Erst nach dem Ereignis: Die Änderung baut die Tabelle neu auf.
    connect(m_keyframes, &QTableWidget::cellChanged, this, [this, lies] {
        if (m_laden)
            return;
        QTimer::singleShot(0, this, [this, k = lies(), vorlage = m_z.kennung, bild = m_bild, index = m_z.auswahl] {
            aendereElementBei(vorlage, bild, index, tr("Stützpunkt"), [k](Vorlagenelement &e) { e.keyframes = k; });
        });
    });
    aussen->addWidget(m_keyframes, 2);
    auto *kk = new QHBoxLayout;
    m_kfPlus = new QPushButton(tr("Stützpunkt dazu"));
    m_kfMinus = new QPushButton(tr("Stützpunkt weg"));
    connect(m_kfPlus, &QPushButton::clicked, this, [this] {
        aendereElement(tr("Stützpunkt"), [](Vorlagenelement &e) {
            Vorlagenkeyframe k = e.keyframes.isEmpty() ? Vorlagenkeyframe() : e.keyframes.last();
            k.ms += 200;
            e.keyframes << k;
        });
    });
    connect(m_kfMinus, &QPushButton::clicked, this, [this] {
        const int zeile = m_keyframes->currentRow();
        aendereElement(tr("Stützpunkt"), [zeile](Vorlagenelement &e) {
            if (!e.keyframes.isEmpty())
                e.keyframes.removeAt(zeile >= 0 && zeile < e.keyframes.size() ? zeile : e.keyframes.size() - 1);
        });
    });
    kk->addWidget(m_kfPlus);
    kk->addWidget(m_kfMinus);
    kk->addStretch(1);
    aussen->addLayout(kk);
    return w;
}

QWidget *VideoEditor::baueLayoutseite()
{
    auto *w = new QWidget;
    auto *aussen = new QVBoxLayout(w);
    m_layoutstand = new QLabel;
    m_layoutstand->setWordWrap(true);
    aussen->addWidget(m_layoutstand);
    const auto erklaert = [aussen](QPushButton *k, const QString &text) {
        auto *e = new QLabel(text);
        e->setWordWrap(true);
        aussen->addSpacing(8);
        aussen->addWidget(k);
        aussen->addWidget(e);
        return e;
    };
    m_mitBaustein = new QPushButton(tr("Als Ganzes verschieben und ergänzen"));
    m_ausElementen = new QPushButton(tr("In einzelne Teile zerlegen"));
    m_ohneLayout = new QPushButton(tr("Zurück zum Auslieferungszustand"));
    m_mitBausteinText = erklaert(m_mitBaustein, tr("Die Einblendung bleibt, wie sie ist; sie lässt sich verschieben und in der Größe ändern, eigene Texte und "
                                                   "Bilder kommen dazu. Dasselbe geschieht, wenn Sie die Einblendung im Bild anklicken."));
    m_ausElementenText = erklaert(m_ausElementen, tr("Danach sind Balken, Name, Verein und die übrigen Teile einzeln zu ändern: Größe, Farbe, Schrift, Inhalt. "
                                                     "Lage und eigene Ergänzungen bleiben, und als Gruppe lässt sich alles weiter gemeinsam verschieben."));
    connect(m_mitBaustein, &QPushButton::clicked, this, [this] {
        beginneLayout(false);
        waehle(0);
    });
    connect(m_ausElementen, &QPushButton::clicked, this, [this] { zerlege(); });
    connect(m_ohneLayout, &QPushButton::clicked, this, [this] { entferneLayout(); });
    aussen->addSpacing(8);
    aussen->addWidget(m_ohneLayout);
    m_ohneLayoutText = new QLabel(tr("Setzt nur diese eine Einblendung zurück. Farben, Schrift und Logo aus dem Reiter „Stil“ bleiben, die anderen Einblendungen auch."));
    m_ohneLayoutText->setWordWrap(true);
    aussen->addWidget(m_ohneLayoutText);
    m_quellkasten = new QGroupBox(tr("Aufbau einer anderen Einblendung hierher kopieren"));
    auto *quelle = new QHBoxLayout(m_quellkasten);
    m_layoutquelle = new QComboBox;
    m_layoutquelle->setAccessibleName(tr("Einblendung, deren Aufbau kopiert wird"));
    auto *nimm = new QPushButton(tr("Kopieren"));
    nimm->setToolTip(tr("Ersetzt den Aufbau dieser Einblendung durch den der gewählten. Sinnvoll zwischen Einblendungen derselben Art,\n"
                        "etwa von „Paar“ nach „Offizielle“ oder von „Ergebnis“ nach „Ausgeschiedene“."));
    connect(nimm, &QPushButton::clicked, this, [this] {
        if (m_layoutquelle->currentIndex() >= 0)
            uebernimmLayoutVon(static_cast<Videobild>(m_layoutquelle->currentData().toInt()));
    });
    quelle->addWidget(m_layoutquelle, 1);
    quelle->addWidget(nimm);
    aussen->addSpacing(8);
    aussen->addWidget(m_quellkasten);
    m_nurEigene << m_layoutquelle << nimm;
    m_nurEigene << m_mitBaustein << m_ausElementen;
    m_nurLayout << m_ohneLayout;

    auto *kasten = new QGroupBox(tr("Abstand der Zeilen in der Liste"));
    m_zeilenkasten = kasten;
    auto *f = new QFormLayout(kasten);
    m_zeileDx = zahl(-2000, 2000, 2);
    m_zeileDy = zahl(-2000, 2000, 2);
    m_umbruchNach = new QSpinBox;
    m_umbruchNach->setRange(0, 99);
    m_umbruchNach->setSpecialValueText(tr("nie"));
    m_umbruchDx = zahl(-2000, 2000, 2);
    m_umbruchDy = zahl(-2000, 2000, 2);
    m_zeilentakt = zahl(0, kVorlageZeilentaktMax, 10, tr(" ms"));
    const auto feld = [this](QDoubleSpinBox *z, double Vorlagenlayout::*m, const QString &schluessel) {
        connect(z, &QDoubleSpinBox::valueChanged, this, [this, m, schluessel](double v) {
            if (!m_laden)
                aendereLayout(tr("Zeilen"), [m, v](Vorlagenlayout &l) { l.*m = v; }, schluessel);
        });
    };
    feld(m_zeileDx, &Vorlagenlayout::zeileDx, QStringLiteral("zdx"));
    feld(m_zeileDy, &Vorlagenlayout::zeileDy, QStringLiteral("zdy"));
    feld(m_umbruchDx, &Vorlagenlayout::umbruchDx, QStringLiteral("udx"));
    feld(m_umbruchDy, &Vorlagenlayout::umbruchDy, QStringLiteral("udy"));
    feld(m_zeilentakt, &Vorlagenlayout::zeilentakt, QStringLiteral("takt"));
    connect(m_umbruchNach, &QSpinBox::valueChanged, this, [this](int v) {
        if (!m_laden)
            aendereLayout(tr("Zeilen"), [v](Vorlagenlayout &l) { l.umbruchNach = v; }, QStringLiteral("un"));
    });
    auto *abstand = new QHBoxLayout;
    abstand->addWidget(m_zeileDx);
    abstand->addWidget(m_zeileDy);
    m_zeileDx->setAccessibleName(tr("Versatz je Zeile nach rechts"));
    m_zeileDy->setAccessibleName(tr("Versatz je Zeile nach unten"));
    f->addRow(tr("Versatz je Zeile (→, ↓):"), abstand);
    f->addRow(tr("Neue Reihe nach:"), m_umbruchNach);
    auto *reihe = new QHBoxLayout;
    reihe->addWidget(m_umbruchDx);
    reihe->addWidget(m_umbruchDy);
    m_umbruchDx->setAccessibleName(tr("Versatz je Reihe nach rechts"));
    m_umbruchDy->setAccessibleName(tr("Versatz je Reihe nach unten"));
    f->addRow(tr("Versatz je Reihe (→, ↓):"), reihe);
    f->addRow(tr("Auftritt versetzt um:"), m_zeilentakt);
    m_vonHinten = new QCheckBox(tr("letzte Zeile zuerst"));
    m_vonHinten->setToolTip(tr("Die letzte Zeile tritt zuerst auf, die erste zuletzt. Für das Podest: Der Sieger kommt am Schluss."));
    connect(m_vonHinten, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereLayout(tr("Reihenfolge"), [an](Vorlagenlayout &l) { l.zeilenVonHinten = an; });
    });
    f->addRow(QString(), m_vonHinten);
    aussen->addWidget(kasten);
    m_nurLayout << kasten;
    aussen->addStretch(1);
    return w;
}

QWidget *VideoEditor::baueStilseite()
{
    auto *w = new QWidget;
    auto *aussen = new QVBoxLayout(w);
    auto *erklaerung = new QLabel(tr("Farben, Schrift und Logo gelten für alle Einblendungen der Vorlage, auch für die mitgelieferten."));
    erklaerung->setWordWrap(true);
    aussen->addWidget(erklaerung);
    auto *kasten = new QWidget;
    auto *f = new QFormLayout(kasten);
    f->setContentsMargins(0, 0, 0, 0);
    aussen->addWidget(kasten);
    aussen->addStretch(1);
    m_nurEigene << kasten;
    const auto farbe = [this, f](const QString &text, QColor Vorlagenstil::*feld, bool alpha = false) {
        auto *k = new QPushButton(tr("Farbe …"));
        k->setAccessibleName(text);
        connect(k, &QPushButton::clicked, this, [this, text, feld, alpha] {
            if (!aktuell())
                return;
            const QColor c = QColorDialog::getColor(aktuell()->stil.*feld, this, text, alpha ? QColorDialog::ShowAlphaChannel : QColorDialog::ColorDialogOptions());
            if (c.isValid())
                aendereStil(text, [feld, c](Vorlagenstil &s) { s.*feld = c; });
        });
        f->addRow(text + QLatin1Char(':'), k);
        m_stilfarben << std::pair(k, feld);
    };
    farbe(tr("Balken links"), &Vorlagenstil::balkenVon);
    farbe(tr("Balken rechts"), &Vorlagenstil::balkenBis);
    farbe(tr("Akzent und Platz 1"), &Vorlagenstil::akzent);
    farbe(tr("Schriftfarbe"), &Vorlagenstil::text);
    farbe(tr("Platz 2"), &Vorlagenstil::silber);
    farbe(tr("Platz 3"), &Vorlagenstil::bronze);
    m_stilInter = new QCheckBox(tr("mitgelieferte Schrift (Inter)"));
    m_stilSchrift = new QFontComboBox;
    m_stilSchrift->setAccessibleName(tr("Schrift der Einblendungen"));
    connect(m_stilInter, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereStil(tr("Schrift"), [an, fam = m_stilSchrift->currentFont().family()](Vorlagenstil &s) { s.schrift = an ? QString() : fam; });
    });
    connect(m_stilSchrift, &QFontComboBox::currentFontChanged, this, [this](const QFont &x) {
        if (!m_laden)
            aendereStil(tr("Schrift"), [fam = x.family()](Vorlagenstil &s) { s.schrift = fam; });
    });
    m_stilSchrift->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_stilSchrift->setMinimumContentsLength(10);
    m_stilSchrift->setMinimumWidth(80);
    m_stilSchrift->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    f->addRow(tr("Schriftart:"), m_stilSchrift);
    f->addRow(QString(), m_stilInter);
    auto *datei = new QPushButton(tr("Schriftdatei laden …"));
    datei->setToolTip(tr("Eine Schrift (TTF, OTF) in die Vorlage aufnehmen. Sie wandert mit der Vorlage und der Veranstaltung;\n"
                         "ob die Lizenz der Schrift das erlaubt, prüfen Sie bitte selbst."));
    connect(datei, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Schriftdatei laden"), QString(), tr("Schriften (*.ttf *.otf)"));
        QString fehler;
        if (!pfad.isEmpty() && !ladeSchrift(pfad, &fehler))
            Systemmeldung::warning(this, tr("Schriftdatei laden"), fehler);
    });
    f->addRow(QString(), datei);
    auto *logo = new QHBoxLayout;
    auto *logoWahl = new QPushButton(tr("Logo …"));
    auto *logoWeg = new QPushButton(tr("Entfernen"));
    m_logoInfo = new QLabel;
    connect(logoWahl, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Logo wählen"), QString(), tr("Bilder (*.png *.jpg *.jpeg *.bmp *.webp)"));
        QString fehler;
        if (!pfad.isEmpty() && !setzeLogo(pfad, &fehler))
            Systemmeldung::warning(this, tr("Logo wählen"), fehler);
    });
    connect(logoWeg, &QPushButton::clicked, this, [this] { aendereStil(tr("Logo"), [](Vorlagenstil &s) { s.logo.clear(); }); });
    logo->addWidget(logoWahl);
    logo->addWidget(logoWeg);
    logo->addStretch(1);
    f->addRow(tr("Logo:"), logo);
    m_logoInfo->setWordWrap(true);
    f->addRow(QString(), m_logoInfo);
    m_ohnePlatte = new QCheckBox(tr("ohne Platte"));
    m_ohnePlatte->setToolTip(tr("Das Logo steht dann direkt auf dem Balken. Sinnvoll bei Logos mit durchsichtigem Hintergrund."));
    connect(m_ohnePlatte, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereStil(tr("Logoplatte"), [an](Vorlagenstil &s) { s.logoplatte = an ? QColor(0, 0, 0, 0) : QColor(255, 255, 255); });
    });
    farbe(tr("Platte unter dem Logo"), &Vorlagenstil::logoplatte);
    f->addRow(QString(), m_ohnePlatte);
    return w;
}

// --- Zustand -------------------------------------------------------------------

const Videovorlage *VideoEditor::aktuell() const
{
    for (const Videovorlage &v : m_z.vorlagen)
        if (v.kennung == m_z.kennung)
            return &v;
    return nullptr;
}

const Videovorlage *VideoEditor::gezeigt() const
{
    if (const Videovorlage *v = aktuell())
        return v;
    return videosatz(m_z.kennung).get(); // bleibt bis zum Programmende geladen
}

const Vorlagenlayout *VideoEditor::layout() const
{
    const Videovorlage *v = aktuell();
    if (!v)
        return nullptr;
    const auto it = v->layouts.constFind(static_cast<int>(m_bild));
    return it == v->layouts.constEnd() ? nullptr : &it.value();
}

Videovorlage *VideoEditor::bearbeitbar(Zustand &z) const
{
    for (Videovorlage &v : z.vorlagen)
        if (v.kennung == z.kennung)
            return &v;
    return nullptr;
}

Vorlagenlayout *VideoEditor::layoutIn(Zustand &z) const
{
    Videovorlage *v = bearbeitbar(z);
    if (!v)
        return nullptr;
    const auto it = v->layouts.find(static_cast<int>(m_bild));
    return it == v->layouts.end() ? nullptr : &it.value();
}

void VideoEditor::aendere(const QString &text, const std::function<void(Zustand &)> &f, const QString &schluessel)
{
    Zustand neu = m_z;
    f(neu);
    if (neu == m_z)
        return;
    if (m_zieht) { // viele Schritte, ein Befehl beim Loslassen
        setzeZustand(neu);
        return;
    }
    // Wer die Auswahl versetzt, meint nur dieses Element.
    if (neu.auswahl != m_z.auswahl && neu.mit == m_z.mit)
        neu.mit.clear();
    m_verlauf->push(new Befehl(this, m_z, neu, text, schluessel.isEmpty() ? QString() : schluessel + QLatin1Char('|') + QString::number(m_z.auswahl)));
}

void VideoEditor::setzeZustand(const Zustand &z)
{
    m_z = z;
    m_bild = z.bild;
    zustandGeaendert();
}

void VideoEditor::zustandGeaendert()
{
    m_zeigerAlt = true;
    m_meldung.clear();
    const Vorlagenlayout *jetzt = layout();
    if (!jetzt || m_z.auswahl >= jetzt->elemente.size())
        m_z.auswahl = -1;
    if (m_z.auswahl < 0)
        m_z.mit.clear();
    m_z.mit.removeIf([&](int i) { return i < 0 || i == m_z.auswahl || i >= jetzt->elemente.size(); });
    if (!m_zieht)
        m_inhaltAlt = true;
    m_sichtbar.clear();
    const Videoszene daten = jetzt && istRandstueck(m_bild) ? randszene(szene(), m_bild) : szene();
    m_zeilenzahl = vorlagenzeilen(daten);
    if (jetzt) {
        const bool logo = !aktuell()->stil.logo.isEmpty() || !m_basis.logoPfad.isEmpty();
        for (int i = 0; i < jetzt->elemente.size(); ++i) {
            const Vorlagenelement &e = jetzt->elemente.at(i);
            bool da = e.art == Elementart::Baustein || (!e.jeZeile && elementGezeigt(e, daten, -1, logo));
            for (int z = 0; e.jeZeile && z < m_zeilenzahl && !da; ++z)
                da = elementGezeigt(e, daten, z, logo);
            if ((e.art == Elementart::Logo && !logo) || (e.art == Elementart::Flagge && !e.jeZeile && daten.flagge.isEmpty()))
                da = false;
            if (da)
                m_sichtbar << i;
        }
    }
    m_laden = true;
    fuelleVorlagen();
    fuelleEinblendungen();
    fuelleElemente();
    m_laden = false;
    ladeEigenschaften();
    const int dauer = std::max(1, static_cast<int>(videouebergangDauer(Videoszene(), szene())));
    {
        const QSignalBlocker sperre(m_zeit);
        const bool steht = m_spielzeit < 0;
        m_zeit->setRange(0, dauer);
        if (steht)
            m_zeit->setValue(dauer);
    }
    m_hinweis->setText(hinweise());
    m_flaeche->update();
}

void VideoEditor::fuelleVorlagen()
{
    m_vorlagenliste->clear();
    auto *aus = new QListWidgetItem(tr("Auslieferungszustand"));
    aus->setData(Qt::UserRole, QString());
    m_vorlagenliste->addItem(aus);
    for (const Videosatz &s : videosaetze()) {
        auto *i = new QListWidgetItem(tr("%1 (mitgeliefert)").arg(s.name));
        i->setData(Qt::UserRole, s.kennung);
        m_vorlagenliste->addItem(i);
        if (s.kennung == m_z.kennung)
            m_vorlagenliste->setCurrentItem(i);
    }
    for (const Videovorlage &v : m_z.vorlagen) {
        auto *i = new QListWidgetItem(v.name.isEmpty() ? tr("Ohne Namen") : v.name);
        i->setData(Qt::UserRole, v.kennung);
        m_vorlagenliste->addItem(i);
        if (v.kennung == m_z.kennung)
            m_vorlagenliste->setCurrentItem(i);
    }
    if (!gezeigt())
        m_vorlagenliste->setCurrentRow(0);
}

void VideoEditor::fuelleEinblendungen()
{
    const Videovorlage *v = gezeigt();
    for (int i = 0; i < m_bilderliste->count(); ++i) {
        QListWidgetItem *e = m_bilderliste->item(i);
        const auto b = static_cast<Videobild>(e->data(Qt::UserRole).toInt());
        e->setText(einblendungsname(b) + (v && v->layouts.contains(static_cast<int>(b)) ? QStringLiteral("  ●") : QString()));
        if (b == m_bild)
            m_bilderliste->setCurrentRow(i);
    }
}

void VideoEditor::fuelleElemente()
{
    const Vorlagenlayout *l = layout();
    const int n = l ? static_cast<int>(l->elemente.size()) : 0;
    // Nicht neu aufbauen, was schon dasteht: Die Liste meldet gerade vielleicht selbst eine Auswahl.
    while (m_elementliste->count() > n)
        delete m_elementliste->takeItem(m_elementliste->count() - 1);
    while (m_elementliste->count() < n)
        m_elementliste->addItem(QString());
    const QList<int> gewaehlt = gewaehlte();
    for (int zeile = 0; zeile < n; ++zeile) {
        const int i = n - 1 - zeile;
        const Vorlagenelement &e = l->elemente.at(i);
        QString name = e.name.isEmpty() ? elementartName(e.art) : e.name;
        if (e.art == Elementart::Text && e.name.isEmpty())
            name = tr("Text %1").arg(mitKlarnamen(e.text, m_bild));
        if (e.jeZeile)
            name += tr(" (je Zeile)");
        const bool da = istZuSehen(i);
        QListWidgetItem *eintrag = m_elementliste->item(zeile);
        eintrag->setText(name);
        eintrag->setData(Qt::UserRole, i);
        eintrag->setForeground(palette().brush(da ? QPalette::Active : QPalette::Disabled, QPalette::Text));
        eintrag->setToolTip(da ? QString() : tr("Mit diesen Beispieldaten nicht zu sehen; erscheint auf Sendung, wenn es passt (etwa mit Flagge oder Logo)."));
        if (i == m_z.auswahl && m_elementliste->currentItem() != eintrag)
            m_elementliste->setCurrentItem(eintrag, QItemSelectionModel::NoUpdate);
        if (eintrag->isSelected() != gewaehlt.contains(i))
            eintrag->setSelected(gewaehlt.contains(i));
    }
}

void VideoEditor::ladeEigenschaften()
{
    m_laden = true;
    const Videovorlage *v = aktuell();
    const Vorlagenlayout *l = layout();
    const Vorlagenelement *e = l && m_z.auswahl >= 0 && m_z.auswahl < l->elemente.size() ? &l->elemente.at(m_z.auswahl) : nullptr;
    for (QWidget *w : m_nurEigene)
        w->setEnabled(v != nullptr);
    m_kopie->setEnabled(gezeigt() != nullptr);
    const bool satz = !v && gezeigt();
    for (QWidget *w : m_nurLayout)
        w->setEnabled(l != nullptr);
    for (QWidget *w : m_nurElement)
        w->setEnabled(e != nullptr);
    m_mitBaustein->setVisible(!l && !istRandstueck(m_bild)); // Tafel und Uhr gibt es nicht als Baustein
    m_mitBausteinText->setVisible(!l && !istRandstueck(m_bild));
    m_ausElementen->setVisible(!l || l->hatBaustein());
    m_ausElementenText->setVisible(!l || l->hatBaustein());
    m_ohneLayout->setVisible(l != nullptr);
    m_ohneLayoutText->setVisible(l != nullptr);
    m_zeilenkasten->setVisible(l && m_zeilenzahl > 0 && std::any_of(l->elemente.begin(), l->elemente.end(), [](const Vorlagenelement &x) { return x.jeZeile; }));
    m_einfuegen->setEnabled(l != nullptr && m_ablage.has_value());
    m_rand->setEnabled(!istRandstueck(m_bild));
    m_layoutquelle->clear();
    if (v)
        for (auto it = v->layouts.constBegin(); it != v->layouts.constEnd(); ++it) {
            const auto b = static_cast<Videobild>(it.key());
            // Randstücke und Einblendungen tauschen nicht: Die einen haben keinen Baustein, die anderen andere Platzhalter.
            if (b != m_bild && istRandstueck(b) == istRandstueck(m_bild))
                m_layoutquelle->addItem(einblendungsname(b), it.key());
        }
    m_quellkasten->setVisible(m_layoutquelle->count() > 0);
    const QString fest = satz ? tr("Ein mitgelieferter Satz lässt sich nicht ändern. „Kopieren“ legt eine eigene Vorlage daraus an.") : QString();
    m_layoutstand->setText(satz ? fest : !v  ? tr("Der Auslieferungszustand lässt sich nicht ändern. „Neu“ legt eine Vorlage an, die genauso aussieht.")
                           : l ? tr("„%1“ ist in dieser Vorlage angepasst.").arg(einblendungsname(m_bild))
                               : tr("„%1“ sieht aus wie im Auslieferungszustand, mit den Farben und der Schrift des Stils.").arg(einblendungsname(m_bild)));
    const bool mehrere = !m_z.mit.isEmpty();
    m_keinElement->setVisible(!e || mehrere || e->art == Elementart::Baustein);
    m_keinElement->setText(satz ? fest : !v ? tr("Der Auslieferungszustand lässt sich nicht ändern. „Neu“ legt eine Vorlage an, die genauso aussieht.")
                           : mehrere ? tr("%n Teile sind gemeinsam gewählt. Im Bild lassen sie sich zusammen verschieben und in der Größe ändern, "
                                          "im Reiter „Bewegung“ zusammen bewegen.\n\nUm Text, Farbe oder Schrift eines Teils zu ändern, "
                                          "klicken Sie dieses Teil im Bild noch einmal an oder wählen es links in der Liste.", nullptr, static_cast<int>(m_z.mit.size()) + 1)
                           : e ? tr("Das ist die mitgelieferte Einblendung als Ganzes. Name, Verein, Balken und Schriftgrößen lassen sich einzeln ändern, "
                                    "sobald sie zerlegt ist: Knopf über dem Bild.\n")
                           : tr("Nichts gewählt. Klicken Sie im Bild auf das, was Sie ändern möchten.\n\n"
                                "Farben, Schrift und Logo aller Einblendungen stehen im Reiter „Stil“."));
    m_elementkasten->setVisible(e != nullptr && !mehrere);

    // Platzhalter passend zur Einblendung
    const bool mitZeilen = vorlagenzeilen(szene()) > 0;
    m_platzhalter->clear();
    m_platzhalter->addItem(tr("Angabe aus dem Turnier einsetzen …"));
    m_bedingungFeld->clear();
    // Tafel und kleine Uhr füllen ihre Platzhalter aus dem Tanz und der Runde am Rand.
    const Videoszene bsp = istRandstueck(m_bild) && layout() ? randszene(szene(), m_bild) : szene();
    for (const Platzhalter &p : vorlagenPlatzhalter(mitZeilen)) {
        const QString jetzt = fuellePlatzhalter(QLatin1Char('{') + p.name + QLatin1Char('}'), bsp, mitZeilen ? 0 : -1);
        const QString klar = platzhalterKlarname(p.name, m_bild);
        m_platzhalter->addItem(klar + (jetzt.isEmpty() ? QStringLiteral("  – %1").arg(p.beschreibung) : tr("  – hier: %1").arg(jetzt)), p.name);
        m_platzhalter->setItemData(m_platzhalter->count() - 1, p.beschreibung, Qt::ToolTipRole);
        m_bedingungFeld->addItem(klar, p.name);
    }
    m_bedingungFeld->addItem(tr("Flagge"), QStringLiteral("flagge"));
    m_bedingungFeld->addItem(tr("Flaggen in der Liste"), QStringLiteral("flaggen"));
    m_bedingungFeld->addItem(tr("Plätze in der Liste"), QStringLiteral("plaetze"));
    m_bedingungFeld->addItem(tr("Zeile hervorgehoben"), QStringLiteral("hervor"));
    m_bedingungFeld->addItem(tr("jede zweite Zeile"), QStringLiteral("gerade"));
    m_bedingungFeld->addItem(tr("Logo vorhanden"), QStringLiteral("logo"));
    // Mehrere Platzhalter mit Komma kommen aus den mitgelieferten Layouts oder aus einer Datei.
    if (e && !e->bedingungFeld.isEmpty() && m_bedingungFeld->findData(e->bedingungFeld) < 0)
        m_bedingungFeld->addItem(e->bedingungFeld, e->bedingungFeld);

    if (e) {
        const bool baustein = e->art == Elementart::Baustein;
        m_name->setText(e->name);
        const QRectF lage = baustein ? rahmenVon(m_z.auswahl) : gezeigtesFeld(m_z.auswahl);
        m_x->setValue(lage.x());
        m_y->setValue(lage.y());
        m_b->setValue(lage.width());
        m_h->setValue(lage.height());
        m_h->setEnabled(!baustein);
        m_deckkraft->setValue(static_cast<int>(std::lround(e->deckkraft * 100)));
        m_farbe->setze(e->farbe);
        m_farbeBis->setze(e->farbeBis);
        m_farbeBis->setEnabled(e->verlauf);
        m_senkrecht->setEnabled(e->verlauf);
        m_mitVerlauf->setChecked(e->verlauf);
        m_senkrecht->setChecked(e->verlaufSenkrecht);
        m_radius->setValue(e->radius);
        m_mindestbreite->setValue(e->mindestbreite);
        if (ohneKlarnamen(m_text->text(), m_bild) != e->text) // die Schreibmarke bleibt sonst beim Tippen nicht stehen
            m_text->setText(mitKlarnamen(e->text, m_bild));
        m_stilschrift->setChecked(e->schrift.isEmpty());
        // Gezeigt wird immer die Schrift, die gilt; eine andere zu wählen löst den Haken.
        m_schrift->setCurrentFont(QFont(!e->schrift.isEmpty() ? e->schrift : !v->stil.schrift.isEmpty() ? v->stil.schrift : QStringLiteral("Inter")));
        m_groesse->setValue(e->groesse);
        m_kleinste->setValue(e->kleinste);
        m_fett->setChecked(e->fett);
        m_kursiv->setChecked(e->kursiv);
        m_versalien->setChecked(e->versalien);
        m_zweizeilig->setChecked(e->zweizeilig);
        m_spaltenbreite->setValue(e->spaltenbreite);
        m_ausrichtung->setCurrentIndex(e->ausrichtung);
        m_textfarbe->setze(e->textfarbe);
        m_einpassen->setCurrentIndex(static_cast<int>(e->einpassen));
        m_bedingung->setCurrentIndex(static_cast<int>(e->bedingung));
        m_bedingungFeld->setCurrentIndex(std::max(0, m_bedingungFeld->findData(e->bedingungFeld)));
        m_bedingungFeld->setEnabled(e->bedingung != Zeigebedingung::Immer);
        m_jeZeile->setChecked(e->jeZeile);
        m_jeZeile->setEnabled(mitZeilen || e->jeZeile); // ein gesetzter Haken lässt sich immer lösen
        m_nachZeilen->setChecked(e->nachZeilen);
        m_nachZeilen->setEnabled((mitZeilen || e->nachZeilen) && !e->jeZeile);
        for (QWidget *w : m_fuerFlaeche)
            w->setVisible(e->art == Elementart::Flaeche);
        for (QWidget *w : m_fuerText)
            w->setVisible(e->art == Elementart::Text);
        for (QWidget *w : m_fuerBild)
            w->setVisible(e->art == Elementart::Bild);
        const bool klammern = e->art == Elementart::Text && e->text.contains(QLatin1Char('{'));
        m_textZeigt->setVisible(klammern);
        if (klammern)
            m_textZeigt->setText(tr("Das Programm setzt hier ein: %1").arg(fuellePlatzhalter(e->text, bsp, mitZeilen ? 0 : -1)));
        for (QWidget *w : m_nichtBaustein)
            w->setVisible(!baustein);
        if (!m_mehr->isChecked())
            for (QWidget *w : m_fuerMehr)
                w->setVisible(false);
        // Bewegung
        m_bewegung->setCurrentIndex(static_cast<int>(e->bewegung));
        m_bewegung->setEnabled(!baustein);
        const bool einfach = !baustein && e->bewegung != Bewegungsart::Keine && e->bewegung != Bewegungsart::Frei;
        const bool frei = !baustein && e->bewegung == Bewegungsart::Frei;
        m_richtung->setCurrentIndex(static_cast<int>(e->richtung));
        m_richtung->setEnabled(!baustein && (e->bewegung == Bewegungsart::Wischen || e->bewegung == Bewegungsart::Schieben || frei));
        m_verzoegerung->setValue(e->verzoegerung);
        m_dauer->setValue(e->dauer);
        m_verzoegerung->setEnabled(einfach);
        m_dauer->setEnabled(einfach);
        m_frei->setEnabled(einfach);
        m_keyframes->setEnabled(frei);
        for (QWidget *w : std::initializer_list<QWidget *>{m_keyframes, m_kfPlus, m_kfMinus})
            w->setVisible(frei && !mehrere);
        m_frei->setVisible(!mehrere);
        m_kfPlus->setEnabled(frei);
        m_kfMinus->setEnabled(frei);
        const QList<Vorlagenkeyframe> k = baustein ? QList<Vorlagenkeyframe>() : bewegungAlsKeyframes(*e);
        m_keyframes->setRowCount(static_cast<int>(k.size()));
        for (int z = 0; z < k.size(); ++z) {
            const double werte[] = {k.at(z).ms, k.at(z).dx, k.at(z).dy, k.at(z).deckkraft * 100, k.at(z).aufgedeckt * 100};
            for (int s = 0; s < 5; ++s)
                m_keyframes->setItem(z, s, new QTableWidgetItem(QLocale().toString(werte[s], 'f', 0)));
            auto *weg = new QComboBox;
            weg->addItems({tr("gleichmäßig"), tr("bremst ab"), tr("beschleunigt"), tr("weich")});
            weg->setCurrentIndex(static_cast<int>(k.at(z).kurve));
            connect(weg, &QComboBox::activated, this, [this, z](int i) {
                QTimer::singleShot(0, this, [this, z, i, vorlage = m_z.kennung, bild = m_bild, index = m_z.auswahl] { // die Änderung löscht dieses Auswahlfeld
                    aendereElementBei(vorlage, bild, index, tr("Stützpunkt"), [z, i](Vorlagenelement &el) {
                        if (z < el.keyframes.size())
                            el.keyframes[z].kurve = static_cast<Kurve>(i);
                    });
                });
            });
            m_keyframes->setCellWidget(z, 5, weg);
        }
    } else {
        m_keyframes->setRowCount(0);
        for (QWidget *w : std::initializer_list<QWidget *>{m_keyframes, m_kfPlus, m_kfMinus})
            w->setVisible(false);
    }
    // Layout
    if (l) {
        m_zeileDx->setValue(l->zeileDx);
        m_zeileDy->setValue(l->zeileDy);
        m_umbruchNach->setValue(l->umbruchNach);
        m_umbruchDx->setValue(l->umbruchDx);
        m_umbruchDy->setValue(l->umbruchDy);
        m_zeilentakt->setValue(l->zeilentakt);
        m_vonHinten->setChecked(l->zeilenVonHinten);
    }
    // Stil
    const Vorlagenstil stil = v ? v->stil : Vorlagenstil();
    for (const auto &[knopf, feld] : m_stilfarben)
        knopf->setIcon(farbmuster(stil.*feld));
    m_stilInter->setChecked(stil.schrift.isEmpty());
    m_stilSchrift->setCurrentFont(QFont(stil.schrift.isEmpty() ? QStringLiteral("Inter") : stil.schrift));
    m_ohnePlatte->setChecked(stil.logoplatte.alpha() == 0);
    const QImage logo = stil.logo.isEmpty() ? QImage() : vorlagenbild(stil.logo, aktuell());
    ladeAnleitung();
    m_logoInfo->setText(stil.logo.isEmpty() ? (m_basis.logoPfad.isEmpty() ? tr("noch keines") : tr("das aus dem Fenster „Videoausgabe“")) : tr("eigenes, %1 × %2 Bildpunkte").arg(logo.width()).arg(logo.height()));
    m_laden = false;
}

// --- Bedienung -----------------------------------------------------------------

void VideoEditor::zeigeEinblendung(Videobild b)
{
    if (b == Videobild::Nichts || b == m_bild)
        return;
    m_bild = b;
    m_z.bild = b;
    m_z.auswahl = -1;
    m_z.mit.clear();
    m_spielzeit = -1;
    m_takt->stop();
    zustandGeaendert();
}

void VideoEditor::zeigeVorlage(const QString &kennung)
{
    if (kennung == m_z.kennung)
        return;
    m_z.kennung = kennung;
    if (!gezeigt())
        m_z.kennung.clear();
    m_z.auswahl = -1;
    zustandGeaendert();
}

QString VideoEditor::eindeutigerName(const QString &basis) const
{
    return freierVorlagenname(basis, m_z.vorlagen);
}

void VideoEditor::neueVorlage(const QString &name)
{
    aendere(tr("Neue Vorlage"), [this, name](Zustand &z) {
        Videovorlage v;
        v.kennung = neueVorlagenkennung();
        v.name = eindeutigerName(name.isEmpty() ? tr("Eigene Vorlage") : name);
        // Beginnt mit den Farben, die im Steuerfenster eingestellt sind.
        v.stil.balkenVon = m_basis.balkenVon;
        v.stil.balkenBis = m_basis.balkenBis;
        v.stil.akzent = m_basis.akzent;
        v.stil.text = m_basis.text;
        z.vorlagen << v;
        z.kennung = v.kennung;
        z.auswahl = -1;
    });
}

void VideoEditor::kopiereVorlage()
{
    if (!gezeigt())
        return;
    aendere(tr("Vorlage kopieren"), [this](Zustand &z) {
        Videovorlage v = *gezeigt();
        v.kennung = neueVorlagenkennung();
        v.name = eindeutigerName(tr("%1 (Kopie)").arg(v.name));
        z.vorlagen << v;
        z.kennung = v.kennung;
        z.auswahl = -1;
    });
}

void VideoEditor::loescheVorlage()
{
    if (!aktuell())
        return;
    aendere(tr("Vorlage löschen"), [](Zustand &z) {
        z.vorlagen.erase(std::remove_if(z.vorlagen.begin(), z.vorlagen.end(), [&z](const Videovorlage &v) { return v.kennung == z.kennung; }),
                         z.vorlagen.end());
        z.kennung.clear();
        z.auswahl = -1;
    });
}

void VideoEditor::benenneUm(const QString &name)
{
    aendere(tr("Vorlage umbenennen"), [this, name](Zustand &z) {
        if (Videovorlage *v = bearbeitbar(z))
            v->name = name;
    });
}

bool VideoEditor::ladeDatei(const QString &pfad, QString *fehler)
{
    Videovorlage v;
    if (!ladeVideovorlage(pfad, v, fehler))
        return false;
    nimmVorlageAuf(v, tr("Geladene Vorlage"));
    return true;
}

void VideoEditor::nimmVorlageAuf(Videovorlage v, const QString &ersatzname)
{
    meldeVorlageAn(v);
    v.kennung = neueVorlagenkennung();
    v.name = eindeutigerName(v.name.isEmpty() ? ersatzname : v.name);
    aendere(tr("Vorlage laden"), [&v](Zustand &z) {
        z.vorlagen << v;
        z.kennung = v.kennung;
        z.auswahl = -1;
    });
}

void VideoEditor::leseOrdner(const QString &ordner)
{
    Grafikordnerdialog d(ordner, this);
    if (d.leer()) {
        Systemmeldung::warning(this, tr("Grafiken aus Ordner"), tr("In diesem Ordner liegen keine PNG- oder JPEG-Bilder."));
        return;
    }
    if (d.exec() != QDialog::Accepted)
        return;
    Videovorlage v;
    QString fehler;
    QStringList uebernommen;
    if (!d.baue(v, &uebernommen, &fehler)) {
        Systemmeldung::warning(this, tr("Grafiken aus Ordner"), fehler);
        return;
    }
    nimmVorlageAuf(v, QFileInfo(ordner).fileName());
    if (!uebernommen.isEmpty()) {
        m_meldung = tr("Im Ordner fehlen: %1. Dort steht noch das Bild des mitgelieferten Satzes.").arg(uebernommen.join(QStringLiteral(", ")));
        m_hinweis->setText(hinweise());
    }
}

bool VideoEditor::speichereDatei(const QString &pfad, QString *fehler) const
{
    const Videovorlage *v = aktuell();
    if (!v) {
        if (fehler)
            *fehler = tr("Der Auslieferungszustand ist keine Vorlage; zuerst mit „Neu“ eine anlegen.");
        return false;
    }
    return speichereVideovorlage(*v, pfad, fehler);
}

void VideoEditor::beginneLayout(bool ausElementen)
{
    aendere(tr("Eigenes Layout"), [this, ausElementen](Zustand &z) {
        if (Videovorlage *v = bearbeitbar(z)) {
            v->layouts.insert(static_cast<int>(m_bild), ausElementen || istRandstueck(m_bild) ? elementlayout(m_bild) : bausteinlayout());
            z.auswahl = -1;
        }
    });
}

void VideoEditor::entferneLayout()
{
    aendere(tr("Layout entfernen"), [this](Zustand &z) {
        if (Videovorlage *v = bearbeitbar(z)) {
            v->layouts.remove(static_cast<int>(m_bild));
            z.auswahl = -1;
        }
    });
}

void VideoEditor::fuegeEin(Elementart art)
{
    aendere(tr("Element hinzufügen"), [this, art](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || (art == Elementart::Baustein && (l->hatBaustein() || istRandstueck(m_bild))))
            return;
        Vorlagenelement e = neuesElement(art);
        if (art == Elementart::Baustein) { // gehört nach hinten
            l->elemente.prepend(e);
            z.auswahl = 0;
            return;
        }
        l->elemente << e;
        z.auswahl = static_cast<int>(l->elemente.size()) - 1;
    });
}

bool VideoEditor::fuegeBildEin(const QString &pfad, QString *fehler)
{
    bool ok = false;
    aendere(tr("Bild hinzufügen"), [&](Zustand &z) {
        Videovorlage *v = bearbeitbar(z);
        Vorlagenlayout *l = layoutIn(z);
        if (!v || !l)
            return;
        const QString k = nimmBildAuf(*v, pfad, fehler);
        if (k.isEmpty())
            return;
        Vorlagenelement e = neuesElement(Elementart::Bild);
        e.bild = k;
        e.name = QFileInfo(pfad).completeBaseName();
        // Im eigenen Seitenverhältnis, höchstens ein Drittel der Bildbreite.
        const QImage bild = vorlagenbild(k, v);
        const double b = std::min(640.0, static_cast<double>(bild.width()));
        e.feld = QRectF(1824 - b, 64, b, std::max(8.0, b * bild.height() / std::max(1, bild.width())));
        l->elemente << e;
        z.auswahl = static_cast<int>(l->elemente.size()) - 1;
        ok = true;
    });
    return ok;
}

void VideoEditor::loescheAuswahl()
{
    aendere(tr("Element entfernen"), [this](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || z.auswahl < 0 || z.auswahl >= l->elemente.size())
            return;
        QList<int> weg = mitFassungen(*l, gewaehlte());
        std::sort(weg.begin(), weg.end(), std::greater<>());
        for (const int i : weg)
            l->elemente.removeAt(i);
        z.auswahl = -1;
        z.mit.clear();
    });
}

void VideoEditor::dupliziere()
{
    aendere(tr("Element duplizieren"), [this](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || z.auswahl < 0 || z.auswahl >= l->elemente.size())
            return;
        // Mehrere hintereinander über das oberste Original, als eigene Gruppe.
        const QList<int> welche = gewaehlte();
        QList<Vorlagenelement> neu;
        const QString gruppe = welche.size() > 1 ? neueVorlagenkennung() : QString();
        for (const int i : welche) {
            Vorlagenelement e = l->elemente.at(i);
            if (e.art == Elementart::Baustein)
                continue;
            if (gruppe.isEmpty() && !e.folgt.isEmpty()) { // allein: so breit und dort, wo es zu sehen war
                e.feld = gezeigtesFeld(i);
                e.mindestbreite = 0;
                e.folgt.clear();
            } else if (!e.folgt.isEmpty()) {
                e.folgt += QLatin1Char('+') + gruppe;
            }
            e.feld.translate(24, 24);
            e.gruppe = gruppe;
            if (!gruppe.isEmpty() && !e.fassung.isEmpty())
                e.fassung += QLatin1Char('+') + gruppe;
            else
                e.fassung.clear();
            if (!e.name.isEmpty())
                e.name = tr("%1 (Kopie)").arg(e.name);
            neu << e;
        }
        if (neu.isEmpty())
            return;
        const int stelle = welche.last() + 1;
        for (int i = 0; i < neu.size(); ++i)
            l->elemente.insert(stelle + i, neu.at(i));
        z.auswahl = stelle;
        z.mit.clear();
        for (int i = 1; i < neu.size(); ++i)
            z.mit << stelle + i;
    });
}

void VideoEditor::kopiere()
{
    const Vorlagenlayout *l = layout();
    const Videovorlage *v = aktuell();
    if (!l || !v || m_z.auswahl < 0 || m_z.auswahl >= l->elemente.size())
        return;
    m_ablage = l->elemente.at(m_z.auswahl);
    m_ablage->gruppe.clear(); // allein unterwegs
    m_ablage->fassung.clear();
    if (!m_ablage->folgt.isEmpty()) {
        m_ablage->feld = gezeigtesFeld(m_z.auswahl);
        m_ablage->mindestbreite = 0;
        m_ablage->folgt.clear();
    }
    m_ablageBild.reset();
    for (const Vorlagenbild &b : v->bilder)
        if (m_ablage->art == Elementart::Bild && b.kennung == m_ablage->bild)
            m_ablageBild = b;
    m_ablageSchrift.reset();
    if (m_ablage->art == Elementart::Text && !m_ablage->schrift.isEmpty())
        for (const Vorlagenschrift &x : v->schriften)
            if (vorlagenschriftFamilien(x).contains(m_ablage->schrift, Qt::CaseInsensitive))
                m_ablageSchrift = x;
    ladeEigenschaften(); // „Einfügen“ wird bedienbar
}

void VideoEditor::fuegeKopieEin()
{
    if (!m_ablage)
        return;
    aendere(tr("Element einfügen"), [this](Zustand &z) {
        Videovorlage *v = bearbeitbar(z);
        Vorlagenlayout *l = layoutIn(z);
        if (!v || !l)
            return;
        Vorlagenelement e = *m_ablage;
        if (vorlagenzeilen(szene()) == 0) // hier gibt es keine Zeilen: Das Element bliebe unsichtbar
            e.jeZeile = e.nachZeilen = false;
        if (e.art == Elementart::Baustein) {
            if (l->hatBaustein() || istRandstueck(m_bild))
                return;
            l->elemente.prepend(e);
            z.auswahl = 0;
            return;
        }
        // Das Bild reist mit, wenn die Zielvorlage es nicht kennt.
        if (m_ablageBild && std::none_of(v->bilder.begin(), v->bilder.end(), [this](const Vorlagenbild &b) { return b.kennung == m_ablageBild->kennung; }))
            v->bilder << *m_ablageBild;
        if (m_ablageSchrift && std::none_of(v->schriften.begin(), v->schriften.end(), [this](const Vorlagenschrift &x) { return x.daten == m_ablageSchrift->daten; }))
            v->schriften << *m_ablageSchrift;
        // Liegt an derselben Stelle schon das gleiche Element, rückt die Kopie ein Stück weiter.
        while (std::any_of(l->elemente.begin(), l->elemente.end(), [&e](const Vorlagenelement &x) { return x.feld == e.feld && x.art == e.art; }))
            e.feld.translate(24, 24);
        l->elemente << e;
        z.auswahl = static_cast<int>(l->elemente.size()) - 1;
    });
}

void VideoEditor::uebernimmLayoutVon(Videobild quelle)
{
    if (quelle == m_bild || istRandstueck(quelle) != istRandstueck(m_bild))
        return;
    aendere(tr("Layout übernehmen"), [this, quelle](Zustand &z) {
        Videovorlage *v = bearbeitbar(z);
        if (!v || !v->layouts.contains(static_cast<int>(quelle)))
            return;
        Vorlagenlayout l = v->layouts.value(static_cast<int>(quelle));
        if (vorlagenzeilen(szene()) == 0) // Elemente „je Zeile“ blieben hier unsichtbar
            for (Vorlagenelement &e : l.elemente)
                e.jeZeile = e.nachZeilen = false;
        v->layouts.insert(static_cast<int>(m_bild), l);
        z.auswahl = -1;
    });
}

void VideoEditor::setzeBeispielzeilen(int zeilen)
{
    m_beispielzeilen->setValue(zeilen);
}

void VideoEditor::zeigeRandstuecke(bool an)
{
    m_rand->setChecked(an);
}

void VideoEditor::ebene(int richtung)
{
    aendere(tr("Ebene"), [this, richtung](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        const int ziel = z.auswahl + (richtung > 0 ? 1 : -1);
        if (!l || z.auswahl < 0 || z.auswahl >= l->elemente.size() || ziel < 0 || ziel >= l->elemente.size())
            return;
        l->elemente.swapItemsAt(z.auswahl, ziel);
        z.auswahl = ziel;
    });
}

void VideoEditor::waehle(int index)
{
    const Vorlagenlayout *l = layout();
    const int neu = l && index >= 0 && index < l->elemente.size() ? index : -1;
    waehleMehrere(neu < 0 ? QList<int>() : QList<int>{neu}, neu);
}

void VideoEditor::waehleMehrere(const QList<int> &indizes, int haupt)
{
    QSet<int> alle;
    if (const Vorlagenlayout *l = layout())
        for (const int i : indizes)
            if (i >= 0 && i < l->elemente.size())
                alle << i;
    const int erstes = alle.isEmpty() ? -1 : alle.contains(haupt) ? haupt : *std::min_element(alle.begin(), alle.end());
    alle.remove(erstes);
    if (erstes == m_z.auswahl && alle == m_z.mit)
        return;
    m_z.auswahl = erstes; // die Auswahl ist kein Schritt zum Rückgängigmachen
    m_z.mit = alle;
    zustandGeaendert();
    // Wer etwas anklickt, will seine Eigenschaften sehen; die Bewegung bleibt offen, wenn sie es war.
    if (erstes >= 0 && m_reiter->currentIndex() != kReiterBewegung)
        m_reiter->setCurrentIndex(kReiterElement);
}

QList<int> VideoEditor::gewaehlte() const
{
    QList<int> l(m_z.mit.begin(), m_z.mit.end());
    if (m_z.auswahl >= 0)
        l << m_z.auswahl;
    std::sort(l.begin(), l.end());
    return l;
}

QList<int> VideoEditor::gruppeVon(int index) const
{
    const Vorlagenlayout *l = layout();
    if (!l || index < 0 || index >= l->elemente.size())
        return {};
    const QString g = l->elemente.at(index).gruppe;
    if (g.isEmpty())
        return {index};
    QList<int> alle;
    for (int i = 0; i < l->elemente.size(); ++i)
        if (l->elemente.at(i).gruppe == g)
            alle << i;
    return alle;
}

void VideoEditor::gruppiere()
{
    if (m_z.mit.isEmpty())
        return;
    aendere(tr("Gruppieren"), [this, welche = gewaehlte(), g = neueVorlagenkennung()](Zustand &z) {
        if (Vorlagenlayout *l = layoutIn(z))
            for (const int i : welche)
                if (l->elemente.at(i).art != Elementart::Baustein)
                    l->elemente[i].gruppe = g;
    });
}

void VideoEditor::loeseGruppe()
{
    aendere(tr("Gruppierung aufheben"), [this, welche = gewaehlte()](Zustand &z) {
        if (Vorlagenlayout *l = layoutIn(z))
            for (const int i : welche)
                l->elemente[i].gruppe.clear();
    });
}

bool VideoEditor::istZuSehen(int index) const { return m_sichtbar.contains(index); }

bool VideoEditor::proportional() const
{
    const Vorlagenlayout *l = layout();
    return l && m_z.auswahl >= 0 && (!m_z.mit.isEmpty() || l->elemente.at(m_z.auswahl).art == Elementart::Baustein);
}

bool VideoEditor::istBild() const
{
    const Vorlagenlayout *l = layout();
    return l && m_z.auswahl >= 0 && l->elemente.at(m_z.auswahl).art == Elementart::Bild;
}

QRectF VideoEditor::bausteinInhalt() const
{
    if (!m_inhaltAlt)
        return m_inhalt;
    m_inhaltAlt = false;
    m_inhalt = QRectF(0, 0, kRasterB, kRasterH);
    auto nurStil = std::make_shared<Videovorlage>(aktuell() ? *aktuell() : Videovorlage());
    nurStil->layouts.clear();
    QImage b(640, 360, QImage::Format_ARGB32_Premultiplied);
    b.fill(Qt::transparent);
    QPainter p(&b);
    Videogestaltung g = m_basis;
    g.hintergrund = Videohintergrund::Durchsichtig;
    zeichneVideoszene(p, b.rect(), mitVorlage(videoBeispielszene(m_bild, m_lang && m_lang->isChecked(), m_beispielzeilen ? m_beispielzeilen->value() : 0), nurStil), g);
    p.end();
    int x0 = b.width(), y0 = b.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < b.height(); ++y) {
        const auto *z = reinterpret_cast<const QRgb *>(b.constScanLine(y));
        for (int x = 0; x < b.width(); ++x)
            if (qAlpha(z[x])) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
    }
    if (x1 >= x0)
        m_inhalt = QRectF(x0 * 3, y0 * 3, (x1 - x0 + 1) * 3, (y1 - y0 + 1) * 3);
    return m_inhalt;
}

QRectF VideoEditor::rahmenVon(int index) const
{
    const Vorlagenlayout *l = layout();
    if (!l || index < 0 || index >= l->elemente.size())
        return {};
    const Vorlagenelement &e = l->elemente.at(index);
    if (e.art == Elementart::Baustein) {
        const QRectF i = bausteinInhalt();
        const double k = e.feld.width() / kRasterB;
        return QRectF(e.feld.topLeft() + i.topLeft() * k, i.size() * k);
    }
    if (e.nachZeilen)
        return gezeigtesFeld(index).translated(vorlagenversatz(*l, m_zeilenzahl));
    const QRectF feld = gezeigtesFeld(index);
    QRectF r = feld;
    for (int z = 1; e.jeZeile && z < m_zeilenzahl; ++z)
        r |= feld.translated(vorlagenversatz(*l, z));
    return r;
}

QRectF VideoEditor::gezeigtesFeld(int index) const
{
    const Vorlagenlayout *l = layout();
    if (!l || index < 0 || index >= l->elemente.size())
        return {};
    return gezeichnetesFeld(istRandstueck(m_bild) ? randszene(szene(), m_bild) : szene(), *l, l->elemente.at(index), m_basis);
}

QRectF VideoEditor::rahmen() const
{
    const Vorlagenlayout *l = layout();
    if (!l || m_z.auswahl < 0)
        return {};
    // Ein einzelnes Element „je Zeile“ zeigt sein Feld in der ersten Zeile, nur das lässt sich ziehen.
    if (m_z.mit.isEmpty())
        return l->elemente.at(m_z.auswahl).jeZeile ? gezeigtesFeld(m_z.auswahl) : rahmenVon(m_z.auswahl);
    QRectF r;
    for (const int i : gewaehlte())
        if (istZuSehen(i))
            r |= rahmenVon(i);
    return r.isEmpty() ? l->elemente.at(m_z.auswahl).feld : r;
}

// Bildet den Rahmen `von` auf `nach` ab, Schrift und Zeilenabstand gehen im selben Maß mit.
void VideoEditor::rahmeUm(Zustand &, Vorlagenlayout &l, const QList<int> &welche, const QRectF &von, const QRectF &nach)
{
    const double k = von.width() > 0 ? nach.width() / von.width() : 1;
    const bool gleich = std::abs(k - 1) < 1e-6;
    bool zeilen = false;
    for (const int i : welche) {
        Vorlagenelement &e = l.elemente[i];
        zeilen = zeilen || e.jeZeile;
        if (gleich) {
            e.feld.translate(nach.topLeft() - von.topLeft());
            continue;
        }
        e.feld = QRectF(nach.topLeft() + (e.feld.topLeft() - von.topLeft()) * k, e.feld.size() * k);
        e.groesse = std::max(8.0, std::round(e.groesse * k));
        e.kleinste = std::clamp(std::round(e.kleinste * k), 8.0, e.groesse);
        e.radius *= k;
        e.mindestbreite *= k;
        e.spaltenbreite *= k;
        for (Vorlagenkeyframe &x : e.keyframes) {
            x.dx *= k;
            x.dy *= k;
        }
    }
    if (zeilen && !gleich) {
        l.zeileDx *= k;
        l.zeileDy *= k;
        l.umbruchDx *= k;
        l.umbruchDy *= k;
    }
}

void VideoEditor::setzeRahmen(const QRectF &r)
{
    aendere(tr("Lage"), [this, r, von = rahmen(), welche = gewaehlte()](Zustand &z) {
        if (Vorlagenlayout *l = layoutIn(z); l && !welche.isEmpty() && r.width() >= 1)
            rahmeUm(z, *l, mitFassungen(*l, welche), von, r);
    }, QStringLiteral("feld"));
}

void VideoEditor::verschiebe(const QPointF &d) { setzeRahmen(rahmen().translated(d)); }

void VideoEditor::zieheRahmen(const QRectF &r)
{
    const Vorlagenlayout *l = layout();
    if (!l || m_z.auswahl < 0)
        return;
    if (!proportional()) {
        const Vorlagenelement &e = l->elemente.at(m_z.auswahl);
        setzeFeld(m_z.auswahl, e.nachZeilen ? r.translated(-vorlagenversatz(*l, m_zeilenzahl)) : r);
        return;
    }
    // Immer vom Anfang des Ziehens aus gerechnet, sonst summieren sich Rundungen.
    aendere(tr("Lage"), [this, r](Zustand &z) {
        Zustand anfang = m_vorZiehen;
        Vorlagenlayout *l = layoutIn(anfang);
        if (!l)
            return;
        rahmeUm(anfang, *l, mitFassungen(*l, gewaehlte()), m_rahmenVorZiehen, r);
        z = anfang;
    });
}

void VideoEditor::zeigeStand()
{
    if (m_spielzeit < 0)
        return;
    m_takt->stop();
    m_spielzeit = -1;
    m_abspielen->setText(tr("&Abspielen"));
    zustandGeaendert();
}

// Steht etwas anderes im Text, passt der mitgelieferte Name („Verein, Zusatz“) nicht mehr;
// ohne Namen zeigt die Liste den Inhalt. Ein selbst vergebener Name bleibt.
void VideoEditor::setzeText(Vorlagenelement &e, const QString &text) const
{
    if (!e.name.isEmpty() && !text.contains(e.text)) {
        const Vorlagenlayout teile = elementlayout(m_bild);
        if (std::any_of(teile.elemente.begin(), teile.elemente.end(), [&e](const Vorlagenelement &x) { return x.name == e.name; }))
            e.name.clear();
    }
    e.text = text;
}

void VideoEditor::bearbeiteText()
{
    const Vorlagenlayout *l = layout();
    if (!l || m_z.auswahl < 0 || !m_z.mit.isEmpty() || l->elemente.at(m_z.auswahl).art != Elementart::Text)
        return;
    m_reiter->setCurrentIndex(kReiterElement);
    m_text->setFocus();
    m_text->selectAll();
}

void VideoEditor::zerlege()
{
    if (!aktuell())
        return;
    aendere(tr("In Teile zerlegen"), [this](Zustand &z) {
        Videovorlage *v = bearbeitbar(z);
        Vorlagenlayout teile = elementlayout(m_bild);
        const QString gruppe = neueVorlagenkennung();
        // Die Platte des Logos so breit wie sein Bild, wie in der mitgelieferten Einblendung.
        const QImage logo = v->stil.logo.isEmpty() ? QImage(m_basis.logoPfad) : vorlagenbild(v->stil.logo, v);
        for (Vorlagenelement &e : teile.elemente) {
            e.gruppe = gruppe;
            if (videoformVon(m_bild) != Videoform::Bauchbinde || logo.isNull())
                continue;
            if (e.art == Elementart::Logo) {
                const double rand = 2 * (e.feld.left() - 1376.0), hoch = 156.0; // Platte: Rand links und rechts, Höhe
                const double b = std::min(300.0, std::round(std::clamp(e.feld.height() * logo.width() / std::max(1, logo.height()) + rand, hoch, 3 * hoch))) - rand;
                for (Vorlagenelement &platte : teile.elemente)
                    if (platte.art == Elementart::Flaeche && platte.farbe.stil == QLatin1String("logoplatte"))
                        platte.feld.setWidth(b + e.feld.left() * 2 - platte.feld.left() * 2);
                e.feld.setWidth(b);
            }
        }
        if (videoformVon(m_bild) == Videoform::Bauchbinde && !logo.isNull())
            for (const Vorlagenelement &platte : std::as_const(teile.elemente))
                if (platte.art == Elementart::Flaeche && platte.farbe.stil == QLatin1String("logoplatte"))
                    for (Vorlagenelement &e : teile.elemente)
                        if (!e.folgt.isEmpty() && e.mindestbreite > 0)
                            e.mindestbreite = std::max(200.0, e.mindestbreite - std::round(platte.feld.width()));
        Vorlagenlayout *alt = layoutIn(z);
        int stelle = 0;
        if (alt && alt->hatBaustein()) {
            // An derselben Stelle, in derselben Größe und Ebene wie bisher das Ganze.
            stelle = static_cast<int>(std::find_if(alt->elemente.begin(), alt->elemente.end(), [](const Vorlagenelement &e) { return e.art == Elementart::Baustein; })
                                      - alt->elemente.begin());
            QList<int> alle;
            for (int i = 0; i < teile.elemente.size(); ++i)
                alle << i;
            rahmeUm(z, teile, alle, QRectF(0, 0, kRasterB, kRasterH), alt->elemente.at(stelle).feld);
            QList<Vorlagenelement> neu = alt->elemente;
            neu.removeAt(stelle);
            for (int i = 0; i < teile.elemente.size(); ++i)
                neu.insert(stelle + i, teile.elemente.at(i));
            const int n = static_cast<int>(teile.elemente.size());
            teile.elemente = neu;
            z.auswahl = stelle;
            z.mit.clear();
            for (int i = 1; i < n; ++i)
                z.mit << stelle + i;
        } else if (alt) {
            return; // besteht schon aus Teilen
        } else {
            z.auswahl = 0;
            z.mit.clear();
            for (int i = 1; i < teile.elemente.size(); ++i)
                z.mit << i;
        }
        v->layouts.insert(static_cast<int>(m_bild), teile);
    });
    m_reiter->setCurrentIndex(kReiterElement);
}

void VideoEditor::fuegeNeuEin(Elementart art, bool mitHintergrund)
{
    if (!aktuell())
        return;
    if (!layout())
        beginneLayout(false);
    if (!layout())
        return;
    if (art == Elementart::Baustein) {
        fuegeEin(art);
        return;
    }
    Vorlagenelement e = neuesElement(art);
    if (art == Elementart::Text) {
        e.text = tr("Ihr Text");
        e.ausrichtung = mitHintergrund ? 1 : 0;
    }
    QRectF platz(QPointF(96, 54), art == Elementart::Text ? QSizeF(620, 84) : art == Elementart::Flaeche ? QSizeF(620, 120) : e.feld.size());
    // Der erste freie Platz von oben, damit Neues nicht auf dem Balken liegt.
    for (double y = 54; y + platz.height() < 1026; y += 24) {
        platz.moveTop(y);
        bool frei = true;
        for (int i = 0; i < layout()->elemente.size() && frei; ++i)
            frei = !istZuSehen(i) || !rahmenVon(i).intersects(platz);
        if (frei)
            break;
        if (y + platz.height() + 24 >= 1026)
            platz.moveTop(54);
    }
    e.feld = platz;
    aendere(tr("Element hinzufügen"), [this, &e, mitHintergrund](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l)
            return;
        if (mitHintergrund) {
            Vorlagenelement f = neuesElement(Elementart::Flaeche);
            f.feld = e.feld;
            f.verlauf = true;
            f.name = tr("Hintergrund");
            f.gruppe = e.gruppe = neueVorlagenkennung();
            e.feld = f.feld.adjusted(20, 4, -20, -4);
            e.verzoegerung = std::max(e.verzoegerung, f.verzoegerung + f.dauer); // erst wenn die Fläche steht
            l->elemente << f;
        }
        l->elemente << e;
        z.auswahl = static_cast<int>(l->elemente.size()) - 1;
        z.mit.clear();
    });
    m_reiter->setCurrentIndex(kReiterElement);
    bearbeiteText();
}

void VideoEditor::legeVorlageAn()
{
    bool ok = false;
    const QString n = QInputDialog::getText(this, tr("Neue Vorlage"), tr("Wie soll Ihre Vorlage heißen?"), QLineEdit::Normal, eindeutigerName(tr("Eigene Vorlage")), &ok);
    if (!ok)
        return;
    neueVorlage(n.trimmed());
    m_reiter->setCurrentIndex(kReiterStil);
}

void VideoEditor::ladeAnleitung()
{
    const Vorlagenlayout *l = layout();
    QString text, knopf;
    m_anleitungTut = nullptr;
    if (!aktuell() && gezeigt()) {
        text = tr("Das ist ein mitgelieferter Satz; er bleibt, wie er ist. Zum Ändern legen Sie eine eigene Kopie an.");
        knopf = tr("Kopieren");
        m_anleitungTut = [this] { kopiereVorlage(); };
    } else if (!aktuell()) {
        text = tr("Das ist das mitgelieferte Aussehen; es bleibt immer erhalten. Für ein eigenes legen Sie eine Vorlage an, die genauso beginnt.");
        knopf = tr("Neue Vorlage …");
        m_anleitungTut = [this] { legeVorlageAn(); };
    } else if (!l && istRandstueck(m_bild)) {
        text = tr("Farben und Schrift kommen aus dem Reiter „Stil“. Für mehr zerlegen Sie dieses Stück in seine Teile.");
        knopf = tr("In einzelne Teile zerlegen");
        m_anleitungTut = [this] { zerlege(); };
    } else if (m_z.auswahl < 0) {
        text = tr("Klicken Sie im Bild an, was Sie verschieben oder ändern möchten. „Hinzufügen“ links unten bringt Texte und Bilder dazu. "
                  "Farben, Schrift und Logo für alle Einblendungen: Reiter „Stil“.");
    } else if (!m_z.mit.isEmpty()) {
        const QList<int> alle = gewaehlte();
        const bool gruppe = !l->elemente.at(m_z.auswahl).gruppe.isEmpty() && gruppeVon(m_z.auswahl) == alle;
        text = gruppe ? tr("Eine ganze Gruppe ist gewählt: Ziehen verschiebt sie, die gelben Ecken ändern die Größe. "
                           "Um nur ein Teil zu ändern, etwa den Namen, klicken Sie es jetzt noch einmal an.")
                      : tr("Mehrere Teile sind gewählt: Ziehen verschiebt sie zusammen. Als Gruppe bleiben sie auch später zusammen.");
        knopf = gruppe ? tr("Gruppe auflösen") : tr("Gruppieren");
        m_anleitungTut = [this, gruppe] { gruppe ? loeseGruppe() : gruppiere(); };
    } else if (l->elemente.at(m_z.auswahl).art == Elementart::Baustein) {
        text = tr("Die ganze Einblendung ist gewählt: Ziehen verschiebt sie, die gelben Ecken ändern die Größe. "
                  "Um Name, Verein oder Balken einzeln zu ändern, zerlegen Sie sie in ihre Teile; Lage und Ergänzungen bleiben.");
        knopf = tr("In einzelne Teile zerlegen");
        m_anleitungTut = [this] { zerlege(); };
    } else {
        const Vorlagenelement &e = l->elemente.at(m_z.auswahl);
        const QString name = e.name.isEmpty() ? elementartName(e.art) : e.name;
        text = tr("Gewählt: %1. Ziehen verschiebt, die gelben Ecken ändern die Größe, rechts stehen die Eigenschaften.").arg(name);
        if (e.art == Elementart::Text)
            text += QLatin1Char(' ') + tr("Ein Doppelklick ändert den Text.");
        if (!e.fassung.isEmpty())
            text += QLatin1Char(' ') + tr("Das Teil gibt es in zwei Fassungen (etwa mit und ohne Flagge); Änderungen gelten für beide.");
        if (!e.gruppe.isEmpty() && gruppeVon(m_z.auswahl).size() > 1) {
            knopf = tr("Ganze Gruppe wählen");
            m_anleitungTut = [this] { waehleMehrere(gruppeVon(m_z.auswahl), m_z.auswahl); };
        }
    }
    m_anleitung->setText(text);
    m_anleitungKnopf->setText(knopf);
    m_anleitungKnopf->setVisible(!knopf.isEmpty());
}

void VideoEditor::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        if (auto *k = qobject_cast<QPushButton *>(focusWidget()))
            k->click();
        return;
    }
    QDialog::keyPressEvent(e);
}

// `feld` ist das Feld, wie es im Bild steht; an den gespeicherten Feldern ändert sich dasselbe Maß.
void VideoEditor::setzeFeld(int index, const QRectF &feld)
{
    aendere(tr("Lage"), [this, index, feld, alt = gezeigtesFeld(index)](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || index < 0 || index >= l->elemente.size() || feld.width() < 1 || feld.height() < 1)
            return;
        Vorlagenelement &e = l->elemente[index];
        const double links = feld.left() - alt.left(), oben = feld.top() - alt.top();
        const double rechts = feld.right() - alt.right(), unten = feld.bottom() - alt.bottom();
        if (e.art == Elementart::Flaeche && e.mindestbreite > 0 && std::abs(feld.width() - alt.width()) >= 0.5) {
            // Eine Fläche nach Text: Was gezogen wird, ist ihre Mindestbreite. Linie, Text und Logo gehen mit.
            const QString folgt = e.folgt;
            const double anfang = e.feld.left();
            const double mehr = std::abs(links) < 0.5 ? std::max(0.0, feld.width() - e.feld.width()) : 0.0;
            for (int i = 0; i < l->elemente.size(); ++i) {
                Vorlagenelement &x = l->elemente[i];
                if (i != index && (folgt.isEmpty() || x.folgt != folgt))
                    continue;
                if (x.mindestbreite > 0 && x.feld.left() == anfang) {
                    x.feld.adjust(links, 0, mehr, 0);
                    x.mindestbreite = std::min(feld.width(), x.feld.width());
                } else if (x.art == Elementart::Text) {
                    x.feld.adjust(0, 0, mehr, 0);
                } else {
                    x.feld.translate(mehr, 0);
                }
            }
            e.feld.adjust(0, oben, 0, unten);
            return;
        }
        for (const int i : mitFassungen(*l, {index})) { // die andere Fassung rückt um dasselbe Maß
            QRectF &f = l->elemente[i].feld;
            f.adjust(links, oben, rechts, unten);
            if (i != index)
                f.setSize(f.size().expandedTo(QSizeF(8, 8)));
        }
        if (alt.size() == e.feld.size().expandedTo(alt.size()) && e.folgt.isEmpty() && e.mindestbreite <= 0 && e.art != Elementart::Text)
            e.feld = feld; // ohne Rundungsreste
    }, QStringLiteral("feld"));
}

// Größere Schrift braucht mehr Höhe: Was in der Gruppe darunter steht, rückt weiter, Flächen dahinter wachsen mit.
void VideoEditor::setzeSchriftgroesse(double v)
{
    aendere(tr("Schriftgröße"), [this, v](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || z.auswahl < 0 || z.auswahl >= l->elemente.size())
            return;
        const QList<int> welche = mitFassungen(*l, {z.auswahl});
        const Vorlagenelement haupt = l->elemente.at(z.auswahl);
        const QRectF alt = haupt.feld;
        // Eng um die Schrift gelegte Felder behalten ihr Verhältnis, geräumige wachsen erst, wenn es nötig ist.
        double hoch = alt.height();
        if (alt.height() < haupt.groesse * 1.5)
            hoch = std::round(alt.height() * v / std::max(1.0, haupt.groesse));
        else
            hoch = std::max(hoch, std::ceil(v * 1.3));
        const double d = haupt.zweizeilig ? 0 : hoch - alt.height();
        const bool imVerbund = !haupt.gruppe.isEmpty() && !haupt.jeZeile && !haupt.nachZeilen;
        for (const int i : welche) {
            Vorlagenelement &e = l->elemente[i];
            e.groesse = v;
            e.kleinste = std::min(e.kleinste, v);
            if (imVerbund)
                e.feld.setHeight(std::max(8.0, e.feld.height() + d));
            else if (d > 0)
                e.feld.adjust(0, -d / 2, 0, d / 2);
        }
        if (!imVerbund || d == 0)
            return;
        double unterkante = 0;
        QList<int> gruppe;
        for (int i = 0; i < l->elemente.size(); ++i) {
            Vorlagenelement &e = l->elemente[i];
            if (e.gruppe != haupt.gruppe)
                continue;
            gruppe << i;
            if (!welche.contains(i)) {
                if (e.feld.top() >= alt.bottom() - 2)
                    e.feld.translate(0, d);
                else if (e.feld.bottom() > alt.bottom() + 2) {
                    if (e.art == Elementart::Flaeche || e.art == Elementart::Text)
                        e.feld.setHeight(std::max(8.0, e.feld.height() + d));
                    else
                        e.feld.translate(0, std::round(d / 2));
                }
            }
            unterkante = std::max(unterkante, e.feld.bottom());
        }
        // Unten am Rand wächst der Balken nach oben.
        if (const double ueber = unterkante - 1026; d > 0 && ueber > 0)
            for (const int i : std::as_const(gruppe))
                l->elemente[i].feld.translate(0, -std::min(ueber, d));
    }, QStringLiteral("groesse"));
}

void VideoEditor::aendereElement(const QString &text, const std::function<void(Vorlagenelement &)> &f, const QString &schluessel, bool nurDieses)
{
    aendere(text, [this, &f, nurDieses](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || z.auswahl < 0 || z.auswahl >= l->elemente.size())
            return;
        for (const int i : nurDieses ? QList<int>{z.auswahl} : mitFassungen(*l, {z.auswahl}))
            f(l->elemente[i]);
    }, schluessel);
}

void VideoEditor::aendereAuswahl(const QString &text, const std::function<void(Vorlagenelement &)> &f, const QString &schluessel)
{
    aendere(text, [this, &f](Zustand &z) {
        if (Vorlagenlayout *l = layoutIn(z))
            for (const int i : mitFassungen(*l, gewaehlte()))
                if (l->elemente.at(i).art != Elementart::Baustein)
                    f(l->elemente[i]);
    }, schluessel);
}

void VideoEditor::aendereElementBei(const QString &kennung, Videobild bild, int index, const QString &text,
                                    const std::function<void(Vorlagenelement &)> &f)
{
    aendere(text, [&](Zustand &z) {
        for (Videovorlage &v : z.vorlagen) {
            if (v.kennung != kennung)
                continue;
            const auto it = v.layouts.find(static_cast<int>(bild));
            if (it != v.layouts.end() && index >= 0 && index < it->elemente.size())
                f(it->elemente[index]);
        }
    });
}

void VideoEditor::aendereLayout(const QString &text, const std::function<void(Vorlagenlayout &)> &f, const QString &schluessel)
{
    aendere(text, [this, &f](Zustand &z) {
        if (Vorlagenlayout *l = layoutIn(z))
            f(*l);
    }, schluessel);
}

void VideoEditor::aendereStil(const QString &text, const std::function<void(Vorlagenstil &)> &f, const QString &schluessel)
{
    aendere(text, [this, &f](Zustand &z) {
        if (Videovorlage *v = bearbeitbar(z))
            f(v->stil);
    }, schluessel);
}

bool VideoEditor::setzeLogo(const QString &pfad, QString *fehler)
{
    bool ok = false;
    aendere(tr("Logo"), [&](Zustand &z) {
        Videovorlage *v = bearbeitbar(z);
        if (!v)
            return;
        const QString k = nimmBildAuf(*v, pfad, fehler);
        if (k.isEmpty())
            return;
        v->stil.logo = k;
        ok = true;
    });
    return ok;
}

bool VideoEditor::ladeSchrift(const QString &pfad, QString *fehler)
{
    bool ok = false;
    aendere(tr("Schrift"), [&](Zustand &z) {
        Videovorlage *v = bearbeitbar(z);
        if (!v)
            return;
        const QString familie = nimmSchriftAuf(*v, pfad, fehler);
        if (familie.isEmpty())
            return;
        v->stil.schrift = familie;
        ok = true;
    });
    return ok;
}

void VideoEditor::bewegungFrei()
{
    aendereElement(tr("Stützpunkte"), [](Vorlagenelement &e) {
        if (e.art == Elementart::Baustein || e.bewegung == Bewegungsart::Frei)
            return;
        e.keyframes = bewegungAlsKeyframes(e);
        if (e.keyframes.isEmpty())
            e.keyframes = {Vorlagenkeyframe(), Vorlagenkeyframe{300, 0, 0, 1, 1, Kurve::WeichAus}};
        e.bewegung = Bewegungsart::Frei;
    });
}

void VideoEditor::beginneZiehen()
{
    m_vorZiehen = m_z;
    m_rahmenVorZiehen = rahmen();
    m_zieht = true;
}

void VideoEditor::zieheFeld(const QRectF &feld)
{
    setzeFeld(m_z.auswahl, feld);
}

void VideoEditor::beendeZiehen()
{
    if (!m_zieht)
        return;
    m_zieht = false;
    const Zustand nachher = m_z;
    if (nachher == m_vorZiehen)
        return;
    m_z = m_vorZiehen;
    m_verlauf->push(new Befehl(this, m_vorZiehen, nachher, tr("Lage"), QString()));
}

void VideoEditor::spiele()
{
    if (m_takt->isActive()) {
        m_takt->stop();
        m_spielzeit = -1;
        m_abspielen->setText(tr("&Abspielen"));
        zustandGeaendert();
        return;
    }
    m_spielzeit = 0;
    m_abspielen->setText(tr("&Anhalten"));
    m_takt->start();
}

// --- Bild ----------------------------------------------------------------------

Videoszene VideoEditor::szene() const
{
    if (m_zeigerAlt) {
        m_zeigerAlt = false;
        const Videovorlage *v = gezeigt();
        if (!v) {
            m_zeiger.reset();
        } else if (!m_zeiger || !(*m_zeiger == *v)) {
            meldeVorlageAn(*v);
            m_zeiger = std::make_shared<const Videovorlage>(*v);
        }
    }
    Videoszene s = videoBeispielszene(m_bild, m_lang && m_lang->isChecked(), m_beispielzeilen ? m_beispielzeilen->value() : 0);
    if (m_rand && m_rand->isChecked() && !istRandstueck(m_bild)) {
        const Videoszene rand = videoBeispielszene(kRandTafel);
        s.ecke1 = rand.ecke1;
        s.ecke2 = rand.ecke2;
        s.randfelder = rand.randfelder;
        s.zusatzuhr = true;
    }
    return mitVorlage(s, m_zeiger);
}

Videogestaltung VideoEditor::gestaltung() const
{
    szene(); // hält m_zeiger aktuell
    return m_basis; // den Stil der Vorlage trägt die Szene
}

bool VideoEditor::hilfslinien() const { return m_linien->isChecked(); }
int VideoEditor::hintergrund() const { return m_hgWahl->currentIndex(); }

QImage VideoEditor::bild(const QSize &groesse, double ms) const
{
    QImage b(groesse.expandedTo(QSize(16, 9)), QImage::Format_ARGB32_Premultiplied);
    b.fill(Qt::transparent);
    QPainter p(&b);
    Videogestaltung g = gestaltung();
    g.hintergrund = Videohintergrund::Durchsichtig;
    const Videoszene s = szene();
    const double auf = videouebergangDauer(Videoszene(), s);
    if (ms < 0)
        zeichneVideoszene(p, b.rect(), s, g);
    else if (ms < auf + kHaltMs)
        zeichneVideouebergang(p, b.rect(), Videoszene(), s, ms, g);
    else
        zeichneVideouebergang(p, b.rect(), s, Videoszene(), ms - auf - kHaltMs, g);
    return b;
}

QString VideoEditor::hinweise() const
{
    QStringList h;
    if (!m_meldung.isEmpty())
        h << m_meldung;
    nimmGekuerzteTexte();
    bild(QSize(960, 540)); // zählt, was im stehenden Bild gekürzt wird
    const QStringList kurz = nimmGekuerzteTexte();
    if (videoBrauchtAlpha(szene(), gestaltung()))
        h << tr("Hinweis zur Übertragung: Hier sind Ränder weich oder Teile durchscheinend (auch Schrift ohne Fläche dahinter). Blendet Ihr "
                "Streamingprogramm eine Grundfarbe aus (Key-Farbe), bleibt dort ein farbiger Saum; eine Fläche dahinter hilft. Über NDI, OMT oder SDI ist alles in Ordnung.");
    const auto sichtbareTeile = [this](Vorlagenlayout l) {
        for (int i = static_cast<int>(l.elemente.size()) - 1; i >= 0; --i)
            if (!istZuSehen(i))
                l.elemente.removeAt(i);
        return l;
    };
    if (const Vorlagenlayout *l = layout())
        if (const QStringList aussen = elementeAusserhalb(sichtbareTeile(*l)); !aussen.isEmpty())
            h << tr("Über den Sicherheitsrand (gelb) hinaus: %1. Am Rand schneiden manche Bildschirme ab.").arg(aussen.join(QStringLiteral(", ")));
    if (!kurz.isEmpty())
        h << tr("Mit „…“ gekürzt: %1").arg(kurz.first());
    h << vorlagenmaengel(szene());
    return h.join(QLatin1Char('\n'));
}

void VideoEditor::reject()
{
    if (m_z.vorlagen != m_anfang.vorlagen) {
        QMessageBox box(QMessageBox::Question, tr("Videovorlagen"), tr("Die Änderungen an den Vorlagen verwerfen?"),
                        QMessageBox::Discard | QMessageBox::Cancel, this);
        box.button(QMessageBox::Discard)->setText(tr("&Verwerfen"));
        box.button(QMessageBox::Cancel)->setText(tr("Weiter bearbeiten"));
        box.setDefaultButton(QMessageBox::Cancel);
        box.setEscapeButton(QMessageBox::Cancel);
        if (Systemmeldung::zeige(box, tr("Videovorlagen")) != QMessageBox::Discard)
            return;
    }
    QDialog::reject();
}

} // namespace tz
