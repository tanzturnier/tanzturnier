#include "wdsfdialog.h"
#include "anzeigenamen.h"
#include "aufzeichnungskasten.h"

#include "systemfarben.h"
#include "wdsflizenzen.h" // wdsfPrueferErsatz()
#include "upload/zugangsdaten.h"
#include "wdsf/wdsfaufzeichnung.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace tz {

namespace {
const QString kKonto = QStringLiteral("wdsf-api|token");
const QString kAufzeichnen = QStringLiteral("wdsfNetz/aufzeichnen");
}

QString ladeWdsfToken(bool rueckfrage)
{
    return geheimspeicher().lies(kKonto, rueckfrage).value_or(QString());
}

bool wdsfAufzeichnen() { return QSettings().value(kAufzeichnen, false).toBool(); }

void richteWdsfEin(WdsfClient &client, const QString &token)
{
    client.setzeAufzeichnung(wdsfAufzeichnen() ? wdsfAntwortOrdner() : QString());
    client.setzeToken(token);
    if (const QUrl basis = wdsfPrueferErsatz().basis; !basis.isEmpty()) { // Selbsttest: nie die echte WDSF
        client.setzeBasis(basis);
        client.setzeAbstaende(0, 0, 0, 0, 5000);
    }
}

WdsfZugangSeite::WdsfZugangSeite(QWidget *eltern) : QWidget(eltern)
{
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

    auto *suche = new AufzeichnungsKasten(
        tr("Antworten der WDSF aufzeichnen"),
        tr("Legt jede Antwort als Datei auf diesem Rechner ab, mit Namen, MIN und Geburtsjahren, je nach Token auch E-Mail-Adressen. "
           "Nach sieben Tagen werden die Dateien gelöscht. Nicht abgelegt werden das Token und die Gesamtlisten der Personen und Paare."),
        wdsfAntwortOrdner(), wdsfAufzeichnen(), this);
    m_aufzeichnen = suche->schalter();
    layout->addWidget(suche);
    connect(suche, &AufzeichnungsKasten::fehler, this, [this](const QString &text) { zeigeMeldung(false, text); });
    setFocusProxy(m_token);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);
    layout->addStretch(1);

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

void WdsfZugangSeite::setzeEingabe(const QString &token) const
{
    m_token->setText(token);
}

// Leeres Feld = das gespeicherte Token.
QString WdsfZugangSeite::eingabe(bool rueckfrage) const
{
    const QString t = m_token->text().trimmed();
    return !t.isEmpty() || m_entfernt ? t : ladeWdsfToken(rueckfrage);
}

void WdsfZugangSeite::aktualisiere()
{
    const bool da = !m_entfernt && geheimspeicher().lies(kKonto, false).has_value();
    m_token->setPlaceholderText(da ? tr("gespeichert, leer lassen, um es zu behalten") : QString());
    m_entfernen->setEnabled(da);
}

void WdsfZugangSeite::zeigeMeldung(bool ok, const QString &text)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, ok ? Farbrolle::Erfolg : Farbrolle::Fehler);
    m_meldung->show();
}

bool WdsfZugangSeite::speichere()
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
            return false;
        }
    }
    QSettings().setValue(kAufzeichnen, m_aufzeichnen->isChecked());
    return true;
}

} // namespace tz
