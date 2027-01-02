#include "ausfalldialog.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace tz {

AusfallDialog::AusfallDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern) : Ablaufdialog(std::move(zugriff), eltern)
{
    setWindowTitle(tr("Ausfall / Disqualifikation"));
    auto *form = new QFormLayout(this);
    m_paar = new QComboBox(this);
    for (int nr : r.startnummern)
        m_paar->addItem(nummerMitName(t, nr), nr);
    m_paar->setPlaceholderText(tr("bitte wählen"));
    m_paar->setCurrentIndex(-1); // nichts vorgewählt: ein schnelles OK trifft kein falsches Paar; die Startnummer lässt sich tippen
    m_ab = new QComboBox(this);
    for (const auto &x : effektiveTaenze(t, r))
        m_ab->addItem(anzeigeTanz(x));
    m_ab->setPlaceholderText(tr("bitte wählen"));
    m_ab->setCurrentIndex(-1);
    m_ab->addItem(tr("nach der Runde (nur Disqualifikation)")); // nur Disqualifikation: Die Wertungen bleiben gültig
    m_danach = m_ab->count() - 1;
    m_art = new QComboBox(this);
    m_art->addItems({tr("nicht angetreten"), tr("Aufgabe"), tr("Verletzung"), tr("Disqualifikation")});
    m_art->setPlaceholderText(tr("bitte wählen"));
    m_art->setCurrentIndex(-1);
    if (t.ablauf.schritt > Ablaufschritt::Wertung) { // nach der Wertung: in der Regel eine Disqualifikation
        m_ab->setCurrentIndex(m_danach);
        m_art->setCurrentIndex(static_cast<int>(Ausfallart::Disqualifikation));
    }
    m_entschuldigt = new QCheckBox(tr("entschuldigt"), this);
    m_grund = new QLineEdit(this);
    form->addRow(starterText(v(), t, tr("Paar")), m_paar);
    direktHinweis(form);
    form->addRow(tr("ab Tanz"), m_ab);
    form->addRow(tr("Art"), m_art);
    form->addRow(QString(), m_entschuldigt);
    form->addRow(tr("Begründung"), m_grund);
    auto *flaeche = new QLabel(tr("Hat das Paar die Fläche nicht betreten, bitte „nicht angetreten“ wählen: Dann zählt es nicht zum Feld. "
                                  "Sonst bekommt es die schlechteste Wertung."), this);
    flaeche->setWordWrap(true);
    form->addRow(flaeche);
    m_knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Vermerken"));
    form->addRow(m_knoepfe);
    connect(m_paar, &QComboBox::currentIndexChanged, this, [this] { zeigeFreigabe(); });
    connect(m_ab, &QComboBox::currentIndexChanged, this, [this] { zeigeFreigabe(); });
    connect(m_art, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (i == static_cast<int>(Ausfallart::NichtAngetreten) && m_ab->currentIndex() < 0)
            m_ab->setCurrentIndex(0); // wer nicht antritt, fehlt vom ersten Tanz an
    });
    connect(m_art, &QComboBox::currentIndexChanged, this, [this] { zeigeFreigabe(); });
    zeigeFreigabe();
    connect(m_knoepfe, &QDialogButtonBox::accepted, this, [this] { pruefeUndSchliesse(); });
    connect(m_knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void AusfallDialog::zeigeFreigabe()
{
    m_knoepfe->button(QDialogButtonBox::Ok)->setEnabled(m_paar->currentIndex() >= 0 && m_art->currentIndex() >= 0 && m_ab->currentIndex() >= 0
                                                        && (m_ab->currentIndex() != m_danach || m_art->currentIndex() == static_cast<int>(Ausfallart::Disqualifikation)));
}

void AusfallDialog::pruefeUndSchliesse()
{
    if (m_art->currentIndex() == static_cast<int>(Ausfallart::Disqualifikation) && m_grund->text().trimmed().isEmpty()) {
        meldung(tr("Disqualifikation"), tr("Eine Disqualifikation braucht eine Begründung (Turnierbericht)."));
        return;
    }
    accept();
}

Rundenausfall AusfallDialog::ausfall() const
{
    Rundenausfall a;
    a.startnummer = m_paar->currentData().toInt();
    a.abTanz = m_ab->currentIndex();
    a.art = static_cast<Ausfallart>(m_art->currentIndex());
    a.entschuldigt = m_entschuldigt->isChecked();
    a.begruendung = m_grund->text().trimmed().toStdString();
    return a;
}

} // namespace tz
