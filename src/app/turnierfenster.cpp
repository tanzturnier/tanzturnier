#include "turnierfenster.h"

#include "anzeigenamen.h"
#include "gestaltung.h"
#include "systemfarben.h"
#include "digiseite.h"
#include "starterbezeichnung.h"

#include <QTimer>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCloseEvent>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QSignalBlocker>
#include <QTabBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "netzdialoge.h"
#include "kern/regelfassung.h"

namespace tz {

namespace {

constexpr int kErsteRunde = 2; // Reiter: Ablauf, Startliste, Runden …, Ergebnis, Digis

// Ein Rundenreiter: nimmt die RundenSeite auf, solange er gewählt ist; für eine
// geplante Runde steht hier nur, was noch fehlt.
QWidget *baueRundenreiter()
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    auto *hinweis = new QLabel(w);
    hinweis->setObjectName(QStringLiteral("rundeGeplant"));
    hinweis->setAlignment(Qt::AlignCenter);
    hinweis->setWordWrap(true);
    hinweis->hide();
    l->addWidget(hinweis);
    return w;
}

QString stationsstand(Turnierzustand z)
{
    switch (z) {
    case Turnierzustand::NichtBegonnen: return TurnierFenster::tr("noch offen");
    case Turnierzustand::Laeuft: return TurnierFenster::tr("aktuelle Runde");
    case Turnierzustand::Abgeschlossen: return TurnierFenster::tr("abgeschlossen");
    case Turnierzustand::Ausgefallen: return TurnierFenster::tr("ausgefallen");
    }
    return {};
}

} // namespace

// Kopfzeile über den Reitern: Stand links, „Drucken …“ rechts (Dialog mit diesem
// Turnier und der gezeigten Runde). B18: nicht mehr in der Eckzone der Reiterleiste,
// dort war das Zustandsfeld in der Höhe abgeschnitten.
QWidget *TurnierFenster::baueKopfzeile()
{
    auto *ecke = new QWidget(this);
    auto *el = new QHBoxLayout(ecke);
    el->setContentsMargins(0, 0, 0, abstand::kEng);
    el->addWidget(m_stand);
    m_sperrHinweis = new QLabel(ecke);
    m_sperrHinweis->setObjectName(QStringLiteral("sperrhinweis"));
    m_sperrHinweis->setWordWrap(true);
    setzeTextrolle(m_sperrHinweis, Farbrolle::Fehler, true);
    m_sperrHinweis->hide();
    el->addWidget(m_sperrHinweis, 1); // bricht erst um, wenn der Platz fehlt
    m_sperrErneut = new QPushButton(tr("Bearbeiten übernehmen"), ecke);
    m_sperrErneut->setObjectName(QStringLiteral("bearbeitenUebernehmen"));
    m_sperrErneut->setToolTip(tr("Erneut versuchen, dieses Turnier an diesem Rechner zur Bearbeitung zu übernehmen. "
                                 "Das gelingt nur, wenn es an keinem anderen Rechner geöffnet ist."));
    m_sperrErneut->hide();
    el->addWidget(m_sperrErneut);
    el->addStretch(1);
    m_digiKnopf = new QPushButton(tr("Digis einrichten …"), ecke);
    m_digiKnopf->setObjectName(QStringLiteral("digisEinrichten"));
    m_digiKnopf->setToolTip(tr("PINs freigeben, Geräte und das Tablet der Turnierleitung koppeln, Verbindung prüfen"));
    el->addWidget(m_digiKnopf);
    connect(m_digiKnopf, &QPushButton::clicked, this, [this] { m_digis->zeigeEinrichtung(turnierIndex()); });
    m_drucken = new QPushButton(tr("Drucken …"), ecke);
    setzeDrucksymbol(m_drucken);
    m_drucken->setToolTip(tr("Listen dieses Turniers drucken, mit Vorschau (Tastenkürzel %1P)").arg(strgPlus()));
    m_drucken->setShortcut(QKeySequence::Print); // das Kürzel im Menü gilt nur im Hauptfenster
    el->addWidget(m_drucken);
    return ecke;
}

TurnierFenster::TurnierFenster(const Kontext &kontext, int turnierId, QWidget *eltern)
    : QWidget(eltern, Qt::Window)
    , m_k(kontext)
    , m_id(turnierId)
{
    setAttribute(Qt::WA_DeleteOnClose);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
    // Änderungen dieses Fensters: eigener Stand sofort, die anderen über das Hauptfenster.
    m_k.geaendert = [this] {
        aktualisiereStand();
        if (m_netzbetrieb)
            m_netzbetrieb->turnierBearbeitet(m_id);
        emit geaendert(this);
    };
    // Turnierzustand als farbiges Feld mit Zeichen (design-system: Zustandsmodell,
    // Textstufe, halbfett; Farbe trägt nie allein die Bedeutung).
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("turnierstand"));
    m_stand->setAccessibleName(tr("Zustand des Turniers"));
    m_reiter = new QTabWidget(this);
#ifndef Q_OS_MACOS
    // macOS: ohne Dokumentmodus zeichnet der Stil die Reiter als mittiges Segment (Mac-üblich).
    m_reiter->setDocumentMode(true);
#endif
    m_startliste = new StartlisteSeite(m_k);
    m_runden = new RundenSeite(m_k);
    m_ergebnis = new ErgebnisSeite(m_k);
    // Von links nach rechts durch das Turnier: Startliste, Check-in, Runden, Ergebnis, Abschluss. Der geführte
    // Ablauf wandert mit; die freien Seiten bleiben für Korrekturen.
    m_ablauf = new AblaufSeite(m_k, m_runden);
    for (QWidget *s : std::initializer_list<QWidget *>{m_ablauf, m_startliste, m_runden, m_ergebnis})
        s->layout()->setContentsMargins(abstand::kEng, abstand::kMittel, abstand::kEng, abstand::kEng);
    m_checkinreiter = baueRundenreiter();
    m_checkinreiter->layout()->addWidget(m_ablauf);
    m_abschlussreiter = baueRundenreiter();
    m_reiter->addTab(m_startliste, tr("Startliste"));
    m_reiter->addTab(m_checkinreiter, tr("Check-in"));
    m_rundenreiter.push_back(baueRundenreiter());
    m_rundenreiter.front()->layout()->addWidget(m_runden);
    m_reiter->addTab(m_rundenreiter.front(), tr("Runden"));
    m_reiter->addTab(m_ergebnis, tr("Ergebnis"));
    m_reiter->addTab(m_abschlussreiter, tr("Abschluss"));
    m_digis = new DigiSeite(m_k, m_id);
    m_ablauf->setzeDigis(m_digis);
    connect(m_ablauf, &AblaufSeite::starterGewuenscht, this, [this] {
        m_reiter->setCurrentWidget(m_startliste);
        m_startliste->fuegeHinzu();
    });
    m_reiter->setUsesScrollButtons(true); // viele Runden: blättern statt das Fenster zu verbreitern
    connect(m_runden, &RundenSeite::rundeGewaehlt, this, &TurnierFenster::folgeRunde);
    layout->addWidget(baueKopfzeile());
    m_ohneVerbindung = new QLabel(this);
    m_ohneVerbindung->setObjectName(QStringLiteral("ohneVerbindung"));
    m_ohneVerbindung->setWordWrap(true);
    setzeTextrolle(m_ohneVerbindung, Farbrolle::Wartet, true);
    m_ohneVerbindung->hide();
    layout->addWidget(m_ohneVerbindung);
    connect(m_drucken, &QPushButton::clicked, this, [this] {
        if (!m_k.druckDialog)
            return;
        const int runde = rundenreiter();
        const bool angelegt = runde >= 0 && runde < static_cast<int>(m_stationen.size()) && m_stationen[static_cast<size_t>(runde)].rundenIndex >= 0;
        m_k.druckDialog(turnierIndex(), angelegt ? runde : -1);
    });
    layout->addWidget(m_reiter, 1);
    connect(m_sperrErneut, &QPushButton::clicked, this, [this] {
        if (!m_netzbetrieb || m_schliesst)
            return;
        m_sperrHinweis->setText(tr("Bearbeiten wird beim Hauptrechner angefragt …"));
        m_sperrErneut->setEnabled(false);
        fordereAn();
    });
    connect(m_reiter, &QTabWidget::currentChanged, this, &TurnierFenster::zeigeReiter);
    resize(1100, 760);
    aktualisiere();
    waehleReiter(0); // dort anfangen, wo das Turnier steht

    verbindeNetz();
}

// Ein Fenster ist zugleich der Bearbeitungsantrag. In einem Einzelplatz erteilt Netzbetrieb die Sperre sofort; ohne
// gestarteten Netzbetrieb bleibt das bisherige Einzelplatzverhalten erhalten.
void TurnierFenster::verbindeNetz()
{
    auto *anbindung = parentWidget() ? parentWidget()->findChild<NetzAnbindung *>() : nullptr;
    if (m_netzbetrieb || m_schliesst || !anbindung || !anbindung->hatBetrieb())
        return;
    m_netzbetrieb = anbindung->betrieb();
    // Arbeitsquelle setzt NetzAnbindung (Modell des Hauptfensters, lebt länger als das Fenster).
    connect(m_netzbetrieb, &Netzbetrieb::sperreErgebnis, this, &TurnierFenster::sperreBeantwortet);
    connect(m_netzbetrieb, &Netzbetrieb::freigabeWartet, this, [this](int id) {
        if (id != m_id || m_schliesst || !m_anfrageOffen)
            return;
        zeigeNurAnsicht(tr("Nur Ansicht: %1").arg(m_netzbetrieb->hindernis(m_id)));
        m_sperrErneut->setEnabled(false); // die Antwort kommt von selbst
    });
    connect(m_netzbetrieb, &Netzbetrieb::uebertragungGeaendert, this, &TurnierFenster::zeigeVerbindung);
    connect(m_netzbetrieb, &Netzbetrieb::sperrenGeaendert, this, &TurnierFenster::sperrenGeaendert);
    connect(m_netzbetrieb, &Netzbetrieb::sperreVerloren, this, &TurnierFenster::sperreVerloren);
    connect(m_netzbetrieb, &Netzbetrieb::zustandGeaendert, this, &TurnierFenster::netzGeaendert);
    setzeBearbeiten(false);
    fordereAn();
}

void TurnierFenster::sperreBeantwortet(int id, bool erteilt, const QString &inhaber)
{
    if (id != m_id || m_schliesst)
        return;
    m_anfrageOffen = false;
    if (erteilt && std::exchange(m_nurWeilAus, false)) {
        // Vorher „Nur Ansicht“, frei nur, weil das Netz aus ist. Wird gleich neu bereitgestellt (neuer Kopplungscode),
        // gehört das Turnier wieder dem anderen Rechner; bleibt es aus, wird hier weitergearbeitet.
        QTimer::singleShot(10000, this, [this] {
            m_hatte |= !m_schliesst && m_bearbeiten && m_netzbetrieb->modus() == Netzbetrieb::Modus::Aus;
        });
    } else {
        m_hatte = erteilt;
    }
    setzeBearbeiten(erteilt, erteilt ? QString() : inhaber);
    m_wartetAufNetz = !erteilt && inhaber.isEmpty() && amArbeitsplatz() && !m_netzbetrieb->kannBuchen();
    const QString hindernis = m_netzbetrieb->hindernis(m_id);
    if (erteilt) {
        m_sperrHinweis->clear();
        m_sperrHinweis->hide();
        m_sperrErneut->hide();
    } else if (!inhaber.isEmpty()) {
        zeigeNurAnsicht(tr("Nur Ansicht: Turnier wird an Rechner „%1“ bearbeitet.").arg(inhaber));
    } else {
        zeigeNurAnsicht(hindernis.isEmpty() ? tr("Nur Ansicht: Der Hauptrechner hat das Bearbeiten an diesem Rechner nicht freigegeben.")
                                            : tr("Nur Ansicht: %1").arg(hindernis));
    }
    zeigeVerbindung();
    aktualisiereStand();
}

void TurnierFenster::sperrenGeaendert()
{
    if (m_schliesst || m_anfrageOffen || m_netzbetrieb->haeltSperre(m_id))
        return;
    const QString vorher = m_sperrInhaber, jetzt = m_netzbetrieb->sperreBei(m_id);
    setzeBearbeiten(false, jetzt);
    if (!jetzt.isEmpty())
        zeigeNurAnsicht(tr("Nur Ansicht: Turnier wird an Rechner „%1“ bearbeitet.").arg(jetzt));
    else if (!vorher.isEmpty() || !m_sperrHinweis->isVisibleTo(this))
        zeigeNurAnsicht(tr("Nur Ansicht: Das Turnier ist jetzt frei und lässt sich hier übernehmen."));
    else
        m_sperrErneut->setEnabled(true);
    aktualisiereStand();
}

void TurnierFenster::sperreVerloren(int id, const QString &grund)
{
    if (id != m_id || m_schliesst)
        return;
    // Nicht diese Sperre, sondern die ganze Teilnahme ist zu Ende: nach dem nächsten Verbinden neu anfordern.
    m_wartetAufNetz |= amArbeitsplatz() && m_netzbetrieb->modus() != Netzbetrieb::Modus::Arbeitsplatz && (m_hatte || m_anfrageOffen);
    m_anfrageOffen = m_hatte = false;
    setzeBearbeiten(false, m_netzbetrieb->sperreBei(m_id));
    zeigeNurAnsicht(tr("Nur Ansicht – Bearbeiten an diesem Rechner nicht mehr möglich. %1").arg(kernText(grund)));
    m_sperrHinweis->setToolTip(grund);
    m_stand->setToolTip(grund);
    zeigeVerbindung();
    aktualisiereStand();
}

// Mit dem Bereitstellen beginnen alle Sperren neu: Fenster, die bearbeiten durften, melden sich wieder an, sonst stünden
// sie auf „Nur Ansicht“. Wird nur ein fremd bearbeitetes Turnier frei, bleibt es beim Angebot „Bearbeiten übernehmen“:
// Der andere Rechner will es vielleicht gleich wieder. Ohne Netz gibt es keinen anderen.
void TurnierFenster::netzGeaendert()
{
    if (m_schliesst)
        return;
    if (amArbeitsplatz()) {
        netzGeaendertAmArbeitsplatz();
        return;
    }
    if (m_anfrageOffen)
        return;
    const auto modus = m_netzbetrieb->modus();
    if (m_netzbetrieb->abgeloest()) { // nach „Bereitstellung beenden“ meldet sich das Fenster unten wieder an
        if (m_bearbeiten)
            fordereAn(); // nur Ansicht, mit Grund
        m_hatte = false;
        return;
    }
    if (modus == Netzbetrieb::Modus::Hauptrechner && m_bearbeiten && !m_hatte && !m_netzbetrieb->haeltSperre(m_id)) {
        // War nur frei, weil das Netz kurz aus war: ohne Sperre wird am Hauptrechner nichts geändert.
        const QString inhaber = m_netzbetrieb->sperreBei(m_id);
        setzeBearbeiten(false, inhaber);
        zeigeNurAnsicht(inhaber.isEmpty() ? tr("Nur Ansicht: Das Turnier ist jetzt frei und lässt sich hier übernehmen.")
                                          : tr("Nur Ansicht: Turnier wird an Rechner „%1“ bearbeitet.").arg(inhaber));
        aktualisiereStand();
        return;
    }
    m_nurWeilAus = modus == Netzbetrieb::Modus::Aus && !m_bearbeiten && !m_hatte;
    const bool verloren = modus == Netzbetrieb::Modus::Hauptrechner && m_hatte && !m_netzbetrieb->haeltSperre(m_id)
                          && m_netzbetrieb->sperreBei(m_id).isEmpty();
    if (verloren || (modus == Netzbetrieb::Modus::Aus && !m_bearbeiten))
        fordereAn();
}

// Eine gehaltene Sperre übersteht die Unterbrechung, dann wird weitergewertet. Ist die Teilnahme ganz
// beendet (neue Adresse des Hauptrechners, Ablehnung), fordert das Fenster nach dem Verbinden neu an.
void TurnierFenster::netzGeaendertAmArbeitsplatz()
{
    if (m_netzbetrieb->modus() != Netzbetrieb::Modus::Arbeitsplatz) {
        m_wartetAufNetz |= m_hatte || m_anfrageOffen;
        m_hatte = m_anfrageOffen = false;
        setzeBearbeiten(false);
        zeigeNurAnsicht(tr("Nur Ansicht: Dieser Rechner ist nicht mit dem Hauptrechner verbunden."));
    } else if (m_wartetAufNetz && !m_anfrageOffen && m_netzbetrieb->kannBuchen()) {
        m_wartetAufNetz = false;
        fordereAn();
    }
    zeigeVerbindung();
}

void TurnierFenster::zeigeVerbindung()
{
    const bool getrennt = m_netzbetrieb && !m_schliesst && m_bearbeiten && amArbeitsplatz() && !m_netzbetrieb->kannBuchen();
    if (getrennt)
        m_ohneVerbindung->setText(tr("Ohne Verbindung zum Hauptrechner. Sie können hier weiterarbeiten; übertragen wird, sobald die "
                                     "Verbindung steht. Noch nicht übertragene Änderungen: %1").arg(m_netzbetrieb->offeneAenderungen(m_id))
                                  + (m_netzbetrieb->ungesichert(m_id)
                                         ? QLatin1Char('\n') + tr("⚠ Nicht gesichert: Die Eingaben lassen sich an diesem Rechner nicht speichern (Platte voll oder Ordner "
                                                                  "gesperrt). Bitte das Programm nicht beenden, bis die Verbindung wieder steht.")
                                         : QString()));
    m_ohneVerbindung->setVisible(getrennt);
}

void TurnierFenster::fordereAn()
{
    // Ohne Teilnahme gälte der Rechner als Einzelplatz; hier steht aber nur eine Kopie.
    if (amArbeitsplatz() && m_netzbetrieb->modus() != Netzbetrieb::Modus::Arbeitsplatz) {
        m_wartetAufNetz = true;
        zeigeNurAnsicht(tr("Nur Ansicht: Dieser Rechner ist nicht mit dem Hauptrechner verbunden."));
        return;
    }
    if (m_netzbetrieb->abgeloest()) {
        setzeBearbeiten(false);
        zeigeNurAnsicht(tr("Nur Ansicht: Ein anderer Rechner ist jetzt Hauptrechner."));
        return;
    }
    m_anfrageOffen = true; // die Antwort kann sofort kommen
    m_netzbetrieb->sperreAnfordern(m_id);
}

void TurnierFenster::zeigeNurAnsicht(const QString &text)
{
    m_sperrHinweis->setText(text);
    m_sperrHinweis->show();
    m_sperrErneut->show();
    m_sperrErneut->setEnabled(true);
}

int TurnierFenster::turnierIndex() const
{
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i)
        if (m_k.v->turniere[static_cast<size_t>(i)].id == m_id)
            return i;
    return -1;
}

QString TurnierFenster::titel() const
{
    const int i = turnierIndex();
    return i < 0 ? QString() : anzeigeTitelMitForm(*m_k.v, m_k.v->turniere[static_cast<size_t>(i)], i);
}

bool TurnierFenster::aktualisiere()
{
    const int i = turnierIndex();
    if (i < 0)
        return false;
    zeigeReiter(); // auch der Stand
    return true;
}

void TurnierFenster::aktualisiereStand()
{
    const int i = turnierIndex();
    if (i < 0)
        return;
    const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
    const QString veranstaltung = QString::fromStdString(m_k.v->titel);
    const QString name = titel() + titelzusatz(*m_k.v, i);
    setWindowTitle(veranstaltung.isEmpty() ? name : tr("%1 – %2").arg(name, veranstaltung));
    aktualisiereRundenreiter();
    const Turnierstand st = anzeigestand(*m_k.v, t);
    const QString zeichen = zustandsZeichen(st.zustand); // dieselben Zeichen wie Turnierliste und Druckdialog
    QString zustand;
    switch (st.zustand) {
    case Turnierzustand::NichtBegonnen: zustand = QStringLiteral("bereit"); break;
    case Turnierzustand::Laeuft: zustand = QStringLiteral("laeuft"); break;
    case Turnierzustand::Abgeschlossen: zustand = QStringLiteral("erledigt"); break;
    case Turnierzustand::Ausgefallen: zustand = QStringLiteral("ausgefallen"); break;
    }
    const QString kern = zeichen + QLatin1Char(' ') + kernText(tz::standText(st));
    const QString kurz = st.kurz.empty() ? QString() : QStringLiteral(" · ") + anzeigeKurzstand(st.kurz);
    QString sperre;
    if (m_sperrInhaber.isEmpty() && m_netzbetrieb && !m_netzbetrieb->haeltSperre(m_id))
        m_sperrInhaber = m_netzbetrieb->sperreBei(m_id);
    if (!m_sperrInhaber.isEmpty())
        sperre = tr(" · wird an Rechner „%1“ bearbeitet").arg(m_sperrInhaber);
    m_standText = kern + kurz + sperre;
    // Im geführten Ablauf stehen Runde und Paarzahl (bzw. die Anwesenden) in Überschrift und Statuszeile.
    // Der Zusatz zu „fertig“ steht auch dort: Darunter folgen noch offene Punkte.
    m_stand->setText(aktuelleSeite() == m_ablauf && !st.endeOffen && !st.gleichstandOffen ? kern + sperre : m_standText);
    if (m_stand->property("zustand").toString() != zustand) {
        m_stand->setProperty("zustand", zustand);
        m_stand->style()->unpolish(m_stand);
        m_stand->style()->polish(m_stand);
    }
}

QString TurnierFenster::standText() const
{
    return m_standText.trimmed();
}

void TurnierFenster::waehleReiter(int index)
{
    switch (index) {
    case 0:
        aktualisiereRundenreiter();
        m_reiter->setCurrentWidget(ablaufreiter());
        break;
    case 1: m_reiter->setCurrentWidget(m_startliste); break;
    case 2: zeigeRunde(m_runden->aktuelleRunde()); break;
    case 3: m_reiter->setCurrentWidget(m_ergebnis); break;
    }
}

void TurnierFenster::zeigeRunde(int runde)
{
    aktualisiereRundenreiter();
    const int angelegt = static_cast<int>(std::count_if(m_stationen.begin(), m_stationen.end(),
                                                        [](const Rundenstation &s) { return s.rundenIndex >= 0; }));
    if (runde < 0 || runde >= static_cast<int>(m_rundenreiter.size()))
        runde = m_ablaufrunde >= 0 ? m_ablaufrunde : std::max(0, angelegt - 1);
    m_reiter->setCurrentIndex(kErsteRunde + runde);
}

int TurnierFenster::rundenreiter() const
{
    const auto i = std::find(m_rundenreiter.begin(), m_rundenreiter.end(), m_reiter->currentWidget());
    return i == m_rundenreiter.end() ? -1 : static_cast<int>(i - m_rundenreiter.begin());
}

Seite *TurnierFenster::aktuelleSeite() const
{
    if (m_reiter->currentWidget() == ablaufreiter())
        return m_ablauf;
    const int runde = rundenreiter();
    if (runde < 0)
        return dynamic_cast<Seite *>(m_reiter->currentWidget());
    const bool geplant = runde < static_cast<int>(m_stationen.size()) && m_stationen[static_cast<size_t>(runde)].rundenIndex < 0;
    return geplant ? nullptr : m_runden;
}

QWidget *TurnierFenster::ablaufreiter() const
{
    if (m_ablaufrunde >= 0 && m_ablaufrunde < static_cast<int>(m_rundenreiter.size()))
        return m_rundenreiter[static_cast<size_t>(m_ablaufrunde)];
    const int i = turnierIndex();
    return i >= 0 && m_k.v->turniere[static_cast<size_t>(i)].ablauf.schritt > Ablaufschritt::Checkin ? m_abschlussreiter
                                                                                                    : m_checkinreiter;
}

void TurnierFenster::legeEin(QWidget *reiter, Seite *seite)
{
    if (auto *geplant = reiter->findChild<QLabel *>(QStringLiteral("rundeGeplant"), Qt::FindDirectChildrenOnly))
        geplant->setVisible(!seite);
    for (Seite *s : std::initializer_list<Seite *>{m_ablauf, m_runden}) {
        if (s == seite) {
            if (s->parentWidget() != reiter)
                reiter->layout()->addWidget(s);
            s->show();
        } else if (s->parentWidget() == reiter) {
            s->hide();
        }
    }
}

// Ein Reiter je Runde, mindestens einer; was auf einem wegfallenden Reiter liegt, zieht um.
void TurnierFenster::passeReiterzahlAn(size_t anzahl)
{
    const QSignalBlocker b(m_reiter);
    while (m_rundenreiter.size() < anzahl) {
        m_rundenreiter.push_back(baueRundenreiter());
        m_reiter->insertTab(kErsteRunde + static_cast<int>(m_rundenreiter.size()) - 1, m_rundenreiter.back(), QString());
    }
    while (m_rundenreiter.size() > anzahl) {
        QWidget *w = m_rundenreiter.back();
        if (m_ablauf->parentWidget() == w)
            m_checkinreiter->layout()->addWidget(m_ablauf);
        if (m_runden->parentWidget() == w) {
            m_rundenreiter.front()->layout()->addWidget(m_runden);
            m_runden->show();
        }
        m_rundenreiter.pop_back();
        m_reiter->removeTab(kErsteRunde + static_cast<int>(m_rundenreiter.size()));
        w->deleteLater();
    }
}

void TurnierFenster::beschrifteRundenreiter(const Turnier &t, size_t k, const QString &plan)
{
    const Rundenstation &s = m_stationen[k];
    const bool geplant = s.rundenIndex < 0;
    const QString name = geplant ? anzeigePlanrunde(*m_k.v, t.id, s.kennung, s.generalLook) : anzeigeRunde(*m_k.v, t, s.rundenIndex);
    const QString paare = starterText(*m_k.v, t, geplant ? tr("voraussichtlich %1 Paare") : tr("%1 Paare")).arg(s.paare);
    const int stelle = kErsteRunde + static_cast<int>(k);
    QString text = zustandsZeichen(s.zustand) + QLatin1Char(' ') + name;
    if (!geplant)
        text += QStringLiteral(" (%1)").arg(s.paare);
    if (m_reiter->tabText(stelle) != text) // sonst rechnet die Leiste bei jeder Eingabe neu
        m_reiter->setTabText(stelle, text);
    m_reiter->setTabToolTip(stelle, QStringLiteral("%1 · %2 · %3").arg(name, paare, stationsstand(s.zustand)));
    if (geplant)
        m_rundenreiter[k]->findChild<QLabel *>(QStringLiteral("rundeGeplant"))
            ->setText(tr("%1: noch nicht angelegt, %2.\n\nDie Runde entsteht, sobald die Runde davor ausgewertet ist.").arg(name, paare)
                      + QStringLiteral("\n\n") + plan);
}

// Je Runde ein Reiter mit Zeichen (wie Turnierliste) und Paarzahl. Geändert wird an Ort und
// Stelle: Der gewählte Reiter und die Eingabe darin bleiben stehen.
void TurnierFenster::aktualisiereRundenreiter()
{
    const int i = turnierIndex();
    if (i < 0)
        return;
    Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
    begrenzeSchritt(t); // wie AblaufSeite: ältere Dateien ohne Stand des Ablaufs machen an der letzten Runde weiter
    m_stationen = rundenstationen(*m_k.v, t);
    const size_t anzahl = std::max<size_t>(1, m_stationen.size());
    const int vorher = rundenreiter();
    // Der Ablauf im Reiter seiner Runde nimmt den Reiter mit, wenn er weiter- oder zurückgeht.
    const bool ablaufGezeigt = m_ablauf->parentWidget() == m_reiter->currentWidget() && !m_ablauf->isHidden();
    const bool inRunde = t.ablauf.zustand != Ablaufzustand::Abgeschlossen && t.ablauf.zustand != Ablaufzustand::Ausgefallen
                         && t.ablauf.schritt >= Ablaufschritt::Rundenermittlung
                         && t.ablauf.schritt <= Ablaufschritt::Endrundenergebnis && t.ablauf.runde >= 0
                         && t.ablauf.runde < static_cast<int>(t.runden.size());
    m_ablaufrunde = inRunde ? t.ablauf.runde : -1;
    passeReiterzahlAn(anzahl);
    if (vorher >= static_cast<int>(anzahl)) { // gewählte Runde gibt es nicht mehr
        const QSignalBlocker b(m_reiter);
        m_reiter->setCurrentIndex(kErsteRunde + static_cast<int>(anzahl) - 1);
    }
    if (m_stationen.empty()) {
        m_reiter->setTabText(kErsteRunde, tr("Runden"));
        m_reiter->setTabToolTip(kErsteRunde, QString());
    }
    const bool etwasGeplant = !m_stationen.empty() && m_stationen.back().rundenIndex < 0;
    const QString plan = etwasGeplant ? m_runden->planText(t) : QString();
    for (size_t k = 0; k < m_stationen.size(); ++k) {
        beschrifteRundenreiter(t, k, plan);
    }
    QWidget *ziel = ablaufreiter();
    const bool wandert = ablaufGezeigt && m_reiter->currentWidget() != ziel;
    {
        const QSignalBlocker b(m_reiter); // die Seite füllt sich selbst
        const int ci = m_reiter->indexOf(m_checkinreiter), ab = m_reiter->indexOf(m_abschlussreiter);
        const QString zeichen = zustandsZeichen(turnierstand(t).zustand) + QLatin1Char(' ');
        m_reiter->setTabText(ci, zeichen + tr("Check-in"));
        m_reiter->setTabText(ab, zeichen + tr("Abschluss"));
        // Erst zeigen, dann wechseln, dann verbergen: sonst wählt die Leiste selbst einen Nachbarn.
        for (QWidget *w : {m_checkinreiter, m_abschlussreiter})
            if (w == ziel)
                m_reiter->setTabVisible(m_reiter->indexOf(w), true);
        if (wandert) {
            m_reiter->setCurrentWidget(ziel);
            legeEin(ziel, m_ablauf);
            if (m_ablaufrunde >= 0)
                m_runden->zeigeRunde(i, m_ablaufrunde); // im Hintergrund, siehe zeigeReiter
        }
        for (QWidget *w : {m_checkinreiter, m_abschlussreiter})
            if (w != ziel)
                m_reiter->setTabVisible(m_reiter->indexOf(w), false);
    }
    if (!wandert && vorher >= static_cast<int>(anzahl))
        QTimer::singleShot(0, this, &TurnierFenster::zeigeReiter); // nicht mitten in der Änderung neu aufbauen
}

void TurnierFenster::folgeRunde(int runde)
{
    if (runde >= 0 && runde == m_ablaufrunde && rundenreiter() == runde && m_runden->parentWidget() == m_reiter->currentWidget() && !m_runden->isHidden()) {
        QTimer::singleShot(0, this, &TurnierFenster::zeigeReiter); // eben hier angelegt: Weiter geht es im Ablauf
        return;
    }
    if (const int gewaehlt = rundenreiter(); gewaehlt < 0 || gewaehlt == std::max(0, runde)
                                             || m_runden->parentWidget() != m_reiter->currentWidget() || m_runden->isHidden())
        return; // auch: Der Ablauf bedient die RundenSeite im Hintergrund
    aktualisiereRundenreiter();
    if (runde < 0 || runde >= static_cast<int>(m_rundenreiter.size()))
        return;
    const QSignalBlocker b(m_reiter); // die Seite baut sich gerade selbst auf
    QWidget *ziel = m_rundenreiter[static_cast<size_t>(runde)];
    m_reiter->setCurrentWidget(ziel);
    if (runde == m_ablaufrunde)
        QTimer::singleShot(0, this, &TurnierFenster::zeigeReiter); // dort arbeitet der Ablauf
    else
        legeEin(ziel, m_runden);
}

void TurnierFenster::zeigeReiter()
{
    const int i = turnierIndex();
    if (i < 0)
        return;
    aktualisiereStand(); // Kurzstand nur außerhalb des geführten Ablaufs
    Seite *s = aktuelleSeite();
    const int runde = rundenreiter();
    if (runde >= 0 || s == m_ablauf)
        legeEin(m_reiter->currentWidget(), s);
    if (s && s == m_runden)
        m_runden->zeigeRunde(i, runde);
    else if (s)
        s->zeige(i);
    if (runde >= 0 && s == m_ablauf)
        m_runden->zeigeRunde(i, runde); // der Ablauf bedient sie im Hintergrund (Auslosung eingeben, neu beginnen)
    if (!m_bearbeiten)
        setzeBearbeiten(false, m_sperrInhaber); // die Seite hat neue, bedienbare Felder angelegt
}

void TurnierFenster::setzeBearbeiten(bool erlaubt, const QString &inhaber)
{
    m_sperrInhaber = inhaber;
    if (erlaubt && m_bearbeiten)
        return; // war frei: Was der Stand des Turniers sperrt, bleibt gesperrt
    if (!erlaubt && m_bearbeiten)
        m_fokusVorher = focusWidget();
    m_bearbeiten = erlaubt;
    for (QWidget *w : findChildren<QWidget *>()) {
        if (auto *t = qobject_cast<QTableWidget *>(w)) {
            constexpr const char *kGemerkt = "eigeneBearbeitung"; // jede Tabelle hat ihre eigene Art zu tippen
            if (!erlaubt && !t->property(kGemerkt).isValid()) {
                t->setProperty(kGemerkt, static_cast<int>(t->editTriggers()));
                t->setEditTriggers(QAbstractItemView::NoEditTriggers);
            } else if (erlaubt && t->property(kGemerkt).isValid()) {
                t->setEditTriggers(QAbstractItemView::EditTriggers::fromInt(t->property(kGemerkt).toInt()));
                t->setProperty(kGemerkt, QVariant());
            }
        }
        if (qobject_cast<QTabBar *>(w->parentWidget()))
            continue; // Blättern in der Reiterleiste ändert nichts
        if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QComboBox *>(w)
            || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w))
            w->setEnabled(erlaubt);
    }
    // Das Druckangebot ist unabhängig von der Bearbeitungssperre.
    m_drucken->setEnabled(true);
    m_ablauf->druckeinstellungenKnopf()->setEnabled(true); // gehört zum Rechner, nicht zum Turnier
    m_digiKnopf->setEnabled(!amArbeitsplatz()); // öffnet nur; die Knöpfe darin sind gesperrt
    if (amArbeitsplatz())
        m_digiKnopf->setToolTip(tr("Digital gewertet wird am Hauptrechner. An diesem Rechner werden die Wertungen von Papier eingegeben."));
    m_sperrErneut->setEnabled(!erlaubt);
    m_reiter->setEnabled(true);
    m_ablauf->setzeNurAnsicht(!erlaubt); // zuletzt: stellt auch „Weiter“ wieder nach dem Stand des Ablaufs
    if (const int i = turnierIndex(); erlaubt && i >= 0 && aktuelleSeite() != m_ablauf)
        if (Seite *s = aktuelleSeite())
            s->zeige(i); // welche Felder gelten, sagt der Stand des Turniers; die übrigen Reiter füllt der Wechsel
    if (erlaubt && m_fokusVorher) // beim Bereitstellen kurz gesperrt: Die Eingabemarke steht wieder, wo sie war
        std::exchange(m_fokusVorher, nullptr)->setFocus();
}

void TurnierFenster::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    // Zurück aus dem Hauptfenster (z. B. nach „Wertungsrichter zuteilen …“):
    // Statuszeile und Prüfung neu, ohne laufende Eingaben neu aufzubauen.
    if (e->type() == QEvent::ActivationChange && isActiveWindow() && aktuelleSeite() == m_ablauf)
        m_ablauf->auffrischen();
}

void TurnierFenster::closeEvent(QCloseEvent *e)
{
    m_digis->einrichtung()->close(); // eigenes Fenster, bliebe sonst stehen
    m_schliesst = true;
    if (m_netzbetrieb)
        m_netzbetrieb->sperreFreigeben(m_id);
    emit geschlossen(this);
    e->accept();
}

} // namespace tz
