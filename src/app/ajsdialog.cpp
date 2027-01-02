#include "ajsdialog.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"
#include "systemfarben.h"
#include "ajsausfall.h"
#include "ajsausfallfrage.h"
#include "ajsfestlegungsseite.h"
#include "ajsfolgerunde.h"
#include "ajstexte.h"
#include "eingabetabelle.h"
#include "entscheidungsdialog.h"
#include "starterbezeichnung.h"

#include "kern/satz.h"
#include "kern/ajs.h"
#include "kern/ajsskating.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/regelwerk.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "systemmeldung.h"

#include <algorithm>

#include <QApplication>
#include <QDateTime>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QTableWidgetItem *festesItem(const QString &text)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(i->flags() & ~Qt::ItemIsEditable);
    return i;
}

} // namespace

AjsRundenDialog::AjsRundenDialog(const Veranstaltung &v, const Turnier &t, int ri, const Regelwerk &regeln,
                                 QWidget *eltern, AjsDialogSeite seite)
    : QDialog(eltern), m_v(v), m_regeln(regeln), m_t(t), m_ri(ri), m_beginn(ri)
{
    m_start = runde().ajs;
    m_startKreuze = runde().zuQualifizieren;
    setWindowTitle(tr("Absolute Wertung (AJS) – %1").arg(anzeigeRunde(m_v, t, ri)));
    resize(900, 620);
    auto *l = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);

    m_tabs->addTab(baueFestlegung(), tr("Festlegung"));
    m_tabs->addTab(baueErfassung(), tr("Erfassung"));
    m_tabs->addTab(baueErgebnis(), tr("Ergebnis"));

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = bb->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Übernehmen"));
    l->addWidget(m_tabs, 1);
    l->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (i != 1 && !haltAnRotemFeld() && i == 2)
            fuelleErgebnis();
    });

    fuelleFestlegung();
    if (seite == AjsDialogSeite::Festlegung) {
        m_tabs->setTabEnabled(1, false);
        m_tabs->setTabEnabled(2, false);
    } else {
        m_tabs->setCurrentIndex(seite == AjsDialogSeite::Ergebnis ? 2 : 1);
    }
}

QWidget *AjsRundenDialog::baueFestlegung()
{
    AjsFestlegungsseite::Wege w;
    w.toleranz = [this](int h) { setzeToleranz(h); };
    w.fassung = [this](const std::string &f) { setzeFassung(f); };
    w.kriterien = [this](int n) { setzeKriterien(n); };
    w.kreuze = [this](int n) { setzeKreuze(n); };
    w.vorschlag = [this] { schlageGruppenVor(); };
    w.gruppe = [this](int id, int gruppe) { setzeGruppe(id, gruppe); };
    w.ausgefallen = [this](int id, bool aus) { setzeAusgefallen(id, aus); };
    w.wrName = [this](int id) { return wrName(id); };
    m_festlegung = new AjsFestlegungsseite(std::move(w), m_tabs);
    return m_festlegung;
}

QLabel *AjsRundenDialog::festlegungStand() const
{
    return m_festlegung->stand();
}

void AjsRundenDialog::schlageGruppenVor()
{
    if (!istAjsRunde(runde()))
        return;
    runde().ajs.gruppen = schlageAjsGruppenVor(effektiveWertungsrichter(m_t, runde()),
                                               static_cast<int>(runde().ajs.regeln.gruppen.size()));
    fuelleFestlegung();
}

QWidget *AjsRundenDialog::baueErfassung()
{
    auto *ew = new QWidget(m_tabs);
    auto *el = new QVBoxLayout(ew);
    auto *kopf = new QHBoxLayout;
    m_wr = new QComboBox(ew);
    m_tanz = new QComboBox(ew);
    kopf->addWidget(new QLabel(tr("Zettel von"), ew));
    kopf->addWidget(m_wr, 1);
    kopf->addWidget(new QLabel(tr("Tanz"), ew));
    kopf->addWidget(m_tanz, 1);
    m_fortschritt = new QLabel(ew);
    m_fortschritt->setObjectName(QStringLiteral("ajsFortschritt"));
    m_erfassung = new EingabeTabelle(ew);
    m_erfassung->verticalHeader()->hide();
    m_erfassung->setEditTriggers(QAbstractItemView::AnyKeyPressed | QAbstractItemView::DoubleClicked
                                 | QAbstractItemView::EditKeyPressed);
    m_erfassung->setToolTip((istAjsRunde(runde()) && ajsMitSkating(runde().ajs.regeln)
                                 ? tr("Eingabe ohne Komma möglich: 87 = 8,7; 9 = 9,0; 10 = 10,0.")
                                 : tr("Eingabe ohne Komma möglich: 875 = 8,75; 9 = 9,00; 85 = 8,50."))
                            + QLatin1Char(' ')
                            + tr("Eingabe springt zur nächsten Zeile, am Ende zum nächsten Tanz, danach zum nächsten Wertungsrichter; Bild ab/auf blättert ebenso. Jeder Wert ist sofort gespeichert."));
    m_erfStand = new QLabel(ew);
    m_erfStand->setObjectName(QStringLiteral("hinweis"));
    m_erfStand->setWordWrap(true);
    el->addLayout(kopf);
    el->addWidget(m_fortschritt);
    m_grenzwahl = new QWidget(ew);
    m_grenzwahl->setObjectName(QStringLiteral("ajsGrenzwahl"));
    new QVBoxLayout(m_grenzwahl);
    m_grenzwahl->layout()->setContentsMargins(0, 0, 0, 0);
    m_grenzwahl->hide();
    el->addWidget(m_erfassung, 1);
    el->addWidget(m_grenzwahl);
    el->addWidget(m_erfStand);

    for (QComboBox *wahl : {m_wr, m_tanz})
        connect(wahl, &QComboBox::currentIndexChanged, this, &AjsRundenDialog::zettelGewechselt);
    connect(m_erfassung, &EingabeTabelle::eingabe, this, &AjsRundenDialog::feldFertig);
    connect(m_erfassung, &EingabeTabelle::blaettern, this, &AjsRundenDialog::blaettere);
    connect(m_erfassung, &QTableWidget::currentCellChanged, this, [this](int, int, int z, int s) {
        if (const auto *x = m_erfassung->item(z, s); x && !m_fuellt && !x->toolTip().isEmpty())
            QApplication::beep(); // unzulässigen Wert mit Pfeil oder Maus verlassen
    });
    connect(m_erfassung, &QTableWidget::itemChanged, this, &AjsRundenDialog::wertGeaendert);
    return ew;
}

void AjsRundenDialog::zettelGewechselt()
{
    if (m_fuellt)
        return;
    if (haltAnRotemFeld()) { // Zettel bleibt, bis der Wert stimmt oder leer ist
        m_fuellt = true;
        m_wr->setCurrentIndex(m_gezeigt.first);
        m_tanz->setCurrentIndex(m_gezeigt.second);
        m_fuellt = false;
        return;
    }
    fuelleErfassung();
}

QWidget *AjsRundenDialog::baueErgebnis()
{
    auto *rw = new QWidget(m_tabs);
    auto *rl = new QVBoxLayout(rw);
    m_ergebnis = new QTableWidget(rw);
    m_ergebnis->verticalHeader()->hide();
    m_ergebnis->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ergebnis->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_detail = new QPlainTextEdit(rw);
    m_detail->setReadOnly(true);
    auto *folge = new QHBoxLayout;
    m_weiter = new QSpinBox(rw);
    m_weiter->setRange(2, 999);
    auto *anlegen = new QPushButton(tr("Folgerunde anlegen …"), rw);
    auto *ausfall = new QPushButton(tr("Rückzug / Disqualifikation …"), rw);
    ausfall->setToolTip(starterText(m_v, m_t, tr("Paar zieht zurück (vor der Runde oder ab einem Tanz) oder wird disqualifiziert; "
                                                  "Rückzug zurücknehmen. Chairperson's Handbook 1.22/1.23.")));
    folge->addWidget(new QLabel(tr("Weiter kommen"), rw));
    folge->addWidget(m_weiter);
    folge->addWidget(new QLabel(starterText(m_v, m_t, tr("Paare")), rw));
    folge->addWidget(anlegen);
    m_redance = new QPushButton(tr("Redance …"), rw);
    m_redance->setObjectName(QStringLiteral("ajsRedance"));
    m_redance->setToolTip(tr("Gleichstand in der Setzliste: noch einmal tanzen lassen und die Plätze erfassen"));
    m_redance->hide();
    connect(m_redance, &QPushButton::clicked, this, &AjsRundenDialog::redance);
    folge->addWidget(m_redance);
    folge->addStretch();
    folge->addWidget(ausfall);
    rl->addWidget(m_ergebnis, 2);
    rl->addWidget(m_detail, 1);
    rl->addLayout(folge);

    connect(m_ergebnis, &QTableWidget::currentCellChanged, this, [this](int z) { zeigeDetail(z); });
    connect(anlegen, &QPushButton::clicked, this, [this] {
        if (legeFolgerundeAn(m_weiter->value())) {
            m_tabs->setTabEnabled(1, false);
            m_tabs->setTabEnabled(2, false);
        }
    });
    connect(ausfall, &QPushButton::clicked, this, &AjsRundenDialog::frageAusfall);
    return rw;
}

QString AjsRundenDialog::wrName(int id) const
{
    for (const auto &w : m_v.wertungsrichter)
        if (w.id == id)
            return w.kennung.empty() ? qs(w.name) : qs(w.kennung) + QStringLiteral(" – ") + qs(w.name);
    return tr("WR %1").arg(id);
}

void AjsRundenDialog::uebernehmeEingetroffene(const AjsRunde &beginn, const AjsRunde &aktuell)
{
    uebernehmeAjsWertungen(m_t.runden[static_cast<std::size_t>(m_beginn)].ajs, beginn, aktuell);
}

void AjsRundenDialog::setzeToleranz(int h)
{
    if (!istAjsRunde(runde()))
        return;
    runde().ajs.toleranz = h;
    const AjsToleranzvorgabe v = ajsToleranzvorgabe(runde().ajs.regeln, m_t.turnierform,
                                                    ajsRundentypImTurnier(runde().ajs.regeln, m_t, m_ri));
    if (h > 0 && v.chairperson)
        vermerke(satz("AJS: Toleranz %1 von der Chairperson festgelegt", ajsToleranzText(h)));
    else if (h > 0 && v.geltung && v.hundertstel > 0 && h != v.hundertstel)
        vermerke(satz("AJS: Toleranz %1 abweichend von der Vorgabe %2 (Chairperson's Handbook 4.2)", ajsToleranzText(h),
                      ajsToleranzText(v.hundertstel)));
    fuelleFestlegung();
}

bool AjsRundenDialog::setzeFassung(const std::string &fassung)
{
    if (!istAjsRunde(runde()) || runde().ajs.regeln.fassung == fassung)
        return false;
    std::string f;
    if (!stelleRundeAufAjsUm(m_t, m_ri, m_regeln, &f, fassung)) {
        fuelleFestlegung();
        festlegungStand()->setText(kernText(f));
        return false;
    }
    vermerke(satz("AJS: Runde auf AJS %1 umgestellt", fassung));
    fuelleFestlegung();
    return true;
}

void AjsRundenDialog::setzeKriterien(int n)
{
    const std::vector<int> wahl = ajsKriterienwahl(runde().ajs.regeln);
    if (!istAjsRunde(runde()) || n == runde().ajs.kriterien || std::find(wahl.begin(), wahl.end(), n) == wahl.end())
        return;
    if (!runde().ajs.wertungen.empty()) { // sonst stünde ein Wert unter dem falschen Kriterium
        fuelleFestlegung();
        festlegungStand()->setText(tr("In dieser Runde sind schon Wertungen erfasst, die Zahl der Werte steht damit fest."));
        return;
    }
    runde().ajs.kriterien = n;
    if (const int v = ajsKriterienvorgabe(runde().ajs.regeln, m_t.turnierform, ajsRundentypImTurnier(runde().ajs.regeln, m_t, m_ri)); v != n)
        vermerke(satz("AJS: %1 Werte je Gruppentanz, abweichend von der Vorgabe %2", n, v));
    fuelleFestlegung();
}

void AjsRundenDialog::setzeKreuze(int n)
{
    if (!istAjsRunde(runde()) || !ajsMitSkating(runde().ajs.regeln) || istPlatzierungsrunde(runde()) || n == runde().zuQualifizieren)
        return;
    if (!runde().ajs.wertungen.empty()) // verschiebt die Grenze unter schon abgegebenen Werten
        vermerke(satz("AJS: Zahl der Kreuze nach Beginn der Wertung von %1 auf %2 geändert", runde().zuQualifizieren, n));
    runde().zuQualifizieren = n;
    festlegungStand()->setText(kernzeilen(pruefeAjsFestlegung(m_t, runde())));
    m_weiter->setValue(n);
    fuelleErfassung(); // eine andere Grenze ergibt andere Gleichstände
}

// Vermerk mit der Bezeichnung des Turniers („Formation“ statt „Paar“).
void AjsRundenDialog::vermerke(const std::string &text)
{
    m_vermerke.push_back(starterText(m_v, m_t, qs(text)).toStdString());
}

bool AjsRundenDialog::markiereAusfall(int nr, int abTanz, Ausfallart art, const std::string &begruendung)
{
    return ausfallVermerkt(trageAjsAusfallEin(m_t, runde(), nr, abTanz, art, begruendung));
}

bool AjsRundenDialog::hebeAusfallAuf(int nr, const std::string &begruendung)
{
    return ausfallVermerkt(nimmAjsAusfallZurueck(runde(), nr, begruendung));
}

bool AjsRundenDialog::ausfallVermerkt(const std::optional<std::string> &vermerk)
{
    if (!vermerk)
        return false;
    vermerke(*vermerk);
    fuelleErgebnis();
    return true;
}

void AjsRundenDialog::frageAusfall()
{
    const auto w = frageAjsAusfall(this, m_v, m_t, runde());
    if (w && w->zuruecknehmen)
        hebeAusfallAuf(w->startnummer, w->begruendung);
    else if (w)
        markiereAusfall(w->startnummer, w->abTanz, w->art, w->begruendung);
}

void AjsRundenDialog::setzeGruppe(int id, int gruppe)
{
    if (!istAjsRunde(runde()))
        return;
    for (auto &g : runde().ajs.gruppen)
        g.erase(std::remove(g.begin(), g.end(), id), g.end());
    if (gruppe >= 0 && gruppe < static_cast<int>(runde().ajs.gruppen.size()))
        runde().ajs.gruppen[static_cast<std::size_t>(gruppe)].push_back(id);
    fuelleFestlegung();
}

void AjsRundenDialog::setzeAusgefallen(int id, bool aus)
{
    if (!istAjsRunde(runde()))
        return;
    setzeAjsAusgefallen(runde().ajs, id, aus);
    vermerke(aus ? satz("AJS: %1 für diese Runde als ausgefallen markiert", wrName(id).toStdString())
                 : satz("AJS: %1 wieder dabei", wrName(id).toStdString()));
    fuelleFestlegung();
}

void AjsRundenDialog::fuelleFestlegung()
{
    m_fuellt = true;
    const AjsFestlegung f(m_t, m_ri, m_regeln);
    m_festlegung->zeige(f, m_t, runde());
    fuelleZettelwahl();
    if (const auto weiter = f.weiter())
        m_weiter->setValue(*weiter);
    m_fuellt = false;
    fuelleErfassung();
}

void AjsRundenDialog::fuelleZettelwahl()
{
    const Runde &r = runde();
    m_wr->clear();
    for (int id : effektiveWertungsrichter(m_t, r))
        m_wr->addItem(wrName(id), id);
    if (kAjsAbzugSichtbar && istAjsRunde(r) && r.ajs.regeln.abzug != "keiner")
        m_wr->addItem(tr("Abzüge (Chairperson)"), -1);
    m_tanz->clear();
    const auto &taenze = effektiveTaenze(m_t, r);
    for (int i = 0; i < static_cast<int>(taenze.size()); ++i)
        m_tanz->addItem(anzeigeTanz(taenze[static_cast<std::size_t>(i)])
                            + (istAjsSolotanz(r, i) ? tr(" (Solo)") : QString()),
                        i);
}

void AjsRundenDialog::waehleZettel(int id, int tanz)
{
    m_fuellt = true;
    m_wr->setCurrentIndex(std::max(0, m_wr->findData(id)));
    m_tanz->setCurrentIndex(std::max(0, m_tanz->findData(tanz)));
    m_fuellt = false;
    fuelleErfassung();
}

std::vector<int> AjsRundenDialog::nummernfolge() const
{
    const Runde &r = runde();
    std::vector<int> n = r.einzelvortrag ? startfolge(m_t, r) : std::vector<int>{};
    if (n.size() == r.startnummern.size())
        return n;
    n = r.startnummern;
    std::sort(n.begin(), n.end());
    return n;
}

void AjsRundenDialog::fuelleErfassung()
{
    m_gezeigt = {m_wr->currentIndex(), m_tanz->currentIndex()};
    m_nummern = nummernfolge();
    zeigeFortschritt();
    m_fuellt = true;
    const QSignalBlocker sperre(m_erfassung);
    m_erfassung->clear();
    if (const QStringList kopf = zettelkopf(); kopf.isEmpty()) {
        m_erfassung->setRowCount(0);
    } else {
        m_erfassung->setColumnCount(static_cast<int>(kopf.size()));
        m_erfassung->setHorizontalHeaderLabels(kopf);
        m_erfassung->setRowCount(static_cast<int>(m_nummern.size()));
        for (int z = 0; z < static_cast<int>(m_nummern.size()); ++z)
            fuelleZettelzeile(z);
        m_erfassung->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_gewaehlt.clear();
        zeigeErfassungsstand();
    }
    m_fuellt = false;
}

// Spalten des gewählten Zettels; leer, wenn es hier nichts zu erfassen gibt (der Grund steht dann unten).
QStringList AjsRundenDialog::zettelkopf()
{
    const Runde &r = runde();
    if (!istAjsRunde(r) || m_wr->count() == 0 || m_tanz->count() == 0)
        return {};
    const int id = m_wr->currentData().toInt();
    const int tanz = m_tanz->currentData().toInt();
    if (id < 0)
        return {tr("Nr."), tr("Abzug (Punkte)"), tr("Grund")};
    const int g = ajsGruppeVon(r.ajs, id);
    if (g < 0 || ajsAusgefallen(r.ajs, id)) {
        m_erfStand->setText(g < 0 ? tr("Dieser Wertungsrichter ist keiner Gruppe zugeordnet.")
                                  : tr("Dieser Wertungsrichter ist für diese Runde als ausgefallen markiert."));
        return {};
    }
    const AjsTanzart art = ajsTanzart(r, tanz);
    QStringList kopf{tr("Nr.")};
    for (const AjsSpalte &x : ajsSpalten(r.ajs, tanz, g))
        kopf << (ajsMitSkating(r.ajs.regeln) || art == AjsTanzart::Solo ? qs(x.kuerzel) : qs(ajsKomponentenDerGruppe(r.ajs.regeln, g, art)));
    return kopf;
}

void AjsRundenDialog::fuelleZettelzeile(int z)
{
    const Runde &r = runde();
    const int id = m_wr->currentData().toInt();
    const int tanz = m_tanz->currentData().toInt();
    const int nr = m_nummern[static_cast<std::size_t>(z)];
    m_erfassung->setItem(z, 0, festesItem(QString::number(nr)));
    if (id < 0) {
        const int abzug = ajsAbzug(r.ajs, tanz, nr);
        QString grund;
        for (const auto &x : r.ajs.abzuege)
            if (x.tanz == tanz && x.startnummer == nr)
                grund = qs(x.grund);
        m_erfassung->setItem(z, 1, new QTableWidgetItem(abzug ? anzeigeZahl(ajsPunkteText(abzug)) : QString()));
        m_erfassung->setItem(z, 2, new QTableWidgetItem(grund));
        return;
    }
    const AjsEintrag *e = ajsWertung(r.ajs, tanz, nr, id);
    if (feldDurchAusfall(r, tanz, static_cast<int>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin()))) {
        for (int s = 0; s + 1 < m_erfassung->columnCount(); ++s) { // tanzt hier nicht (mehr): kein Feld zum Ausfüllen
            auto *aus = festesItem(QStringLiteral("–"));
            aus->setForeground(farbe(Farbrolle::Gedaempft));
            m_erfassung->setItem(z, 1 + s, aus);
        }
        return;
    }
    for (int s = 0; s + 1 < m_erfassung->columnCount(); ++s) {
        const int w = ajsWert(e, s);
        m_erfassung->setItem(z, 1 + s, new QTableWidgetItem(w >= 0 ? anzeigeZahl(ajsWertText(w, r.ajs.regeln, s)) : QString()));
    }
}

void AjsRundenDialog::tippe(int zeile, int spalte, const QString &text)
{
    if (QTableWidgetItem *i = m_erfassung->item(zeile, spalte)) {
        i->setText(text);
        if (i->toolTip().isEmpty() && zeile + 1 < m_erfassung->rowCount())
            m_erfassung->setCurrentCell(zeile + 1, spalte);
    }
}

void AjsRundenDialog::wertGeaendert(QTableWidgetItem *i)
{
    // Zeile und Spalte einmal lesen; danach nur mit den Zahlen arbeiten und die
    // Tabelle nicht aus dem Slot heraus neu aufbauen (das Item würde gelöscht).
    if (m_fuellt || !i || !i->tableWidget())
        return;
    const int z = i->row();
    const int spalte = i->column();
    if (spalte <= 0 || z < 0 || z >= static_cast<int>(m_nummern.size()))
        return;
    const int nr = m_nummern[static_cast<std::size_t>(z)];
    const int id = m_wr->currentData().toInt();
    if (id < 0 && spalte == 2) {
        grundGeaendert(z);
        return;
    }
    const QString text = i->text().trimmed();
    AjsZettel bogen = zettel();
    const QString fehler = id < 0 ? bogen.setzeAbzug(nr, text, abzugsgrund(z)) : bogen.setzeWert(nr, spalte - 1, text, m_nummern);
    if (fehler.isEmpty())
        gespeichert(m_tanz->currentData().toInt(), nr, id);
    {
        const QSignalBlocker sperre(m_erfassung); // unzulässige Eingabe ist nicht übernommen, die Zelle bleibt rot
        i->setBackground(fehler.isEmpty() ? QBrush() : QBrush(markierung(Farbrolle::Fehler, 70)));
        i->setToolTip(fehler);
        if (fehler.isEmpty() && !text.isEmpty())
            i->setText(bogen.anzeige(text, spalte - 1));
    }
    if (!fehler.isEmpty()) {
        m_erfStand->setText(fehler);
        return;
    }
    m_gewaehlt.clear();
    zeigeErfassungsstand();
    const bool skating = ajsMitSkating(runde().ajs.regeln);
    if (const QTableWidgetItem *jetzt = id >= 0 && !text.isEmpty() ? m_erfassung->item(z, spalte) : nullptr;
        jetzt && skating && bogen.ausreisser(nr, spalte - 1))
        m_erfStand->setText(tr("Bitte prüfen: %1 für Nr. %2 liegt weit neben den übrigen Werten dieses Zettels.").arg(jetzt->text()).arg(nr));
    zeigeFortschritt();
    if (skating)
        pruefeRoteFelder(z, spalte);
}

// Im Finale wird mit der Korrektur des einen Werts womöglich der andere frei, der daneben noch rot steht.
void AjsRundenDialog::pruefeRoteFelder(int ausser, int spalte)
{
    for (int k = 0; k < m_erfassung->rowCount(); ++k)
        if (QTableWidgetItem *x = k == ausser ? nullptr : m_erfassung->item(k, spalte); x && !x->toolTip().isEmpty()) {
            const QSignalBlocker sperre(m_erfassung);
            x->setToolTip({});
            wertGeaendert(x);
        }
}

std::string AjsRundenDialog::abzugsgrund(int zeile) const
{
    const auto *g = m_erfassung->item(zeile, 2);
    return g ? g->text().trimmed().toStdString() : std::string{};
}

// Punkte und Grund gehören zusammen: immer beide Spalten der Zeile speichern.
void AjsRundenDialog::grundGeaendert(int zeile)
{
    const int tanz = m_tanz->currentData().toInt();
    const int nr = m_nummern[static_cast<std::size_t>(zeile)];
    const std::string grund = abzugsgrund(zeile);
    const int abzug = ajsAbzug(runde().ajs, tanz, nr);
    setzeAjsAbzug(runde().ajs, tanz, nr, abzug, grund);
    if (abzug != 0)
        gespeichert(tanz, nr, -1);
    else if (!grund.empty())
        m_erfStand->setText(tr("Zum Grund fehlen noch die Abzugspunkte; ohne Punkte wird er nicht gespeichert."));
}

AjsZettel AjsRundenDialog::zettel()
{
    const int tanz = m_tanz->currentData().toInt(), wr = m_wr->currentData().toInt();
    return AjsZettel(m_t, m_ri, tanz, wr, m_erfassung->columnCount() - 1);
}

bool AjsRundenDialog::waehleAnGrenze(int spalte, const std::vector<int> &startnummern)
{
    Runde &r = runde();
    const int id = m_wr->currentData().toInt(), tanz = m_tanz->currentData().toInt();
    if (!istAjsRunde(r) || id < 0)
        return false;
    for (const AjsUnklar &u : ajsUnklareWerte(m_t, r, id, tanz)) {
        if (u.doppelt || u.spalte != spalte)
            continue;
        std::vector<int> reihe, gewaehlt;
        for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
            reihe.push_back(feldDurchAusfall(r, tanz, static_cast<int>(i)) ? -1 : ajsWert(ajsWertung(r.ajs, tanz, r.startnummern[i], id), spalte));
            if (std::find(startnummern.begin(), startnummern.end(), r.startnummern[i]) != startnummern.end())
                gewaehlt.push_back(static_cast<int>(i));
        }
        const std::vector<int> neu = ajsWaehleAnGrenze(reihe, r.zuQualifizieren, gewaehlt, r.ajs.regeln.schritt, r.ajs.regeln.wertMax);
        if (neu.empty())
            return false;
        for (std::size_t i = 0; i < neu.size(); ++i)
            if (neu[i] != reihe[i]) {
                std::vector<int> werte;
                for (int k = 0; k + 1 < m_erfassung->columnCount(); ++k)
                    werte.push_back(ajsWert(ajsWertung(r.ajs, tanz, r.startnummern[i], id), k));
                werte[static_cast<std::size_t>(spalte)] = neu[i];
                setzeAjsWerte(r.ajs, tanz, r.startnummern[i], id, werte);
                gespeichert(tanz, r.startnummern[i], id);
            }
        fuelleErfassung();
        return true;
    }
    return false;
}

// Eine Zeile je offenem Gleichstand, je Paar ein Knopf. Die Wahl steht danach in den Werten.
void AjsRundenDialog::fuelleGrenzwahl()
{
    auto *l = static_cast<QVBoxLayout *>(m_grenzwahl->layout());
    while (QLayoutItem *i = l->takeAt(0)) {
        if (QWidget *w = i->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete i;
    }
    const Runde &r = runde();
    const int id = m_wr->currentData().toInt();
    std::vector<AjsUnklar> offen;
    if (istAjsRunde(r) && id >= 0)
        offen = ajsUnklareWerte(m_t, r, id, m_tanz->currentData().toInt());
    std::erase_if(offen, [](const AjsUnklar &u) { return u.doppelt; });
    m_grenzwahl->setVisible(!offen.empty());
    if (offen.empty())
        return;
    const AjsUnklar u = offen.front(); // einer nach dem anderen
    auto *zeile = new QWidget(m_grenzwahl);
    auto *z = new QVBoxLayout(zeile);
    z->setContentsMargins(0, 0, 0, 0);
    auto *text = new QLabel(starterText(m_v, m_t, kernText(ajsUnklarText(r.ajs, u))) + QLatin1Char(' ')
                                + tr("Wen hat der Wertungsrichter gewählt? Dessen Wert steigt um %1.").arg(anzeigeZahl(ajsWertText(r.ajs.regeln.schritt, r.ajs.regeln))),
                            zeile);
    text->setObjectName(QStringLiteral("warnung"));
    text->setWordWrap(true);
    z->addWidget(text);
    auto *knoepfe = new QHBoxLayout;
    for (int nr : u.startnummern) {
        auto *k = new QPushButton(QString::number(nr), zeile);
        k->setCheckable(true);
        k->setChecked(std::find(m_gewaehlt.begin(), m_gewaehlt.end(), nr) != m_gewaehlt.end());
        connect(k, &QPushButton::clicked, this, [this, nr, u](bool an) {
            if (an)
                m_gewaehlt.push_back(nr);
            else
                std::erase(m_gewaehlt, nr);
            if (static_cast<int>(m_gewaehlt.size()) == u.zuWaehlen) {
                const std::vector<int> wahl = m_gewaehlt;
                m_gewaehlt.clear();
                QMetaObject::invokeMethod(this, [this, u, wahl] { // erst nach dem Klick, der Knopf verschwindet dabei
                    waehleAnGrenze(u.spalte, wahl);
                    zeigeFortschritt();
                    if (!zettelUnklar())
                        naechsterOffenerZettel();
                }, Qt::QueuedConnection);
            }
        });
        knoepfe->addWidget(k);
    }
    knoepfe->addStretch();
    z->addLayout(knoepfe);
    l->addWidget(zeile);
}

bool AjsRundenDialog::zettelUnklar()
{
    fuelleGrenzwahl();
    if (m_grenzwahl->isHidden())
        return false;
    if (auto *k = m_grenzwahl->findChild<QPushButton *>())
        k->setFocus();
    return true;
}

void AjsRundenDialog::gespeichert(int tanz, int nr, int id)
{
    if (m_ri != m_beginn || !m_speichere || !m_speichere(runde().ajs, tanz, nr, id))
        m_eingegeben = true;
}

void AjsRundenDialog::zeigeFortschritt()
{
    const Runde &r = runde();
    if (!istAjsRunde(r))
        return;
    int soll = 0, ist = 0;
    for (int id : effektiveWertungsrichter(m_t, r))
        if (ajsGruppeVon(r.ajs, id) >= 0 && !ajsAusgefallen(r.ajs, id))
            for (int i = 0; i < static_cast<int>(effektiveTaenze(m_t, r).size()); ++i, ++soll)
                ist += ajsZettelstand(m_t, r, id, i).vollstaendig() && ajsUnklareWerte(m_t, r, id, i).empty();
    const QString stand = tr("%1 von %2 Zetteln vollständig").arg(ist).arg(soll);
    m_fortschritt->setText(m_zuletzt.isEmpty() ? stand : tr("%1 · zuletzt übernommen: ✓ %2").arg(stand, m_zuletzt));
}

bool AjsRundenDialog::haltAnRotemFeld()
{
    for (int s = 1; s < m_erfassung->columnCount(); ++s)
        for (int z = 0; z < m_erfassung->rowCount(); ++z)
            if (const auto *x = m_erfassung->item(z, s); x && !x->toolTip().isEmpty()) {
                QApplication::beep();
                m_tabs->setCurrentIndex(1);
                m_erfStand->setText(tr("Nicht übernommen: %1").arg(x->toolTip()));
                m_erfassung->setCurrentCell(z, s);
                m_erfassung->setFocus();
                return true;
            }
    return false;
}

void AjsRundenDialog::blaettere(int richtung)
{
    if (haltAnRotemFeld())
        return;
    const int n = m_tanz->count();
    const int k = m_wr->currentIndex() * n + m_tanz->currentIndex() + richtung;
    if (n == 0 || k < 0 || k >= m_wr->count() * n)
        return;
    waehleZettel(m_wr->itemData(k / n).toInt(), m_tanz->itemData(k % n).toInt());
    zumErstenOffenen();
}

void AjsRundenDialog::zumErstenOffenen()
{
    m_erfassung->setCurrentCell(0, 1);
    for (int s = 1; s < m_erfassung->columnCount(); ++s)
        for (int z = 0; z < m_erfassung->rowCount(); ++z)
            if (const auto *x = m_erfassung->item(z, s); m_wr->currentData().toInt() >= 0 && x && x->text().isEmpty()) {
                m_erfassung->setCurrentCell(z, s);
                return;
            }
}

QTableWidget *AjsRundenDialog::erfassung() const
{
    return m_erfassung;
}

void AjsRundenDialog::feldFertig(int zeile, int spalte)
{
    const QTableWidgetItem *i = m_erfassung->item(zeile, spalte);
    if (!i || !i->toolTip().isEmpty()) { // nicht übernommen: Feld ist rot, der Grund steht unten
        QApplication::beep();
        return;
    }
    if (m_wr->currentData().toInt() >= 0 && i->text().isEmpty()) { // doppelt gedrückt? Sonst rutschten alle folgenden Werte
        QApplication::beep();
        m_erfStand->setText(tr("Hier fehlt noch die Wertung für Nr. %1. Mit den Pfeiltasten bleibt das Feld offen.").arg(m_erfassung->item(zeile, 0)->text()));
        return;
    }
    const auto naechste = [this](int z, int s) { // überspringt Paare, die nicht (mehr) tanzen
        while (z < m_erfassung->rowCount() && !(m_erfassung->item(z, s) && m_erfassung->item(z, s)->flags() & Qt::ItemIsEditable))
            ++z;
        if (z < m_erfassung->rowCount())
            m_erfassung->setCurrentCell(z, s);
        return z < m_erfassung->rowCount();
    };
    if (naechste(zeile + 1, std::max(1, spalte)))
        return;
    const int id = m_wr->currentData().toInt();
    if (id < 0)
        return; // Abzüge: kein Zettel, der vollständig würde
    if (spalte + 1 < m_erfassung->columnCount() && naechste(0, spalte + 1))
        return;
    for (int s = 1; s < m_erfassung->columnCount(); ++s)
        for (int z = 0; z < m_erfassung->rowCount(); ++z)
            if (const auto *x = m_erfassung->item(z, s); x && (x->text().isEmpty() || !x->toolTip().isEmpty())) {
                QApplication::beep(); // Lücke im Zettel: dorthin, die Zahl der offenen Felder steht unten
                m_erfassung->setCurrentCell(z, s);
                return;
            }
    m_zuletzt = QStringLiteral("%1, %2").arg(m_wr->currentText(), m_tanz->currentText());
    if (zettelUnklar()) { // Auswahlrunde: gleicher Wert an der Grenze, der Wertungsrichter muss wählen
        QApplication::beep();
        zeigeFortschritt();
        return;
    }
    if (naechsterOffenerZettel())
        return;
    zeigeFortschritt();
    m_erfStand->setText(tr("Alle Zettel dieser Runde sind vollständig."));
    m_ok->setFocus(); // Eingabe schließt die Erfassung ab
}

bool AjsRundenDialog::naechsterOffenerZettel()
{
    const Runde &r = runde();
    const auto &ids = effektiveWertungsrichter(m_t, r);
    const int taenze = static_cast<int>(effektiveTaenze(m_t, r).size()), n = static_cast<int>(ids.size());
    const auto it = std::find(ids.begin(), ids.end(), m_wr->currentData().toInt());
    const int hier = static_cast<int>(it - ids.begin()) * taenze + m_tanz->currentData().toInt();
    for (int i = 1; i < taenze * n; ++i) {
        const int k = (hier + i) % (taenze * n);
        const int id = ids[static_cast<std::size_t>(k / taenze)];
        if (ajsGruppeVon(r.ajs, id) >= 0 && !ajsAusgefallen(r.ajs, id) 
            && (!ajsZettelstand(m_t, r, id, k % taenze).vollstaendig() || !ajsUnklareWerte(m_t, r, id, k % taenze).empty())) {
            waehleZettel(id, k % taenze);
            zumErstenOffenen();
            m_erfassung->setFocus();
            return true;
        }
    }
    return false;
}

void AjsRundenDialog::accept()
{
    if (!haltAnRotemFeld())
        QDialog::accept();
}

void AjsRundenDialog::reject()
{
    const AjsRunde &a = m_t.runden[static_cast<std::size_t>(m_beginn)].ajs;
    const bool festlegung = a.toleranz != m_start.toleranz || a.kriterien != m_start.kriterien || a.regeln.fassung != m_start.regeln.fassung
                            || m_t.runden[static_cast<std::size_t>(m_beginn)].zuQualifizieren != m_startKreuze || a.gruppen != m_start.gruppen || a.ausgefallen != m_start.ausgefallen;
    if (m_eingegeben || festlegung || !m_vermerke.empty()) {
        const QString text = m_eingegeben
                                 ? tr("Die seit dem Öffnen gemachten Eingaben werden verworfen.")
                                 : tr("Änderungen an Gruppen, Toleranz, Ausfällen oder der Folgerunde werden verworfen. Erfasste Wertungen "
                                      "bleiben gespeichert.");
        const bool ja = m_frage ? m_frage()
                                : Systemmeldung::bestaetige(this, windowTitle(), text, tr("Verwerfen"), QMessageBox::Warning);
        if (!ja)
            return;
    }
    QDialog::reject();
}

void AjsRundenDialog::zeigeErfassungsstand()
{
    if (istAjsRunde(runde()) && m_wr->currentData().toInt() >= 0)
        fuelleGrenzwahl();
    m_erfStand->setText(zettel().stand(m_v));
}

// Gleichstand in der Setzliste: Redance ansetzen (nullopt, die Runde wird danach angelegt) oder begründet verzichten.
std::optional<std::string> AjsRundenDialog::frageRedanceverzicht(const QString &text)
{
    QMessageBox m(QMessageBox::Question, tr("Redance"), text, QMessageBox::NoButton, this);
    m.setObjectName(QStringLiteral("redanceOffen"));
    const QAbstractButton *ja = m.addButton(tr("Redance …"), QMessageBox::AcceptRole);
    const QAbstractButton *ohne = m.addButton(tr("Ohne Redance weiter …"), QMessageBox::DestructiveRole);
    m.addButton(QMessageBox::Cancel);
    alsSheet(&m);
    Systemmeldung::zeige(m, tr("Redance"));
    if (m.clickedButton() == ja)
        redance();
    if (m.clickedButton() != ohne)
        return std::nullopt;
    bool ok = false;
    const std::string grund = QInputDialog::getText(this, tr("Ohne Redance weiter"), tr("Begründung (Pflicht, steht im Turnierbericht):"), QLineEdit::Normal, {}, &ok)
                                  .trimmed().toStdString();
    if (!ok || grund.empty())
        return std::nullopt;
    return grund;
}

void AjsRundenDialog::redance()
{
    // Zuerst ein angesetzter, der noch offen ist; sonst der nächste Gleichstand; sonst der letzte zum Ansehen.
    int index = -1;
    for (std::size_t i = 0; i < m_t.stichrunden.size(); ++i) {
        const Stichrunde &s = m_t.stichrunden[i];
        if (s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == m_ri
            && (index < 0 || !werteStichrundeImTurnier(m_t, s, m_regeln).auswertbar))
            index = static_cast<int>(i);
    }
    const Stichrundenanlass a = redanceAmSchnitt(m_t, m_ri, redanceGrenze(m_t, m_ri, m_regeln, m_weiter->value()), m_regeln);
    if (a.moeglich && (index < 0 || werteStichrundeImTurnier(m_t, m_t.stichrunden[static_cast<std::size_t>(index)], m_regeln).auswertbar)) {
        QStringList nr;
        for (int n : a.startnummern)
            nr << QString::number(n);
        if (isVisible()
            && Systemmeldung::question(this, tr("Redance"), tr("Nr. %1 stehen in der Setzliste gleich. Redance ansetzen?").arg(nr.join(QStringLiteral(", "))))
                   != QMessageBox::Yes)
            return;
        std::string fehler;
        if (!legeStichrundeAn(m_t, a, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Supervisor", m_regeln, &fehler)) {
            Systemmeldung::information(this, tr("Redance"), kernText(fehler));
            return;
        }
        index = static_cast<int>(m_t.stichrunden.size()) - 1;
        vermerke(satz("Redance angesetzt: Nr. %1", nr.join(QStringLiteral(", ")).toStdString()));
    }
    if (index < 0)
        return;
    if (isVisible() && m_redanceErfassen) {
        Stichrunde &s = m_t.stichrunden[static_cast<std::size_t>(index)];
        if (m_redanceErfassen(m_v, m_t, s, this))
            vermerke(stichrundenText(m_t, s, m_regeln));
    }
    fuelleErgebnis();
}

void AjsRundenDialog::fuelleErgebnis()
{
    m_redance->setVisible(ajsBuchstaben(runde().ajs.regeln)
                          && (redanceAmSchnitt(m_t, m_ri, redanceGrenze(m_t, m_ri, m_regeln, m_weiter->value()), m_regeln).moeglich
                              || std::any_of(m_t.stichrunden.begin(), m_t.stichrunden.end(),
                                             [this](const Stichrunde &s) { return s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == m_ri; })));
    m_detail->setPlainText(fuelleErgebnistabelle(m_ergebnis, m_v, m_t, runde()));
}

QString AjsRundenDialog::fuelleErgebnistabelle(QTableWidget *tabelle, const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    tabelle->clear();
    if (!istAjsRunde(r))
        return {};
    const AjsErgebnistext e(v, t, r);
    const QStringList kopf = e.kopf();
    tabelle->setColumnCount(static_cast<int>(kopf.size()));
    tabelle->setHorizontalHeaderLabels(kopf);
    if (!e.auswertbar()) {
        tabelle->setRowCount(0);
        return e.hinweise();
    }
    const Tabellenaufbau aufbau(tabelle);
    tabelle->setRowCount(e.zeilenzahl());
    for (int z = 0; z < e.zeilenzahl(); ++z) {
        const QStringList zeile = e.zeile(z);
        for (int s = 0; s < static_cast<int>(zeile.size()); ++s)
            tabelle->setItem(z, s, festesItem(zeile[s]));
    }
    tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    return e.hinweise();
}

void AjsRundenDialog::zeigeErgebnisFuerTest()
{
    m_tabs->setCurrentIndex(2);
    fuelleErgebnis();
    zeigeDetail(0);
}

void AjsRundenDialog::zeigeDetail(int zeile)
{
    if (const QString text = aufschluesselung(m_v, m_t, runde(), zeile); !text.isEmpty())
        m_detail->setPlainText(text);
}

QString AjsRundenDialog::aufschluesselung(const Veranstaltung &v, const Turnier &t, const Runde &r, int zeile)
{
    return AjsErgebnistext(v, t, r).aufschluesselung(zeile);
}

bool AjsRundenDialog::legeFolgerundeAn(int anzahl, int alle)
{
    m_vorFolgerunde = m_vermerke.size();
    if (folgerundeAngelegt(anzahl, alle))
        return true;
    m_vermerke.resize(m_vorFolgerunde); // keine Folgerunde: auch die Antwort zum Gleichstand gilt nicht
    return false;
}

bool AjsRundenDialog::folgerundeAngelegt(int anzahl, int alle)
{
    const AjsAuswertung e = werteAjsRunde(m_t, runde());
    if (!e.auswertbar) {
        if (isVisible())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernzeilen(e.fehler)));
        return false;
    }
    const std::string bisherigerGrund = runde().schnittBegruendung;
    const AjsFolgerunde folge(m_t, m_ri, m_regeln, e, anzahl);
    const std::optional<int> n = weiterkommende(folge, anzahl, alle);
    if (!n || !redanceGeklaert(*n, alle >= 0))
        return false;
    std::string f;
    // Verlangt der Ablauf (Schema 2) eine Entscheidung der Turnierleitung: Dialog (Schritt 8).
    if (!legeNaechsteRundeMitEntscheidungAn(this, m_t, m_ri, *n, folge.rundenart(*n), m_regeln,
                                            QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), &f)) {
        if (isVisible() && !f.empty())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernText(f)));
        runde().schnittBegruendung = bisherigerGrund;
        return false;
    }
    vermerke(satz("AJS: %1 Paare kommen weiter, Folgerunde angelegt", *n));
    m_ri = static_cast<int>(m_t.runden.size()) - 1;
    setWindowTitle(tr("Absolute Wertung (AJS) – %1").arg(anzeigeRunde(m_v, m_t, m_ri)));
    m_tabs->setCurrentIndex(0);
    fuelleFestlegung();
    return true;
}

// Zahl der Weiterkommenden mit Vermerk; nullopt: abgebrochen. `alle` wie bei legeFolgerundeAn.
std::optional<int> AjsRundenDialog::weiterkommende(const AjsFolgerunde &folge, int anzahl, int alle)
{
    const AjsAuswahl &w = folge.auswahl();
    switch (folge.lage()) {
    case AjsFolgerunde::Lage::Klar:
        return anzahl;
    case AjsFolgerunde::Lage::Abwaegung:
        return wiegeAb(folge, alle >= 0);
    case AjsFolgerunde::Lage::AlleWeiter:
        if (alle < 0 && isVisible())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernText(w.hinweis)));
        vermerke(AjsFolgerunde::vermerkAlleWeiter(w.mitAllen));
        return w.mitAllen;
    case AjsFolgerunde::Lage::Gleichstand:
        break;
    }
    alle = folge.antwort(alle);
    if (alle < 0)
        alle = frageGleichstand(folge);
    if (alle < 0)
        return std::nullopt;
    const int n = alle ? w.mitAllen : w.ohne;
    vermerke(AjsFolgerunde::vermerkGleichstand(n, alle != 0));
    return n;
}

// Hälfte und Höchstzahl gehen nicht zusammen: Die Chairperson entscheidet, das Programm wählt nicht.
std::optional<int> AjsRundenDialog::wiegeAb(const AjsFolgerunde &folge, bool automatisch)
{
    const Punkteschnittabwaegung &a = folge.abwaegung();
    int n = a.zuViele ? a.zuViele : a.zuWenige;
    std::string grund = "Testmodus: automatisch gewählt";
    if (!automatisch) {
        if (!isVisible())
            return std::nullopt;
        const Funktionaer *chair = m_t.rollen.chairmanId ? findeFunktionaer(m_v, m_t.rollen.chairmanId) : nullptr;
        const auto antwort = frageAbwaegung(this, a, starterText(m_v, m_t, kernText(a.grund)), chair ? qs(chair->name) : QString());
        if (!antwort)
            return std::nullopt;
        n = antwort->paare;
        grund = antwort->begruendung;
    }
    runde().schnittBegruendung = grund;
    vermerke(folge.vermerkAbwaegung(n, grund));
    return n;
}

// 1 = alle Gleichstehenden weiter, 0 = keines, -1 = abgebrochen
int AjsRundenDialog::frageGleichstand(const AjsFolgerunde &folge)
{
    const AjsAuswahl &w = folge.auswahl();
    const Punkteschnittwahl &z = folge.wahl();
    QString frage = starterText(m_v, m_t, kernText(w.hinweis));
    if (!z.hindernis.empty())
        frage += QStringLiteral("\n\n") + starterText(m_v, m_t, kernText(z.hindernis));
    QMessageBox m(QMessageBox::Question, windowTitle(), frage, QMessageBox::NoButton, this);
    const QAbstractButton *ja = z.alle ? m.addButton(tr("Alle %1 weiter").arg(w.mitAllen), QMessageBox::AcceptRole) : nullptr;
    const QAbstractButton *nein = z.ohne ? m.addButton(tr("Nur %1 weiter").arg(w.ohne), QMessageBox::RejectRole) : nullptr;
    m.addButton(QMessageBox::Cancel);
    alsSheet(&m); // macOS: Sheet am AJS-Dialog
    Systemmeldung::zeige(m, windowTitle());
    if (ja && m.clickedButton() == ja)
        return 1;
    return nein && m.clickedButton() == nein ? 0 : -1;
}

// Gleiche Setzplätze an der Grenze: Redance oder begründeter Verzicht
bool AjsRundenDialog::redanceGeklaert(int weiter, bool automatisch)
{
    const std::string offen = redanceOffen(m_t, m_ri, redanceGrenze(m_t, m_ri, m_regeln, weiter), m_regeln);
    if (offen.empty())
        return true;
    std::optional<std::string> grund;
    if (automatisch)
        grund = "Testmodus: ohne Redance";
    else if (isVisible())
        grund = frageRedanceverzicht(starterText(m_v, m_t, kernText(offen)));
    if (!grund)
        return false;
    runde().schnittBegruendung = *grund;
    vermerke(satz("Ohne Redance weiter, gleiche Setzplätze werden gelost: %1", *grund));
    return true;
}

} // namespace tz
