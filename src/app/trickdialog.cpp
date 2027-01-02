#include "trickdialog.h"

#include "anzeigenamen.h"

#include "kern/trickbegrenzung.h"
#include "kern/verfahren.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>

#include <algorithm>

namespace tz {

TrickDialog::TrickDialog(Ablaufzugriff zugriff, const Turnier &t, int rundeIndex, const std::string &fundstelle, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_t(t), m_fundstelle(QString::fromStdString(fundstelle))
{
    setWindowTitle(tr("Trickbegrenzung"));
    auto *form = new QFormLayout(this);
    m_wo = new QComboBox(this);
    if (rundeIndex != kTrickProbe)
        m_wo->addItem(kernText(trickOrt(t, rundeIndex)), rundeIndex);
    m_wo->addItem(tr("Probe"), kTrickProbe);
    m_formation = new QComboBox(this);
    m_formation->setPlaceholderText(tr("bitte wählen"));
    m_art = new QComboBox(this);
    m_art->addItems({tr("Verwarnung durch die Turnierleitung"), tr("Disqualifikation")});
    form->addRow(tr("Festgestellt in"), m_wo);
    form->addRow(tr("Formation"), m_formation);
    form->addRow(tr("Vermerk"), m_art);
    m_vorschlag = new QLabel(this);
    m_vorschlag->setWordWrap(true);
    m_vorschlag->setMinimumWidth(380);
    form->addRow(m_vorschlag);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = k->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Vermerken"));
    m_zurueck = k->addButton(tr("Vermerk zurücknehmen"), QDialogButtonBox::ActionRole);
    form->addRow(k);
    connect(m_wo, &QComboBox::currentIndexChanged, this, [this] { fuelleFormationen(); });
    connect(m_formation, &QComboBox::currentIndexChanged, this, [this] { waehleVorschlag(); });
    connect(m_art, &QComboBox::currentIndexChanged, this, [this] { zeige(); });
    connect(m_zurueck, &QPushButton::clicked, this, [this] { m_zurueckgenommen = true; accept(); });
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    fuelleFormationen();
}

int TrickDialog::ort() const { return m_wo->currentData().toInt(); }
int TrickDialog::startnummer() const { return m_formation->currentIndex() < 0 ? -1 : m_formation->currentData().toInt(); }
bool TrickDialog::disqualifikation() const { return m_art->currentIndex() == 1; }

std::optional<bool> TrickDialog::vorhanden(int startnummer) const
{
    for (const Trickverstoss &x : trickverstoesse(m_t, startnummer))
        if (x.runde == ort())
            return x.disqualifikation;
    return std::nullopt;
}

QString TrickDialog::vorschlagstext(int startnummer) const
{
    if (!trickDisqualifikationVorgesehen(m_t, ort(), startnummer))
        return tr("Erster Verstoß in diesem Turnier: Verwarnung (%1).").arg(m_fundstelle);
    if (istPlatzierungsrunde(m_t.runden[static_cast<std::size_t>(ort())]))
        return tr("Verstoß in einer Platzierungsrunde: Disqualifikation (%1).").arg(m_fundstelle);
    return tr("Schon verwarnt (%1). Zweiter Verstoß im selben Turnier: Disqualifikation (%2).")
        .arg(kernText(trickOrt(m_t, trickverstoesse(m_t, startnummer).front().runde)), m_fundstelle);
}

void TrickDialog::zeige()
{
    const bool gewaehlt = m_formation->currentIndex() >= 0;
    const int nr = m_formation->currentData().toInt();
    const auto da = gewaehlt ? vorhanden(nr) : std::nullopt;
    QString text = gewaehlt ? vorschlagstext(nr) : QString();
    if (da)
        text += QLatin1Char('\n') + (*da ? tr("Hier ist schon eine Disqualifikation vermerkt.") : tr("Hier ist schon eine Verwarnung vermerkt."));
    m_vorschlag->setText(text);
    m_art->setEnabled(ort() != kTrickProbe);
    m_ok->setEnabled(gewaehlt && (!da || *da != disqualifikation()));
    m_zurueck->setVisible(da.has_value());
}

void TrickDialog::waehleVorschlag()
{
    m_art->setCurrentIndex(m_formation->currentIndex() >= 0 && trickDisqualifikationVorgesehen(m_t, ort(), m_formation->currentData().toInt()) ? 1 : 0);
    zeige();
}

void TrickDialog::fuelleFormationen()
{
    const QSignalBlocker still(m_formation);
    m_formation->clear();
    std::vector<int> nummern;
    if (ort() == kTrickProbe) {
        for (const Meldung &m : m_t.meldungen)
            if (m.status != Meldestatus::Abgemeldet)
                nummern.push_back(m.startnummer);
        std::sort(nummern.begin(), nummern.end());
    } else {
        nummern = m_t.runden[static_cast<std::size_t>(ort())].startnummern;
    }
    for (int nr : nummern) {
        QString text = nummerMitName(m_t, nr);
        const auto bisher = trickverstoesse(m_t, nr);
        if (std::any_of(bisher.begin(), bisher.end(), [](const Trickverstoss &x) { return !x.disqualifikation; }))
            text += QStringLiteral(" – ") + tr("schon verwarnt");
        m_formation->addItem(text, nr);
    }
    m_formation->setCurrentIndex(-1);
    waehleVorschlag();
}

} // namespace tz
