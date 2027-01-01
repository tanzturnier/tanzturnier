#include "runden.h"

#include "tabellenaufbau.h"
#include "tanzmaske.h"
#include "ablaufseite.h"
#include "ajsdialog.h"

#include "anzeigenamen.h"
#include "gestaltung.h"
#include "sprache.h"
#include "systemfarben.h"
#include "entscheidungsdialog.h"
#include "starterbezeichnung.h"

#include "kern/nachtrag.h"
#include "kern/paarsperre.h"
#include "kern/satz.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/eingabemaske.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/annahmen.h"

#include "kern/auslosung.h"
#include "kern/solofinale.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"
#include "chairfreigabe.h"
#include "seiten.h"
#include "systemmeldung.h"
#include "umbruchzeile.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <map>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

bool hatWertungen(const Runde &r) { return !ohneWertungen(r); }

std::vector<int> startendeNummern(const Turnier &t)
{
    std::vector<int> nummern;
    for (const Meldung &m : t.meldungen)
        if (startet(m))
            nummern.push_back(m.startnummer);
    std::sort(nummern.begin(), nummern.end());
    return nummern;
}

QTableWidgetItem *festesItem(const QString &text, Qt::Alignment ausrichtung = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(ausrichtung);
    return i;
}

// Zellmarkierungen aus der Farbtabelle (beim Füllen gelesen, folgen Hell/Dunkel).
QColor kreuzFarbe() { return akzentMarkierung(60); }
QColor weiterFarbe() { return markierung(Farbrolle::Erfolg, 55); }
const QString kKreuz = QStringLiteral("✕");

// Kreuze eines Wertungsrichters in einem Tanz.
int kreuzeVon(const Runde &r, size_t tanz, size_t wr)
{
    int n = 0;
    for (const auto &zeile : r.wertungen[tanz])
        if (wr < zeile.size() && zeile[wr])
            ++n;
    return n;
}

} // namespace

bool nachmeldungenBestaetigen(QWidget *eltern, const Veranstaltung &v, Turnier &t, const std::string &jetzt,
                              const std::function<bool(const QString &, const QString &)> &frage)
{
    const std::vector<int> offen = offeneNachmeldungen(t);
    if (offen.empty())
        return true;
    QStringList paare;
    for (int nr : offen) {
        const Starter *s = starterMitNummer(v, t, nr);
        paare << QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString());
    }
    const QString titel = QObject::tr("Nachmeldung bestätigen");
    const QString text = QObject::tr("Diese Nachmeldungen sind von Hand eingetragen, eine Freigabe der ESV gibt es dafür nicht:\n%1\n\nNachmeldung "
                                     "bestätigen? Die Bestätigung steht im Turnierbericht. Wer nicht starten darf, wird vorher in der Startliste abgemeldet.")
                             .arg(paare.join(QLatin1Char('\n')));
    if (!(frage ? frage(titel, text) : Systemmeldung::bestaetige(eltern, titel, text, QObject::tr("Bestätigen"))))
        return false;
    bestaetigeNachmeldungen(t, jetzt);
    return true;
}

bool beginneMitErsterRunde(Kontext &k, int turnier, const std::function<bool(const QString &, const QString &)> &frage, QString *grund, QWidget *eltern)
{
    AblaufSeite ablauf(k, nullptr, eltern); // bleibt unsichtbar; so gibt es für den Turnierbeginn nur einen Weg
    if (frage)
        ablauf.setzeRueckfrage(frage);
    return ablauf.beginneMitErsterRunde(turnier, grund);
}

bool legeErsteRundeMitDialogAn(QWidget *eltern, const Veranstaltung &v, Turnier &t, bool nurAnwesende,
                              const Regelwerk &regeln, QString &fehler)
{
    if (const int n = t.runden.empty() ? offeneMeldungenImPartner(v, t) : 0; n > 0
        && !Systemmeldung::bestaetige(eltern, QObject::tr("Kombiniertes Turnier"),
                                      QObject::tr("Im Partnerturnier gemeldet und noch nicht übernommen: %1. Wer dort steht, tanzt nicht mit.\n\n"
                                                  "Zum Übernehmen abbrechen und „Sonderfall …“, „Meldungen übernehmen …“ wählen. Im Netz "
                                                  "geht das nur am Hauptrechner; dafür dieses Turnier am Arbeitsplatz schließen.\n\n"
                                                  "Die erste Runde ohne diese Meldungen anlegen?").arg(n),
                                      QObject::tr("Ohne sie anlegen")))
        return false;
    Turnier ohne = t; // zum Zählen: Gesperrte tanzen nicht mit
    lasseGesperrteAus(v, ohne, nurAnwesende, regeln);
    const int paare = static_cast<int>(nummernErsteRunde(ohne, nurAnwesende).size());
    int kreuze = 0;
    if (brauchtManuelleKreuzvorgabe(regeln, t, paare)) {
        QDialog dialog(eltern);
        dialog.setWindowTitle(QObject::tr("Kreuzvorgabe für die erste Runde"));
        auto *form = new QFormLayout(&dialog);
        // Starterbezeichnung der Wettbewerbsart (Schritt 8); Einzel unverändert.
        const QString satz = QObject::tr("Für %1 Paare ist in %2 keine automatische "
                                         "Kreuzvorgabe hinterlegt. Tragen Sie die von der "
                                         "Chairperson festgelegte Zahl ein.");
        const Starterbezeichnung b = starterbezeichnung(t, regeln);
        auto *hinweis = new QLabel((b.standard() ? satz
                                                 : QString::fromStdString(mitStarterbezeichnung(satz.toStdString(), b, false)))
                                       .arg(paare).arg(kernText(regelwerkAnzeige(regeln))), &dialog);
        hinweis->setWordWrap(true);
        form->addRow(hinweis);
        auto *eingabe = new QSpinBox(&dialog);
        eingabe->setRange(0, paare - 1);
        eingabe->setSpecialValueText(QObject::tr("Bitte eingeben"));
        form->addRow(QObject::tr("Kreuze je Tanz und Wertungsrichter"), eingabe);
        auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        auto *ok = knoepfe->button(QDialogButtonBox::Ok);
        ok->setText(QObject::tr("Runde anlegen"));
        ok->setEnabled(false);
        QObject::connect(eingabe, &QSpinBox::valueChanged, ok, [ok](int n) { ok->setEnabled(n >= 2); });
        QObject::connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        form->addRow(knoepfe);
        eingabe->setFocus();
        if (dialog.exec() != QDialog::Accepted)
            return false;
        kreuze = eingabe->value();
    }

    // JMC bis sieben Starter: Vorrunde oder gleich die Endrunde (TSO I 17.9).
    std::optional<Entscheidungsantwort> antwort;
    const Ablaufentscheidung e = entscheidungErsteRunde(ohne, nurAnwesende, regeln);
    if (e.noetig && !(antwort = frageEntscheidung(eltern, e, {})))
        return false;
    std::string f;
    if (!legeErsteRundeOhneGesperrteAn(v, t, nurAnwesende, regeln, &f, kreuze, antwort ? antwort->option : std::string())) {
        fehler = kernText(f);
        return false;
    }
    if (antwort && antwort->option != e.optionen.front().first)
        for (const auto &[id, name] : e.optionen)
            if (id == antwort->option)
                vermerke(t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Entscheidung",
                         satz("Beginn mit %1 statt %2 (%3 Starter, zuständig: %4)", name, e.optionen.front().second, paare, e.durch)
                             + (antwort->begruendung.empty() ? std::string() : satz(". Begründung: %1", antwort->begruendung)));
    if (kreuze > 0)
        vermerke(t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Kreuzvorgabe",
                 satz("Erste Runde: %1 Kreuze je Tanz und Wertungsrichter bei %2 Paaren (manuell festgelegt).", kreuze, paare));
    return true;
}

QString rundenName(Rundenart art)
{
    switch (art) {
    case Rundenart::Vorrunde: return QObject::tr("Vorrunde");
    case Rundenart::Zwischenrunde: return QObject::tr("Zwischenrunde");
    case Rundenart::Endrunde: break;
    }
    return QObject::tr("Endrunde");
}

// ---------------------------------------------------------------------------
// Kreuztabelle
// ---------------------------------------------------------------------------

KreuzTabelle::KreuzTabelle(QWidget *eltern)
    : QTableWidget(eltern)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setTabKeyNavigation(false);
    horizontalHeader()->setDefaultSectionSize(62);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setDefaultSectionSize(26);
    connect(this, &QTableWidget::cellDoubleClicked, this,
            [this](int z, int s) { schalte(z, s, !kreuz(z, s)); });
}

void KreuzTabelle::setzeKreuz(int zeile, int spalte, bool an)
{
    QTableWidgetItem *i = item(zeile, spalte);
    if (!i) {
        i = festesItem(QString(), Qt::AlignCenter);
        setItem(zeile, spalte, i);
    }
    i->setText(an ? kKreuz : QString());
    i->setBackground(an ? QBrush(kreuzFarbe()) : QBrush());
}

bool KreuzTabelle::kreuz(int zeile, int spalte) const
{
    const QTableWidgetItem *i = item(zeile, spalte);
    return i && !i->text().isEmpty();
}

void KreuzTabelle::schalte(int zeile, int spalte, bool an)
{
    if (m_nurLesen) {
        QApplication::beep();
        return;
    }
    if (kreuz(zeile, spalte) == an)
        return;
    setzeKreuz(zeile, spalte, an);
    emit kreuzGeaendert(zeile, spalte, an);
}

void KreuzTabelle::weiter()
{
    const int z = currentRow(), s = currentColumn();
    if (z + 1 < rowCount())
        setCurrentCell(z + 1, s);
    else if (s + 1 < columnCount())
        setCurrentCell(0, s + 1);
    else
        emit ende();
}

void KreuzTabelle::keyPressEvent(QKeyEvent *e)
{
    const int z = currentRow(), s = currentColumn();
    if (rowCount() == 0 || z < 0 || s < 0 || (e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
        QTableWidget::keyPressEvent(e);
        return;
    }
    // Wie beim Erfassen (ZettelTabelle): setzen oder löschen, nie umschalten, und weiter.
    if (istKreuztaste(e) || istStrichtaste(e) || e->key() == Qt::Key_Delete) {
        schalte(z, s, istKreuztaste(e));
        weiter();
        m_getippt = {z, s};
        m_nachEingabe = {currentRow(), currentColumn()};
        return;
    }
    switch (e->key()) {
    case Qt::Key_Backspace: // vertippt: zurück zur letzten Eingabe, sonst das gewählte Feld leeren
        if (m_getippt.first >= 0 && m_nachEingabe == std::pair(z, s))
            setCurrentCell(m_getippt.first, m_getippt.second);
        m_getippt = {-1, -1};
        schalte(currentRow(), currentColumn(), false);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        weiter();
        return;
    default:
        QTableWidget::keyPressEvent(e);
    }
}

// ---------------------------------------------------------------------------
// Runden-Seite
// ---------------------------------------------------------------------------

RundenSeite::RundenSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    // Die Runde wählen die Reiter des Turnierfensters.
    auto *zeile = new QHBoxLayout;
    m_kopf = ueberschrift(QString());
    zeile->addWidget(m_kopf, 1);
    m_erste = knopf(QString(), this);
    zeile->addWidget(m_erste);
    layout->addLayout(zeile);
    m_plan = new QLabel(this);
    m_plan->setWordWrap(true);
    m_plan->setObjectName(QStringLiteral("hinweis"));
    layout->addWidget(m_plan);
    connect(m_erste, &QPushButton::clicked, this, &RundenSeite::ersteRundeKnopf);

    m_inhalt = new QStackedWidget(this);
    m_leer = new QLabel(this);
    m_leer->setAlignment(Qt::AlignCenter);
    m_leer->setWordWrap(true);
    m_inhalt->addWidget(m_leer);

    // --- AJS-Runde ----------------------------------------------------------
    m_ajsAnsicht = new QWidget(this);
    auto *al = new QVBoxLayout(m_ajsAnsicht);
    al->setContentsMargins(0, abstand::kKlein, 0, 0);
    m_ajsInfo = new QLabel(m_ajsAnsicht);
    m_ajsInfo->setWordWrap(true);
    al->addWidget(m_ajsInfo);
    auto *ajsTeiler = new QSplitter(Qt::Horizontal, m_ajsAnsicht);
    m_ajsErgebnis = new QTableWidget(ajsTeiler);
    m_ajsErgebnis->setAccessibleName(tr("Ergebnis der Runde"));
    m_ajsErgebnis->verticalHeader()->hide();
    m_ajsErgebnis->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ajsErgebnis->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ajsDetail = new QPlainTextEdit(ajsTeiler);
    m_ajsDetail->setReadOnly(true);
    ajsTeiler->setStretchFactor(0, 3);
    ajsTeiler->setStretchFactor(1, 2);
    ajsTeiler->setChildrenCollapsible(false);
    al->addWidget(ajsTeiler, 1);
    connect(m_ajsErgebnis, &QTableWidget::currentCellChanged, this, [this](int z) {
        const Turnier *t = turnier();
        const Runde *r = runde();
        if (m_fuellt || !t || !r)
            return;
        if (const QString text = AjsRundenDialog::aufschluesselung(*m_k.v, *t, *r, z); !text.isEmpty())
            m_ajsDetail->setPlainText(text);
    });
    m_inhalt->addWidget(m_ajsAnsicht);

    // --- Kreuzrunde ---------------------------------------------------------
    m_kreuzAnsicht = new QWidget(this);
    auto *kl = new QVBoxLayout(m_kreuzAnsicht);
    kl->setContentsMargins(0, abstand::kKlein, 0, 0);
    auto *info = new QHBoxLayout;
    m_rundenInfo = new QLabel(m_kreuzAnsicht);
    info->addWidget(m_rundenInfo, 1);
    m_korrigieren = new QPushButton(tr("Korrigieren …"), m_kreuzAnsicht);
    m_korrigieren->setObjectName(QStringLiteral("rundeKorrigieren"));
    m_korrigieren->setAutoDefault(false);
    m_korrigieren->setToolTip(tr("Die Runde ist beendet: Kreuze lassen sich erst nach dieser Freigabe ändern."));
    connect(m_korrigieren, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        if (!t || abgeschlossen())
            return;
        const std::pair<int, int> ziel{t->id, m_runde};
        if (!(m_frage && m_frage(tr("Runde korrigieren"), tr("Diese Runde ist beendet. Jede Änderung wird als Korrektur im Turnierbericht vermerkt.\n\n"
                                                           "Zum Ändern freigeben?"))))
            return;
        m_entsperrt = ziel;
        waehleRunde(m_runde);
        // Der Knopf verschwindet; ohne eigenes Ziel fiele der Fokus auf die Kreuzvorgabe, und Pfeiltasten verstellten sie.
        if (auto *tab = qobject_cast<KreuzTabelle *>(m_tabs->currentWidget()))
            tab->setFocus();
    });
    info->addWidget(m_korrigieren);
    info->addWidget(new QLabel(tr("Kreuze je Wertungsrichter und Tanz:"), m_kreuzAnsicht));
    m_vorgabe = new QSpinBox(m_kreuzAnsicht);
    m_vorgabe->setRange(1, 999);
    m_vorgabe->setToolTip(tr("Vorgabe: so viele Paare sollen weiterkommen (TSO F I 6.7.3)"));
    info->addWidget(m_vorgabe);
    kl->addLayout(info);
    connect(m_vorgabe, &QSpinBox::valueChanged, this, [this](int wert) {
        Runde *r = runde();
        if (m_fuellt || !r || abgeschlossen(false))
            return;
        if (Turnier *t = turnier()) {
            unterlagenVeraltet(*t);
            vermerkeKorrektur(*t, m_runde, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), satz("Kreuzvorgabe"),
                              std::to_string(r->zuQualifizieren), std::to_string(wert));
        }
        r->zuQualifizieren = wert;
        gibPhaseFrei(*r); // Vorgabe geändert: Phase neu ableiten (z. B. General Look)
        for (int d = 0; d < m_tabs->count(); ++d)
            markiere(d);
        m_schnittVomNutzer = false;
        aktualisiereAuswertung();
        m_k.geaendert();
    });

    auto *split = new QSplitter(Qt::Horizontal, m_kreuzAnsicht);
    auto *links = new QWidget(split);
    auto *ll = new QVBoxLayout(links);
    ll->setContentsMargins(0, 0, 0, 0);
    m_tabs = new QTabWidget(links);
    m_tabs->setDocumentMode(true);
    ll->addWidget(m_tabs, 1);
    m_abweichung = new QLabel(links);
    m_abweichung->setObjectName(QStringLiteral("warnung"));
    m_abweichung->setWordWrap(true);
    ll->addWidget(m_abweichung);
    auto *bedienung = new QLabel(tr("Leertaste oder X setzt/löscht das Kreuz und springt zum nächsten Paar. "
                                    "Eingabetaste springt weiter, Entf löscht. Doppelklick schaltet um."),
                                 links);
    m_bedienung = bedienung;
    bedienung->setObjectName(QStringLiteral("hinweis"));
    bedienung->setWordWrap(true);
    ll->addWidget(bedienung);

    // R2-FL-4: Bei großer Schrift rollt die Spalte, die Auswertung behält Zeilen.
    auto *rechts = new QWidget;
    auto *rl = new QVBoxLayout(rechts);
    rl->setContentsMargins(abstand::kKlein, 0, 0, 0);
    rl->addWidget(new QLabel(tr("<b>Auswertung</b>"), rechts));
    m_auswertung = new QTableWidget(0, 5, rechts);
    m_auswertung->setHorizontalHeaderLabels({tr("Platz"), tr("Nr."), tr("Paar"), tr("Kreuze"), tr("Weiter")});
    m_auswertung->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_auswertung->setSelectionMode(QAbstractItemView::NoSelection);
    m_auswertung->setFocusPolicy(Qt::NoFocus);
    m_auswertung->verticalHeader()->hide();
    m_auswertung->verticalHeader()->setDefaultSectionSize(24);
    m_auswertung->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_auswertung->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_auswertung->setMinimumHeight(6 * m_auswertung->fontMetrics().height()); // Kopf und drei Zeilen
    rl->addWidget(m_auswertung, 1);
    m_entscheidung = new Umbruchtext(rechts);
    m_entscheidung->setTextFormat(Qt::RichText);
    rl->addWidget(m_entscheidung);
    auto *weiter = new QHBoxLayout;
    weiter->addWidget(new QLabel(tr("Weiter kommen:"), rechts));
    m_schnitt = new QComboBox(rechts);
    weiter->addWidget(m_schnitt);
    weiter->addWidget(new QLabel(tr("in die"), rechts));
    m_naechsteArt = new QComboBox(rechts);
    m_naechsteArt->addItem(rundenName(Rundenart::Zwischenrunde), static_cast<int>(Rundenart::Zwischenrunde));
    m_naechsteArt->addItem(rundenName(Rundenart::Endrunde), static_cast<int>(Rundenart::Endrunde));
    weiter->addWidget(m_naechsteArt);
    weiter->addStretch();
    rl->addLayout(weiter);
    m_naechste = knopf(tr("Nächste Runde anlegen"), rechts);
    rl->addWidget(m_naechste, 0, Qt::AlignRight);
    connect(m_schnitt, &QComboBox::activated, this, [this] {
        m_schnittVomNutzer = true;
        aktualisiereAuswertung();
    });
    connect(m_naechste, &QPushButton::clicked, this, &RundenSeite::naechsteRundeKnopf_);
    split->addWidget(rollbar(rechts));
    split->setStretchFactor(0, 5);
    split->setStretchFactor(1, 3);
    split->setChildrenCollapsible(false);
    kl->addWidget(split, 1);

    auto *los = new QGroupBox(tr("Auslosung der Runde (gespeichert)"), m_kreuzAnsicht);
    auto *lo = new QVBoxLayout(los);
    auto *lz = new QHBoxLayout;
    m_losInfo = new Umbruchtext(los);
    lz->addWidget(m_losInfo, 1);
    lz->addWidget(new QLabel(tr("Gruppen:"), los));
    m_gruppenzahl = new QSpinBox(los);
    m_gruppenzahl->setRange(1, 99);
    // Nur WDSF-Turniere (Zertifizierung 5.1 bis 5.3); nach der TSO wird je Tanz neu gelost.
    m_losart = new QComboBox(los);
    m_losart->setObjectName(QStringLiteral("losart"));
    m_losart->addItems({tr("je Tanz neu"), tr("gleich für alle Tänze")});
    m_losart->setToolTip(tr("Wie die Gruppen gebildet werden"));
    connect(m_losart, &QComboBox::activated, this, [this](int i) {
        const Losart wahl = static_cast<Losart>(i);
        if (Turnier *t = turnier(); t && runde() && losartDerRunde(*t, *runde(), regelnDesTurniers(*m_k.v, *t)) != wahl) {
            t->losart = wahl;
            t->losartGewaehlt = true;
            m_k.geaendert();
        }
    });
    lz->addWidget(m_gruppenzahl);
    lz->addWidget(m_losart);
    lz->addSpacing(abstand::kKlein);
    // Startwert nur für Nachvollzug/Wiederholung: im einklappbaren Bereich „Erweitert“.
    m_erweitertKnopf = new QToolButton(los);
    m_erweitertKnopf->setText(tr("Erweitert"));
    m_erweitertKnopf->setCheckable(true);
    m_erweitertKnopf->setArrowType(Qt::RightArrow);
    m_erweitertKnopf->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_erweitertKnopf->setAutoRaise(true);
    m_erweitertKnopf->setToolTip(tr("Startwert der Auslosung (gleicher Startwert ergibt dieselbe Auslosung)"));
    auto *erweitert = new QWidget(los);
    auto *el = new QHBoxLayout(erweitert);
    el->setContentsMargins(0, 0, 0, 0);
    el->addWidget(new QLabel(tr("Startwert:"), erweitert));
    m_startwert = new QSpinBox(erweitert);
    m_startwert->setRange(0, 999999);
    m_startwert->setValue(1);
    m_startwert->setToolTip(tr("Gleicher Startwert ergibt dieselbe Auslosung"));
    el->addWidget(m_startwert);
    erweitert->setVisible(false);
    connect(m_erweitertKnopf, &QToolButton::toggled, this, [this, erweitert](bool an) {
        erweitert->setVisible(an);
        m_erweitertKnopf->setArrowType(an ? Qt::DownArrow : Qt::RightArrow);
    });
    m_losen = knopf(tr("Auslosen"), los);
    m_anpassen = knopf(tr("Anpassen …"), los);
    m_anpassen->setToolTip(tr("Entfallene Paare streichen, neue Paare anhängen; die übrige Einteilung bleibt."));
    m_extern = knopf(tr("Auslosung eingeben …"), los);
    m_extern->setToolTip(tr("Gruppeneinteilung oder Startreihenfolge, die außerhalb des Programms festgelegt "
                            "wurde (z. B. bei Formationen), von Hand eingeben oder einfügen."));
    lz->addWidget(m_losen);
    lz->addWidget(m_anpassen);
    lz->addWidget(m_extern);
    lz->addSpacing(abstand::kKlein);
    lz->addWidget(m_erweitertKnopf);
    lz->addWidget(erweitert);
    lo->addLayout(lz);
    m_gruppen = new QTableWidget(los);
    m_gruppen->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_gruppen->setSelectionMode(QAbstractItemView::NoSelection);
    m_gruppen->setFocusPolicy(Qt::NoFocus);
    m_gruppen->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_gruppen->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_gruppen->verticalHeader()->setDefaultSectionSize(22);
    m_gruppen->setMinimumHeight(48);
    m_gruppen->setMaximumHeight(150);
    lo->setContentsMargins(abstand::kKlein, abstand::kEng, abstand::kKlein, abstand::kKlein);
    lo->setSpacing(abstand::kEng);
    lo->addWidget(m_gruppen);
    kl->addWidget(los);
    connect(m_losen, &QPushButton::clicked, this, [this] { lose(); });
    connect(m_anpassen, &QPushButton::clicked, this, [this] { passeAuslosungAn(); });
    connect(m_extern, &QPushButton::clicked, this, &RundenSeite::externKnopf);
    m_frage = [this](const QString &titel, const QString &text) {
        // Der Titel ist schon das Verb des gedrückten Knopfs; nur wo er das Ersetzen
        // oder Löschen verschweigt, nennt es der bestätigende Knopf.
        const QString verb = titel == tr("Auslosung eingeben") ? tr("Ersetzen")
                             : titel == tr("Neu beginnen")     ? tr("Löschen und neu beginnen")
                                                               : titel;
        return Systemmeldung::bestaetige(this, titel, text, verb, QMessageBox::Warning);
    };
    m_inhalt->addWidget(m_kreuzAnsicht);

    // --- Endrunde -----------------------------------------------------------
    m_endrunde = new EndrundeSeite(k, this);
    m_endrunde->setzeEingebettet();
    m_inhalt->addWidget(m_endrunde);
    layout->addWidget(m_inhalt, 1);
}

Runde *RundenSeite::runde() const
{
    Turnier *t = turnier();
    if (!t || m_runde < 0 || m_runde >= static_cast<int>(t->runden.size()))
        return nullptr;
    return &t->runden[static_cast<size_t>(m_runde)];
}

KreuzTabelle *RundenSeite::kreuzTabelle(int tanz) const
{
    return qobject_cast<KreuzTabelle *>(m_tabs->widget(tanz));
}

void RundenSeite::zeige(int index)
{
    const bool gleich = index == m_turnier;
    m_turnier = index;
    Turnier *t = turnier();
    if (!t)
        return;
    normalisiere(*t);
    const int n = static_cast<int>(t->runden.size());
    waehleRunde(gleich && m_runde >= 0 && m_runde < n ? m_runde : n - 1);
}

void RundenSeite::zeigeRunde(int turnier, int runde)
{
    m_turnier = turnier;
    m_runde = runde;
    zeige(turnier);
}

QString RundenSeite::planText(const Turnier &t) const
{
    const int startend = static_cast<int>(startendeNummern(t).size());
    const int paare = t.runden.empty() ? startend : static_cast<int>(t.runden.front().startnummern.size());
    const Regelwerk &rw = regelnDesTurniers(*m_k.v, t);
    // Sternchen (DM/RLT, F I 4.2.4/6.5.4.7): Plan nach allen Paaren im Turnier mit gesenkter Kreuzvorgabe.
    const bool eigenerAblauf = hatEigenenRundenplan(t, rw);
    const auto plan = sternchenWirksam(t, rw) || eigenerAblauf ? rundenplanDesTurniers(t, true, rw)
                      : nachWdsfPlan(t, rw)                        ? rundenplanDesTurniers(t, false, rw)
                                                                   : schlageRundenfolgeVor(paare, true, rw, t.turnierart);
    QStringList teile;
    for (std::size_t i = 0; i < plan.size(); ++i) {
        const GeplanteRunde &g = plan[i];
        const bool vorEndrunde = i + 1 < plan.size() && phasentypDerArt(plan[i + 1].art) == Phasentyp::Platzierung;
        if (eigenerAblauf)
            teile << starterText(*m_k.v, t, g.kreuze > 0 ? tr("%1 (%2 Paare, %3 Kreuze)").arg(anzeigeRundenname(qs(g.name), vorEndrunde)).arg(g.paare).arg(g.kreuze)
                                                         : tr("%1 (%2 Paare)").arg(anzeigeRundenname(qs(g.name), vorEndrunde)).arg(g.paare));
        else if (g.generalLook)
            teile << starterText(*m_k.v, t, tr("General Look (%1 Paare, ohne Kreuze)")).arg(g.paare);
        else if (phasentypDerArt(g.art) == Phasentyp::Platzierung)
            teile << starterText(*m_k.v, t, tr("Endrunde (%1 Paare)")).arg(g.paare);
        else
            teile << starterText(*m_k.v, t, tr("%1 (%2 Paare, %3 Kreuze)")).arg(rundenName(g.art)).arg(g.paare).arg(g.kreuze);
    }
    return plan.empty() ? starterText(*m_k.v, t, tr("Rundenplan: kein Vorschlag für %1 Paare.")).arg(paare)
                        : starterText(*m_k.v, t, eigenerAblauf ? tr("Voraussichtlicher Ablauf für %1 Paare: %2") : tr("Rundenplan für %1 Paare: %2")).arg(paare).arg(teile.join(QStringLiteral(" → ")));
}

void RundenSeite::zeigePlan()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    // Sobald es Runden gibt, zeigen die Reiter die Folge.
    m_plan->setText(planText(*t));
    m_plan->setVisible(t->runden.empty());
    const int startend = static_cast<int>(startendeNummern(*t).size());
    const Regelwerk &rw = regelnDesTurniers(*m_k.v, *t);
    const auto plan = hatEigenenRundenplan(*t, rw) ? rundenplanDesTurniers(*t, true, rw) : std::vector<GeplanteRunde>();
    const bool vorrunde = startend > 6;
    const QString art = !plan.empty() ? qs(plan.front().name)
                        : vorrunde ? rundenName(Rundenart::Vorrunde) : rundenName(Rundenart::Endrunde);
    const bool gewertet = std::any_of(t->runden.begin(), t->runden.end(), hatWertungen);
    // Im geführten Ablauf steht der Neubeginn unter „Sonderfall …“ der laufenden Runde, nicht an jeder früheren.
    m_erste->setVisible(t->runden.empty() || t->ablauf.zustand != Ablaufzustand::Laeuft);
    m_erste->setText(t->runden.empty() ? starterText(*m_k.v, *t, tr("%1 aus Startliste anlegen (%2 Paare)")).arg(art).arg(startend)
                                       : tr("Alle Runden löschen und neu beginnen …"));
    m_erste->setToolTip(gewertet ? tr("Löscht alle Runden samt ihren Wertungen und legt die erste Runde neu an "
                                      "(mit Rückfrage).")
                                 : starterText(*m_k.v, *t, tr("Legt die erste Runde aus allen gemeldeten und anwesenden Paaren an; "
                                      "vorhandene Runden werden ersetzt.")));
}

void RundenSeite::fuelleAjs()
{
    const Turnier &t = *turnier();
    const Runde &r = *runde();
    m_ajsInfo->setText(starterText(*m_k.v, t, tr("%1 Paare · %2 Wertungsrichter · %3 Tänze"))
                           .arg(r.startnummern.size())
                           .arg(effektiveWertungsrichter(t, r).size())
                           .arg(effektiveTaenze(t, r).size())
                       + QLatin1Char('\n') + AblaufSeite::ajsKopfText(*m_k.v, t, r));
    m_fuellt = true;
    const QString hinweis = AjsRundenDialog::fuelleErgebnistabelle(m_ajsErgebnis, *m_k.v, t, r);
    m_ajsErgebnis->insertColumn(2);
    m_ajsErgebnis->setHorizontalHeaderItem(2, new QTableWidgetItem(starterText(*m_k.v, t, tr("Paar"))));
    // Wer weitergekommen ist, sagt die angelegte Folgerunde.
    const bool folgt = m_runde + 1 < static_cast<int>(t.runden.size());
    const int weiter = m_ajsErgebnis->columnCount();
    if (folgt) {
        m_ajsErgebnis->insertColumn(weiter);
        m_ajsErgebnis->setHorizontalHeaderItem(weiter, new QTableWidgetItem(tr("Weiter")));
    }
    for (int z = 0; z < m_ajsErgebnis->rowCount(); ++z) {
        const int nr = m_ajsErgebnis->item(z, 1)->text().toInt();
        const Starter *s = starterMitNummer(*m_k.v, t, nr);
        m_ajsErgebnis->setItem(z, 2, festesItem(s ? paarName(*s) : QString()));
        if (folgt) {
            const bool dabei = std::any_of(t.runden.begin() + m_runde + 1, t.runden.end(), [nr](const Runde &x) {
                return std::find(x.startnummern.begin(), x.startnummern.end(), nr) != x.startnummern.end();
            });
            m_ajsErgebnis->setItem(z, weiter, festesItem(dabei ? QStringLiteral("✓") : QStringLiteral("–"), Qt::AlignCenter));
        }
    }
    m_ajsErgebnis->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_ajsErgebnis->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_fuellt = false;
    m_ajsDetail->setPlainText(hinweis);
    if (m_ajsErgebnis->rowCount() > 0 && hinweis.isEmpty())
        m_ajsErgebnis->setCurrentCell(0, 0); // Aufschlüsselung des Ersten
}

bool RundenSeite::beendetGesperrt() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    return t && r && !r->beendet.empty() && m_entsperrt != std::pair<int, int>{t->id, m_runde};
}

void RundenSeite::waehleRunde(int index)
{
    Turnier *t = turnier();
    if (!t)
        return;
    m_runde = index >= 0 && index < static_cast<int>(t->runden.size()) ? index : -1;
    emit rundeGewaehlt(m_runde);
    m_kopf->setText(m_runde < 0 ? tr("Runden – %1").arg(anzeigeTitel(*t, m_turnier))
                                : tr("%1 – %2").arg(anzeigeRunde(*m_k.v, *t, m_runde),
                                                    anzeigeTitel(*t, m_turnier)));
    zeigePlan();
    Runde *r = runde();
    if (!r) {
        m_leer->setText(starterText(*m_k.v, *t, tr("Für dieses Turnier gibt es noch keine Runde.\n\n"
                           "Oben steht der Rundenplan aus der Zahl der Paare. Die erste Runde wird aus "
                           "allen gemeldeten und anwesenden Paaren der Startliste angelegt: bis 6 Paare "
                           "direkt die Endrunde, sonst eine Vorrunde.")));
        if (hatEigenenRundenplan(*t, regelnDesTurniers(*m_k.v, *t)))
            m_leer->setText(starterText(*m_k.v, *t, tr("Für dieses Turnier gibt es noch keine Runde.\n\n"
                               "Oben steht der voraussichtliche Ablauf. Wie viele Paare weiterkommen, "
                               "entscheidet die Mehrheit der Kreuze.")));
        m_inhalt->setCurrentWidget(m_leer);
        return;
    }
    if (istAjsRunde(*r)) {
        fuelleAjs();
        m_inhalt->setCurrentWidget(m_ajsAnsicht);
        return;
    }
    if (istPlatzierungsrunde(*r)) {
        m_inhalt->setCurrentWidget(m_endrunde);
        m_endrunde->setzeRunde(m_runde);
        m_endrunde->zeige(m_turnier);
        return;
    }
    m_fuellt = true;
    m_schnittVomNutzer = false;
    m_rundenInfo->setText(starterText(*m_k.v, *t, tr("%1 Paare · %2 Wertungsrichter · %3 Tänze"))
                              .arg(r->startnummern.size())
                              .arg(effektiveWertungsrichter(*t, *r).size())
                              .arg(effektiveTaenze(*t, *r).size()));
    // Fehlt die Vorgabe (z. B. nach Import), bleibt das Modell unverändert; die
    // Kopfzeilen zeigen dann „…/0 ⚠“, bis sie hier eingestellt wird.
    // Starterbezeichnung (Schritt 8): Hinweise aus der tr()-Quelle neu setzen,
    // damit ein Einzel-Turnier danach wieder „Paar“ zeigt. Satz mit Genus
    // („zum nächsten Paar“) abweichend neutral; Einzel unverändert.
    m_vorgabe->setToolTip(starterText(*m_k.v, *t, verbandDesTurniers(*t) == Verband::WDSF
                                                       ? tr("Vorgabe: so viele Paare sollen weiterkommen")
                                                       : tr("Vorgabe: so viele Paare sollen weiterkommen (TSO F I 6.7.3)")));
    m_anpassen->setToolTip(
        starterText(*m_k.v, *t, tr("Entfallene Paare streichen, neue Paare anhängen; die übrige Einteilung bleibt.")));
    m_bedienung->setText(starterAbweichend(*m_k.v, *t)
                             ? tr("Leertaste oder X setzt/löscht das Kreuz und springt zur nächsten Startnummer. "
                                  "Eingabetaste springt weiter, Entf löscht. Doppelklick schaltet um.")
                             : tr("Leertaste oder X setzt/löscht das Kreuz und springt zum nächsten Paar. "
                                  "Eingabetaste springt weiter, Entf löscht. Doppelklick schaltet um."));
    if (beendetGesperrt() && !abgeschlossen(false))
        m_bedienung->setText(tr("Die Runde ist beendet. Ändern erst über „Korrigieren …“."));
    m_vorgabe->setMaximum(std::max(1, static_cast<int>(r->startnummern.size())));
    m_vorgabe->setValue(std::max(1, r->zuQualifizieren));
    if (m_entsperrt != std::pair<int, int>{t->id, m_runde})
        m_entsperrt = {-1, -1}; // nach einem Wechsel gilt die Sperre wieder
    m_korrigieren->setVisible(beendetGesperrt() && !abgeschlossen(false));
    m_vorgabe->setEnabled(!abgeschlossen(false) && !beendetGesperrt());
    m_losen->setEnabled(!abgeschlossen(false) && !beendetGesperrt());
    const int n = static_cast<int>(r->startnummern.size());
    m_gruppenzahl->setMaximum(std::max(1, n));
    const bool einzeln = r->einzelvortrag || hatSolotaenze(*t, *r) || istDuellfinale(*r); // Gruppen stehen fest
    m_losart->setVisible(!einzeln);
    m_gruppenzahl->setVisible(!einzeln);
    // Feste Gruppen: WDSF (Zertifizierung 5.3) und DTV (Anforderungen 2014, 1.2), nicht TAF.
    m_losart->removeItem(static_cast<int>(Losart::FesteGruppen));
    if (verbandDesTurniers(*t) != Verband::TAF)
        m_losart->addItem(tr("feste Gruppen nach Startnummer"));
    m_losart->setCurrentIndex(static_cast<int>(losartDerRunde(*t, *r, regelnDesTurniers(*m_k.v, *t))));
    if (hatAuslosung(*r) && !r->auslosung.gruppen.front().empty()) {
        m_gruppenzahl->setValue(static_cast<int>(r->auslosung.gruppen.front().size()));
        if (r->auslosung.herkunft == Losherkunft::Ausgelost)
            m_startwert->setValue(r->auslosung.startwert);
    } else {
        m_gruppenzahl->setValue(gruppenvorschlag(*m_k.v, *t, m_runde));
    }
    m_fuellt = false;
    baueKreuzTabellen();
    m_inhalt->setCurrentWidget(m_kreuzAnsicht);
    aktualisiereAuswertung();
    aktualisiereAuslosung();
}

void RundenSeite::baueKreuzTabellen()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const int vorher = m_tabs->currentIndex();
    while (m_tabs->count() > 0) {
        QWidget *w = m_tabs->widget(0);
        m_tabs->removeTab(0);
        delete w;
    }
    const int n = static_cast<int>(r->startnummern.size());
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    const auto &taenze = effektiveTaenze(*t, *r);
    const int nw = static_cast<int>(richter.size());
    QStringList zeilen;
    for (int i = 0; i < n; ++i) {
        const int nr = r->startnummern[static_cast<size_t>(i)];
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        zeilen << QStringLiteral("%1%2   %3").arg(nr).arg(feldDurchAusfall(*r, 0, i) ? QStringLiteral(" (A)") : QString(), s ? paarName(*s) : QStringLiteral("?"));
    }
    for (int d = 0; d < static_cast<int>(taenze.size()); ++d) {
        auto *tab = new KreuzTabelle;
        tab->setzeNurLesen(abgeschlossen(false) || beendetGesperrt());
        tab->setRowCount(n);
        tab->setColumnCount(nw);
        tab->setVerticalHeaderLabels(zeilen);
        for (int w = 0; w < nw; ++w)
            tab->setHorizontalHeaderItem(w, new QTableWidgetItem(kennungText(richter, w)));
        for (int s = 0; s < n; ++s)
            for (int w = 0; w < nw; ++w)
                tab->setzeKreuz(s, w, r->wertungen[static_cast<size_t>(d)][static_cast<size_t>(s)][static_cast<size_t>(w)] != 0);
        connect(tab, &KreuzTabelle::kreuzGeaendert, this,
                [this, d](int s, int w, bool an) { kreuzGeaendert(d, s, w, an); });
        connect(tab, &KreuzTabelle::ende, this, [this, d] {
            if (d + 1 < m_tabs->count()) {
                m_tabs->setCurrentIndex(d + 1);
                KreuzTabelle *naechste = kreuzTabelle(d + 1);
                naechste->setCurrentCell(0, 0);
                naechste->setFocus();
            }
        });
        m_tabs->addTab(tab, anzeigeTanz(taenze[static_cast<size_t>(d)]));
        tab->setCurrentCell(0, 0);
        markiere(d);
    }
    if (vorher >= 0 && vorher < m_tabs->count())
        m_tabs->setCurrentIndex(vorher);
}

void RundenSeite::markiere(int tanz)
{
    Turnier *t = turnier();
    Runde *r = runde();
    KreuzTabelle *tab = kreuzTabelle(tanz);
    if (!t || !r || !tab)
        return;
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    bool alleRichtig = true;
    for (int w = 0; w < tab->columnCount(); ++w) {
        const int gesetzt = kreuzeVon(*r, static_cast<size_t>(tanz), static_cast<size_t>(w));
        const int id = effektiveWertungsrichter(*t, *r)[static_cast<size_t>(w)];
        const auto hier = [tanz](const Ausfallkreuz &x) { return x.tanz == tanz; };
        const auto aus = ausfallkreuze(*t, *r, id), nieDa = ausfallkreuze(*t, *r, id, true);
        const auto beiAusgefallenen = std::count_if(aus.begin(), aus.end(), hier);
        const bool richtig = gesetzt == r->zuQualifizieren && std::none_of(nieDa.begin(), nieDa.end(), hier);
        alleRichtig = alleRichtig && richtig;
        if (QTableWidgetItem *kopf = tab->horizontalHeaderItem(w)) {
            kopf->setText(QStringLiteral("%1  %2/%3%4")
                              .arg(kennungText(richter, w))
                              .arg(beiAusgefallenen ? QStringLiteral("%1+%2 (A)").arg(gesetzt - beiAusgefallenen).arg(beiAusgefallenen) : QString::number(gesetzt))
                              .arg(r->zuQualifizieren)
                              .arg(richtig ? QString() : QStringLiteral(" ⚠")));
            kopf->setForeground(richtig ? QBrush() : QBrush(farbe(Farbrolle::Fehler)));
            kopf->setToolTip(tr("%1: %2 von %3 Kreuzen gesetzt").arg(richterName(richter, w)).arg(gesetzt).arg(r->zuQualifizieren));
        }
    }
    m_tabs->setTabText(tanz, anzeigeTanz(effektiveTaenze(*t, *r)[static_cast<size_t>(tanz)]) + (alleRichtig ? QStringLiteral(" ✓") : QString()));
}

void RundenSeite::kreuzGeaendert(int tanz, int starter, int wr, bool an)
{
    Runde *r = runde();
    if (!r || abgeschlossen(false) || beendetGesperrt())
        return;
    if (Turnier *t = turnier()) {
        if (!chairFreigabe(this, *m_k.v, *t, *r, effektiveWertungsrichter(*t, *r)[static_cast<size_t>(wr)])) {
            if (KreuzTabelle *tab = kreuzTabelle(tanz))
                tab->setzeKreuz(starter, wr, !an);
            return;
        }
        unterlagenVeraltet(*t);
        vermerkeKorrektur(*t, m_runde, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(),
                          wertungsfeld(*m_k.v, *t, *r, wr, tanz, starter), kreuzText(!an), kreuzText(an));
    }
    r->wertungen[static_cast<size_t>(tanz)][static_cast<size_t>(starter)][static_cast<size_t>(wr)] = an ? 1 : 0;
    markiere(tanz);
    aktualisiereAuswertung();
    m_k.geaendert();
}

void RundenSeite::leereKreuzTanz(int tanz)
{
    Runde *r = runde();
    if (!r || tanz < 0 || tanz >= static_cast<int>(r->wertungen.size()))
        return;
    if (abgeschlossen() || beendetGesperrt())
        return;
    if (Turnier *t = turnier()) {
        for (int id : effektiveWertungsrichter(*t, *r))
            if (!chairFreigabe(this, *m_k.v, *t, *r, id))
                return;
        unterlagenVeraltet(*t);
        if (!r->beendet.empty())
            vermerke(*t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Korrektur",
                     satz("%1: Wertungen im Tanz %2 geleert.", rundenName(*t, m_runde), effektiveTaenze(*t, *r)[static_cast<size_t>(tanz)]));
    }
    for (auto &zeile : r->wertungen[static_cast<size_t>(tanz)])
        std::fill(zeile.begin(), zeile.end(), 0);
    if (KreuzTabelle *tab = kreuzTabelle(tanz))
        for (int z = 0; z < tab->rowCount(); ++z)
            for (int s = 0; s < tab->columnCount(); ++s)
                tab->setzeKreuz(z, s, false);
    markiere(tanz);
    aktualisiereAuswertung();
    m_k.geaendert();
}

void RundenSeite::aktualisiereAuswertung()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || istPlatzierungsrunde(*r))
        return;

    // Abweichungen von der Vorgabe
    QStringList abw;
    const auto &taenze = effektiveTaenze(*t, *r);
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    for (size_t d = 0; d < r->wertungen.size() && d < taenze.size(); ++d)
        for (size_t w = 0; w < richter.size(); ++w) {
            const int k = kreuzeVon(*r, d, w);
            if (k != r->zuQualifizieren)
                abw << tr("%1 – %2: %3").arg(anzeigeTanz(taenze[d]), kennungText(richter, static_cast<int>(w))).arg(k);
        }
    const int zeigen = 6;
    QString abwText;
    if (!abw.isEmpty()) {
        abwText = tr("Abweichung von der Vorgabe (%1 Kreuze): %2").arg(r->zuQualifizieren).arg(abw.mid(0, zeigen).join(QStringLiteral(", ")));
        if (abw.size() > zeigen)
            abwText += tr(" … und %1 weitere").arg(abw.size() - zeigen);
    }
    QStringList nichtDa;
    for (const Rundenausfall &a : r->ausfaelle)
        if (std::any_of(richter.begin(), richter.end(), [&](const auto &x) {
                const auto l = ausfallkreuze(*t, *r, x->id, true);
                return std::any_of(l.begin(), l.end(), [&](const Ausfallkreuz &k) { return r->startnummern[static_cast<size_t>(k.starter)] == a.startnummer; });
            }))
            nichtDa << QString::number(a.startnummer);
    if (!nichtDa.isEmpty())
        abwText += (abwText.isEmpty() ? QString() : QStringLiteral("\n"))
                   + tr("⚠ Kreuz bei Nr. %1, tanzt in dieser Runde nicht. Es zählt im Ergebnis nicht.").arg(nichtDa.join(QStringLiteral(", ")));
    // Auch die Runden, in denen die Kreuze dieser mitzählen (Diamond Cup).
    bool feldOffen = false;
    for (int k = m_runde; k < static_cast<int>(t->runden.size()); ++k)
        if (const auto &mit = t->runden[static_cast<size_t>(k)].kreuzeAusRunden; k == m_runde || std::find(mit.begin(), mit.end(), m_runde) != mit.end())
            feldOffen = feldOffen || feldNachKorrekturOffen(*t, k, regelnDesTurniers(*m_k.v, *t));
    if (feldOffen)
        abwText += (abwText.isEmpty() ? QString() : QStringLiteral("\n"))
                   + tr("⚠ Nach diesem Ergebnis kämen andere Paare weiter als in der schon angelegten nächsten Runde. Die Turnierleitung "
                        "entscheidet im Reiter der laufenden Runde: mit „Zurück“ bis zur Qualifikation, dann „Nächste Runde anlegen“.");
    m_abweichung->setText(abwText);

    const Kreuzauswertung a = werteKreuzrunde(*t, m_runde, regelnDesTurniers(*m_k.v, *t));
    Vorrundenergebnis e = a.ergebnis;
    NaechsteRunde x = a.naechste;
    // Mehrheit der Kreuze (Formation) oder Teiler mit Gleichstand (JMC Solo, Duo): Schnitt und Begründung aus der Schnittanalyse.
    // Ebenso die vorgegebene Zahl beim Diamond Cup.
    const bool mehrheit = kreuzphase(*t, m_runde, regelnDesTurniers(*m_k.v, *t)) || zielzahlphase(*t, m_runde, regelnDesTurniers(*m_k.v, *t));
    QString mehrheitText;
    if (mehrheit) {
        const Schnittanalyse sa = schnittanalyse(*t, m_runde, regelnDesTurniers(*m_k.v, *t));
        x = sa.basis;
        e.moeglicheSchnitte = sa.basis.moeglicheSchnitte;
        if (sa.vorschlag >= 0)
            mehrheitText = tr("%1 kommen weiter: %2")
                               .arg(sa.optionen[static_cast<size_t>(sa.vorschlag)].paare)
                               .arg(regelText(*m_k.v, *t, kernText(sa.optionen[static_cast<size_t>(sa.vorschlag)].begruendung)));
        else
            mehrheitText = tr("Die Regel lässt keinen eindeutigen Schnitt zu. Die Turnierleitung entscheidet.");
    }

    // Schnitt: Vorschlag aus bestimmeNaechsteRunde, Nutzerwahl bleibt erhalten.
    int schnitt = static_cast<int>(x.starter.size());
    if (m_schnittVomNutzer && m_schnitt->currentIndex() >= 0) {
        const int gewaehlt = m_schnitt->currentData().toInt();
        if (std::find(e.moeglicheSchnitte.begin(), e.moeglicheSchnitte.end(), gewaehlt) != e.moeglicheSchnitte.end())
            schnitt = gewaehlt;
    } else if (std::find(e.moeglicheSchnitte.begin(), e.moeglicheSchnitte.end(), r->schnitt) != e.moeglicheSchnitte.end()) {
        schnitt = r->schnitt; // OP-3: schon entschieden (Chairperson, geführter Ablauf)
    }
    {
        const QSignalBlocker b(m_schnitt);
        m_schnitt->clear();
        for (int k : e.moeglicheSchnitte)
            m_schnitt->addItem(starterText(*m_k.v, *t, tr("%1 Paare")).arg(k), k);
        m_schnitt->setCurrentIndex(m_schnitt->findData(schnitt));
    }
    m_schnitt->setEnabled(e.moeglicheSchnitte.size() > 1);
    Rundenart art = x.entscheidung == Entscheidung::Zwischenrunde ? Rundenart::Zwischenrunde : Rundenart::Endrunde;
    if (x.entscheidung == Entscheidung::Turnierleitung || schnitt != static_cast<int>(x.starter.size()))
        art = schnitt <= 7 ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
    if (!direktQualifizierte(*t, m_runde).empty()) // Hoffnungsrunde: die direkt Qualifizierten tanzen mit
        for (const Schnittoption &o : schnittanalyse(*t, m_runde, regelnDesTurniers(*m_k.v, *t)).optionen)
            if (o.paare == schnitt)
                art = o.ziel == Rundenziel::Endrunde ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
    m_naechsteArt->setCurrentIndex(m_naechsteArt->findData(static_cast<int>(art)));
    m_naechste->setEnabled(schnitt > 0 && schnitt < static_cast<int>(r->startnummern.size()) + 1);

    // Tabelle. Plätze der Ausgeschiedenen wie im Ablauf und im Aushang: Der Platz eines Disqualifizierten bleibt frei (C 19.1).
    const int n = static_cast<int>(e.reihenfolge.size());
    std::map<int, Platzbereich> frei;
    if (!e.ausgeschlossen.empty())
        for (const Qualifikationszeile &q : qualifikationszeilen(*t, m_runde, schnitt, regelnDesTurniers(*m_k.v, *t)))
            frei[q.startnummer] = q.platz;
    const Tabellenaufbau aufbau(m_auswertung);
    m_auswertung->setRowCount(n);
    m_auswertung->horizontalHeaderItem(2)->setText(starterText(*m_k.v, *t, tr("Paar")));
    for (int z = 0; z < n; ++z) {
        const int s = e.reihenfolge[static_cast<size_t>(z)];
        const int k = e.kreuze[static_cast<size_t>(s)];
        int erster = z, letzter = z;
        while (erster > 0 && e.kreuze[static_cast<size_t>(e.reihenfolge[static_cast<size_t>(erster - 1)])] == k)
            --erster;
        while (letzter + 1 < n && e.kreuze[static_cast<size_t>(e.reihenfolge[static_cast<size_t>(letzter + 1)])] == k)
            ++letzter;
        const int nr = r->startnummern[static_cast<size_t>(s)];
        const Starter *st = starterMitNummer(*m_k.v, *t, nr);
        const bool weiter = z < schnitt;
        const auto f = frei.find(nr);
        auto *platz = festesItem(f != frei.end() ? QString::fromStdString(platzText(f->second)) : platzText((erster + letzter) / 2.0 + 1, letzter - erster + 1), Qt::AlignCenter);
        m_auswertung->setItem(z, 0, platz);
        m_auswertung->setItem(z, 1, festesItem(QString::number(nr), Qt::AlignCenter));
        m_auswertung->setItem(z, 2, festesItem(st ? paarName(*st) : tr("(nicht in der Startliste)")));
        m_auswertung->setItem(z, 3, festesItem(QString::fromStdString(wertungskreuzeText(*t, *r, nr)), Qt::AlignCenter));
        m_auswertung->setItem(z, 4, festesItem(weiter ? QStringLiteral("✓") : QString(), Qt::AlignCenter));
        for (int c = 0; c < 5; ++c)
            m_auswertung->item(z, c)->setBackground(weiter ? QBrush(weiterFarbe()) : QBrush());
    }

    for (int s : e.ausgeschlossen) { // disqualifiziert: ohne Platz am Ende (C 19.1)
        const int z = m_auswertung->rowCount();
        m_auswertung->insertRow(z);
        const int nr = r->startnummern[static_cast<size_t>(s)];
        const Starter *st = starterMitNummer(*m_k.v, *t, nr);
        m_auswertung->setItem(z, 0, festesItem(tr("disq."), Qt::AlignCenter));
        m_auswertung->setItem(z, 1, festesItem(QString::number(nr), Qt::AlignCenter));
        m_auswertung->setItem(z, 2, festesItem(st ? paarName(*st) : QString()));
        m_auswertung->setItem(z, 3, festesItem(QString::number(e.kreuze[static_cast<size_t>(s)]), Qt::AlignCenter));
        m_auswertung->setItem(z, 4, festesItem(QString(), Qt::AlignCenter));
    }

    // Entscheidung
    const bool wdsf = verbandDesTurniers(*t) == Verband::WDSF; // sonst nimmt starterText dem TAF-Turnier die TSO heraus
    QStringList zeilen;
    if (mehrheit)
        zeilen << mehrheitText;
    else
        zeilen << starterText(*m_k.v, *t, tr("Vorgabe: %1 Paare kommen weiter.")).arg(a.teiler);
    if (!mehrheit)
        switch (x.entscheidung) {
    case Entscheidung::Zwischenrunde: zeilen << (wdsf ? tr("Weiter mit einer <b>Zwischenrunde</b>.") : starterText(*m_k.v, *t, tr("Nach TSO: weiter mit einer <b>Zwischenrunde</b>."))); break;
    case Entscheidung::Endrunde: zeilen << (wdsf ? tr("Weiter mit der <b>Endrunde</b>.") : starterText(*m_k.v, *t, tr("Nach TSO: weiter mit der <b>Endrunde</b>."))); break;
    case Entscheidung::Turnierleitung:
        zeilen << (wdsf ? tr("<span style='color:%1'><b>Entscheidung der Chairperson</b></span> bei Gleichstand am Finalschnitt "
                             "(WDSF E.8.1.2). Schnitt und Art der nächsten Runde unten wählen.")
                        : starterText(*m_k.v, *t, tr("<span style='color:%1'><b>Entscheidung der Turnierleitung</b></span> – die TSO "
                             "regelt diesen Fall nicht ausdrücklich. Schnitt und Art der nächsten Runde unten wählen.")))
                      .arg(htmlFarbe(Farbrolle::Fehler));
        break;
    }
    if (x.platzgleichheitAmTeiler && !mehrheit)
        zeilen << starterText(*m_k.v, *t, wdsf ? tr("<b>Gleichstand am Schnitt:</b> %1 statt %2 Paare kommen weiter (WDSF E.8.1.2).")
                                                     : tr("<b>Gleichstand am Schnitt:</b> %1 statt %2 Paare kommen weiter (TSO F I 6.5.4.3)."))
                      .arg(x.starter.size())
                      .arg(a.teiler);
    QStringList schnitte;
    for (int k : e.moeglicheSchnitte)
        schnitte << QString::number(k);
    zeilen << tr("Mögliche Schnitte: %1").arg(schnitte.isEmpty() ? tr("–") : schnitte.join(QStringLiteral(", ")));
    if (const std::vector<int> stich = stichrundeNachRunde(*t, m_runde, schnitt, regelnDesTurniers(*m_k.v, *t)); !stich.empty()) {
        QStringList nr;
        for (int s : stich)
            nr << QString::number(s);
        zeilen << tr("<b>Stichrunde Pflicht</b> (%1): Nr. %2")
                      .arg(QString::fromStdString(tsoFundstelle(regelnDesTurniers(*m_k.v, *t), Fundstelle::StichrundePflicht)),
                           nr.join(QStringLiteral(", ")));
    } else {
        zeilen << tr("Stichrunde: nicht erforderlich.");
    }
    m_entscheidung->setText(zeilen.join(QStringLiteral("<br>")));
}

void RundenSeite::aktualisiereAuslosung()
{
    Turnier *t = turnier();
    Runde *r = runde();
    m_gruppen->clear();
    m_gruppen->setRowCount(0);
    m_gruppen->setColumnCount(0);
    if (!t || !r)
        return;
    const bool da = hatAuslosung(*r);
    const bool passt = auslosungPasst(*t, *r);
    m_losen->setText(da ? tr("Neu auslosen …") : tr("Auslosen"));
    m_anpassen->setVisible(da && !passt);
    QString info;
    if (!da) {
        info = tr("Noch keine Auslosung. Gruppenzahl wählen und „Auslosen“, oder eine externe Auslosung übernehmen.");
    } else {
        const char *const herkunft[] = {"", "ausgelost", "von Hand angepasst", "extern übernommen"};
        info = tr(herkunft[static_cast<int>(r->auslosung.herkunft)]);
        if (r->auslosung.herkunft == Losherkunft::Ausgelost)
            info = !r->auslosung.jeTanz && r->auslosung.startwert == 0 ? tr("feste Gruppen nach Startnummer")
                                                                       : info + tr(" (Startwert %1)").arg(r->auslosung.startwert);
        const QDateTime z = QDateTime::fromString(qs(r->auslosung.zeitpunkt), Qt::ISODate);
        if (z.isValid())
            info += tr(" am %1").arg(z.toString(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm"))));
        if (!passt)
            info = tr("<span style='color:%1'><b>Passt nicht mehr zum Starterfeld</b></span> – %2. "
                      "Anpassen oder neu auslosen.").arg(htmlFarbe(Farbrolle::Fehler), info);
    }
    m_losInfo->setText(info);
    if (!da)
        return;
    const auto &taenzeDerRunde = effektiveTaenze(*t, *r);
    const Auslosung &los = r->auslosung.gruppen;
    const int nt = static_cast<int>(los.size());
    int gruppen = 0;
    for (const auto &tanz : los)
        gruppen = std::max(gruppen, static_cast<int>(tanz.size()));
    m_gruppen->setRowCount(nt);
    m_gruppen->setColumnCount(gruppen);
    const bool solo = !r->einzelvortrag && hatSolotaenze(*t, *r); // Spalten sind Startpositionen
    QStringList kopf, taenze;
    for (int g = 0; g < gruppen; ++g)
        kopf << (solo ? QStringLiteral("%1.") : tr("Gruppe %1")).arg(g + 1);
    for (int d = 0; d < nt; ++d)
        taenze << (d < static_cast<int>(taenzeDerRunde.size()) ? anzeigeTanz(taenzeDerRunde[static_cast<size_t>(d)])
                                                               : tr("Tanz %1").arg(d + 1));
    m_gruppen->setHorizontalHeaderLabels(kopf);
    m_gruppen->setVerticalHeaderLabels(taenze);
    for (int d = 0; d < nt; ++d)
        for (int g = 0; g < static_cast<int>(los[static_cast<size_t>(d)].size()); ++g) {
            QStringList nr;
            for (int x : los[static_cast<size_t>(d)][static_cast<size_t>(g)])
                nr << QString::number(x);
            if (solo && !istSoloauftritt(*t, *r, d))
                nr = {tr("alle")};
            m_gruppen->setItem(d, g, festesItem(nr.join(QStringLiteral(", "))));
        }
}

namespace {
std::string jetztIso()
{
    return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
}
} // namespace

bool RundenSeite::lose()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || r->startnummern.empty())
        return false;
    if (abgeschlossen() || beendetGesperrt()) // UX3-3: eine getanzte Runde wird nicht neu ausgelost
        return false;
    if (hatAuslosung(*r)
        && !(m_frage && m_frage(tr("Neu auslosen"),
                                tr("Für diese Runde liegt bereits eine Auslosung vor. Sie wird ersetzt; bereits "
                                   "gedruckte Wertungsrichterzettel und Auslosungslisten werden damit ungültig.\n\n"
                                   "Wirklich neu auslosen?"))))
        return false;
    if (r->einzelvortrag) { // Formation: Startfolge und WR-Gruppen (kern/formation.h)
        loseStartfolge(*t, m_runde, static_cast<std::uint64_t>(m_startwert->value()), jetztIso());
        loseWrGruppen(*t, m_runde, static_cast<std::uint64_t>(m_startwert->value()));
        aktualisiereAuslosung();
        m_k.geaendert();
        return true;
    }
    if (hatSolotaenze(*t, *r)) // Finale: Startfolge je Solotanz
        loseSolofolgen(*t, *r, static_cast<std::uint64_t>(m_startwert->value()), jetztIso());
    else if (istDuellfinale(*r))
        loseDuelle(*t, *r, static_cast<std::uint64_t>(m_startwert->value()), jetztIso());
    else
        loseRunde(*t, *r, losartDerRunde(*t, *r, regelnDesTurniers(*m_k.v, *t)), m_gruppenzahl->value(),
                  static_cast<std::uint64_t>(m_startwert->value()), jetztIso());
    aktualisiereAuslosung();
    m_k.geaendert();
    return true;
}

bool RundenSeite::passeAuslosungAn()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || !hatAuslosung(*r) || auslosungPasst(*t, *r))
        return false;
    if (abgeschlossen())
        return false;
    if (!(m_frage && m_frage(tr("Auslosung anpassen"),
                             starterText(*m_k.v, *t,
                                         tr("Entfallene Paare werden aus der Auslosung gestrichen, neue Paare in die "
                                            "jeweils kleinste Gruppe angehängt. Bereits gedruckte Zettel werden "
                                            "ungültig.\n\nAuslosung anpassen?")))))
        return false;
    passeRundenauslosungAn(*t, *r, antretendePaare(*r));
    r->auslosung.herkunft = Losherkunft::VonHand;
    r->auslosung.zeitpunkt = jetztIso();
    aktualisiereAuslosung();
    m_k.geaendert();
    return true;
}

bool RundenSeite::uebernehmeExtern(const QStringList &textJeTanz, bool alleGleich, QString *fehler)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return false;
    if (abgeschlossen(false)) {
        if (fehler)
            *fehler = tr("Das Turnier ist abgeschlossen. Änderungen nur nach „Korrektur: Turnier wieder öffnen …“.");
        return false;
    }
    const auto &taenze = effektiveTaenze(*t, *r);
    const int nt = static_cast<int>(taenze.size());
    std::vector<std::string> hinweise;
    std::vector<std::vector<std::vector<int>>> jeTanz;
    for (int d = 0; d < (alleGleich ? 1 : nt); ++d) {
        std::vector<std::string> zeilen;
        for (const QString &z : textJeTanz.value(d).split(QLatin1Char('\n')))
            zeilen.push_back(z.toStdString());
        std::vector<std::string> f;
        jeTanz.push_back(leseGruppenZeilen(zeilen, &f));
        for (const auto &x : f)
            hinweise.push_back((alleGleich ? std::string() : taenze[static_cast<size_t>(d)] + ", ") + x);
    }
    if (r->einzelvortrag) // je Auftritt eine Startnummer, auch wenn alle in einer Zeile stehen; vor dem Sortieren der Gruppen
        for (auto &tanz : jeTanz) {
            std::vector<std::vector<int>> einzeln;
            for (const auto &g : tanz)
                for (int nr : g)
                    einzeln.push_back({nr});
            tanz = std::move(einzeln);
        }
    const Auslosung a = baueAuslosung(jeTanz, nt, alleGleich);
    if (hinweise.empty()) {
        std::vector<std::string> namen = alleGleich ? std::vector<std::string>(taenze.size(), "Alle Tänze") : taenze;
        hinweise = pruefeAuslosung(a, antretendePaare(*r), nt, namen);
        if (alleGleich && !hinweise.empty()) // Meldungen nicht je Tanz wiederholen
            hinweise.resize(hinweise.size() / static_cast<size_t>(std::max(1, nt)));
    }
    if (hinweise.empty() && istDuellfinale(*r))
        if (const std::string h = duellHindernis(a); !h.empty())
            hinweise.push_back(h);
    if (!hinweise.empty()) {
        if (fehler) {
            QStringList l;
            for (const auto &h : hinweise)
                l << regelText(*m_k.v, *t, kernText(h));
            *fehler = l.join(QLatin1Char('\n'));
        }
        return false;
    }
    if (hatAuslosung(*r)
        && !(m_frage && m_frage(tr("Auslosung eingeben"),
                                tr("Die bestehende Auslosung wird durch die eingegebene ersetzt; bereits gedruckte "
                                   "Zettel werden ungültig.\n\nÜbernehmen?"))))
        return false;
    r->auslosung.gruppen = a;
    r->auslosung.herkunft = Losherkunft::Extern;
    r->auslosung.jeTanz = !alleGleich;
    r->auslosung.startwert = 0;
    r->auslosung.zeitpunkt = jetztIso();
    aktualisiereAuslosung();
    m_k.geaendert();
    return true;
}

void RundenSeite::externKnopf()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const auto &taenze = effektiveTaenze(*t, *r);
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Auslosung eingeben"));
    auto *l = new QVBoxLayout(&dialog);
    auto *erkl = new QLabel(tr("Je Zeile eine Gruppe (Startnummern durch Leerzeichen oder Komma getrennt) – oder "
                               "für eine Startreihenfolge je Zeile eine Startnummer. Jede Startnummer der Runde "
                               "muss je Tanz genau einmal vorkommen. Startnummern der Runde: %1")
                                .arg([&] {
                                    QStringList s;
                                    std::vector<int> n = antretendePaare(*r);
                                    std::sort(n.begin(), n.end());
                                    for (int x : n)
                                        s << QString::number(x);
                                    return s.join(QStringLiteral(", "));
                                }()),
                            &dialog);
    erkl->setWordWrap(true);
    l->addWidget(erkl);
    auto *gleich = new QCheckBox(tr("Für alle Tänze gleich"), &dialog);
    gleich->setChecked(!hatAuslosung(*r) || !r->auslosung.jeTanz);
    if (istDuellfinale(*r)) { // in jedem Tanz andere Gegner
        gleich->setChecked(false);
        gleich->hide();
    }
    l->addWidget(gleich);
    auto *reiter = new QTabWidget(&dialog);
    QList<QPlainTextEdit *> felder;
    for (size_t d = 0; d < taenze.size(); ++d) {
        auto *f = new QPlainTextEdit(reiter);
        if (hatAuslosung(*r) && d < r->auslosung.gruppen.size()) {
            QStringList zeilen;
            for (const auto &g : r->auslosung.gruppen[d]) {
                QStringList nr;
                for (int x : g)
                    nr << QString::number(x);
                zeilen << nr.join(u' ');
            }
            f->setPlainText(zeilen.join(u'\n'));
        }
        felder << f;
        reiter->addTab(f, anzeigeTanz(taenze[d]));
    }
    l->addWidget(reiter, 1);
    auto *einfuegen = knopf(tr("Aus Zwischenablage einfügen"), &dialog);
    l->addWidget(einfuegen, 0, Qt::AlignLeft);
    auto *meldung = new QLabel(&dialog);
    meldung->setWordWrap(true);
    meldung->setObjectName(QStringLiteral("warnung"));
    l->addWidget(meldung);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    l->addWidget(knoepfe);
    auto aktualisiere = [&] {
        for (int d = 1; d < reiter->count(); ++d)
            reiter->setTabEnabled(d, !gleich->isChecked());
        reiter->setTabText(0, gleich->isChecked() ? tr("Alle Tänze") : anzeigeTanz(taenze.front()));
        if (gleich->isChecked())
            reiter->setCurrentIndex(0);
    };
    aktualisiere();
    connect(gleich, &QCheckBox::toggled, &dialog, aktualisiere);
    connect(einfuegen, &QPushButton::clicked, &dialog, [&] {
        if (auto *f = qobject_cast<QPlainTextEdit *>(reiter->currentWidget()))
            f->setPlainText(QGuiApplication::clipboard()->text().trimmed());
    });
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, [&] {
        QStringList texte;
        for (auto *f : felder)
            texte << f->toPlainText();
        QString fehler;
        if (uebernehmeExtern(texte, gleich->isChecked(), &fehler))
            dialog.accept();
        else if (!fehler.isEmpty())
            meldung->setText(kernText(fehler));
    });
    dialog.resize(560, 460);
    dialog.exec();
}

bool RundenSeite::legeErsteRundeAn(QString *fehler)
{
    Turnier *t = turnier();
    if (!t)
        return false;
    if (abgeschlossen(false)) {
        if (fehler)
            *fehler = tr("Das Turnier ist abgeschlossen. Änderungen nur nach „Korrektur: Turnier wieder öffnen …“.");
        return false;
    }
    if (t->runden.empty()) {
        const bool ok = beginneMitErsterRunde(m_k, m_turnier, m_frage, fehler, this);
        waehleRunde(ok ? 0 : -1);
        return ok;
    }
    // Nur als anwesend vermerkte Paare (Annahme F10); ist noch niemand
    // vermerkt (freie Seiten ohne Check-in), alle startenden.
    const bool nurAnwesende = annahmen().nurAnwesendeInErsteRunde && nummernErsteRunde(*t, true).size() >= 2;
    if (!nachmeldungenBestaetigen(this, *m_k.v, *t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString()))
        return false;
    QString f;
    if (!legeErsteRundeMitDialogAn(this, *m_k.v, *t, nurAnwesende, regelnDesTurniers(*m_k.v, *t), f)) {
        if (fehler)
            *fehler = f;
        return false;
    }
    beginneMitRunde(*t, 0);
    m_k.geaendert();
    waehleRunde(0);
    return true;
}

bool RundenSeite::legeNaechsteRundeAn(int anzahl, Rundenart art, QString *fehler)
{
    Turnier *t = turnier();
    if (!t)
        return false;
    if (abgeschlossen(false)) {
        if (fehler)
            *fehler = tr("Das Turnier ist abgeschlossen. Änderungen nur nach „Korrektur: Turnier wieder öffnen …“.");
        return false;
    }
    std::string f;
    // Verlangt der Ablauf (Schema 2) eine Entscheidung der Turnierleitung: Dialog (Schritt 8).
    if (!legeNaechsteRundeMitEntscheidungAn(this, *t, m_runde, anzahl, art, regelnDesTurniers(*m_k.v, *t),
                                            QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), &f)) {
        if (fehler)
            *fehler = kernText(f);
        return false;
    }
    const int neu = m_runde + 1; // geaendert() kann die Seite schon auf die neue Runde stellen
    beginneMitRunde(*t, neu);
    m_k.geaendert();
    waehleRunde(neu);
    return true;
}

void RundenSeite::ersteRundeKnopf()
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (abgeschlossen())
        return;
    if (!t->runden.empty() && !bestaetigeErsetzen(tr("Neu beginnen"), 0, true))
        return;
    QString fehler;
    if (legeErsteRundeAn(&fehler)) {
        if (KreuzTabelle *tab = kreuzTabelle(0))
            tab->setFocus();
    } else if (!fehler.isEmpty()) {
        Systemmeldung::information(this, tr("Runde anlegen"), kernText(fehler));
    }
}

void RundenSeite::naechsteRundeKnopf_()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || abgeschlossen())
        return;
    if (!m_abweichung->text().isEmpty()
        && !Systemmeldung::bestaetige(this, tr("Nächste Runde anlegen"),
                                 tr("Nicht alle Wertungsrichter haben die vorgegebene Zahl an Kreuzen gesetzt. "
                                    "Trotzdem auswerten und die nächste Runde anlegen?"),
                                      tr("Trotzdem anlegen")))
        return;
    const bool spaeter = m_runde + 1 < static_cast<int>(t->runden.size());
    if (spaeter && !bestaetigeErsetzen(tr("Nächste Runde anlegen"), m_runde + 1, false))
        return;
    QString fehler;
    const auto art = static_cast<Rundenart>(m_naechsteArt->currentData().toInt());
    if (!legeNaechsteRundeAn(m_schnitt->currentData().toInt(), art, &fehler) && !fehler.isEmpty()) // leer: Entscheidung abgebrochen
        Systemmeldung::information(this, tr("Nächste Runde anlegen"), kernText(fehler));
}

QString RundenSeite::ersetzenText(int ab, bool ersteRunde) const
{
    const Turnier *t = turnier();
    return t ? rundenErsetzenText(m_k, *t, ab, ersteRunde) : QString();
}

bool RundenSeite::bestaetigeErsetzen(const QString &titel, int ab, bool ersteRunde)
{
    const Turnier *t = turnier();
    return t && bestaetigeRundenErsetzen(this, m_k, *t, ab, ersteRunde, titel, QString(), m_frage);
}

} // namespace tz
