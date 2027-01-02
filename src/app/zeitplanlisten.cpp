#include "zeitplanlisten.h"

#include "anzeigenamen.h"
#include "gestaltung.h"
#include "planfarben.h"
#include "seiten.h"
#include "sprache.h"
#include "zeitachse.h"
#include "zeitplanablage.h"
#include "zeitplanhinweise.h"
#include "zeitplanvorrat.h"

#include <QDragEnterEvent>
#include <QHBoxLayout>
#include <QMimeData>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace tz {

namespace {

constexpr int RolleNutzlast = Qt::UserRole + 2;

// Liste, aus der man auf die Zeitachse zieht; Blöcke von dort nimmt sie zurück.
class Vorratsliste final : public QTreeWidget {
public:
    explicit Vorratsliste(QWidget *eltern) : QTreeWidget(eltern)
    {
        setHeaderHidden(true);
        setDragEnabled(true);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
    }
    std::function<void(const QList<int> &)> zurueck;

protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &l) const override
    {
        const QByteArray n = l.isEmpty() ? QByteArray() : l.first()->data(0, RolleNutzlast).toByteArray();
        if (n.isEmpty())
            return nullptr;
        auto *m = new QMimeData;
        m->setData(kZeitplanMime, n);
        return m;
    }
    void startDrag(Qt::DropActions) override { QTreeWidget::startDrag(Qt::MoveAction); }
    static bool ausPlan(const QMimeData *m) { return m->data(kZeitplanMime).startsWith("p:"); }
    void dragEnterEvent(QDragEnterEvent *e) override { e->setAccepted(ausPlan(e->mimeData())); }
    void dragMoveEvent(QDragMoveEvent *e) override { e->setAccepted(ausPlan(e->mimeData())); }
    void dropEvent(QDropEvent *e) override
    {
        if (!ausPlan(e->mimeData()))
            return;
        const QList<int> ids = idsAusNutzlast(e->mimeData()->data(kZeitplanMime));
        e->acceptProposedAction();
        QMetaObject::invokeMethod(this, [this, ids] { zurueck(ids); }, Qt::QueuedConnection);
    }
};

} // namespace

Vorratsansicht::Vorratsansicht(Handlungen h) : m_h(std::move(h))
{
    auto *vl = new QVBoxLayout(this);
    vl->setContentsMargins(0, abstand::kKlein, 0, 0);
    auto *liste = new Vorratsliste(this);
    liste->zurueck = m_h.zurueck;
    m_liste = liste;
    m_liste->setAccessibleName(tr("Noch nicht eingeplant"));
    vl->addWidget(m_liste, 1);
    auto *vk = new QHBoxLayout;
    m_einplanen = knopf(tr("Einplanen"), this);
    m_einplanen->setToolTip(tr("Die Auswahl hinten anhängen: ein Turnier an seinem Tag und auf seiner Fläche, sonst auf der gezeigten"));
    m_alle = knopf(tr("Alle Turniere einplanen"), this);
    m_alle->setToolTip(tr("Alle noch nicht eingeplanten Turniere nach Tag und Uhrzeit auf ihren Flächen anhängen"));
    vk->addWidget(m_einplanen);
    vk->addWidget(m_alle);
    vk->addStretch();
    vl->addLayout(vk);
    connect(m_liste, &QTreeWidget::itemSelectionChanged, this, [this] { m_einplanen->setEnabled(!gewaehlt().isEmpty()); });
    connect(m_einplanen, &QPushButton::clicked, this, [this] { m_h.planeEin(); });
    connect(m_alle, &QPushButton::clicked, this, [this] { m_h.planeAlleEin(); });
}

QByteArray Vorratsansicht::gewaehlt() const
{
    const auto l = m_liste->selectedItems();
    return l.isEmpty() ? QByteArray() : l.first()->data(0, RolleNutzlast).toByteArray();
}

void Vorratsansicht::fuelle(const Zeitplanvorrat &vorrat)
{
    const QByteArray vorher = m_liste->currentItem() ? m_liste->currentItem()->data(0, RolleNutzlast).toByteArray() : QByteArray();
    m_liste->clear();
    for (const Vorratseintrag &e : vorrat.eintraege()) {
        QTreeWidgetItem *oben = zeile(nullptr, e, vorher);
        for (const Vorratseintrag &k : e.kinder)
            zeile(oben, k, vorher);
        oben->setExpanded(e.offen);
    }
    m_alle->setEnabled(vorrat.ganze() > 0);
    m_einplanen->setEnabled(m_liste->currentItem() && !m_liste->selectedItems().isEmpty());
}

QTreeWidgetItem *Vorratsansicht::zeile(QTreeWidgetItem *eltern, const Vorratseintrag &e, const QByteArray &gewaehlt)
{
    auto *i = eltern ? new QTreeWidgetItem(eltern, {e.text}) : new QTreeWidgetItem(m_liste, {e.text});
    i->setData(0, RolleNutzlast, e.nutzlast);
    i->setFlags(Qt::ItemIsEnabled | (e.nutzlast.isEmpty() ? Qt::NoItemFlags : Qt::ItemIsSelectable | Qt::ItemIsDragEnabled));
    i->setToolTip(0, e.hilfe.isEmpty() ? e.text : e.hilfe);
    if (e.gedaempft)
        i->setForeground(0, farbe(Farbrolle::Gedaempft));
    if (!e.nutzlast.isEmpty() && e.nutzlast == gewaehlt)
        m_liste->setCurrentItem(i);
    return i;
}

Hinweisansicht::Hinweisansicht(Handlungen h) : m_h(std::move(h))
{
    auto *hl = new QVBoxLayout(this);
    hl->setContentsMargins(0, abstand::kKlein, 0, 0);
    m_liste = new QTreeWidget(this);
    m_liste->setHeaderHidden(true);
    m_liste->setRootIsDecorated(false);
    m_liste->setAccessibleName(tr("Hinweise"));
    hl->addWidget(m_liste, 1);
    m_vorschlag = knopf(tr("Vorschlag übernehmen"), this);
    auto *hk = new QHBoxLayout;
    hk->addWidget(m_vorschlag);
    hk->addStretch();
    hl->addLayout(hk);
    connect(m_liste, &QTreeWidget::itemSelectionChanged, this, [this] { zeigeGewaehlten(); });
    connect(m_vorschlag, &QPushButton::clicked, this, [this] { uebernimmVorschlag(); });
}

void Hinweisansicht::fuelle(const Zeitplanhinweise &hinweise)
{
    const auto *aktuell = m_liste->currentItem();
    const QString vorher = aktuell ? aktuell->text(0) : QString();
    m_eintraege = hinweise.liste();
    m_liste->clear();
    for (int i = 0; i < hinweise.zeilen(); ++i) {
        const Planhinweis &h = m_eintraege[i];
        auto *z = new QTreeWidgetItem(m_liste, {Zeitplanhinweise::zeile(h)});
        z->setToolTip(0, kernText(h.text));
        if (h.art > Planhinweis::Vorschlag)
            z->setForeground(0, farbe(ernstrolle(h.art)));
        if (z->text(0) == vorher)
            m_liste->setCurrentItem(z);
    }
    const int i = m_liste->indexOfTopLevelItem(m_liste->currentItem());
    zeigeKnopf(i >= 0 && !m_liste->selectedItems().isEmpty() ? &m_eintraege[i] : nullptr);
}

void Hinweisansicht::zeigeKnopf(const Planhinweis *h)
{
    const bool mitVorschlag = h && h->vorschlag;
    m_vorschlag->setEnabled(mitVorschlag);
    m_vorschlag->setText(mitVorschlag ? h->knopf : tr("Vorschlag übernehmen"));
}

void Hinweisansicht::zeigeGewaehlten()
{
    const int i = m_liste->indexOfTopLevelItem(m_liste->currentItem());
    const bool da = i >= 0 && i < m_eintraege.size();
    zeigeKnopf(da ? &m_eintraege[i] : nullptr);
    if (!da || m_eintraege[i].positionId == 0)
        return;
    if (m_h.zeigeBlock(m_eintraege[i].positionId)) { // die Liste ist neu gefüllt
        const QSignalBlocker b(m_liste);
        m_liste->setCurrentItem(m_liste->topLevelItem(i));
    }
}

void Hinweisansicht::uebernimmVorschlag()
{
    const int i = m_liste->indexOfTopLevelItem(m_liste->currentItem());
    if (i < 0 || i >= m_eintraege.size() || !m_eintraege[i].vorschlag)
        return;
    const Planhinweis h = m_eintraege[i]; // die Liste füllt sich während der Änderung neu
    m_h.uebernimm(h);
}

} // namespace tz
