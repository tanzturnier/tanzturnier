// Editor für Videovorlagen (siehe videoeditor.h).
#include "videoeditor.h"

#include "systemmeldung.h"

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
        m_art->addItem(VideoEditor::tr("Feste Farbe"), QString());
        m_art->addItem(VideoEditor::tr("Balken links"), QStringLiteral("balkenVon"));
        m_art->addItem(VideoEditor::tr("Balken rechts"), QStringLiteral("balkenBis"));
        m_art->addItem(VideoEditor::tr("Akzent"), QStringLiteral("akzent"));
        m_art->addItem(VideoEditor::tr("Schrift"), QStringLiteral("text"));
        m_art->addItem(VideoEditor::tr("Schrift, blasser"), QStringLiteral("blass"));
        m_art->addItem(VideoEditor::tr("Dunkel"), QStringLiteral("dunkel"));
        m_art->addItem(VideoEditor::tr("Zeile, heller"), QStringLiteral("zeileHell"));
        m_art->addItem(VideoEditor::tr("Zeile, hervorgehoben"), QStringLiteral("hervor"));
        m_art->addItem(VideoEditor::tr("Platte des Logos"), QStringLiteral("logoplatte"));
        m_art->addItem(VideoEditor::tr("Farbe des Platzes"), QStringLiteral("platz"));
        m_art->addItem(VideoEditor::tr("Schrift auf Platzfarbe"), QStringLiteral("platztext"));
        m_art->setToolTip(VideoEditor::tr("Farben des Stils ändern sich mit, wenn der Stil geändert wird.\n"
                                          "„Farbe des Platzes“: Gold, Silber, Bronze, sonst Blau."));
        m_knopf = new QPushButton(VideoEditor::tr("Farbe …"));
        l->addWidget(m_art, 1);
        l->addWidget(m_knopf);
        connect(m_art, &QComboBox::activated, this, [this] {
            m_f.stil = m_art->currentData().toString();
            zeige();
            if (geaendert)
                geaendert(m_f);
        });
        connect(m_knopf, &QPushButton::clicked, this, [this] {
            const QColor c = QColorDialog::getColor(m_f.farbe, this, m_titel, QColorDialog::ShowAlphaChannel);
            if (!c.isValid())
                return;
            m_f.farbe = c;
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

private:
    void zeige()
    {
        m_knopf->setEnabled(m_f.stil.isEmpty());
        m_knopf->setIcon(farbmuster(m_f.farbe));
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
        setMinimumSize(640, 360);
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
        // Rahmen aller Elemente, die Auswahl mit Griffen.
        p.setRenderHint(QPainter::Antialiasing, false);
        for (int i = 0; i < l->elemente.size(); ++i) {
            if (i == m_e->auswahl())
                continue;
            QPen stift(QColor(255, 255, 255, 150), 1, Qt::DotLine);
            p.setPen(stift);
            p.setBrush(Qt::NoBrush);
            p.drawRect(ausRaster(l->elemente.at(i).feld).adjusted(0, 0, -1, -1));
        }
        if (m_e->auswahl() < 0 || m_e->auswahl() >= l->elemente.size())
            return;
        const QRectF r = ausRaster(l->elemente.at(m_e->auswahl()).feld);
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
        const Vorlagenlayout *l = m_e->layout();
        if (!l || e->button() != Qt::LeftButton)
            return;
        m_griff = -1;
        m_zieht = false;
        if (m_e->auswahl() >= 0 && m_e->auswahl() < l->elemente.size()) {
            const QList<QPointF> g = griffe(ausRaster(l->elemente.at(m_e->auswahl()).feld));
            for (int i = 0; i < g.size(); ++i)
                if (QLineF(g.at(i), e->position()).length() <= 8)
                    m_griff = i;
        }
        if (m_griff < 0)
            m_e->waehle(elementAn(insRaster(e->position())));
        l = m_e->layout();
        if (!l || m_e->auswahl() < 0)
            return;
        m_start = insRaster(e->position());
        m_feld = l->elemente.at(m_e->auswahl()).feld;
        m_gedrueckt = true;
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        const Vorlagenlayout *l = m_e->layout();
        if (!m_gedrueckt || !l || m_e->auswahl() < 0 || m_e->auswahl() >= l->elemente.size()) {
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
        const bool baustein = l->elemente.at(m_e->auswahl()).art == Elementart::Baustein;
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
            if (baustein) { // bleibt 16:9, die Breite bestimmt
                if (!links && !rechts)
                    r.setWidth(r.height() * kRasterB / kRasterH);
                const double h = r.width() * kRasterH / kRasterB;
                if (oben && !unten)
                    r.setTop(r.bottom() - h);
                else
                    r.setHeight(h);
            }
        }
        m_e->zieheFeld(r);
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (m_zieht)
            m_e->beendeZiehen();
        m_gedrueckt = m_zieht = false;
        m_griff = -1;
    }

    void keyPressEvent(QKeyEvent *e) override
    {
        const Vorlagenlayout *l = m_e->layout();
        if (l && e->matches(QKeySequence::Paste)) {
            m_e->fuegeKopieEin();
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
        m_e->setzeFeld(m_e->auswahl(), l->elemente.at(m_e->auswahl()).feld.translated(d));
    }

private:
    static QList<QPointF> griffe(const QRectF &r)
    {
        return {r.topLeft(), QPointF(r.center().x(), r.top()), r.topRight(), QPointF(r.right(), r.center().y()),
                r.bottomRight(), QPointF(r.center().x(), r.bottom()), r.bottomLeft(), QPointF(r.left(), r.center().y())};
    }
    // Oberstes Element unter dem Punkt; der Baustein füllt das Bild und zählt nur, wenn sonst nichts dort liegt.
    int elementAn(const QPointF &p) const
    {
        const Vorlagenlayout *l = m_e->layout();
        if (!l)
            return -1;
        int baustein = -1;
        for (int i = static_cast<int>(l->elemente.size()) - 1; i >= 0; --i) {
            if (!l->elemente.at(i).feld.contains(p))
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
        if (l && m_e->auswahl() >= 0 && m_e->auswahl() < l->elemente.size()) {
            const QList<QPointF> g = griffe(ausRaster(l->elemente.at(m_e->auswahl()).feld));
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
    QPointF m_start;
    QRectF m_feld;
    int m_griff = -1;
    bool m_gedrueckt = false, m_zieht = false;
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
    if (std::none_of(vorlagen.begin(), vorlagen.end(), [&gewaehlt](const Videovorlage &v) { return v.kennung == gewaehlt; }))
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
    m_hgWahl->addItems({tr("Durchsichtig"), tr("Key-Farbe"), tr("Schwarz"), tr("Hell")});
    connect(m_hgWahl, &QComboBox::currentIndexChanged, this, [this] { m_flaeche->update(); });
    m_linien = new QCheckBox(tr("Sicherheitsränder"));
    m_linien->setChecked(true);
    m_linien->setToolTip(tr("Weiß: 3,5 % Rand, gelb: 5 % Rand. Schrift gehört in den gelben Rahmen."));
    connect(m_linien, &QCheckBox::toggled, this, [this] { m_flaeche->update(); });
    m_lang = new QCheckBox(tr("Lange Namen"));
    m_lang->setToolTip(tr("Beispieldaten mit sehr langen Namen: zeigt, ob Texte kleiner werden oder gekürzt sind"));
    connect(m_lang, &QCheckBox::toggled, this, [this] { zustandGeaendert(); });
    leiste->addWidget(m_abspielen);
    leiste->addWidget(m_zeit, 1);
    leiste->addWidget(m_hgWahl);
    leiste->addWidget(m_linien);
    leiste->addWidget(m_lang);
    m_beispielzeilen = new QSpinBox;
    m_beispielzeilen->setRange(0, 40);
    m_beispielzeilen->setSpecialValueText(tr("Zeilen wie Demo"));
    m_beispielzeilen->setPrefix(tr("Zeilen: "));
    m_beispielzeilen->setAccessibleName(tr("Zeilen der Beispieldaten"));
    m_beispielzeilen->setToolTip(tr("Beispieldaten mit so vielen Zeilen (Paare, Nummern, Felder): zeigt, ob eine volle oder eine knappe Tafel ins Bild passt"));
    connect(m_beispielzeilen, &QSpinBox::valueChanged, this, [this] { zustandGeaendert(); });
    leiste->addWidget(m_beispielzeilen);
    m_rand = new QCheckBox(tr("Tafel und Uhr"));
    m_rand->setToolTip(tr("Zeigt die stehende Tafel mit Tanz und Runde oben links und die kleine Uhr oben rechts dazu,\n"
                          "wo das Programm sie neben dieser Einblendung zeigt: So fällt auf, was ihnen im Weg steht."));
    connect(m_rand, &QCheckBox::toggled, this, [this] { zustandGeaendert(); });
    leiste->addWidget(m_rand);
    ml->addLayout(leiste);
    m_hinweis = new QLabel;
    m_hinweis->setWordWrap(true);
    m_hinweis->setMinimumHeight(fontMetrics().height() * 2);
    m_hinweis->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    ml->addWidget(m_hinweis);
    teiler->addWidget(mitte);

    // Rechts: Eigenschaften.
    m_reiter = new QTabWidget;
    const auto rollbar = [](QWidget *w) {
        auto *s = new QScrollArea;
        s->setWidgetResizable(true);
        s->setFrameShape(QFrame::NoFrame);
        s->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        s->setWidget(w);
        return s;
    };
    m_reiter->addTab(rollbar(baueElementseite()), tr("Element"));
    m_reiter->addTab(rollbar(baueBewegungsseite()), tr("Bewegung"));
    m_reiter->addTab(rollbar(baueLayoutseite()), tr("Einblendung"));
    m_reiter->addTab(rollbar(baueStilseite()), tr("Stil"));
    m_reiter->setMinimumWidth(460);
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
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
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

    resize(1500, 900);
    zustandGeaendert();
}

VideoEditor::~VideoEditor() = default;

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
    connect(neu, &QPushButton::clicked, this, [this] { neueVorlage(); });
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
        if (!speichereDatei(pfad, &fehler))
            Systemmeldung::warning(this, tr("Videovorlage speichern"), fehler);
    });
    vk->addWidget(neu, 0, 0);
    vk->addWidget(kopie, 0, 1);
    vk->addWidget(name, 1, 0);
    vk->addWidget(weg, 1, 1);
    vk->addWidget(laden, 2, 0);
    vk->addWidget(speichern, 2, 1);
    l->addLayout(vk);
    m_nurEigene << kopie << name << weg << speichern;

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

    auto *eTitel = new QLabel(tr("E&lemente (vorn zuerst)"));
    m_elementliste = new QListWidget;
    eTitel->setBuddy(m_elementliste);
    connect(m_elementliste, &QListWidget::currentRowChanged, this, [this](int zeile) {
        if (!m_laden && zeile >= 0)
            waehle(m_elementliste->item(zeile)->data(Qt::UserRole).toInt());
    });
    l->addWidget(eTitel);
    l->addWidget(m_elementliste, 2);
    auto *ek = new QHBoxLayout;
    auto *plus = new QToolButton;
    plus->setText(tr("Hinzufügen"));
    plus->setPopupMode(QToolButton::InstantPopup);
    auto *menue = new QMenu(plus);
    for (const Elementart a : {Elementart::Flaeche, Elementart::Text, Elementart::Bild, Elementart::Flagge, Elementart::Logo, Elementart::Baustein})
        menue->addAction(elementartName(a), this, [this, a] {
            if (a != Elementart::Bild) {
                fuegeEin(a);
                return;
            }
            const QString pfad = QFileDialog::getOpenFileName(this, tr("Bild wählen"), QString(), tr("Bilder (*.png *.jpg *.jpeg *.bmp *.webp)"));
            QString fehler;
            if (!pfad.isEmpty() && !fuegeBildEin(pfad, &fehler))
                Systemmeldung::warning(this, tr("Bild wählen"), fehler);
        });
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
    l->addLayout(ek);
    auto *ek2 = new QHBoxLayout;
    auto *doppelt = knopf(tr("Duplizieren"), tr("Gewähltes Element noch einmal, leicht versetzt (Strg+D)"));
    auto *kopieren = knopf(tr("Kopieren"), tr("Gewähltes Element merken (Strg+C), um es hier, in einer anderen Einblendung\n"
                                              "oder in einer anderen Vorlage einzufügen"));
    m_einfuegen = knopf(tr("Einfügen"), tr("Gemerktes Element in diese Einblendung einfügen (Strg+V)"));
    connect(doppelt, &QPushButton::clicked, this, [this] { dupliziere(); });
    connect(kopieren, &QPushButton::clicked, this, [this] { kopiere(); });
    connect(m_einfuegen, &QPushButton::clicked, this, [this] { fuegeKopieEin(); });
    ek2->addWidget(doppelt);
    ek2->addWidget(kopieren);
    ek2->addWidget(m_einfuegen);
    l->addLayout(ek2);
    m_nurLayout << plus;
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
            aendereElement(tr("Name"), [n = m_name->text()](Vorlagenelement &e) { e.name = n; });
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
            QRectF r(m_x->value(), m_y->value(), m_b->value(), m_h->value());
            if (layout()->elemente.at(auswahl()).art == Elementart::Baustein)
                r.setHeight(r.width() * kRasterH / kRasterB);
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
    m_deckkraft->setToolTip(tr("Unter 100 % scheint das Kamerabild durch. Das geht sauber nur über NDI oder über SDI mit Key und Fill,\n"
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
    m_radius->setToolTip(tr("Runde Ecken haben eine geglättete Kante und brauchen deshalb NDI oder SDI mit Key und Fill."));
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
    f->addRow(tr("Schmal bis:"), m_mindestbreite);
    m_fuerFlaeche << m_farbe << f->labelForField(m_farbe) << m_mitVerlauf << m_farbeBis << m_senkrecht << m_radius << f->labelForField(m_radius)
                  << m_mindestbreite << f->labelForField(m_mindestbreite);

    // Text
    m_text = new QLineEdit;
    m_text->setToolTip(tr("Fester Text und Platzhalter in geschweiften Klammern, zum Beispiel „Nr. {kennung}“"));
    connect(m_text, &QLineEdit::editingFinished, this, [this] {
        if (!m_laden)
            aendereElement(tr("Text"), [t = m_text->text()](Vorlagenelement &e) { e.text = t; });
    });
    f->addRow(tr("Text:"), m_text);
    m_platzhalter = new QComboBox;
    m_platzhalter->setAccessibleName(tr("Platzhalter einfügen"));
    connect(m_platzhalter, &QComboBox::activated, this, [this](int i) {
        if (i <= 0)
            return;
        m_text->insert(QLatin1Char('{') + m_platzhalter->itemData(i).toString() + QLatin1Char('}'));
        m_platzhalter->setCurrentIndex(0);
        aendereElement(tr("Text"), [t = m_text->text()](Vorlagenelement &e) { e.text = t; });
    });
    f->addRow(QString(), m_platzhalter);
    m_stilschrift = new QCheckBox(tr("Schrift des Stils"));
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
            aendereElement(tr("Schriftgröße"), [v](Vorlagenelement &e) { e.groesse = v; e.kleinste = std::min(e.kleinste, v); }, QStringLiteral("groesse"));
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
    m_spaltenbreite->setToolTip(tr("Für einen Text, der nur {werte} oder {spalten} enthält: Keine Spalte wird breiter als dieser Wert.\n"
                                   "Bei wenigen Spalten stehen sie dann nach der Ausrichtung links, mittig oder rechts im Feld."));
    connect(m_spaltenbreite, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Spaltenbreite"), [v](Vorlagenelement &e) { e.spaltenbreite = v; });
    });
    f->addRow(tr("Spalten bis:"), m_spaltenbreite);
    m_textfarbe = new Farbwahl(tr("Farbe der Schrift"));
    m_textfarbe->geaendert = [this](const Vorlagenfarbe &c) { aendereElement(tr("Schriftfarbe"), [c](Vorlagenelement &e) { e.textfarbe = c; }); };
    f->addRow(tr("Schriftfarbe:"), m_textfarbe);
    auto *gzw = f->labelForField(gz);
    m_fuerText << m_text << f->labelForField(m_text) << m_platzhalter << m_stilschrift << m_schrift << m_groesse << m_kleinste << gzw
               << schnittw << m_ausrichtung << f->labelForField(m_ausrichtung) << m_spaltenbreite << f->labelForField(m_spaltenbreite) << m_textfarbe << f->labelForField(m_textfarbe);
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
        });
    });
    connect(m_bedingungFeld, &QComboBox::activated, this, [this](int i) {
        aendereElement(tr("Zeigen"), [feld = m_bedingungFeld->itemData(i).toString()](Vorlagenelement &e) { e.bedingungFeld = feld; });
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
            });
    });
    f->addRow(QString(), m_jeZeile);
    m_nachZeilen = new QCheckBox(tr("unter der letzten Zeile"));
    m_nachZeilen->setToolTip(tr("Das Element steht einmal, versetzt, als wäre es die nächste Zeile: für eine Legende oder einen Abschluss,\n"
                                "der mit der Länge der Liste wandert. Gesetzt wird es an der Stelle der ersten Zeile."));
    connect(m_nachZeilen, &QCheckBox::toggled, this, [this](bool an) {
        if (!m_laden)
            aendereElement(tr("Unter der letzten Zeile"), [an](Vorlagenelement &e) { e.nachZeilen = an; });
    });
    f->addRow(QString(), m_nachZeilen);
    m_nichtBaustein << bedw << f->labelForField(bedw) << m_jeZeile << m_nachZeilen;
    return m_elementseite;
}

QWidget *VideoEditor::baueBewegungsseite()
{
    auto *w = new QWidget;
    auto *aussen = new QVBoxLayout(w);
    auto *erklaerung = new QLabel(tr("Der Auftritt des gewählten Elements. Beim Abgang läuft dieselbe Bewegung schnell rückwärts. "
                                     "Der Baustein bringt seine eigene Bewegung mit."));
    erklaerung->setWordWrap(true);
    aussen->addWidget(erklaerung);
    auto *kasten = new QWidget;
    auto *f = new QFormLayout(kasten);
    f->setContentsMargins(0, 0, 0, 0);
    aussen->addWidget(kasten, 1);
    m_nurElement << kasten;
    m_bewegung = new QComboBox;
    m_bewegung->addItems({tr("keine"), tr("aufwischen"), tr("hereinschieben"), tr("einblenden"), tr("frei (Stützpunkte)")});
    m_bewegung->setToolTip(tr("Aufwischen und Hereinschieben bewegen nur deckende Flächen und gehen auch über eine Key-Farbe.\n"
                              "Einblenden braucht NDI oder SDI mit Key und Fill."));
    connect(m_bewegung, &QComboBox::activated, this, [this](int i) {
        if (i == static_cast<int>(Bewegungsart::Frei)) {
            bewegungFrei();
            return;
        }
        aendereElement(tr("Bewegung"), [i](Vorlagenelement &e) { e.bewegung = static_cast<Bewegungsart>(i); });
    });
    f->addRow(tr("Bewegung:"), m_bewegung);
    m_richtung = new QComboBox;
    m_richtung->addItems({tr("von links"), tr("von rechts"), tr("von oben"), tr("von unten"), tr("aus der Mitte")});
    connect(m_richtung, &QComboBox::activated, this,
            [this](int i) { aendereElement(tr("Richtung"), [i](Vorlagenelement &e) { e.richtung = static_cast<Richtung>(i); }); });
    f->addRow(tr("Richtung:"), m_richtung);
    m_verzoegerung = zahl(0, kVorlageBewegungMax, 20, tr(" ms"));
    m_dauer = zahl(0, kVorlageBewegungMax, 20, tr(" ms"));
    connect(m_verzoegerung, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Beginn"), [v](Vorlagenelement &e) { e.verzoegerung = v; }, QStringLiteral("verzoegerung"));
    });
    connect(m_dauer, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_laden)
            aendereElement(tr("Dauer"), [v](Vorlagenelement &e) { e.dauer = v; }, QStringLiteral("dauer"));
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
    m_mitBaustein = new QPushButton(tr("Eigenes Layout beginnen"));
    m_mitBaustein->setToolTip(tr("Die mitgelieferte Einblendung bleibt als Baustein stehen. Sie lässt sich verschieben und in der Größe ändern,\n"
                                 "davor und dahinter kommen eigene Flächen, Bilder und Texte."));
    m_ausElementen = new QPushButton(tr("Aus einzelnen Elementen aufbauen"));
    m_ausElementen->setToolTip(tr("Ersetzt die mitgelieferte Einblendung durch einzelne Flächen und Texte mit Platzhaltern,\n"
                                  "die sich frei setzen lassen. Wertung, Zwischenstand und Punkte im Tanz behalten den Baustein,\n"
                                  "weil ihre Zahlenspalten vom Turnier abhängen."));
    m_ohneLayout = new QPushButton(tr("Zurück zum Auslieferungszustand"));
    connect(m_mitBaustein, &QPushButton::clicked, this, [this] { beginneLayout(false); });
    connect(m_ausElementen, &QPushButton::clicked, this, [this] { beginneLayout(true); });
    connect(m_ohneLayout, &QPushButton::clicked, this, [this] { entferneLayout(); });
    aussen->addWidget(m_mitBaustein);
    aussen->addWidget(m_ausElementen);
    aussen->addWidget(m_ohneLayout);
    auto *quelle = new QHBoxLayout;
    m_layoutquelle = new QComboBox;
    m_layoutquelle->setAccessibleName(tr("Einblendung, deren Layout übernommen wird"));
    auto *nimm = new QPushButton(tr("Layout übernehmen"));
    nimm->setToolTip(tr("Ersetzt das Layout dieser Einblendung durch das der gewählten. Sinnvoll zwischen Einblendungen derselben Art,\n"
                        "etwa von „Paar“ nach „Offizieller“ oder von „Ergebnis“ nach „Ausgeschiedene“."));
    connect(nimm, &QPushButton::clicked, this, [this] {
        if (m_layoutquelle->currentIndex() >= 0)
            uebernimmLayoutVon(static_cast<Videobild>(m_layoutquelle->currentData().toInt()));
    });
    quelle->addWidget(m_layoutquelle, 1);
    quelle->addWidget(nimm);
    aussen->addLayout(quelle);
    m_nurEigene << m_layoutquelle << nimm;
    m_nurEigene << m_mitBaustein << m_ausElementen;
    m_nurLayout << m_ohneLayout;

    auto *kasten = new QGroupBox(tr("Elemente „je Zeile“"));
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
    farbe(tr("Schrift"), &Vorlagenstil::text);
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
    f->addRow(m_stilInter, m_stilSchrift);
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
    logo->addWidget(m_logoInfo, 1);
    f->addRow(tr("Logo:"), logo);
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
    if (const Vorlagenlayout *l = layout(); !l || m_z.auswahl >= l->elemente.size())
        m_z.auswahl = -1;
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
    for (const Videovorlage &v : m_z.vorlagen) {
        auto *i = new QListWidgetItem(v.name.isEmpty() ? tr("Ohne Namen") : v.name);
        i->setData(Qt::UserRole, v.kennung);
        m_vorlagenliste->addItem(i);
        if (v.kennung == m_z.kennung)
            m_vorlagenliste->setCurrentItem(i);
    }
    if (!aktuell())
        m_vorlagenliste->setCurrentRow(0);
}

void VideoEditor::fuelleEinblendungen()
{
    const Videovorlage *v = aktuell();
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
    m_elementliste->clear();
    const Vorlagenlayout *l = layout();
    if (!l)
        return;
    for (int i = static_cast<int>(l->elemente.size()) - 1; i >= 0; --i) {
        const Vorlagenelement &e = l->elemente.at(i);
        QString name = e.name.isEmpty() ? elementartName(e.art) : e.name;
        if (e.art == Elementart::Text && e.name.isEmpty())
            name = tr("Text %1").arg(e.text);
        if (e.jeZeile)
            name += tr(" (je Zeile)");
        auto *eintrag = new QListWidgetItem(name);
        eintrag->setData(Qt::UserRole, i);
        m_elementliste->addItem(eintrag);
        if (i == m_z.auswahl)
            m_elementliste->setCurrentItem(eintrag);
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
    for (QWidget *w : m_nurLayout)
        w->setEnabled(l != nullptr);
    for (QWidget *w : m_nurElement)
        w->setEnabled(e != nullptr);
    m_mitBaustein->setVisible(!l && !istRandstueck(m_bild)); // Tafel und Uhr gibt es nicht als Baustein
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
    m_layoutquelle->setEnabled(v && m_layoutquelle->count() > 0);
    m_ausElementen->setText(l ? tr("Durch einzelne Elemente ersetzen") : tr("Aus einzelnen Elementen aufbauen"));
    m_layoutstand->setText(!v  ? tr("Der Auslieferungszustand lässt sich nicht ändern. „Neu“ legt eine Vorlage an, die genauso aussieht.")
                           : l ? tr("„%1“ hat in dieser Vorlage ein eigenes Layout mit %n Element(en).", nullptr, static_cast<int>(l->elemente.size())).arg(einblendungsname(m_bild))
                               : tr("„%1“ sieht aus wie im Auslieferungszustand, mit den Farben und der Schrift des Stils.").arg(einblendungsname(m_bild)));
    m_keinElement->setVisible(!e);
    m_keinElement->setText(!v  ? tr("Der Auslieferungszustand lässt sich nicht ändern. „Neu“ legt eine Vorlage an, die genauso aussieht.")
                           : !l ? tr("Diese Einblendung hat noch kein eigenes Layout. Im Reiter „Einblendung“ lässt sich eines beginnen; "
                                     "Farben, Schrift und Logo stehen im Reiter „Stil“.")
                                : tr("Kein Element gewählt. In die Zeichenfläche oder in die Liste links klicken."));
    m_elementkasten->setVisible(e != nullptr);

    // Platzhalter passend zur Einblendung
    const bool mitZeilen = vorlagenzeilen(szene()) > 0;
    m_platzhalter->clear();
    m_platzhalter->addItem(tr("Platzhalter einfügen …"));
    m_bedingungFeld->clear();
    // Tafel und kleine Uhr füllen ihre Platzhalter aus dem Tanz und der Runde am Rand.
    const Videoszene bsp = istRandstueck(m_bild) && layout() ? randszene(szene(), m_bild) : szene();
    for (const Platzhalter &p : vorlagenPlatzhalter(mitZeilen)) {
        const QString jetzt = fuellePlatzhalter(QLatin1Char('{') + p.name + QLatin1Char('}'), bsp, mitZeilen ? 0 : -1);
        m_platzhalter->addItem(QStringLiteral("{%1}  %2%3").arg(p.name, p.beschreibung, jetzt.isEmpty() ? QString() : tr("  – hier: %1").arg(jetzt)), p.name);
        m_bedingungFeld->addItem(QStringLiteral("{%1}").arg(p.name), p.name);
    }
    m_bedingungFeld->addItem(tr("Flagge"), QStringLiteral("flagge"));
    m_bedingungFeld->addItem(tr("Flaggen in der Liste"), QStringLiteral("flaggen"));
    m_bedingungFeld->addItem(tr("Zeile hervorgehoben"), QStringLiteral("hervor"));
    m_bedingungFeld->addItem(tr("jede zweite Zeile"), QStringLiteral("gerade"));
    m_bedingungFeld->addItem(tr("Logo vorhanden"), QStringLiteral("logo"));
    // Mehrere Platzhalter mit Komma kommen aus den mitgelieferten Layouts oder aus einer Datei.
    if (e && !e->bedingungFeld.isEmpty() && m_bedingungFeld->findData(e->bedingungFeld) < 0)
        m_bedingungFeld->addItem(e->bedingungFeld, e->bedingungFeld);

    if (e) {
        const bool baustein = e->art == Elementart::Baustein;
        m_name->setText(e->name);
        m_x->setValue(e->feld.x());
        m_y->setValue(e->feld.y());
        m_b->setValue(e->feld.width());
        m_h->setValue(e->feld.height());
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
        m_text->setText(e->text);
        m_stilschrift->setChecked(e->schrift.isEmpty());
        m_schrift->setEnabled(!e->schrift.isEmpty());
        if (!e->schrift.isEmpty())
            m_schrift->setCurrentFont(QFont(e->schrift));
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
        for (QWidget *w : m_nichtBaustein)
            w->setVisible(!baustein);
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
    m_stilSchrift->setEnabled(v && !stil.schrift.isEmpty());
    if (!stil.schrift.isEmpty())
        m_stilSchrift->setCurrentFont(QFont(stil.schrift));
    m_ohnePlatte->setChecked(stil.logoplatte.alpha() == 0);
    const QImage logo = stil.logo.isEmpty() ? QImage() : vorlagenbild(stil.logo, aktuell());
    m_logoInfo->setText(stil.logo.isEmpty() ? tr("aus dem Steuerfenster") : tr("%1 × %2 Bildpunkte").arg(logo.width()).arg(logo.height()));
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
    m_spielzeit = -1;
    m_takt->stop();
    zustandGeaendert();
}

void VideoEditor::zeigeVorlage(const QString &kennung)
{
    if (kennung == m_z.kennung)
        return;
    m_z.kennung = kennung;
    if (!aktuell())
        m_z.kennung.clear();
    m_z.auswahl = -1;
    zustandGeaendert();
}

QString VideoEditor::eindeutigerName(const QString &basis) const
{
    QString name = basis;
    for (int n = 2; std::any_of(m_z.vorlagen.begin(), m_z.vorlagen.end(), [&name](const Videovorlage &v) { return v.name == name; }); ++n)
        name = QStringLiteral("%1 %2").arg(basis).arg(n);
    return name;
}

void VideoEditor::neueVorlage()
{
    aendere(tr("Neue Vorlage"), [this](Zustand &z) {
        Videovorlage v;
        v.kennung = neueVorlagenkennung();
        v.name = eindeutigerName(tr("Eigene Vorlage"));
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
    if (!aktuell())
        return;
    aendere(tr("Vorlage kopieren"), [this](Zustand &z) {
        Videovorlage v = *aktuell();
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
    meldeVorlageAn(v);
    aendere(tr("Vorlage laden"), [this, &v](Zustand &z) {
        v.kennung = neueVorlagenkennung();
        v.name = eindeutigerName(v.name.isEmpty() ? tr("Geladene Vorlage") : v.name);
        z.vorlagen << v;
        z.kennung = v.kennung;
        z.auswahl = -1;
    });
    return true;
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
        l->elemente.removeAt(z.auswahl);
        z.auswahl = -1;
    });
}

void VideoEditor::dupliziere()
{
    aendere(tr("Element duplizieren"), [this](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (!l || z.auswahl < 0 || z.auswahl >= l->elemente.size() || l->elemente.at(z.auswahl).art == Elementart::Baustein)
            return;
        Vorlagenelement e = l->elemente.at(z.auswahl);
        e.feld.translate(24, 24);
        if (!e.name.isEmpty())
            e.name = tr("%1 (Kopie)").arg(e.name);
        l->elemente.insert(z.auswahl + 1, e);
        ++z.auswahl;
    });
}

void VideoEditor::kopiere()
{
    const Vorlagenlayout *l = layout();
    const Videovorlage *v = aktuell();
    if (!l || !v || m_z.auswahl < 0 || m_z.auswahl >= l->elemente.size())
        return;
    m_ablage = l->elemente.at(m_z.auswahl);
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
    if (neu == m_z.auswahl)
        return;
    m_z.auswahl = neu; // die Auswahl ist kein Schritt zum Rückgängigmachen
    zustandGeaendert();
}

void VideoEditor::setzeFeld(int index, const QRectF &feld)
{
    aendere(tr("Lage"), [this, index, feld](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (l && index >= 0 && index < l->elemente.size() && feld.width() >= 1 && feld.height() >= 1)
            l->elemente[index].feld = feld;
    }, QStringLiteral("feld"));
}

void VideoEditor::aendereElement(const QString &text, const std::function<void(Vorlagenelement &)> &f, const QString &schluessel)
{
    aendere(text, [this, &f](Zustand &z) {
        Vorlagenlayout *l = layoutIn(z);
        if (l && z.auswahl >= 0 && z.auswahl < l->elemente.size())
            f(l->elemente[z.auswahl]);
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
        const Videovorlage *v = aktuell();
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
    nimmGekuerzteTexte();
    bild(QSize(960, 540)); // zählt, was im stehenden Bild gekürzt wird
    const QStringList kurz = nimmGekuerzteTexte();
    if (videoBrauchtAlpha(szene(), gestaltung()))
        h << tr("Halbdurchsichtig: Diese Einblendung geht sauber nur über NDI oder über SDI mit Key und Fill hinaus. Über eine "
                "Key-Farbe gäbe es Farbsäume.");
    if (const Vorlagenlayout *l = layout())
        if (const QStringList aussen = elementeAusserhalb(*l); !aussen.isEmpty())
            h << tr("Über den Sicherheitsrand (gelb) hinaus: %1. Am Rand schneiden manche Bildschirme ab.").arg(aussen.join(QStringLiteral(", ")));
    if (!kurz.isEmpty())
        h << tr("Mit „…“ gekürzt: %1").arg(kurz.first());
    h << vorlagenmaengel(szene());
    return h.join(QLatin1Char('\n'));
}

void VideoEditor::reject()
{
    if (m_z.vorlagen != m_anfang.vorlagen
        && Systemmeldung::question(this, tr("Videovorlagen"), tr("Die Änderungen an den Vorlagen verwerfen?"),
                                   Systemmeldung::Knoepfe(QMessageBox::Discard | QMessageBox::Cancel), QMessageBox::Cancel)
               != QMessageBox::Discard)
        return;
    QDialog::reject();
}

} // namespace tz
