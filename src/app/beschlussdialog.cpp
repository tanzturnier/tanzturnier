#include "beschlussdialog.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "starterbezeichnung.h"

#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

bool beschlussErfasst(const Turnier &t, int startnummer)
{
    return std::any_of(t.meldungen.begin(), t.meldungen.end(), [startnummer](const Meldung &m) { return m.startnummer == startnummer && m.beschluss.erfasst; });
}

BeschlussDialog::BeschlussDialog(Ablaufzugriff zugriff, const Turnier &t, const Stand &stand, const QString &titel, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern)
{
    const Beschlussrahmen &rahmen = stand.rahmen;
    setWindowTitle(titel);
    auto *l = new QVBoxLayout(this);
    auto *info = new QLabel(regelsatz(rahmen.text) + QStringLiteral("\n")
                                + tr("Leertaste kreuzt den gewählten Eintrag an oder ab, Eingabe übernimmt.")
                                + (rahmen.ersatzbestaetigung.empty()
                                       ? QString()
                                       : tr(" Wirksam mit der Verkündung; die Eintragung beaufsichtigt der Beisitzer "
                                            "(TSO D 5.5.6).")),
                            this);
    if (!stand.angaben.ltv.empty())
        info->setText(info->text() + QLatin1Char('\n') + tr("Gemeinsame Landesmeisterschaft: Es zählt der Platz im eigenen Landesverband."));
    info->setWordWrap(true);
    l->addWidget(info);
    m_liste = new QListWidget(this);
    m_liste->setAccessibleName(starterText(v(), t, tr("Paare, für die ein Aufstieg durch Beschluss erfasst werden kann")));
    for (int nr : stand.nummern) {
        auto *i = new QListWidgetItem(zeile(t, stand, nr), m_liste);
        i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        i->setCheckState(beschlussErfasst(t, nr) ? Qt::Checked : Qt::Unchecked);
        i->setData(Qt::UserRole, nr);
    }
    m_liste->setCurrentRow(0);
    l->addWidget(m_liste, 1);
    auto *form = new QFormLayout;
    m_bemerkung = new QLineEdit(this);
    m_bemerkung->setPlaceholderText(tr("optional, z. B. Beschluss des LTV vom …"));
    form->addRow(starterText(v(), t, tr("&Bemerkung (für neu angekreuzte Paare)")), m_bemerkung);
    l->addLayout(form);
    if (rahmen.pflicht) {
        auto *pflicht = new QLabel(tr("Pflicht: Die Plätze 1 bis 3 müssen aufsteigen (%1).").arg(qs(rahmen.fundstelle)), this);
        pflicht->setObjectName(QStringLiteral("hinweis"));
        pflicht->setWordWrap(true);
        l->addWidget(pflicht);
    }
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_liste->setFocus();
}

QString BeschlussDialog::zeile(const Turnier &t, const Stand &stand, int nr) const
{
    QString platz;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen)
        if (z.startnummer == nr)
            platz = qs(platzText(z.platz));
    const auto &ltv = stand.angaben.ltv;
    if (!platz.isEmpty() && !ltv.empty() && !ltv.at(nr).empty())
        platz = tr("%1 (im Landesverband %2: %3)").arg(platz, qs(ltv.at(nr)), qs(platzText(beschlussplatz(stand.ergebnis, nr, stand.angaben))));
    const Starter *s = starterMitNummer(v(), t, nr);
    const QString text = tr("Platz %1   Nr. %2   %3").arg(platz).arg(nr).arg(s ? paarName(*s) : QString());
    const std::string grund = beschlussUnzulaessig(t, regelnDesTurniers(v(), t), stand.ergebnis, nr, stand.angaben);
    return grund.empty() ? text : text + tr("   – nicht mehr zulässig: %1").arg(regelsatz(grund));
}

std::vector<std::pair<int, bool>> BeschlussDialog::wahl() const
{
    std::vector<std::pair<int, bool>> l;
    for (int r = 0; r < m_liste->count(); ++r)
        l.emplace_back(m_liste->item(r)->data(Qt::UserRole).toInt(), m_liste->item(r)->checkState() == Qt::Checked);
    return l;
}

QString BeschlussDialog::bemerkung() const { return m_bemerkung->text().trimmed(); }

} // namespace tz
