#include "updateanbindung.h"

#include "assistent/ort.h"
#include "hauptfenster.h"
#include "netzdialoge.h"
#include "sprache.h"
#include "systemmeldung.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

namespace tz {

namespace {
// macOS: Das Programm läuft nicht dort, wo das Update hinkommt (Updateinstallation::ziel).
bool ziehtUm() { return Updateinstallation::ausPaket() && Updateinstallation::ziel() != Updateinstallation::ort(); }
QString umzugshinweis()
{
    return QCoreApplication::translate("tz::UpdateAnbindung",
                                       "Tanzturnier läuft gerade nicht aus dem Ordner „Programme“. Das Update wird dort installiert und von dort "
                                       "gestartet. Danach immer Tanzturnier im Ordner „Programme“ öffnen, nicht mehr die bisherige Datei oder das "
                                       "geladene Paket.");
}

constexpr auto kBeimStart = "update/beimStart";
constexpr auto kTeilen = "update/imNetzTeilen";
constexpr auto kVorgabe = "update/vorgabe";       // zuletzt vom Hauptrechner vorgegebene Version
constexpr auto kVorgabeBis = "update/vorgabeBis";  // so lange nichts Neueres von selbst anbieten
constexpr auto kWieder = "update/wiederverbinden"; // nach dem Neustart
constexpr int kVorgabeTage = 3;                    // eine Veranstaltung mit Nächten dazwischen
constexpr int kWiederFrist = 3600;                 // s: Die Installation wartet vielleicht auf eine Bestätigung
constexpr int kVorgabeWarten = 2000;               // ms: ein anderer Dialog ist offen
constexpr int kVorgabeErneut = 60000;              // ms: noch nirgends zu bekommen
constexpr int kVonSelbst = 60;                     // s: niemand am Rechner
constexpr int kFertigZeigen = 15000;               // ms
constexpr int kStartVerzoegerung = 2500; // ms: erst das Fenster, dann das Netz
// ms nach dem Start: Bis dahin hat sich ein Hauptrechner im Netz einmal gemeldet. Dessen Version zählt.
constexpr int kNachAnkuendigung = 2 * int(netz::Zeiten().ankuendigungMs) + 1000;
constexpr int kAnzeigetakt = 500;        // ms: Tempo und Restzeit bleiben lesbar

bool netzErlaubt() { return qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") == 0; }

QString systemName(const QString &system)
{
    static const QHash<QString, QString> namen{{QStringLiteral("windows-x64"), QStringLiteral("Windows (x64)")},
                                               {QStringLiteral("windows-arm64"), QStringLiteral("Windows (ARM)")},
                                               {QStringLiteral("mac"), QStringLiteral("Mac (Apple)")},
                                               {QStringLiteral("mac-intel"), QStringLiteral("Mac (Intel)")},
                                               {QStringLiteral("linux-deb"), QStringLiteral("Linux (.deb)")},
                                               {QStringLiteral("linux-rpm"), QStringLiteral("Linux (.rpm)")},
                                               {QStringLiteral("linux-appimage"), QStringLiteral("Linux (AppImage)")},
                                               {QStringLiteral("android"), QStringLiteral("Android (Digi-App)")}};
    return namen.value(system, system);
}

QString paketstand(const Updatevorrat::Eintrag &e)
{
    using Z = Updatevorrat::Eintrag::Zustand;
    const QString prozent = e.prozent < 0 ? QString() : UpdateAnbindung::tr(" · %1 %").arg(e.prozent);
    switch (e.zustand) {
    case Z::Geplant: return UpdateAnbindung::tr("folgt");
    case Z::Wartet: return UpdateAnbindung::tr("Ein anderer Rechner lädt es gerade") + prozent;
    case Z::Laedt: return (e.ausNetz ? UpdateAnbindung::tr("Lädt aus dem lokalen Netz") : UpdateAnbindung::tr("Lädt aus dem Internet")) + prozent;
    case Z::Da: return UpdateAnbindung::tr("liegt bereit");
    case Z::KeinPaket: return UpdateAnbindung::tr("Für dieses System gibt es kein Paket");
    case Z::Fehlt: return UpdateAnbindung::tr("fehlt: %1").arg(e.grund);
    }
    return {};
}

QString menge(qint64 bytes) { return anzeigeLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat); }
} // namespace

UpdateAnbindung::UpdateAnbindung(Hauptfenster *fenster)
    : QObject(fenster), m_fenster(fenster), m_dienst(this), m_holer(&m_spiegel), m_vorrat(&m_spiegel)
{
    connect(&m_dienst, &Updatedienst::geprueft, this, &UpdateAnbindung::geprueft);
    connect(&m_holer, &Updateholer::geprueft, this,
            [this](const Updateauskunft &a) {
                if (std::exchange(m_fragtVorgabe, false))
                    bieteVorgabe(a);
                else
                    zeige(a.art == Updateauskunft::Art::Neu ? a : m_serverantwort);
            });
    m_vorgabeTakt.setSingleShot(true);
    connect(&m_vorgabeTakt, &QTimer::timeout, this, &UpdateAnbindung::frageVorgabe);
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
    m_vorratAnzeige = new QToolButton;
    m_vorratAnzeige->setObjectName(QStringLiteral("updateVorrat"));
    m_vorratAnzeige->setAutoRaise(true);
    m_vorratAnzeige->hide();
    fenster->statusBar()->addPermanentWidget(m_vorratAnzeige);
    connect(m_vorratAnzeige, &QToolButton::clicked, this, &UpdateAnbindung::zeigePakete);
    m_vorratAus.setSingleShot(true);
    connect(&m_vorratAus, &QTimer::timeout, m_vorratAnzeige, &QWidget::hide);
    connect(&m_vorrat, &Updatevorrat::geaendert, this, &UpdateAnbindung::zeigeVorrat);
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

std::optional<Updatespiegel::Datei> UpdateAnbindung::digiApp() const
{
    return m_spiegel.datei(QStringLiteral("android"), QCoreApplication::applicationVersion());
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
    zeigeVorrat();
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
    QAction *pakete = hilfe->addAction(tr("&Pakete für andere Rechner …"), this, &UpdateAnbindung::zeigePakete);
    pakete->setObjectName(QStringLiteral("updatePakete"));
    pakete->setMenuRole(QAction::NoRole);
}

void UpdateAnbindung::pruefeBeimStart()
{
    if (!netzErlaubt())
        return;
    if (teilen() && !m_spiegel.starte()) // vor der Suche: Bis dahin haben sich die Nachbarn gemeldet
        qWarning("Updates im lokalen Netz: Port %d ist nicht zu öffnen", int(Updatespiegel::kPort));
    m_seitStart.start();
    verbindeWieder();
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
    if (vorgabeGilt()) { // als Arbeitsplatz zählt, was der Hauptrechner benutzt
        m_vonHand = true;
        frageVorgabe();
        return;
    }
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
    if (a.art == Updateauskunft::Art::Neu && !m_vonHand && m_seitStart.isValid() && !m_seitStart.hasExpired(kNachAnkuendigung)) {
        QTimer::singleShot(int(kNachAnkuendigung - m_seitStart.elapsed()) + 1, this, [this, a] { zeige(a); });
        return;
    }
    const bool vonHand = std::exchange(m_vonHand, false);
    if (vonHand)
        m_fenster->statusBar()->clearMessage();
    using Art = Updateauskunft::Art;
    if (a.art == Art::Neu) {
        // Während einer Veranstaltung mit mehreren Rechnern gilt die Version des Hauptrechners.
        const QString gilt = vonHand ? QString() : geltendeVersion();
        if (!gilt.isEmpty() && gilt != a.angebot.version) {
            m_fenster->statusBar()->showMessage(
                tr("Update auf Version %1 verfügbar. Zurzeit gilt Version %2 des Hauptrechners.").arg(a.angebot.version, gilt), 15000);
            return;
        }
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
    m_fuerVorgabe = false;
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
                 "zuerst den Hauptrechner aktualisieren: Die anderen übernehmen seine Version beim Verbinden.");
    if (ziehtUm())
        text += QStringLiteral("\n\n") + umzugshinweis();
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
            if (m_fuerVorgabe)
                verschiebeVorgabe();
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

// Anzeige in der Statusleiste: nur wenn wirklich etwas geladen wird oder am Ende etwas fehlt.
namespace {

struct Vorratsstand {
    int da = 0, gesamt = 0;
    bool fehlt = false, taetig = false;
    QString laeuft; // Prozent des laufenden Downloads
    QStringList tip;
};

Vorratsstand zaehleVorrat(const Updatevorrat &vorrat)
{
    using Z = Updatevorrat::Eintrag::Zustand;
    const auto &stand = vorrat.stand();
    Vorratsstand s;
    for (auto i = stand.begin(); i != stand.end(); ++i) {
        const Updatevorrat::Eintrag &e = *i;
        if (e.zustand == Z::KeinPaket)
            continue;
        ++s.gesamt;
        s.da += e.zustand == Z::Da;
        s.fehlt = s.fehlt || e.zustand == Z::Fehlt;
        if (e.zustand == Z::Laedt || e.zustand == Z::Wartet) {
            s.taetig = true;
            s.laeuft = e.zustand == Z::Wartet ? UpdateAnbindung::tr(" · wartet") : e.prozent < 0 ? QString() : UpdateAnbindung::tr(" · %1 %").arg(e.prozent);
        }
        if (e.zustand != Z::Da && e.zustand != Z::Geplant)
            s.tip << QStringLiteral("%1 %2: %3").arg(systemName(i.key()), e.version, paketstand(e)).simplified();
    }
    return s;
}

} // namespace

void UpdateAnbindung::zeigeVorrat()
{
    auto [da, gesamt, fehlt, taetig, laeuft, tip] = zaehleVorrat(m_vorrat);
    m_vorratAus.stop();
    // Zwischen zwei Paketen stehen lassen, sonst flackert es.
    const bool zeigen = m_vorrat.laeuft() ? taetig || m_vorratAnzeige->isVisibleTo(m_fenster->statusBar())
                                          : gesamt > 0 && (fehlt || m_vorrat.hatGeladen());
    if (m_vorrat.laeuft() || fehlt) {
        m_vorratAnzeige->setText(tr("Pakete für andere Rechner: %1 von %2").arg(da).arg(gesamt) + laeuft);
    } else {
        m_vorratAnzeige->setText(tr("Alle Pakete liegen bereit"));
        if (zeigen)
            m_vorratAus.start(kFertigZeigen);
    }
    tip << tr("Klicken für die Übersicht");
    m_vorratAnzeige->setToolTip(tip.join(QLatin1Char('\n')));
    m_vorratAnzeige->setVisible(zeigen);
}

void UpdateAnbindung::zeigePakete()
{
    if (m_paketDialog) {
        m_paketDialog->raise();
        m_paketDialog->activateWindow();
        return;
    }
    auto *dlg = new QDialog(m_fenster);
    m_paketDialog = dlg;
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setObjectName(QStringLiteral("updatePaketDialog"));
    dlg->setWindowTitle(tr("Pakete für andere Rechner"));
    dlg->resize(680, 360);
    auto *lay = new QVBoxLayout(dlg);
    auto *kopf = new QLabel;
    kopf->setWordWrap(true);
    lay->addWidget(kopf);
    const QStringList systeme = updateSysteme();
    auto *tab = new QTableWidget(int(systeme.size()), 3);
    tab->setHorizontalHeaderLabels({tr("System"), tr("Version"), tr("Stand")});
    tab->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tab->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tab->verticalHeader()->hide();
    tab->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tab->setSelectionMode(QAbstractItemView::NoSelection);
    for (int z = 0; z < tab->rowCount(); ++z)
        for (int s = 0; s < 3; ++s)
            tab->setItem(z, s, new QTableWidgetItem(s ? QString() : systemName(systeme.at(z))));
    lay->addWidget(tab, 1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close);
    QPushButton *laden = knoepfe->addButton(tr("Fehlende laden"), QDialogButtonBox::ActionRole);
    connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    connect(laden, &QPushButton::clicked, this, [this] {
        if (!m_fortschritt)
            m_vorrat.starte();
    });
    lay->addWidget(knoepfe);
    const auto fuelle = [this, kopf, tab, laden, systeme] {
        kopf->setText(m_spiegel.aktiv() ? tr("Diese Pakete gibt der Rechner im lokalen Netz weiter. Andere brauchen sie dann nicht aus dem Internet zu laden.")
                                        : tr("Das Teilen ist abgeschaltet („Updates im lokalen Netz teilen“) oder im Netz nicht möglich."));
        laden->setEnabled(m_spiegel.aktiv() && !m_vorrat.laeuft());
        const auto &stand = m_vorrat.stand();
        for (int z = 0; z < systeme.size(); ++z) {
            const QString vorhanden = m_spiegel.neueste(systeme.at(z));
            Updatevorrat::Eintrag e = stand.value(systeme.at(z));
            QString text = paketstand(e);
            if (stand.isEmpty()) { // in dieser Sitzung noch nicht gesucht
                e.version = vorhanden;
                text = vorhanden.isEmpty() ? tr("nicht vorhanden") : tr("liegt bereit");
            } else if (e.zustand != Updatevorrat::Eintrag::Zustand::Da && !vorhanden.isEmpty()) {
                text += tr(" (bereit liegt Version %1)").arg(vorhanden);
            }
            tab->item(z, 1)->setText(e.version);
            tab->item(z, 2)->setText(text);
            tab->item(z, 2)->setToolTip(text);
        }
    };
    connect(&m_vorrat, &Updatevorrat::geaendert, dlg, fuelle);
    fuelle();
    dlg->show();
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
                                  ziel.endsWith(QLatin1String(".dmg"))
                                      ? tr("Das Paket liegt hier:\n%1").arg(ziel) + QStringLiteral("\n\n") + Updateinstallation::macAnleitung()
                                      : tr("Das Paket liegt hier:\n%1\n\nZum Installieren Tanzturnier beenden und das Paket öffnen.")
                                            .arg(QDir::toNativeSeparators(ziel)),
                                  tr("Ordner öffnen"), QMessageBox::Information))
        QDesktopServices::openUrl(QUrl::fromLocalFile(ordner.absolutePath()));
}

void UpdateAnbindung::installiere()
{
    if (m_fortschritt)
        m_fortschritt->close();
    if (m_fuerVorgabe) {
        // Als Arbeitsplatz ist nichts zu speichern. Noch nicht übertragene Eingaben sichert beenden() auf diesem Rechner.
        NetzAnbindung *netz = m_fenster->netz();
        if (m_fenster->nurAnsicht() || netz->betrieb()->modus() == Netzbetrieb::Modus::Arbeitsplatz)
            netz->beenden(true);
        if (!m_fenster->zeigtAuswahl())
            m_fenster->zeigeAuswahl();
    }
    if (veranstaltungOffen() || !m_fenster->close()) {
        gescheitert(tr("Das Programm ließ sich nicht schließen. Bitte später erneut nach Updates suchen."));
        return;
    }
    assistent::halteBrueckenAn(); // sonst hielte ein offenes KI-Programm die Programmdatei fest
    QString fehler;
    if (!m_installation->starteTausch(&fehler)) {
        assistent::gibBrueckenFrei();
        m_fenster->show();
        gescheitert(fehler);
        return;
    }
    if (m_fuerVorgabe) {
        QSettings s;
        s.setValue(QLatin1String(kVorgabe), m_ladeversion);
        s.setValue(QLatin1String(kVorgabeBis), QDateTime::currentDateTimeUtc().addDays(kVorgabeTage));
        s.setValue(QLatin1String(kWieder), QVariantMap{{QStringLiteral("version"), m_ladeversion},
                                                       {QStringLiteral("zeit"), QDateTime::currentDateTimeUtc()},
                                                       {QStringLiteral("kennung"), m_ziel.kennung},
                                                       {QStringLiteral("name"), m_ziel.name},
                                                       {QStringLiteral("datum"), m_ziel.datum},
                                                       {QStringLiteral("adresse"), m_ziel.adresse},
                                                       {QStringLiteral("port"), m_ziel.port},
                                                       {QStringLiteral("fingerabdruck"), m_ziel.fingerabdruck},
                                                       {QStringLiteral("hauptrechner"), m_ziel.hauptrechner},
                                                       {QStringLiteral("hauptrechnerName"), m_ziel.hauptrechnerName}});
        s.sync();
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
    if (std::exchange(m_fuerVorgabe, false)) {
        verschiebeVorgabe();
        // Zum Installieren schon getrennt: mit der bisherigen Version weiter, wenn das geht.
        if (m_vereinbar && m_fenster->zeigtAuswahl() && m_fenster->netz()->betrieb()->modus() == Netzbetrieb::Modus::Aus)
            m_fenster->netz()->verbindeMit(m_ziel);
    }
    if (Systemmeldung::bestaetige(m_fenster, tr("Update nicht installiert"), fehler, tr("Download-Seite öffnen"), QMessageBox::Warning))
        QDesktopServices::openUrl(Updatedienst::downloadSeite());
}

// ---------------------------------------------------------------------------
// Vorgabe des Hauptrechners (ADR-34)
// ---------------------------------------------------------------------------

void UpdateAnbindung::vorgabe(const QString &version, bool vereinbar, bool schonVerbunden)
{
    static const bool selbsttest = QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"));
    if (selbsttest)
        return;
    const QString eigene = QApplication::applicationVersion();
    m_vorgabeTakt.stop();
    if (version == eigene) {
        m_vorgabe.clear();
        QSettings s;
        s.setValue(QLatin1String(kVorgabe), eigene);
        s.setValue(QLatin1String(kVorgabeBis), QDateTime::currentDateTimeUtc().addDays(kVorgabeTage));
        return;
    }
    m_vorgabe = version;
    m_vereinbar = vereinbar;
    m_schonVerbunden = schonVerbunden;
    m_ziel = m_fenster->netz()->betrieb()->ziel();
    if (vereinbar && version == m_verschoben) {
        verschiebeVorgabe();
        return;
    }
    m_vorgabeTakt.start(0); // nicht mitten in der Anmeldung
}

// Besteht die Abweichung noch? Der Benutzer kann sich inzwischen getrennt haben.
bool UpdateAnbindung::vorgabeGilt() const
{
    if (m_vorgabe.isEmpty())
        return false;
    const Netzbetrieb *b = m_fenster->netz()->betrieb();
    return b->modus() == Netzbetrieb::Modus::Arbeitsplatz ? b->programmHauptrechner() == m_vorgabe
                                                         : !m_vereinbar && b->modus() == Netzbetrieb::Modus::Aus;
}

// Version eines Hauptrechners, die gerade zählt: Er ist im Netz zu sehen, oder dieser Rechner
// war in den letzten Tagen mit ihm verbunden. Sonst leer.
QString UpdateAnbindung::geltendeVersion() const
{
    const QList<Netzziel> gefunden = m_fenster->netz()->betrieb()->gefunden();
    for (const Netzziel &z : gefunden)
        if (vorgabeErlaubt(z.programm))
            return z.programm;
    const QSettings s;
    const QString v = s.value(QLatin1String(kVorgabe)).toString();
    return v == QApplication::applicationVersion() && s.value(QLatin1String(kVorgabeBis)).toDateTime() > QDateTime::currentDateTimeUtc() ? v : QString();
}

void UpdateAnbindung::verschiebeVorgabe()
{
    m_verschoben = m_vorgabe;
    m_fenster->statusBar()->showMessage(tr("Der Hauptrechner arbeitet mit Version %1, dieser Rechner mit Version %2. Angleichen: „Nach Updates suchen …“")
                                            .arg(m_vorgabe, QApplication::applicationVersion()),
                                        20000);
}

void UpdateAnbindung::frageVorgabe()
{
    if (!vorgabeGilt()) {
        m_vorgabe.clear();
        return;
    }
    if (m_fortschritt || m_holer.beschaeftigt() || QApplication::activeModalWidget()) {
        m_vorgabeTakt.start(kVorgabeWarten);
        return;
    }
    if (!vorgabeErlaubt(m_vorgabe)) {
        bieteVorgabe({Updateauskunft::Art::KeinPaket, {}, {}});
        return;
    }
    m_fragtVorgabe = true;
    m_holer.frageVersion(m_vorgabe);
}

// Was „Jetzt installieren“ tut oder warum es hier nur von Hand geht.
QString UpdateAnbindung::vorgabeHinweis(bool selbst, const QString &grund) const
{
    const QString eigene = QApplication::applicationVersion();
    QString text;
    if (selbst)
        text = neuereVersion(eigene, m_vorgabe)
                    ? tr("Damit alle Rechner gleich sind, wird hier die ältere Version %1 installiert. Tanzturnier startet neu und verbindet sich "
                         "wieder.").arg(m_vorgabe)
                    : tr("Damit alle Rechner gleich sind, wird hier Version %1 installiert. Tanzturnier startet neu und verbindet sich wieder.")
                          .arg(m_vorgabe);
    else
        text = grund + QStringLiteral("\n\n") + tr("Bitte Version %1 von Hand installieren.").arg(m_vorgabe);
    if (selbst && ziehtUm())
        text += QStringLiteral("\n\n") + umzugshinweis();
    return text;
}

// Drückt `los` nach kVonSelbst Sekunden; die Beschriftung zählt mit.
void UpdateAnbindung::zaehleHerunter(QMessageBox &box, QPushButton *los)
{
    auto *takt = new QTimer(&box);
    connect(takt, &QTimer::timeout, &box, [los, rest = kVonSelbst]() mutable {
        if (--rest <= 0)
            los->click();
        else
            los->setText(tr("Jetzt installieren (%1)").arg(rest));
    });
    los->setText(tr("Jetzt installieren (%1)").arg(kVonSelbst));
    takt->start(1000);
}

void UpdateAnbindung::bieteVorgabe(const Updateauskunft &a)
{
    if (!vorgabeGilt()) {
        m_vorgabe.clear();
        return;
    }
    if (QApplication::activeModalWidget()) {
        m_vorgabeTakt.start(kVorgabeWarten);
        return;
    }
    m_vorgabeTakt.stop();
    const bool vonHand = std::exchange(m_vonHand, false);
    const QString eigene = QApplication::applicationVersion(), titel = tr("Version des Hauptrechners");
    const QString rechner = m_ziel.hauptrechnerName.isEmpty() ? m_ziel.adresse : m_ziel.hauptrechnerName;
    QString text = tr("Der Hauptrechner „%1“ arbeitet mit Version %2, dieser Rechner mit Version %3.").arg(rechner, m_vorgabe, eigene);
    if (!m_vereinbar)
        text += QLatin1Char(' ') + tr("Diese beiden Versionen können nicht zusammenarbeiten.");
    if (a.art != Updateauskunft::Art::Neu) {
        if (m_vereinbar && !vonHand) {
            m_fenster->statusBar()->showMessage(text, 15000);
            if (vorgabeErlaubt(m_vorgabe))
                m_vorgabeTakt.start(kVorgabeErneut); // vielleicht lädt der Hauptrechner sie gerade
            return;
        }
        Systemmeldung::warning(m_fenster, titel,
                               text + QStringLiteral("\n\n")
                                   + tr("Version %1 ist für dieses System weder im lokalen Netz noch auf dem Download-Server zu bekommen. Bitte auf "
                                        "allen Rechnern dieselbe Version installieren.")
                                         .arg(m_vorgabe));
        return;
    }
    QString grund;
    const bool selbst = Updateinstallation::moeglich(&grund);
    text += QStringLiteral("\n\n") + vorgabeHinweis(selbst, grund);
    QMessageBox box(QMessageBox::Information, titel, text, QMessageBox::NoButton, m_fenster);
    QPushButton *los = box.addButton(selbst ? tr("Jetzt installieren") : tr("Paket herunterladen"), QMessageBox::AcceptRole);
    QPushButton *spaeter = box.addButton(m_vereinbar ? tr("Später") : tr("Abbrechen"), QMessageBox::RejectRole);
    box.setEscapeButton(spaeter);
    // Nachts sitzt niemand an den Arbeitsplätzen. War dieser Rechner schon verbunden und hält er
    // nichts in Arbeit, geht es deshalb nach einer Minute von selbst los.
    const Netzbetrieb *b = m_fenster->netz()->betrieb();
    if (selbst && !ziehtUm() && m_schonVerbunden && b->nichtUebertragen() == 0 && !b->haeltEtwas()) {
        box.setDefaultButton(spaeter); // ein Enter mitten in der Arbeit startet nichts
        zaehleHerunter(box, los);
        box.setOption(QMessageBox::Option::DontUseNativeDialog); // NSAlert zählt nicht mit
        box.setWindowTitle(titel);
        box.exec();
    } else {
        box.setDefaultButton(los);
        Systemmeldung::zeige(box, titel);
    }
    if (box.clickedButton() != los) {
        verschiebeVorgabe();
        return;
    }
    m_fuerVorgabe = selbst;
    if (!selbst)
        verschiebeVorgabe();
    lade(a.angebot, !selbst);
}

// Nach der Installation einer Vorgabe zurück zum Hauptrechner. Einen Kopplungscode fragt
// das Programm dabei neu ab: Er steht nirgends auf der Platte.
void UpdateAnbindung::verbindeWieder()
{
    QSettings s;
    const QVariantMap m = s.value(QLatin1String(kWieder)).toMap();
    s.remove(QLatin1String(kWieder));
    const qint64 alter = m.value(QStringLiteral("zeit")).toDateTime().secsTo(QDateTime::currentDateTimeUtc());
    if (m.isEmpty() || alter < 0 || alter > kWiederFrist)
        return;
    // Installation abgelehnt oder gescheitert: nicht gleich noch einmal, sonst liefe es unbeaufsichtigt im Kreis.
    if (const QString version = m.value(QStringLiteral("version")).toString(); version != QApplication::applicationVersion())
        m_verschoben = version;
    Netzziel z;
    z.kennung = m.value(QStringLiteral("kennung")).toString();
    z.name = m.value(QStringLiteral("name")).toString();
    z.datum = m.value(QStringLiteral("datum")).toString();
    z.adresse = m.value(QStringLiteral("adresse")).toString();
    z.port = quint16(m.value(QStringLiteral("port")).toUInt());
    z.fingerabdruck = m.value(QStringLiteral("fingerabdruck")).toString();
    z.hauptrechner = m.value(QStringLiteral("hauptrechner")).toString();
    z.hauptrechnerName = m.value(QStringLiteral("hauptrechnerName")).toString();
    QTimer::singleShot(0, this, [this, z] {
        if (m_fenster->zeigtAuswahl() && !QApplication::activeModalWidget())
            m_fenster->netz()->verbindeMit(z);
    });
}

} // namespace tz
