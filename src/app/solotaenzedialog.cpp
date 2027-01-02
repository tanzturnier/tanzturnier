#include "solotaenzedialog.h"

#include "anzeigenamen.h"

#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
bool enthaelt(const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); }
} // namespace

SolotaenzeDialog::SolotaenzeDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_folgen(solofolgenDerOrte(t, regelnDesTurniers(v(), t))), m_taenze(effektiveTaenze(t, r))
{
    setWindowTitle(tr("Solotänze"));
    auto *l = new QVBoxLayout(this);
    QStringList namen;
    for (const std::string &tanz : solotaenzeVorgabe(t, regelnDesTurniers(v(), t)))
        namen << anzeigeTanz(tanz);
    auto *text = new QLabel(istAjsRunde(r) ? tr("Welche Tänze werden im Finale solo getanzt? Die übrigen tanzen alle gemeinsam. Üblich sind: %1.")
                                                 .arg(namen.join(QStringLiteral(", ")))
                                           : tr("Welche Tänze werden im Finale erst solo und dann in der Gruppe getanzt? Beide Auftritte zusammen sind eine Wertung. "
                                                "Üblich sind zwei (%1).")
                                                 .arg(namen.join(QStringLiteral(", "))),
                            this);
    text->setWordWrap(true);
    l->addWidget(text);
    if (!m_folgen.empty())
        baueOrte(l);
    for (std::size_t i = 0; i < m_taenze.size(); ++i) {
        auto *k = new QCheckBox(anzeigeTanz(m_taenze[i]), this);
        k->setChecked(istSoloauftritt(t, r, static_cast<int>(i)));
        l->addWidget(k);
        m_kaesten.push_back(k);
    }
    if (m_ort)
        waehleOrt(r);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(b);
}

// Grand Slams tanzen an jedem Ort eine andere Folge; vorgewählt ist der Ort der Veranstaltung.
void SolotaenzeDialog::baueOrte(QVBoxLayout *l)
{
    m_ort = new QComboBox(this);
    m_ort->setObjectName(QStringLiteral("solofolgeOrt"));
    m_ort->addItem(tr("Eigene Auswahl"));
    for (const Solofolge &f : m_folgen) {
        QStringList taenze;
        for (const std::string &tanz : f.taenze)
            taenze << (enthaelt(f.solo, tanz) ? tr("%1 (solo)") : QStringLiteral("%1")).arg(anzeigeTanz(tanz));
        m_ort->addItem(f.duell ? tr("%1 (Duell-Finale)").arg(qs(f.ort)) : qs(f.ort));
        m_ort->setItemData(m_ort->count() - 1,
                           f.duell ? tr("Kein Tanz solo und keiner mit allen: Je Tanz tanzen dreimal zwei Paare, jedes Paar trifft einmal auf jedes andere.")
                                   : taenze.join(QStringLiteral(", ")),
                           Qt::ToolTipRole);
    }
    auto *zeile = new QHBoxLayout;
    auto *titel = new QLabel(tr("Tanzfolge des Grand Slams in:"), this);
    titel->setBuddy(m_ort);
    zeile->addWidget(titel);
    zeile->addWidget(m_ort, 1);
    l->addLayout(zeile);
    auto *folgetext = new QLabel(this);
    folgetext->setWordWrap(true);
    l->addWidget(folgetext);
    connect(m_ort, &QComboBox::currentIndexChanged, folgetext, [this, folgetext](int i) { folgetext->setText(m_ort->itemData(i, Qt::ToolTipRole).toString()); });
}

void SolotaenzeDialog::waehleOrt(const Runde &r)
{
    connect(m_ort, &QComboBox::currentIndexChanged, this, [this](int i) {
        for (QCheckBox *k : m_kaesten)
            k->setEnabled(i == 0);
    });
    const auto duell = std::find_if(m_folgen.begin(), m_folgen.end(), [](const Solofolge &f) { return f.duell; });
    m_ort->setCurrentIndex(istDuellfinale(r) && duell != m_folgen.end() ? static_cast<int>(duell - m_folgen.begin()) + 1
                                                                       : solofolgeFuerOrt(m_folgen, v().turnierstaette.ort) + 1);
}

const Solofolge *SolotaenzeDialog::folge() const
{
    return m_ort && m_ort->currentIndex() > 0 ? &m_folgen[static_cast<std::size_t>(m_ort->currentIndex() - 1)] : nullptr;
}

std::vector<std::string> SolotaenzeDialog::solotaenze() const
{
    const Solofolge *f = folge();
    std::vector<std::string> l;
    for (std::size_t i = 0; i < m_kaesten.size(); ++i)
        if (f ? enthaelt(f->solo, m_taenze[i]) : m_kaesten[i]->isChecked())
            l.push_back(m_taenze[i]);
    return l;
}

bool SolotaenzeDialog::unveraendert(const Turnier &t, const Runde &r) const
{
    const Solofolge *f = folge();
    const bool duell = f && f->duell;
    if (duell != istDuellfinale(r) || (f && !duell && f->taenze != m_taenze))
        return false;
    const std::vector<std::string> neu = solotaenze();
    for (std::size_t i = 0; i < m_kaesten.size(); ++i)
        if (enthaelt(neu, m_taenze[i]) != istSoloauftritt(t, r, static_cast<int>(i)))
            return false;
    return true;
}

} // namespace tz
