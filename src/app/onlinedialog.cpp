#include "onlinedialog.h"
#include "anzeigenamen.h"

#include "systemfarben.h"
#include "upload/zugangsdaten.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace tz {

namespace {

QString praefix(const Veranstaltung &v)
{
    return QStringLiteral("onlineTool/veranstaltung/%1/").arg(QString::fromStdString(v.kennung));
}

// Leer, solange die Adresse unbrauchbar ist.
QString konto(const Veranstaltung &v, const QString &adresse)
{
    const QUrl u = onlineAdresse(adresse);
    return u.isValid() ? QStringLiteral("online-tool|%1|%2").arg(u.toString(), QString::fromStdString(v.kennung)) : QString();
}

} // namespace

OnlineZugang ladeOnlineZugang(const Veranstaltung &v)
{
    OnlineZugang z;
    if (v.kennung.empty())
        return z;
    const QSettings s;
    z.an = s.value(praefix(v) + QStringLiteral("an"), false).toBool();
    z.adresse = s.value(praefix(v) + QStringLiteral("adresse")).toString();
    if (const QString k = konto(v, z.adresse); z.an && !k.isEmpty())
        z.schluessel = geheimspeicher().lies(k, false).value_or(QString());
    return z;
}

OnlineDialog::OnlineDialog(const Veranstaltung &v, OnlineSender &sender, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_sender(sender)
{
    setWindowTitle(tr("Zeitplan im Internet"));
    auto *layout = new QVBoxLayout(this);
    const bool moeglich = !v.kennung.empty();
    auto *was = new QLabel(moeglich ? tr("Schickt den veröffentlichten Zeitplan und am Turniertag jeden Start und jedes Ende an "
                                         "das Online-Tool. Namen von Paaren und Ergebnisse sind nicht dabei.")
                                    : tr("Das geht, sobald die Veranstaltung einmal gespeichert ist."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);

    auto *kasten = new QGroupBox(tr("Online-Tool"), this);
    auto *f = new QFormLayout(kasten);
    m_an = new QCheckBox(tr("Zeitplan übertragen"), kasten);
    m_adresse = new QLineEdit(kasten);
    m_adresse->setPlaceholderText(QStringLiteral("https://plan.example.org"));
    m_adresse->setMinimumWidth(360);
    m_schluessel = new QLineEdit(kasten);
    m_schluessel->setEchoMode(QLineEdit::Password);
    m_schluessel->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
    m_merken = new QCheckBox(kasten);
    const Geheimspeicher &g = geheimspeicher();
    m_merken->setText(g.dauerhaftMoeglich() ? tr("Schlüssel im %1 speichern").arg(g.name())
                                            : tr("Schlüssel gilt nur, bis das Programm endet (kein Schlüsselspeicher vorhanden)"));
    m_merken->setChecked(g.dauerhaftMoeglich());
    m_merken->setEnabled(g.dauerhaftMoeglich());
    m_pruefen = new QPushButton(tr("Verbindung prüfen"), kasten);
    m_pruefen->setAutoDefault(false);
    f->addRow(m_an);
    f->addRow(tr("Adresse"), m_adresse);
    f->addRow(tr("Zugangsschlüssel"), m_schluessel);
    f->addRow(QString(), m_merken);
    f->addRow(QString(), m_pruefen);
    kasten->setEnabled(moeglich);
    layout->addWidget(kasten);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);
    m_stand = new QLabel(this);
    m_stand->setWordWrap(true);
    layout->addWidget(m_stand);
    layout->addStretch(1);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    knoepfe->button(QDialogButtonBox::Ok)->setEnabled(moeglich);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &OnlineDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(knoepfe);

    const QSettings s;
    m_an->setChecked(moeglich && s.value(praefix(v) + QStringLiteral("an"), false).toBool());
    m_adresse->setText(moeglich ? s.value(praefix(v) + QStringLiteral("adresse")).toString() : QString());
    connect(m_adresse, &QLineEdit::textChanged, this, &OnlineDialog::aktualisiere);
    connect(m_pruefen, &QPushButton::clicked, this, [this] {
        m_pruefen->setEnabled(false);
        m_sender.pruefeVerbindung(eingaben(true));
    });
    connect(&m_sender, &OnlineSender::geprueft, this, [this](bool ok, const QString &text) {
        m_pruefen->setEnabled(true);
        zeigeMeldung(ok, text);
    });
    connect(&m_sender, &OnlineSender::standGeaendert, this, &OnlineDialog::zeigeStand);
    aktualisiere();
    zeigeStand();
}

void OnlineDialog::setzeEingaben(bool an, const QString &adresse, const QString &schluessel)
{
    m_an->setChecked(an);
    m_adresse->setText(adresse);
    m_schluessel->setText(schluessel);
}

// Leeres Schlüsselfeld = der gespeicherte Schlüssel dieser Adresse.
OnlineZugang OnlineDialog::eingaben(bool rueckfrage) const
{
    OnlineZugang z{m_an->isChecked(), m_adresse->text().trimmed(), m_schluessel->text().trimmed()};
    if (const QString k = konto(m_v, z.adresse); z.schluessel.isEmpty() && !k.isEmpty())
        z.schluessel = geheimspeicher().lies(k, rueckfrage).value_or(QString());
    return z;
}

void OnlineDialog::aktualisiere()
{
    const QString k = konto(m_v, m_adresse->text());
    const bool da = !k.isEmpty() && geheimspeicher().lies(k, false).has_value();
    m_schluessel->setPlaceholderText(da ? tr("gespeichert, leer lassen, um ihn zu behalten") : QString());
}

void OnlineDialog::zeigeStand()
{
    const bool aus = m_sender.stand() == OnlineSender::Stand::Aus;
    QString t = aus ? tr("Zurzeit wird nichts übertragen.") : m_sender.text();
    if (m_sender.zuletzt().isValid())
        t += QLatin1Char(' ') + tr("Zuletzt übertragen um %1 Uhr.").arg(m_sender.zuletzt().toString(QStringLiteral("HH:mm")));
    m_stand->setText(t);
    setzeTextrolle(m_stand, m_sender.stand() == OnlineSender::Stand::Fehler ? Farbrolle::Fehler : Farbrolle::Gedaempft);
}

void OnlineDialog::zeigeMeldung(bool ok, const QString &text)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, ok ? Farbrolle::Erfolg : Farbrolle::Fehler);
    m_meldung->show();
}

void OnlineDialog::accept()
{
    const OnlineZugang z = eingaben(true);
    QString grund;
    const bool adresseOk = onlineAdresse(z.adresse, &grund).isValid();
    if (z.an && (!adresseOk || z.schluessel.isEmpty())) {
        zeigeMeldung(false, adresseOk ? tr("Der Zugangsschlüssel fehlt.") : grund);
        (adresseOk ? m_schluessel : m_adresse)->setFocus();
        return;
    }
    QSettings s;
    s.setValue(praefix(m_v) + QStringLiteral("an"), z.an);
    // Eine unbrauchbare Adresse nicht merken: Sie könnte Zugangsdaten enthalten.
    s.setValue(praefix(m_v) + QStringLiteral("adresse"), adresseOk ? z.adresse : QString());
    if (adresseOk && !m_schluessel->text().trimmed().isEmpty()) {
        QString fehler;
        if (!geheimspeicher().schreibe(konto(m_v, z.adresse), z.schluessel, m_merken->isChecked(), &fehler)) {
            // Er gilt trotzdem für diese Sitzung; ein zweites OK schließt.
            zeigeMeldung(false, tr("Der Schlüssel ließ sich nicht im %1 speichern (%2). Er gilt nur, bis das Programm endet.")
                                    .arg(kernText(geheimspeicher().name()), kernText(fehler)));
            m_merken->setChecked(false);
            return;
        }
    }
    m_sender.setzeZugang(z);
    QDialog::accept();
}

} // namespace tz
