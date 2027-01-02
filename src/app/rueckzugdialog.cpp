#include "rueckzugdialog.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/regelfassung.h"
#include "kern/rundenvermerk.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>

#include <algorithm>

namespace tz {

RueckzugDialog::RueckzugDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, const QString &nachruecken, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_kandidaten(nachrueckKandidaten(t, t.ablauf.runde)),
      // WDSF HB 1.22: Bei einem Rückzug rückt niemand nach. Mehrere Gleichplatzierte entscheidet „Nachrücken“.
      m_ruecktNach(m_kandidaten.size() == 1 && verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
{
    setObjectName(QStringLiteral("rueckzugDialog"));
    setWindowTitle(starterText(v(), t, tr("Paar zieht zurück")));
    auto *form = new QFormLayout(this);
    m_paar = new QComboBox(this);
    fuellePaare(t, r);
    m_entschuldigt = new QCheckBox(tr("entschuldigt"), this);
    m_nach = new QCheckBox(this);
    if (m_ruecktNach)
        beschrifteNachruecker(t);
    m_nach->setVisible(m_ruecktNach);
    QStringList nummern;
    for (int nr : m_kandidaten)
        nummern << QString::number(nr);
    auto *mehrere = new QLabel(tr("Zum Nachrücken stehen mehrere gleich platziert (Nr. %1). Danach „Sonderfall …“, „%2“ wählen.")
                                   .arg(nummern.join(QStringLiteral(", ")), nachruecken), this);
    mehrere->setWordWrap(true);
    mehrere->setVisible(m_kandidaten.size() > 1 && verbandDesTurniers(t) != Verband::WDSF); // nur WDSF
    form->addRow(starterText(v(), t, tr("Paar")), m_paar);
    direktHinweis(form);
    form->addRow(QString(), m_entschuldigt);
    form->addRow(QString(), m_nach);
    if (mehrere->isVisibleTo(this))
        form->addRow(mehrere);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    k->button(QDialogButtonBox::Ok)->setText(tr("Austragen"));
    k->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(m_paar, &QComboBox::currentIndexChanged, this, [k](int i) { k->button(QDialogButtonBox::Ok)->setEnabled(i >= 0); });
    form->addRow(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void RueckzugDialog::fuellePaare(const Turnier &t, const Runde &r)
{
    const std::vector<int> dq = disqualifizierteBis(t, t.ablauf.runde);
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        const int nr = r.startnummern[i];
        if (feldDurchAusfall(r, 0, static_cast<int>(i)))
            continue; // schon zurückgezogen
        if (std::binary_search(dq.begin(), dq.end(), nr))
            continue; // disqualifiziert bleibt disqualifiziert
        m_paar->addItem(nummerMitName(t, nr), nr);
    }
    m_paar->setPlaceholderText(tr("bitte wählen"));
    m_paar->setCurrentIndex(-1);
}

void RueckzugDialog::beschrifteNachruecker(const Turnier &t)
{
    const Starter *s = starterMitNummer(v(), t, m_kandidaten.front());
    m_nach->setText(tr("Nr. %1 %2 rückt nach und übernimmt den Platz in der Auslosung").arg(m_kandidaten.front()).arg(s ? paarName(*s) : QString()));
    // Wer in der Runde davor aufgab oder fehlte, rückt nicht ungefragt nach.
    bool da = true;
    if (const int davor = t.ablauf.runde - 1; davor >= 0)
        for (const Rundenausfall &x : t.runden[static_cast<std::size_t>(davor)].ausfaelle)
            if (x.startnummer == m_kandidaten.front()) {
                da = false;
                m_nach->setText(m_nach->text() + QLatin1Char('\n') + tr("Achtung: in der Runde davor vermerkt: %1. Vorher fragen, ob es antritt.").arg(kernText(ausfallName(x.art))));
            }
    m_nach->setChecked(da && verbandDesTurniers(t) != Verband::TAF); // das TAF-Reglement kennt Nachrücker nur bei der Qualifikation
}

int RueckzugDialog::startnummer() const { return m_paar->currentIndex() < 0 ? 0 : m_paar->currentData().toInt(); }
bool RueckzugDialog::entschuldigt() const { return m_entschuldigt->isChecked(); }
int RueckzugDialog::nachruecker() const { return m_ruecktNach && m_nach->isChecked() ? m_kandidaten.front() : 0; }

} // namespace tz
