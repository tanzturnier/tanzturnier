#include "regelfenster.h"

#include "planfarben.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace tz {

namespace {
constexpr int RolleId = Qt::UserRole; // Positions-ID
}

Regelfenster::Regelfenster(QWidget *eltern, std::function<void(int)> zeigeBlock) : QDialog(eltern), m_zeigeBlock(std::move(zeigeBlock))
{
    setWindowTitle(tr("Regeln im Zeitplan"));
    auto *l = new QVBoxLayout(this);
    m_stand = new QLabel(this);
    m_stand->setWordWrap(true);
    l->addWidget(m_stand);
    m_liste = new QTreeWidget(this);
    m_liste->setHeaderLabels({tr("Regel"), tr("Ergebnis"), tr("Quelle")});
    m_liste->setAccessibleName(tr("Geprüfte Regeln"));
    m_liste->setRootIsDecorated(false);
    m_liste->setUniformRowHeights(true);
    m_liste->setColumnWidth(0, 470);
    m_liste->setColumnWidth(1, 120);
    l->addWidget(m_liste, 1);
    auto *hilfe = new QLabel(tr("Geprüft werden die geplanten Zeiten, nach jeder Änderung neu. Eine Zeile anklicken zeigt den Block im Plan."), this);
    hilfe->setWordWrap(true);
    setzeTextrolle(hilfe, Farbrolle::Gedaempft);
    l->addWidget(hilfe);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::close);
    l->addWidget(k);
    auto zeigen = [this](QTreeWidgetItem *i) {
        if (const int id = i ? i->data(0, RolleId).toInt() : 0; id != 0)
            QMetaObject::invokeMethod(this, [this, id] { m_zeigeBlock(id); }, Qt::QueuedConnection); // der Tageswechsel füllt die Liste neu
    };
    connect(m_liste, &QTreeWidget::itemClicked, this, zeigen);
    connect(m_liste, &QTreeWidget::itemActivated, this, zeigen);
    resize(900, 480);
}

void Regelfenster::fuelle(const Zeitplanstand &stand, const std::vector<Regelergebnis> &pruefung)
{
    const Standtext s = stand.regelstand(pruefung);
    m_stand->setText(s.text);
    setzeTextrolle(m_stand, rolle(s.ton), true);
    m_liste->clear();
    for (const Regelzeile &r : stand.regelzeilen(pruefung)) {
        auto *z = new QTreeWidgetItem(m_liste, {r.name, r.stand, r.fundstelle});
        z->setFlags(Qt::ItemIsEnabled);
        for (int i = 0; i < 3; ++i)
            z->setToolTip(i, z->text(i));
        if (r.ton == Planton::Gedaempft)
            z->setForeground(1, farbe(Farbrolle::Gedaempft));
        else
            z->setIcon(1, farbpunkt(rolle(r.ton)));
        for (const Regelzeile::Befund &b : r.befunde) {
            auto *k = new QTreeWidgetItem(z, {b.text});
            k->setData(0, RolleId, b.positionId);
            k->setToolTip(0, b.text);
            k->setFirstColumnSpanned(true);
            k->setForeground(0, farbe(b.verstoss ? Farbrolle::Fehler : Farbrolle::Wartet));
        }
        z->setExpanded(true);
    }
}

} // namespace tz
