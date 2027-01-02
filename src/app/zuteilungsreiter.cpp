#include "zuteilungsreiter.h"

#include "gestaltung.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "seiten.h"
#include "tabellenaufbau.h"
#include "turnierangaben.h"
#include "zuteilungstext.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QTableWidgetItem *festesItem(const QString &text, Qt::Alignment ausrichtung = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(ausrichtung);
    return i;
}

} // namespace

Zuteilungsreiter::Zuteilungsreiter(Kontext &k, Zugang zugang) : m_k(k), m_zugang(std::move(zugang))
{
    auto *wrLayout = new QVBoxLayout(this);
    wrLayout->setContentsMargins(0, abstand::kMittel, 0, 0);
    auto *wrKopf = new QHBoxLayout;
    m_wrZaehler = new QLabel(this);
    wrKopf->addWidget(m_wrZaehler, 1);
    m_panelKnopf = knopf(tr("Wertungspanel übernehmen …"), this);
    m_panelKnopf->setToolTip(tr("Eine der unter „Wertungspanels“ angelegten Gruppen für dieses Turnier übernehmen"));
    m_panelKnopf->setMenu(new QMenu(m_panelKnopf));
    connect(m_panelKnopf->menu(), &QMenu::aboutToShow, this, [this] { fuellePanelmenue(); });
    wrKopf->addWidget(m_panelKnopf);
    auto *kopieren = knopf(tr("Zuteilung in andere Turniere kopieren …"), this);
    wrKopf->addWidget(kopieren);
    wrLayout->addLayout(wrKopf);
    m_wrGesperrt = new QLabel(tr("Nur Anzeige: Es sind schon Wertungen erfasst. Ausfall oder Ersatz: Reiter der laufenden Runde, „Sonderfall …“, "
                                 "„Wertungsrichter: Ausfall / Tausch …“."),
                              this);
    m_wrGesperrt->setObjectName(QStringLiteral("ablaufstatus"));
    m_wrGesperrt->setProperty("zustand", QStringLiteral("hinweis"));
    m_wrGesperrt->setWordWrap(true);
    m_wrGesperrt->hide();
    wrLayout->addWidget(m_wrGesperrt);
    m_wr = new QTableWidget(0, 4, this);
    m_wr->setHorizontalHeaderLabels({tr("Im Turnier"), tr("Kennung"), tr("Name"), tr("Verein")});
    m_wr->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_wr->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_wr->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_wr->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_wr->verticalHeader()->hide();
    m_wr->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_wr->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_wr->setAlternatingRowColors(true);
    connect(m_wr, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) { angekreuzt(item); });
    wrLayout->addWidget(m_wr, 1);
    auto *wrHinweis = new QLabel(tr("Neue Wertungsrichter werden in der zentralen Liste (links „Wertungsrichter“) "
                                    "angelegt. Die Reihenfolge der Spalten in der Wertung folgt dieser Liste."),
                                 this);
    wrHinweis->setObjectName(QStringLiteral("hinweis"));
    wrHinweis->setWordWrap(true);
    wrLayout->addWidget(wrHinweis);
    m_wrWarnung = new QLabel(this);
    m_wrWarnung->setObjectName(QStringLiteral("warnung"));
    m_wrWarnung->setWordWrap(true);
    wrLayout->addWidget(m_wrWarnung);
    connect(kopieren, &QPushButton::clicked, this, [this] { m_zugang.kopiere(); });
}

QString Zuteilungsreiter::warnung() const { return m_wrWarnung->text(); }

void Zuteilungsreiter::fuelle()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    m_fuellt = true;
    const auto &pool = m_k.v->wertungsrichter;
    const bool gesperrt = wertungsgerichtGesperrt(*t);
    m_wrGesperrt->setVisible(gesperrt);
    const Tabellenaufbau aufbau(m_wr);
    m_wr->setRowCount(static_cast<int>(pool.size()));
    for (int z = 0; z < m_wr->rowCount(); ++z) {
        const Wertungsrichter &w = pool[static_cast<size_t>(z)];
        auto *an = new QTableWidgetItem;
        an->setFlags(gesperrt ? Qt::ItemIsSelectable : Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        const bool drin = std::find(t->wertungsrichterIds.begin(), t->wertungsrichterIds.end(), w.id)
                          != t->wertungsrichterIds.end();
        an->setCheckState(drin ? Qt::Checked : Qt::Unchecked);
        an->setData(Qt::UserRole, w.id);
        m_wr->setItem(z, 0, an);
        m_wr->setItem(z, 1, festesItem(qs(w.kennung), Qt::AlignCenter));
        m_wr->setItem(z, 2, festesItem(qs(w.name)));
        QString verein = qs(w.verein.name);
        if (!w.verein.ltv.empty())
            verein += QStringLiteral(" (%1)").arg(qs(w.verein.ltv));
        m_wr->setItem(z, 3, festesItem(verein));
    }
    m_fuellt = false;
    pruefe();
}

void Zuteilungsreiter::angekreuzt(QTableWidgetItem *item)
{
    Turnier *t = turnier();
    if (m_fuellt || !t || item->column() != 0)
        return;
    const int id = item->data(Qt::UserRole).toInt();
    const bool an = item->checkState() == Qt::Checked;
    auto zuruecksetzen = [&] {
        const QSignalBlocker b(m_wr);
        item->setCheckState(an ? Qt::Unchecked : Qt::Checked);
    };
    if (wertungsgerichtGesperrt(*t)) { // inzwischen gewertet, z. B. über ein Digi
        zuruecksetzen();
        QMetaObject::invokeMethod(this, [this] { fuelle(); }, Qt::QueuedConnection); // Sperre zeigen
        return;
    }
    // Läuft die erste Runde schon, ist aber noch nichts erfasst: Korrektur einer falschen
    // Zuteilung, mit Vermerk. Ein Austausch (TSO D 8.2, D 6.2) geht über den Ablauf.
    std::string vermerk;
    if (turnierHatBegonnen(*t)) {
        const QString titel = tr("Zuteilung berichtigen");
        const QString text = tr("Das Turnier hat begonnen, es ist aber noch nichts erfasst: Eine falsche Zuteilung lässt sich noch "
                                "berichtigen. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“.\n\n"
                                "Mit OK bestätigen: Die Eingabe war falsch und wird berichtigt, es wird niemand ausgetauscht.\n\n"
                                "Begründung für den Turnierbericht:");
        const QString grund = m_zugang.begruendung(titel, text).trimmed();
        if (grund.isEmpty()) {
            zuruecksetzen();
            return;
        }
        vermerk = berichtigungsvermerk(*m_k.v, *t, id, an, grund);
    }
    if (!aendereZuteilung(*t, zuteilungMit(*m_k.v, *t, id, an))) {
        zuruecksetzen();
        return;
    }
    if (!vermerk.empty())
        vermerke(*t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Wertungsgericht", vermerk);
    pruefe();
    m_k.geaendert();
}

bool Zuteilungsreiter::uebernehmePanel(int panelId)
{
    Turnier *t = turnier();
    if (!t || !wendePanelAn(*m_k.v, *t, panelId))
        return false;
    fuelle();
    m_k.geaendert();
    return true;
}

void Zuteilungsreiter::fuellePanelmenue()
{
    QMenu *menue = m_panelKnopf->menu();
    menue->clear();
    if (m_k.v->panels.empty()) {
        menue->addAction(tr("Noch keine Wertungspanels – unter „Stammdaten → Wertungspanels“ anlegen"))->setEnabled(false);
        return;
    }
    // Nach Turnierbeginn kein Tausch des ganzen Wertungsgerichts (TSO D 8.2); der Kern lehnt ihn ebenfalls ab.
    const Turnier *t = turnier();
    const bool begonnen = t && turnierHatBegonnen(*t);
    if (begonnen)
        menue->addAction(tr("Das Turnier hat begonnen – das Wertungsgericht bleibt"))->setEnabled(false);
    for (const Panel &p : m_k.v->panels) {
        const int id = p.id;
        menue->addAction(tr("%1 (%2 Wertungsrichter)").arg(qs(p.name)).arg(p.wertungsrichterIds.size()), this,
                         [this, id] { uebernehmePanel(id); })
            ->setEnabled(!begonnen);
    }
    m_panelKnopf->setToolTip(begonnen ? tr("Das Turnier hat begonnen: Das Wertungsgericht wird nicht mehr als Ganzes getauscht. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“.")
                                      : tr("Eine der unter „Wertungspanels“ angelegten Gruppen für dieses Turnier übernehmen"));
}

void Zuteilungsreiter::pruefe()
{
    Turnier *t = turnier();
    if (!t)
        return;
    m_wrZaehler->setText(tr("<b>%1</b> von %2 Wertungsrichtern der Veranstaltung zugeteilt")
                             .arg(t->wertungsrichterIds.size())
                             .arg(m_k.v->wertungsrichter.size()));
    const Wettbewerbsart *art = Turnierangaben(*m_k.v, m_k.regelwerk, *t).wettbewerbsart();
    m_wrWarnung->setText(Zuteilungswarnung(*m_k.v, *t, art).texte().join(QLatin1Char('\n')));
}

} // namespace tz
