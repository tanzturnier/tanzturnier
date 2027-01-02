#include "nichtangetretendialog.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/nachtrag.h"
#include "kern/rundenvermerk.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
QTableWidgetItem *fest(const QString &text)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return i;
}

bool enthaelt(const std::vector<int> &l, int nr) { return std::find(l.begin(), l.end(), nr) != l.end(); }
} // namespace

NichtAngetretenDialog::NichtAngetretenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_runde(r), m_liegtVor(kreuzeLiegenVor(r)), m_verdacht(ohneJedesKreuz(r))
{
    setObjectName(QStringLiteral("nichtAngetretenDialog"));
    setWindowTitle(tr("Nicht angetreten: %1").arg(anzeigeRunde(v(), t, t.ablauf.runde)));
    resize(620, 560);
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(starterText(v(), t, tr("Paare ankreuzen, die in dieser Runde nicht getanzt haben. Haben sie im ganzen Turnier nicht getanzt, "
                                                   "gehören sie nicht zum Starterfeld und bekommen keinen Platz.")), this);
    text->setWordWrap(true);
    l->addWidget(text);
    m_nummer = new QLineEdit(this);
    m_nummer->setObjectName(QStringLiteral("nichtAngetretenNummer"));
    m_nummer->setPlaceholderText(tr("Startnummer, dann Eingabetaste"));
    m_nummer->setAccessibleName(tr("Startnummer"));
    l->addWidget(m_nummer);
    m_nur = new QCheckBox(tr("nur ohne Kreuz zeigen (%1)").arg(m_verdacht.size()), this);
    m_nur->setObjectName(QStringLiteral("nichtAngetretenFilter"));
    m_nur->setVisible(!m_verdacht.empty());
    l->addWidget(m_nur);
    baueListe(t);
    l->addWidget(m_liste, 1);
    connect(m_nur, &QCheckBox::toggled, this, [this] { filtere(); });
    baueKnoepfe(l);
    connect(m_liste, &QTableWidget::itemChanged, this, [this] { zeigeStand(); });
    connect(m_nummer, &QLineEdit::returnPressed, this, [this] { waehleNummer(); });
    m_nur->setChecked(!m_verdacht.empty() && t.ablauf.schritt == Ablaufschritt::Qualifikation);
    zeigeStand();
    m_nummer->setFocus();
}

void NichtAngetretenDialog::baueListe(const Turnier &t)
{
    m_liste = new QTableWidget(static_cast<int>(m_runde.startnummern.size()), 3, this);
    m_liste->setObjectName(QStringLiteral("nichtAngetretenListe"));
    m_liste->setHorizontalHeaderLabels({tr("Nr."), starterText(v(), t, tr("Paar")), tr("Stand")});
    m_liste->verticalHeader()->hide();
    m_liste->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_liste->setSelectionBehavior(QAbstractItemView::SelectRows);
    Runde roh = m_runde;
    roh.ausfaelle.clear();
    m_summen = kreuzsummenDerRunde(roh);
    for (int z = 0; z < m_liste->rowCount(); ++z)
        fuelleZeile(t, z);
    m_liste->resizeColumnToContents(0);
    m_liste->resizeColumnToContents(2);
}

void NichtAngetretenDialog::fuelleZeile(const Turnier &t, int z)
{
    const auto i = static_cast<std::size_t>(z);
    const int nr = m_runde.startnummern[i];
    const Starter *s = starterMitNummer(v(), t, nr);
    const Rundenausfall *a = vermerkterAusfall(m_runde, nr);
    const bool frei = nachtragAenderbar(m_runde, nr);
    const bool offen = m_runde.eingabeart == Eingabeart::Kreuzsumme && (i >= m_runde.kreuzsummen.size() || m_runde.kreuzsummen[i] < 0);
    auto *n = fest(QString::number(nr));
    n->setFlags(frei ? Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable : Qt::ItemIsSelectable);
    n->setCheckState(a && a->art == Ausfallart::NichtAngetreten && a->abTanz <= 0 ? Qt::Checked : Qt::Unchecked);
    m_liste->setItem(z, 0, n);
    m_liste->setItem(z, 1, fest(s ? nameMitSperre(*s) : QString()));
    QString stand = !m_liegtVor || offen ? QString() : m_summen[i] == 0 ? tr("ohne Kreuz") : tr("%n Kreuz(e)", nullptr, m_summen[i]);
    if (a)
        stand += (stand.isEmpty() ? QString() : QStringLiteral(", ")) + kernText(ausfallName(a->art));
    auto *st = fest(stand);
    if (!frei)
        st->setToolTip(tr("Dieser Vermerk lässt sich hier nicht ändern. Dazu „Sonderfall …“ in der Wertung benutzen."));
    m_liste->setItem(z, 2, st);
}

void NichtAngetretenDialog::baueKnoepfe(QVBoxLayout *l)
{
    m_entschuldigt = new QCheckBox(tr("neu ausgetragene entschuldigt"), this);
    l->addWidget(m_entschuldigt);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("nichtAngetretenStand"));
    l->addWidget(m_stand);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    k->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    k->button(QDialogButtonBox::Ok)->setAutoDefault(false); // die Eingabetaste gehört dem Nummernfeld
    k->button(QDialogButtonBox::Ok)->setDefault(false);
    k->button(QDialogButtonBox::Cancel)->setAutoDefault(false);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void NichtAngetretenDialog::filtere()
{
    for (int z = 0; z < m_liste->rowCount(); ++z) {
        const bool da = enthaelt(m_verdacht, m_runde.startnummern[static_cast<std::size_t>(z)]);
        m_liste->setRowHidden(z, m_nur->isChecked() && !da && m_liste->item(z, 0)->checkState() != Qt::Checked);
    }
}

void NichtAngetretenDialog::zeigeStand() { m_stand->setText(tr("%n nicht angetreten", nullptr, static_cast<int>(gewaehlt().size()))); }

void NichtAngetretenDialog::waehleNummer()
{
    const int nr = m_nummer->text().trimmed().toInt();
    const auto i = std::find(m_runde.startnummern.begin(), m_runde.startnummern.end(), nr);
    m_nummer->clear();
    if (i == m_runde.startnummern.end() || !nachtragAenderbar(m_runde, nr)) {
        QApplication::beep();
        m_stand->setText(i == m_runde.startnummern.end() ? tr("Nr. %1 steht nicht in dieser Runde.").arg(nr) : tr("Nr. %1 hat schon einen anderen Vermerk.").arg(nr));
        return;
    }
    const int z = static_cast<int>(i - m_runde.startnummern.begin());
    auto *n = m_liste->item(z, 0);
    n->setCheckState(n->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    m_liste->setRowHidden(z, false);
    m_liste->scrollToItem(n);
}

std::vector<int> NichtAngetretenDialog::gewaehlt() const
{
    std::vector<int> n;
    for (int z = 0; z < m_liste->rowCount(); ++z)
        if (m_liste->item(z, 0)->checkState() == Qt::Checked)
            n.push_back(m_runde.startnummern[static_cast<std::size_t>(z)]);
    return n;
}

bool NichtAngetretenDialog::entschuldigt() const { return m_entschuldigt->isChecked(); }

QStringList NichtAngetretenDialog::neuMitKreuzen() const
{
    QStringList l;
    if (!m_liegtVor)
        return l;
    const std::vector<int> nicht = gewaehlt();
    for (std::size_t i = 0; i < m_runde.startnummern.size(); ++i) {
        const int nr = m_runde.startnummern[i];
        if (m_summen[i] > 0 && enthaelt(nicht, nr) && !vermerkterAusfall(m_runde, nr))
            l << QString::number(nr);
    }
    return l;
}

} // namespace tz
