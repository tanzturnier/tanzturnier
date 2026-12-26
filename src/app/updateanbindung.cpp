#include "updateanbindung.h"

#include "hauptfenster.h"
#include "sprache.h"
#include "systemmeldung.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>

#include <utility>

namespace tz {

namespace {
constexpr auto kBeimStart = "update/beimStart";
constexpr auto kTeilen = "update/imNetzTeilen";
constexpr int kStartVerzoegerung = 2500; // ms: erst das Fenster, dann das Netz
constexpr int kAnzeigetakt = 500;        // ms: Tempo und Restzeit bleiben lesbar

bool netzErlaubt() { return qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") == 0; }

QString menge(qint64 bytes) { return anzeigeLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat); }
} // namespace

UpdateAnbindung::UpdateAnbindung(Hauptfenster *fenster)
    : QObject(fenster), m_fenster(fenster), m_dienst(this), m_holer(&m_spiegel), m_vorrat(&m_spiegel)
{
    connect(&m_dienst, &Updatedienst::geprueft, this, &UpdateAnbindung::geprueft);
    connect(&m_holer, &Updateholer::geprueft, this,
            [this](const Updateauskunft &a) { zeige(a.art == Updateauskunft::Art::Neu ? a : m_serverantwort); });
    connect(&m_holer, &Updateholer::fehlgeschlagen, this, &UpdateAnbindung::gescheitert);
    connect(&m_holer, &Updateholer::wartet, this, [this](int prozent) {
        m_wartet = prozent;
        if (m_fortschritt)
            m_fortschritt->setValue(qBound(0, prozent, 99));
    });
    connect(&m_holer, &Updateholer::fortschritt, this, [this](qint64 n, qint64 gesamt, bool ausNetz) {
        if (m_wartet || n < m_geladen || ausNetz != m_ausNetz)
            m_tempo = {}; // neue Quelle
        m_wartet.reset();
        m_ausNetz = ausNetz;
        m_geladen = n;
        if (m_fortschritt && gesamt > 0)
            m_fortschritt->setValue(int(n * 100 / gesamt));
    });
    m_takt.setInterval(kAnzeigetakt);
    connect(&m_takt, &QTimer::timeout, this, &UpdateAnbindung::zeigeLadestand);
    connect(&m_holer, &Updateholer::geladen, this, [this](const QString &pfad) {
        m_takt.stop();
        if (m_nurSpeichern) {
            speichere(pfad);
            return;
        }
        if (m_fortschritt) { // Entpacken: Dauer unbekannt, nicht mehr abbrechbar
            m_fortschritt->setLabelText(tr("Update wird vorbereitet …"));
            m_fortschritt->setCancelButton(nullptr);
            m_fortschritt->setRange(0, 0);
        }
        delete m_installation;
        m_installation = new Updateinstallation(this);
        connect(m_installation, &Updateinstallation::bereit, this, &UpdateAnbindung::installiere);
        connect(m_installation, &Updateinstallation::fehlgeschlagen, this, &UpdateAnbindung::gescheitert);
        m_installation->bereiteVor(pfad);
    });
}

bool UpdateAnbindung::beimStart() { return QSettings().value(QLatin1String(kBeimStart), true).toBool(); }
void UpdateAnbindung::setzeBeimStart(bool an) { QSettings().setValue(QLatin1String(kBeimStart), an); }

bool UpdateAnbindung::teilen() { return QSettings().value(QLatin1String(kTeilen), true).toBool(); }

void UpdateAnbindung::setzeTeilen(bool an)
{
    QSettings().setValue(QLatin1String(kTeilen), an);
    if (an && netzErlaubt()) {
        m_spiegel.starte();
    } else if (!an) {
        m_vorrat.brichAb();
        m_spiegel.stoppe();
    }
}

void UpdateAnbindung::baueMenue(QMenu *hilfe)
{
    QAction *suchen = hilfe->addAction(tr("Nach &Updates suchen …"), this, &UpdateAnbindung::pruefeVonHand);
    suchen->setObjectName(QStringLiteral("updateSuchen"));
    suchen->setMenuRole(QAction::ApplicationSpecificRole); // macOS: im Programmmenü
    QAction *start = hilfe->addAction(tr("&Beim Start nach Updates suchen"));
    start->setObjectName(QStringLiteral("updateBeimStart"));
    start->setMenuRole(QAction::NoRole);
    start->setCheckable(true);
    start->setChecked(beimStart());
    connect(start, &QAction::toggled, this, &UpdateAnbindung::setzeBeimStart);
    QAction *netz = hilfe->addAction(tr("Updates im lokalen &Netz teilen"));
    netz->setObjectName(QStringLiteral("updateTeilen"));
    netz->setMenuRole(QAction::NoRole);
    netz->setCheckable(true);
    netz->setChecked(teilen());
    connect(netz, &QAction::toggled, this, &UpdateAnbindung::setzeTeilen);
}

void UpdateAnbindung::pruefeBeimStart()
{
    if (!netzErlaubt())
        return;
    if (teilen() && !m_spiegel.starte()) // vor der Suche: Bis dahin haben sich die Nachbarn gemeldet
        qWarning("Updates im lokalen Netz: Port %d ist nicht zu öffnen", int(Updatespiegel::kPort));
    if (!beimStart())
        return;
    QTimer::singleShot(kStartVerzoegerung, this, [this] {
        if (!m_fortschritt && !m_dienst.beschaeftigt())
            m_dienst.pruefe();
    });
}

void UpdateAnbindung::pruefeVonHand()
{
    if (m_fortschritt)
        return;
    m_vonHand = true; // gilt auch für eine schon laufende Prüfung
    m_fenster->statusBar()->showMessage(tr("Suche nach Updates …"), 20000);
    m_dienst.pruefe();
}

bool UpdateAnbindung::veranstaltungOffen() const { return !m_fenster->zeigtAuswahl() || m_fenster->nurAnsicht(); }

void UpdateAnbindung::geprueft(const Updateauskunft &a)
{
    using Art = Updateauskunft::Art;
    // Ohne Internet weiß vielleicht ein Nachbar von einer neueren Version.
    if (a.art == Art::Fehler && !m_fortschritt) {
        m_serverantwort = a;
        if (m_holer.frageNachbarn())
            return;
    }
    // Erst wenn dieser Rechner selbst aktuell ist, sammelt er Pakete für die anderen.
    if ((a.art == Art::Aktuell || a.art == Art::KeinPaket)
        && (Updateinstallation::ausPaket() || qEnvironmentVariableIntValue("TANZTURNIER_UPDATE_VORRAT") != 0))
        m_vorrat.starte();
    zeige(a);
}

void UpdateAnbindung::zeige(const Updateauskunft &a)
{
    const bool vonHand = std::exchange(m_vonHand, false);
    if (vonHand)
        m_fenster->statusBar()->clearMessage();
    using Art = Updateauskunft::Art;
    if (a.art == Art::Neu) {
        // Von selbst nie in die Arbeit platzen: inzwischen offene Veranstaltung oder offener Dialog.
        if (vonHand || (!veranstaltungOffen() && !QApplication::activeModalWidget()))
            biete(a.angebot);
        else
            m_fenster->statusBar()->showMessage(tr("Update auf Version %1 verfügbar.").arg(a.angebot.version), 15000);
        return;
    }
    if (!vonHand) {
        if (a.art == Art::Fehler)
            qInfo("Update-Prüfung beim Start: %s", qPrintable(a.fehler));
        return;
    }
    const QString titel = tr("Updates");
    if (a.art == Art::Fehler)
        Systemmeldung::warning(m_fenster, titel, a.fehler);
    else if (a.art == Art::KeinPaket)
        Systemmeldung::information(m_fenster, titel, tr("Für dieses System steht kein Update bereit."));
    else
        Systemmeldung::information(m_fenster, titel,
                                   tr("Tanzturnier ist auf dem neuesten Stand (Version %1).").arg(QApplication::applicationVersion()));
}

void UpdateAnbindung::biete(const Updateangebot &a)
{
    const QString titel = tr("Update verfügbar");
    QString text = tr("Version %1 ist verfügbar. Installiert ist Version %2.").arg(a.version, QApplication::applicationVersion());
    if (!a.hinweise.isEmpty())
        text += QStringLiteral("\n\n") + a.hinweise;
    if (veranstaltungOffen()) {
        Systemmeldung::information(m_fenster, titel,
                                   text + QStringLiteral("\n\n")
                                       + tr("Zum Installieren zuerst die Veranstaltung schließen und dann noch einmal nach Updates suchen."));
        return;
    }
    QString grund;
    if (!Updateinstallation::moeglich(&grund)) {
        QMessageBox box(QMessageBox::Information, titel, text + QStringLiteral("\n\n") + grund, QMessageBox::NoButton, m_fenster);
        QPushButton *laden = box.addButton(tr("Paket herunterladen"), QMessageBox::AcceptRole);
        QPushButton *seite = box.addButton(tr("Download-Seite öffnen"), QMessageBox::ActionRole);
        QPushButton *spaeter = box.addButton(tr("Später"), QMessageBox::RejectRole);
        box.setDefaultButton(laden);
        box.setEscapeButton(spaeter);
        Systemmeldung::zeige(box, titel);
        if (box.clickedButton() == laden)
            lade(a, true);
        else if (box.clickedButton() == seite)
            QDesktopServices::openUrl(Updatedienst::downloadSeite());
        return;
    }
    text += QStringLiteral("\n\n")
            + tr("Tanzturnier lädt das Update herunter, installiert es und startet neu. Arbeiten mehrere Rechner zusammen, "
                 "bitte alle aktualisieren.");
    QMessageBox box(QMessageBox::Information, titel, text, QMessageBox::NoButton, m_fenster);
    QPushButton *jetzt = box.addButton(tr("Jetzt aktualisieren"), QMessageBox::AcceptRole);
    QPushButton *spaeter = box.addButton(tr("Später"), QMessageBox::RejectRole);
    box.setDefaultButton(jetzt);
    box.setEscapeButton(spaeter);
    Systemmeldung::zeige(box, titel);
    if (box.clickedButton() == jetzt)
        lade(a);
}

void UpdateAnbindung::lade(const Updateangebot &a, bool nurSpeichern)
{
    m_vorrat.brichAb();
    m_holer.brichAb();
    m_nurSpeichern = nurSpeichern;
    m_wartet.reset();
    m_ausNetz = false;
    m_ladeversion = a.version;
    m_geladen = 0;
    m_gesamt = a.groesse;
    m_tempo = {};
    m_uhr.start();
    m_fortschritt = new QProgressDialog(QString(), tr("Abbrechen"), 0, 100, m_fenster);
    m_fortschritt->setAttribute(Qt::WA_DeleteOnClose);
    m_fortschritt->setWindowTitle(tr("Update"));
    m_fortschritt->setWindowModality(Qt::ApplicationModal); // solange keine Veranstaltung öffnen
    m_fortschritt->setMinimumDuration(0);
    m_fortschritt->setAutoClose(false);
    m_fortschritt->setAutoReset(false);
    connect(m_fortschritt, &QProgressDialog::canceled, this, [this] {
        m_takt.stop();
        if (!m_installation) {
            m_holer.brichAb();
            m_fortschritt->deleteLater(); // Abbrechen blendet nur aus; sonst ginge keine neue Suche
        }
    });
    zeigeLadestand();
    m_takt.start();
    m_fortschritt->setValue(0);
    m_holer.hole(a);
}

void UpdateAnbindung::zeigeLadestand()
{
    if (!m_fortschritt)
        return;
    if (m_wartet) {
        m_fortschritt->setLabelText(tr("Ein anderer Rechner im Netz lädt Version %1 gerade herunter.").arg(m_ladeversion)
                                    + QLatin1Char('\n') + tr("Danach kommt sie von dort. Das schont die Internetleitung.")
                                    + QLatin1Char('\n') + (*m_wartet < 0 ? tr("Bitte warten …") : tr("%1 % geladen").arg(*m_wartet)));
        return;
    }
    m_tempo.melde(m_uhr.elapsed(), m_geladen);
    const qint64 tempo = m_tempo.bytesJeSekunde(), rest = m_tempo.restSekunden(m_gesamt);
    const QString stand = tempo < 0 ? tr("%1 von %2").arg(menge(m_geladen), menge(m_gesamt))
                                    : tr("%1 von %2, %3/s").arg(menge(m_geladen), menge(m_gesamt), menge(tempo));
    QString dauer;
    if (rest < 0)
        dauer = tempo < 0 ? tr("Restzeit wird berechnet …") : tr("Es kommen gerade keine Daten an.");
    else if (rest < 60)
        dauer = tr("Noch etwa %1 s").arg(rest);
    else if (rest < 3600)
        dauer = tr("Noch etwa %1 min %2 s").arg(rest / 60).arg(rest % 60);
    else
        dauer = tr("Noch etwa %1 h %2 min").arg(rest / 3600).arg(rest % 3600 / 60);
    // Immer drei Zeilen, damit der Dialog nicht springt.
    m_fortschritt->setLabelText((m_ausNetz ? tr("Version %1 wird aus dem lokalen Netz geladen …") : tr("Version %1 wird heruntergeladen …"))
                                    .arg(m_ladeversion)
                                + QLatin1Char('\n') + stand + QLatin1Char('\n') + dauer);
}

void UpdateAnbindung::speichere(const QString &paket)
{
    const QFileInfo f(paket);
    const QDir ordner(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    QString ziel = ordner.filePath(f.fileName());
    for (int i = 2; QFile::exists(ziel); ++i) // nie eine vorhandene Datei überschreiben
        ziel = ordner.filePath(QStringLiteral("%1-%2.%3").arg(f.completeBaseName()).arg(i).arg(f.suffix()));
    QFile quelle(paket);
    if (!ordner.mkpath(QStringLiteral(".")) || !quelle.copy(ziel)) {
        gescheitert(tr("Das Update lässt sich nicht speichern: %1").arg(quelle.errorString()));
        return;
    }
    if (ziel.endsWith(QLatin1String(".AppImage"), Qt::CaseInsensitive)) // sonst startet es nicht
        QFile::setPermissions(ziel, QFile::permissions(ziel) | QFile::ExeOwner);
    m_holer.brichAb();
    if (m_fortschritt)
        m_fortschritt->close();
    if (Systemmeldung::bestaetige(m_fenster, tr("Update heruntergeladen"),
                                  tr("Das Paket liegt hier:\n%1\n\nZum Installieren Tanzturnier beenden und das Paket öffnen.")
                                      .arg(QDir::toNativeSeparators(ziel)),
                                  tr("Ordner öffnen"), QMessageBox::Information))
        QDesktopServices::openUrl(QUrl::fromLocalFile(ordner.absolutePath()));
}

void UpdateAnbindung::installiere()
{
    if (m_fortschritt)
        m_fortschritt->close();
    if (veranstaltungOffen() || !m_fenster->close()) {
        gescheitert(tr("Das Programm ließ sich nicht schließen. Bitte später erneut nach Updates suchen."));
        return;
    }
    QString fehler;
    if (!m_installation->starteTausch(&fehler)) {
        m_fenster->show();
        gescheitert(fehler);
        return;
    }
    m_holer.behalteDatei();
    m_spiegel.meldeNeustart(); // wer gerade wartet, soll nicht ins Internet ausweichen
    QCoreApplication::quit();
}

void UpdateAnbindung::gescheitert(const QString &fehler)
{
    m_takt.stop();
    if (m_fortschritt)
        m_fortschritt->close();
    if (m_installation)
        m_installation->deleteLater();
    m_installation = nullptr;
    m_holer.brichAb();
    if (Systemmeldung::bestaetige(m_fenster, tr("Update nicht installiert"), fehler, tr("Download-Seite öffnen"), QMessageBox::Warning))
        QDesktopServices::openUrl(Updatedienst::downloadSeite());
}

} // namespace tz
