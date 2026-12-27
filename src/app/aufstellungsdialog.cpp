#include "aufstellungsdialog.h"

#include "kern/aufstellung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "anzeigenamen.h"
#include "sprache.h"
#include "systemfarben.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

AufstellungsDialog::AufstellungsDialog(const Veranstaltung &v, int turnierId, int runde, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnier(-1), m_runde(runde)
{
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i)
        if (m_v.turniere[i].id == turnierId)
            m_turnier = static_cast<int>(i);
    setWindowTitle(tr("Aufstellungen"));
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Angekreuzt ist, wer in dieser Runde tanzt. Spätere Runden übernehmen die Aufstellung, bis sie geändert wird."), this);
    was->setWordWrap(true);
    l->addWidget(was);
    auto *z = new QHBoxLayout;
    m_teams = new QListWidget(this);
    m_teams->setAccessibleName(tr("Teams"));
    m_aktive = new QListWidget(this);
    m_aktive->setAccessibleName(tr("Aktive"));
    m_aktive->setMinimumSize(420, 340);
    m_teams->setMinimumWidth(260);
    z->addWidget(m_teams, 1);
    z->addWidget(m_aktive, 2);
    l->addLayout(z, 1);
    m_befund = new QLabel(this);
    m_befund->setWordWrap(true);
    l->addWidget(m_befund);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (m_turnier >= 0) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
        std::vector<const Meldung *> ms;
        for (const Meldung &m : t.meldungen)
            if (m.status != Meldestatus::Abgemeldet
                && (runde >= static_cast<int>(t.runden.size())
                    || std::count(t.runden[static_cast<std::size_t>(runde)].startnummern.begin(),
                                  t.runden[static_cast<std::size_t>(runde)].startnummern.end(), m.startnummer)))
                ms.push_back(&m);
        std::sort(ms.begin(), ms.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
        for (const Meldung *m : ms)
            if (const Starter *s = findeStarter(m_v, m->starterId)) {
                auto *i = new QListWidgetItem(m_teams);
                i->setData(Qt::UserRole, s->id);
                i->setData(Qt::UserRole + 1, QStringLiteral("%1  %2").arg(m->startnummer).arg(QString::fromStdString(anzeigename(*s))));
                pruefeTeam(m_teams->count() - 1);
            }
    }
    connect(m_teams, &QListWidget::currentRowChanged, this, &AufstellungsDialog::zeigeTeam);
    connect(m_aktive, &QListWidget::itemChanged, this, &AufstellungsDialog::uebernimm);
    m_teams->setCurrentRow(0);
}

std::vector<std::string> AufstellungsDialog::stand(int starterId) const
{
    const Starter *s = findeStarter(m_v, starterId);
    return s && m_turnier >= 0 ? startende(m_v.turniere[static_cast<std::size_t>(m_turnier)], m_runde, *s) : std::vector<std::string>();
}

void AufstellungsDialog::pruefeTeam(int zeile)
{
    QListWidgetItem *i = m_teams->item(zeile);
    const Starter *s = i ? findeStarter(m_v, i->data(Qt::UserRole).toInt()) : nullptr;
    if (!s)
        return;
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
    const auto fehler = pruefeAufstellung(t, regelnDesTurniers(m_v, t), *s, stand(s->id));
    i->setText((fehler.empty() ? QString() : QStringLiteral("⚠ ")) + i->data(Qt::UserRole + 1).toString());
    i->setForeground(fehler.empty() ? QBrush() : QBrush(farbe(Farbrolle::Fehler)));
    if (zeile != m_teams->currentRow())
        return;
    QStringList text{tr("%n Aktive aufgestellt.", nullptr, static_cast<int>(stand(s->id).size()))};
    for (const std::string &f : fehler)
        text << kernText(f);
    m_befund->setText(s->aufstellung.empty() ? tr("Zu diesem Team liegen keine Aktiven vor. Sie kommen mit der Startliste der ESV.") : text.join(QLatin1Char('\n')));
    setzeTextrolle(m_befund, fehler.empty() ? Farbrolle::Keine : Farbrolle::Fehler);
}

void AufstellungsDialog::zeigeTeam()
{
    m_fuellt = true;
    m_aktive->clear();
    const QListWidgetItem *team = m_teams->currentItem();
    if (const Starter *s = team ? findeStarter(m_v, team->data(Qt::UserRole).toInt()) : nullptr) {
        const auto dabei = stand(s->id);
        for (const Aktiver *a : sortierteAktive(*s)) {
            const std::string id = aktivenschluessel(*a);
            auto *i = new QListWidgetItem(QString::fromStdString(aktiverText(*a) + (a->person.dtvId.empty() ? "" : "   " + a->person.dtvId)), m_aktive);
            i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            i->setCheckState(std::find(dabei.begin(), dabei.end(), id) != dabei.end() ? Qt::Checked : Qt::Unchecked);
            i->setData(Qt::UserRole, QString::fromStdString(id));
        }
    }
    m_fuellt = false;
    pruefeTeam(m_teams->currentRow());
}

void AufstellungsDialog::uebernimm()
{
    const QListWidgetItem *team = m_teams->currentItem();
    if (m_fuellt || !team)
        return;
    const int id = team->data(Qt::UserRole).toInt();
    std::vector<std::string> neu;
    for (int i = 0; i < m_aktive->count(); ++i)
        if (m_aktive->item(i)->checkState() == Qt::Checked)
            neu.push_back(m_aktive->item(i)->data(Qt::UserRole).toString().toStdString());
    setzeStartende(m_v, m_v.turniere[static_cast<std::size_t>(m_turnier)], m_runde, id, neu);
    std::erase_if(m_geaendert, [id](const Rundenaufstellung &a) { return a.starterId == id; });
    m_geaendert.push_back({id, neu});
    pruefeTeam(m_teams->currentRow());
}

} // namespace tz
