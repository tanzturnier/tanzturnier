#include "designer.h"

#include "anzeigenamen.h"
#include "systemfarben.h"
#include "umbruchzeile.h"

#include "daten/layoutdatei.h"
#include "druckoptionen.h"
#include "vorschau.h"
#include "systemmeldung.h"

#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

// Auswahlmarke auf dem Blatt: Akzentfarbe des Systems (Oberfläche, wird nicht gedruckt).
QColor marke() { return akzentfarbe(); }
const QColor kRahmenhilfe(0xB0, 0xB8, 0xC4);
const QColor kRaster(0xE3, 0xE7, 0xED);
const QColor kRasterStark(0xC9, 0xD0, 0xDA);

QString qs(const std::string &s) { return QString::fromStdString(s); }

double rastere(double wert, double raster) { return std::round(wert / raster) * raster; }

// Blatt mit Schatten, Hintergrundbild und Raster.
class SeitenItem : public QGraphicsItem {
public:
    SeitenItem(double b, double h, QImage hintergrund, bool hgGedruckt, bool raster, double rasterMm)
        : m_b(b)
        , m_h(h)
        , m_hg(std::move(hintergrund))
        , m_hgGedruckt(hgGedruckt)
        , m_raster(raster)
        , m_rasterMm(rasterMm)
    {
        setZValue(-1000);
    }
    QRectF boundingRect() const override { return QRectF(-1, -1, m_b + 3, m_h + 3); }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0, 0, 0, 40));
        p->drawRect(QRectF(1.2, 1.2, m_b, m_h));
        p->setBrush(Qt::white);
        p->drawRect(QRectF(0, 0, m_b, m_h));
        if (!m_hg.isNull()) {
            // Nicht mitgedruckt (Vordruck): blasser, damit der Unterschied sichtbar bleibt.
            p->setOpacity(m_hgGedruckt ? 1.0 : 0.55);
            p->drawImage(QRectF(0, 0, m_b, m_h), m_hg);
            p->setOpacity(1.0);
        }
        if (m_raster) {
            for (double x = m_rasterMm; x < m_b; x += m_rasterMm) {
                const bool stark = std::fmod(std::round(x), 10 * m_rasterMm) == 0;
                p->setPen(QPen(stark ? kRasterStark : kRaster, 0));
                p->drawLine(QPointF(x, 0), QPointF(x, m_h));
            }
            for (double y = m_rasterMm; y < m_h; y += m_rasterMm) {
                const bool stark = std::fmod(std::round(y), 10 * m_rasterMm) == 0;
                p->setPen(QPen(stark ? kRasterStark : kRaster, 0));
                p->drawLine(QPointF(0, y), QPointF(m_b, y));
            }
        }
        p->setPen(QPen(kRahmenhilfe, 0));
        p->setBrush(Qt::NoBrush);
        p->drawRect(QRectF(0, 0, m_b, m_h));
    }

private:
    double m_b, m_h;
    QImage m_hg;
    bool m_hgGedruckt, m_raster;
    double m_rasterMm;
};

// Ein Objekt des Layouts: zeichnet sich wie im Druck, ziehen verschiebt,
// der Griff rechts unten ändert die Größe. Änderungen gehen erst nach dem
// Loslassen (verzögert) an den Designer, der die Szene neu aufbaut.
class ObjektItem : public QGraphicsItem {
public:
    ObjektItem(LayoutDesigner *d, int index, const LayoutObjekt &o)
        : m_d(d)
        , m_index(index)
        , m_art(o.art)
        , m_groesse(o.b, o.h)
    {
        setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
        setPos(o.x, o.y);
        setZValue(index);
        setAcceptHoverEvents(true);
    }
    int index() const { return m_index; }
    QRectF flaeche() const { return QRectF(QPointF(0, 0), m_groesse).normalized(); }
    QRectF boundingRect() const override
    {
        const double g = griff();
        return flaeche().adjusted(-1.5, -1.5, 1.5 + g, 1.5 + g);
    }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        FreiesFeld f = m_d->feldFuer(m_index);
        f.b = m_groesse.width();
        if (f.linie)
            f.y = m_groesse.height() - 1;
        else
            f.h = m_groesse.height();
        p->save();
        QPaintDevice *geraet = p->device();
        const double mm = geraet ? geraet->logicalDpiX() / 25.4 : 72 / 25.4;
        p->scale(1 / mm, 1 / mm);
        if (geraet)
            zeichneFreiesFeld(*p, f, mm, *geraet);
        p->restore();
        // Hilfsrahmen um Text- und Bildfelder (wird nicht gedruckt).
        if (m_art == LayoutObjektArt::Text || m_art == LayoutObjektArt::Bild) {
            p->setPen(QPen(kRahmenhilfe, 0, Qt::DotLine));
            p->setBrush(Qt::NoBrush);
            p->drawRect(flaeche());
            if (f.text.isEmpty() && f.bild.isEmpty()) {
                p->setPen(kRahmenhilfe);
                QFont s = p->font();
                s.setPointSizeF(3);
                p->setFont(s);
                p->drawText(flaeche(), Qt::AlignCenter, QObject::tr("(leer)"));
            }
        }
        if (isSelected()) {
            p->setPen(QPen(marke(), 0, Qt::DashLine));
            p->setBrush(Qt::NoBrush);
            p->drawRect(flaeche().adjusted(-0.6, -0.6, 0.6, 0.6));
            const double g = griff();
            p->setPen(QPen(Qt::white, 0));
            p->setBrush(marke());
            p->drawRect(QRectF(m_groesse.width() - g / 2, m_groesse.height() - g / 2, g, g));
        }
    }

protected:
    QVariant itemChange(GraphicsItemChange c, const QVariant &wert) override
    {
        if (c == ItemPositionChange && m_d->raster() && !m_ziehtGroesse) {
            const QPointF p = wert.toPointF();
            return QPointF(rastere(p.x(), m_d->rasterMm()), rastere(p.y(), m_d->rasterMm()));
        }
        if (c == ItemSelectedHasChanged)
            update();
        return QGraphicsItem::itemChange(c, wert);
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *e) override
    {
        setCursor(aufGriff(e->pos()) ? Qt::SizeFDiagCursor : Qt::SizeAllCursor);
    }
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override
    {
        m_start = pos();
        if (isSelected() && aufGriff(e->pos())) {
            m_ziehtGroesse = true;
            e->accept();
            return;
        }
        QGraphicsItem::mousePressEvent(e);
    }
    void mouseMoveEvent(QGraphicsSceneMouseEvent *e) override
    {
        if (!m_ziehtGroesse) {
            QGraphicsItem::mouseMoveEvent(e);
            return;
        }
        double r = e->pos().x(), u = e->pos().y();
        if (m_d->raster()) { // rechte untere Ecke aufs Raster
            r = rastere(pos().x() + r, m_d->rasterMm()) - pos().x();
            u = rastere(pos().y() + u, m_d->rasterMm()) - pos().y();
        }
        const double mindest = m_art == LayoutObjektArt::Linie ? 0 : 1;
        prepareGeometryChange();
        m_groesse = QSizeF(std::max(m_art == LayoutObjektArt::Linie ? 0.0 : 1.0, r), std::max(mindest, u));
        update();
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *e) override
    {
        LayoutDesigner *d = m_d;
        const int i = m_index;
        if (m_ziehtGroesse) {
            m_ziehtGroesse = false;
            const QSizeF g = m_groesse;
            QTimer::singleShot(0, d, [d, i, g] { d->setzeGroesse(i, g.width(), g.height()); });
            e->accept();
            return;
        }
        QGraphicsItem::mouseReleaseEvent(e);
        if (pos() != m_start) {
            const QPointF p = pos();
            QTimer::singleShot(0, d, [d, i, p] { d->verschiebe(i, p.x(), p.y()); });
        }
    }

private:
    double griff() const
    {
        // 9 Bildpunkte in der Ansicht, in mm der Szene.
        if (scene() && !scene()->views().isEmpty()) {
            const double s = scene()->views().front()->transform().m11();
            if (s > 0)
                return 9 / s;
        }
        return 2.5;
    }
    bool aufGriff(const QPointF &p) const
    {
        const double g = griff();
        return QRectF(m_groesse.width() - g, m_groesse.height() - g, 2 * g, 2 * g).contains(p);
    }

    LayoutDesigner *m_d;
    int m_index;
    LayoutObjektArt m_art;
    QSizeF m_groesse;
    QPointF m_start;
    bool m_ziehtGroesse = false;
};

QString artName(LayoutArt a) { return a == LayoutArt::Urkunde ? QObject::tr("Urkunde") : QObject::tr("Startnummer"); }

} // namespace

// Rückgängig: Zustand vorher/nachher (alle Layouts, gezeigtes Profil, Auswahl).
// Gleiche Eigenschaft desselben Objekts nacheinander (Tippen, Pfeiltasten)
// wird zu einem Schritt zusammengefasst.
class LayoutDesigner::Befehl : public QUndoCommand {
public:
    Befehl(LayoutDesigner *d, Zustand vorher, Zustand nachher, const QString &text, QString schluessel)
        : QUndoCommand(text)
        , m_d(d)
        , m_vorher(std::move(vorher))
        , m_nachher(std::move(nachher))
        , m_schluessel(std::move(schluessel))
    {
    }
    int id() const override { return m_schluessel.isEmpty() ? -1 : 1; }
    bool mergeWith(const QUndoCommand *anderer) override
    {
        const auto *b = static_cast<const Befehl *>(anderer);
        if (b->m_schluessel != m_schluessel)
            return false;
        m_nachher = b->m_nachher;
        return true;
    }
    void redo() override { m_d->setzeZustand(m_nachher); }
    void undo() override { m_d->setzeZustand(m_vorher); }

private:
    LayoutDesigner *m_d;
    Zustand m_vorher, m_nachher;
    QString m_schluessel;
};

// Aufbau des Fensters; die Felder entstehen in der Reihenfolge, in der die Tabulatortaste sie erreicht.
struct LayoutDesigner::Aufbau {
    Q_DECLARE_TR_FUNCTIONS(tz::LayoutDesigner)
public:
    // Die Eingabetaste in einem Feld soll keinen Knopf auslösen.
    static QPushButton *druckknopf(const QString &text, LayoutDesigner *d)
    {
        auto *b = new QPushButton(text, d);
        b->setAutoDefault(false);
        return b;
    }
    // Mit großer Schrift rückt ein Feld unter seine Beschriftung, statt das Fenster zu verbreitern.
    static QFormLayout *formular(QWidget *w)
    {
        auto *f = new QFormLayout(w);
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
        return f;
    }
    static void umbenennen(LayoutDesigner *d)
    {
        const Layout *a = d->aktuell();
        if (!a)
            return;
        bool angenommen = false;
        const QString name =
            QInputDialog::getText(d, tr("Layout umbenennen"), tr("Name"), QLineEdit::Normal, qs(a->name), &angenommen);
        if (angenommen && !name.trimmed().isEmpty())
            d->benenneUm(name.trimmed());
    }

    static void speichereAlsVorlage(LayoutDesigner *d)
    {
        const Layout *a = d->aktuell();
        if (!a)
            return;
        QDir().mkpath(vorlagenOrdner());
        const QString pfad = QFileDialog::getSaveFileName(d, tr("Als Vorlage speichern"),
                                                          QDir(vorlagenOrdner()).filePath(qs(a->name) + ".json"),
                                                          tr("Layout-Vorlagen (*.json)"));
        QString fehler;
        if (!pfad.isEmpty() && !d->speichereVorlage(pfad, &fehler))
            Systemmeldung::warning(d, tr("Vorlage"), tr("Die Vorlage ließ sich nicht speichern:\n%1").arg(kernText(fehler)));
    }

    static void ladeAusVorlage(LayoutDesigner *d)
    {
        const QString pfad = QFileDialog::getOpenFileName(d, tr("Aus Vorlage laden"), vorlagenOrdner(),
                                                          tr("Layout-Vorlagen (*.json)"));
        QString fehler;
        if (!pfad.isEmpty() && !d->ladeVorlage(pfad, &fehler))
            Systemmeldung::warning(d, tr("Vorlage"), kernText(fehler));
    }

    // Layouts der Veranstaltung (links).
    static QGroupBox *profilkasten(LayoutDesigner *d)
    {
        d->m_profile = new QListWidget(d);
        d->m_profile->setAccessibleName(tr("Layouts"));
        QPushButton *neu = druckknopf(tr("Neu"), d);
        neu->setToolTip(tr("Neues Layout aus der festen Ausgabe (Ausgangspunkt zum Anpassen)"));
        QPushButton *kopie = druckknopf(tr("Kopieren"), d);
        QPushButton *umbenennen = druckknopf(tr("Umbenennen …"), d);
        QPushButton *loeschen = druckknopf(tr("Löschen"), d);
        QPushButton *vorlageSpeichern = druckknopf(tr("Als Vorlage speichern …"), d);
        QPushButton *vorlageLaden = druckknopf(tr("Aus Vorlage laden …"), d);
        auto *profilKasten = new QGroupBox(tr("Layouts"), d);
        auto *pl = new QVBoxLayout(profilKasten);
        pl->addWidget(d->m_profile, 1);
        auto *pk1 = new QHBoxLayout;
        pk1->addWidget(neu);
        pk1->addWidget(kopie);
        pl->addLayout(pk1);
        auto *pk2 = new QHBoxLayout;
        pk2->addWidget(umbenennen);
        pk2->addWidget(loeschen);
        pl->addLayout(pk2);
        pl->addWidget(vorlageSpeichern);
        pl->addWidget(vorlageLaden);
        auto *phinweis = new QLabel(tr("Layouts gehören zur Veranstaltung. Vorlagen liegen als Datei im Benutzerordner "
                                       "und lassen sich in andere Veranstaltungen laden."),
                                    d);
        phinweis->setObjectName(QStringLiteral("hinweis"));
        phinweis->setWordWrap(true);
        pl->addWidget(phinweis);
        QObject::connect(neu, &QPushButton::clicked, d, &LayoutDesigner::neuesProfil);
        QObject::connect(kopie, &QPushButton::clicked, d, &LayoutDesigner::kopiereProfil);
        QObject::connect(loeschen, &QPushButton::clicked, d, &LayoutDesigner::loescheProfil);
        QObject::connect(umbenennen, &QPushButton::clicked, d, [d] { Aufbau::umbenennen(d); });
        QObject::connect(vorlageSpeichern, &QPushButton::clicked, d, [d] { speichereAlsVorlage(d); });
        QObject::connect(vorlageLaden, &QPushButton::clicked, d, [d] { ladeAusVorlage(d); });
        QObject::connect(d->m_profile, &QListWidget::currentRowChanged, d, [d](int) {
            if (d->m_laden || !d->m_profile->currentItem())
                return;
            d->zeigeProfil(d->m_profile->currentItem()->data(Qt::UserRole).toString().toStdString());
        });
        return profilKasten;
    }

    static QToolBar *werkzeugleiste(LayoutDesigner *d)
    {
        auto *leiste = new QToolBar(d);
        leiste->addAction(tr("Text"), d, [d] { d->fuegeEin(LayoutObjektArt::Text); })
            ->setToolTip(tr("Textfeld einfügen (mit Platzhaltern wie {name})"));
        leiste->addAction(tr("Bild …"), d, [d] {
            const QString pfad = QFileDialog::getOpenFileName(d, tr("Bild wählen"), QString(),
                                                              tr("Bilder (*.png *.jpg *.jpeg)"));
            if (!pfad.isEmpty() && !d->fuegeBildEin(pfad))
                Systemmeldung::warning(d, tr("Bild"), tr("Das Bild lässt sich nicht lesen."));
        });
        leiste->addAction(tr("Linie"), d, [d] { d->fuegeEin(LayoutObjektArt::Linie); });
        leiste->addAction(tr("Rahmen"), d, [d] { d->fuegeEin(LayoutObjektArt::Rahmen); });
        leiste->addSeparator();
        leiste->addAction(tr("Entfernen"), d, &LayoutDesigner::loescheAuswahl)->setToolTip(tr("Gewähltes Objekt entfernen (Entf)"));
        leiste->addAction(tr("Nach vorn"), d, [d] { d->ebene(+1); })->setToolTip(tr("Eine Ebene nach vorn"));
        leiste->addAction(tr("Nach hinten"), d, [d] { d->ebene(-1); })->setToolTip(tr("Eine Ebene nach hinten"));
        leiste->addSeparator();
        // Rückgängig/Wiederholen mit festem Text; was zurückgenommen wird, steht im Tooltip.
        QAction *zurueck = leiste->addAction(tr("Rückgängig"), d->m_verlauf, &QUndoStack::undo);
        zurueck->setShortcut(QKeySequence::Undo);
        zurueck->setEnabled(false);
        QObject::connect(d->m_verlauf, &QUndoStack::canUndoChanged, zurueck, &QAction::setEnabled);
        QObject::connect(d->m_verlauf, &QUndoStack::undoTextChanged, zurueck,
                [zurueck](const QString &t) { zurueck->setToolTip(tr("Rückgängig: %1").arg(t)); });
        QAction *vor = leiste->addAction(tr("Wiederholen"), d->m_verlauf, &QUndoStack::redo);
        vor->setShortcut(QKeySequence::Redo);
        vor->setEnabled(false);
        QObject::connect(d->m_verlauf, &QUndoStack::canRedoChanged, vor, &QAction::setEnabled);
        QObject::connect(d->m_verlauf, &QUndoStack::redoTextChanged, vor,
                [vor](const QString &t) { vor->setToolTip(tr("Wiederholen: %1").arg(t)); });
        return leiste;
    }

    // Womit die Vorschau gefüllt wird, Raster und Vergrößerung.
    static Umbruchzeile *datenzeile(LayoutDesigner *d)
    {
        d->m_rasterWahl = new QCheckBox(tr("Raster 5 mm"), d);
        d->m_rasterWahl->setChecked(true);
        d->m_rasterWahl->setToolTip(tr("Raster zeigen; Objekte rasten beim Ziehen ein"));
        auto knopf = [d](const QString &text, const QString &tipp, const std::function<void()> &f) {
            auto *b = new QToolButton(d);
            b->setText(text);
            b->setToolTip(tipp);
            b->setAutoRaise(true);
            QObject::connect(b, &QToolButton::clicked, d, f);
            return b;
        };
        QToolButton *kleiner = knopf(tr("−"), tr("Verkleinern"), [d] { d->zoome(1 / 1.25); });
        QToolButton *groesser = knopf(tr("+"), tr("Vergrößern"), [d] { d->zoome(1.25); });
        QToolButton *ganz = knopf(tr("Ganze Seite"), tr("Ganze Seite zeigen"), [d] { d->passeEin(); });

        auto *datenZeile = new Umbruchzeile; // bricht um, statt das Fenster breiter als kleine Bildschirme zu machen
        d->m_daten = new QComboBox(d);
        d->m_daten->addItem(tr("Platzhalter zeigen"), -2);
        d->m_daten->addItem(tr("Beispieldaten"), -1);
        for (int i = 0; i < static_cast<int>(d->m_v.turniere.size()); ++i)
            d->m_daten->addItem(tr("Daten: %1").arg(anzeigeBezeichnung(turnierBezeichnung(d->m_v.turniere[static_cast<std::size_t>(i)]))), i);
        d->m_daten->setCurrentIndex(1);
        d->m_daten->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); // Turniertitel können lang sein
        d->m_daten->setMinimumContentsLength(28);
        d->m_sprache = new QComboBox(d);
        d->m_sprache->addItem(QStringLiteral("Deutsch"), static_cast<int>(DruckSprache::Deutsch));
        d->m_sprache->addItem(QStringLiteral("English"), static_cast<int>(DruckSprache::Englisch));
        d->m_sprache->setCurrentIndex(d->m_sprache->findData(static_cast<int>(druckSprache())));
        d->m_sprache->setToolTip(tr("Drucksprache der Vorschau: feste Texte und Platzhalter wie {datum} folgen ihr, "
                                 "eigener Text bleibt, wie er geschrieben ist."));
        const auto zusammen = [d](const QList<QWidget *> &teile) { // bleibt beim Umbruch in einer Zeile
            auto *w = new QWidget(d);
            auto *wl = new QHBoxLayout(w);
            wl->setContentsMargins(0, 0, 0, 0);
            for (QWidget *t : teile)
                wl->addWidget(t);
            return w;
        };
        datenZeile->addWidget(zusammen({new QLabel(tr("Vorschau mit"), d), d->m_daten}));
        datenZeile->addWidget(zusammen({new QLabel(tr("Sprache"), d), d->m_sprache}));
        datenZeile->addSpacing(8);
        datenZeile->addWidget(d->m_rasterWahl);
        datenZeile->addWidget(zusammen({kleiner, groesser, ganz}));

        QObject::connect(d->m_rasterWahl, &QCheckBox::toggled, d, &LayoutDesigner::setzeRaster);
        QObject::connect(d->m_daten, &QComboBox::currentIndexChanged, d, [d] { d->baueSzene(); });
        QObject::connect(d->m_sprache, &QComboBox::currentIndexChanged, d, [d] { d->baueSzene(); });
        return datenZeile;
    }

    static void verbindeBlatt(LayoutDesigner *d, const QPushButton *hgWaehlen, const QPushButton *hgWeg)
    {
        QObject::connect(d->m_format, &QComboBox::currentIndexChanged, d, [d] {
            if (d->m_laden)
                return;
            const auto f = static_cast<Seitenformat>(d->m_format->currentData().toInt());
            d->aendere(tr("Format"), [f](Layout &l) { l.format = f; });
        });
        QObject::connect(d->m_quer, &QCheckBox::toggled, d, [d](bool q) {
            if (!d->m_laden)
                d->aendere(tr("Hoch/quer"), [q](Layout &l) { l.quer = q; });
        });
        QObject::connect(d->m_breite, &QDoubleSpinBox::valueChanged, d, [d](double w) {
            if (!d->m_laden)
                d->aendere(tr("Blattbreite"), [w](Layout &l) { l.breiteMm = w; }, QStringLiteral("blatt-b"));
        });
        QObject::connect(d->m_hoehe, &QDoubleSpinBox::valueChanged, d, [d](double w) {
            if (!d->m_laden)
                d->aendere(tr("Blatthöhe"), [w](Layout &l) { l.hoeheMm = w; }, QStringLiteral("blatt-h"));
        });
        QObject::connect(hgWaehlen, &QPushButton::clicked, d, [d] {
            const QString pfad = QFileDialog::getOpenFileName(d, tr("Hintergrund wählen"), QString(),
                                                              tr("Bilder (*.png *.jpg *.jpeg)"));
            if (!pfad.isEmpty() && !d->setzeHintergrund(pfad))
                Systemmeldung::warning(d, tr("Hintergrund"), tr("Das Bild lässt sich nicht lesen."));
        });
        QObject::connect(hgWeg, &QPushButton::clicked, d, [d] {
            d->aendere(tr("Hintergrund entfernen"), [](Layout &l) { l.hintergrund.clear(); });
        });
        QObject::connect(d->m_hgDrucken, &QCheckBox::toggled, d, [d](bool an) {
            if (!d->m_laden)
                d->aendere(tr("Hintergrund mitdrucken"), [an](Layout &l) { l.hintergrundDrucken = an; });
        });
    }

    // Blatt und Hintergrund (rechts oben).
    static QGroupBox *blattkasten(LayoutDesigner *d)
    {
        auto *seite = new QGroupBox(tr("Blatt"), d);
        QFormLayout *sf = formular(seite);
        d->m_format = new QComboBox(d);
        d->m_format->addItem(tr("A4"), static_cast<int>(Seitenformat::A4));
        d->m_format->addItem(tr("A5"), static_cast<int>(Seitenformat::A5));
        d->m_format->addItem(tr("Eigene Maße"), static_cast<int>(Seitenformat::Eigen));
        d->m_quer = new QCheckBox(tr("quer"), d);
        auto *fz = new QHBoxLayout;
        fz->addWidget(d->m_format, 1);
        fz->addWidget(d->m_quer);
        sf->addRow(tr("Format"), fz);
        d->m_breite = new QDoubleSpinBox(d);
        d->m_hoehe = new QDoubleSpinBox(d);
        for (QDoubleSpinBox *s : {d->m_breite, d->m_hoehe}) {
            s->setRange(20, 1000);
            s->setDecimals(1);
            s->setSuffix(tr(" mm"));
        }
        auto *mz = new QHBoxLayout;
        mz->addWidget(d->m_breite);
        mz->addWidget(new QLabel(QStringLiteral("×"), d));
        mz->addWidget(d->m_hoehe);
        sf->addRow(tr("Maße"), mz);
        d->m_hgInfo = new QLabel(d);
        d->m_hgInfo->setWordWrap(true);
        QPushButton *hgWaehlen = druckknopf(tr("Hintergrund …"), d);
        hgWaehlen->setToolTip(tr("Eingescanntes Urkundenbild oder Vordruck als Hintergrund"));
        QPushButton *hgWeg = druckknopf(tr("Entfernen"), d);
        auto *hz = new QHBoxLayout;
        hz->addWidget(hgWaehlen);
        hz->addWidget(hgWeg);
        sf->addRow(tr("Hintergrund"), hz);
        sf->addRow(QString(), d->m_hgInfo);
        d->m_hgDrucken = new QCheckBox(tr("Hintergrund mitdrucken"), d);
        d->m_hgDrucken->setToolTip(tr("Aus: Das Bild dient nur als Lagehilfe im Designer (Druck auf den Vordruck). "
                                   "An: Es wird auf weißes Papier mitgedruckt."));
        sf->addRow(QString(), d->m_hgDrucken);
        verbindeBlatt(d, hgWaehlen, hgWeg);
        return seite;
    }

    // Ändert das gewählte Objekt; gleiche `schluessel` werden beim Rückgängigmachen zusammengefasst.
    static void aendereObjekt(LayoutDesigner *d, const QString &text, const std::function<void(LayoutObjekt &)> &f, const QString &schluessel = {})
    {
        if (d->m_laden || d->m_auswahl < 0)
            return;
        const int i = d->m_auswahl;
        d->aendere(text, [i, f](Layout &l) { f(l.objekte[static_cast<std::size_t>(i)]); },
                schluessel.isEmpty() ? QString() : QStringLiteral("%1:%2").arg(schluessel).arg(i));
    }

    static void lagefelder(LayoutDesigner *d, QFormLayout *of)
    {
        d->m_x = new QDoubleSpinBox(d);
        d->m_y = new QDoubleSpinBox(d);
        d->m_b = new QDoubleSpinBox(d);
        d->m_h = new QDoubleSpinBox(d);
        for (QDoubleSpinBox *s : {d->m_x, d->m_y, d->m_b, d->m_h}) {
            s->setRange(-99, 999);
            s->setDecimals(1);
            s->setSuffix(tr(" mm"));
        }
        auto *lage = new QHBoxLayout;
        lage->addWidget(d->m_x);
        lage->addWidget(d->m_y);
        of->addRow(tr("Links, oben"), lage);
        auto *groesse = new QHBoxLayout;
        groesse->addWidget(d->m_b);
        groesse->addWidget(d->m_h);
        of->addRow(tr("Breite, Höhe"), groesse);
        auto geo = [d](QDoubleSpinBox *s, const char *was, double LayoutObjekt::*feld) {
            QObject::connect(s, &QDoubleSpinBox::valueChanged, d, [d, was, feld](double w) {
                if (d->m_laden || d->m_auswahl < 0)
                    return;
                const int i = d->m_auswahl;
                d->aendere(tr("Lage/Größe"), [i, feld, w](Layout &l) { l.objekte[static_cast<std::size_t>(i)].*feld = w; },
                        QStringLiteral("%1:%2").arg(QLatin1String(was)).arg(i));
            });
        };
        geo(d->m_x, "x", &LayoutObjekt::x);
        geo(d->m_y, "y", &LayoutObjekt::y);
        geo(d->m_b, "b", &LayoutObjekt::b);
        geo(d->m_h, "h", &LayoutObjekt::h);
    }

    static void schriftfelder(LayoutDesigner *d, QFormLayout *tf)
    {
        d->m_schrift = new QFontComboBox(d);
        d->m_schrift->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        d->m_schrift->setMinimumContentsLength(10);
        tf->addRow(tr("Schrift"), d->m_schrift);
        d->m_punkt = new QDoubleSpinBox(d);
        d->m_punkt->setRange(0, 400);
        d->m_punkt->setDecimals(1);
        d->m_punkt->setSuffix(tr(" pt"));
        d->m_punkt->setSpecialValueText(tr("passend zum Feld"));
        d->m_fett = new QCheckBox(tr("fett"), d);
        d->m_kursiv = new QCheckBox(tr("kursiv"), d);
        auto *sz = new QHBoxLayout;
        sz->addWidget(d->m_punkt, 1);
        sz->addWidget(d->m_fett);
        sz->addWidget(d->m_kursiv);
        tf->addRow(tr("Größe"), sz);
        d->m_waagrecht = new QComboBox(d);
        d->m_waagrecht->addItem(tr("links"), layoutausrichtung::links);
        d->m_waagrecht->addItem(tr("mittig"), layoutausrichtung::mitte);
        d->m_waagrecht->addItem(tr("rechts"), layoutausrichtung::rechts);
        d->m_senkrecht = new QComboBox(d);
        d->m_senkrecht->addItem(tr("oben"), layoutausrichtung::oben);
        d->m_senkrecht->addItem(tr("mittig"), layoutausrichtung::vmitte);
        d->m_senkrecht->addItem(tr("unten"), layoutausrichtung::unten);
        auto *az = new QHBoxLayout;
        az->addWidget(d->m_waagrecht);
        az->addWidget(d->m_senkrecht);
        tf->addRow(tr("Ausrichtung"), az);
        QObject::connect(d->m_schrift, &QFontComboBox::currentFontChanged, d, [d](const QFont &f) {
            const std::string familie = f.family().toStdString();
            aendereObjekt(d, tr("Schrift"), [familie](LayoutObjekt &o) { o.schrift = familie; });
        });
        QObject::connect(d->m_punkt, &QDoubleSpinBox::valueChanged, d, [d](double w) {
            aendereObjekt(d, tr("Schriftgröße"), [w](LayoutObjekt &o) { o.punkt = w; }, QStringLiteral("punkt"));
        });
        QObject::connect(d->m_fett, &QCheckBox::toggled, d,
                [d](bool an) { aendereObjekt(d, tr("Fett"), [an](LayoutObjekt &o) { o.fett = an; }); });
        QObject::connect(d->m_kursiv, &QCheckBox::toggled, d, [d](bool an) {
            aendereObjekt(d, tr("Kursiv"), [an](LayoutObjekt &o) { o.kursiv = an; });
        });
        auto ausrichtung = [d] {
            const int a = d->m_waagrecht->currentData().toInt() | d->m_senkrecht->currentData().toInt();
            aendereObjekt(d, tr("Ausrichtung"), [a](LayoutObjekt &o) { o.ausrichtung = a; });
        };
        QObject::connect(d->m_waagrecht, &QComboBox::currentIndexChanged, d, ausrichtung);
        QObject::connect(d->m_senkrecht, &QComboBox::currentIndexChanged, d, ausrichtung);
    }

    static void textfelder(LayoutDesigner *d, QFormLayout *of)
    {
        d->m_textTeil = new QWidget(d);
        QFormLayout *tf = formular(d->m_textTeil);
        tf->setContentsMargins(0, 0, 0, 0);
        d->m_text = new QPlainTextEdit(d);
        d->m_text->setMaximumHeight(90);
        d->m_text->setAccessibleName(tr("Text"));
        tf->addRow(tr("Text"), d->m_text);
        d->m_platzhalter = new QComboBox(d);
        d->m_platzhalter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        d->m_platzhalter->setMinimumContentsLength(10);
        d->m_platzhalter->addItem(tr("Platzhalter einfügen …"));
        for (const auto &p : layoutPlatzhalter(d->m_art))
            d->m_platzhalter->addItem(QStringLiteral("{%1} – %2").arg(p.first, kernText(p.second)), p.first);
        tf->addRow(QString(), d->m_platzhalter);
        schriftfelder(d, tf);
        of->addRow(d->m_textTeil);
        QObject::connect(d->m_text, &QPlainTextEdit::textChanged, d, [d] {
            if (!d->m_laden)
                d->setzeText(d->m_text->toPlainText());
        });
        QObject::connect(d->m_platzhalter, &QComboBox::activated, d, [d](int i) {
            if (i <= 0)
                return;
            d->m_text->insertPlainText(QStringLiteral("{%1}").arg(d->m_platzhalter->itemData(i).toString()));
            d->m_platzhalter->setCurrentIndex(0);
            d->m_text->setFocus();
        });
    }

    static void farbfeld(LayoutDesigner *d, QFormLayout *of)
    {
        d->m_farbe = new QLineEdit(d);
        d->m_farbe->setPlaceholderText(QStringLiteral("#000000"));
        QPushButton *farbWahl = druckknopf(tr("…"), d);
        farbWahl->setToolTip(tr("Farbe wählen"));
        auto *fz2 = new QHBoxLayout;
        fz2->addWidget(d->m_farbe, 1);
        fz2->addWidget(farbWahl);
        of->addRow(tr("Farbe"), fz2);
        QObject::connect(d->m_farbe, &QLineEdit::editingFinished, d, [d] {
            const QString t = d->m_farbe->text().trimmed();
            if (!QColor::isValidColorName(t))
                return;
            const std::string farbe = QColor(t).name().toStdString();
            aendereObjekt(d, tr("Farbe"), [farbe](LayoutObjekt &o) { o.farbe = farbe; });
        });
        QObject::connect(farbWahl, &QPushButton::clicked, d, [d] {
            const QColor c = QColorDialog::getColor(QColor(d->m_farbe->text()), d, tr("Farbe wählen"));
            if (!c.isValid())
                return;
            const std::string farbe = c.name().toStdString();
            aendereObjekt(d, tr("Farbe"), [farbe](LayoutObjekt &o) { o.farbe = farbe; });
        });
    }

    static void strichfeld(LayoutDesigner *d, QFormLayout *of)
    {
        d->m_strichTeil = new QWidget(d);
        QFormLayout *stf = formular(d->m_strichTeil);
        stf->setContentsMargins(0, 0, 0, 0);
        d->m_strich = new QDoubleSpinBox(d);
        d->m_strich->setRange(0, 10);
        d->m_strich->setDecimals(2);
        d->m_strich->setSingleStep(0.05);
        d->m_strich->setSuffix(tr(" mm"));
        d->m_strich->setSpecialValueText(tr("Vorgabe"));
        stf->addRow(tr("Strichstärke"), d->m_strich);
        of->addRow(d->m_strichTeil);
        QObject::connect(d->m_strich, &QDoubleSpinBox::valueChanged, d, [d](double w) {
            aendereObjekt(d, tr("Strichstärke"), [w](LayoutObjekt &o) { o.strichMm = w; }, QStringLiteral("strich"));
        });
    }

    static void waehleAnderesBild(LayoutDesigner *d)
    {
        const QString pfad = QFileDialog::getOpenFileName(d, tr("Bild wählen"), QString(),
                                                          tr("Bilder (*.png *.jpg *.jpeg)"));
        LayoutBild b;
        if (pfad.isEmpty() || !layoutBildAusDatei(pfad, b))
            return;
        if (!findeLayoutBild(d->m_bilder, b.kennung))
            d->m_bilder.push_back(b);
        const std::string k = b.kennung;
        aendereObjekt(d, tr("Bild"), [k](LayoutObjekt &o) { o.bild = k; });
    }

    static void bildfeld(LayoutDesigner *d, QFormLayout *of)
    {
        d->m_bildTeil = new QWidget(d);
        auto *bl = new QHBoxLayout(d->m_bildTeil);
        bl->setContentsMargins(0, 0, 0, 0);
        QPushButton *anderesBild = druckknopf(tr("Anderes Bild …"), d);
        bl->addWidget(anderesBild);
        bl->addStretch();
        of->addRow(d->m_bildTeil);
        QObject::connect(anderesBild, &QPushButton::clicked, d, [d] { waehleAnderesBild(d); });
    }

    // Eigenschaften des gewählten Objekts (rechts).
    static QGroupBox *objektkasten(LayoutDesigner *d)
    {
        d->m_eigenschaften = new QStackedWidget(d);
        auto *leer = new QLabel(tr("Kein Objekt gewählt.\n\nEin Objekt anklicken oder oben einfügen. Ziehen verschiebt, "
                                   "der Griff rechts unten ändert die Größe, Pfeiltasten verschieben um 1 mm "
                                   "(mit Umschalt um 5 mm)."),
                                d);
        leer->setWordWrap(true);
        leer->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        leer->setObjectName(QStringLiteral("hinweis"));
        d->m_eigenschaften->addWidget(leer);
        auto *objekt = new QWidget(d);
        QFormLayout *of = formular(objekt);
        lagefelder(d, of);
        textfelder(d, of);
        farbfeld(d, of);
        strichfeld(d, of);
        bildfeld(d, of);
        auto *objektSeite = new QWidget(d); // Formular oben, Rest frei (nicht auseinanderziehen)
        auto *os = new QVBoxLayout(objektSeite);
        os->setContentsMargins(0, 0, 0, 0);
        os->addWidget(objekt);
        os->addStretch(1);
        d->m_eigenschaften->addWidget(objektSeite);

        auto *objektKasten = new QGroupBox(tr("Objekt"), d);
        auto *ok = new QVBoxLayout(objektKasten);
        ok->addWidget(d->m_eigenschaften);
        return objektKasten;
    }

    static QHBoxLayout *fusszeile(LayoutDesigner *d)
    {
        d->m_status = new QLabel(d);
        d->m_status->setObjectName(QStringLiteral("hinweis"));
        d->m_rasterDruck = new QCheckBox(tr("Raster im Testdruck"), d);
        d->m_rasterDruck->setToolTip(tr("Druckt das 5-mm-Raster mit: zum Ausmessen der Lage auf dem Vordruck"));
        QPushButton *testdruckKnopf = druckknopf(tr("Testdruck …"), d);
        testdruckKnopf->setToolTip(tr("Druckvorschau des gezeigten Layouts; gedruckt wird erst dort"));
        auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, d);
        knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
        // Eingabetaste in einem Feld soll nicht den ganzen Designer schließen.
        for (QAbstractButton *b : knoepfe->buttons())
            if (auto *k = qobject_cast<QPushButton *>(b)) {
                k->setAutoDefault(false);
                k->setDefault(false);
            }
        auto *fuss = new QHBoxLayout;
        fuss->addWidget(d->m_status, 1);
        fuss->addWidget(d->m_rasterDruck);
        fuss->addWidget(testdruckKnopf);
        fuss->addWidget(knoepfe);
        QObject::connect(knoepfe, &QDialogButtonBox::accepted, d, &QDialog::accept);
        QObject::connect(knoepfe, &QDialogButtonBox::rejected, d, &QDialog::reject);
        QObject::connect(testdruckKnopf, &QPushButton::clicked, d,
                [d] { zeigeVorschau({d->testdruck()}, d, QStringLiteral("Testdruck.pdf")); });
        return fuss;
    }

    static void uebernimmSzenenauswahl(LayoutDesigner *d)
    {
        if (d->m_laden)
            return;
        int gewaehlt = -1;
        for (QGraphicsItem *i : d->m_szene->selectedItems())
            if (auto *o = dynamic_cast<ObjektItem *>(i))
                gewaehlt = o->index();
        if (gewaehlt != d->m_auswahl) {
            d->m_auswahl = gewaehlt;
            d->ladeEigenschaften();
        }
    }
};

LayoutDesigner::LayoutDesigner(const Veranstaltung &v, LayoutArt art, const std::string &kennung, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_art(art)
    , m_layouts(v.layouts)
    , m_bilder(v.layoutBilder)
{
    setWindowTitle(art == LayoutArt::Urkunde ? tr("Urkundendesigner") : tr("Startnummerndesigner"));
    m_verlauf = new QUndoStack(this);
    m_szene = new QGraphicsScene(this);
    m_ansicht = new QGraphicsView(m_szene, this);
    m_ansicht->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    // Umgebung des Blatts in der Fensterfarbe des Systems (folgt Hell/Dunkel).
    m_ansicht->viewport()->setBackgroundRole(QPalette::Window);
    m_ansicht->setDragMode(QGraphicsView::RubberBandDrag);
    m_ansicht->setFocusPolicy(Qt::StrongFocus);
    m_ansicht->installEventFilter(this);
    m_ansicht->setAccessibleName(tr("Blatt"));

    QGroupBox *profile = Aufbau::profilkasten(this);
    QToolBar *leiste = Aufbau::werkzeugleiste(this);
    Umbruchzeile *datenZeile = Aufbau::datenzeile(this);
    QGroupBox *blatt = Aufbau::blattkasten(this);
    QGroupBox *objekt = Aufbau::objektkasten(this);
    auto *rechts = new QWidget(this);
    auto *rl = new QVBoxLayout(rechts);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->addWidget(blatt);
    rl->addWidget(objekt, 1);
    QScrollArea *rechtsRollen = rollbar(rechts); // so breit wie die Felder, auch mit größerer Schrift

    auto *mitte = new QWidget(this);
    auto *ml = new QVBoxLayout(mitte);
    ml->setContentsMargins(0, 0, 0, 0);
    ml->addWidget(leiste);
    ml->addLayout(datenZeile);
    ml->addWidget(m_ansicht, 1);

    auto *teiler = new QSplitter(this);
    teiler->addWidget(profile);
    teiler->addWidget(mitte);
    teiler->addWidget(rechtsRollen);
    teiler->setStretchFactor(1, 1);
    teiler->setSizes({200, 700, 400});

    QHBoxLayout *fuss = Aufbau::fusszeile(this);
    auto *l = new QVBoxLayout(this);
    l->addWidget(teiler, 1);
    l->addLayout(fuss);
    resize(1360, 860);
    connect(m_szene, &QGraphicsScene::selectionChanged, this, [this] { Aufbau::uebernimmSzenenauswahl(this); });

    // Anfangszustand
    m_kennung = kennung;
    const Layout *start = findeLayout(m_layouts, m_kennung);
    if (!start || start->art != m_art) {
        m_kennung.clear();
        for (const Layout &x : m_layouts)
            if (x.art == m_art) {
                m_kennung = x.kennung;
                break;
            }
    }
    setzeZustand(zustand());
    QTimer::singleShot(0, this, &LayoutDesigner::passeEin);
}

LayoutDesigner::~LayoutDesigner()
{
    // Das Farbfeld meldet seine Änderung, wenn es den Fokus abgibt: solange m_layouts noch lebt.
    hide();
    // Erst die Szene leeren: Objekte fragen beim Abbau sonst den Designer.
    m_szene->clear();
}

QString LayoutDesigner::vorlagenOrdner()
{
    // TANZTURNIER_LAYOUTVORLAGEN: anderer Ordner (Selbsttest, wie TANZTURNIER_REGELWERKE).
    const QString umgelenkt = qEnvironmentVariable("TANZTURNIER_LAYOUTVORLAGEN");
    if (!umgelenkt.isEmpty())
        return umgelenkt;
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QDir(basis).filePath(QStringLiteral("Tanzturnier/Layouts")); // angelegt erst beim Speichern
}

void LayoutDesigner::reject()
{
    // Esc/Abbrechen verwirft alles Bearbeitete: nur nach Rückfrage.
    if (!m_verlauf->isClean()
        && Systemmeldung::question(this, windowTitle(), tr("Die Änderungen an den Layouts verwerfen?"),
                                 QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel)
               != QMessageBox::Discard)
        return;
    QDialog::reject();
}

const Layout *LayoutDesigner::aktuell() const
{
    const Layout *l = findeLayout(m_layouts, m_kennung);
    return l && l->art == m_art ? l : nullptr;
}

Layout *LayoutDesigner::aktuellBearbeitbar(std::vector<Layout> &layouts) const
{
    for (Layout &l : layouts)
        if (l.kennung == m_kennung && l.art == m_art)
            return &l;
    return nullptr;
}

LayoutDesigner::Zustand LayoutDesigner::zustand() const { return Zustand{m_layouts, m_kennung, m_auswahl}; }

void LayoutDesigner::aendere(const QString &text, const std::function<void(Layout &)> &f, const QString &schluessel)
{
    Zustand vorher = zustand();
    Zustand nachher = vorher;
    Layout *l = aktuellBearbeitbar(nachher.layouts);
    if (!l)
        return;
    f(*l);
    if (nachher.auswahl >= static_cast<int>(l->objekte.size()))
        nachher.auswahl = static_cast<int>(l->objekte.size()) - 1;
    m_verlauf->push(new Befehl(this, std::move(vorher), std::move(nachher), text,
                               schluessel.isEmpty() ? QString() : qs(m_kennung) + QLatin1Char(':') + schluessel));
}

void LayoutDesigner::aendereZustand(const QString &text, const std::function<void(Zustand &)> &f)
{
    Zustand vorher = zustand();
    Zustand nachher = vorher;
    f(nachher);
    m_verlauf->push(new Befehl(this, std::move(vorher), std::move(nachher), text, QString()));
}

void LayoutDesigner::setzeZustand(const Zustand &z)
{
    m_layouts = z.layouts;
    m_kennung = z.kennung;
    m_auswahl = z.auswahl;
    const Layout *l = aktuell();
    if (!l || m_auswahl >= static_cast<int>(l->objekte.size()))
        m_auswahl = -1;
    fuelleProfile();
    baueSzene();
    ladeEigenschaften();
}

void LayoutDesigner::fuelleProfile()
{
    m_laden = true;
    m_profile->clear();
    for (const Layout &l : m_layouts) {
        if (l.art != m_art)
            continue;
        auto *i = new QListWidgetItem(qs(l.name).isEmpty() ? tr("(ohne Namen)") : qs(l.name), m_profile);
        i->setData(Qt::UserRole, qs(l.kennung));
        if (l.kennung == m_kennung)
            m_profile->setCurrentItem(i);
    }
    m_laden = false;
}

QHash<QString, QString> LayoutDesigner::werte() const
{
    const int wahl = m_daten->currentData().toInt();
    if (wahl == -2)
        return {};
    if (wahl == -1 || wahl >= static_cast<int>(m_v.turniere.size()))
        return beispielWerte(m_art, sprache());
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(wahl)];
    int nr = 0;
    for (const Meldung &m : t.meldungen)
        if (m.startnummer > 0 && m.status != Meldestatus::Abgemeldet) {
            nr = m.startnummer;
            break;
        }
    if (m_art == LayoutArt::Urkunde)
        return urkundenWerte(m_v, wahl, nr, 0, sprache());
    return startnummernWerte(m_v, wahl, nr, qs(m_v.titel), QString(), sprache());
}

DruckSprache LayoutDesigner::sprache() const { return static_cast<DruckSprache>(m_sprache->currentData().toInt()); }

FreiesFeld LayoutDesigner::feldFuer(int index) const
{
    const Layout *l = aktuell();
    if (!l || index < 0 || index >= static_cast<int>(l->objekte.size()))
        return {};
    Layout eins;
    LayoutObjekt o = l->objekte[static_cast<std::size_t>(index)];
    o.x = 0;
    o.y = 0;
    eins.objekte.push_back(o);
    const FreieSeite s = layoutSeite(eins, m_bilder, werte(), sprache());
    if (s.felder.isEmpty()) {
        FreiesFeld leer;
        leer.b = o.b;
        leer.h = o.h;
        return leer;
    }
    return s.felder.front();
}

QImage LayoutDesigner::bildFuer(const std::string &kennung) const
{
    const QString k = qs(kennung);
    const auto it = m_bildCache.constFind(k);
    if (it != m_bildCache.constEnd())
        return it.value();
    QImage img;
    if (const LayoutBild *b = findeLayoutBild(m_bilder, kennung))
        img = QImage::fromData(QByteArray::fromBase64(QByteArray::fromStdString(b->daten)));
    m_bildCache.insert(k, img);
    return img;
}

void LayoutDesigner::baueSzene()
{
    m_laden = true;
    m_szene->clear();
    const Layout *l = aktuell();
    if (!l) {
        m_szene->setSceneRect(QRectF(0, 0, 210, 297));
        auto *t = m_szene->addText(tr("Noch kein %1-Layout.\n„Neu“ legt eins aus der festen Ausgabe an.")
                                       .arg(artName(m_art)));
        t->setScale(0.4);
        t->setPos(20, 40);
        m_status->setText(tr("Ohne Layout druckt das Programm die feste Ausgabe."));
        m_laden = false;
        return;
    }
    double b = 0, h = 0;
    layoutSeitenmass(*l, b, h);
    m_szene->addItem(
        new SeitenItem(b, h, bildFuer(l->hintergrund), l->hintergrundDrucken, m_raster, rasterMm()));
    for (int i = 0; i < static_cast<int>(l->objekte.size()); ++i) {
        auto *item = new ObjektItem(this, i, l->objekte[static_cast<std::size_t>(i)]);
        m_szene->addItem(item);
        if (i == m_auswahl)
            item->setSelected(true);
    }
    m_szene->setSceneRect(QRectF(-15, -15, b + 30, h + 30));
    m_status->setText(tr("%1 × %2 mm, %3 Objekte").arg(b, 0, 'f', 0).arg(h, 0, 'f', 0).arg(l->objekte.size()));
    m_laden = false;
}

void LayoutDesigner::ladeEigenschaften()
{
    m_laden = true;
    const Layout *l = aktuell();
    for (QWidget *w : std::initializer_list<QWidget *>{m_format, m_quer, m_breite, m_hoehe, m_hgDrucken})
        w->setEnabled(l != nullptr);
    if (l) {
        m_format->setCurrentIndex(m_format->findData(static_cast<int>(l->format)));
        m_quer->setChecked(l->quer);
        m_quer->setEnabled(l->format != Seitenformat::Eigen);
        double b = 0, h = 0;
        layoutSeitenmass(*l, b, h);
        m_breite->setValue(b);
        m_hoehe->setValue(h);
        m_breite->setEnabled(l->format == Seitenformat::Eigen);
        m_hoehe->setEnabled(l->format == Seitenformat::Eigen);
        m_hgDrucken->setChecked(l->hintergrundDrucken);
        const QImage hg = bildFuer(l->hintergrund);
        m_hgInfo->setText(l->hintergrund.empty() ? tr("kein Hintergrund")
                          : hg.isNull()          ? tr("Bild fehlt")
                                                 : tr("%1 × %2 Bildpunkte, %3")
                                                       .arg(hg.width())
                                                       .arg(hg.height())
                                                       .arg(l->hintergrundDrucken ? tr("wird mitgedruckt")
                                                                                  : tr("nur Lagehilfe")));
        m_hgDrucken->setEnabled(!l->hintergrund.empty());
    } else {
        m_hgInfo->clear();
    }
    if (!l || m_auswahl < 0 || m_auswahl >= static_cast<int>(l->objekte.size())) {
        m_eigenschaften->setCurrentIndex(0);
        m_laden = false;
        return;
    }
    const LayoutObjekt &o = l->objekte[static_cast<std::size_t>(m_auswahl)];
    m_eigenschaften->setCurrentIndex(1);
    m_x->setValue(o.x);
    m_y->setValue(o.y);
    m_b->setValue(o.b);
    m_h->setValue(o.h);
    m_textTeil->setVisible(o.art == LayoutObjektArt::Text);
    m_strichTeil->setVisible(o.art == LayoutObjektArt::Linie || o.art == LayoutObjektArt::Rahmen);
    m_bildTeil->setVisible(o.art == LayoutObjektArt::Bild);
    m_farbe->setEnabled(o.art != LayoutObjektArt::Bild);
    if (m_text->toPlainText() != qs(o.text))
        m_text->setPlainText(qs(o.text));
    m_schrift->setCurrentFont(QFont(qs(o.schrift)));
    m_punkt->setValue(o.punkt);
    m_fett->setChecked(o.fett);
    m_kursiv->setChecked(o.kursiv);
    m_waagrecht->setCurrentIndex(std::max(0, m_waagrecht->findData(o.ausrichtung & layoutausrichtung::waagrecht)));
    m_senkrecht->setCurrentIndex(std::max(0, m_senkrecht->findData(o.ausrichtung & layoutausrichtung::senkrecht)));
    if (!m_farbe->hasFocus())
        m_farbe->setText(qs(o.farbe));
    m_strich->setValue(o.strichMm);
    m_laden = false;
}

void LayoutDesigner::waehle(int index)
{
    const Layout *l = aktuell();
    m_auswahl = l && index >= 0 && index < static_cast<int>(l->objekte.size()) ? index : -1;
    m_laden = true;
    for (QGraphicsItem *i : m_szene->items())
        if (auto *o = dynamic_cast<ObjektItem *>(i))
            o->setSelected(o->index() == m_auswahl);
    m_laden = false;
    ladeEigenschaften();
}

void LayoutDesigner::fuegeEin(LayoutObjektArt art)
{
    const Layout *l = aktuell();
    if (!l)
        return;
    double b = 0, h = 0;
    layoutSeitenmass(*l, b, h);
    LayoutObjekt o;
    o.art = art;
    switch (art) {
    case LayoutObjektArt::Text:
        o.text = tr("Neuer Text").toStdString();
        o.b = std::min(100.0, b - 20);
        o.h = 12;
        o.punkt = 16;
        break;
    case LayoutObjektArt::Linie:
        o.b = std::min(80.0, b - 20);
        o.h = 0;
        break;
    case LayoutObjektArt::Rahmen:
        o.b = std::min(80.0, b - 20);
        o.h = std::min(40.0, h - 20);
        break;
    case LayoutObjektArt::Bild:
        o.b = 40;
        o.h = 30;
        break;
    }
    o.x = rastere((b - o.b) / 2, m_raster ? rasterMm() : 0.1);
    o.y = rastere(h / 3, m_raster ? rasterMm() : 0.1);
    const int neu = static_cast<int>(l->objekte.size());
    aendereZustand(tr("Objekt einfügen"), [this, o, neu](Zustand &z) {
        aktuellBearbeitbar(z.layouts)->objekte.push_back(o);
        z.auswahl = neu;
    });
}

bool LayoutDesigner::fuegeBildEin(const QString &pfad)
{
    const Layout *l = aktuell();
    LayoutBild b;
    if (!l || !layoutBildAusDatei(pfad, b))
        return false;
    if (!findeLayoutBild(m_bilder, b.kennung))
        m_bilder.push_back(b);
    const QImage img = bildFuer(b.kennung);
    double sb = 0, sh = 0;
    layoutSeitenmass(*l, sb, sh);
    LayoutObjekt o;
    o.art = LayoutObjektArt::Bild;
    o.bild = b.kennung;
    o.b = 40;
    o.h = img.isNull() || img.width() == 0 ? 30 : std::round(40.0 * img.height() / img.width());
    o.x = rastere((sb - o.b) / 2, m_raster ? rasterMm() : 0.1);
    o.y = 15;
    const int neu = static_cast<int>(l->objekte.size());
    aendereZustand(tr("Bild einfügen"), [this, o, neu](Zustand &z) {
        aktuellBearbeitbar(z.layouts)->objekte.push_back(o);
        z.auswahl = neu;
    });
    return true;
}

bool LayoutDesigner::setzeHintergrund(const QString &pfad)
{
    LayoutBild b;
    if (!aktuell() || !layoutBildAusDatei(pfad, b, nullptr, 2480))
        return false;
    if (!findeLayoutBild(m_bilder, b.kennung))
        m_bilder.push_back(b);
    const std::string k = b.kennung;
    aendere(tr("Hintergrund"), [k](Layout &l) { l.hintergrund = k; });
    return true;
}

void LayoutDesigner::loescheAuswahl()
{
    if (m_auswahl < 0)
        return;
    const int i = m_auswahl;
    aendereZustand(tr("Objekt entfernen"), [this, i](Zustand &z) {
        Layout *l = aktuellBearbeitbar(z.layouts);
        if (l && i < static_cast<int>(l->objekte.size()))
            l->objekte.erase(l->objekte.begin() + i);
        z.auswahl = -1;
    });
}

void LayoutDesigner::ebene(int richtung)
{
    const Layout *l = aktuell();
    if (!l || m_auswahl < 0)
        return;
    const int i = m_auswahl, j = m_auswahl + (richtung > 0 ? 1 : -1);
    if (j < 0 || j >= static_cast<int>(l->objekte.size()))
        return;
    aendereZustand(richtung > 0 ? tr("Nach vorn") : tr("Nach hinten"), [this, i, j](Zustand &z) {
        Layout *x = aktuellBearbeitbar(z.layouts);
        std::swap(x->objekte[static_cast<std::size_t>(i)], x->objekte[static_cast<std::size_t>(j)]);
        z.auswahl = j;
    });
}

void LayoutDesigner::verschiebe(int index, double x, double y)
{
    const Layout *l = aktuell();
    if (!l || index < 0 || index >= static_cast<int>(l->objekte.size()))
        return;
    m_auswahl = index;
    aendere(tr("Verschieben"), [index, x, y](Layout &a) {
        a.objekte[static_cast<std::size_t>(index)].x = x;
        a.objekte[static_cast<std::size_t>(index)].y = y;
    });
}

void LayoutDesigner::setzeGroesse(int index, double b, double h)
{
    const Layout *l = aktuell();
    if (!l || index < 0 || index >= static_cast<int>(l->objekte.size()))
        return;
    m_auswahl = index;
    aendere(tr("Größe ändern"), [index, b, h](Layout &a) {
        a.objekte[static_cast<std::size_t>(index)].b = b;
        a.objekte[static_cast<std::size_t>(index)].h = h;
    });
}

void LayoutDesigner::setzeText(const QString &text)
{
    if (m_auswahl < 0)
        return;
    const int i = m_auswahl;
    const std::string t = text.toStdString();
    aendere(tr("Text"), [i, t](Layout &l) {
        LayoutObjekt &o = l.objekte[static_cast<std::size_t>(i)];
        if (o.text != t)
            o.uebersetzbar = false; // eigener Text bleibt, wie er geschrieben ist
        o.text = t;
    }, QStringLiteral("text:%1").arg(i));
}

void LayoutDesigner::setzeRaster(bool an)
{
    m_raster = an;
    if (m_rasterWahl->isChecked() != an)
        m_rasterWahl->setChecked(an);
    baueSzene();
}

std::string LayoutDesigner::eindeutigerName(const std::string &basis) const
{
    auto vergeben = [this](const std::string &n) {
        for (const Layout &l : m_layouts)
            if (l.art == m_art && l.name == n)
                return true;
        return false;
    };
    if (!vergeben(basis))
        return basis;
    for (int i = 2;; ++i) {
        const std::string n = basis + " " + std::to_string(i);
        if (!vergeben(n))
            return n;
    }
}

void LayoutDesigner::neuesProfil()
{
    Layout l;
    if (m_art == LayoutArt::Urkunde) {
        l = standardUrkundenLayout(m_v.urkunden);
        // Hintergrundbild der bisherigen Einstellung übernehmen (eingebettet, mitgedruckt).
        LayoutBild b;
        if (!m_v.urkunden.aufVordruck && !m_v.urkunden.bildPfad.empty()
            && layoutBildAusDatei(qs(m_v.urkunden.bildPfad), b, nullptr, 2480)) {
            if (!findeLayoutBild(m_bilder, b.kennung))
                m_bilder.push_back(b);
            l.hintergrund = b.kennung;
            l.hintergrundDrucken = true;
        }
    } else {
        l = standardStartnummernLayout(true, true, false);
        l.format = Seitenformat::A5; // A5 quer: zwei je A4-Blatt
        l.quer = true;
    }
    l.kennung = neueLayoutKennung();
    l.name = eindeutigerName(l.name);
    aendereZustand(tr("Neues Layout"), [l](Zustand &z) {
        z.layouts.push_back(l);
        z.kennung = l.kennung;
        z.auswahl = -1;
    });
}

void LayoutDesigner::kopiereProfil()
{
    const Layout *a = aktuell();
    if (!a)
        return;
    Layout l = *a;
    l.kennung = neueLayoutKennung();
    l.name = eindeutigerName(a->name + " " + tr("(Kopie)").toStdString());
    aendereZustand(tr("Layout kopieren"), [l](Zustand &z) {
        z.layouts.push_back(l);
        z.kennung = l.kennung;
        z.auswahl = -1;
    });
}

void LayoutDesigner::benenneUm(const QString &name)
{
    const std::string n = name.toStdString();
    aendere(tr("Umbenennen"), [n](Layout &l) { l.name = n; });
}

void LayoutDesigner::loescheProfil()
{
    if (!aktuell())
        return;
    const std::string weg = m_kennung;
    aendereZustand(tr("Layout löschen"), [this, weg](Zustand &z) {
        z.layouts.erase(std::remove_if(z.layouts.begin(), z.layouts.end(),
                                       [&](const Layout &l) { return l.kennung == weg; }),
                        z.layouts.end());
        z.kennung.clear();
        for (const Layout &l : z.layouts)
            if (l.art == m_art) {
                z.kennung = l.kennung;
                break;
            }
        z.auswahl = -1;
    });
    m_status->setText(tr("Layout gelöscht – „Rückgängig“ holt es zurück."));
}

bool LayoutDesigner::speichereVorlage(const QString &pfad, QString *fehler)
{
    const Layout *a = aktuell();
    if (!a) {
        if (fehler)
            *fehler = tr("Kein Layout gewählt.");
        return false;
    }
    return speichereLayoutVorlage(*a, m_bilder, pfad, fehler);
}

bool LayoutDesigner::ladeVorlage(const QString &pfad, QString *fehler)
{
    Layout l;
    std::vector<LayoutBild> bilder;
    if (!ladeLayoutVorlage(pfad, l, bilder, fehler))
        return false;
    if (l.art != m_art) {
        if (fehler)
            *fehler = tr("Die Vorlage ist ein %1-Layout.").arg(artName(l.art));
        return false;
    }
    for (const LayoutBild &b : bilder)
        if (!findeLayoutBild(m_bilder, b.kennung))
            m_bilder.push_back(b);
    l.kennung = neueLayoutKennung();
    l.name = eindeutigerName(l.name.empty() ? QFileInfo(pfad).completeBaseName().toStdString() : l.name);
    aendereZustand(tr("Vorlage laden"), [l](Zustand &z) {
        z.layouts.push_back(l);
        z.kennung = l.kennung;
        z.auswahl = -1;
    });
    return true;
}

void LayoutDesigner::zeigeProfil(const std::string &kennung)
{
    if (kennung == m_kennung)
        return;
    m_kennung = kennung;
    m_auswahl = -1;
    fuelleProfile();
    baueSzene();
    ladeEigenschaften();
    passeEin();
}

Dokument LayoutDesigner::testdruck() const
{
    Dokument d;
    d.liste = QStringLiteral("Testdruck");
    d.kennung = QStringLiteral("layout-testdruck");
    d.veranstaltung = qs(m_v.titel);
    d.sprache = sprache();
    const Layout *l = aktuell();
    if (!l) {
        d.fehler = tr("Kein Layout gewählt.");
        return d;
    }
    double b = 0, h = 0;
    layoutSeitenmass(*l, b, h);
    d.seiteBreiteMm = b;
    d.seiteHoeheMm = h;
    d.querformat = b > h;
    QHash<QString, QString> w = werte();
    if (w.isEmpty())
        w = beispielWerte(m_art, sprache());
    FreieSeite s = layoutSeite(*l, m_bilder, w, sprache());
    if (m_rasterDruck->isChecked()) { // Raster hinter den Inhalt
        QList<FreiesFeld> raster;
        auto strich = [&](double x, double y, double sb, double sh, bool stark) {
            FreiesFeld f;
            f.x = x;
            f.y = y;
            f.b = sb;
            f.h = sh;
            f.strecke = true;
            f.strichMm = stark ? 0.15 : 0.07;
            f.farbe = stark ? QStringLiteral("#9aa4b1") : QStringLiteral("#c9d0da");
            raster << f;
        };
        for (double x = rasterMm(); x < b; x += rasterMm())
            strich(x, 0, 0, h, std::fmod(std::round(x), 10 * rasterMm()) == 0);
        for (double y = rasterMm(); y < h; y += rasterMm())
            strich(0, y, b, 0, std::fmod(std::round(y), 10 * rasterMm()) == 0);
        s.felder = raster + s.felder;
    }
    d.freieSeiten << s;
    return d;
}

void LayoutDesigner::zoome(double faktor) { m_ansicht->scale(faktor, faktor); }

void LayoutDesigner::passeEin()
{
    const Layout *l = aktuell();
    double b = 210, h = 297;
    if (l)
        layoutSeitenmass(*l, b, h);
    m_ansicht->resetTransform();
    m_ansicht->fitInView(QRectF(-8, -8, b + 16, h + 16), Qt::KeepAspectRatio);
}

bool LayoutDesigner::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_ansicht && e->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(e);
        if (k->key() == Qt::Key_Delete || k->key() == Qt::Key_Backspace) {
            loescheAuswahl();
            return true;
        }
        const Layout *l = aktuell();
        if (l && m_auswahl >= 0) {
            const double schritt = (k->modifiers() & Qt::ShiftModifier) ? 5 : 1;
            double dx = 0, dy = 0;
            switch (k->key()) {
            case Qt::Key_Left: dx = -schritt; break;
            case Qt::Key_Right: dx = schritt; break;
            case Qt::Key_Up: dy = -schritt; break;
            case Qt::Key_Down: dy = schritt; break;
            default: break;
            }
            if (dx != 0 || dy != 0) {
                const int i = m_auswahl;
                aendere(tr("Verschieben"), [i, dx, dy](Layout &a) {
                    a.objekte[static_cast<std::size_t>(i)].x += dx;
                    a.objekte[static_cast<std::size_t>(i)].y += dy;
                }, QStringLiteral("pfeil:%1").arg(i));
                return true;
            }
        }
    }
    return QDialog::eventFilter(o, e);
}

} // namespace tz
