#include "checkin.h"
#include "tabellenaufbau.h"
#include "esvlizenzen.h"
#include "gestaltung.h"
#include "kopfband.h"
#include "systemfarben.h"
#include "uebersicht.h"

#include "anzeigenamen.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/nachtrag.h"
#include "kern/satz.h"

#include "druckoptionen.h"
#include "seiten.h"
#include "startnummerndialog.h"
#include "starterbezeichnung.h"

#include "daten/speicher.h"
#include "kern/stammdaten.h"
#include "kern/uebersicht.h"
#include "kern/startbuchpunkte.h"
#include "systemmeldung.h"
#include "umbruchzeile.h"

#include <QCheckBox>
#include <QDateTime>
#include <QFile>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <memory>
#include <set>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString zustandText(Anwesenheit a)
{
    switch (a) {
    case Anwesenheit::Offen: return QObject::tr("offen");
    case Anwesenheit::Anwesend: return QObject::tr("anwesend");
    case Anwesenheit::FehltEntschuldigt: return QObject::tr("fehlt entschuldigt");
    case Anwesenheit::FehltUnentschuldigt: return QObject::tr("fehlt unentschuldigt");
    }
    return {};
}

QString datumText(const std::string &iso)
{
    // "2026-12-19" → "19.12.2026"
    if (iso.size() >= 10)
        return qs(iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4));
    return qs(iso);
}

QTableWidgetItem *fest(const QString &t)
{
    auto *i = new QTableWidgetItem(t);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    return i;
}

std::string jetztVon(const Checkinuhr &uhr)
{
    if (uhr)
        return uhr();
    return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
}

std::string heuteVon(const Checkinuhr &uhr)
{
    return turnierdatum(QDateTime::fromString(QString::fromStdString(jetztVon(uhr)), Qt::ISODate)).toString(Qt::ISODate).toStdString();
}

// „anwesend 09:42“; leer ohne Zeitpunkt. Eine Sprechweise für Paare,
// Meldungen im Paar-Dialog und Wertungsrichter (UX-Prüfung B13).
QString seitText(const std::string &iso)
{
    const std::string u = uhrzeitAus(iso);
    return u.empty() ? QString() : QObject::tr("anwesend %1").arg(qs(u));
}

// Mitgelieferte Aufstiegstabelle (":/regelwerk/<datei>"), einmal geladen.
const Aufstiegstabelle *aufstiegstabelleAusRessource(const std::string &datei)
{
    static std::map<std::string, std::unique_ptr<Aufstiegstabelle>> geladen;
    if (const auto i = geladen.find(datei); i != geladen.end())
        return i->second.get();
    std::unique_ptr<Aufstiegstabelle> t;
    QFile f(QStringLiteral(":/regelwerk/") + qs(datei));
    if (f.open(QIODevice::ReadOnly)) {
        t = std::make_unique<Aufstiegstabelle>();
        if (!ladeAufstiegstabelle(f.readAll(), *t))
            t.reset();
    }
    return (geladen[datei] = std::move(t)).get();
}

QString fehlenText(int n) { return n == 1 ? QObject::tr("1 fehlt") : QObject::tr("%1 fehlen").arg(n); }

QString zahlOderStrich(int n) { return n >= 0 ? QString::number(n) : QStringLiteral("–"); }

QString wrZustandText(WrAnwesenheit z, const std::string &seit)
{
    switch (z) {
    case WrAnwesenheit::Anwesend: {
        const QString t = seitText(seit);
        return t.isEmpty() ? QObject::tr("anwesend") : t;
    }
    case WrAnwesenheit::Abgemeldet: return QObject::tr("abgemeldet");
    case WrAnwesenheit::Offen: break;
    }
    return QObject::tr("offen");
}

QString ids(const Starter &s)
{
    QStringList l;
    for (const std::string *id : {&s.partner.dtvId, &s.partnerin.dtvId, &s.partner.wdsfId, &s.partnerin.wdsfId, &s.paarId, &s.wdsfKennung})
        if (!id->empty())
            l << qs(*id);
    l.removeDuplicates();
    return l.join(QStringLiteral(", "));
}

} // namespace

namespace {

// Eine gestellte Buchung lässt sich nicht zurückholen: Dann heißt der Knopf nicht „Abbrechen“.
QString schliessenText(bool unterwegs)
{
    return unterwegs ? PaarCheckinDialog::tr("Fenster schließen") : PaarCheckinDialog::tr("Abbrechen");
}

} // namespace

// --- Buchung am Arbeitsplatz ----------------------------------------------------------

bool Checkinwarten::stelle(const Checkinweg &weg, Checkinbuchung b, std::function<bool()> sichtbar, QString *fehler)
{
    b.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    m_kennung = qs(b.kennung);
    m_bestaetigt = false;
    m_sichtbar = std::move(sichtbar);
    if (weg(b, fehler))
        return true;
    m_kennung.clear();
    return false;
}

bool Checkinwarten::ergebnis(const QString &kennung, bool gebucht, const QString &grund)
{
    if (kennung.isEmpty() || kennung != m_kennung)
        return false;
    if (!gebucht) {
        m_kennung.clear();
        emit abgelehnt(grund);
        return true;
    }
    m_bestaetigt = true;
    standNeu();
    if (wartet())
        QTimer::singleShot(kFristMs, this, [this, kennung] {
            if (kennung == m_kennung)
                schliesseAb();
        });
    return true;
}

void Checkinwarten::standNeu()
{
    if (wartet() && m_bestaetigt && m_sichtbar())
        schliesseAb();
}

void Checkinwarten::schliesseAb()
{
    m_kennung.clear();
    emit fertig();
}

// „Hauptgruppe D Standard, So. 20.12., 10:00“; der Tag nur bei mehreren Turniertagen.
static QString titelMitTermin(const Veranstaltung &v, int turnier)
{
    const Turnier &t = v.turniere[static_cast<size_t>(turnier)];
    QStringList l{anzeigeTitel(t, turnier)};
    if (!t.datum.empty() && turniertage(v).size() > 1)
        l << tagFilterText(t.datum);
    if (!t.uhrzeit.empty())
        l << qs(t.uhrzeit);
    return l.join(QStringLiteral(", "));
}

static QStringList bedenkenTexte(const Veranstaltung &v, int turnier, int starterId, Sonderstart art)
{
    QStringList l;
    for (const std::string &x : nachmeldeBedenken(v, turnier, starterId, art))
        l << kernText(x);
    return l;
}

// --- Dialog je Paar -------------------------------------------------------------------

PaarCheckinDialog::PaarCheckinDialog(Veranstaltung &v, const Checkinbereich &b, int starterId, QWidget *eltern, Checkinuhr uhr)
    : QDialog(eltern)
    , m_v(v)
    , m_entwurf(v)
    , m_bereich(b)
    , m_starter(starterId)
    , m_uhr(std::move(uhr))
{
    const Starter *s = findeStarter(v, starterId);
    if (s)
        m_buchBeimOeffnen = s->startbuch;
    setWindowTitle(tr("Check-in – %1").arg(s ? paarName(*s) : QString()));
    // Alles außer Meldung und Knöpfen rollt: Doppelstart, Startbuch und Startgeld zusammen sind höher als kleine Bildschirme.
    auto *inhalt = new QWidget;
    auto *l = new QVBoxLayout(inhalt);
    l->setContentsMargins(0, 0, 0, 0);
    auto *kopf = new QLabel(this);
    kopf->setTextFormat(Qt::RichText);
    if (s)
        kopf->setText(tr("<b>%1</b><br>%2%3")
                          .arg(paarName(*s).toHtmlEscaped(), qs(vereinOderNation(s->verein)).toHtmlEscaped(),
                               ids(*s).isEmpty() ? QString() : QStringLiteral(" · ") + ids(*s).toHtmlEscaped()));
    m_tabelle = new QTableWidget(this);
    m_tabelle->setColumnCount(4);
    m_tabelle->setHorizontalHeaderLabels({tr("Turnier"), tr("Nr."), tr("Zustand"), tr("Check-in")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tabelle->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    // Startbuch-Kontrolle (nur Anzeige; ausgeblendet ohne Startbuch-Bezug).
    m_startbuch = new QGroupBox(tr("Startbuch"), this);
    auto *sb = new QVBoxLayout(m_startbuch);
    m_startbuchTabelle = new QTableWidget(m_startbuch);
    m_startbuchTabelle->setColumnCount(6);
    m_startbuchTabelle->setHorizontalHeaderLabels(
        {tr("Disziplin"), tr("gemeldet"), tr("Klasse laut Buch"), tr("Punkte"), tr("Platzierungen"), tr("Aufstieg ab")});
    m_startbuchTabelle->verticalHeader()->hide();
    m_startbuchTabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_startbuchTabelle->setFocusPolicy(Qt::NoFocus);
    m_startbuchTabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_startbuchTabelle->horizontalHeader()->setStretchLastSection(true);
    m_startbuchHinweis = new QLabel(m_startbuch);
    m_startbuchHinweis->setObjectName(QStringLiteral("warnung"));
    m_startbuchHinweis->setWordWrap(true);
    m_startbuchQuelle = new QLabel(m_startbuch);
    m_startbuchQuelle->setWordWrap(true);
    sb->addWidget(m_startbuchTabelle);
    sb->addWidget(m_startbuchHinweis);
    sb->addWidget(m_startbuchQuelle);
    m_buchangaben = new QGroupBox(tr("Startbuch: Stand eintragen"), this);
    m_buchangaben->setObjectName(QStringLiteral("startbuchangaben"));
    auto *ba = new QVBoxLayout(m_buchangaben);
    m_buchfelder = new QWidget(m_buchangaben);
    m_buchHinweis = new QLabel(m_buchangaben);
    m_buchHinweis->setObjectName(QStringLiteral("warnung"));
    m_buchHinweis->setWordWrap(true);
    ba->addWidget(m_buchfelder);
    ba->addWidget(m_buchHinweis);
    m_esvAbgleich = new QPushButton(tr("Startbuch mit der &ESV abgleichen"), this);
    m_esvAbgleich->setToolTip(tr("Nachmelder: Klasse, Punkte und Platzierungen aus der Starterliste der ESV"));
    connect(m_esvAbgleich, &QPushButton::clicked, this, &PaarCheckinDialog::gleicheMitEsvAb);
    auto *alle = new QPushButton(tr("&In allen gelisteten Turnieren anwesend"), this);
    auto *nachZeile = new QHBoxLayout;
    m_nachTurnier = new QComboBox(this);
    auto *nach = new QPushButton(tr("&Nachmelden"), this);
    m_nachKnopf = nach;
    m_ruecknahme = new QPushButton(tr("Nachmeldung &zurücknehmen"), this);
    m_ruecknahme->setAutoDefault(false);
    connect(m_ruecknahme, &QPushButton::clicked, this, [this] {
        std::vector<int> zeilen; // gespeicherte Nachmeldungen
        for (int z = 0; z < static_cast<int>(m_zeilen.size()); ++z)
            if (const Checkinzeile &c = m_zeilen[static_cast<size_t>(z)];
                c.status == Meldestatus::Nachgemeldet && nachgemeldetZu(c.turnier) < 0 && !m_ruecknahmen.count(c.turnier))
                zeilen.push_back(z);
        int z = m_tabelle->currentRow();
        if (std::find(zeilen.begin(), zeilen.end(), z) == zeilen.end())
            z = zeilen.size() == 1 ? zeilen.front() : -1;
        if (z < 0) {
            m_meldung->setText(tr("Bitte zuerst in der Liste die Zeile der Nachmeldung wählen."));
            return;
        }
        const Checkinzeile &c = m_zeilen[static_cast<size_t>(z)];
        const std::string grund = nachmeldungRuecknahmeGesperrt(m_v, c.turnier, m_starter);
        const QString text = tr("Nachmeldung zu „%1“ zurücknehmen?").arg(anzeigeTitel(m_entwurf.turniere[static_cast<size_t>(c.turnier)], c.turnier));
        if (grund.empty() && !(m_frage ? m_frage(text) : Systemmeldung::question(this, tr("Nachmeldung zurücknehmen"), text) == QMessageBox::Yes))
            return;
        QString f;
        m_meldung->setText(nimmNachmeldungZurueck(z, &f) ? tr("Wird beim Speichern zurückgenommen.") : f);
    });
    nachZeile->addWidget(alle);
    nachZeile->addWidget(m_ruecknahme);
    nachZeile->addStretch();
    nachZeile->addWidget(new QLabel(tr("Nachmelden zu"), this));
    nachZeile->addWidget(m_nachTurnier, 1);
    m_sonderart = new QComboBox(this);
    for (Sonderstart art : {Sonderstart::Keine, Sonderstart::MittanzenderSieger, Sonderstart::Aufsteiger})
        m_sonderart->addItem(sonderstartName(art), static_cast<int>(art));
    m_sonderart->setToolTip(tr("Mittanzende Sieger und Aufsteiger sind als solche zu vermerken (TSO F I 6.6, C 16.3.4)"));
    nachZeile->addWidget(m_sonderart);
    connect(m_nachTurnier, &QComboBox::currentIndexChanged, this, &PaarCheckinDialog::zeigeSonderart);
    nachZeile->addWidget(nach);
    m_kopien = new QSpinBox(this);
    m_kopien->setRange(1, 9);
    m_kopien->setValue(1);
    auto *kz = new QHBoxLayout;
    kz->addWidget(new QLabel(tr("Ausdrucke je Startnummer"), this));
    kz->addWidget(m_kopien);
    kz->addStretch();
    m_meldung = new QLabel(this);
    m_meldung->setObjectName(QStringLiteral("warnung"));
    m_meldung->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(this);
    auto *drucken = knoepfe->addButton(tr("Speichern und Startnummer &drucken"), QDialogButtonBox::AcceptRole);
    setzeDrucksymbol(drucken);
    auto *nurSpeichern = knoepfe->addButton(tr("Nur &speichern"), QDialogButtonBox::ApplyRole);
    m_schliessen = knoepfe->addButton(QDialogButtonBox::Cancel);
    drucken->setDefault(true);
    l->addWidget(kopf);
    // Ohne Grund: Der steht nirgends und geht am Schalter niemanden etwas an.
    m_sperrhinweis = new QLabel(tr("Vorläufig gesperrt. Bitte zur Turnierleitung schicken und keine Startnummer ausgeben."), this);
    m_sperrhinweis->setWordWrap(true);
    setzeBandrolle(m_sperrhinweis, Farbrolle::Fehler, true, abstand::kKlein);
    const Starter *gesperrter = findeStarter(v, starterId);
    const bool gesperrt = gesperrter && gesperrter->gesperrt;
    m_sperrhinweis->setVisible(gesperrt);
    l->addWidget(m_sperrhinweis);
    if (gesperrt) { // Weder Eingabetaste noch Klick sollen eine Nummer drucken.
        drucken->setEnabled(false);
        drucken->setAutoDefault(false);
        nurSpeichern->setAutoDefault(false);
        m_schliessen->setDefault(true);
    }
    // Equality-Paar (TSO 2027 Anhang 8): Kennzeichen und Zulassungshinweise, keine Sperre.
    m_zulassungHinweis = new QLabel(this);
    m_zulassungHinweis->setObjectName(QStringLiteral("warnung"));
    m_zulassungHinweis->setWordWrap(true);
    m_zulassungHinweis->setVisible(false);
    l->addWidget(m_zulassungHinweis);
    l->addWidget(m_tabelle, 1);
    m_tabelle->setMinimumHeight(m_tabelle->horizontalHeader()->sizeHint().height() + 3 * m_tabelle->verticalHeader()->defaultSectionSize());
    l->addWidget(m_startbuch);
    l->addWidget(m_buchangaben);
    l->addWidget(m_esvAbgleich, 0, Qt::AlignLeft);
    m_startgeld = new StartgeldBereich(v, starterId, this);
    m_startgeld->setVisible(startgeldGenutzt(v));
    std::vector<int> gezeigte;
    for (int i : turniereImBereich(v, b))
        gezeigte.push_back(v.turniere[static_cast<size_t>(i)].id);
    m_startgeld->setzeArbeitsbereich(std::move(gezeigte));
    l->addWidget(m_startgeld);
    l->addLayout(nachZeile);
    m_nachGrund = new QLabel(this);
    m_nachGrund->setObjectName(QStringLiteral("hinweis"));
    m_nachGrund->setWordWrap(true);
    m_nachGrund->hide();
    l->addWidget(m_nachGrund);
    l->addLayout(kz);
    auto *aussen = new QVBoxLayout(this);
    aussen->addWidget(rollbar(inhalt, true), 1);
    aussen->addWidget(m_meldung);
    aussen->addWidget(knoepfe);
    resize(640, 460);

    m_checkinBedienung = {alle, m_nachTurnier, nach, m_ruecknahme, m_sonderart, m_kopien, drucken, nurSpeichern};
    connect(alle, &QPushButton::clicked, this, &PaarCheckinDialog::alleAnwesend);
    connect(nach, &QPushButton::clicked, this, [this] {
        QString f;
        // Leere Auswahl hieße currentData() == 0, also das erste Turnier der Veranstaltung.
        if (m_nachTurnier->currentIndex() < 0) {
            m_meldung->setText(tr("Kein Turnier zum Nachmelden: Das Paar ist in diesem Bereich schon überall gemeldet."));
            return;
        }
        const int ziel = m_nachTurnier->currentData().toInt();
        const auto art = static_cast<Sonderstart>(m_sonderart->currentData().toInt());
        // Passt das Turnier nicht zur Einstufung, erst rückfragen (R2-CH-2).
        if (const QStringList dagegen = bedenkenTexte(m_entwurf, ziel, m_starter, art); !dagegen.isEmpty()) {
            const QString text = tr("%1\n\nTrotzdem nachmelden?").arg(dagegen.join(u'\n'));
            if (!(m_frage ? m_frage(text) : Systemmeldung::question(this, tr("Einstufung prüfen"), text) == QMessageBox::Yes))
                return;
        }
        if (!nachmelden(ziel, &f, art))
            m_meldung->setText(f);
    });
    connect(drucken, &QPushButton::clicked, this, [this] { schliesseAb(true); });
    connect(nurSpeichern, &QPushButton::clicked, this, [this] { schliesseAb(false); });
    m_warten = new Checkinwarten(this);
    connect(m_warten, &Checkinwarten::abgelehnt, this, [this](const QString &grund) {
        sperreBedienung(false);
        m_meldung->setText(tr("Nicht gespeichert: %1").arg(kernText(grund)));
    });
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);

    m_zeilen = meldungenZumCheckin(v, b, starterId);
    fuelle();
    m_tabellen = aufstiegstabelleAusRessource;
    fuelleStartbuch();
    // Üblicher Fall: wer zum Check-in kommt, ist da – offene Meldungen vorschlagen, aber nicht für andere Tage.
    const std::string heute = heuteVon(m_uhr);
    for (int z = 0; !gesperrt && z < static_cast<int>(m_zeilen.size()); ++z) {
        const Checkinzeile &c = m_zeilen[static_cast<size_t>(z)];
        if (c.anwesenheit != Anwesenheit::Offen)
            continue;
        if (anwesendVorschlagen(v, b, v.turniere[static_cast<size_t>(c.turnier)], heute))
            setzeZustand(z, Anwesenheit::Anwesend);
        else
            m_andererTag.insert(c.turnier);
    }
    zeigeHinweise();
    m_tabelle->setFocus();
}

// Unzulässige Nummer schon vor dem Ausdrucken nennen.
QString PaarCheckinDialog::wdsfHinweis() const
{
    for (const Checkinzeile &c : m_zeilen) {
        const Turnier &t = m_entwurf.turniere[static_cast<size_t>(c.turnier)];
        if (!wdsfNummerUnzulaessig(m_entwurf, t, m_starter))
            continue;
        const int frei = freieWdsfNummer(m_entwurf, t, m_starter);
        return tr("Nr. %1 ist in „%2“ nicht zulässig (WDSF: %3 bis %4). Bitte in der Startliste ändern%5.")
            .arg(c.startnummer)
            .arg(anzeigeTitel(t, c.turnier))
            .arg(kWdsfStartnummerVon)
            .arg(kWdsfStartnummerBis)
            .arg(frei > 0 ? tr(", frei ist zum Beispiel Nr. %1").arg(frei) : QString());
    }
    // Vor dem Drucken: Auf die WDSF-Karte passen nur zwei bis drei Ziffern.
    for (const Checkinzeile &c : m_zeilen) {
        Startnummernauftrag a;
        a.turnierIndex = c.turnier;
        a.auswahl = Startnummernauftrag::Auswahl::Einzeln;
        a.nummer = c.startnummer;
        if (!nummernAusserhalbWdsf(m_entwurf, a).empty())
            return tr("Nr. %1 passt nicht auf die gewählte WDSF-Karte (nur zwei bis drei Ziffern). Die Vorlage lässt sich unter "
                      "„Startnummern drucken“ wechseln.")
                .arg(c.startnummer);
    }
    return {};
}

// Steht die erste Runde schon, tanzt das Paar nicht von selbst mit (kern/nachtrag.h).
QString PaarCheckinDialog::rundenHinweis(const Veranstaltung &v) const
{
    QStringList l;
    for (const Checkinzeile &c : m_zeilen) {
        if (c.turnier >= static_cast<int>(v.turniere.size()))
            continue;
        const Turnier &x = v.turniere[static_cast<size_t>(c.turnier)];
        if (const std::string grund = anwesenheitGesperrt(v, x, m_starter, c.anwesenheit); !grund.empty()) // speichern geht so nicht
            l << kernText(grund);
        if (x.runden.empty())
            continue;
        Turnier t = x; // mit der geplanten Anwesenheit
        if (Meldung *m = meldungVon(t, m_starter))
            m->anwesenheit = c.anwesenheit;
        if (const std::string h = checkinRundenhinweis(v, t, m_starter, anzeigeTitel(t, c.turnier).toStdString()); !h.empty())
            l << kernText(h);
    }
    return l.join(QLatin1Char('\n'));
}

void PaarCheckinDialog::zeigeHinweise()
{
    QStringList offen;
    for (const Checkinzeile &c : m_zeilen)
        if (c.anwesenheit == Anwesenheit::Offen && m_andererTag.contains(c.turnier))
            offen << anzeigeTitel(m_entwurf.turniere[static_cast<size_t>(c.turnier)], c.turnier);
    QStringList l{rundenHinweis(m_entwurf), wdsfHinweis(),
                  offen.isEmpty() ? QString() : tr("Nicht heute, bleibt offen: %1. Zum Einchecken oben „anwesend“ wählen.").arg(offen.join(QStringLiteral(", ")))};
    l.removeAll(QString());
    m_meldung->setText(l.join(QLatin1Char('\n')));
}

void PaarCheckinDialog::fuelle()
{
    if (m_zulassungHinweis) {
        const Starter *s = findeStarter(m_entwurf, m_starter);
        QStringList zeilen;
        if (s && istEquality(*s)) {
            zeilen << tr("Equality-Paar: ohne Aufstiegswertung (Pilot DVET, TSO Anhang 8).");
            for (const std::string &h : zulassungshinweiseImBereich(m_entwurf, m_bereich, m_starter))
                zeilen << kernText(h);
        }
        // Doppelstart (TSO F I 5.3); Klassenabweichungen zeigt die Startbuch-Kontrolle.
        for (const std::string &h : doppelstarthinweiseImBereich(m_entwurf, m_bereich, m_starter))
            zeilen << kernText(h);
        m_zulassungHinweis->setText(zeilen.join(u'\n'));
        m_zulassungHinweis->setVisible(!zeilen.isEmpty());
    }
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(m_zeilen.size()));
    for (int z = 0; z < static_cast<int>(m_zeilen.size()); ++z) {
        const Checkinzeile &c = m_zeilen[static_cast<size_t>(z)];
        const Turnier &t = m_entwurf.turniere[static_cast<size_t>(c.turnier)];
        QString name = titelMitTermin(m_entwurf, c.turnier);
        if (c.status == Meldestatus::Nachgemeldet)
            name += tr(" (nachgemeldet)");
        for (const Meldung &m : t.meldungen)
            if (m.starterId == m_starter)
                name += sonderstartZusatz(m.sonderstart);
        if (c.abgeschlossen)
            name += tr(" – abgeschlossen");
        else if (c.rundenAngelegt)
            name += tr(" – Runden schon angelegt");
        if (const Starter *st = findeStarter(m_entwurf, m_starter))
            if (const Doppelstartbefund d = pruefeDoppelstart(m_entwurf, t, *st); d.doppelstart())
                name += tr(" – Doppelstart (eingestuft %1)").arg(qs(d.eigeneGruppe));
        m_tabelle->setItem(z, 0, fest(name));
        m_tabelle->item(z, 0)->setToolTip(name); // die Spalte kann ihn kürzen
        m_tabelle->setItem(z, 1, fest(QString::number(c.startnummer)));
        auto *box = new QComboBox(m_tabelle);
        for (Anwesenheit a : {Anwesenheit::Anwesend, Anwesenheit::Offen, Anwesenheit::FehltEntschuldigt,
                              Anwesenheit::FehltUnentschuldigt})
            box->addItem(a == Anwesenheit::FehltEntschuldigt ? tr("fehlt entschuldigt (abgemeldet)") : zustandText(a), static_cast<int>(a));
        box->setCurrentIndex(box->findData(static_cast<int>(c.anwesenheit)));
        if (c.abgeschlossen) {
            box->setEnabled(false);
            box->setToolTip(kernText(aenderungGesperrt(m_entwurf, t)));
        }
        connect(box, &QComboBox::activated, this, [this, z, box] {
            m_zeilen[static_cast<size_t>(z)].anwesenheit = static_cast<Anwesenheit>(box->currentData().toInt());
            zeigeStand(z);
            zeigeHinweise();
        });
        m_tabelle->setCellWidget(z, 2, box);
        m_tabelle->setItem(z, 3, fest(QString()));
        zeigeStand(z);
    }
    m_nachTurnier->clear();
    for (int i : nachmeldbareTurniere(m_entwurf, m_bereich, m_starter)) {
        const QStringList dagegen = bedenkenTexte(m_entwurf, i, m_starter, Sonderstart::Keine);
        m_nachTurnier->addItem(titelMitTermin(m_entwurf, i) + (dagegen.isEmpty() ? QString() : tr(" – Einstufung prüfen")), i);
        m_nachTurnier->setItemData(m_nachTurnier->count() - 1, dagegen.join(u'\n'), Qt::ToolTipRole);
    }
    nachmeldenFreigeben();
    m_ruecknahme->setVisible(std::any_of(m_zeilen.begin(), m_zeilen.end(), [this](const Checkinzeile &c) {
        return c.status == Meldestatus::Nachgemeldet && nachgemeldetZu(c.turnier) < 0;
    }));
}

bool PaarCheckinDialog::nimmNachmeldungZurueck(int zeile, QString *fehler)
{
    if (zeile < 0 || zeile >= static_cast<int>(m_zeilen.size()))
        return false;
    const int turnier = m_zeilen[static_cast<size_t>(zeile)].turnier;
    if (const std::string grund = nachmeldungRuecknahmeGesperrt(m_v, turnier, m_starter); !grund.empty()) {
        if (fehler)
            *fehler = kernText(grund);
        return false;
    }
    m_ruecknahmen.insert(turnier);
    if (auto *box = m_tabelle->cellWidget(zeile, 2))
        box->setEnabled(false);
    zeigeStand(zeile);
    return true;
}

// Letzte Spalte: der gespeicherte Stand, „anwesend 09:42“. Weicht die Auswahl davon ab (auch der Vorschlag „anwesend“
// beim Öffnen), steht „bisher offen“ da: So ist zu sehen, was erst mit dem Speichern gilt.
void PaarCheckinDialog::zeigeStand(int zeile)
{
    QTableWidgetItem *i = m_tabelle->item(zeile, 3);
    if (!i || zeile >= static_cast<int>(m_zeilen.size()))
        return;
    const Checkinzeile &c = m_zeilen[static_cast<size_t>(zeile)];
    const Meldung *m = meldungVon(m_entwurf.turniere[static_cast<size_t>(c.turnier)], m_starter);
    if (m_ruecknahmen.count(c.turnier)) {
        i->setText(tr("wird zurückgenommen"));
        return;
    }
    if (!m || nachgemeldetZu(c.turnier) >= 0) {
        i->setText(tr("nicht gespeichert"));
        return;
    }
    const QString seit = m->anwesenheit == Anwesenheit::Anwesend ? seitText(m->eingechecktUm) : QString();
    const QString stand = seit.isEmpty() ? zustandText(m->anwesenheit) : seit;
    i->setText(m->anwesenheit == c.anwesenheit ? stand : tr("bisher %1").arg(stand));
}

void PaarCheckinDialog::nachmeldenFreigeben()
{
    const bool modus = m_entwurf.checkin.nachmeldung != Nachmeldemodus::NichtErlauben;
    const bool erlaubt = modus && m_nachTurnier->count() > 0;
    const QString grund = erlaubt ? QString()
                          : !modus ? tr("Nachmeldungen sind in den Check-in-Einstellungen nicht erlaubt.")
                                   : tr("In diesem Bereich gibt es kein Turnier, zu dem das Paar noch nachgemeldet werden kann.");
    // Knopf und Sonderart zusammen mit der Auswahl sperren: Ein Klick bei leerer Auswahl träfe sonst Turnier 0.
    for (QWidget *w : {static_cast<QWidget *>(m_nachTurnier), static_cast<QWidget *>(m_nachKnopf)}) {
        w->setEnabled(erlaubt);
        w->setToolTip(grund);
    }
    m_nachGrund->setText(grund);
    m_nachGrund->setVisible(!grund.isEmpty());
    m_sonderart->setEnabled(erlaubt);
    zeigeSonderart();
}

// Mittanzende Sieger und Aufsteiger gibt es nur nach der TSO.
void PaarCheckinDialog::zeigeSonderart()
{
    const int i = m_nachTurnier->currentIndex() < 0 ? -1 : m_nachTurnier->currentData().toInt();
    const bool taf = i >= 0 && verbandDesTurniers(m_entwurf.turniere[static_cast<size_t>(i)]) == Verband::TAF;
    if (taf)
        m_sonderart->setCurrentIndex(0);
    m_sonderart->setVisible(!taf);
}

void PaarCheckinDialog::setzeHinweis(const QString &text) { m_meldung->setText(text); }

void PaarCheckinDialog::setzeZahlungsweg(Zahlungsweg w, const Kasse &k, bool ueberNetz)
{
    m_startgeld->setzeZahlungsweg(std::move(w));
    m_startgeld->setzeKasse(k);
    m_startgeld->setzeUeberNetz(ueberNetz);
    if (m_uhr)
        m_startgeld->setzeUhr(m_uhr);
}

void PaarCheckinDialog::setzeCheckinweg(Checkinweg w)
{
    m_weg = std::move(w);
    fuelleStartbuch(); // Abgleich mit der ESV gehört zum Hauptrechner
}

int PaarCheckinDialog::nachgemeldetZu(int ort) const
{
    for (int i : m_nachmeldungen)
        if (meldeortIndex(m_entwurf, i) == ort)
            return i;
    return -1;
}

// Nur was sich gegenüber dem geöffneten Stand ändert. Hat inzwischen jemand anders
// etwas eingetragen, lehnt der Hauptrechner ab, statt es zu überschreiben.
Checkinbuchung PaarCheckinDialog::buchung() const
{
    Checkinbuchung b;
    b.starterId = m_starter;
    b.zeitpunkt = jetztVon(m_uhr);
    for (const Checkinzeile &c : m_zeilen) {
        const Turnier &t = m_entwurf.turniere[static_cast<size_t>(c.turnier)];
        const Meldung *m = meldungVon(t, m_starter);
        const Anwesenheit vorher = m ? m->anwesenheit : Anwesenheit::Offen;
        if (const int zu = nachgemeldetZu(c.turnier); zu >= 0) {
            const auto so = m_sonderstarts.find(zu);
            b.eintraege.push_back({m_entwurf.turniere[static_cast<size_t>(zu)].id, Anwesenheit::Offen, Anwesenheit::Offen, true, so != m_sonderstarts.end() ? so->second : Sonderstart::Keine});
        }
        if (m_ruecknahmen.count(c.turnier))
            b.eintraege.push_back({t.id, Anwesenheit::Offen, Anwesenheit::Offen, false, Sonderstart::Keine, true});
        else if (c.anwesenheit != vorher)
            b.eintraege.push_back({t.id, vorher, c.anwesenheit, false, Sonderstart::Keine});
    }
    b.startbuch = geaenderteStartbuecher(&b.startbuchVorher);
    if (!b.startbuch.empty() && b.eintraege.empty()) // nur das Startbuch: Eine Buchung nennt immer ein Turnier.
        for (const Checkinzeile &c : m_zeilen)
            if (const Turnier &t = m_entwurf.turniere[static_cast<size_t>(c.turnier)]; b.eintraege.empty())
                b.eintraege.push_back({t.id, c.anwesenheit, c.anwesenheit, false, Sonderstart::Keine});
    return b;
}

void PaarCheckinDialog::sperreBedienung(bool an)
{
    for (QWidget *w : std::as_const(m_checkinBedienung))
        w->setEnabled(!an);
    m_tabelle->setEnabled(!an);
    m_buchangaben->setEnabled(!an);
    m_schliessen->setText(schliessenText(an));
    if (!an)
        nachmeldenFreigeben(); // je nach Einstellung und Auswahl
}

void PaarCheckinDialog::schliesseAb(bool drucken)
{
    QString f;
    if (!m_weg) {
        if (!speichere(&f)) {
            m_meldung->setText(f);
            return;
        }
        m_drucken = drucken;
        accept();
        return;
    }
    if (m_warten->wartet())
        return;
    const Checkinbuchung b = buchung();
    disconnect(m_warten, &Checkinwarten::fertig, this, nullptr);
    connect(m_warten, &Checkinwarten::fertig, this, [this, b, drucken] {
        nachBuchung(b);
        m_drucken = drucken;
        accept();
    });
    if (b.eintraege.empty()) { // nichts geändert, z. B. nur die Startnummer noch einmal drucken
        nachBuchung(b);
        m_drucken = drucken;
        accept();
        return;
    }
    const auto sichtbar = [this, b] {
        if (const Starter *s = findeStarter(m_v, m_starter))
            for (const Startbuchstand &x : b.startbuch)
                if (std::find(s->startbuch.begin(), s->startbuch.end(), x) == s->startbuch.end() && !x.startklasse.empty())
                    return false;
        return std::all_of(b.eintraege.begin(), b.eintraege.end(), [&](const Checkinbuchung::Eintrag &e) {
            for (const Turnier &t : m_v.turniere)
                if (t.id == e.turnierId) {
                    const Meldung *m = meldungVon(t, m_starter);
                    if (e.ruecknahme)
                        return !m || m->status == Meldestatus::Abgemeldet;
                    return m && m->status != Meldestatus::Abgemeldet && (e.nachmeldung || m->anwesenheit == e.neu);
                }
            return false;
        });
    };
    sperreBedienung(true);
    m_meldung->setText(tr("Wird an den Hauptrechner übertragen …"));
    if (!m_warten->stelle(m_weg, b, sichtbar, &f)) {
        sperreBedienung(false);
        m_meldung->setText(f);
    }
}

// Für den Druck gilt der Stand des Hauptrechners: Er vergibt die Nummer einer Nachmeldung.
void PaarCheckinDialog::nachBuchung(const Checkinbuchung &b)
{
    if (m_bereich.turnier >= 0) { // Die Turnierliste kann sich inzwischen verschoben haben.
        const int id = m_entwurf.turniere[static_cast<size_t>(m_bereich.turnier)].id;
        const auto t = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
        if (t == m_v.turniere.end()) {
            m_zeilen.clear();
            return;
        }
        m_bereich.turnier = static_cast<int>(t - m_v.turniere.begin());
    }
    m_zeilen = meldungenZumCheckin(m_v, m_bereich, m_starter);
    for (Checkinzeile &c : m_zeilen)
        for (const Checkinbuchung::Eintrag &e : b.eintraege)
            if (!e.nachmeldung && !e.ruecknahme && e.turnierId == m_v.turniere[static_cast<size_t>(c.turnier)].id)
                c.anwesenheit = e.neu; // bestätigt, auch wenn der Stand noch unterwegs ist
}

void PaarCheckinDialog::standNeu()
{
    m_startgeld->aktualisiereStand();
    m_warten->standNeu();
}

void PaarCheckinDialog::setzeAufstiegstabellen(Aufstiegstabellenwahl wahl)
{
    m_tabellen = std::move(wahl);
    fuelleStartbuch();
}

void PaarCheckinDialog::fuelleStartbuch()
{
    const Startbuchpruefung p = pruefeStartbuch(m_entwurf, m_bereich, m_starter, m_tabellen);
    m_esvAbgleich->setVisible(!m_weg && nachmeldeTurnier() >= 0);
    m_startbuch->setVisible(!p.sektionen.empty());
    m_startbuchTabelle->setRowCount(static_cast<int>(p.sektionen.size()));
    QStringList quellen;
    for (int z = 0; z < static_cast<int>(p.sektionen.size()); ++z) {
        const Startbuchsektion &s = p.sektionen[static_cast<size_t>(z)];
        m_startbuchTabelle->setItem(z, 0, fest(qs(s.turnierart)));
        m_startbuchTabelle->setItem(z, 1, fest(qs(s.gemeldeteKlasse)));
        m_startbuchTabelle->setItem(z, 2, fest(s.daten ? qs(s.stand.startklasse) : QStringLiteral("–")));
        m_startbuchTabelle->setItem(z, 3, fest(s.daten ? zahlOderStrich(s.stand.punkte) : QStringLiteral("–")));
        m_startbuchTabelle->setItem(z, 4, fest(s.daten ? zahlOderStrich(s.stand.platzierungen) : QStringLiteral("–")));
        QString grenze;
        if (s.grenzePunkte >= 0 || s.grenzePlatzierungen >= 0) {
            grenze = tr("%1 Punkte, %2 Platzierungen").arg(zahlOderStrich(s.grenzePunkte), zahlOderStrich(s.grenzePlatzierungen));
            if (s.grenzeBisPlatz > 0)
                grenze += tr(" (Platz 1–%1)").arg(s.grenzeBisPlatz);
        }
        m_startbuchTabelle->setItem(z, 5, fest(grenze.isEmpty() ? tr("nicht bekannt") : grenze));
        auto *hinweis = m_startbuchTabelle->item(z, 0);
        hinweis->setToolTip(kernText(startbuchhinweisText(s.hinweis)));
        if (s.daten)
            quellen << tr("%1: Buchdaten aus %2, Stand %3")
                           .arg(qs(s.turnierart), s.stand.quelle.empty() ? tr("unbekannter Quelle") : kernText(s.stand.quelle),
                                s.stand.stand.empty() ? tr("unbekannt") : datumText(s.stand.stand));
        if (!s.grenzeQuelle.empty())
            quellen << tr("%1: Grenze nach %2").arg(qs(s.turnierart), kernText(s.grenzeQuelle));
    }
    // Hinweise nach Dringlichkeit, je Sektion der dringendste.
    QStringList hinweise;
    for (Startbuchhinweis h : {Startbuchhinweis::KeineDaten, Startbuchhinweis::KlasseWeichtAb, Startbuchhinweis::AufstiegErfuellt}) {
        QStringList sektionen;
        for (const Startbuchsektion &s : p.sektionen)
            if (s.hinweis == h)
                sektionen << qs(s.turnierart);
        if (!sektionen.isEmpty())
            hinweise << sektionen.join(QStringLiteral(", ")) + QStringLiteral(": ") + kernText(startbuchhinweisText(h))
                            + (h == Startbuchhinweis::KeineDaten
                                   ? QLatin1Char(' ') + tr("Die Klasse im Buch mit der gemeldeten vergleichen; weicht sie ab, die Turnierleitung fragen.")
                                   : QString());
    }
    m_startbuchHinweis->setText(hinweise.join(QLatin1Char('\n')));
    m_startbuchHinweis->setVisible(!hinweise.isEmpty());
    m_startbuchQuelle->setText(quellen.join(QLatin1Char('\n')));
    m_startbuchTabelle->setFixedHeight(m_startbuchTabelle->horizontalHeader()->sizeHint().height()
                                       + m_startbuchTabelle->rowCount() * m_startbuchTabelle->verticalHeader()->defaultSectionSize() + 4);
    fuelleStartbuchangaben();
}

namespace {
// Zahlenfeld, in das man nach einem Klick gleich tippen kann: Sonst bliebe das „–“ für „unbekannt“ stehen und
// QSpinBox nähme keine Ziffer an.
class Buchzahl : public QSpinBox {
public:
    explicit Buchzahl(QWidget *eltern) : QSpinBox(eltern) { lineEdit()->installEventFilter(this); }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == lineEdit() && e->type() == QEvent::MouseButtonRelease && value() == minimum())
            QTimer::singleShot(0, this, [this] { selectAll(); });
        return QSpinBox::eventFilter(o, e);
    }
};
} // namespace

void PaarCheckinDialog::fuelleStartbuchangaben()
{
    std::vector<int> turniere;
    for (const Checkinzeile &c : m_zeilen)
        turniere.push_back(c.turnier);
    const auto neu = tz::startbuchangaben(m_entwurf, turniere, m_starter);
    const bool gleicheZeilen = neu.size() == m_angaben.size()
                               && std::equal(neu.begin(), neu.end(), m_angaben.begin(), [](const Startbuchangabe &a, const Startbuchangabe &b) {
                                      return a.art == b.art && a.startgruppe == b.startgruppe && a.gemeldeteKlasse == b.gemeldeteKlasse;
                                  });
    m_angaben = neu;
    m_buchangaben->setVisible(!m_angaben.empty());
    if (!gleicheZeilen) {
        m_buchzeilen.clear();
        qDeleteAll(m_buchfelder->findChildren<QWidget *>(Qt::FindDirectChildrenOnly));
        delete m_buchfelder->layout();
        auto *g = new QGridLayout(m_buchfelder);
        g->setContentsMargins(0, 0, 0, 0);
        const QStringList koepfe{tr("Disziplin"), tr("gemeldet"), tr("Klasse laut Buch"), tr("Punkte"), tr("Platzierungen")};
        for (int s = 0; s < koepfe.size(); ++s)
            g->addWidget(new QLabel(koepfe[s], m_buchfelder), 0, s);
        g->setColumnStretch(0, 1);
        for (int z = 0; z < static_cast<int>(m_angaben.size()); ++z) {
            const Startbuchangabe &a = m_angaben[static_cast<size_t>(z)];
            const QString name = QStringLiteral("%1, %2").arg(anzeigeBezeichnung(qs(a.art)), anzeigeBezeichnung(qs(a.startgruppe)));
            auto *klasse = new QComboBox(m_buchfelder);
            // Ist schon etwas eingetragen, nimmt die leere Wahl es zurück: Das soll dann auch dastehen.
            klasse->addItem(a.startklasse.empty() ? tr("nicht vorgelegt") : tr("Eintrag löschen"), QString());
            for (const std::string &k : a.klassen)
                klasse->addItem(qs(k), qs(k));
            klasse->setCurrentIndex(std::max(0, klasse->findData(qs(a.startklasse))));
            klasse->setAccessibleName(tr("%1: Klasse laut Startbuch").arg(name));
            const auto zahl = [&](int wert, const QString &zugang) {
                auto *s = new Buchzahl(m_buchfelder);
                s->setRange(-1, 9999);
                s->setSpecialValueText(QStringLiteral("–"));
                s->setValue(wert);
                s->setEnabled(!a.startklasse.empty());
                s->setAccessibleName(zugang);
                connect(s, &QSpinBox::valueChanged, this, [this, z] { uebernimmStartbuchangabe(z); });
                return s;
            };
            QSpinBox *punkte = zahl(a.punkte, tr("%1: Punkte laut Startbuch").arg(name));
            QSpinBox *platzierungen = zahl(a.platzierungen, tr("%1: Platzierungen laut Startbuch").arg(name));
            connect(klasse, &QComboBox::activated, this, [this, z] { uebernimmStartbuchangabe(z); });
            g->addWidget(new QLabel(name, m_buchfelder), z + 1, 0);
            g->addWidget(new QLabel(qs(a.gemeldeteKlasse), m_buchfelder), z + 1, 1);
            g->addWidget(klasse, z + 1, 2);
            g->addWidget(punkte, z + 1, 3);
            g->addWidget(platzierungen, z + 1, 4);
            m_buchzeilen.push_back({klasse, punkte, platzierungen});
        }
        // Die Felder entstehen nach den Knöpfen: in der Reihenfolge des Fensters ansteuern.
        QWidget *vor = m_startbuch;
        for (const Buchzeile &b : m_buchzeilen)
            for (QWidget *w : {static_cast<QWidget *>(b.klasse), static_cast<QWidget *>(b.punkte), static_cast<QWidget *>(b.platzierungen)}) {
                setTabOrder(vor, w);
                vor = w;
            }
    }
    QStringList hinweise;
    for (const Startbuchangabe &a : m_angaben)
        if (!a.hinweis.empty())
            hinweise << (m_angaben.size() > 1 ? anzeigeBezeichnung(qs(a.art)) + QStringLiteral(", ") + anzeigeBezeichnung(qs(a.startgruppe)) + QStringLiteral(": ") : QString())
                            + kernText(a.hinweis);
    m_buchHinweis->setText(hinweise.join(QLatin1Char('\n')));
    m_buchHinweis->setVisible(!hinweise.isEmpty());
}

void PaarCheckinDialog::uebernimmStartbuchangabe(int zeile)
{
    Starter *s = findeStarter(m_entwurf, m_starter);
    if (!s || zeile >= static_cast<int>(m_buchzeilen.size()))
        return;
    const Startbuchangabe &a = m_angaben[static_cast<size_t>(zeile)];
    const Buchzeile &f = m_buchzeilen[static_cast<size_t>(zeile)];
    Startbuchstand b;
    b.turnierart = a.art;
    b.startgruppe = a.startgruppe;
    b.startklasse = f.klasse->currentData().toString().toStdString();
    b.punkte = b.startklasse.empty() ? -1 : f.punkte->value();
    b.platzierungen = b.startklasse.empty() ? -1 : f.platzierungen->value();
    b.quelle = satz("Startbuch, vorgelegt beim Check-in");
    b.stand = jetztVon(m_uhr);
    trageStartbuchEin(*s, b);
    f.punkte->setEnabled(!b.startklasse.empty());
    f.platzierungen->setEnabled(!b.startklasse.empty());
    fuelleStartbuchangaben();
}

// Was hier geändert wurde (gegen den Stand beim Öffnen, den `vorher` nennt); leere Klasse = Eintrag zurücknehmen.
std::vector<Startbuchstand> PaarCheckinDialog::geaenderteStartbuecher(std::vector<Startbuchstand> *vorher) const
{
    std::vector<Startbuchstand> l;
    const Starter *neu = findeStarter(m_entwurf, m_starter);
    const auto such = [](const std::vector<Startbuchstand> &buch, const Startbuchangabe &a) {
        const Startbuchstand *r = nullptr;
        for (const Startbuchstand &x : buch)
            if (x.turnierart == a.art && x.startgruppe == a.startgruppe)
                r = &x;
        return r;
    };
    for (const Startbuchangabe &a : m_angaben) {
        const std::size_t bisher = l.size();
        const Startbuchstand *n = neu ? such(neu->startbuch, a) : nullptr, *v = such(m_buchBeimOeffnen, a);
        if (n && (!v || v->startklasse != n->startklasse || v->punkte != n->punkte || v->platzierungen != n->platzierungen))
            l.push_back(*n);
        else if (!n && v) {
            Startbuchstand leer;
            leer.turnierart = a.art;
            leer.startgruppe = a.startgruppe;
            l.push_back(leer);
        }
        if (vorher && l.size() > bisher)
            vorher->push_back(v ? *v : Startbuchstand{});
    }
    return l;
}

int PaarCheckinDialog::nachmeldeTurnier() const
{
    for (std::size_t i = 0; i < m_entwurf.turniere.size(); ++i) {
        const Turnier &t = m_entwurf.turniere[i];
        const Meldung *m = t.ausEsv && t.esvNachmeldung ? meldungZu(m_entwurf, t, m_starter) : nullptr;
        if (m && m->status == Meldestatus::Nachgemeldet)
            return static_cast<int>(i);
    }
    return -1;
}

void PaarCheckinDialog::gleicheMitEsvAb()
{
    Starter *s = findeStarter(m_entwurf, m_starter);
    const int i = nachmeldeTurnier();
    if (!s || i < 0)
        return;
    const Turnier &t = m_entwurf.turniere[static_cast<size_t>(i)];
    const QString art = esvWettbewerbsartSchluessel(t);
    const EsvBestand bestand = esvBestand();
    if (!bestand.hatNachmelder(art)) {
        m_meldung->setText(tr("Auf diesem Rechner liegt keine Starterliste der ESV vor. Sie kommt mit „ESV: Startliste aktualisieren …“."));
        return;
    }
    QList<EsvStarter> treffer;
    for (const std::string &nummer : {s->paarId, s->partner.dtvId, s->partnerin.dtvId})
        for (const EsvStarter &es : bestand.nachmelder(art, qs(nummer)))
            if (istDerselbeStarter(*s, es) && std::none_of(treffer.begin(), treffer.end(), [&](const EsvStarter &x) { return x.id == es.id; }))
                treffer << es;
    if (treffer.size() != 1 || !uebernimmNachmelder(*s, treffer.first(), t)) {
        m_meldung->setText(tr("Die Starterliste der ESV führt dieses Paar nicht. Sind die DTV-Nummern beider Personen eingetragen?"));
        return;
    }
    m_esvStarter = treffer.first();
    fuelleStartbuch();
    m_meldung->setText(tr("Startbuch mit der ESV abgeglichen; es gilt mit dem Speichern."));
}

void PaarCheckinDialog::setzeZustand(int zeile, Anwesenheit a)
{
    if (zeile < 0 || zeile >= static_cast<int>(m_zeilen.size()))
        return;
    // Entschuldigte nur mit Einstellung (Vorschlag „anwesend“ dann nicht setzen).
    const Checkinzeile &c = m_zeilen[static_cast<size_t>(zeile)];
    if (c.abgeschlossen)
        return;
    const Meldung *m = meldungVon(m_entwurf.turniere[static_cast<size_t>(c.turnier)], m_starter);
    if (a == Anwesenheit::Anwesend && m && m->anwesenheit == Anwesenheit::FehltEntschuldigt && !m_entwurf.checkin.entschuldigteEinchecken)
        return;
    m_zeilen[static_cast<size_t>(zeile)].anwesenheit = a;
    if (auto *box = qobject_cast<QComboBox *>(m_tabelle->cellWidget(zeile, 2)))
        box->setCurrentIndex(box->findData(static_cast<int>(a)));
    zeigeStand(zeile);
}

void PaarCheckinDialog::alleAnwesend()
{
    QStringList entschuldigt;
    for (int z = 0; z < static_cast<int>(m_zeilen.size()); ++z) {
        setzeZustand(z, Anwesenheit::Anwesend);
        const Checkinzeile &c = m_zeilen[static_cast<size_t>(z)];
        const Meldung *m = meldungVon(m_entwurf.turniere[static_cast<size_t>(c.turnier)], m_starter);
        if (!c.abgeschlossen && c.anwesenheit != Anwesenheit::Anwesend && m && m->anwesenheit == Anwesenheit::FehltEntschuldigt)
            entschuldigt << anzeigeTitel(m_entwurf.turniere[static_cast<size_t>(c.turnier)], c.turnier);
    }
    zeigeHinweise();
    if (!entschuldigt.isEmpty())
        m_meldung->setText((m_meldung->text() + QLatin1Char('\n')
                            + tr("Als entschuldigt vermerkt und deshalb nicht geändert: %1. War das ein Versehen: „offen“ wählen und speichern, danach „anwesend“.")
                                  .arg(entschuldigt.join(QStringLiteral(", "))))
                               .trimmed());
}

bool PaarCheckinDialog::speichere(QString *fehler)
{
    // Erst vollständig prüfen: Abbrechen und fehlgeschlagene Übernahmen
    // dürfen weder Nachmeldungen noch teilweise geänderte Anwesenheit hinterlassen.
    Veranstaltung kandidat = m_v;
    QStringList f;
    for (const Checkinzeile &c : m_zeilen) {
        if (c.turnier >= static_cast<int>(kandidat.turniere.size())
            || kandidat.turniere[static_cast<size_t>(c.turnier)].id != m_entwurf.turniere[static_cast<size_t>(c.turnier)].id) {
            if (fehler)
                *fehler = tr("Die Turnierliste wurde geändert. Bitte den Paar-Dialog erneut öffnen.");
            return false;
        }
    }
    // Ein Check-in-Platz im Netz kann dasselbe Paar inzwischen eingecheckt haben.
    for (const Checkinzeile &c : m_zeilen) {
        const Meldung *jetzt = meldungVon(m_v.turniere[static_cast<size_t>(c.turnier)], m_starter);
        const Meldung *gesehen = meldungVon(m_entwurf.turniere[static_cast<size_t>(c.turnier)], m_starter);
        if (jetzt && gesehen && jetzt->anwesenheit != gesehen->anwesenheit && jetzt->anwesenheit != c.anwesenheit
            && nachgemeldetZu(c.turnier) < 0) {
            if (fehler)
                *fehler = kernText("Der Check-in wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
            return false;
        }
    }
    // Bearbeitet ein anderer Rechner ein betroffenes Turnier, ginge die Eingabe mit seinem nächsten Stand verloren. Eine
    // Anwesenheit übernimmt er über das Protokoll; eine Nachmeldung oder andere Nummer nicht.
    Checkinbuchung anderswo;
    if (m_bearbeitetVon) {
        std::set<int> betroffen;
        for (int i : m_nachmeldungen) {
            betroffen.insert(meldeortIndex(m_v, i));
            if (meldungVon(m_v.turniere[static_cast<size_t>(i)], m_starter)) // abgemeldet im Partner (ältere Datei): zieht um
                betroffen.insert(i);
        }
        for (int i : m_ruecknahmen)
            betroffen.insert(meldeortIndex(m_v, i));
        for (const Checkinzeile &c : m_zeilen) {
            const Turnier &x = m_v.turniere[static_cast<size_t>(c.turnier)];
            const Meldung *m = meldungVon(x, m_starter);
            if (m_ruecknahmen.count(c.turnier) || (m && m->anwesenheit == c.anwesenheit))
                continue;
            if (m && m_einordnen && !betroffen.count(c.turnier) && !m_bearbeitetVon(x.id).isEmpty())
                anderswo.eintraege.push_back({x.id, m->anwesenheit, c.anwesenheit, false, Sonderstart::Keine});
            else
                betroffen.insert(c.turnier);
        }
        for (const auto &[ziel, nummer] : m_umnummern)
            for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i)
                if (const Turnier &x = m_v.turniere[static_cast<size_t>(i)];
                    gleicherNummernkreis(m_v, x, m_v.turniere[static_cast<size_t>(ziel)]) && meldungVon(x, m_starter))
                    betroffen.insert(i);
        for (int i : betroffen) {
            const Turnier &x = m_v.turniere[static_cast<size_t>(i)];
            if (const QString wer = m_bearbeitetVon(x.id); !wer.isEmpty()) {
                if (fehler)
                    *fehler = tr("„%1“ wird gerade an %2 bearbeitet. Nichts gespeichert: bitte dort die Seite verlassen und hier noch "
                                 "einmal speichern.")
                                  .arg(anzeigeTitel(x, i), wer);
                return false;
            }
        }
    }
    const std::string jetzt = jetztVon(m_uhr);
    if (const int i = nachmeldeTurnier(); m_esvStarter && i >= 0)
        if (Starter *s = findeStarter(kandidat, m_starter))
            uebernimmNachmelder(*s, *m_esvStarter, m_entwurf.turniere[static_cast<size_t>(i)]);
    for (int i : m_nachmeldungen) {
        std::string e;
        const auto so = m_sonderstarts.find(i);
        if (meldeNachImCheckin(kandidat, i, m_starter, &e, jetzt, so != m_sonderstarts.end() ? so->second : Sonderstart::Keine) == 0)
            f << kernText(e);
        const auto neu = m_umnummern.find(i);
        if (e.empty() && neu != m_umnummern.end()
            && !setzeStartnummer(kandidat, meldeort(kandidat, kandidat.turniere[static_cast<size_t>(i)]), m_starter, neu->second))
            f << tr("Die Startnummer %1 ist inzwischen vergeben. Bitte den Dialog schließen und neu öffnen.").arg(neu->second);
    }
    for (int i : m_ruecknahmen)
        if (const std::string e = tz::nimmNachmeldungZurueck(kandidat, i, m_starter, jetzt); !e.empty())
            f << kernText(e);
    for (const Checkinzeile &c : m_zeilen) {
        if (m_ruecknahmen.count(c.turnier))
            continue;
        const std::string e = checkeEin(kandidat, c.turnier, m_starter, c.anwesenheit, jetzt);
        if (!e.empty())
            f << anzeigeTitel(kandidat.turniere[static_cast<size_t>(c.turnier)], c.turnier) + QStringLiteral(": ") + kernText(e);
    }
    if (Starter *s = findeStarter(kandidat, m_starter)) {
        std::vector<Startbuchstand> vorher;
        const std::vector<Startbuchstand> neu = geaenderteStartbuecher(&vorher);
        for (std::size_t i = 0; i < neu.size(); ++i) {
            if (!startbuchUnveraendert(*s, vorher[i], neu[i])) {
                f << tr("Der Stand des Startbuchs wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
                break;
            }
            trageStartbuchEin(*s, neu[i]);
        }
    }
    if (fehler)
        *fehler = f.join(QLatin1Char('\n'));
    if (!f.isEmpty())
        return false;
    if (!anderswo.eintraege.empty()) {
        anderswo.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        anderswo.zeitpunkt = jetzt;
        anderswo.starterId = m_starter;
        if (const QString e = m_einordnen(anderswo); !e.isEmpty()) {
            if (fehler)
                *fehler = e;
            return false;
        }
    }
    m_v = std::move(kandidat);
    m_entwurf = m_v;
    if (const Starter *s = findeStarter(m_v, m_starter))
        m_buchBeimOeffnen = s->startbuch;
    m_nachmeldungen.clear();
    m_ruecknahmen.clear();
    m_esvStarter.reset();
    m_sonderstarts.clear();
    m_umnummern.clear();
    m_zeilen = meldungenZumCheckin(m_v, m_bereich, m_starter);
    for (int z = 0; z < static_cast<int>(m_zeilen.size()); ++z)
        zeigeStand(z);
    return true;
}

bool PaarCheckinDialog::nachmelden(int turnier, QString *fehler, Sonderstart art)
{
    std::string f;
    if (m_weg) { // Eine andere Nummer gälte auch in anderen Turnieren: das bleibt beim Hauptrechner.
        Veranstaltung probe = m_entwurf;
        if (meldeNachImCheckin(probe, turnier, m_starter, &f, {}, art) > 0
            && wdsfNummerUnzulaessig(probe, meldeort(probe, probe.turniere[static_cast<size_t>(turnier)]), m_starter)) {
            if (fehler)
                *fehler = tr("Die Startnummer ist im WDSF-Turnier nicht zulässig. Bitte am Hauptrechner nachmelden, dort gibt es eine freie Nummer.");
            return false;
        }
    }
    if (meldeNachImCheckin(m_entwurf, turnier, m_starter, &f, {}, art) == 0) {
        if (fehler)
            *fehler = kernText(f);
        return false;
    }
    m_nachmeldungen.push_back(turnier);
    m_sonderstarts[turnier] = art;
    Turnier &ziel = meldeort(m_entwurf, m_entwurf.turniere[static_cast<size_t>(turnier)]); // kombiniert: das führende
    if (wdsfNummerUnzulaessig(m_entwurf, ziel, m_starter))
        if (const int neu = freieWdsfNummer(m_entwurf, ziel, m_starter); neu > 0) {
            QString text = wdsfUmnummernText(m_entwurf, ziel, m_starter, neu);
            // Gilt die Nummer auch in einem Turnier, das ein anderer Rechner bearbeitet, lehnt speichere() bis zur
            // Freigabe ab: vorher sagen.
            for (int i = 0; m_bearbeitetVon && i < static_cast<int>(m_entwurf.turniere.size()); ++i)
                if (const Turnier &x = m_entwurf.turniere[static_cast<size_t>(i)];
                    (&x == &ziel || gleicherNummernkreis(m_entwurf, x, ziel)) && meldungVon(x, m_starter))
                    if (const QString wer = m_bearbeitetVon(x.id); !wer.isEmpty()) {
                        text += QStringLiteral("\n\n")
                                + tr("„%1“ wird gerade an %2 bearbeitet. Mit der neuen Nummer lässt sich erst speichern, wenn dort die "
                                     "Seite verlassen ist.")
                                      .arg(anzeigeTitel(x, i), wer);
                        break;
                    }
            if ((m_frage ? m_frage(text) : Systemmeldung::question(this, tr("Startnummer für WDSF-Turnier"), text) == QMessageBox::Yes)
                && setzeStartnummer(m_entwurf, ziel, m_starter, neu))
                m_umnummern[turnier] = neu;
        }
    for (Meldung &m : ziel.meldungen)
        if (m.starterId == m_starter)
            m.sonderstart = art;
    // bisher geplante Zustände behalten
    std::vector<Checkinzeile> alt = m_zeilen;
    m_zeilen = meldungenZumCheckin(m_entwurf, m_bereich, m_starter);
    for (Checkinzeile &z : m_zeilen)
        for (const Checkinzeile &a : alt)
            if (a.turnier == z.turnier)
                z.anwesenheit = a.anwesenheit;
    fuelle();
    zeigeHinweise();
    fuelleStartbuch(); // jetzt auch der Abgleich mit der ESV
    return true;
}

int PaarCheckinDialog::kopien() const { return m_kopien->value(); }

QList<Dokument> PaarCheckinDialog::startnummernDokumente() const
{
    QList<Dokument> docs;
    std::set<std::pair<std::string, int>> gedruckt; // Tag (nur je Turniertag), Nummer
    for (const Checkinzeile &c : m_zeilen) {
        if (c.anwesenheit != Anwesenheit::Anwesend)
            continue;
        // Jede Nummer in ihrer Reichweite nur einmal
        const std::string tag = m_v.startnummernModus == StartnummernModus::JeTag
                                    ? nummerntag(m_v, m_v.turniere[static_cast<size_t>(c.turnier)])
                                    : std::string();
        if (!gedruckt.emplace(tag, c.startnummer).second && m_v.startnummernModus != StartnummernModus::JeTurnier)
            continue;
        Startnummernauftrag a;
        a.turnierIndex = c.turnier;
        a.auswahl = Startnummernauftrag::Auswahl::Einzeln;
        a.nummer = c.startnummer;
        a.kopien = kopien();
        a.kopf = qs(m_v.titel);
        a.sprache = druckSprache(); // gespeicherte Drucksprache wie die übrigen Druckwege
        docs << startnummern(m_v, a);
    }
    return docs;
}

// --- Dialog je Wertungsrichter ------------------------------------------------------

WrCheckinDialog::WrCheckinDialog(Veranstaltung &v, const std::string &tag, int wertungsrichterId, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_tag(tag)
    , m_wr(wertungsrichterId)
{
    const Wertungsrichter *w = findeWertungsrichter(v, wertungsrichterId);
    setWindowTitle(tr("Check-in Wertungsrichter – %1").arg(w ? qs(w->name) : QString()));
    auto *l = new QVBoxLayout(this);
    auto *kopf = new QLabel(this);
    kopf->setTextFormat(Qt::RichText);
    if (w)
        kopf->setText(tr("<b>%1 %2</b><br>%3%4")
                          .arg(qs(w->kennung).toHtmlEscaped(), qs(w->name).toHtmlEscaped(), qs(vereinOderNation(w->verein)).toHtmlEscaped(),
                               (w->verbandsId.empty() ? QString() : QStringLiteral(" · ") + qs(w->verbandsId).toHtmlEscaped())
                                   + (w->wdsfId.empty() ? QString() : QStringLiteral(" · WDSF ") + qs(w->wdsfId).toHtmlEscaped())));
    QStringList einsaetze;
    for (const WrCheckinzeile &z : wertungsrichterZumCheckin(v, tag))
        if (z.wertungsrichterId == wertungsrichterId)
            for (int t : z.turniere)
                einsaetze << QStringLiteral("• ") + anzeigeTitel(v.turniere[static_cast<size_t>(t)], t);
    auto *einsatz = new QLabel(einsaetze.isEmpty() ? tr("An diesem Tag nicht eingesetzt.")
                                                   : tr("Einsätze am %1:\n%2").arg(datumText(tag), einsaetze.join(QLatin1Char('\n'))),
                               this);
    einsatz->setWordWrap(true);
    m_zustand = new QLabel(this);
    m_meldung = new QLabel(this);
    m_meldung->setObjectName(QStringLiteral("warnung"));
    m_meldung->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(this);
    auto *ein = knoepfe->addButton(tr("&Einchecken"), QDialogButtonBox::AcceptRole);
    auto *aus = knoepfe->addButton(tr("&Auschecken"), QDialogButtonBox::ActionRole);
    aus->setToolTip(tr("Vermerkt den Wertungsrichter für diesen Tag als abgemeldet (gegangen oder abgesagt). "
                       "Erneutes Einchecken ist jederzeit möglich."));
    m_schliessen = knoepfe->addButton(QDialogButtonBox::Cancel);
    ein->setDefault(true);
    l->addWidget(kopf);
    l->addWidget(einsatz);
    l->addWidget(m_zustand);
    l->addWidget(m_meldung);
    l->addStretch();
    l->addWidget(knoepfe);
    resize(440, 260);
    connect(ein, &QPushButton::clicked, this, [this] { schliesseAb(WrAnwesenheit::Anwesend); });
    connect(aus, &QPushButton::clicked, this, [this] { schliesseAb(WrAnwesenheit::Abgemeldet); });
    m_bedienung = {ein, aus};
    m_warten = new Checkinwarten(this);
    connect(m_warten, &Checkinwarten::fertig, this, &QDialog::accept);
    connect(m_warten, &Checkinwarten::abgelehnt, this, [this](const QString &grund) {
        for (QWidget *w : std::as_const(m_bedienung))
            w->setEnabled(true);
        m_schliessen->setText(schliessenText(false));
        zeigeZustand();
        m_meldung->setText(tr("Nicht gespeichert: %1").arg(kernText(grund)));
    });
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    zeigeZustand();
}

static Checkinbuchung wrBuchung(const Veranstaltung &v, int wr, const std::string &tag, WrAnwesenheit z, const Checkinuhr &uhr)
{
    Checkinbuchung b;
    b.wertungsrichterId = wr;
    b.tag = tag;
    b.zeitpunkt = jetztVon(uhr);
    b.wrVorher = wrAnwesenheit(v, wr, tag);
    b.wrNeu = z;
    return b;
}

void WrCheckinDialog::schliesseAb(WrAnwesenheit z)
{
    QString f;
    if (!m_weg) {
        if (setze(z, &f))
            accept();
        else
            m_meldung->setText(f);
        return;
    }
    if (m_warten->wartet())
        return;
    if (m_tag.empty()) {
        m_meldung->setText(tr("Wertungsrichter checken je Tag ein: bitte einen Tag oder ein Turnier als Arbeitsbereich wählen."));
        return;
    }
    const Checkinbuchung b = wrBuchung(m_v, m_wr, m_tag, z, m_uhr);
    if (b.wrVorher == z) {
        accept();
        return;
    }
    for (QWidget *w : std::as_const(m_bedienung))
        w->setEnabled(false);
    m_schliessen->setText(schliessenText(true));
    m_meldung->setText(tr("Wird an den Hauptrechner übertragen …"));
    if (!m_warten->stelle(m_weg, b, [this, z] { return wrAnwesenheit(m_v, m_wr, m_tag) == z; }, &f)) {
        for (QWidget *w : std::as_const(m_bedienung))
            w->setEnabled(true);
        m_schliessen->setText(schliessenText(false));
        m_meldung->setText(f);
    }
}

void WrCheckinDialog::zeigeZustand()
{
    std::string seit;
    const WrAnwesenheit z = wrAnwesenheit(m_v, m_wr, m_tag, &seit);
    m_zustand->setText(tr("Stand: %1").arg(wrZustandText(z, seit)));
}

bool WrCheckinDialog::setze(WrAnwesenheit z, QString *fehler)
{
    const std::string e = checkeWrEin(m_v, m_wr, m_tag, z, jetztVon(m_uhr));
    if (fehler)
        *fehler = qs(e);
    zeigeZustand();
    return e.empty();
}

bool WrCheckinDialog::einchecken(QString *fehler) { return setze(WrAnwesenheit::Anwesend, fehler); }
bool WrCheckinDialog::auschecken(QString *fehler) { return setze(WrAnwesenheit::Abgemeldet, fehler); }
void WrCheckinDialog::setzeHinweis(const QString &text) { m_meldung->setText(text); }

// --- Liste im geführten Ablauf --------------------------------------------------------

WrAnwesenheitsliste::WrAnwesenheitsliste(int nebeneinander, QWidget *eltern)
    : QWidget(eltern)
    , m_nebeneinander(std::max(1, nebeneinander))
    , m_warten(new Checkinwarten(this))
{
    setObjectName(QStringLiteral("wrAnwesenheitsliste"));
    setToolTip(tr("Gilt für den ganzen Turniertag, auch für die anderen Turniere dieser Wertungsrichter."));
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(abstand::kEng);
    m_platz = new QVBoxLayout;
    l->addLayout(m_platz);
    m_meldung = new QLabel(this);
    m_meldung->setObjectName(QStringLiteral("warnung"));
    m_meldung->setTextFormat(Qt::PlainText);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    l->addWidget(m_meldung);
    m_alle = new QPushButton(tr("Alle offenen anwesend"), this);
    m_alle->setAutoDefault(false);
    m_alle->setAccessibleName(tr("Alle offenen Wertungsrichter als anwesend vermerken"));
    l->addWidget(m_alle, 0, Qt::AlignLeft);
    connect(m_alle, &QPushButton::clicked, this, [this] {
        std::vector<int> offen;
        for (const Zeile &z : std::as_const(m_zeilen))
            if (wrAnwesenheit(*m_v, z.wertungsrichterId, m_tag) == WrAnwesenheit::Offen)
                offen.push_back(z.wertungsrichterId);
        buche(offen, WrAnwesenheit::Anwesend);
    });
    // Eingereiht: Die Bestätigung kommt mitten aus der Übernahme des neuen Stands.
    connect(m_warten, &Checkinwarten::fertig, this, [this] { stelleNaechste(); }, Qt::QueuedConnection);
    connect(m_warten, &Checkinwarten::abgelehnt, this, [this](const QString &grund) {
        m_rest.clear();
        sperre(false);
        melde(tr("Nicht gespeichert: %1").arg(kernText(grund)));
    });
}

void WrAnwesenheitsliste::zeige(Veranstaltung &v, const std::string &tag, const QList<Zeile> &zeilen)
{
    m_v = &v;
    if (!std::exchange(m_gebaut, true) || tag != m_tag || zeilen != m_zeilen) { // sonst bleiben die Felder stehen (Tastaturfokus)
        m_tag = tag;
        m_zeilen = zeilen;
        m_auswahl.clear();
        melde({});
        if (m_feld) {
            m_feld->hide();
            m_feld->deleteLater(); // vielleicht meldet gerade eines dieser Felder die Änderung
        }
        m_feld = new QWidget(this);
        auto *g = new QGridLayout(m_feld);
        g->setContentsMargins(0, 0, 0, 0);
        g->setHorizontalSpacing(abstand::kMittel);
        g->setVerticalSpacing(abstand::kEng);
        qsizetype breite = 1;
        for (const Zeile &z : zeilen)
            breite = std::max(breite, z.spalten.size() + 1);
        const int hoehe = (static_cast<int>(zeilen.size()) + m_nebeneinander - 1) / m_nebeneinander;
        for (int i = 0; i < zeilen.size(); ++i) {
            const Zeile &z = zeilen[i];
            const int reihe = i % hoehe, erste = i / hoehe * static_cast<int>(breite);
            for (int s = 0; s < z.spalten.size(); ++s) {
                auto *text = new QLabel(z.spalten[s], m_feld);
                text->setTextFormat(Qt::PlainText);
                if (s > 0) { // die Kennung bleibt schmal
                    text->setWordWrap(true);
                    g->setColumnStretch(erste + s, s == 1 || s == 2 ? 2 : 1);
                }
                g->addWidget(text, reihe, erste + s);
            }
            if (tag.empty())
                continue;
            auto *box = new QComboBox(m_feld);
            for (const WrAnwesenheit a : {WrAnwesenheit::Offen, WrAnwesenheit::Anwesend, WrAnwesenheit::Abgemeldet})
                box->addItem(wrZustandText(a, {}), static_cast<int>(a));
            box->setAccessibleName(tr("Anwesenheit: %1").arg(z.spalten.mid(0, 2).join(u' ')));
            connect(box, &QComboBox::activated, this, [this, box, id = z.wertungsrichterId] {
                buche({id}, static_cast<WrAnwesenheit>(box->currentData().toInt()));
            });
            m_auswahl.insert(z.wertungsrichterId, box);
            g->addWidget(box, reihe, erste + static_cast<int>(breite) - 1);
        }
        m_platz->addWidget(m_feld);
        m_feld->setEnabled(!m_warten->wartet());
    }
    m_alle->setVisible(!tag.empty() && !zeilen.isEmpty());
    zeigeStand();
}

bool WrAnwesenheitsliste::allesAnwesend() const
{
    return std::all_of(m_zeilen.begin(), m_zeilen.end(), [this](const Zeile &z) {
        return wrAnwesenheit(*m_v, z.wertungsrichterId, m_tag) == WrAnwesenheit::Anwesend;
    });
}

void WrAnwesenheitsliste::zeigeStand()
{
    if (!m_v)
        return;
    bool offen = false;
    for (auto it = m_auswahl.cbegin(); it != m_auswahl.cend(); ++it) {
        std::string seit;
        const WrAnwesenheit z = wrAnwesenheit(*m_v, it.key(), m_tag, &seit);
        offen = offen || z == WrAnwesenheit::Offen;
        it.value()->setCurrentIndex(it.value()->findData(static_cast<int>(z)));
        it.value()->setToolTip(wrZustandText(z, seit) + u'\n' + toolTip());
    }
    m_alle->setEnabled(offen && !m_warten->wartet());
}

void WrAnwesenheitsliste::standNeu()
{
    m_warten->standNeu();
    if (!m_warten->wartet())
        zeigeStand();
}

bool WrAnwesenheitsliste::ergebnis(const QString &kennung, bool gebucht, const QString &grund)
{
    return m_warten->ergebnis(kennung, gebucht, grund);
}

void WrAnwesenheitsliste::buche(const std::vector<int> &ids, WrAnwesenheit z)
{
    if (!m_v || m_tag.empty() || m_warten->wartet() || !m_rest.empty())
        return;
    melde({});
    if (m_weg) {
        m_rest = ids;
        m_ziel = z;
        m_fokus = focusWidget();
        stelleNaechste();
        return;
    }
    bool neu = false;
    for (const int id : ids) {
        const Checkinbuchung b = wrBuchung(*m_v, id, m_tag, z, m_uhr);
        if (b.wrVorher == z)
            continue;
        if (const std::string f = bucheCheckin(*m_v, b); !f.empty()) {
            melde(kernText(f));
            break;
        }
        neu = true;
    }
    zeigeStand();
    if (neu)
        emit gebucht();
}

void WrAnwesenheitsliste::stelleNaechste()
{
    while (!m_rest.empty()) {
        const int id = m_rest.front();
        m_rest.erase(m_rest.begin());
        const Checkinbuchung b = wrBuchung(*m_v, id, m_tag, m_ziel, m_uhr);
        if (b.wrVorher == m_ziel)
            continue;
        QString f;
        sperre(true);
        melde(tr("Wird an den Hauptrechner übertragen …"));
        if (m_warten->stelle(m_weg, b, [this, id, tag = m_tag, z = m_ziel] { return wrAnwesenheit(*m_v, id, tag) == z; }, &f))
            return;
        m_rest.clear();
        sperre(false);
        melde(f);
        return;
    }
    melde({});
    sperre(false);
    emit uebertragen();
}

void WrAnwesenheitsliste::sperre(bool an)
{
    const bool gesperrt = m_feld && !m_feld->isEnabled();
    if (m_feld)
        m_feld->setEnabled(!an);
    m_alle->setEnabled(!an);
    if (an) {
        if (!gesperrt)
            m_ausweich = window()->focusWidget();
        return;
    }
    zeigeStand();
    if (m_fokus && (!window()->focusWidget() || window()->focusWidget() == m_ausweich)) // seitdem nichts anderes angewählt
        m_fokus->setFocus();
    m_fokus.clear();
}

void WrAnwesenheitsliste::melde(const QString &text)
{
    m_meldung->setText(text);
    m_meldung->setVisible(!text.isEmpty());
}

// --- Fenster -------------------------------------------------------------------------

CheckinFenster::CheckinFenster(Veranstaltung &v, std::function<void()> geaendert,
                               std::function<void(const QList<Dokument> &)> vorschau, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_geaendert(std::move(geaendert))
    , m_vorschau(std::move(vorschau))
{
    setWindowTitle(tr("Check-in"));
    // Randloses Band mit der Zahl des Arbeitsbereichs, darunter die Arbeitsfläche.
    auto *rahmen = new QVBoxLayout(this);
    rahmen->setContentsMargins(0, 0, 0, 0);
    rahmen->setSpacing(0);
    auto *band = new Kopfband(this);
    auto *bl = new QHBoxLayout(band);
    bl->setContentsMargins(abstand::kGruppe, abstand::kKlein, abstand::kGruppe, abstand::kKlein);
    m_zahl = new QLabel(band);
    m_zahl->setTextFormat(Qt::RichText);
    m_zahl->setAccessibleName(tr("Stand des Check-ins"));
    bl->addWidget(m_zahl, 1);
    rahmen->addWidget(band);
    auto *l = new QVBoxLayout;
    l->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
    l->setSpacing(abstand::kKlein);
    rahmen->addLayout(l, 1);
    auto *form = new QFormLayout;
    m_bereichWahl = new QComboBox(this);
    m_bereichWahl->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); // Titel und Stand können lang sein
    m_bereichWahl->setMinimumContentsLength(24);
    m_bereichWahl->setAccessibleName(tr("Arbeitsbereich für den Check-in"));
    // Seltene Einstellungen treten zurück (UX-Prüfung B13): eigener kleiner Dialog
    // hinter „Einstellungen …“ neben dem Arbeitsbereich. B25: gewöhnlicher Knopf wie die
    // übrigen, aber weder default noch autoDefault, damit die Eingabetaste im Suchfeld
    // (Handscanner) ihn nie auslöst; er nimmt auch keinen Tastaturfokus per Tab.
    m_einstellungenKnopf = knopf(tr("Einstellungen …"), this);
    m_einstellungenKnopf->setAutoDefault(false);
    m_einstellungenKnopf->setDefault(false);
    m_einstellungenKnopf->setFocusPolicy(Qt::ClickFocus);
    m_einstellungenKnopf->setAccessibleName(tr("Check-in-Einstellungen"));
    auto *bereichZeile = new QHBoxLayout;
    bereichZeile->addWidget(m_bereichWahl, 1);
    // Wer noch fehlt (R2-UX-8). Ohne Eingabetaste und Tab-Fokus wie die Knöpfe daneben.
    m_nurOffene = new QCheckBox(tr("Nur &offene"), this);
    m_nurOffene->setFocusPolicy(Qt::ClickFocus);
    m_nurOffene->setToolTip(tr("Nur wer im Arbeitsbereich noch eine offene Meldung hat"));
    bereichZeile->addWidget(m_nurOffene);
    bereichZeile->addWidget(m_einstellungenKnopf);
    // Übersicht Startgeld (Soll/bezahlt/offen je Starter); wie „Einstellungen …“
    // nie von der Eingabetaste des Scanners ausgelöst.
    m_startgeldKnopf = knopf(tr("Startgeld …"), this);
    m_startgeldKnopf->setAutoDefault(false);
    m_startgeldKnopf->setDefault(false);
    m_startgeldKnopf->setFocusPolicy(Qt::ClickFocus);
    m_startgeldKnopf->setAccessibleName(tr("Startgeld-Übersicht"));
    bereichZeile->addWidget(m_startgeldKnopf);
    connect(m_startgeldKnopf, &QPushButton::clicked, this, [this] { oeffneStartgeld(); });
    form->addRow(tr("Arbeitsbereich"), bereichZeile);
    m_einstellungen = new QDialog(this);
    m_einstellungen->setWindowTitle(tr("Check-in-Einstellungen"));
    auto *el0 = new QVBoxLayout(m_einstellungen);
    auto *el = new QFormLayout;
    m_nachmeldung = new QComboBox(m_einstellungen);
    m_nachmeldung->addItems({tr("nicht erlauben"), tr("erlauben und direkt einchecken"), tr("erlauben, nur eintragen")});
    m_entschuldigte = new QCheckBox(tr("Einchecken bereits entschuldigter Paare erlauben"), m_einstellungen);
    el->addRow(tr("Nachmeldungen"), m_nachmeldung);
    el->addRow(QString(), m_entschuldigte);
    el0->addLayout(el);
    m_einstellungenHinweis = new QLabel(tr("Änderungen gelten sofort für die ganze Veranstaltung."), m_einstellungen);
    m_einstellungenHinweis->setObjectName(QStringLiteral("hinweis"));
    m_einstellungenHinweis->setWordWrap(true);
    el0->addWidget(m_einstellungenHinweis);
    auto *einstKnoepfe = new QDialogButtonBox(m_einstellungen);
    einstKnoepfe->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    el0->addWidget(einstKnoepfe);
    connect(einstKnoepfe, &QDialogButtonBox::rejected, m_einstellungen, &QDialog::reject);
    connect(m_einstellungenKnopf, &QPushButton::clicked, this, [this] { m_einstellungen->open(); });
    connect(m_einstellungen, &QDialog::finished, this, [this] { m_suche->setFocus(); });
    m_modus = new QTabBar(this);
    m_modus->addTab(tr("&Paare"));
    m_modus->addTab(tr("&Wertungsrichter"));
    m_modus->setDrawBase(false);
    m_modus->setAccessibleName(tr("Check-in-Modus"));
    m_suche = new QLineEdit(this);
    m_suche->setAccessibleName(tr("Check-in-Suche"));
    m_suche->setClearButtonEnabled(true);
    m_treffer = new QTableWidget(this);
    m_treffer->setAccessibleName(tr("Check-in-Trefferliste"));
    m_treffer->verticalHeader()->hide();
    m_treffer->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_treffer->setSelectionMode(QAbstractItemView::SingleSelection);
    m_treffer->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("ablaufstatus"));
    m_stand->setTextFormat(Qt::RichText);
    m_stand->setWordWrap(true);
    m_stand->setProperty("zustand", QStringLiteral("wartet")); // nur Meldungen, die eine Handlung verlangen
    m_stand->hide();
    m_verbindung = new QLabel(QString(), this);
    m_verbindung->setWordWrap(true);
    setzeBandrolle(m_verbindung, Farbrolle::Fehler, true, abstand::kKlein);
    m_verbindung->hide();
    l->addWidget(m_verbindung);
    l->addLayout(form);
    l->addWidget(m_modus);
    l->addWidget(m_suche);
    m_bestaetigung = new QLabel(this);
    m_bestaetigung->setTextFormat(Qt::PlainText);
    setzeTextrolle(m_bestaetigung, Farbrolle::Erfolg, true);
    m_bestaetigung->hide();
    l->addWidget(m_bestaetigung);
    // Bleibt bis zum nächsten Paar stehen: Der Helfer muss es der Turnierleitung sagen.
    m_rundenhinweis = new QLabel(this);
    m_rundenhinweis->setObjectName(QStringLiteral("warnung"));
    m_rundenhinweis->setTextFormat(Qt::PlainText);
    m_rundenhinweis->setWordWrap(true);
    m_rundenhinweis->hide();
    l->addWidget(m_rundenhinweis);
    connect(m_suche, &QLineEdit::textEdited, m_bestaetigung, &QWidget::hide);
    m_leer = new Umbruchtext(this); // Text: suche()
    m_leer->setObjectName(QStringLiteral("warnung"));
    m_leer->hide();
    l->addWidget(m_leer);
    l->addWidget(m_treffer, 1);
    l->addWidget(m_stand);
    resize(820, 560);

    fuelleBereiche();
    m_nachmeldung->setCurrentIndex(static_cast<int>(v.checkin.nachmeldung));
    m_entschuldigte->setChecked(v.checkin.entschuldigteEinchecken);
    connect(m_bereichWahl, &QComboBox::currentIndexChanged, this, [this] { suche(m_suche->text()); });
    connect(m_nurOffene, &QCheckBox::toggled, this, [this] { suche(m_suche->text()); });
    connect(m_modus, &QTabBar::currentChanged, this, [this] {
        suche(m_suche->text());
        m_suche->setFocus();
    });
    connect(m_nachmeldung, &QComboBox::activated, this, [this](int i) {
        m_v.checkin.nachmeldung = static_cast<Nachmeldemodus>(i);
        if (m_geaendert)
            m_geaendert();
    });
    connect(m_entschuldigte, &QCheckBox::toggled, this, [this](bool an) {
        m_v.checkin.entschuldigteEinchecken = an;
        if (m_geaendert)
            m_geaendert();
    });
    // Nur Anzeige beim Tippen; geöffnet wird erst mit der Eingabetaste (sonst
    // träfe der Scanner bei „TZ-S-1“ schon vor „TZ-S-12“).
    connect(m_suche, &QLineEdit::textChanged, this, &CheckinFenster::suche);
    connect(m_suche, &QLineEdit::returnPressed, this, &CheckinFenster::bestaetigeEingabe);
    connect(m_treffer, &QTableWidget::cellActivated, this, [this](int z, int) { oeffneZeile(z); });
    // Unter macOS löst die Eingabetaste in einer Tabelle kein „activated“ aus.
    for (int taste : {int(Qt::Key_Return), int(Qt::Key_Enter)}) {
        auto *k = new QShortcut(QKeySequence(taste), m_treffer, nullptr, nullptr, Qt::WidgetShortcut);
        connect(k, &QShortcut::activated, this, [this] {
            if (m_treffer->currentRow() >= 0)
                oeffneZeile(m_treffer->currentRow());
        });
    }
    m_suche->installEventFilter(this);
    m_suche->setFocus();
    suche(QString());
}

void CheckinFenster::fuelleBereiche()
{
    m_bereichWahl->clear();
    m_bereichWahl->addItem(tr("Alle Tage"), QStringList{QString(), QStringLiteral("-1")});
    for (const std::string &tag : turniertage(m_v))
        m_bereichWahl->addItem(tr("Tag %1").arg(datumText(tag)), QStringList{qs(tag), QStringLiteral("-1")});
    for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i)
        m_bereichWahl->addItem(tr("Turnier: %1").arg(titelMitTermin(m_v, i)),
                               QStringList{QString(), QString::number(i), QString::number(m_v.turniere[static_cast<size_t>(i)].id)});
}

// Starterbezeichnung (Schritt 8): nur wenn alle Turniere des gewählten Bereichs
// (Turnier, Tag, alle Tage) dieselbe abweichende Bezeichnung tragen; gemischte
// Bereiche und Einzel bleiben bei „Paar“.
QString CheckinFenster::starterImBereich(const QString &text) const
{
    std::vector<const Turnier *> turniere;
    for (int i : turniereImBereich(m_v, bereich()))
        if (i >= 0 && i < static_cast<int>(m_v.turniere.size()))
            turniere.push_back(&m_v.turniere[static_cast<std::size_t>(i)]);
    return starterTextGemeinsam(m_v, turniere, text);
}

Checkinbereich CheckinFenster::bereich() const
{
    const QStringList d = m_bereichWahl->currentData().toStringList();
    return {d.value(0).toStdString(), d.value(1, QStringLiteral("-1")).toInt()};
}

void CheckinFenster::setzeBereich(const Checkinbereich &b)
{
    for (int i = 0; i < m_bereichWahl->count(); ++i) {
        const QStringList d = m_bereichWahl->itemData(i).toStringList();
        if (d.value(0).toStdString() == b.tag && d.value(1).toInt() == b.turnier) {
            m_bereichWahl->setCurrentIndex(i);
            return;
        }
    }
}

void CheckinFenster::setzeWrModus(bool an) { m_modus->setCurrentIndex(an ? 1 : 0); }
bool CheckinFenster::wrModus() const { return m_modus->currentIndex() == 1; }

void CheckinFenster::aktualisiere()
{
    const Checkinbereich b = bereich();
    const int turnierId = m_bereichWahl->currentData().toStringList().value(2).toInt();
    QSignalBlocker sperre(m_bereichWahl);
    fuelleBereiche();
    if (b.turnier >= 0) {
        // Ein Turnier bleibt auch nach dem Umsortieren dasselbe.
        for (int i = 0; i < m_bereichWahl->count(); ++i)
            if (m_bereichWahl->itemData(i).toStringList().value(2).toInt() == turnierId)
                m_bereichWahl->setCurrentIndex(i);
    } else {
        setzeBereich(b);
    }
    const QSignalBlocker nachmeldung(m_nachmeldung), entschuldigte(m_entschuldigte);
    m_nachmeldung->setCurrentIndex(static_cast<int>(m_v.checkin.nachmeldung));
    m_entschuldigte->setChecked(m_v.checkin.entschuldigteEinchecken);
    suche(m_suche->text());
    if (m_startgeldFenster)
        m_startgeldFenster->aktualisiere();
    if (m_paarDialog)
        m_paarDialog->standNeu();
    if (m_wrDialog)
        m_wrDialog->warten()->standNeu();
}

void CheckinFenster::setzeCheckinweg(Checkinweg w)
{
    m_weg = std::move(w);
    for (QWidget *x : {static_cast<QWidget *>(m_nachmeldung), static_cast<QWidget *>(m_entschuldigte)})
        x->setEnabled(!m_weg);
    const QString nurAnsicht = m_weg ? tr("An diesem Arbeitsplatz nur zur Ansicht; geändert wird am Hauptrechner.") : QString();
    m_einstellungenKnopf->setToolTip(nurAnsicht);
    m_einstellungenHinweis->setText(m_weg ? nurAnsicht : tr("Änderungen gelten sofort für die ganze Veranstaltung."));
}

void CheckinFenster::setzeVerbunden(bool an, const QString &grund)
{
    m_verbindung->setText(!grund.isEmpty() ? grund
                                           : tr("Keine Verbindung zum Hauptrechner. Ankommende auf Papier notieren und später nachtragen. "
                                                "Das Programm verbindet sich von selbst wieder."));
    if (an == m_verbunden)
        return;
    m_verbunden = an;
    m_verbindung->setVisible(!an);
    // Eine gestellte Buchung geht nach dem Wiederverbinden von selbst noch hinaus.
    const QString text = an ? tr("Wird an den Hauptrechner übertragen …")
                            : tr("Noch nicht gespeichert. Der Check-in ist vorgemerkt und wird übertragen, sobald die Verbindung wieder steht. Schließen nimmt ihn nicht zurück.");
    if (m_paarDialog && m_paarDialog->warten()->wartet())
        m_paarDialog->setzeHinweis(text);
    if (m_wrDialog && m_wrDialog->warten()->wartet())
        m_wrDialog->setzeHinweis(text);
}

bool CheckinFenster::checkinErgebnis(const QString &kennung, bool gebucht, const QString &grund, QString *wer)
{
    const QString name = m_gestellt.take(kennung);
    if (wer)
        *wer = name;
    if (gebucht)
        m_ungesichert = !grund.isEmpty(); // vor ergebnis(): Das schließt den Dialog und bestätigt
    if ((m_paarDialog && m_paarDialog->warten()->ergebnis(kennung, gebucht, grund))
        || (m_wrDialog && m_wrDialog->warten()->ergebnis(kennung, gebucht, grund)))
        return true;
    if (gebucht && !name.isEmpty())
        bestaetige(name); // Fenster vorher geschlossen
    return false;
}

Checkinweg CheckinFenster::wegFuer(const QString &wer)
{
    return [this, wer](const Checkinbuchung &b, QString *fehler) {
        if (!m_weg(b, fehler))
            return false;
        m_gestellt.insert(qs(b.kennung), wer);
        return true;
    };
}

void CheckinFenster::bestaetige(const QString &wer, const QString &rundenhinweis)
{
    m_bestaetigung->setText(m_ungesichert ? tr("Gebucht, aber am Hauptrechner nicht gespeichert: %1").arg(wer) : tr("Gespeichert: %1").arg(wer));
    setzeTextrolle(m_bestaetigung, m_ungesichert ? Farbrolle::Fehler : Farbrolle::Erfolg, true);
    m_bestaetigung->show();
    m_rundenhinweis->setText(rundenhinweis);
    m_rundenhinweis->setVisible(!rundenhinweis.isEmpty());
}

void CheckinFenster::reject()
{
    if (isWindow()) {
        QDialog::reject();
        return;
    }
    m_suche->clear();
    m_suche->setFocus();
}

void CheckinFenster::zahlungNichtGebucht(const std::string &kennung, const QString &grund, bool unbestaetigt)
{
    if (m_paarDialog && m_paarDialog->startgeldBereich())
        m_paarDialog->startgeldBereich()->zahlungAbgelehnt(kennung, grund, unbestaetigt);
    if (m_startgeldFenster)
        m_startgeldFenster->zahlungAbgelehnt(kennung, grund, unbestaetigt);
}

void CheckinFenster::suche(const QString &text)
{
    m_modus->setTabText(0, starterImBereich(tr("&Paare"))); // Starterbezeichnung des Bereichs
    melde(QString());
    m_leer->hide();
    m_aehnlich = false;
    zeigeZahl();
    beschrifteBereiche();
    m_nurOffene->setVisible(!wrModus()); // die Wertungsrichter haben ihren eigenen Stand je Zeile
    if (wrModus() && !leseCheckincode(text.toStdString()).art) {
        sucheWertungsrichter(text);
        return;
    }
    m_suche->setPlaceholderText(tr("Name, Verein, Startnummer, Verbands-ID oder gescannter Code – Pfeil runter zu den "
                                   "Treffern, Eingabe öffnet"));
    m_treffer->setColumnCount(7);
    m_treffer->setHorizontalHeaderLabels({tr("Nr."), starterImBereich(tr("Paar")), tr("Verein"), tr("IDs"), tr("Check-in"),
                                          tr("Startgeld offen"), tr("Art, Tag")});
    m_treffer->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);
    m_treffer->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    const bool mitStartgeld = startgeldGenutzt(m_v);
    m_treffer->setColumnHidden(5, !mitStartgeld);
    m_treffer->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_treffer->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_treffer->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_treffer->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Interactive);
    m_treffer->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    const Checkinbereich b = bereich();
    std::vector<Checkintreffer> treffer;
    if (text.trimmed().isEmpty()) {
        // ohne Eingabe: alle Paare des Bereichs
        for (const Starter &s : m_v.starter) {
            Checkintreffer t;
            t.starterId = s.id;
            for (const Checkinzeile &z : meldungenZumCheckin(m_v, b, s.id))
                t.startnummern.push_back(z.startnummer);
            if (t.startnummern.empty())
                continue;
            std::sort(t.startnummern.begin(), t.startnummern.end());
            t.startnummern.erase(std::unique(t.startnummern.begin(), t.startnummern.end()), t.startnummern.end());
            treffer.push_back(t);
        }
        sortiereTreffer(m_v, treffer);
    } else {
        treffer = sucheZumCheckin(m_v, b, text.toStdString());
        m_aehnlich = !treffer.empty() && treffer.front().aehnlich;
    }
    // Ein gescannter Code öffnet immer, auch wenn das Paar schon da ist.
    size_t ausgeblendet = 0;
    if (m_nurOffene->isChecked())
        ausgeblendet = std::erase_if(treffer, [&](const Checkintreffer &t) {
            if (t.perCode || t.wertungsrichterId)
                return false;
            const auto zeilen = meldungenZumCheckin(m_v, b, t.starterId);
            return std::none_of(zeilen.begin(), zeilen.end(), [](const Checkinzeile &z) { return z.anwesenheit == Anwesenheit::Offen; });
        });
    m_aehnlich = m_aehnlich && !treffer.empty();
    const Tabellenaufbau aufbau(m_treffer);
    m_treffer->setRowCount(static_cast<int>(treffer.size()));
    for (int z = 0; z < static_cast<int>(treffer.size()); ++z) {
        const Checkintreffer &t = treffer[static_cast<size_t>(z)];
        if (t.wertungsrichterId) {
            // gescannter Code eines Wertungsrichters
            const Wertungsrichter *w = findeWertungsrichter(m_v, t.wertungsrichterId);
            std::string seit;
            const WrAnwesenheit za = wrAnwesenheit(m_v, t.wertungsrichterId, checkintag(m_v, b), &seit);
            auto *erste = fest(w ? qs(w->kennung) : QString());
            erste->setData(Qt::UserRole, t.wertungsrichterId);
            erste->setData(Qt::UserRole + 1, QStringLiteral("W"));
            m_treffer->setItem(z, 0, erste);
            m_treffer->setItem(z, 1, fest(w ? tr("Wertungsrichter %1").arg(qs(w->name)) : QString()));
            m_treffer->setItem(z, 2, fest(w ? qs(vereinOderNation(w->verein)) : QString()));
            m_treffer->setItem(z, 3, fest(kernText(t.hinweis)));
            m_treffer->setItem(z, 4, fest(wrZustandText(za, seit)));
            continue;
        }
        const Starter *s = findeStarter(m_v, t.starterId);
        QStringList nr;
        for (int n : t.startnummern)
            nr << QString::number(n);
        int da = 0, alle = 0;
        std::string frueheste;
        bool einheitlich = true; // alle Meldungen des Paares im selben Zustand
        Anwesenheit erster = Anwesenheit::Offen;
        for (const Checkinzeile &c : meldungenZumCheckin(m_v, b, t.starterId)) {
            if (alle == 0)
                erster = c.anwesenheit;
            einheitlich = einheitlich && c.anwesenheit == erster;
            ++alle;
            da += c.anwesenheit == Anwesenheit::Anwesend;
            if (!c.eingechecktUm.empty() && (frueheste.empty() || c.eingechecktUm < frueheste))
                frueheste = c.eingechecktUm;
        }
        auto *erste = fest(nr.join(QStringLiteral(", ")));
        erste->setData(Qt::UserRole, t.starterId);
        erste->setData(Qt::UserRole + 1, QStringLiteral("S"));
        m_treffer->setItem(z, 0, erste);
        m_treffer->setItem(z, 1, fest(!s ? QString() : s->gesperrt ? tr("(gesperrt) %1").arg(paarName(*s)) : paarName(*s)));
        m_treffer->setItem(z, 2, fest(s ? qs(vereinOderNation(s->verein)) : QString()));
        m_treffer->setItem(z, 3, fest(!t.hinweis.empty() ? kernText(t.hinweis) : s ? ids(*s) : QString()));
        // Eine Sprechweise (UX-Prüfung B13): „offen“, „anwesend 18:16“, bei
        // gemischtem Stand mehrerer Meldungen „1 von 2 anwesend“.
        QString stand;
        if (alle == 0)
            stand = QStringLiteral("–");
        else if (einheitlich && erster == Anwesenheit::Anwesend) {
            stand = seitText(frueheste);
            if (stand.isEmpty())
                stand = zustandText(Anwesenheit::Anwesend);
        } else if (einheitlich)
            stand = zustandText(erster);
        else
            stand = tr("%1 von %2 anwesend").arg(da).arg(alle);
        m_treffer->setItem(z, 4, fest(stand));
        if (mitStartgeld) {
            const Cent o = startgeldDesStarters(m_v, t.starterId).offen;
            auto *geld = fest(o > 0 ? anzeigeZahl(betragText(o)) : tr("–"));
            geld->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_treffer->setItem(z, 5, geld);
        }
    }
    // Dieselbe Nummer kann ein Paar und ein Solist tragen oder an zwei Tagen jemand anders:
    // Art und Tag zeigen, sobald es im Bereich mehr als eine Art oder einen Tag gibt.
    {
        std::set<StarterArt> arten;
        std::set<std::string> tage;
        for (int z = 0; z < static_cast<int>(treffer.size()); ++z) {
            const Checkintreffer &t = treffer[static_cast<size_t>(z)];
            const Starter *s = t.starterId ? findeStarter(m_v, t.starterId) : nullptr;
            if (!s)
                continue;
            arten.insert(s->art);
            std::map<std::string, int> eigene; // Tag → Nummer
            for (const Checkinzeile &c : meldungenZumCheckin(m_v, b, t.starterId)) {
                const Turnier &x = m_v.turniere[static_cast<size_t>(c.turnier)];
                const Meldung *m = meldungVon(x, t.starterId);
                eigene.emplace(nummerntag(m_v, x), m ? m->startnummer : 0);
                tage.insert(nummerntag(m_v, x));
            }
            // Je Tag eine andere Nummer: dazuschreiben, welche wann gilt.
            const bool jeTag = m_v.startnummernModus == StartnummernModus::JeTag && t.startnummern.size() > 1;
            QStringList teile{s->art == StarterArt::Paar ? tr("Paar") : s->art == StarterArt::Einzel ? tr("Einzel") : tr("Team")};
            for (const auto &[tag, n] : eigene)
                teile << (jeTag ? tr("%1: Nr. %2").arg(tagFilterText(tag)).arg(n) : tagFilterText(tag));
            m_treffer->setItem(z, 6, fest(teile.join(QStringLiteral(", "))));
        }
        m_treffer->setColumnHidden(6, arten.size() < 2 && tage.size() < 2);
        if (arten.size() > 1)
            m_treffer->horizontalHeaderItem(1)->setText(tr("Name"));
    }
    // B25: Spalte „IDs“ nur, wenn mindestens ein Wert vorhanden ist.
    {
        bool idsDa = false;
        for (int z = 0; z < m_treffer->rowCount() && !idsDa; ++z)
            if (const QTableWidgetItem *i = m_treffer->item(z, 3))
                idsDa = !i->text().trimmed().isEmpty();
        m_treffer->setColumnHidden(3, !idsDa);
    }
    // Wen nur der Haken ausblendet, der ist gemeldet: Mit „Nichts gefunden“ schickte ihn der Helfer zur Turnierleitung (R4-CH-1).
    m_leer->setText(ausgeblendet > 0 ? tr("„Nur offene“ blendet hier aus, wer schon eingecheckt oder als fehlend vermerkt ist (%1). Zum Anzeigen den Haken entfernen.").arg(ausgeblendet)
                                     : tr("Nichts gefunden. Schreibweise prüfen oder „Alle Tage“ wählen. Wer nicht gemeldet ist, mit einem anderen Partner startet oder "
                                          "mit falschem Namen oder Verein geführt wird, geht zur Turnierleitung: Neue Paare und Stammdaten werden am Hauptrechner "
                                          "erfasst, danach findet die Suche sie hier."));
    m_leer->setVisible((treffer.empty() || ausgeblendet > 0) && !text.trimmed().isEmpty());
    if (m_aehnlich) {
        m_treffer->setCurrentCell(-1, -1); // nichts vorgewählt
        meldeAehnliche();
    } else if (m_treffer->rowCount()) {
        m_treffer->setCurrentCell(0, 0);
    }
}

// Zahl im Kopfband. Sie gilt für den ganzen Arbeitsbereich, nicht für die gerade gesuchten Zeilen.
void CheckinFenster::zeigeZahl()
{
    int da = 0, alle = 0;
    QStringList rest;
    if (wrModus()) {
        const std::string tag = checkintag(m_v, bereich());
        if (tag.empty()) {
            m_zahl->setText(tr("Wertungsrichter")); // welcher Tag fehlt, sagt die Meldung unter der Liste
            return;
        }
        const int turnier = bereich().turnier;
        const WrZusammenfassung s = wrZusammenfassung(m_v, tag, turnier);
        da = s.anwesend;
        alle = s.gesamt;
        rest << tr("Wertungsrichter anwesend");
        if (turnier >= 0)
            rest << tr("in diesem Turnier");
        rest << datumText(tag);
        if (s.abgemeldet)
            rest << tr("%1 abgemeldet").arg(s.abgemeldet);
    } else {
        int offen = 0, fehlen = 0;
        std::set<int> starter;
        for (int i : turniereImBereich(m_v, bereich()))
            for (const Meldung &m : m_v.turniere[static_cast<size_t>(i)].meldungen) {
                if (m.status == Meldestatus::Abgemeldet)
                    continue;
                ++alle;
                da += m.anwesenheit == Anwesenheit::Anwesend;
                offen += m.anwesenheit == Anwesenheit::Offen;
                fehlen += m.anwesenheit == Anwesenheit::FehltEntschuldigt || m.anwesenheit == Anwesenheit::FehltUnentschuldigt;
                starter.insert(m.starterId);
            }
        // Tanzt jemand mehrere Turniere, zählen die Meldungen; sonst sind es Paare.
        if (static_cast<int>(starter.size()) == alle)
            rest << starterImBereich(tr("Paare anwesend"));
        else
            rest << tr("Meldungen anwesend") << starterImBereich(tr("%1 Paare")).arg(starter.size());
        rest << (offen ? tr("%1 offen").arg(offen) : tr("keine offen"));
        if (fehlen)
            rest << fehlenText(fehlen);
    }
    m_zahl->setText(QStringLiteral("<span style='font-size:%1; font-weight:600'>%2</span>&nbsp; %3")
                        .arg(schriftmass(Schriftstufe::Zahl), tr("%1 von %2").arg(da).arg(alle).toHtmlEscaped(),
                             rest.join(QStringLiteral(" · ")).toHtmlEscaped()));
}

void CheckinFenster::meldeAehnliche()
{
    melde(tr("<b>Kein genauer Treffer.</b><br>Die Liste zeigt ähnliche Namen. Bitte den Namen vergleichen, mit Pfeil runter wählen und mit der "
             "Eingabetaste öffnen."));
}

// Je Turnier, was noch aussteht: in der Auswahl stehen alle Turniere untereinander.
void CheckinFenster::beschrifteBereiche()
{
    for (int n = 0; n < m_bereichWahl->count(); ++n) {
        const int i = m_bereichWahl->itemData(n).toStringList().value(1).toInt();
        if (i < 0 || i >= static_cast<int>(m_v.turniere.size()))
            continue;
        const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
        const Checkinstand s = checkinStand(t);
        QStringList rest;
        if (s.offen())
            rest << tr("%1 offen").arg(s.offen());
        if (s.fehlen)
            rest << fehlenText(s.fehlen);
        QString text = tr("Turnier: %1").arg(titelMitTermin(m_v, i));
        if (s.gesamt > 0)
            text += QStringLiteral(" · ") + (rest.isEmpty() ? tr("alle anwesend") : rest.join(QStringLiteral(", ")));
        if (m_bereichWahl->itemText(n) != text)
            m_bereichWahl->setItemText(n, text);
    }
}

void CheckinFenster::melde(const QString &text)
{
    m_stand->setText(text);
    m_stand->setVisible(!text.isEmpty());
}

void CheckinFenster::sucheWertungsrichter(const QString &text)
{
    m_suche->setPlaceholderText(tr("Nachname (Teil), Kennbuchstabe oder gescannter Code – Pfeil runter zu den Treffern, Eingabe öffnet"));
    m_treffer->setColumnCount(5);
    m_treffer->setHorizontalHeaderLabels({tr("WR"), tr("Name"), tr("Verein"), tr("Einsätze"), tr("Check-in")});
    m_treffer->setColumnHidden(5, false); // Spalte „Startgeld offen“ gibt es hier nicht
    m_treffer->setColumnHidden(3, false);
    m_treffer->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_treffer->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_treffer->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_treffer->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_treffer->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    const std::string tag = checkintag(m_v, bereich());
    if (tag.empty()) {
        m_treffer->setRowCount(0);
        melde(tr("Wertungsrichter checken je Tag ein: bitte einen Tag oder ein Turnier als Arbeitsbereich wählen."));
        return;
    }
    std::vector<int> ids = sucheWrZumCheckin(m_v, tag, text.toStdString());
    const auto zeilen = wertungsrichterZumCheckin(m_v, tag);
    // Eingecheckt wird je Tag; die Wertungsrichter des gewählten Turniers stehen oben, die übrigen darunter.
    if (const int turnier = bereich().turnier; turnier >= 0)
        std::stable_partition(ids.begin(), ids.end(), [&](int id) {
            return std::any_of(zeilen.begin(), zeilen.end(), [&](const WrCheckinzeile &z) {
                return z.wertungsrichterId == id && std::find(z.turniere.begin(), z.turniere.end(), turnier) != z.turniere.end();
            });
        });
    const Tabellenaufbau aufbau(m_treffer);
    m_treffer->setRowCount(static_cast<int>(ids.size()));
    for (int z = 0; z < static_cast<int>(ids.size()); ++z) {
        const int id = ids[static_cast<size_t>(z)];
        const Wertungsrichter *w = findeWertungsrichter(m_v, id);
        const auto zeile = std::find_if(zeilen.begin(), zeilen.end(), [id](const WrCheckinzeile &x) { return x.wertungsrichterId == id; });
        QStringList einsatz;
        if (zeile != zeilen.end())
            for (int t : zeile->turniere)
                einsatz << anzeigeTitel(m_v.turniere[static_cast<size_t>(t)], t);
        auto *erste = fest(w ? qs(w->kennung) : QString());
        erste->setData(Qt::UserRole, id);
        erste->setData(Qt::UserRole + 1, QStringLiteral("W"));
        m_treffer->setItem(z, 0, erste);
        m_treffer->setItem(z, 1, fest(w ? qs(w->name) : QString()));
        m_treffer->setItem(z, 2, fest(w ? qs(vereinOderNation(w->verein)) : QString()));
        m_treffer->setItem(z, 3, fest(einsatz.join(QStringLiteral("; "))));
        m_treffer->setItem(z, 4, fest(zeile != zeilen.end() ? wrZustandText(zeile->zustand, zeile->seit) : QString()));
    }
    if (m_treffer->rowCount())
        m_treffer->setCurrentCell(0, 0);
}

void CheckinFenster::oeffneZeile(int zeile)
{
    const QTableWidgetItem *i = zeile >= 0 ? m_treffer->item(zeile, 0) : nullptr;
    if (!i)
        return;
    if (i->data(Qt::UserRole + 1).toString() == QStringLiteral("W"))
        oeffneWertungsrichter(i->data(Qt::UserRole).toInt());
    else
        oeffnePaar(i->data(Qt::UserRole).toInt());
}

void CheckinFenster::bestaetigeEingabe()
{
    const QString text = m_suche->text();
    if (leseCheckincode(text.toStdString()).art) {
        // Gescannter Code: genau ein Treffer öffnet sofort, danach ist das Feld
        // für den nächsten Scan leer.
        const std::vector<Checkintreffer> t = sucheZumCheckin(m_v, bereich(), text.toStdString());
        if (t.size() != 1) {
            melde(tr("Unbekannter Code „%1“ – kein Paar und kein Wertungsrichter dieser Veranstaltung.").arg(text));
            m_suche->selectAll();
            m_suche->setFocus();
            return;
        }
        m_suche->clear();
        if (t.front().wertungsrichterId)
            oeffneWertungsrichter(t.front().wertungsrichterId, kernText(t.front().hinweis));
        else
            oeffnePaar(t.front().starterId, kernText(t.front().hinweis));
        m_suche->clear();
        m_suche->setFocus();
        return;
    }
    // Nur ähnlich: Auch ein einziger Treffer kann jemand anders sein. Das Feld bleibt markiert, der nächste Scan überschreibt es.
    if (m_aehnlich) {
        meldeAehnliche();
        m_suche->selectAll();
        m_suche->setFocus();
        return;
    }
    // Eine Startnummer, die zwei Startern gehört: nicht einfach den ersten öffnen.
    const QString nummer = QString(text).remove(QLatin1Char(' ')).remove(QLatin1Char('*')); // wie die Suche
    if (bool zahl = false; !wrModus() && nummer.toInt(&zahl) > 0 && zahl && m_treffer->rowCount() > 1) {
        melde(tr("<b>Nr. %1 gibt es %2-mal.</b><br>Bitte Namen, Art und Tag vergleichen, mit den Pfeiltasten wählen und mit der "
                            "Eingabetaste öffnen.")
                             .arg(nummer)
                             .arg(m_treffer->rowCount()));
        m_treffer->setCurrentCell(0, 0);
        m_treffer->setFocus();
        return;
    }
    // Mehrere Treffer (Verein, häufiger Name): erst wählen, sonst checkt die nächste Eingabetaste das falsche Paar ein.
    if (m_treffer->rowCount() > 1 && m_treffer->currentRow() <= 0) {
        melde(tr("<b>%1 Treffer.</b><br>Bitte mit den Pfeiltasten wählen und mit der Eingabetaste öffnen.").arg(m_treffer->rowCount()));
        m_treffer->setCurrentCell(0, 0);
        m_treffer->setFocus();
        return;
    }
    if (m_treffer->rowCount() > 0)
        oeffneZeile(std::max(0, m_treffer->currentRow()));
}

void CheckinFenster::setzeZahlungsweg(Zahlungsweg w, const Kasse &k, bool ueberNetz)
{
    m_zahlungsweg = std::move(w);
    m_kasse = k;
    m_ueberNetz = ueberNetz;
}

StartgeldFenster *CheckinFenster::oeffneStartgeld()
{
    if (!m_startgeldFenster) {
        m_startgeldFenster = new StartgeldFenster(m_v, m_geaendert, this);
        m_startgeldFenster->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_startgeldFenster->setzeZahlungsweg(m_zahlungsweg);
    m_startgeldFenster->setzeKasse(m_kasse);
    m_startgeldFenster->setzeNurKasse(static_cast<bool>(m_weg));
    m_startgeldFenster->aktualisiere();
    m_startgeldFenster->show();
    m_startgeldFenster->raise();
    return m_startgeldFenster;
}

void CheckinFenster::oeffnePaar(int starterId, const QString &hinweis)
{
    if (!m_verbunden)
        return; // der Hinweis steht oben
    PaarCheckinDialog d(m_v, bereich(), starterId, this, m_uhr);
    d.setzeSperrpruefung(m_bearbeitetVon);
    d.setzeEinordnung(m_einordnen);
    m_paarDialog = &d;
    const Starter *starter = findeStarter(m_v, starterId);
    const QString wer = starter ? paarName(*starter) : QString();
    m_bestaetigung->hide();
    d.setzeUhr(m_uhr);
    d.setzeZahlungsweg(m_zahlungsweg, m_kasse, m_ueberNetz);
    if (m_weg)
        d.setzeCheckinweg(wegFuer(wer));
    if (!hinweis.isEmpty())
        d.setzeHinweis(hinweis);
    connect(d.startgeldBereich(), &StartgeldBereich::gebucht, this, [this] {
        if (m_startgeldFenster)
            m_startgeldFenster->aktualisiere();
    });
    const bool ok = m_ersatz ? m_ersatz(d) : d.exec() == QDialog::Accepted;
    if (ok && !m_weg && m_geaendert) // am Arbeitsplatz hat der Hauptrechner gebucht
        m_geaendert();
    if (ok)
        bestaetige(wer, d.rundenHinweis(m_v));
    if (ok && d.druckGewuenscht() && m_vorschau) {
        const QList<Dokument> docs = d.startnummernDokumente();
        QStringList fehler;
        QList<Dokument> gut;
        for (const Dokument &doc : docs) {
            if (doc.fehler.isEmpty())
                gut << doc;
            else
                fehler << doc.fehler;
        }
        if (!gut.isEmpty())
            m_vorschau(gut);
        else if (!fehler.isEmpty() && !m_ersatz)
            Systemmeldung::information(this, tr("Startnummer"), fehler.join(QLatin1Char('\n')));
    }
    suche(m_suche->text());
    m_suche->selectAll();
    m_suche->setFocus();
}

void CheckinFenster::oeffneWertungsrichter(int wertungsrichterId, const QString &hinweis)
{
    if (!m_verbunden)
        return;
    const std::string tag = checkintag(m_v, bereich());
    WrCheckinDialog d(m_v, tag, wertungsrichterId, this);
    m_wrDialog = &d;
    d.setzeUhr(m_uhr);
    const Wertungsrichter *wr = findeWertungsrichter(m_v, wertungsrichterId);
    const QString wer = wr ? qs(wr->name) : QString();
    m_bestaetigung->hide();
    if (m_weg)
        d.setzeCheckinweg(wegFuer(wer));
    if (!hinweis.isEmpty())
        d.setzeHinweis(hinweis);
    const bool ok = m_wrErsatz ? m_wrErsatz(d) : d.exec() == QDialog::Accepted;
    if (ok && !m_weg && m_geaendert)
        m_geaendert(); // wie beim Paar: Speichern und Mehrplatzabgleich über den gemeinsamen Weg
    if (ok)
        bestaetige(wer);
    suche(m_suche->text());
    m_suche->selectAll();
    m_suche->setFocus();
}

bool CheckinFenster::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_suche && e->type() == QEvent::KeyPress) {
        const auto *k = static_cast<QKeyEvent *>(e);
        if (k->key() == Qt::Key_Down && m_treffer->rowCount() > 0) {
            m_treffer->setFocus();
            m_treffer->setCurrentCell(std::min(m_treffer->rowCount() - 1, std::max(0, m_treffer->currentRow())), 0);
            return true;
        }
    }
    return QDialog::eventFilter(o, e);
}

} // namespace tz
