#include "stichrundendialog.h"

#include "anzeigenamen.h"

#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

StichrundenDialog::StichrundenDialog(const Veranstaltung &v, const Turnier &t, const Stichrunde &s, const Regelwerk &regeln,
                                     QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_t(t)
    , m_regeln(regeln)
    , m_s(s)
{
    setWindowTitle(s.zweck == Stichrundenzweck::PlatzEins ? tr("Stichrunde um Platz %1").arg(std::max(1, s.platzVon)) : tr("Stichrunde zur Meisterschaftsqualifikation"));
    auto *l = new QVBoxLayout(this);
    auto *kopf = new QHBoxLayout;
    m_wr = new QComboBox(this);
    kopf->addWidget(new QLabel(tr("Zettel von"), this));
    kopf->addWidget(m_wr, 1);
    l->addLayout(kopf);
    m_tabelle = new QTableWidget(this);
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    l->addWidget(m_tabelle, 1);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("hinweis"));
    m_stand->setWordWrap(true);
    l->addWidget(m_stand);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    l->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    const auto &ids = richterDerStichrunde(m_t, m_s);
    const auto &taenze = taenzeDerStichrunde(m_t, m_s);
    // Altbestand oder geänderte Besetzung: Wertungsfeld passend anlegen.
    m_s.wertungen.resize(taenze.size());
    for (auto &tanz : m_s.wertungen) {
        tanz.resize(m_s.startnummern.size());
        for (auto &zeile : tanz)
            zeile.resize(ids.size(), 0);
    }
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const Wertungsrichter *w = findeWertungsrichter(m_v, ids[i]);
        const QString kennung = w && !w->kennung.empty() ? qs(w->kennung) : qs(wrKennung(static_cast<int>(i)));
        m_wr->addItem(kennung + (w ? QStringLiteral(" ") + qs(w->name) : QString()), static_cast<int>(i));
    }
    connect(m_wr, &QComboBox::currentIndexChanged, this, [this] { fuelle(); });
    connect(m_tabelle, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *i) {
        if (m_fuellt)
            return;
        bool ok = false;
        const int p = i->text().trimmed().toInt(&ok);
        setzePlatz(m_wr->currentIndex(), i->column(), i->row(), ok ? p : 0);
    });
    fuelle();
}

int StichrundenDialog::richterZahl() const { return static_cast<int>(richterDerStichrunde(m_t, m_s).size()); }

void StichrundenDialog::setzePlatz(int richter, int tanz, int paar, int platz)
{
    if (tanz < 0 || tanz >= static_cast<int>(m_s.wertungen.size()) || paar < 0
        || paar >= static_cast<int>(m_s.startnummern.size()) || richter < 0 || richter >= richterZahl())
        return;
    const int n = static_cast<int>(m_s.startnummern.size());
    m_s.wertungen[static_cast<std::size_t>(tanz)][static_cast<std::size_t>(paar)][static_cast<std::size_t>(richter)] =
        platz >= 1 && platz <= n ? platz : 0;
    // Zettel gilt als erfasst, sobald er vollständig ist.
    const int wrId = richterDerStichrunde(m_t, m_s)[static_cast<std::size_t>(richter)];
    bool voll = true;
    for (const auto &t : m_s.wertungen)
        for (const auto &z : t)
            voll = voll && z[static_cast<std::size_t>(richter)] > 0;
    auto &e = m_s.erfassteZettel;
    e.erase(std::remove(e.begin(), e.end(), wrId), e.end());
    if (voll)
        e.push_back(wrId);
    if (richter == m_wr->currentIndex())
        fuelle();
    else
        zeigeStand();
}

void StichrundenDialog::fuelle()
{
    m_fuellt = true;
    const auto &taenze = taenzeDerStichrunde(m_t, m_s);
    const int w = std::max(0, m_wr->currentIndex());
    m_tabelle->setRowCount(static_cast<int>(m_s.startnummern.size()));
    m_tabelle->setColumnCount(static_cast<int>(taenze.size()));
    QStringList kopf, zeilen;
    for (const auto &x : taenze)
        kopf << anzeigeTanz(x);
    for (int nr : m_s.startnummern)
        zeilen << QString::number(nr);
    m_tabelle->setHorizontalHeaderLabels(kopf);
    m_tabelle->setVerticalHeaderLabels(zeilen);
    for (int d = 0; d < static_cast<int>(taenze.size()); ++d)
        for (int i = 0; i < static_cast<int>(m_s.startnummern.size()); ++i) {
            const int p = w < richterZahl() ? m_s.wertungen[static_cast<std::size_t>(d)][static_cast<std::size_t>(i)][static_cast<std::size_t>(w)] : 0;
            auto *it = new QTableWidgetItem(p > 0 ? QString::number(p) : QString());
            it->setTextAlignment(Qt::AlignCenter);
            m_tabelle->setItem(i, d, it);
        }
    m_fuellt = false;
    zeigeStand();
}

void StichrundenDialog::zeigeStand()
{
    const std::string fehlt = stichrundeUnvollstaendig(m_t, m_s, m_regeln);
    m_stand->setText(fehlt.empty() ? kernText(stichrundenText(m_t, m_s, m_regeln))
                                   : tr("Plätze 1 bis %1 je Tanz und Wertungsrichter. %2")
                                         .arg(m_s.startnummern.size())
                                         .arg(qs(fehlt)));
}

} // namespace tz
