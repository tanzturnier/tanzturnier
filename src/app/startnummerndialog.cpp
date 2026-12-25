#include "startnummerndialog.h"

#include "anzeigenamen.h"
#include "seiten.h"
#include "kern/stammdaten.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

StartnummernvergabeDialog::StartnummernvergabeDialog(const Veranstaltung &v, QWidget *eltern)
    : QDialog(eltern)
{
    // Ohne Layouts, Bilder und Videovorlagen: Die Vorschau rechnet bei jeder Eingabe neu.
    m_probe.datumVon = v.datumVon;
    m_probe.startnummernModus = v.startnummernModus;
    m_probe.starter = v.starter;
    m_probe.turniere = v.turniere;

    setWindowTitle(tr("Startnummern vergeben"));
    const bool jeTurnier = v.startnummernModus == StartnummernModus::JeTurnier;
    auto *l = new QVBoxLayout(this);
    auto *erklaerung = new QLabel(
        (v.startnummernModus == StartnummernModus::Einheitlich ? tr("Ein Starter bekommt in allen Turnieren dieselbe Nummer.")
         : jeTurnier                                           ? tr("Jedes Turnier wird für sich nummeriert.")
                                                               : tr("Ein Starter bekommt am selben Turniertag überall dieselbe Nummer."))
            + (jeTurnier ? QString()
                         : QLatin1Char(' ')
                               + tr("Paare, Einzelstarter und Teams werden getrennt gezählt; ein Paar und ein Solist können dieselbe "
                                    "Nummer tragen.")),
        this);
    erklaerung->setWordWrap(true);
    l->addWidget(erklaerung);

    // Wie viele tanzen wirklich ein WDSF-Turnier? Erst ab einem vierstelligen Kreis lohnt die Trennung.
    const Nummernvergabe probe = [&] {
        Veranstaltung p = m_probe;
        return vergebeStartnummern(p);
    }();
    const bool mitWdsf = !jeTurnier && std::any_of(probe.kreise.begin(), probe.kreise.end(), [](const auto &k) { return k.wdsf.anzahl > 0; });
    const bool gross = std::any_of(probe.kreise.begin(), probe.kreise.end(), [](const auto &k) {
        return k.wdsf.anzahl > 0 && std::max(k.wdsf.bis, k.uebrige.bis) > kWdsfStartnummerBis;
    });
    m_wdsf = new QCheckBox(tr("Nummern bis %1 zuerst an Starter, die ein WDSF-Turnier tanzen").arg(kWdsfStartnummerBis), this);
    m_wdsf->setEnabled(mitWdsf);
    m_wdsf->setChecked(mitWdsf && (v.startnummernWdsfZuerst || gross));
    l->addWidget(m_wdsf);
    auto *wdsfHinweis = new QLabel(
        jeTurnier  ? tr("Nummern je Turnier: WDSF-Turniere beginnen bei %1.").arg(kWdsfStartnummerVon)
        : !mitWdsf ? tr("Zu einem WDSF-Turnier ist niemand gemeldet.")
                   : tr("In WDSF-Turnieren sind nur Nummern von %1 bis %2 zulässig. Es zählt die Meldung zu einem WDSF-Turnier, "
                        "nicht die WDSF-Kennung.")
                         .arg(kWdsfStartnummerVon)
                         .arg(kWdsfStartnummerBis),
        this);
    wdsfHinweis->setObjectName(QStringLiteral("hinweis"));
    wdsfHinweis->setWordWrap(true);
    l->addWidget(wdsfHinweis);
    auto *form = new QFormLayout;
    m_ab = new QSpinBox(this);
    m_ab->setRange(kWdsfStartnummerVon, 9000);
    m_ab->setValue(v.startnummernUebrigeAb);
    m_ab->setToolTip(tr("Ab 1000 bleiben alle dreistelligen Nummern für Nachmeldungen zu WDSF-Turnieren frei."));
    form->addRow(tr("Alle übrigen Starter ab Nummer"), m_ab);
    l->addLayout(form);

    m_vorschau = new QLabel(this);
    m_vorschau->setWordWrap(true);
    m_vorschau->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_vorschau->setMargin(8);
    auto *rollen = new QScrollArea(this);
    rollen->setWidgetResizable(true);
    rollen->setWidget(m_vorschau);
    rollen->setMinimumHeight(130);
    l->addWidget(rollen, 1);

    auto *warnung = new QLabel(tr("Die bisherigen Nummern werden ersetzt, auch die aus der ESV oder von der WDSF übernommenen. "
                                  "Eingecheckte Starter und Starter begonnener Turniere behalten ihre Nummer."),
                               this);
    warnung->setObjectName(QStringLiteral("hinweis"));
    warnung->setWordWrap(true);
    l->addWidget(warnung);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_vergeben = knoepfe->button(QDialogButtonBox::Ok);
    m_vergeben->setText(tr("Vergeben"));
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(knoepfe);
    connect(m_wdsf, &QCheckBox::toggled, this, &StartnummernvergabeDialog::aktualisiere);
    connect(m_ab, &QSpinBox::valueChanged, this, &StartnummernvergabeDialog::aktualisiere);
    resize(560, 460);
    aktualisiere();
}

bool StartnummernvergabeDialog::wdsfZuerst() const { return m_wdsf->isChecked(); }
int StartnummernvergabeDialog::uebrigeAb() const { return m_ab->value(); }

void StartnummernvergabeDialog::aktualisiere()
{
    m_ab->setEnabled(wdsfZuerst());
    Veranstaltung p = m_probe;
    p.startnummernWdsfZuerst = wdsfZuerst();
    p.startnummernUebrigeAb = uebrigeAb();
    const Nummernvergabe e = vergebeStartnummern(p);
    m_vergeben->setEnabled(e.fehler.empty() && !e.kreise.empty());
    if (!e.fehler.empty()) {
        m_vorschau->setText(kernText(e.fehler));
        return;
    }
    if (e.kreise.empty()) {
        m_vorschau->setText(tr("Noch ist niemand gemeldet."));
        return;
    }
    const auto bereich = [](const Nummernbereich &b) {
        return b.von == b.bis ? QString::number(b.von) : QStringLiteral("%1–%2").arg(b.von).arg(b.bis);
    };
    QStringList zeilen;
    for (const Nummernkreisergebnis &k : e.kreise) {
        QString kopf = k.turnier >= 0 ? anzeigeTitel(p.turniere[static_cast<size_t>(k.turnier)], k.turnier)
                       : k.art == StarterArt::Paar   ? tr("Paare")
                       : k.art == StarterArt::Einzel ? tr("Einzelstarter")
                                                     : tr("Teams");
        if (!k.tag.empty())
            kopf = tagFilterText(k.tag) + QStringLiteral(", ") + kopf;
        QStringList teile;
        if (k.wdsf.anzahl > 0)
            teile << tr("%1 mit WDSF-Turnier (Nr. %2)").arg(k.wdsf.anzahl).arg(bereich(k.wdsf));
        if (k.uebrige.anzahl > 0)
            teile << (k.wdsf.anzahl > 0 ? tr("%1 übrige (Nr. %2)") : tr("%1 Starter (Nr. %2)")).arg(k.uebrige.anzahl).arg(bereich(k.uebrige));
        if (k.behalten > 0)
            teile << tr("%1 behalten ihre Nummer").arg(k.behalten);
        zeilen << kopf + QStringLiteral(": ") + teile.join(QStringLiteral(", "));
    }
    int verstoesse = 0;
    for (const Turnier &t : p.turniere)
        verstoesse += wdsfNummernHinweis(p, t).empty() ? 0 : 1;
    if (verstoesse > 0)
        zeilen << QString() << tr("Achtung: In %1 WDSF-Turnier(en) lägen Nummern außerhalb %2 bis %3.")
                                   .arg(verstoesse)
                                   .arg(kWdsfStartnummerVon)
                                   .arg(kWdsfStartnummerBis);
    m_vorschau->setText(zeilen.join(QLatin1Char('\n')));
}

} // namespace tz
