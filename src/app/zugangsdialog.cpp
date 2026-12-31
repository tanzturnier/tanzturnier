#include "zugangsdialog.h"

#include "esvzugang.h"
#include "systemfarben.h"
#include "wdsfdialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QScrollArea>
#include <QTabWidget>
#include <QTimer>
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
    auto *inhalt = new QWidget; // rollt auf kleinen Bildschirmen, die Knöpfe bleiben stehen
    auto *il = new QVBoxLayout(inhalt);
    il->setContentsMargins(0, 0, 0, 0);
    il->addWidget(m_reiter);
    m_rolle = rollbar(inhalt, true);
    layout->addWidget(m_rolle, 1);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &ZugangsDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(knoepfe);

    m_reiter->setCurrentIndex(reiter == Reiter::Wdsf ? 1 : 0);
    m_reiter->currentWidget()->setFocus();
}

// Auf kleinen Bildschirmen steht der Grund sonst außerhalb des Sichtfelds.
void ZugangsDialog::zeigeGrund(QWidget *seite, QWidget *meldung)
{
    m_reiter->setCurrentWidget(seite);
    QTimer::singleShot(0, m_rolle, [this, meldung] { m_rolle->ensureWidgetVisible(meldung); });
}

void ZugangsDialog::accept()
{
    // Lässt sich ein Reiter nicht speichern, bleibt der Dialog dort stehen.
    // Die ESV zuerst: Eine unbrauchbare Adresse hält auf, bevor etwas gespeichert ist.
    if (!m_esv->speichere()) {
        zeigeGrund(m_esv, m_esv->meldung());
        return;
    }
    if (!m_wdsf->speichere()) {
        zeigeGrund(m_wdsf, m_wdsf->meldung());
        return;
    }
    QDialog::accept();
}

} // namespace tz
