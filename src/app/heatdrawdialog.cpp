#include "heatdrawdialog.h"

#include "heatdrawausgabe.h"
#include "systemfarben.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

namespace {

QString zeitpunkt(const QDateTime &t) { return QLocale().toString(t, QLocale::ShortFormat); }

} // namespace

HeatdrawDialog::HeatdrawDialog(HeatdrawAusgabe &ausgabe, QWidget *eltern) : QDialog(eltern), m_ausgabe(ausgabe)
{
    setWindowTitle(tr("HeatDraw"));
    auto *layout = new QVBoxLayout(this);
    const auto text = [&](const QString &t) {
        auto *l = new QLabel(t, this);
        l->setWordWrap(true);
        l->setMinimumWidth(460);
        layout->addWidget(l);
        return l;
    };
    text(tr("HeatDraw zeigt Tänzern auf dem Telefon, wann und in welcher Gruppe sie tanzen und wie es ausging."));
    text(tr("Gesendet werden: Name, Ort und Flächen der Veranstaltung, der veröffentlichte Zeitplan, die Turniere mit Startnummern, "
            "Namen, Vereinen, Anwesenheit und den Ausweisnummern von DTV und WDSF, die Gruppen sowie freigegebene Ergebnisse. "
            "Nicht gesendet werden Geburtsdaten, einzelne Wertungen, Gründe für Ausfälle und die Namen von Teammitgliedern."));
    m_an = new QCheckBox(tr("Diese Veranstaltung an HeatDraw senden"), this);
    layout->addWidget(m_an);
    auto *hinweis = text(tr("Ausschalten beendet das Senden. Was schon bei HeatDraw steht, bleibt dort bis zum Ablauf der Aufbewahrungsfrist."));
    setzeTextrolle(hinweis, Farbrolle::Gedaempft);
    m_pruefen = new QPushButton(tr("Verbindung prüfen"), this);
    m_pruefen->setAutoDefault(false);
    layout->addWidget(m_pruefen, 0, Qt::AlignLeft);
    m_meldung = text({});
    m_meldung->hide();
    m_stand = text({});
    layout->addStretch(1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &HeatdrawDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(knoepfe);

    HeatdrawSender &sender = m_ausgabe.sender();
    m_an->setChecked(m_ausgabe.schalter() == HeatdrawAusgabe::Schalter::An);
    m_an->setEnabled(m_ausgabe.erlaubt() && (sender.moeglich() || m_an->isChecked())); // ausschalten geht immer
    m_pruefen->setEnabled(sender.moeglich());
    connect(m_pruefen, &QPushButton::clicked, this, [this] {
        m_pruefen->setEnabled(false);
        m_ausgabe.sender().pruefeVerbindung();
    });
    connect(&sender, &HeatdrawSender::geprueft, this, [this](bool ok, const QString &t) {
        m_pruefen->setEnabled(true);
        m_meldung->setText(t);
        setzeTextrolle(m_meldung, ok ? Farbrolle::Erfolg : Farbrolle::Fehler);
        m_meldung->show();
    });
    connect(&m_ausgabe, &HeatdrawAusgabe::standGeaendert, this, &HeatdrawDialog::zeigeStand);
    zeigeStand();
}

void HeatdrawDialog::zeigeStand()
{
    const HeatdrawSender &s = m_ausgabe.sender();
    QStringList l;
    if (!s.moeglich())
        l << tr("Diese Programmversion hat keinen Zugang zu HeatDraw. Senden ist damit nicht möglich.");
    else if (!m_ausgabe.erlaubt())
        l << tr("Gesendet wird vom Hauptrechner. Bitte dort einschalten.");
    else if (m_ausgabe.schalter() == HeatdrawAusgabe::Schalter::AndereStelle)
        l << tr("Das Senden wurde an einem anderen Rechner oder in einer anderen Datei dieser Veranstaltung eingeschaltet. Nur "
                "einschalten, wenn ab jetzt von hier gesendet werden soll.");
    else
        l << (s.stand() == HeatdrawSender::Stand::Aus ? tr("Zurzeit wird nichts gesendet.") : s.text());
    if (s.zuletzt().isValid())
        l << tr("Zuletzt erfolgreich gesendet: %1").arg(zeitpunkt(s.zuletzt()));
    if (!s.letzterFehler().isEmpty() && s.fehlerUm().isValid())
        l << tr("Letzter Fehler, %1: %2").arg(zeitpunkt(s.fehlerUm()), s.letzterFehler());
    m_stand->setText(l.join(u'\n'));
    setzeTextrolle(m_stand, !s.moeglich() || s.stand() == HeatdrawSender::Stand::Fehler ? Farbrolle::Fehler : Farbrolle::Gedaempft);
}

void HeatdrawDialog::accept()
{
    const bool war = m_ausgabe.schalter() == HeatdrawAusgabe::Schalter::An;
    if (m_an->isEnabled() && m_an->isChecked() != war)
        m_ausgabe.schalte(m_an->isChecked());
    QDialog::accept();
}

} // namespace tz
