#include "verwarnungdialog.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace tz {

VerwarnungDialog::VerwarnungDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern) : Ablaufdialog(std::move(zugriff), eltern), m_t(t)
{
    setWindowTitle(tr("Verwarnung"));
    auto *form = new QFormLayout(this);
    m_wer = new QComboBox(this);
    for (int nr : r.startnummern)
        m_wer->addItem(nummerMitName(t, nr) + (frueher(nr).isEmpty() ? QString() : QStringLiteral(" – ") + tr("schon verwarnt")), nr);
    m_wer->setPlaceholderText(tr("bitte wählen"));
    m_wer->setCurrentIndex(-1);
    m_grund = new QLineEdit(this);
    m_grund->setPlaceholderText(tr("z. B. Hebefigur"));
    form->addRow(starterText(v(), t, tr("Paar")), m_wer);
    form->addRow(tr("Verstoß"), m_grund);
    m_hinweis = new QLabel(this);
    m_hinweis->setWordWrap(true);
    m_hinweis->setMinimumWidth(380);
    form->addRow(m_hinweis);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = k->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Vermerken"));
    form->addRow(k);
    connect(m_wer, &QComboBox::currentIndexChanged, this, [this] { zeige(); });
    connect(m_grund, &QLineEdit::textChanged, this, [this] { zeige(); });
    zeige();
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QStringList VerwarnungDialog::frueher(int startnummer) const
{
    QStringList l;
    for (int i = 0; i < static_cast<int>(m_t.runden.size()); ++i)
        for (const Verwarnung &x : m_t.runden[static_cast<std::size_t>(i)].verwarnungen)
            if (x.startnummer == startnummer)
                l << QStringLiteral("%1: %2").arg(anzeigeRunde(v(), m_t, i), QString::fromStdString(x.grund));
    return l;
}

void VerwarnungDialog::zeige()
{
    const QStringList l = m_wer->currentIndex() >= 0 ? frueher(m_wer->currentData().toInt()) : QStringList();
    m_hinweis->setText(l.isEmpty() ? tr("Die Verwarnung steht im Turnierbericht und ändert die Wertung nicht. Der Supervisor gibt sie an Trainer oder Betreuer weiter.")
                                   : tr("Schon verwarnt (%1). Beim zweiten Verstoß folgt die Disqualifikation: Sonderfall „Ausfall / Disqualifikation …“.").arg(l.join(QStringLiteral("; "))));
    m_ok->setEnabled(m_wer->currentIndex() >= 0 && !m_grund->text().trimmed().isEmpty());
}

Verwarnung VerwarnungDialog::verwarnung() const { return {m_wer->currentData().toInt(), m_grund->text().trimmed().toStdString()}; }

} // namespace tz
