#include "wdsfdialog.h"
#include "anzeigenamen.h"

#include "systemfarben.h"
#include "upload/zugangsdaten.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

namespace {
const QString kKonto = QStringLiteral("wdsf-api|token");
}

QString ladeWdsfToken(bool rueckfrage)
{
    return geheimspeicher().lies(kKonto, rueckfrage).value_or(QString());
}

WdsfDialog::WdsfDialog(QWidget *eltern) : QDialog(eltern)
{
    setWindowTitle(tr("WDSF-Zugang"));
    auto *layout = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Mit dem API-Token liest das Programm bei der WDSF Wettbewerbe, Startlisten, Offizielle, Personen, "
                              "Paare und Weltranglisten. Ergebnisse überträgt es damit nur, wenn man sie im Menü "
                              "„Turnier“ ausdrücklich hochlädt."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);

    auto *kasten = new QGroupBox(tr("Zugangsdaten WDSF-API"), this);
    auto *f = new QFormLayout(kasten);
    m_token = new QLineEdit(kasten);
    m_token->setEchoMode(QLineEdit::Password);
    m_token->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
    m_token->setMinimumWidth(360);
    m_merken = new QCheckBox(kasten);
    const Geheimspeicher &g = geheimspeicher();
    m_merken->setText(g.dauerhaftMoeglich() ? tr("Token im %1 speichern").arg(g.name())
                                            : tr("Token gilt nur, bis das Programm endet (kein Schlüsselspeicher vorhanden)"));
    m_merken->setChecked(g.dauerhaftMoeglich());
    m_merken->setEnabled(g.dauerhaftMoeglich());
    m_pruefen = new QPushButton(tr("Verbindung prüfen"), kasten);
    m_pruefen->setAutoDefault(false);
    m_entfernen = new QPushButton(tr("Gespeichertes Token entfernen"), kasten);
    m_entfernen->setAutoDefault(false);
    auto *woher = new QLabel(tr("Das Token erzeugt man im eigenen WDSF-Profil (my.wdsf.org, „Tokens“)."), kasten);
    woher->setWordWrap(true);
    setzeTextrolle(woher, Farbrolle::Gedaempft);
    f->addRow(tr("API-Token"), m_token);
    f->addRow(QString(), woher);
    f->addRow(QString(), m_merken);
    f->addRow(QString(), m_pruefen);
    f->addRow(QString(), m_entfernen);
    layout->addWidget(kasten);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);
    layout->addStretch(1);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &WdsfDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(knoepfe);

    connect(m_pruefen, &QPushButton::clicked, this, [this] {
        const QString token = eingabe(true);
        if (token.isEmpty()) {
            zeigeMeldung(false, tr("Bitte zuerst das Token eintragen."));
            m_token->setFocus();
            return;
        }
        m_pruefen->setEnabled(false);
        m_client.setzeToken(token);
        m_client.pruefeVerbindung([this](bool ok, const QString &text) {
            m_pruefen->setEnabled(true);
            zeigeMeldung(ok, text);
        });
    });
    connect(m_entfernen, &QPushButton::clicked, this, [this] {
        m_entfernt = true; // wirksam erst mit OK
        m_token->clear();
        aktualisiere();
        zeigeMeldung(true, tr("Das Token wird mit OK entfernt."));
    });
    connect(m_token, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (!t.trimmed().isEmpty())
            m_entfernt = false;
        aktualisiere();
    });
    aktualisiere();
}

void WdsfDialog::setzeEingabe(const QString &token) const
{
    m_token->setText(token);
}

// Leeres Feld = das gespeicherte Token.
QString WdsfDialog::eingabe(bool rueckfrage) const
{
    const QString t = m_token->text().trimmed();
    return !t.isEmpty() || m_entfernt ? t : ladeWdsfToken(rueckfrage);
}

void WdsfDialog::aktualisiere()
{
    const bool da = !m_entfernt && geheimspeicher().lies(kKonto, false).has_value();
    m_token->setPlaceholderText(da ? tr("gespeichert, leer lassen, um es zu behalten") : QString());
    m_entfernen->setEnabled(da);
}

void WdsfDialog::zeigeMeldung(bool ok, const QString &text)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, ok ? Farbrolle::Erfolg : Farbrolle::Fehler);
    m_meldung->show();
}

void WdsfDialog::accept()
{
    const QString neu = m_token->text().trimmed();
    if (m_entfernt && neu.isEmpty()) {
        geheimspeicher().entferne(kKonto);
    } else if (!neu.isEmpty()) {
        QString fehler;
        if (!geheimspeicher().schreibe(kKonto, neu, m_merken->isChecked(), &fehler)) {
            // Es gilt trotzdem für diese Sitzung; ein zweites OK schließt.
            zeigeMeldung(false, tr("Das Token ließ sich nicht im %1 speichern (%2). Es gilt nur, bis das Programm endet.")
                                    .arg(kernText(geheimspeicher().name()), kernText(fehler)));
            m_merken->setChecked(false);
            return;
        }
    }
    QDialog::accept();
}

} // namespace tz
