// Reiter „Hochladen“ des Webseiten-Exports (HtmlExportDialog): Zugangsdaten,
// „Verbindung testen“ mit Bestätigung des Hostschlüssels (SFTP, Trust on
// first use) und Hochladen nach einem Export von Hand.
//
// Netzarbeit läuft nie im Thread der Oberfläche, sondern in m_pool; der
// Dialog bleibt bedienbar und „Abbrechen“ beendet sie binnen etwa einer
// Sekunde. Bestätigungen (Fingerabdruck) gibt es nur hier, nie im
// automatischen Export. Kennwörter gehen nur in den Geheimspeicher.
#include "exportdialoge.h"
#include "anzeigenamen.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include "liveexport.h"
#include "upload/zugangsdaten.h"
#ifdef TANZTURNIER_MIT_UPLOAD
#include "upload/curltransport.h"
#endif

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTextBrowser>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace tz {

namespace {

QString rot(const QString &text)
{
    return QStringLiteral("<p style='color:%1'>%2</p>").arg(htmlFarbe(Farbrolle::Fehler), text.toHtmlEscaped());
}
QString normal(const QString &text) { return QStringLiteral("<p>%1</p>").arg(text.toHtmlEscaped()); }

} // namespace

template <class Arbeit, class Danach>
void HtmlExportDialog::imHintergrund(Arbeit arbeit, Danach danach)
{
    m_pool.start([this, arbeit, danach]() mutable {
        auto ergebnis = arbeit();
        QMetaObject::invokeMethod(this, [danach, ergebnis]() mutable { danach(ergebnis); }, Qt::QueuedConnection);
    });
}

HtmlExportDialog::~HtmlExportDialog()
{
    m_abbruch = true;
    if (m_abbrechenAktion)
        m_abbrechenAktion();
    m_pool.waitForDone();
}

QWidget *HtmlExportDialog::baueHochladen()
{
    m_pool.setMaxThreadCount(1);
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    auto *info = new QLabel(tr("Lädt den Export nach dem Schreiben in den Zielordner auf den Webserver des Vereins. "
                               "Die Zugangsdaten nennt der Anbieter der Vereinsseite, meist unter „FTP“ oder „SSH“. "
                               "Bietet er beides an, nehmen Sie SFTP; steht dort nur „FTP“, nehmen Sie FTPES. Fremde "
                               "Dateien auf dem Server bleiben unberührt. Gilt auch, wenn die Webseiten automatisch "
                               "aktuell gehalten werden."),
                            w);
    info->setWordWrap(true);
    l->addWidget(info);

    m_hochladen = new QGroupBox(tr("Nach dem Export hochladen"), w);
    m_hochladen->setObjectName(QStringLiteral("hochladen"));
    m_hochladen->setCheckable(true);
    m_hochladen->setChecked(false);
    auto *form = new QFormLayout(m_hochladen);
    m_protokoll = new QComboBox(m_hochladen);
    m_protokoll->addItem(tr("SFTP (SSH)"), static_cast<int>(UploadProtokoll::Sftp));
    m_protokoll->addItem(tr("FTPES (FTP mit TLS)"), static_cast<int>(UploadProtokoll::Ftpes));
    m_protokoll->setToolTip(tr("Unverschlüsseltes FTP wird nicht angeboten: Kennwort und Dateien gingen sonst im "
                               "Klartext durchs Netz."));
    form->addRow(tr("Protokoll"), m_protokoll);
    auto *serverZeile = new QHBoxLayout;
    m_server = new QLineEdit(m_hochladen);
    m_server->setPlaceholderText(tr("z. B. ssh.example.de"));
    m_port = new QSpinBox(m_hochladen);
    m_port->setRange(0, 65535);
    m_port->setSpecialValueText(tr("Vorgabe"));
    m_port->setToolTip(tr("Vorgabe: 22 für SFTP, 21 für FTPES"));
    serverZeile->addWidget(m_server, 1);
    form->addRow(tr("Server"), serverZeile);
    m_benutzer = new QLineEdit(m_hochladen);
    form->addRow(tr("Benutzer"), m_benutzer);
    m_kennwort = new QLineEdit(m_hochladen);
    m_kennwort->setEchoMode(QLineEdit::Password);
    m_kennwort->setObjectName(QStringLiteral("kennwort"));
    form->addRow(tr("Kennwort"), m_kennwort);
    m_kennwortMerken = new QCheckBox(m_hochladen);
    form->addRow(QString(), m_kennwortMerken);

    m_schluesselZeile = new QWidget(m_hochladen);
    auto *sz = new QHBoxLayout(m_schluesselZeile);
    sz->setContentsMargins(0, 0, 0, 0);
    m_schluessel = new QLineEdit(m_schluesselZeile);
    m_schluessel->setPlaceholderText(tr("optional: privater SSH-Schlüssel statt Kennwort"));
    m_schluessel->setToolTip(tr("Mit Schlüsseldatei ist das Kennwortfeld die Passphrase des Schlüssels (leer lassen, "
                                "wenn er keine hat)."));
    auto *waehlen = new QPushButton(tr("Wählen …"), m_schluesselZeile);
    sz->addWidget(m_schluessel, 1);
    sz->addWidget(waehlen);

    m_verzeichnis = new QLineEdit(m_hochladen);
    m_verzeichnis->setPlaceholderText(tr("z. B. htdocs/ergebnisse (leer = Anmeldeverzeichnis)"));
    form->addRow(tr("Zielverzeichnis"), m_verzeichnis);
    m_anhaengen = new QCheckBox(tr("Eigenes Unterverzeichnis für diese Veranstaltung (empfohlen)"), m_hochladen);
    form->addRow(QString(), m_anhaengen);
    m_zielAnzeige = new QLabel(m_hochladen);
    setzeTextrolle(m_zielAnzeige, Farbrolle::Gedaempft);
    m_zielAnzeige->setWordWrap(true);
    form->addRow(QString(), m_zielAnzeige);
    auto *adressZeile = new QHBoxLayout;
    m_webadresse = new QLineEdit(m_hochladen);
    m_webadresse->setPlaceholderText(tr("z. B. https://www.example.de/ergebnisse"));
    m_webadresse->setToolTip(tr("Unter dieser Adresse ist das Zielverzeichnis im Internet zu sehen. Nur für „Ansehen“ und "
                                "„Link kopieren“."));
    m_ansehen = new QPushButton(tr("Ansehen"), m_hochladen);
    m_linkKopieren = new QPushButton(tr("Link kopieren"), m_hochladen);
    adressZeile->addWidget(m_webadresse, 1);
    adressZeile->addWidget(m_ansehen);
    adressZeile->addWidget(m_linkKopieren);
    form->addRow(tr("Adresse im Internet"), adressZeile);

    auto *hostZeile = new QHBoxLayout;
    m_hostAnzeige = new QLabel(m_hochladen);
    m_hostAnzeige->setWordWrap(true);
    m_hostAnzeige->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_hostVergessen = new QPushButton(tr("Vergessen …"), m_hochladen);
    m_hostVergessen->setToolTip(tr("Bestätigten Hostschlüssel löschen; beim nächsten Test wird er neu angezeigt."));
    hostZeile->addWidget(m_hostAnzeige, 1);
    hostZeile->addWidget(m_hostVergessen);

    auto *testZeile = new QHBoxLayout;
    m_testen = new QPushButton(tr("Verbindung testen"), m_hochladen);
    m_testen->setObjectName(QStringLiteral("verbindungTesten"));
    m_hochladenStand = new QLabel(m_hochladen);
    m_hochladenStand->setWordWrap(true);
    testZeile->addWidget(m_testen);
    testZeile->addWidget(m_hochladenStand, 1);
    form->addRow(QString(), testZeile);

    // Selten nötig, deshalb zugeklappt.
    auto *mehr = new QToolButton(m_hochladen);
    mehr->setText(tr("Erweitert"));
    mehr->setCheckable(true);
    mehr->setAutoRaise(true);
    mehr->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mehr->setArrowType(Qt::RightArrow);
    form->addRow(mehr);
    m_erweitert = new QWidget(m_hochladen);
    auto *ef = new QFormLayout(m_erweitert);
    ef->setContentsMargins(0, 0, 0, 0);
    ef->addRow(tr("Port"), m_port);
    ef->addRow(tr("Schlüsseldatei"), m_schluesselZeile);
    ef->addRow(tr("Identität"), hostZeile);
    m_unterverzeichnis = new QLineEdit(m_erweitert);
    m_unterverzeichnis->setToolTip(tr("Name des eigenen Unterverzeichnisses. Nach dem ersten Hochladen bleibt er fest, auch wenn "
                                      "sich der Titel der Veranstaltung ändert: Links und QR-Codes gelten weiter. Vor einer "
                                      "Änderung die alten Seiten vom Server nehmen."));
    ef->addRow(tr("Unterverzeichnis"), m_unterverzeichnis);
    m_erweitert->setVisible(false);
    form->addRow(m_erweitert);
    connect(mehr, &QToolButton::toggled, this, [this, mehr](bool an) {
        m_erweitert->setVisible(an);
        mehr->setArrowType(an ? Qt::DownArrow : Qt::RightArrow);
    });
    l->addWidget(m_hochladen);
    // Außerhalb der Gruppe: auch erreichbar, wenn das Hochladen schon ausgeschaltet ist.
    auto *vomServerZeile = new QHBoxLayout;
    m_vomServer = new QPushButton(tr("Seiten wieder vom Server nehmen …"), w);
    m_vomServer->setToolTip(tr("Entfernt die von hier hochgeladenen Seiten dieser Veranstaltung wieder vom Server."));
    vomServerZeile->addWidget(m_vomServer);
    vomServerZeile->addStretch();
    l->addLayout(vomServerZeile);

    QString grund;
    if (!hochladenVerfuegbar(&grund)) {
        m_hochladen->setChecked(false);
        m_hochladen->setEnabled(false);
        m_vomServer->setEnabled(false);
        auto *fehlt = new QLabel(grund, w);
        fehlt->setWordWrap(true);
        setzeTextrolle(fehlt, Farbrolle::Fehler);
        l->addWidget(fehlt);
    }
    l->addStretch();

    connect(waehlen, &QPushButton::clicked, this, [this] {
        const QString p = exportErsatz().dateiwahl ? exportErsatz().dateiwahl(m_schluessel->text())
                                                   : QFileDialog::getOpenFileName(this, tr("Privater SSH-Schlüssel"),
                                                                                  m_schluessel->text());
        if (!p.isEmpty())
            m_schluessel->setText(p);
    });
    connect(m_ansehen, &QPushButton::clicked, this,
            [this] { QDesktopServices::openUrl(QUrl(uploadWebadresse(zugang(), QString::fromStdString(m_v.titel)))); });
    connect(m_linkKopieren, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(uploadWebadresse(zugang(), QString::fromStdString(m_v.titel)));
        m_hochladenStand->setText(tr("Link kopiert."));
    });
    connect(m_webadresse, &QLineEdit::textChanged, this, &HtmlExportDialog::aktualisiereHochladen);
    connect(m_vomServer, &QPushButton::clicked, this, &HtmlExportDialog::nimmVomServer);
    for (QLineEdit *e : {m_server, m_benutzer, m_verzeichnis, m_schluessel, m_unterverzeichnis})
        connect(e, &QLineEdit::editingFinished, this, &HtmlExportDialog::aktualisiereHochladen);
    connect(m_protokoll, &QComboBox::currentIndexChanged, this, &HtmlExportDialog::aktualisiereHochladen);
    connect(m_port, &QSpinBox::editingFinished, this, &HtmlExportDialog::aktualisiereHochladen);
    connect(m_anhaengen, &QCheckBox::toggled, this, &HtmlExportDialog::aktualisiereHochladen);
    connect(m_kennwortMerken, &QCheckBox::toggled, this, [this](bool an) {
        // Abwählen entfernt ein gespeichertes Kennwort aus dem Speicher des
        // Systems; für diese Sitzung bleibt es erhalten.
        const UploadZugang z = zugang();
        if (!an && z.vollstaendig())
            if (const auto k = geheimspeicher().lies(z.konto(), false))
                geheimspeicher().schreibe(z.konto(), *k, false, nullptr);
    });
    connect(m_testen, &QPushButton::clicked, this, &HtmlExportDialog::testeVerbindung);
    connect(m_hostVergessen, &QPushButton::clicked, this, [this] {
        const UploadZugang z = zugang();
        if (Systemmeldung::question(this, tr("Hostschlüssel vergessen"),
                                  tr("Den bestätigten Hostschlüssel von %1 löschen? Beim nächsten „Verbindung testen“ "
                                     "wird der Fingerabdruck erneut angezeigt und muss bestätigt werden.")
                                      .arg(z.server.trimmed()))
            != QMessageBox::Yes)
            return;
        vergissHostschluessel(z.server, z.portOderVorgabe());
        zeigeHostschluessel();
    });
    connect(m_abbrechen, &QPushButton::clicked, this, [this] {
        m_abbruch = true;
        if (m_abbrechenAktion)
            m_abbrechenAktion();
    });
    return w;
}

void HtmlExportDialog::ladeHochladen(bool, bool an, const UploadZugang &z)
{
    m_hochladen->setChecked(an && m_hochladen->isEnabled());
    m_protokoll->setCurrentIndex(m_protokoll->findData(static_cast<int>(z.protokoll)));
    m_server->setText(z.server);
    m_port->setValue(z.port);
    m_benutzer->setText(z.benutzer);
    m_verzeichnis->setText(z.verzeichnis);
    m_anhaengen->setChecked(z.veranstaltungAnhaengen);
    m_schluessel->setText(z.schluesseldatei);
    m_unterverzeichnis->setText(z.unterverzeichnis);
    m_webadresse->setText(z.webadresse);
}

UploadZugang HtmlExportDialog::zugang() const
{
    UploadZugang z;
    z.protokoll = static_cast<UploadProtokoll>(m_protokoll->currentData().toInt());
    z.server = m_server->text().trimmed();
    z.port = m_port->value();
    z.benutzer = m_benutzer->text().trimmed();
    z.verzeichnis = m_verzeichnis->text().trimmed();
    z.veranstaltungAnhaengen = m_anhaengen->isChecked();
    z.unterverzeichnis = m_unterverzeichnis->text().trimmed();
    z.webadresse = m_webadresse->text().trimmed();
    if (z.protokoll == UploadProtokoll::Sftp)
        z.schluesseldatei = m_schluessel->text().trimmed();
    return z;
}

void HtmlExportDialog::aktualisiereHochladen()
{
    const UploadZugang z = zugang();
    const bool sftp = z.protokoll == UploadProtokoll::Sftp;
    m_schluesselZeile->setEnabled(sftp);
    if (auto *form = qobject_cast<QFormLayout *>(m_hochladen->layout()))
        if (auto *label = qobject_cast<QLabel *>(form->labelForField(m_kennwort)))
            label->setText(sftp && !z.schluesseldatei.isEmpty() ? tr("Passphrase") : tr("Kennwort"));
    Geheimspeicher &g = geheimspeicher();
    if (g.dauerhaftMoeglich()) {
        m_kennwortMerken->setText(tr("Kennwort im %1 speichern").arg(g.name()));
        m_kennwortMerken->setEnabled(true);
        if (!m_kennwortMerken->property("gesetzt").toBool()) {
            m_kennwortMerken->setChecked(true);
            m_kennwortMerken->setProperty("gesetzt", true);
        }
    } else {
        m_kennwortMerken->setText(tr("Kennwort nur für diese Sitzung (kein Schlüsselspeicher des Systems vorhanden)"));
        m_kennwortMerken->setChecked(false);
        m_kennwortMerken->setEnabled(false);
    }
    // Ob schon ein Kennwort vorliegt, ohne Rückfrage des Systems prüfen.
    const bool vorhanden = z.vollstaendig() && g.lies(z.konto(), false).has_value();
    m_kennwort->setPlaceholderText(vorhanden ? tr("gespeichert – leer lassen, um es zu behalten") : QString());
    const QString ziel = uploadZielverzeichnis(z, QString::fromStdString(m_v.titel));
    m_zielAnzeige->setText(z.server.isEmpty() ? QString()
                                              : tr("Ziel: %1 %2:%3")
                                                    .arg(uploadProtokollName(z.protokoll), z.server,
                                                         ziel.isEmpty() ? tr("(Anmeldeverzeichnis)") : ziel));
    m_unterverzeichnis->setPlaceholderText(uploadVerzeichnisName(QString::fromStdString(m_v.titel)));
    m_unterverzeichnis->setEnabled(z.veranstaltungAnhaengen);
    const QString adresse = uploadWebadresse(z, QString::fromStdString(m_v.titel));
    m_ansehen->setEnabled(!adresse.isEmpty());
    m_linkKopieren->setEnabled(!adresse.isEmpty());
    const QString tipp = !adresse.isEmpty() ? adresse : tr("Bitte zuerst die Adresse im Internet eintragen.");
    m_ansehen->setToolTip(tipp);
    m_linkKopieren->setToolTip(tipp);
    zeigeHostschluessel();
}

void HtmlExportDialog::zeigeHostschluessel()
{
    const UploadZugang z = zugang();
    if (z.protokoll == UploadProtokoll::Ftpes) {
        m_hostAnzeige->setText(tr("TLS-Zertifikat: wird bei jeder Verbindung geprüft (Zertifikate des Systems)."));
        m_hostVergessen->setVisible(false);
        return;
    }
    const QString fp = z.server.isEmpty() ? QString() : bestaetigterHostschluessel(z.server, z.portOderVorgabe());
    m_hostVergessen->setVisible(!fp.isEmpty());
    m_hostAnzeige->setText(fp.isEmpty() ? tr("Hostschlüssel noch nicht bestätigt – „Verbindung testen“ zeigt den "
                                             "Fingerabdruck zur Prüfung.")
                                        : tr("Hostschlüssel bestätigt: %1").arg(hostschluesselAnzeige(fp)));
}

void HtmlExportDialog::merkeKennwort()
{
    const UploadZugang z = zugang();
    const QString k = m_kennwort->text();
    if (k.isEmpty() || !z.vollstaendig())
        return;
    QString fehler;
    const bool dauerhaft = m_kennwortMerken->isEnabled() && m_kennwortMerken->isChecked();
    if (!geheimspeicher().schreibe(z.konto(), k, dauerhaft, &fehler))
        m_bericht->append(rot(tr("Kennwort konnte nicht im %1 gespeichert werden (%2); es gilt nur für diese Sitzung.")
                                  .arg(kernText(geheimspeicher().name()), kernText(fehler))));
    m_kennwort->clear();
    aktualisiereHochladen();
}

void HtmlExportDialog::setzeBeschaeftigt(bool an, const QString &text)
{
    m_beschaeftigt = an;
    if (an)
        m_abbruch = false;
    else
        m_abbrechenAktion = {};
    m_exportieren->setEnabled(!an);
    m_testen->setEnabled(!an);
    m_vomServer->setEnabled(!an);
    if (!an)
        m_laedtHoch = false;
    m_abbrechen->setVisible(an);
    m_hochladenStand->setText(text);
}

void HtmlExportDialog::testeVerbindung()
{
    if (m_beschaeftigt)
        return;
    const UploadZugang z = zugang();
    if (!z.vollstaendig()) {
        m_bericht->setHtml(rot(tr("Bitte Server und Benutzer angeben.")));
        return;
    }
    merkeKennwort();
    if (z.protokoll == UploadProtokoll::Sftp && bestaetigterHostschluessel(z.server, z.portOderVorgabe()).isEmpty()) {
        holeUndBestaetigeHostschluessel({}, [this] { pruefeAnmeldung(); });
        return;
    }
    pruefeAnmeldung();
}

void HtmlExportDialog::holeUndBestaetigeHostschluessel(const QString &alter, std::function<void()> danach)
{
#ifdef TANZTURNIER_MIT_UPLOAD
    const UploadZugang z = zugang();
    setzeBeschaeftigt(true, tr("Lese den Hostschlüssel von %1 …").arg(z.server));
    imHintergrund(
        [this, z] {
            UploadFehler f;
            const QString fp = CurlTransport::holeHostschluessel(z, f, &m_abbruch);
            return std::make_pair(fp, f);
        },
        [this, z, alter, danach](const std::pair<QString, UploadFehler> &r) {
            setzeBeschaeftigt(false, {});
            const QString &fp = r.first;
            if (fp.isEmpty()) {
                m_bericht->setHtml(rot(kernText(r.second.text)));
                return;
            }
            const QString anzeige = hostschluesselAnzeige(fp);
            bool bestaetigt = false;
            const auto frage = [this](const QString &titel, const QString &text, bool warnung) {
                if (exportErsatz().rueckfrage)
                    return exportErsatz().rueckfrage(titel, text);
                QMessageBox box(warnung ? QMessageBox::Critical : QMessageBox::Question, titel, text, QMessageBox::NoButton, this);
                QPushButton *ja = box.addButton(warnung ? tr("Neuen Schlüssel übernehmen …") : tr("Fingerabdruck bestätigen"),
                                                QMessageBox::AcceptRole);
                QPushButton *nein = box.addButton(tr("Abbrechen"), QMessageBox::RejectRole);
                box.setDefaultButton(nein);
                box.setEscapeButton(nein);
                alsSheet(&box); // macOS: Sheet am Exportdialog
                Systemmeldung::zeige(box, titel);
                return box.clickedButton() == ja;
            };
            if (alter.isEmpty()) {
                bestaetigt = frage(tr("Neuer Server"),
                                   tr("Erste Verbindung zu %1 (Port %2).\n\nDer Server weist sich mit diesem "
                                      "Fingerabdruck aus:\n\n%3\n\nBestätigen Sie nur, wenn er mit dem übereinstimmt, "
                                      "den Ihr Anbieter nennt (Kundenbereich oder Rückfrage). Danach verbindet das "
                                      "Programm nur noch mit genau diesem Schlüssel.")
                                       .arg(z.server)
                                       .arg(z.portOderVorgabe())
                                       .arg(anzeige),
                                   false);
            } else if (fp == alter) {
                bestaetigt = true; // derselbe Schlüssel (z. B. gleichzeitig neu bestätigt)
            } else {
                bestaetigt = frage(tr("Warnung: Hostschlüssel geändert"),
                                   tr("Der Hostschlüssel von %1 hat sich geändert!\n\nBestätigt: %2\nJetzt:      %3\n\n"
                                      "Das kann ein Angriff sein (jemand gibt sich als Ihr Server aus) oder Ihr Anbieter "
                                      "hat den Server neu eingerichtet. Es wurde nichts übertragen und kein Kennwort "
                                      "gesendet.\n\nÜbernehmen Sie den neuen Schlüssel nur, wenn Ihr Anbieter die "
                                      "Änderung bestätigt hat.")
                                       .arg(z.server, hostschluesselAnzeige(alter), anzeige),
                                   true)
                             && frage(tr("Neuen Hostschlüssel übernehmen"),
                                      tr("Wirklich den neuen Schlüssel %1 für %2 übernehmen?").arg(anzeige, z.server), false);
            }
            if (!bestaetigt) {
                m_bericht->setHtml(rot(tr("Hostschlüssel nicht bestätigt – es wird nicht hochgeladen.")));
                return;
            }
            bestaetigeHostschluessel(z.server, z.portOderVorgabe(), fp);
            zeigeHostschluessel();
            danach();
        });
#else
    Q_UNUSED(alter);
    Q_UNUSED(danach);
#endif
}

void HtmlExportDialog::pruefeAnmeldung()
{
#ifdef TANZTURNIER_MIT_UPLOAD
    const UploadZugang z = zugang();
    const QString fp = z.protokoll == UploadProtokoll::Sftp ? bestaetigterHostschluessel(z.server, z.portOderVorgabe())
                                                           : QString();
    // Auf Knopfdruck darf das System nach der Freigabe des Schlüsselbunds fragen.
    const std::optional<QString> kennwort = geheimspeicher().lies(z.konto(), true);
    if (!kennwort && z.schluesseldatei.isEmpty()) {
        m_bericht->setHtml(rot(tr("Bitte das Kennwort eingeben.")));
        return;
    }
    auto transport = std::make_shared<CurlTransport>(z, kennwort.value_or(QString()), fp);
    setzeBeschaeftigt(true, tr("Verbinde mit %1 …").arg(z.server));
    m_abbrechenAktion = [transport] { transport->abbrechen(); };
    imHintergrund(
        [transport, verzeichnis = uploadZielverzeichnis(z, QString::fromStdString(m_v.titel))] {
            UploadFehler f;
            if (transport->verbinde(f))
                pruefeSchreibrecht(*transport, verzeichnis, f);
            return f;
        },
        [this, z, fp](const UploadFehler &f) {
            setzeBeschaeftigt(false, {});
            if (!f) {
                const QString ziel = uploadZielverzeichnis(z, QString::fromStdString(m_v.titel));
                m_hochladenStand->setText(tr("Verbindung in Ordnung."));
                m_bericht->setHtml(normal(tr("Verbindung, Anmeldung und Schreibrecht bei %1 in Ordnung (%2). "
                                             "Zielverzeichnis: %3.")
                                              .arg(z.server, uploadProtokollName(z.protokoll),
                                                   ziel.isEmpty() ? tr("Anmeldeverzeichnis") : ziel)));
                return;
            }
            if (f.art == UploadFehler::Art::HostschluesselGeaendert) {
                holeUndBestaetigeHostschluessel(fp, [this] { pruefeAnmeldung(); });
                return;
            }
            const bool schreiben = f.art == UploadFehler::Art::Datei;
            m_hochladenStand->setText(schreiben ? tr("Kein Schreibrecht.") : tr("Verbindung gescheitert."));
            m_bericht->setHtml(rot(schreiben ? tr("Die Anmeldung klappt, aber im Zielverzeichnis lässt sich nichts ablegen. "
                                                  "Bitte das Zielverzeichnis prüfen. %1")
                                                   .arg(kernText(f.text))
                                             : kernText(f.text)));
        });
#endif
}

void HtmlExportDialog::nimmVomServer()
{
    if (m_beschaeftigt)
        return;
    const QString titel = tr("Vom Server nehmen");
    const QString text = tr("Die Seiten dieser Veranstaltung vom Server entfernen? Alte Links führen danach ins Leere. Die Dateien "
                            "im Zielordner auf diesem Rechner bleiben. Das Hochladen und das automatische Aktualisieren werden "
                            "ausgeschaltet.");
    if (exportErsatz().rueckfrage ? !exportErsatz().rueckfrage(titel, text)
                                  : Systemmeldung::question(this, titel, text) != QMessageBox::Yes)
        return;
    merkeKennwort();
    m_live->setChecked(false);
    ExportEinstellungen e;
    e.ordner = zielordner();
    e.hochladen = true;
    e.upload = zugang();
    m_hochladen->setChecked(false); // sonst stellte der nächste Export sie wieder ins Netz
    const std::shared_ptr<ServerZiel> ziel = std::dynamic_pointer_cast<ServerZiel>(exportZiel(m_v, e));
    if (!ziel)
        return;
    setzeBeschaeftigt(true, tr("Entferne die Seiten von %1 …").arg(ziel->beschreibung()));
    m_entfernt = true;
    m_abbrechenAktion = [ziel] { ziel->abbrechen(); };
    imHintergrund([ziel, ordner = e.ordner] { return ziel->nimmVomServer(ordner); },
                  [this, ziel](const UploadAbgleich &a) {
                      m_entfernt = false;
                      setzeBeschaeftigt(false, {});
                      if (a.fehler)
                          m_bericht->setHtml(rot(tr("Entfernen gescheitert: %1").arg(kernText(a.fehler.text)) + QLatin1Char(' ')
                                                 + tr("Es stehen noch Seiten im Netz. Bitte erneut versuchen.")));
                      else if (a.entfernt.isEmpty())
                          m_bericht->setHtml(normal(tr("Aus diesem Zielordner wurde nach %1 noch nichts hochgeladen, "
                                                      "deshalb wurde dort nichts entfernt. Stammen die Seiten von einem anderen "
                                                      "Rechner oder Zielordner, bitte dort entfernen; sonst das Verzeichnis über die "
                                                      "Verwaltung des Anbieters löschen.")
                                                       .arg(ziel->beschreibung())));
                      else {
                          const QString text = tr("%1 Dateien von %2 entfernt.").arg(a.entfernt.size()).arg(ziel->beschreibung());
                          merkeZurueckgezogen(m_v.kennung, text);
                          zeigeLiveStand();
                          m_bericht->setHtml(normal(text));
                      }
                  });
}

void HtmlExportDialog::starteHochladen(const QString &ordner, bool ueberschreiben)
{
    const UploadZugang z = zugang();
    merkeKennwort();
    if (z.protokoll == UploadProtokoll::Sftp && hochladenVerfuegbar()
        && bestaetigterHostschluessel(z.server, z.portOderVorgabe()).isEmpty() && z.vollstaendig()) {
        // Erst die Identität des Servers bestätigen lassen, dann hochladen.
        holeUndBestaetigeHostschluessel({}, [this, ordner] { starteHochladen(ordner); });
        return;
    }
    ExportEinstellungen e;
    e.ordner = ordner;
    e.optionen = optionen();
    e.hochladen = true;
    e.upload = z;
    const std::shared_ptr<ServerZiel> ziel = std::dynamic_pointer_cast<ServerZiel>(exportZiel(m_v, e));
    if (!ziel)
        return;
    ziel->setzeUeberschreiben(ueberschreiben);
    const HtmlExportErgebnis lokal = m_ergebnis;
    const QString fpVorher = z.protokoll == UploadProtokoll::Sftp ? bestaetigterHostschluessel(z.server, z.portOderVorgabe())
                                                                 : QString();
    setzeBeschaeftigt(true, tr("Lade hoch nach %1 …").arg(ziel->beschreibung()));
    m_laedtHoch = true;
    m_abbrechenAktion = [ziel] { ziel->abbrechen(); };
    imHintergrund([ziel, ordner, lokal] { return ziel->gleicheAb(ordner, lokal); },
                  [this, ziel, ordner, fpVorher](const UploadAbgleich &a) {
                      setzeBeschaeftigt(false, {});
                      m_ergebnis.server = ziel->beschreibung();
                      m_ergebnis.hochgeladen = a.hochgeladen;
                      m_ergebnis.serverEntfernt = a.entfernt;
                      HtmlExportErgebnis lauf = m_ergebnis;
                      lauf.ok = lauf.ok && !a.fehler;
                      merkeExport(m_v.kennung, lauf,
                                  a.fehler ? tr("Hochladen nach %1 gescheitert: %2").arg(ziel->beschreibung(), kernText(a.fehler.text))
                                           : tr("von Hand hochgeladen nach %1").arg(ziel->beschreibung()));
                      zeigeLiveStand();
                      if (!a.fehler) {
                          if (m_unterverzeichnis->text().isEmpty() && m_anhaengen->isChecked())
                              m_unterverzeichnis->setText(uploadVerzeichnisName(QString::fromStdString(m_v.titel)));
                          m_hochladenStand->setText(tr("Hochgeladen."));
                          m_bericht->append(normal(tr("Hochgeladen nach %1: %2 Dateien übertragen, %3 auf dem Server "
                                                      "entfernt.")
                                                       .arg(ziel->beschreibung())
                                                       .arg(a.hochgeladen.size())
                                                       .arg(a.entfernt.size())));
                          const QString adresse = uploadWebadresse(zugang(), QString::fromStdString(m_v.titel));
                          m_bericht->append(adresse.isEmpty()
                                                ? normal(tr("Ob die Seiten im Internet zu sehen sind, zeigt nur der Browser: Tragen Sie unter "
                                                            "„Hochladen“ die Adresse im Internet ein und wählen Sie „Ansehen“."))
                                                : QStringLiteral("<p>%1 <a href=\"%2\">%2</a></p>").arg(tr("Im Internet:").toHtmlEscaped(), adresse.toHtmlEscaped()));
                          return;
                      }
                      m_hochladenStand->setText(tr("Hochladen gescheitert."));
                      QString text = tr("Hochladen nach %1 gescheitert: %2").arg(ziel->beschreibung(), kernText(a.fehler.text));
                      if (!a.offen.isEmpty())
                          text += QLatin1Char(' ')
                                  + tr("%1 Dateien nicht übertragen; der nächste Export holt sie nach.").arg(a.offen.size());
                      m_bericht->append(rot(text));
                      if (a.fehler.art == UploadFehler::Art::HostschluesselGeaendert)
                          holeUndBestaetigeHostschluessel(fpVorher, [this, ordner] { starteHochladen(ordner); });
                      if (a.fehler.art == UploadFehler::Art::FremderInhalt) {
                          const QString titel = tr("Zielverzeichnis gehört nicht zu diesem Export");
                          const QString frage = kernText(a.fehler.text) + QStringLiteral("\n\n")
                                                + tr("Trotzdem überschreiben? Gleichnamige Dateien dort (z. B. index.html) gehen verloren.");
                          bool ja = false;
                          if (exportErsatz().rueckfrage) {
                              ja = exportErsatz().rueckfrage(titel, frage);
                          } else {
                              QMessageBox box(QMessageBox::Warning, titel, frage, QMessageBox::NoButton, this);
                              QPushButton *jaKnopf = box.addButton(tr("Trotzdem überschreiben"), QMessageBox::DestructiveRole);
                              QPushButton *nein = box.addButton(tr("Abbrechen"), QMessageBox::RejectRole);
                              box.setDefaultButton(nein);
                              box.setEscapeButton(nein);
                              alsSheet(&box);
                              Systemmeldung::zeige(box, titel);
                              ja = box.clickedButton() == jaKnopf;
                          }
                          if (ja)
                              starteHochladen(ordner, true);
                      }
                  });
}

} // namespace tz
