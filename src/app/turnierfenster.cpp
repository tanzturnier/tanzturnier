#include "turnierfenster.h"

#include "anzeigenamen.h"
#include "systemfarben.h"
#include "digiseite.h"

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
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "netzdialoge.h"

namespace tz {

TurnierFenster::TurnierFenster(const Kontext &kontext, int turnierId, QWidget *eltern)
    : QWidget(eltern, Qt::Window)
    , m_k(kontext)
    , m_id(turnierId)
{
    setAttribute(Qt::WA_DeleteOnClose);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 10, 16, 12);
    // Änderungen dieses Fensters: eigener Stand sofort, die anderen über das Hauptfenster.
    m_k.geaendert = [this] {
        aktualisiereStand();
        if (m_netzbetrieb)
            m_netzbetrieb->turnierBearbeitet(m_id);
        emit geaendert(this);
    };
    // Turnierzustand als farbiges Feld mit Zeichen (design-system: Zustandsmodell,
    // „Status / Fortschritt 14 px, semibold“; Farbe trägt nie allein die Bedeutung).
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
    // Geführter Ablauf zuerst; die freien Seiten bleiben für Korrekturen.
    m_ablauf = new AblaufSeite(m_k, m_runden);
    for (QWidget *s : std::initializer_list<QWidget *>{m_ablauf, m_startliste, m_runden, m_ergebnis})
        s->layout()->setContentsMargins(4, 10, 4, 4);
    m_reiter->addTab(m_ablauf, tr("Ablauf"));
    m_reiter->addTab(m_startliste, tr("Startliste"));
    m_reiter->addTab(m_runden, tr("Runden"));
    m_reiter->addTab(m_ergebnis, tr("Ergebnis"));
    auto *digis = new DigiSeite(m_k, m_id);
    m_reiter->addTab(digis, tr("Digis"));
    connect(digis, &DigiSeite::zumAblauf, this, [this] { m_reiter->setCurrentWidget(m_ablauf); });
    // Kopfzeile über den Reitern: Stand links, „Drucken …“ rechts (Dialog mit diesem
    // Turnier und der gezeigten Runde). B18: nicht mehr in der Eckzone der Reiterleiste,
    // dort war das Zustandsfeld in der Höhe abgeschnitten.
    auto *ecke = new QWidget(this);
    auto *el = new QHBoxLayout(ecke);
    el->setContentsMargins(0, 0, 0, 4);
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
    // B6: Kopplung des Tablets der Turnierleitung auch hier, nicht nur im Reiter „Digis“
    // (wird auch bei Papierwertung gebraucht). Derselbe Dialog wie dort.
    m_tablet = new QPushButton(tr("Tablet koppeln …"), ecke);
    m_tablet->setObjectName(QStringLiteral("tabletKnopf"));
    m_tablet->setToolTip(tr("Tablet der Turnierleitung (Turnierleiter, Beisitzer) koppeln: Adresse und Kopplungscode anzeigen, "
                            "gekoppelte Geräte widerrufen"));
    m_tablet->setVisible(m_k.server != nullptr);
    el->addWidget(m_tablet);
    connect(m_tablet, &QPushButton::clicked, this, [this] {
        if (m_k.server)
            zeigeTabletDialog(*m_k.server, this);
    });
    m_drucken = new QPushButton(tr("Drucken …"), ecke);
    setzeDrucksymbol(m_drucken);
    m_drucken->setToolTip(tr("Listen dieses Turniers drucken (mit Vorschau)"));
    el->addWidget(m_drucken);
    layout->addWidget(ecke);
    connect(m_drucken, &QPushButton::clicked, this, [this] {
        if (m_k.druckDialog)
            m_k.druckDialog(turnierIndex(), m_reiter->currentWidget() == m_runden ? m_runden->aktuelleRunde() : -1);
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
    connect(m_netzbetrieb, &Netzbetrieb::sperreErgebnis, this, [this](int id, bool erteilt, const QString &inhaber) {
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
        if (erteilt) {
            m_sperrHinweis->clear();
            m_sperrHinweis->hide();
            m_sperrErneut->hide();
        } else {
            zeigeNurAnsicht(inhaber.isEmpty() ? tr("Nur Ansicht: Der Hauptrechner hat das Bearbeiten an diesem Rechner nicht freigegeben.")
                                              : tr("Nur Ansicht: Turnier wird an Rechner „%1“ bearbeitet.").arg(inhaber));
        }
        aktualisiereStand();
    });
    connect(m_netzbetrieb, &Netzbetrieb::sperrenGeaendert, this, [this] {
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
    });
    connect(m_netzbetrieb, &Netzbetrieb::sperreVerloren, this, [this](int id, const QString &grund, const QString &) {
        if (id != m_id || m_schliesst)
            return;
        m_anfrageOffen = m_hatte = false;
        setzeBearbeiten(false, m_netzbetrieb->sperreBei(m_id));
        zeigeNurAnsicht(tr("Nur Ansicht – Bearbeiten an diesem Rechner nicht mehr möglich. %1").arg(kernText(grund)));
        m_sperrHinweis->setToolTip(grund);
        m_stand->setToolTip(grund);
        aktualisiereStand();
    });
    // Mit dem Bereitstellen beginnen alle Sperren neu: Fenster, die bearbeiten durften, melden sich wieder an, sonst stünden
    // sie auf „Nur Ansicht“. Wird nur ein fremd bearbeitetes Turnier frei, bleibt es beim Angebot „Bearbeiten übernehmen“:
    // Der andere Rechner will es vielleicht gleich wieder. Ohne Netz gibt es keinen anderen.
    connect(m_netzbetrieb, &Netzbetrieb::zustandGeaendert, this, [this] {
        if (m_schliesst || m_anfrageOffen)
            return;
        const auto modus = m_netzbetrieb->modus();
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
        if ((modus == Netzbetrieb::Modus::Aus && !m_bearbeiten)
            || (modus == Netzbetrieb::Modus::Hauptrechner && m_hatte && !m_netzbetrieb->haeltSperre(m_id)
                && m_netzbetrieb->sperreBei(m_id).isEmpty()))
            fordereAn();
    });
    setzeBearbeiten(false);
    fordereAn();
}

void TurnierFenster::fordereAn()
{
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
    setWindowTitle(veranstaltung.isEmpty() ? titel() : tr("%1 – %2").arg(titel(), veranstaltung));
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
    // Im Reiter „Ablauf“ stehen Runde und Paarzahl (bzw. die Anwesenden) in Überschrift und Statuskasten.
    // Der Zusatz zu „fertig“ steht auch dort: Darunter folgen noch offene Punkte.
    m_stand->setText(m_reiter->currentWidget() == m_ablauf && !st.endeOffen ? kern + sperre : m_standText);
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
    if (index >= 0 && index < m_reiter->count())
        m_reiter->setCurrentIndex(index);
}

void TurnierFenster::zeigeReiter()
{
    const int i = turnierIndex();
    if (i < 0)
        return;
    aktualisiereStand(); // Kurzstand nur außerhalb des Reiters „Ablauf“
    if (auto *s = dynamic_cast<Seite *>(m_reiter->currentWidget()))
        s->zeige(i);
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
        if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QComboBox *>(w)
            || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w))
            w->setEnabled(erlaubt);
    }
    // Das Druckangebot ist unabhängig von der Bearbeitungssperre.
    m_drucken->setEnabled(true);
    m_sperrErneut->setEnabled(!erlaubt);
    m_reiter->setEnabled(true);
    m_ablauf->setzeNurAnsicht(!erlaubt); // zuletzt: stellt auch „Weiter“ wieder nach dem Stand des Ablaufs
    if (const int i = turnierIndex(); erlaubt && i >= 0 && m_reiter->currentWidget() != m_ablauf)
        if (auto *s = dynamic_cast<Seite *>(m_reiter->currentWidget()))
            s->zeige(i); // welche Felder gelten, sagt der Stand des Turniers; die übrigen Reiter füllt der Wechsel
    if (erlaubt && m_fokusVorher) // beim Bereitstellen kurz gesperrt: Die Eingabemarke steht wieder, wo sie war
        std::exchange(m_fokusVorher, nullptr)->setFocus();
}

void TurnierFenster::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    // Zurück aus dem Hauptfenster (z. B. nach „Wertungsrichter zuteilen …“):
    // Statuskasten und Prüfung neu, ohne laufende Eingaben neu aufzubauen.
    if (e->type() == QEvent::ActivationChange && isActiveWindow() && m_reiter->currentWidget() == m_ablauf)
        m_ablauf->auffrischen();
}

void TurnierFenster::closeEvent(QCloseEvent *e)
{
    m_schliesst = true;
    if (m_netzbetrieb)
        m_netzbetrieb->sperreFreigeben(m_id);
    emit geschlossen(this);
    e->accept();
}

} // namespace tz
