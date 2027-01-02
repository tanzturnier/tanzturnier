#include "wdsfhochladen.h"
#include "wdsfdialog.h" // richteWdsfEin()

#include "exportdialoge.h" // Programmlizenz
#include "systemfarben.h"
#include "seiten.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

WdsfHochladenDialog::WdsfHochladenDialog(const QString &token, const Veranstaltung &v, int index, QWidget *eltern)
    : QDialog(eltern), m_hochlader(m_client)
{
    setWindowTitle(tr("Ergebnisse zur WDSF hochladen"));
    richteWdsfEin(m_client, token);
    const Turnier &t = v.turniere.at(static_cast<std::size_t>(index));
    m_plan = planeWdsfUpload(v, t);
    m_lizenztag = lizenztag(v, t);

    auto *layout = new QVBoxLayout(this);
    auto *kopf = new QLabel(tr("%1: Das Programm sendet je Paar Startnummer, Status, Platz und Wertungen und ersetzt damit, was bei der WDSF "
                               "zu diesen Paaren steht. Der Wettbewerb wird nicht abgeschlossen.")
                                .arg(anzeigeTitel(t, index)),
                            this);
    kopf->setWordWrap(true);
    layout->addWidget(kopf);
    m_ziel = new QLabel(this);
    m_ziel->setWordWrap(true);
    m_ziel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont fett = m_ziel->font();
    fett.setBold(true);
    m_ziel->setFont(fett);
    layout->addWidget(m_ziel);
    zeigeZiel();

    m_vorschau = new QPlainTextEdit(this);
    m_vorschau->setReadOnly(true);
    m_vorschau->setMinimumSize(680, 340);
    m_vorschau->setAccessibleName(tr("Vorschau"));
    zeigeVorschau();
    layout->addWidget(m_vorschau, 1);

    m_bestaetigung = new QCheckBox(tr("Ich habe die Vorschau geprüft; diese Angaben sollen zur WDSF."), this);
    m_bestaetigung->setEnabled(m_plan.moeglich());
    layout->addWidget(m_bestaetigung);
    m_balken = new QProgressBar(this);
    m_balken->hide();
    layout->addWidget(m_balken);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(this);
    m_schliessen = knoepfe->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    m_senden = knoepfe->addButton(tr("Zur WDSF senden"), QDialogButtonBox::ActionRole);
    m_senden->setAutoDefault(false); // die Eingabetaste sendet nichts
    m_senden->setEnabled(false);
    m_schliessen->setDefault(true);
    layout->addWidget(knoepfe);

    connect(m_bestaetigung, &QCheckBox::toggled, this, [this](bool an) { m_senden->setEnabled(an && m_plan.moeglich() && !laeuft()); });
    connect(m_senden, &QPushButton::clicked, this, &WdsfHochladenDialog::sende);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &WdsfHochladenDialog::reject);
    connect(&m_hochlader, &WdsfHochlader::fortschritt, this, [this](int erledigt, int gesamt) {
        m_balken->setRange(0, gesamt);
        m_balken->setValue(erledigt);
    });
    connect(&m_hochlader, &WdsfHochlader::fertig, this, &WdsfHochladenDialog::fertig);
}

void WdsfHochladenDialog::setzeBasis(const QUrl &basis)
{
    m_client.setzeBasis(basis);
    zeigeZiel();
}

void WdsfHochladenDialog::zeigeVorschau()
{
    QStringList text;
    const auto abschnitt = [&](const QString &titel, const QStringList &zeilen) {
        if (zeilen.isEmpty())
            return;
        if (!text.isEmpty())
            text << QString();
        text << titel;
        for (const QString &z : zeilen)
            text << QStringLiteral("  ") + z;
    };
    abschnitt(tr("Das Hochladen ist noch nicht möglich:"), m_plan.hindernisse);
    QStringList vergeben;
    for (const WdsfNummernkonflikt &k : m_konflikte)
        vergeben << k.text;
    abschnitt(tr("Wird nicht gesendet, die Startnummer ist bei der WDSF vergeben:"), vergeben);
    abschnitt(tr("Bitte beachten:"), m_plan.hinweise);
    abschnitt(tr("Das wird gesendet (Runden %1):").arg(m_plan.runden.join(QStringLiteral(", "))), m_plan.schritte);
    if (text.isEmpty())
        text << tr("Es gibt nichts zu senden.");
    m_vorschau->setPlainText(text.join(QLatin1Char('\n')));
}

void WdsfHochladenDialog::zeigeZiel()
{
    m_ziel->setText(tr("Ziel: %1, Wettbewerb %2").arg(m_client.basis().toString()).arg(m_plan.wettbewerb));
}

void WdsfHochladenDialog::sende()
{
    if (laeuft() || !m_plan.moeglich() || !m_bestaetigung->isChecked())
        return;
    if (!lizenzZumSenden(this, m_lizenztag, Lizenzmodul::Wdsf)) {
        m_meldung->setText(tr("Nicht gesendet: Es fehlt eine Programmlizenz mit dem Modul WDSF für den Turniertag."));
        setzeTextrolle(m_meldung, Farbrolle::Fehler);
        return;
    }
    m_bestaetigung->setEnabled(false);
    m_senden->setEnabled(false);
    m_schliessen->setText(tr("Anhalten"));
    m_balken->show();
    m_meldung->setText(tr("Sende …"));
    setzeTextrolle(m_meldung, Farbrolle::Keine);
    m_client.setzeSchreibenErlaubt(true);
    m_versucht = true;
    m_hochlader.starte(m_plan);
}

void WdsfHochladenDialog::fertig(const WdsfUploadergebnis &e)
{
    m_client.setzeSchreibenErlaubt(false);
    m_ergebnis = e;
    m_balken->hide();
    m_schliessen->setText(tr("Schließen"));
    m_schliessen->setEnabled(true);
    // Ein zweiter Lauf braucht eine neue Bestätigung.
    m_bestaetigung->setChecked(false);
    if (!e.nummernkonflikte.isEmpty()) {
        m_konflikte = e.nummernkonflikte;
        m_plan = ohneKonflikte(m_plan, m_konflikte);
        zeigeVorschau();
    }
    m_bestaetigung->setEnabled(m_plan.moeglich());
    QStringList nummern;
    for (const WdsfNummernkonflikt &k : std::as_const(m_konflikte))
        nummern << QString::number(k.startnummer);
    const QString weg = tr("Bitte die Startnummern hier und bei der WDSF in Übereinstimmung bringen und danach diesen Dialog neu öffnen.");
    QStringList text;
    if (!e.nummernkonflikte.isEmpty()) {
        text << tr("Nichts gesendet: Bei der WDSF tragen andere Teilnehmer die Startnummern %1.").arg(nummern.join(QStringLiteral(", "))) << weg;
        if (m_plan.moeglich())
            text << tr("Die übrigen %1 Einträge gehen nach neuer Bestätigung hinaus.").arg(m_plan.teilnehmer.size());
    } else {
        const int gesamt = static_cast<int>(m_plan.teilnehmer.size());
        if (e.ganz())
            text << tr("Fertig: Die WDSF hat alle %1 Einträge angenommen.").arg(gesamt);
        else if (e.nummerVergeben)
            text << tr("Nicht vollständig: Die WDSF hat %1 von %2 Einträgen angenommen. Startnummern sind dort schon vergeben, erneutes Senden hilft nicht.")
                        .arg(e.gesendet).arg(gesamt)
                 << weg;
        else
            text << tr("Nicht vollständig: Die WDSF hat %1 von %2 Einträgen angenommen. Erneutes Senden ist gefahrlos möglich.")
                        .arg(e.gesendet).arg(gesamt);
        if (!nummern.isEmpty())
            text << tr("Nicht gesendet wegen der Startnummer: %1.").arg(nummern.join(QStringLiteral(", "))) << weg;
        QStringList nurDort; // die strittigen stehen schon oben
        for (const WdsfTeilnehmer &p : e.nurBeiDerWdsf)
            if (std::ranges::none_of(m_konflikte, [&](const WdsfNummernkonflikt &k) { return k.teilnehmer == p.id; }))
                nurDort << QStringLiteral("%1 %2").arg(p.startnummer).arg(p.name).trimmed();
        if (!nurDort.isEmpty())
            text << tr("Bei der WDSF noch offen, in dieser Meldung nicht enthalten: %1. Bitte hier aufnehmen oder bei der WDSF austragen; vorher "
                       "lässt sich der Wettbewerb dort nicht abschließen.").arg(nurDort.join(QStringLiteral(", ")));
        if (!e.abbruch.isEmpty())
            text << e.abbruch;
        text += e.fehler.mid(0, 8);
        if (e.fehler.size() > 8)
            text << tr("… und %1 weitere").arg(e.fehler.size() - 8);
    }
    m_meldung->setText(text.join(QLatin1Char('\n')));
    setzeTextrolle(m_meldung, vollstaendig() ? Farbrolle::Keine : Farbrolle::Fehler);
}

void WdsfHochladenDialog::reject()
{
    if (!laeuft())
        return QDialog::reject();
    m_hochlader.abbrechen();
    m_schliessen->setEnabled(false);
    m_meldung->setText(tr("Hält nach der laufenden Anfrage an …"));
}

} // namespace tz
