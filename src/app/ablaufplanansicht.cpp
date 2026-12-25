#include "ablaufplanansicht.h"
#include "systemfarben.h"
#include "anzeigenamen.h"

#include "druck/druck.h"
#include "druckoptionen.h"
#include "kern/regelfassung.h"
#include "vorschau.h"

#include <QComboBox>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

constexpr double kPixelJeMm = 4.0; // Szenenmaß: 4 Pixel je mm des Plans

// Zeichnet den Plan mit derselben Funktion wie Druck und PDF.
class PlanElement : public QGraphicsItem {
public:
    explicit PlanElement(const Ablaufplan &p)
        : m_plan(p)
    {
    }
    QRectF boundingRect() const override
    {
        const QSizeF g = ablaufplanGroesse(m_plan);
        return {0, 0, g.width() * kPixelJeMm, g.height() * kPixelJeMm};
    }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        p->fillRect(boundingRect(), Qt::white);
        zeichneAblaufplan(*p, m_plan, boundingRect());
    }

private:
    const Ablaufplan &m_plan;
};

} // namespace

// Zoom mit Strg+Mausrad; Ziehen verschiebt.
class PlanSicht : public QGraphicsView {
public:
    using QGraphicsView::QGraphicsView;
    void zoome(double faktor)
    {
        const double neu = std::clamp(transform().m11() * faktor, 0.1, 8.0);
        const double f = neu / transform().m11();
        scale(f, f);
    }

protected:
    void wheelEvent(QWheelEvent *e) override
    {
        if (e->modifiers() & Qt::ControlModifier) {
            zoome(e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15);
            e->accept();
            return;
        }
        QGraphicsView::wheelEvent(e);
    }
};

AblaufplanAnsicht::AblaufplanAnsicht(const std::string &verband, const std::string &fassung, QWidget *eltern)
    : QDialog(eltern)
{
    setWindowTitle(tr("Ablaufplan – Regelwerk"));
    baue(true);
    fuelleFassungen(verband, fassung);
    fuelleArten();
    zeigePlan();
}

AblaufplanAnsicht::AblaufplanAnsicht(const Veranstaltung &v, int turnierIndex, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnier(turnierIndex)
{
    setWindowTitle(tr("Ablaufplan des Turniers"));
    baue(false);
    zeigePlan();
}

void AblaufplanAnsicht::baue(bool mitAuswahl)
{
    setObjectName(QStringLiteral("ablaufplanAnsicht"));
    resize(1000, 760);
    auto *l = new QVBoxLayout(this);
    if (mitAuswahl) {
        auto *zeile = new QHBoxLayout;
        m_fassung = new QComboBox(this);
        m_fassung->setAccessibleName(tr("Regelwerksfassung"));
        m_art = new QComboBox(this);
        m_art->setAccessibleName(tr("Wettbewerbsart und Ablauf"));
        zeile->addWidget(new QLabel(tr("Fassung"), this));
        zeile->addWidget(m_fassung, 1);
        zeile->addWidget(new QLabel(tr("Wettbewerbsart"), this));
        zeile->addWidget(m_art, 2);
        l->addLayout(zeile);
        connect(m_fassung, &QComboBox::activated, this, [this] {
            fuelleArten();
            zeigePlan();
        });
        connect(m_art, &QComboBox::activated, this, [this] { zeigePlan(); });
    }
    m_kopf = new QLabel(this);
    m_kopf->setWordWrap(true);
    l->addWidget(m_kopf);
    m_sperre = new QLabel(this);
    m_sperre->setObjectName(QStringLiteral("warnung"));
    m_sperre->setWordWrap(true);
    m_sperre->setTextFormat(Qt::RichText);
    l->addWidget(m_sperre);

    m_szene = new QGraphicsScene(this);
    m_sicht = new PlanSicht(m_szene, this);
    m_sicht->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    m_sicht->setDragMode(QGraphicsView::ScrollHandDrag);
    m_sicht->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    // Umgebung des Blatts in der Fensterfarbe des Systems (folgt Hell/Dunkel).
    m_sicht->viewport()->setBackgroundRole(QPalette::Window);
    m_sicht->setAccessibleName(tr("Ablaufplan"));
    m_sicht->setToolTip(tr("Strg + Mausrad zoomt, Ziehen verschiebt"));
    l->addWidget(m_sicht, 1);

    auto *unten = new QHBoxLayout;
    auto *minus = new QPushButton(tr("−"), this);
    auto *plus = new QPushButton(tr("+"), this);
    auto *passen = new QPushButton(tr("Einpassen"), this);
    minus->setToolTip(tr("Verkleinern (Strg+−)"));
    plus->setToolTip(tr("Vergrößern (Strg++)"));
    minus->setAccessibleName(tr("Verkleinern"));
    plus->setAccessibleName(tr("Vergrößern"));
    auto *drucken = new QPushButton(tr("Drucken …"), this);
    setzeDrucksymbol(drucken);
    drucken->setToolTip(tr("Vorschau öffnen; dort drucken oder als PDF speichern (Sprache wie in den Druckeinstellungen)"));
    auto *schliessen = new QPushButton(tr("Schließen"), this);
    unten->addWidget(minus);
    unten->addWidget(plus);
    unten->addWidget(passen);
    unten->addStretch();
    unten->addWidget(drucken);
    unten->addWidget(schliessen);
    l->addLayout(unten);
    connect(minus, &QPushButton::clicked, this, &AblaufplanAnsicht::verkleinern);
    connect(plus, &QPushButton::clicked, this, &AblaufplanAnsicht::vergroessern);
    connect(passen, &QPushButton::clicked, this, &AblaufplanAnsicht::einpassen);
    connect(drucken, &QPushButton::clicked, this, &AblaufplanAnsicht::drucken);
    connect(schliessen, &QPushButton::clicked, this, &QDialog::close);
    new QShortcut(QKeySequence::ZoomIn, this, [this] { vergroessern(); });
    new QShortcut(QKeySequence::ZoomOut, this, [this] { verkleinern(); });
}

void AblaufplanAnsicht::fuelleFassungen(const std::string &verband, const std::string &fassung)
{
    m_fassung->clear();
    for (const Regelwerk *r : angemeldeteRegelwerke()) {
        m_fassung->addItem(QStringLiteral("%1 – %2").arg(QString::fromStdString(r->verband),
                                                          kernText(regelwerkAnzeige(*r))),
                           QStringList{QString::fromStdString(r->verband), QString::fromStdString(r->fassung)});
        if (r->verband == verband && r->fassung == fassung)
            m_fassung->setCurrentIndex(m_fassung->count() - 1);
    }
}

const Regelwerk *AblaufplanAnsicht::gewaehltesRegelwerk() const
{
    if (!m_fassung)
        return nullptr;
    const QStringList k = m_fassung->currentData().toStringList();
    if (k.size() != 2)
        return nullptr;
    for (const Regelwerk *r : angemeldeteRegelwerke())
        if (QString::fromStdString(r->verband) == k[0] && QString::fromStdString(r->fassung) == k[1])
            return r;
    return nullptr;
}

void AblaufplanAnsicht::fuelleArten()
{
    m_art->clear();
    const Regelwerk *r = gewaehltesRegelwerk();
    if (!r)
        return;
    for (const Ablaufvariante &a : ablaufvarianten(*r)) {
        QString text = QString::fromStdString(a.art);
        if (!a.ablauf.empty())
            text += tr(" · Ablauf %1").arg(QString::fromStdString(a.ablauf));
        if (!a.turnierformen.empty()) {
            QStringList f;
            for (const auto &x : a.turnierformen)
                f << kernText(x);
            text += tr(" · Turnierform %1").arg(f.join(QStringLiteral(", ")));
        }
        m_art->addItem(text, QStringList{QString::fromStdString(a.art), QString::fromStdString(a.ablauf)});
    }
}

void AblaufplanAnsicht::zeigePlan()
{
    const Planoptionen o = planoptionen(DruckSprache::Deutsch); // Oberfläche ist deutsch
    if (m_v) {
        if (m_turnier >= 0 && m_turnier < static_cast<int>(m_v->turniere.size())) {
            const Turnier &t = m_v->turniere[static_cast<std::size_t>(m_turnier)];
            m_plan = ablaufplanDesTurniers(t, regelnDesTurniers(*m_v, t), o);
        } else {
            m_plan = {};
            m_plan.fehler = "Kein Turnier gewählt";
        }
    } else {
        const Regelwerk *r = gewaehltesRegelwerk();
        const QStringList k = m_art->currentData().toStringList();
        if (r && k.size() == 2) {
            m_plan = ablaufplanDerArt(*r, k[0].toStdString(), k[1].toStdString(), o);
        } else {
            m_plan = {};
            m_plan.fehler = "Diese Fassung beschreibt keine Wettbewerbsart";
        }
    }
    m_kopf->setText(m_plan.fehler.empty() ? QString::fromStdString(m_plan.kopf)
                                          : kernText(m_plan.fehler));
    if (m_plan.sperrgruende.empty()) {
        m_sperre->hide();
    } else {
        QString html = QStringLiteral("<b>%1</b><ul style=\"margin:0\">").arg(QString::fromStdString(m_plan.sperrtitel).toHtmlEscaped());
        for (const auto &s : m_plan.sperrgruende)
            html += QStringLiteral("<li>%1</li>").arg(kernText(s).toHtmlEscaped());
        m_sperre->setText(html + QStringLiteral("</ul>"));
        m_sperre->show();
    }
    m_szene->clear();
    if (!m_plan.knoten.empty()) {
        auto *e = new PlanElement(m_plan);
        m_szene->addItem(e);
        m_szene->setSceneRect(e->boundingRect().adjusted(-20, -20, 20, 20));
    }
    einpassen();
}

void AblaufplanAnsicht::vergroessern() { m_sicht->zoome(1.25); }
void AblaufplanAnsicht::verkleinern() { m_sicht->zoome(1 / 1.25); }

void AblaufplanAnsicht::einpassen()
{
    if (m_szene->items().isEmpty())
        return;
    // Auf die Breite einpassen, aber nicht kleiner als lesbar (Rest wird gescrollt).
    const QRectF r = m_szene->sceneRect();
    const QSize platz = m_sicht->viewport()->size();
    double f = std::min(platz.width() / r.width(), platz.height() / r.height());
    f = std::clamp(std::max(f, 0.6 * platz.width() / r.width()), 0.25, 2.0);
    m_sicht->resetTransform();
    m_sicht->scale(f, f);
    m_sicht->centerOn(r.center().x(), r.top());
}

double AblaufplanAnsicht::zoom() const { return m_sicht->transform().m11(); }

void AblaufplanAnsicht::drucken()
{
    const DruckSprache s = druckSprache();
    QList<Dokument> docs;
    if (m_v) {
        docs << ablaufplanDokument(*m_v, m_turnier, s);
    } else if (const Regelwerk *r = gewaehltesRegelwerk()) {
        const QStringList k = m_art->currentData().toStringList();
        if (k.size() == 2)
            docs << ablaufplanDokument(*r, k[0].toStdString(), k[1].toStdString(), s);
    }
    if (!docs.isEmpty())
        zeigeVorschau(docs, this);
}

} // namespace tz
