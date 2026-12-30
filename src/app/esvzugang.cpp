#include "esvzugang.h"
#include "anzeigenamen.h"
#include "esv/esvaufzeichnung.h"
#include "esv/esvtoken.h"

#include "systemfarben.h"
#include "upload/zugangsdaten.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace tz {

namespace {
// Ein Eintrag für alle drei Angaben: eine Rückfrage des Systems statt dreier.
const QString kKonto = QStringLiteral("esv-api|zugang");
const QString kAdresse = QStringLiteral("esvNetz/adresse");
const QString kKennung = QStringLiteral("esvNetz/userAgent");
const QString kAufzeichnen = QStringLiteral("esvNetz/aufzeichnen");

std::optional<QString> tokenErsatz;
QString eingebaut() { return tokenErsatz ? *tokenErsatz : eingebauterEsvToken(); }

EsvZugang ausText(const QString &text)
{
    const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
    return {o[QLatin1String("benutzer")].toString(), o[QLatin1String("kennwort")].toString(), o[QLatin1String("token")].toString()};
}
QString alsText(const EsvZugang &z)
{
    return QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("benutzer"), z.benutzer},
                                                       {QStringLiteral("kennwort"), z.kennwort},
                                                       {QStringLiteral("token"), z.token}})
                                 .toJson(QJsonDocument::Compact));
}
} // namespace

void ersetzeEingebautenEsvToken(const std::optional<QString> &token) { tokenErsatz = token; }

EsvZugang ladeEsvZugang(bool rueckfrage)
{
    const auto text = geheimspeicher().lies(kKonto, rueckfrage);
    EsvZugang z = text ? ausText(*text) : EsvZugang();
    if (const QString t = eingebaut(); text && !t.isEmpty())
        z.token = t; // geht einem früher eingetragenen vor
    return z;
}

QString esvAdresse()
{
    const QString a = QSettings().value(kAdresse).toString().trimmed();
    // Gespeicherte alte Adresse des Testsystems: die neue benutzen.
    return a.startsWith(kEsvTestsystemAlt, Qt::CaseInsensitive) ? kEsvTestsystem : a;
}

bool esvAufzeichnen() { return QSettings().value(kAufzeichnen, false).toBool(); }

QString esvKennungVorgabe()
{
    const QString v = QCoreApplication::applicationVersion();
    return QStringLiteral("Tanzturnier/%1").arg(v.isEmpty() ? QStringLiteral("0") : v);
}

QString esvKennung()
{
    const QString k = QSettings().value(kKennung).toString().trimmed();
    return k.isEmpty() || !eingebaut().isEmpty() ? esvKennungVorgabe() : k;
}

bool richteEsvEin(EsvClient &client, bool rueckfrage, QString *grund)
{
    const auto nein = [&](const QString &text) {
        if (grund)
            *grund = text;
        return false;
    };
    const QString adresse = esvAdresse();
    if (adresse.isEmpty())
        return nein(EsvZugangSeite::tr("Die Adresse der ESV ist noch nicht eingetragen (Turnier → Zugangsdaten DTV/WDSF …)."));
    QString warum;
    const QUrl basis = esvBasis(adresse, &warum);
    if (!basis.isValid() || !client.setzeBasis(basis))
        return nein(warum);
    const EsvZugang zugang = ladeEsvZugang(rueckfrage);
    if (!zugang.vollstaendig())
        return nein(EsvZugangSeite::tr("Die Zugangsdaten der ESV sind noch nicht vollständig eingetragen (Turnier → Zugangsdaten DTV/WDSF …)."));
    client.setzeKennung(esvKennung());
    client.setzeAufzeichnung(esvAufzeichnen() ? esvAntwortOrdner() : QString());
    client.setzeZugang(zugang);
    return true;
}

EsvZugangSeite::EsvZugangSeite(QWidget *eltern) : QWidget(eltern)
{
    auto *layout = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Mit diesem Zugang liest das Programm bei der ESV des DTV Veranstaltungen, Startlisten und "
                              "Lizenzträger und sendet auf Knopfdruck Ergebnisse und Ausfallmeldungen. Von selbst wird nichts gesendet."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);

    auto *kasten = new QGroupBox(tr("Zugangsdaten ESV"), this);
    auto *f = new QFormLayout(kasten);
    // Noch nichts eingetragen: das Arbeitssystem als Vorschlag; gespeichert wird es erst mit OK.
    m_adresse = new QLineEdit(esvAdresse().isEmpty() ? kEsvArbeitssystem : esvAdresse(), kasten);
    m_adresse->setMinimumWidth(380);
    m_adresse->setPlaceholderText(kEsvArbeitssystem);
    m_adresse->setToolTip(tr("Adresse der ESV ohne „/api/v1“. Zum Erproben das Testsystem wählen."));
    m_system = new QComboBox(kasten);
    m_system->addItem(tr("Arbeitssystem"), kEsvArbeitssystem);
    m_system->addItem(tr("Testsystem (QA)"), kEsvTestsystem);
    m_system->addItem(tr("Andere Adresse"), QString());
    m_system->setToolTip(tr("Im Testsystem bleiben Ergebnisse ohne Folgen. Das Arbeitssystem ist der echte Bestand des DTV."));
    const auto systemAusAdresse = [this] {
        const QString basis = esvBasis(m_adresse->text()).toString();
        const int i = m_system->findData(basis);
        const QSignalBlocker ruhe(m_system);
        m_system->setCurrentIndex(i >= 0 && !basis.isEmpty() ? i : m_system->count() - 1);
    };
    systemAusAdresse();
    connect(m_adresse, &QLineEdit::textChanged, this, systemAusAdresse);
    connect(m_system, &QComboBox::currentIndexChanged, this, [this] {
        const QString adresse = m_system->currentData().toString();
        if (adresse.isEmpty()) {
            m_adresse->setFocus();
            m_adresse->selectAll();
        } else {
            m_adresse->setText(adresse);
        }
    });
    const bool fest = !eingebaut().isEmpty(); // Kennschlüssel beim Bau eingebaut: nichts einzutragen
    m_benutzer = new QLineEdit(kasten);
    m_kennwort = new QLineEdit(kasten);
    m_token = new QLineEdit(kasten);
    m_kennung = new QLineEdit(esvKennung(), kasten);
    m_kennung->setPlaceholderText(esvKennungVorgabe());
    m_kennung->setToolTip(tr("Name und Version des Programms, wie sie der DTV zum Kennschlüssel erwartet, z. B. „Tanzturnier/1.0“. "
                             "Der Kennschlüssel wird als „; Token=…“ angehängt."));
    m_vorschau = new QLabel(kasten);
    m_vorschau->setWordWrap(true);
    m_vorschau->setTextInteractionFlags(Qt::TextSelectableByMouse);
    setzeTextrolle(m_vorschau, Farbrolle::Gedaempft);
    for (QLineEdit *e : {m_kennwort, m_token}) {
        e->setEchoMode(QLineEdit::Password);
        e->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
    }
    m_merken = new QCheckBox(kasten);
    const Geheimspeicher &g = geheimspeicher();
    m_merken->setText(g.dauerhaftMoeglich() ? tr("Zugangsdaten im %1 speichern").arg(g.name())
                                            : tr("Zugangsdaten gelten nur, bis das Programm endet (kein Schlüsselspeicher vorhanden)"));
    m_merken->setChecked(g.dauerhaftMoeglich());
    m_merken->setEnabled(g.dauerhaftMoeglich());
    m_pruefen = new QPushButton(tr("Verbindung prüfen"), kasten);
    m_pruefen->setAutoDefault(false);
    m_entfernen = new QPushButton(tr("Gespeicherte Zugangsdaten entfernen"), kasten);
    m_entfernen->setAutoDefault(false);
    auto *woher = new QLabel(fest ? tr("Benutzer und Kennwort sind die des Vereinsportals.")
                                  : tr("Benutzer und Kennwort sind die des Vereinsportals. Den Kennschlüssel vergibt der DTV für das Programm."), kasten);
    woher->setWordWrap(true);
    setzeTextrolle(woher, Farbrolle::Gedaempft);
    f->addRow(tr("System"), m_system);
    f->addRow(tr("Adresse der ESV"), m_adresse);
    f->addRow(tr("Benutzer"), m_benutzer);
    f->addRow(tr("Kennwort"), m_kennwort);
    f->addRow(tr("User-Agent"), m_kennung);
    f->addRow(tr("Kennschlüssel (Software-Token)"), m_token);
    f->addRow(QString(), m_vorschau);
    for (QWidget *w : std::initializer_list<QWidget *>{m_kennung, m_token, m_vorschau})
        f->setRowVisible(w, !fest);
    f->addRow(QString(), woher);
    f->addRow(QString(), m_merken);
    f->addRow(QString(), m_pruefen);
    f->addRow(QString(), m_entfernen);
    layout->addWidget(kasten);

    auto *suche = new QGroupBox(tr("Fehlersuche"), this);
    auto *s = new QVBoxLayout(suche);
    auto *zeile = new QHBoxLayout;
    m_aufzeichnen = new QCheckBox(tr("Antworten der ESV aufzeichnen"), suche);
    m_aufzeichnen->setChecked(esvAufzeichnen());
    auto *ordner = new QPushButton(tr("Ordner öffnen"), suche);
    ordner->setAutoDefault(false);
    zeile->addWidget(m_aufzeichnen, 1);
    zeile->addWidget(ordner);
    s->addLayout(zeile);
    auto *dazu = new QLabel(tr("Legt jede Antwort als Datei auf diesem Rechner ab, mit Namen und DTV-Nummern der Gemeldeten. Nach sieben Tagen "
                               "werden die Dateien gelöscht. Nicht abgelegt werden Zugangsdaten und die Gesamtlisten der Lizenzträger und Starter."),
                            suche);
    dazu->setWordWrap(true);
    setzeTextrolle(dazu, Farbrolle::Gedaempft);
    s->addWidget(dazu);
    layout->addWidget(suche);
    connect(ordner, &QPushButton::clicked, this, [this] {
        const QString o = esvAntwortOrdner();
        if (!QDir().mkpath(o) || !QDesktopServices::openUrl(QUrl::fromLocalFile(o)))
            zeigeMeldung(false, tr("Der Ordner ließ sich nicht öffnen: %1").arg(QDir::toNativeSeparators(o)));
    });
    setFocusProxy(m_benutzer);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);
    layout->addStretch(1);

    connect(m_pruefen, &QPushButton::clicked, this, [this] {
        QString grund;
        const QUrl basis = esvBasis(m_adresse->text(), &grund);
        if (!basis.isValid() || !m_client.setzeBasis(basis)) {
            zeigeMeldung(false, grund);
            m_adresse->setFocus();
            return;
        }
        const EsvZugang z = eingabe(true);
        if (!z.vollstaendig()) {
            zeigeMeldung(false, eingebaut().isEmpty() ? tr("Bitte zuerst Benutzer, Kennwort und Kennschlüssel eintragen.")
                                                      : tr("Bitte zuerst Benutzer und Kennwort eintragen."));
            return;
        }
        m_pruefen->setEnabled(false);
        m_client.setzeKennung(m_kennung->text());
        m_client.setzeZugang(z);
        m_client.pruefeVerbindung([this](bool ok, const QString &text) {
            m_pruefen->setEnabled(true);
            zeigeMeldung(ok, text);
        });
    });
    connect(m_entfernen, &QPushButton::clicked, this, [this] {
        m_entfernt = true; // wirksam erst mit OK
        for (QLineEdit *e : {m_benutzer, m_kennwort, m_token})
            e->clear();
        aktualisiere();
        zeigeMeldung(true, tr("Die Zugangsdaten werden mit OK entfernt."));
    });
    for (QLineEdit *e : {m_benutzer, m_kennwort, m_token})
        connect(e, &QLineEdit::textChanged, this, [this](const QString &t) {
            if (!t.trimmed().isEmpty())
                m_entfernt = false;
            aktualisiere();
        });
    // So geht der Kopf hinaus; der Kennschlüssel bleibt verdeckt.
    const auto zeigeKopf = [this] {
        const bool da = !eingebaut().isEmpty() || !m_token->text().trimmed().isEmpty() || (!m_entfernt && geheimspeicher().lies(kKonto, false).has_value());
        const QString kopf = QString::fromUtf8(esvUserAgentAus(m_kennung->text(), da ? QStringLiteral("••••") : tr("(fehlt)")));
        m_vorschau->setText(tr("Gesendet wird: User-Agent: %1").arg(kopf));
    };
    connect(m_kennung, &QLineEdit::textChanged, this, zeigeKopf);
    connect(m_token, &QLineEdit::textChanged, this, zeigeKopf);
    zeigeKopf();
    // Der Benutzername ist kein Geheimnis: anzeigen, wenn das ohne Rückfrage geht.
    m_benutzer->setText(ladeEsvZugang(false).benutzer);
    aktualisiere();
}

QString EsvZugangSeite::adresse() const { return m_adresse->text(); }

void EsvZugangSeite::setzeEingabe(const QString &adresse, const QString &benutzer, const QString &kennwort, const QString &token) const
{
    m_adresse->setText(adresse);
    m_benutzer->setText(benutzer);
    m_kennwort->setText(kennwort);
    m_token->setText(token);
}

// Leere Felder = die gespeicherten Angaben.
EsvZugang EsvZugangSeite::eingabe(bool rueckfrage) const
{
    EsvZugang z{m_benutzer->text().trimmed(), m_kennwort->text(), eingebaut().isEmpty() ? m_token->text().trimmed() : eingebaut()};
    if (m_entfernt || z.vollstaendig())
        return z;
    const EsvZugang alt = ladeEsvZugang(rueckfrage);
    if (z.benutzer.isEmpty())
        z.benutzer = alt.benutzer;
    if (z.kennwort.isEmpty())
        z.kennwort = alt.kennwort;
    if (z.token.isEmpty())
        z.token = alt.token;
    return z;
}

void EsvZugangSeite::aktualisiere()
{
    const bool da = !m_entfernt && geheimspeicher().lies(kKonto, false).has_value();
    const QString platz = da ? tr("gespeichert, leer lassen, um es zu behalten") : QString();
    m_kennwort->setPlaceholderText(platz);
    m_token->setPlaceholderText(platz);
    m_entfernen->setEnabled(da);
}

void EsvZugangSeite::zeigeMeldung(bool ok, const QString &text)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, ok ? Farbrolle::Erfolg : Farbrolle::Fehler);
    m_meldung->show();
}

bool EsvZugangSeite::speichere()
{
    const QString adresse = m_adresse->text().trimmed();
    if (!adresse.isEmpty()) {
        QString grund;
        if (!esvBasis(adresse, &grund).isValid()) {
            zeigeMeldung(false, grund);
            m_adresse->setFocus();
            return false;
        }
    }
    QSettings().setValue(kAufzeichnen, m_aufzeichnen->isChecked());
    const bool neu = !m_kennwort->text().isEmpty() || !m_token->text().trimmed().isEmpty()
                     || m_benutzer->text().trimmed() != ladeEsvZugang(false).benutzer;
    const QString kennung = m_kennung->text().trimmed().isEmpty() ? esvKennungVorgabe() : m_kennung->text().trimmed();
    // Wer nur das Token der WDSF einträgt, soll die vorgeschlagene Adresse nicht nebenbei speichern.
    if (esvAdresse().isEmpty() && adresse == kEsvArbeitssystem && !neu && !m_entfernt && kennung == esvKennung())
        return true;
    QSettings s;
    s.setValue(kAdresse, adresse);
    s.remove(QStringLiteral("esvNetz/fassung")); // bis 2026-12-29: Wahl zwischen 1.6.2 und 2.0.0
    // Die Vorgabe nicht festschreiben: Sie soll der Programmversion folgen.
    if (kennung == esvKennungVorgabe())
        s.remove(kKennung);
    else
        s.setValue(kKennung, kennung);

    if (m_entfernt && !neu) {
        geheimspeicher().entferne(kKonto);
    } else if (neu) {
        QString fehler;
        EsvZugang z = eingabe(true);
        if (!eingebaut().isEmpty())
            z.token.clear(); // steckt im Programm
        if (!geheimspeicher().schreibe(kKonto, alsText(z), m_merken->isChecked(), &fehler)) {
            // Es gilt trotzdem für diese Sitzung; ein zweites OK schließt.
            zeigeMeldung(false, tr("Die Zugangsdaten ließen sich nicht im %1 speichern (%2). Sie gelten nur, bis das Programm endet.")
                                    .arg(kernText(geheimspeicher().name()), kernText(fehler)));
            m_merken->setChecked(false);
            return false;
        }
    }
    return true;
}

} // namespace tz
