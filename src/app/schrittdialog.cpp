#include "schrittdialog.h"

#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>

namespace tz {

SchrittDialog::SchrittDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern) : Ablaufdialog(std::move(zugriff), eltern)
{
    setWindowTitle(tr("Schrittbegrenzung"));
    auto *form = new QFormLayout(this);
    m_paar = new QComboBox(this);
    for (int nr : r.startnummern) {
        QString text = nummerMitName(t, nr);
        if (!schrittverwarnungVorhanden(v(), t, nr).empty())
            text += QStringLiteral(" – ") + tr("schon verwarnt");
        m_paar->addItem(text, nr);
    }
    m_paar->setPlaceholderText(tr("bitte wählen"));
    m_paar->setCurrentIndex(-1);
    m_art = new QComboBox(this);
    m_art->setPlaceholderText(tr("bitte wählen"));
    const Regelwerk &fassung = regelnDesTurniers(v(), t);
    m_art->addItems({tr("Verwarnung wegen Schrittbegrenzung (%1)").arg(QString::fromStdString(fundstelle(fassung, Fundstelle::VerwarnungSchrittbegrenzung))),
                     tr("Disqualifikation wegen Schrittbegrenzung (%1)").arg(QString::fromStdString(fundstelle(fassung, Fundstelle::DisqualifikationSchritt)))});
    m_art->setCurrentIndex(-1);
    form->addRow(starterText(v(), t, tr("Paar")), m_paar);
    form->addRow(tr("Vermerk"), m_art);
    auto *hinweis = new QLabel(starterAbweichend(v(), t)
                                   ? tr("Ein vorhandener Vermerk zu dieser Startnummer in dieser Runde wird ersetzt. "
                                        "Das Protokoll der Kontrollkommission dem Turnierbericht beilegen.")
                                   : tr("Ein vorhandener Vermerk des Paares in dieser Runde wird ersetzt. "
                                        "Das Protokoll der Kontrollkommission dem Turnierbericht beilegen."),
                               this);
    hinweis->setWordWrap(true);
    form->addRow(hinweis);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    k->button(QDialogButtonBox::Ok)->setText(tr("Vermerken"));
    form->addRow(k);
    const auto freigabe = [this, k] { k->button(QDialogButtonBox::Ok)->setEnabled(m_paar->currentIndex() >= 0 && m_art->currentIndex() >= 0); };
    connect(m_paar, &QComboBox::currentIndexChanged, this, freigabe);
    connect(m_art, &QComboBox::currentIndexChanged, this, freigabe);
    freigabe();
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

int SchrittDialog::startnummer() const { return m_paar->currentData().toInt(); }
bool SchrittDialog::disqualifikation() const { return m_art->currentIndex() == 1; }

} // namespace tz
