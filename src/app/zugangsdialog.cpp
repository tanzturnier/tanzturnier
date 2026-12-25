#include "zugangsdialog.h"

#include "esvzugang.h"
#include "wdsfdialog.h"

#include <QDialogButtonBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace tz {

ZugangsDialog::ZugangsDialog(Reiter reiter, QWidget *eltern) : QDialog(eltern)
{
    setWindowTitle(tr("Zugangsdaten DTV/WDSF"));
    auto *layout = new QVBoxLayout(this);
    m_reiter = new QTabWidget(this);
    m_esv = new EsvZugangSeite(m_reiter);
    m_wdsf = new WdsfZugangSeite(m_reiter);
    m_reiter->addTab(m_esv, tr("DTV (ESV)"));
    m_reiter->addTab(m_wdsf, tr("WDSF"));
    layout->addWidget(m_reiter);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &ZugangsDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(knoepfe);

    m_reiter->setCurrentIndex(reiter == Reiter::Wdsf ? 1 : 0);
    m_reiter->currentWidget()->setFocus();
}

void ZugangsDialog::accept()
{
    // Lässt sich ein Reiter nicht speichern, bleibt der Dialog dort stehen.
    // Die ESV zuerst: Eine unbrauchbare Adresse hält auf, bevor etwas gespeichert ist.
    if (!m_esv->speichere()) {
        m_reiter->setCurrentWidget(m_esv);
        return;
    }
    if (!m_wdsf->speichere()) {
        m_reiter->setCurrentWidget(m_wdsf);
        return;
    }
    QDialog::accept();
}

} // namespace tz
