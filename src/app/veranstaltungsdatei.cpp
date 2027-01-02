#include "veranstaltungsdatei.h"

#include "anzeigenamen.h"
#include "daten/speicher.h"
#include "daten/sicherung.h"
#include "diagnose/flugschreiber.h"
#include "ordner.h"
#include "seiten.h"
#include "server/webserver.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTime>
#include <QTimer>

#include <utility>

namespace tz {

namespace {

constexpr int kSpeicherVerzoegerung = 1000; // ms nach der letzten Änderung
constexpr int kSpeicherHoechstens = 2000;   // danach schiebt eine weitere Änderung das Speichern nicht mehr auf

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Veranstaltungsdatei::Veranstaltungsdatei(const Fensterzugang &fenster) : QObject(fenster.fenster), m_f(fenster), m_anzeige(new QLabel), m_takt(new QTimer(this))
{
    // Automatisch speichern, entprellt.
    m_takt->setSingleShot(true);
    m_takt->setInterval(kSpeicherVerzoegerung);
    connect(m_takt, &QTimer::timeout, this, &Veranstaltungsdatei::automatischSpeichern);
}

void Veranstaltungsdatei::vermerkeAenderung()
{
    m_geaendert = true;
    if (m_pfad.isEmpty())
        return;
    if (!m_takt->isActive() || !m_offenSeit.isValid())
        m_offenSeit.start();
    // Wer zügig tippt, darf das Speichern nicht immer weiter hinausschieben.
    if (!m_takt->isActive() || m_offenSeit.elapsed() < kSpeicherHoechstens)
        m_takt->start();
}

bool Veranstaltungsdatei::taktLaeuft() const
{
    return m_takt->isActive();
}

void Veranstaltungsdatei::automatischSpeichern()
{
    if (!m_pfad.isEmpty() && m_geaendert)
        speichereJetzt();
}

bool Veranstaltungsdatei::speichereJetzt(QString *meldung)
{
    m_takt->stop();
    if (m_pfad.isEmpty())
        return false;
    if (m_f.v.kennung.empty()) // Mehrplatz: alte Datei oder Import bekommt jetzt eine Kennung
        m_f.v.kennung = ordner::neueVeranstaltungskennung().toStdString();
    // Sonst wäre eine eben gemachte Änderung nach dem Schließen ohne Namen im Protokoll.
    m_f.kontext.server->digi().pruefeHandaenderungen(m_f.v, anmeldename());
    QString f;
    const Dateivergleich datei = vergleicheDatei(m_dateistand, m_pfad, &f);
    QByteArray geschrieben;
    if (datei == Dateivergleich::Fremd) {
        f = Texte::tr("Ein anderes Programm oder ein anderer Rechner hat die Datei inzwischen geändert.");
        meldeFremdeAenderung(f);
    } else if (datei == Dateivergleich::Unlesbar || !speichere(m_f.v, m_pfad, &f, &geschrieben)) {
        meldeSpeicherfehler(f);
    }
    if (geschrieben.isEmpty()) {
        if (meldung)
            *meldung = f;
        return false;
    }
    m_dateistand = dateistandNach(m_pfad, geschrieben);
    m_fremdGemeldet = false;
    if (m_fremdBox)
        m_fremdBox->close();
    m_f.kontext.server->digi().setzeAblage(m_pfad, true); // R4: erstes Speichern / „Speichern unter“: Digi-Zustand zieht mit
    m_geaendert = false;
    if (m_fehlerGemeldet || m_anzeige->objectName() == QStringLiteral("speicherfehler"))
        m_f.melde({}, 0);
    m_fehlerGemeldet = false;
    m_anzeige->setObjectName(QString());
    setzeTextrolle(m_anzeige, Farbrolle::Keine);
    m_anzeige->setText(Texte::tr("Gespeichert %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))));
    m_anzeige->setToolTip(QDir::toNativeSeparators(m_pfad));
    emit standGewechselt();
    return true;
}

// Ausdrücklich gespeichert: auch die Frage nach einer fremden Änderung noch einmal stellen.
bool Veranstaltungsdatei::speichern()
{
    m_fremdGemeldet = !m_fremdBox.isNull();
    if (!speichereJetzt())
        return false;
    m_f.melde(Texte::tr("Gespeichert: %1").arg(QDir::toNativeSeparators(m_pfad)), 4000);
    return true;
}

bool Veranstaltungsdatei::istOffen(const QString &pfad) const { return m_sperre && !m_pfad.isEmpty() && m_sperre->gehoertZu(pfad); }

bool Veranstaltungsdatei::sperreZiel(const QString &pfad, std::unique_ptr<Dateisperre> &neue, QString *meldung)
{
    if (!istOffen(pfad))
        return sperre(pfad, neue, meldung);
    // dieselbe Datei: einen fremden Stand darin vorher sichern
    if (vergleicheDatei(m_dateistand, m_pfad) == Dateivergleich::Fremd && !ueberschreibeFremdes())
        return false;
    neue = std::move(m_sperre);
    return true;
}

void Veranstaltungsdatei::zieheUm(const QString &pfad, std::unique_ptr<Dateisperre> neue)
{
    loese();
    m_sperre = std::move(neue);
    m_pfad = pfad;
}

void Veranstaltungsdatei::uebernimm(const QString &pfad, std::unique_ptr<Dateisperre> neue, const Dateistand &stand)
{
    if (neue) {
        loese();
        m_sperre = std::move(neue);
    }
    m_pfad = QFileInfo(pfad).absoluteFilePath();
    m_dateistand = stand;
    m_fremdGemeldet = false;
    if (m_fremdBox)
        m_fremdBox->close();
    m_geaendert = false;
}

void Veranstaltungsdatei::zeigeGeoeffnet(bool geaendert)
{
    m_geaendert = geaendert;
    m_anzeige->setObjectName(QString());
    zeigeHinweis(Texte::tr("Geöffnet"));
    m_anzeige->setToolTip(QDir::toNativeSeparators(m_pfad));
    m_fehlerGemeldet = false;
}

void Veranstaltungsdatei::zeigeHinweis(const QString &text)
{
    m_anzeige->setText(text);
    setzeTextrolle(m_anzeige, Farbrolle::Keine);
}

void Veranstaltungsdatei::verwirf()
{
    m_takt->stop();
    loese();
    m_geaendert = false;
}

void Veranstaltungsdatei::liesStandNeu()
{
    m_takt->stop();
    m_dateistand = dateistand(m_pfad);
}

QString Veranstaltungsdatei::hindernis()
{
    QString f;
    return vergleicheDatei(m_dateistand, m_pfad, &f) == Dateivergleich::Fremd ? Texte::tr("Ein anderes Programm oder ein anderer Rechner hat die Datei inzwischen geändert.") : f;
}

bool Veranstaltungsdatei::ueberschreibeFremdes(QString *meldung)
{
    if (m_pfad.isEmpty())
        return false;
    if (QFileInfo::exists(m_pfad)) {
        const Sicherungsergebnis r = sichereDateistand(m_pfad, Sicherungsanlass::VorUeberschreiben, Sicherungseinstellungen::laden());
        if (!r.ok) {
            meldeSpeicherfehler(kernText(r.fehler));
            if (meldung)
                *meldung = kernText(r.fehler);
            return false;
        }
    }
    m_dateistand = {};
    return speichereJetzt(meldung);
}

bool Veranstaltungsdatei::sperre(const QString &pfad, std::unique_ptr<Dateisperre> &neue, QString *meldung)
{
    neue = std::make_unique<Dateisperre>();
    auto ergebnis = neue->nimm(pfad);
    if (ergebnis == Dateisperre::Ergebnis::AndererRechner) {
        const QString titel = Texte::tr("Auf anderem Rechner geöffnet");
        const QString text = Texte::tr("„%1“ ist auf dem Rechner „%2“ geöffnet oder wurde dort nicht richtig beendet.\n\nArbeiten zwei Rechner zugleich "
                                "an derselben Datei, gehen Eingaben verloren. Trotzdem öffnen?")
                                 .arg(QFileInfo(pfad).fileName(), neue->rechner());
        const bool trotzdem = m_sperrfrage ? m_sperrfrage(titel, text)
                                           : Systemmeldung::warning(m_f.fenster, titel, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                                                 == QMessageBox::Yes;
        if (!trotzdem) {
            if (meldung)
                *meldung = Texte::tr("Die Veranstaltung ist auf dem Rechner „%1“ geöffnet.").arg(neue->rechner());
            return false;
        }
        ergebnis = neue->nimm(pfad, true);
    }
    Flugschreiber::vermerke(QStringLiteral("Dateisperre %1: %2").arg(pfad).arg(static_cast<int>(ergebnis)));
    if (ergebnis != Dateisperre::Ergebnis::HierOffen)
        return true; // auch ohne Sperre (schreibgeschützter Ordner)
    if (meldung)
        *meldung = Texte::tr("„%1“ ist schon in einem anderen Fenster des Turnierprogramms geöffnet. Bitte dort weiterarbeiten oder die Veranstaltung "
                      "dort zuerst schließen.")
                       .arg(QFileInfo(pfad).fileName());
    return false;
}

void Veranstaltungsdatei::loese()
{
    m_pfad.clear();
    m_sperre.reset();
    m_dateistand = {};
    m_fremdGemeldet = false;
    if (m_fremdBox)
        m_fremdBox->close();
}

bool Veranstaltungsdatei::schliesse()
{
    const bool ok = m_pfad.isEmpty() || !m_geaendert || speichereJetzt();
    m_takt->stop();
    loese();
    m_geaendert = false;
    emit standGewechselt();
    return ok;
}

bool Veranstaltungsdatei::frageVerwerfen()
{
    if (!m_geaendert)
        return true;
    const auto antwort = Systemmeldung::question(m_f.fenster, Texte::tr("Ungespeicherte Änderungen"),
                                               Texte::tr("Die Veranstaltung ist in keiner Datei gespeichert. Änderungen "
                                                  "verwerfen?"));
    return antwort == QMessageBox::Yes;
}

// Vor dem Verlassen der Veranstaltung: Anstehendes speichern; false, wenn der Nutzer bleiben will.
bool Veranstaltungsdatei::darfSchliessen()
{
    m_takt->stop();
    if (m_pfad.isEmpty())
        return frageVerwerfen();
    if (!m_geaendert)
        return true;
    QString meldung;
    if (speichereJetzt(&meldung))
        return true;
    return Systemmeldung::warning(m_f.fenster, Texte::tr("Speichern fehlgeschlagen"),
                                Texte::tr("Die letzten Änderungen konnten nicht gespeichert werden:\n\n%1\n\nTrotzdem "
                                   "schließen? Die Änderungen gehen dann verloren.")
                                    .arg(meldung),
                                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
           == QMessageBox::Yes;
}

void Veranstaltungsdatei::zeigeNichtGespeichert(const QString &meldung)
{
    Flugschreiber::vermerke(QStringLiteral("FEHLER Speichern %1: %2").arg(m_pfad, meldung));
    m_anzeige->setObjectName(QStringLiteral("speicherfehler"));
    setzeTextrolle(m_anzeige, Farbrolle::Fehler, true);
    m_anzeige->setText(Texte::tr("Nicht gespeichert!"));
    m_anzeige->setToolTip(meldung);
    m_f.melde(Texte::tr("Speichern fehlgeschlagen: %1").arg(meldung), 10000);
}

QString Veranstaltungsdatei::speicherfehler() const
{
    return m_anzeige->objectName() == QStringLiteral("speicherfehler") ? (m_anzeige->toolTip().isEmpty() ? m_anzeige->text() : m_anzeige->toolTip()) : QString();
}

void Veranstaltungsdatei::meldeFremdeAenderung(const QString &meldung)
{
    zeigeNichtGespeichert(meldung);
    if (m_fremdGemeldet)
        return;
    m_fremdGemeldet = true;
    // Nicht modal, wie beim Speicherfehler: Der Turnierbetrieb geht weiter, Sicherungen entstehen weiterhin.
    auto *box = new QMessageBox(QMessageBox::Warning, Texte::tr("Datei von anderer Seite geändert"),
                                Texte::tr("„%1“ wurde um %2 von einem anderen Programm oder Rechner geändert. Damit dort nichts verloren geht, speichert "
                                   "dieses Fenster nicht mehr darüber.\n\n„Speichern unter …“ legt den hier gezeigten Stand als eigene "
                                   "Veranstaltung ab. „Überschreiben“ ersetzt den fremden Stand; er wird vorher als Sicherung abgelegt.")
                                    .arg(QDir::toNativeSeparators(m_pfad),
                                         QLocale().toString(QFileInfo(m_pfad).lastModified().time(), QLocale::ShortFormat)),
                                QMessageBox::NoButton, m_f.fenster);
    QPushButton *unter = box->addButton(Texte::tr("Speichern unter …"), QMessageBox::AcceptRole);
    QPushButton *ueber = box->addButton(Texte::tr("Überschreiben"), QMessageBox::DestructiveRole);
    QPushButton *spaeter = box->addButton(Texte::tr("Später"), QMessageBox::RejectRole);
    unter->setObjectName(QStringLiteral("fremdSpeichernUnter"));
    ueber->setObjectName(QStringLiteral("fremdUeberschreiben"));
    box->setDefaultButton(unter);
    box->setEscapeButton(spaeter);
    box->setObjectName(QStringLiteral("fremdeAenderung"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    // Erst nach dem Schließen: speichernUnter() öffnet einen eigenen Dialog.
    connect(unter, &QPushButton::clicked, this, &Veranstaltungsdatei::speichernUnterGewuenscht, Qt::QueuedConnection);
    connect(ueber, &QPushButton::clicked, this, [this] { ueberschreibeFremdes(); }, Qt::QueuedConnection);
    m_fremdBox = box;
    box->show();
}

void Veranstaltungsdatei::meldeSpeicherfehler(const QString &meldung)
{
    zeigeNichtGespeichert(meldung);
    if (m_fehlerGemeldet)
        return;
    m_fehlerGemeldet = true;
    // Nicht modal: die Arbeit geht weiter, der nächste Versuch folgt mit der nächsten Änderung.
    auto *box = new QMessageBox(QMessageBox::Warning, Texte::tr("Speichern fehlgeschlagen"),
                                Texte::tr("Die Veranstaltung konnte nicht in „%1“ gespeichert werden:\n\n%2\n\nDas Programm "
                                   "versucht es bei der nächsten Änderung erneut. Mit „Speichern unter …“ lässt sie "
                                   "sich an anderer Stelle sichern.")
                                    .arg(QDir::toNativeSeparators(m_pfad), meldung),
                                QMessageBox::Ok, m_f.fenster);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    box->show();
}

} // namespace tz
