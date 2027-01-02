#include "wrgruppendialog.h"

#include "kern/formation.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>

namespace tz {

WrGruppenDialog::WrGruppenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_t(t), m_runde(r)
{
    setWindowTitle(tr("Wertungsrichter-Gruppen"));
    auto *l = new QFormLayout(this);
    for (int id : effektiveWertungsrichter(t, r)) {
        auto *c = new QComboBox(this);
        for (const Wrgruppe &g : r.wrGruppen)
            c->addItem(QString::fromStdString(g.name) + QStringLiteral(" (") + QString::fromStdString(gebieteText(g)) + QLatin1Char(')'));
        for (std::size_t g = 0; g < r.wrGruppen.size(); ++g)
            if (wrGruppe(r, id) == &r.wrGruppen[g])
                c->setCurrentIndex(static_cast<int>(g));
        l->addRow(wrName(id), c);
        m_felder.emplace_back(id, c);
    }
    m_hinweis = new QLabel(this);
    m_hinweis->setWordWrap(true);
    l->addRow(m_hinweis);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = k->button(QDialogButtonBox::Ok);
    l->addRow(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    for (const auto &f : m_felder)
        connect(f.second, &QComboBox::currentIndexChanged, this, [this] { pruefe(); });
    pruefe();
}

std::vector<Wrgruppe> WrGruppenDialog::gruppen() const
{
    std::vector<Wrgruppe> l = m_runde.wrGruppen;
    for (Wrgruppe &g : l)
        g.wertungsrichterIds.clear();
    for (const auto &[id, c] : m_felder)
        l[static_cast<std::size_t>(c->currentIndex())].wertungsrichterIds.push_back(id);
    return l;
}

void WrGruppenDialog::pruefe()
{
    Runde probe = m_runde;
    probe.wrGruppen = gruppen();
    const QString grund = regelsatz(wrGruppenHindernis(m_t, probe));
    m_hinweis->setText(grund);
    m_ok->setEnabled(grund.isEmpty());
}

} // namespace tz
