#include "updateanbindung.h"

#include "hauptfenster.h"
#include "sprache.h"
#include "systemmeldung.h"

#include <QApplication>
#include <QDesktopServices>
#include <QMenu>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>

#include <utility>

namespace tz {

namespace {
constexpr auto kBeimStart = "update/beimStart";
constexpr int kStartVerzoegerung = 2500; // ms: erst das Fenster, dann das Netz
constexpr int kAnzeigetakt = 500;        // ms: Tempo und Restzeit bleiben lesbar

QString menge(qint64 bytes) { return anzeigeLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat); }
} // namespace

UpdateAnbindung::UpdateAnbindung(Hauptfenster *fenster) : QObject(fenster), m_fenster(fenster), m_dienst(this)
{
    connect(&m_dienst, &Updatedienst::geprueft, this, &UpdateAnbindung::geprueft);
    connect(&m_dienst, &Updatedienst::fehlgeschlagen, this, &UpdateAnbindung::gescheitert);
    connect(&m_dienst, &Updatedienst::fortschritt, this, [this](qint64 n, qint64 gesamt) {
        m_geladen = n;
        if (m_fortschritt && gesamt > 0)
            m_fortschritt->setValue(int(n * 100 / gesamt));
    });
    m_takt.setInterval(kAnzeigetakt);
    connect(&m_takt, &QTimer::timeout, this, &UpdateAnbindung::zeigeLadestand);
    connect(&m_dienst, &Updatedienst::geladen, this, [this](const QString &pfad) {
        m_takt.stop();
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
}

void UpdateAnbindung::pruefeBeimStart()
{
    if (!beimStart() || qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") != 0)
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
        if (Systemmeldung::bestaetige(m_fenster, titel, text + QStringLiteral("\n\n") + grund, tr("Download-Seite öffnen"),
                                      QMessageBox::Information))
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

void UpdateAnbindung::lade(const Updateangebot &a)
{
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
            m_dienst.brichAb();
            m_fortschritt->deleteLater(); // Abbrechen blendet nur aus; sonst ginge keine neue Suche
        }
    });
    zeigeLadestand();
    m_takt.start();
    m_fortschritt->setValue(0);
    m_dienst.lade(a);
}

void UpdateAnbindung::zeigeLadestand()
{
    if (!m_fortschritt)
        return;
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
    m_fortschritt->setLabelText(tr("Version %1 wird heruntergeladen …").arg(m_ladeversion) + QLatin1Char('\n') + stand
                                + QLatin1Char('\n') + dauer);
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
    m_dienst.behalteDatei();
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
    m_dienst.brichAb();
    if (Systemmeldung::bestaetige(m_fenster, tr("Update nicht installiert"), fehler, tr("Download-Seite öffnen"), QMessageBox::Warning))
        QDesktopServices::openUrl(Updatedienst::downloadSeite());
}

} // namespace tz
