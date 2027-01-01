#include "ajsdialog.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"
#include "systemfarben.h"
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
#include <cstdlib>
#include <map>

#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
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

QString zeilen(const std::vector<std::string> &l)
{
    QStringList r;
    for (const auto &s : l)
        r << kernText(s);
    return r.join(u'\n');
}

QTableWidgetItem *festesItem(const QString &text)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(i->flags() & ~Qt::ItemIsEditable);
    return i;
}

// Letzte Spalte des Ergebnisses: Punkte, Kreuze oder die Summe der Tanzplätze mit der entscheidenden Regel.
QString gesamtText(const AjsAuswertung &e, const AjsPaarergebnis &p)
{
    if (e.art != AjsErgebnisart::Plaetze)
        return anzeigeZahl(ajsErgebnisText(e, p));
    if (p.letzter)
        return {};
    const QString summe = anzeigeZahl(QString::number(p.skating.summe).replace(QLatin1Char('.'), QLatin1Char(',')).toStdString());
    return p.skating.regel > 9 ? AjsRundenDialog::tr("%1 (Regel %2)").arg(summe).arg(p.skating.regel) : summe;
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

    // --- Gruppen und Toleranz ---
    auto *fw = new QWidget(m_tabs);
    auto *fl = new QVBoxLayout(fw);
    m_geltung = new QLabel(fw);
    m_geltung->setObjectName(QStringLiteral("hinweis"));
    m_geltung->setWordWrap(true);
    auto *form = new QFormLayout;
    m_toleranz = new QComboBox(fw);
    m_festForm = form;
    m_fassung = new QComboBox(fw);
    m_fassung->setObjectName(QStringLiteral("ajsFassung"));
    form->addRow(tr("Verfahren"), m_fassung);
    form->addRow(tr("Toleranz (Pflicht)"), m_toleranz);
    m_kriterien = new QComboBox(fw);
    m_kriterien->setObjectName(QStringLiteral("ajsKriterien"));
    form->addRow(tr("Werte je Gruppentanz"), m_kriterien);
    m_kreuze = new QSpinBox(fw);
    m_kreuze->setObjectName(QStringLiteral("ajsKreuze"));
    m_kreuze->setRange(1, 999);
    m_kreuze->setToolTip(tr("So viele Kreuze werden aus den höchsten Werten jedes Wertungsrichters, je Tanz und Wert."));
    form->addRow(tr("Kreuze (kommen weiter)"), m_kreuze);
    m_gruppen = new QTableWidget(fw);
    m_gruppen->setColumnCount(3);
    m_gruppen->setHorizontalHeaderLabels({tr("Wertungsrichter"), tr("Gruppe"), tr("Für diese Runde ausgefallen")});
    m_gruppen->verticalHeader()->hide();
    m_gruppen->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    auto *vorschlag = new QPushButton(tr("Abwechselnd vorschlagen"), fw);
    m_vorschlag = vorschlag;
    m_festStand = new QLabel(fw);
    m_festStand->setObjectName(QStringLiteral("hinweis"));
    m_festStand->setWordWrap(true);
    fl->addWidget(m_geltung);
    fl->addLayout(form);
    fl->addWidget(m_gruppen, 1);
    fl->addWidget(vorschlag, 0, Qt::AlignLeft);
    fl->addWidget(m_festStand);
    m_tabs->addTab(fw, tr("Festlegung"));

    // --- Erfassung ---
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
    m_tabs->addTab(ew, tr("Erfassung"));

    // --- Ergebnis ---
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
    m_tabs->addTab(rw, tr("Ergebnis"));

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = bb->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Übernehmen"));
    l->addWidget(m_tabs, 1);
    l->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_toleranz, &QComboBox::activated, this, [this] { setzeToleranz(m_toleranz->currentData().toInt()); });
    connect(m_fassung, &QComboBox::activated, this, [this] { setzeFassung(m_fassung->currentData().toString().toStdString()); });
    connect(m_kriterien, &QComboBox::activated, this, [this] { setzeKriterien(m_kriterien->currentData().toInt()); });
    connect(m_kreuze, &QSpinBox::valueChanged, this, [this](int n) {
        if (!m_fuellt)
            setzeKreuze(n);
    });
    connect(vorschlag, &QPushButton::clicked, this, [this] {
        if (!istAjsRunde(runde()))
            return;
        runde().ajs.gruppen = schlageAjsGruppenVor(effektiveWertungsrichter(m_t, runde()),
                                                   static_cast<int>(runde().ajs.regeln.gruppen.size()));
        fuelleFestlegung();
    });
    for (QComboBox *wahl : {m_wr, m_tanz})
        connect(wahl, &QComboBox::currentIndexChanged, this, [this] {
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
        });
    connect(m_erfassung, &EingabeTabelle::eingabe, this, &AjsRundenDialog::feldFertig);
    connect(m_erfassung, &EingabeTabelle::blaettern, this, &AjsRundenDialog::blaettere);
    connect(m_erfassung, &QTableWidget::currentCellChanged, this, [this](int, int, int z, int s) {
        if (const auto *x = m_erfassung->item(z, s); x && !m_fuellt && !x->toolTip().isEmpty())
            QApplication::beep(); // unzulässigen Wert mit Pfeil oder Maus verlassen
    });
    connect(m_erfassung, &QTableWidget::itemChanged, this, &AjsRundenDialog::wertGeaendert);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (i == 1)
            return;
        if (haltAnRotemFeld())
            return;
        if (i == 2)
            fuelleErgebnis();
    });
    connect(m_ergebnis, &QTableWidget::currentCellChanged, this, [this](int z) { zeigeDetail(z); });
    connect(anlegen, &QPushButton::clicked, this, [this] {
        if (legeFolgerundeAn(m_weiter->value())) {
            m_tabs->setTabEnabled(1, false);
            m_tabs->setTabEnabled(2, false);
        }
    });
    connect(ausfall, &QPushButton::clicked, this, &AjsRundenDialog::frageAusfall);

    fuelleFestlegung();
    if (seite == AjsDialogSeite::Festlegung) {
        m_tabs->setTabEnabled(1, false);
        m_tabs->setTabEnabled(2, false);
    } else {
        m_tabs->setCurrentIndex(seite == AjsDialogSeite::Ergebnis ? 2 : 1);
    }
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
        m_festStand->setText(kernText(f));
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
        m_festStand->setText(tr("In dieser Runde sind schon Wertungen erfasst, die Zahl der Werte steht damit fest."));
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
    m_festStand->setText(zeilen(pruefeAjsFestlegung(m_t, runde())));
    m_weiter->setValue(n);
    fuelleErfassung(); // eine andere Grenze ergibt andere Gleichstände
}

bool AjsRundenDialog::markiereAusfall(int nr, int abTanz, Ausfallart art, const std::string &begruendung)
{
    Runde &r = runde();
    if (!istAjsRunde(r) || std::find(r.startnummern.begin(), r.startnummern.end(), nr) == r.startnummern.end())
        return false;
    const int taenze = static_cast<int>(effektiveTaenze(m_t, r).size());
    if (abTanz < 0 || abTanz >= std::max(1, taenze))
        return false;
    if (art == Ausfallart::Disqualifikation && begruendung.empty())
        return false;
    auto &l = r.ausfaelle;
    const auto &tn = effektiveTaenze(m_t, r);
    const auto text = [&](const Rundenausfall &x) {
        const std::string art = x.art == Ausfallart::Disqualifikation ? satz("Disqualifikation") : satz("Rückzug");
        return (x.abTanz > 0 && x.abTanz < taenze ? satz("%1 ab %2", art, tn[static_cast<std::size_t>(x.abTanz)]) : art)
               + (x.begruendung.empty() ? "" : " (" + x.begruendung + ")");
    };
    const Rundenausfall neu{nr, abTanz, art, false, begruendung};
    if (const auto alt = std::find_if(l.begin(), l.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; }); alt != l.end()) {
        if (alt->art == Ausfallart::Disqualifikation && begruendung.empty())
            return false; // eine Entscheidung verschwindet nicht ohne Begründung (C 19.2)
        const std::string vorher = text(*alt);
        l.erase(alt);
        l.push_back(neu);
        vermerke(satz("AJS, Nr. %1: Vermerk „%2“ ersetzt durch „%3“", nr, vorher, text(neu)));
        fuelleErgebnis();
        return true;
    }
    l.push_back(neu);
    vermerke(art == Ausfallart::Disqualifikation ? satz("AJS: Paar %1 disqualifiziert (%2)", nr, begruendung)
             : abTanz == 0                     ? satz("AJS: Paar %1 zieht vor der Runde zurück", nr)
                                               : satz("AJS: Paar %1 zieht ab %2 zurück", nr, tn[static_cast<std::size_t>(abTanz)]));
    fuelleErgebnis();
    return true;
}

// Vermerk mit der Bezeichnung des Turniers („Formation“ statt „Paar“).
void AjsRundenDialog::vermerke(const std::string &text)
{
    m_vermerke.push_back(starterText(m_v, m_t, qs(text)).toStdString());
}

bool AjsRundenDialog::hebeAusfallAuf(int nr, const std::string &begruendung)
{
    auto &l = runde().ausfaelle;
    const auto alt = std::find_if(l.begin(), l.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
    if (alt == l.end())
        return false;
    const bool dq = alt->art == Ausfallart::Disqualifikation;
    if (dq && begruendung.empty())
        return false; // wie beim Eintragen: Entscheidung mit Begründung (C 19.2)
    const std::string grund = alt->begruendung.empty() ? "–" : alt->begruendung;
    l.erase(alt);
    vermerke(dq ? satz("AJS: Disqualifikation von Paar %1 (%2) zurückgenommen. Begründung: %3", nr, grund, begruendung)
                : satz("AJS: Rückzug von Paar %1 zurückgenommen", nr));
    fuelleErgebnis();
    return true;
}

void AjsRundenDialog::frageAusfall()
{
    const Runde &r = runde();
    if (!istAjsRunde(r) || r.startnummern.empty())
        return;
    QStringList paare{tr("– bitte wählen –")}; // nichts vorgewählt: ein schnelles OK trifft kein falsches Paar
    for (int nr : r.startnummern) {
        const Starter *s = starterMitNummer(m_v, m_t, nr);
        paare << QStringLiteral("%1 %2").arg(nr).arg(s ? qs(anzeigename(*s)) : QString());
    }
    bool ok = false;
    const QString p = QInputDialog::getItem(this, windowTitle(), starterText(m_v, m_t, tr("Paar (Startnummer)")), paare, 0, false, &ok);
    const int nr = p.section(QLatin1Char(' '), 0, 0).toInt();
    if (!ok || nr <= 0)
        return;
    const QStringList arten{tr("– bitte wählen –"), tr("Rückzug vor der Runde (Letzter, niemand rückt nach)"), tr("Rückzug ab einem Tanz"),
                            tr("Disqualifikation (Letzter der Runde)"), tr("Rückzug/Disqualifikation zurücknehmen")};
    const QString a = QInputDialog::getItem(this, windowTitle(), tr("Was ist geschehen?"), arten, 0, false, &ok);
    if (!ok)
        return;
    const int i = static_cast<int>(arten.indexOf(a)) - 1;
    if (i < 0)
        return;
    const auto da = std::find_if(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
    const bool warDq = da != r.ausfaelle.end() && da->art == Ausfallart::Disqualifikation;
    const auto frageGrund = [&] {
        return QInputDialog::getText(this, windowTitle(), tr("Begründung (Pflicht)"), QLineEdit::Normal, {}, &ok).trimmed().toStdString();
    };
    if (i == 3) {
        std::string grund;
        if (warDq) {
            grund = frageGrund();
            if (!ok || grund.empty()) {
                Systemmeldung::information(this, windowTitle(), tr("Ohne Begründung bleibt die Disqualifikation bestehen."));
                return;
            }
        }
        hebeAusfallAuf(nr, grund);
        return;
    }
    for (const Rundenausfall &x : r.ausfaelle) // eine Disqualifikation verschwindet nie stillschweigend
        if (x.startnummer == nr
            && !Systemmeldung::bestaetige(this, windowTitle(),
                                          tr("Für Nr. %1 ist schon vermerkt: %2. Ersetzen? Das wird im Turnierbericht vermerkt.")
                                              .arg(nr).arg((x.art == Ausfallart::Disqualifikation ? tr("Disqualifikation") : tr("Rückzug")) + (x.begruendung.empty() ? QString() : QStringLiteral(" (%1)").arg(qs(x.begruendung)))),
                                          tr("Ersetzen"), QMessageBox::Warning))
            return;
    int ab = 0;
    if (i == 1) {
        QStringList tn;
        const auto &taenze = effektiveTaenze(m_t, r);
        for (std::size_t k = 1; k < taenze.size(); ++k)
            tn << anzeigeTanz(taenze[k]);
        if (tn.isEmpty())
            return;
        const QString t = QInputDialog::getItem(this, windowTitle(), tr("Nicht mehr getanzt ab"), tn, 0, false, &ok);
        if (!ok)
            return;
        ab = static_cast<int>(tn.indexOf(t)) + 1;
    }
    std::string grund;
    if (i == 2 || warDq) { // auch wer eine Disqualifikation ersetzt, begründet es
        grund = frageGrund();
        if (!ok || grund.empty()) {
            if (warDq)
                Systemmeldung::information(this, windowTitle(), tr("Ohne Begründung bleibt die Disqualifikation bestehen."));
            return;
        }
    }
    markiereAusfall(nr, ab, i == 2 ? Ausfallart::Disqualifikation : Ausfallart::Aufgabe, grund);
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
    const Runde &r = runde();
    const bool ajs = istAjsRunde(r);
    const AjsGeltungspruefung g = ajsVorgesehen(m_regeln, m_t, m_ri);
    const AjsRegeln &regeln = ajs ? r.ajs.regeln : ajsRegelnFuer(m_regeln, m_t, m_ri);
    const AjsToleranzvorgabe tv = ajsToleranzvorgabe(regeln, m_t.turnierform, ajsRundentypImTurnier(regeln, m_t, m_ri));
    QString geltung = kernText(g.text);
    const bool skating = ajsMitSkating(regeln);
    const bool auswahl = skating && !istPlatzierungsrunde(r);
    if (skating)
        geltung += auswahl ? tr(" Die höchsten Werte jedes Wertungsrichters werden zu Kreuzen, gezählt wird die Summe der Kreuze.")
                           : tr(" Die Werte jedes Wertungsrichters werden zu Plätzen, gerechnet wird nach dem Skatingsystem.");
    if (skating)
        geltung += tr(" Vorläufig: Die WDSF hat dazu noch keine Regelschrift veröffentlicht. Bitte vor der Runde mit der Chairperson abstimmen.");
    else if (ajsBuchstaben(regeln))
        geltung = tr("Jeder Wertungsrichter gibt Punkte und den Besten einen Buchstaben (A, B, C, D, sonst X). Daraus entsteht die Setzliste.");
    else if (ajsEinstufung(regeln))
        geltung = regeln.klassenAbProzent.empty() ? tr("Jeder Wertungsrichter nennt je Starter eine Klasse. Es gilt die höchste, für die mehr als die Hälfte ist.")
                                                  : tr("Alle Punkte werden addiert, die Summe entscheidet über die Klasse.");
    else if (ajsNotensumme(regeln))
        geltung = tr("Jeder Wertungsrichter gibt für jeden Auftritt eine Note, die Noten werden addiert. Die kleinste Summe gewinnt.");
    else if (tv.chairperson)
        geltung += tr(" Toleranz und Zahl der Wertungsrichter legt die Chairperson fest (keine WDSF-Vorgabe): bitte "
                      "ausdrücklich wählen.");
    else if (tv.geltung && tv.hundertstel > 0)
        geltung += tr(" Vorgabe der Toleranz: %1 (Chairperson's Handbook 4.2); eine Abweichung wird im Ausdruck vermerkt.")
                       .arg(anzeigeZahl(ajsToleranzText(tv.hundertstel)));
    m_geltung->setText(geltung);
    m_toleranz->clear();
    m_toleranz->addItem(tv.chairperson ? tr("– Chairperson legt fest –") : tr("– bitte wählen –"), 0);
    for (int x : regeln.toleranzen)
        m_toleranz->addItem(anzeigeZahl(ajsToleranzText(x)) + (tv.geltung && x == tv.hundertstel ? tr(" (Vorgabe)") : QString()), x);
    m_toleranz->setCurrentIndex(std::max(0, m_toleranz->findData(ajs ? r.ajs.toleranz : 0)));
    m_toleranz->setEnabled(ajs);
    m_festForm->setRowVisible(m_toleranz, !skating && !ajsOhneToleranz(regeln));
    m_fassung->clear();
    std::vector<std::string> fassungen = ajsFassungen(m_regeln, m_t, m_ri);
    if (ajs && std::find(fassungen.begin(), fassungen.end(), regeln.fassung) == fassungen.end())
        fassungen.insert(fassungen.begin(), regeln.fassung);
    for (const std::string &x : fassungen)
        m_fassung->addItem(ajsOhneToleranz(regeln) ? qs(x) : QStringLiteral("AJS ") + anzeigeZahl(x), qs(x));
    m_fassung->setCurrentIndex(std::max(0, m_fassung->findData(qs(regeln.fassung))));
    m_festForm->setRowVisible(m_fassung, fassungen.size() > 1);
    m_fassung->setEnabled(ajs && r.ajs.wertungen.empty());
    m_kriterien->clear();
    const int vorgabe = ajsKriterienvorgabe(regeln, m_t.turnierform, ajsRundentypImTurnier(regeln, m_t, m_ri));
    for (int n : ajsKriterienwahl(regeln)) {
        AjsRunde probe = r.ajs;
        probe.kriterien = n;
        probe.tanzarten.clear(); // Gruppentanz
        QStringList k;
        for (const AjsSpalte &x : ajsSpalten(probe, 0))
            k << qs(x.kuerzel);
        m_kriterien->addItem(QStringLiteral("%1 (%2)").arg(n).arg(k.join(QStringLiteral(" · "))) + (n == vorgabe ? tr(" – Vorgabe") : QString()), n);
    }
    m_kriterien->setCurrentIndex(m_kriterien->findData(r.ajs.kriterien));
    m_kriterien->setEnabled(ajs && r.ajs.wertungen.empty());
    m_festForm->setRowVisible(m_kriterien, skating);
    if (auswahl)
        m_kreuze->setValue(r.zuQualifizieren);
    m_kreuze->setEnabled(ajs);
    m_festForm->setRowVisible(m_kreuze, auswahl);
    m_gruppen->setColumnHidden(1, skating || regeln.gruppen.size() == 1); // eine Gruppe mit allen
    m_vorschlag->setVisible(!skating && (regeln.gruppen.size() != 1 || (ajs && !pruefeAjsFestlegung(m_t, r).empty())));
    const auto &wr = effektiveWertungsrichter(m_t, r);
    m_gruppen->setRowCount(static_cast<int>(wr.size()));
    for (int z = 0; z < static_cast<int>(wr.size()); ++z) {
        const int id = wr[static_cast<std::size_t>(z)];
        m_gruppen->setItem(z, 0, festesItem(wrName(id)));
        auto *box = new QComboBox(m_gruppen);
        box->addItem(tr("–"), -1);
        for (int i = 0; i < static_cast<int>(regeln.gruppen.size()); ++i)
            box->addItem(qs(regeln.gruppen[static_cast<std::size_t>(i)]), i);
        box->setCurrentIndex(std::max(0, box->findData(ajs ? ajsGruppeVon(r.ajs, id) : -1)));
        box->setEnabled(ajs);
        connect(box, &QComboBox::activated, this, [this, id, box] { setzeGruppe(id, box->currentData().toInt()); });
        m_gruppen->setCellWidget(z, 1, box);
        auto *aus = new QCheckBox(m_gruppen);
        aus->setChecked(ajs && ajsAusgefallen(r.ajs, id));
        aus->setEnabled(ajs);
        connect(aus, &QCheckBox::toggled, this, [this, id](bool an) { setzeAusgefallen(id, an); });
        m_gruppen->setCellWidget(z, 2, aus);
    }
    const std::vector<std::string> f = ajs ? pruefeAjsFestlegung(m_t, r) : std::vector<std::string>{};
    m_festStand->setText(!ajs ? tr("Die Runde wird mit Kreuzen bzw. Skating gewertet.")
                         : f.empty() && (ajsBuchstaben(r.ajs.regeln) || ajsEinstufung(r.ajs.regeln)) ? tr("Festlegung vollständig.")
                         : f.empty() && ajsNotensumme(r.ajs.regeln) ? tr("Festlegung vollständig: Notensumme.")
                         : f.empty() ? tr("Festlegung vollständig: AJS %1, Verfahren %2.")
                                           .arg(qs(r.ajs.regeln.fassung), qs(r.ajs.regeln.verfahren))
                                     : zeilen(f));
    // Zettelauswahl
    m_wr->clear();
    for (int id : wr)
        m_wr->addItem(wrName(id), id);
    if (kAjsAbzugSichtbar && ajs && r.ajs.regeln.abzug != "keiner")
        m_wr->addItem(tr("Abzüge (Chairperson)"), -1);
    m_tanz->clear();
    const auto &taenze = effektiveTaenze(m_t, r);
    for (int i = 0; i < static_cast<int>(taenze.size()); ++i)
        m_tanz->addItem(anzeigeTanz(taenze[static_cast<std::size_t>(i)])
                            + (istAjsSolotanz(r, i) ? tr(" (Solo)") : QString()),
                        i);
    if (const Phase *p = punkteschnittphase(m_t, m_ri, m_regeln))
        m_weiter->setValue(punkteschnittVorschlag(*p, gestarteteDerRunde(r)));
    else if (auswahl && r.zuQualifizieren > 0)
        m_weiter->setValue(r.zuQualifizieren);
    else if (r.startnummern.size() > 1)
        m_weiter->setValue(std::min(static_cast<int>(r.startnummern.size()) - 1, std::max(2, static_cast<int>(r.startnummern.size()) / 2)));
    m_fuellt = false;
    fuelleErfassung();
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
    const Runde &r = runde();
    m_fuellt = true;
    const QSignalBlocker sperre(m_erfassung);
    m_erfassung->clear();
    if (!istAjsRunde(r) || m_wr->count() == 0 || m_tanz->count() == 0) {
        m_erfassung->setRowCount(0);
        m_fuellt = false;
        return;
    }
    const int id = m_wr->currentData().toInt();
    const int tanz = m_tanz->currentData().toInt();
    const AjsTanzart art = ajsTanzart(r, tanz);
    QStringList kopf{tr("Nr.")};
    int spalten = 1;
    if (id < 0) {
        kopf << tr("Abzug (Punkte)") << tr("Grund");
        spalten = 2;
    } else {
        const int g = ajsGruppeVon(r.ajs, id);
        if (g < 0 || ajsAusgefallen(r.ajs, id)) {
            m_erfassung->setRowCount(0);
            m_erfStand->setText(g < 0 ? tr("Dieser Wertungsrichter ist keiner Gruppe zugeordnet.")
                                      : tr("Dieser Wertungsrichter ist für diese Runde als ausgefallen markiert."));
            m_fuellt = false;
            return;
        }
        const std::vector<AjsSpalte> s = ajsSpalten(r.ajs, tanz, g);
        spalten = static_cast<int>(s.size());
        for (const AjsSpalte &x : s)
            kopf << (ajsMitSkating(r.ajs.regeln) || art == AjsTanzart::Solo ? qs(x.kuerzel)
                                                                           : qs(ajsKomponentenDerGruppe(r.ajs.regeln, g, art)));
    }
    m_erfassung->setColumnCount(1 + spalten);
    m_erfassung->setHorizontalHeaderLabels(kopf);
    m_erfassung->setRowCount(static_cast<int>(r.startnummern.size()));
    for (int z = 0; z < static_cast<int>(r.startnummern.size()); ++z) {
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
            continue;
        }
        const AjsEintrag *e = ajsWertung(r.ajs, tanz, nr, id);
        if (feldDurchAusfall(r, tanz, static_cast<int>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin()))) {
            for (int s = 0; s < spalten; ++s) { // tanzt hier nicht (mehr): kein Feld zum Ausfüllen
                auto *aus = festesItem(QStringLiteral("–"));
                aus->setForeground(farbe(Farbrolle::Gedaempft));
                m_erfassung->setItem(z, 1 + s, aus);
            }
            continue;
        }
        for (int s = 0; s < spalten; ++s) {
            const int w = ajsWert(e, s);
            m_erfassung->setItem(z, 1 + s, new QTableWidgetItem(w >= 0 ? anzeigeZahl(ajsWertText(w, r.ajs.regeln, s)) : QString()));
        }
    }
    m_erfassung->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_gewaehlt.clear();
    zeigeErfassungsstand();
    m_fuellt = false;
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
    if (spalte <= 0)
        return;
    Runde &r = runde();
    const int id = m_wr->currentData().toInt();
    const int tanz = m_tanz->currentData().toInt();
    if (z < 0 || z >= static_cast<int>(m_nummern.size()))
        return;
    const int nr = m_nummern[static_cast<std::size_t>(z)];
    const QString text = i->text().trimmed();
    QString fehler;
    if (id < 0) { // Abzug
        // Punkte und Grund gehören zusammen: immer beide Spalten der Zeile speichern.
        const auto *g = m_erfassung->item(z, 2);
        const std::string grund = g ? g->text().trimmed().toStdString() : std::string{};
        if (spalte == 2) {
            const int abzug = ajsAbzug(r.ajs, tanz, nr);
            setzeAjsAbzug(r.ajs, tanz, nr, abzug, grund);
            if (abzug != 0)
                gespeichert(tanz, nr, id);
            else if (!grund.empty())
                m_erfStand->setText(tr("Zum Grund fehlen noch die Abzugspunkte; ohne Punkte wird er nicht gespeichert."));
            return;
        }
        const int h = text.isEmpty() ? 0 : ajsWertAusEingabe(text.toStdString());
        if (h < 0)
            fehler = tr("Abzug „%1“ nicht lesbar.").arg(text);
        else {
            setzeAjsAbzug(r.ajs, tanz, nr, h * 10, grund);
            gespeichert(tanz, nr, id);
        }
    } else {
        const AjsEintrag *e = ajsWertung(r.ajs, tanz, nr, id);
        std::vector<int> werte;
        for (int k = 0; k + 1 < m_erfassung->columnCount(); ++k)
            werte.push_back(ajsWert(e, k));
        const int h = text.isEmpty() ? -1 : ajsWertAusEingabe(text.toStdString(), r.ajs.regeln, spalte - 1);
        if (!text.isEmpty() && h < 0)
            fehler = kernText(pruefeAjsWert(h, r.ajs.regeln, spalte - 1)).isEmpty() || !ajsStufenspalte(r.ajs.regeln, spalte - 1) ? tr("„%1“ ist keine Wertung.").arg(text)
                                                                                                                            : kernText(pruefeAjsWert(h, r.ajs.regeln, spalte - 1));
        else if (h >= 0)
            fehler = kernText(pruefeAjsWert(h, r.ajs.regeln, spalte - 1));
        if (fehler.isEmpty() && h >= 0 && ajsMitSkating(r.ajs.regeln) && istPlatzierungsrunde(r))
            for (std::size_t k = 0; k < m_nummern.size() && fehler.isEmpty(); ++k)
                if (m_nummern[k] != nr && !feldDurchAusfall(r, tanz, static_cast<int>(std::find(r.startnummern.begin(), r.startnummern.end(), m_nummern[k]) - r.startnummern.begin()))
                    && ajsWert(ajsWertung(r.ajs, tanz, m_nummern[k], id), spalte - 1) == h)
                    fehler = tr("%1 hat schon Nr. %2. Im Finale bekommt jedes Paar einen eigenen Wert.")
                                 .arg(anzeigeZahl(ajsWertText(h, r.ajs.regeln))).arg(m_nummern[k]);
        if (fehler.isEmpty()) { // unzulässige Eingabe nicht übernehmen, Zelle bleibt rot
            werte[static_cast<std::size_t>(spalte - 1)] = h;
            setzeAjsWerte(r.ajs, tanz, nr, id, werte);
            gespeichert(tanz, nr, id);
        }
    }
    {
        const QSignalBlocker sperre(m_erfassung);
        i->setBackground(fehler.isEmpty() ? QBrush() : QBrush(markierung(Farbrolle::Fehler, 70)));
        i->setToolTip(fehler);
        if (fehler.isEmpty() && !text.isEmpty())
            i->setText(anzeigeZahl(id < 0 ? ajsWertText(ajsWertAusEingabe(text.toStdString())) // „875“ → „8,75“
                                          : ajsWertText(ajsWertAusEingabe(text.toStdString(), r.ajs.regeln, spalte - 1), r.ajs.regeln, spalte - 1)));
    }
    if (!fehler.isEmpty()) {
        m_erfStand->setText(fehler);
        return;
    }
    m_gewaehlt.clear();
    zeigeErfassungsstand();
    if (QTableWidgetItem *jetzt = id >= 0 && !text.isEmpty() ? m_erfassung->item(z, spalte) : nullptr; jetzt && ajsMitSkating(r.ajs.regeln)) {
        std::vector<int> reihe;
        for (int k : m_nummern)
            reihe.push_back(ajsWert(ajsWertung(r.ajs, tanz, k, id), spalte - 1));
        const std::vector<int> weit = ajsAusreisser(reihe);
        if (std::find(weit.begin(), weit.end(), z) != weit.end())
            m_erfStand->setText(tr("Bitte prüfen: %1 für Nr. %2 liegt weit neben den übrigen Werten dieses Zettels.").arg(jetzt->text()).arg(nr));
    }
    zeigeFortschritt();
    // Im Finale wird mit der Korrektur des einen Werts womöglich der andere frei, der daneben noch rot steht.
    for (int k = 0; k < m_erfassung->rowCount(); ++k)
        if (QTableWidgetItem *x = k == z ? nullptr : m_erfassung->item(k, spalte); x && !x->toolTip().isEmpty() && ajsMitSkating(r.ajs.regeln)) {
            const QSignalBlocker sperre(m_erfassung);
            x->setToolTip({});
            wertGeaendert(x);
        }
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
    const Runde &r = runde();
    const int id = m_wr->currentData().toInt();
    const int tanz = m_tanz->currentData().toInt();
    if (!istAjsRunde(r) || id < 0) {
        m_erfStand->setText(starterText(m_v, m_t, tr("Abzug der Chairperson je Paar und Tanz (Vorgabe 0); wird vom Tanzergebnis abgezogen.")));
        return;
    }
    fuelleGrenzwahl();
    const int spalten = m_erfassung->columnCount() - 1;
    int fehlend = 0;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        if (feldDurchAusfall(r, tanz, static_cast<int>(i)))
            continue;
        const AjsEintrag *e = ajsWertung(r.ajs, tanz, r.startnummern[i], id);
        for (int s = 0; s < spalten; ++s)
            fehlend += ajsWertFehlt(ajsWert(e, s), r.ajs.regeln, s);
    }
    if (ajsBuchstaben(r.ajs.regeln) || ajsEinstufung(r.ajs.regeln)) {
        QStringList namen;
        for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten)
            for (const auto &[name, wert] : k.stufen)
                if (wert > 0)
                    namen << qs(name);
        QString erlaubt = namen.isEmpty() ? QString() : tr("Erlaubt: %1.").arg(namen.join(QStringLiteral(", ")));
        if (ajsBuchstaben(r.ajs.regeln)) // so viele hat dieser Zettel schon
            for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten)
                if (!k.stufen.empty()) {
                    QStringList zahl;
                    for (const auto &[name, wert] : k.stufen) {
                        int n = 0;
                        for (int nr : r.startnummern)
                            n += wert > 0 && ajsWert(ajsWertung(r.ajs, tanz, nr, id), k.wert) == wert;
                        if (wert > 0)
                            zahl << QStringLiteral("%1 × %2").arg(n).arg(qs(name));
                    }
                    erlaubt += QLatin1Char(' ') + tr("Vergeben: %1 (vorgesehen je %2 von A bis D).").arg(zahl.join(QStringLiteral(", "))).arg(ajsBuchstabenJeWr(r.ajs.regeln, static_cast<int>(r.startnummern.size())));
                }
        m_erfStand->setText((fehlend ? tr("%1 Feld(er) dieses Zettels offen.").arg(fehlend) : tr("Zettel vollständig.")) + QLatin1Char(' ') + erlaubt);
        return;
    }
    m_erfStand->setText(fehlend ? tr("%1 Feld(er) dieses Zettels offen. Erlaubt: %2 bis %3 in Schritten von %4.")
                                      .arg(fehlend)
                                      .arg(anzeigeZahl(ajsWertText(r.ajs.regeln.wertMin, r.ajs.regeln)),
                                           anzeigeZahl(ajsWertText(r.ajs.regeln.wertMax, r.ajs.regeln)),
                                           anzeigeZahl(ajsWertText(r.ajs.regeln.schritt, r.ajs.regeln)))
                                : tr("Zettel vollständig."));
}

int AjsRundenDialog::redanceGrenze(int n) const
{
    // Crew-Battle: Platz 3 und 4 der Setzliste tanzen auch noch.
    if (const Phase *p = punkteschnittphase(m_t, m_ri, m_regeln); p && p->auswahl)
        for (const auto &[name, wert] : p->auswahl->parameter)
            if (name == "uebrige")
                n += std::atoi(wert.c_str());
    return n;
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
    const Stichrundenanlass a = redanceAmSchnitt(m_t, m_ri, redanceGrenze(m_weiter->value()), m_regeln);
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
                          && (redanceAmSchnitt(m_t, m_ri, redanceGrenze(m_weiter->value()), m_regeln).moeglich
                              || std::any_of(m_t.stichrunden.begin(), m_t.stichrunden.end(),
                                             [this](const Stichrunde &s) { return s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == m_ri; })));
    m_detail->setPlainText(fuelleErgebnistabelle(m_ergebnis, m_v, m_t, runde()));
}

QString AjsRundenDialog::fuelleErgebnistabelle(QTableWidget *tabelle, const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    tabelle->clear();
    if (!istAjsRunde(r))
        return {};
    const AjsAuswertung e = werteAjsRunde(t, r);
    const auto &taenze = effektiveTaenze(t, r);
    QStringList kopf{tr("Platz"), tr("Nr.")};
    for (const auto &tanz : taenze)
        kopf << anzeigeTanz(tanz);
    kopf << (e.art == AjsErgebnisart::Kreuze ? tr("Kreuze") : e.art == AjsErgebnisart::Plaetze ? tr("Summe der Plätze") : ajsEinstufung(r.ajs.regeln) ? tr("Klasse") : tr("Gesamt"));
    tabelle->setColumnCount(static_cast<int>(kopf.size()));
    tabelle->setHorizontalHeaderLabels(kopf);
    if (!e.auswertbar) {
        tabelle->setRowCount(0);
        return tr("Noch nicht auswertbar:\n") + starterText(v, t, zeilen(e.fehler));
    }
    const Tabellenaufbau aufbau(tabelle);
    tabelle->setRowCount(static_cast<int>(e.rangfolge.size()));
    for (int z = 0; z < static_cast<int>(e.rangfolge.size()); ++z) {
        const AjsPaarergebnis &p = e.paare[e.rangfolge[static_cast<std::size_t>(z)]];
        tabelle->setItem(z, 0, festesItem(qs(platzText(p.platz))
                                             + (p.disqualifiziert ? tr(" (D)")
                                                : p.gewertetBis >= 0 ? tr(" (Rückzug)")
                                                                     : QString())));
        tabelle->setItem(z, 1, festesItem(QString::number(p.startnummer)));
        for (int d = 0; d < static_cast<int>(p.taenze.size()); ++d)
            tabelle->setItem(z, 2 + d, festesItem(anzeigeZahl(ajsTanzText(e, p.taenze[static_cast<std::size_t>(d)]))));
        tabelle->setItem(z, 2 + static_cast<int>(p.taenze.size()), festesItem(gesamtText(e, p)));
    }
    tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    return e.hinweise.empty() ? QString() : starterText(v, t, zeilen(e.hinweise));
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
    const AjsAuswertung e = werteAjsRunde(t, r);
    if (!e.auswertbar || zeile < 0 || zeile >= static_cast<int>(e.rangfolge.size()))
        return {};
    const AjsPaarergebnis &p = e.paare[e.rangfolge[static_cast<std::size_t>(zeile)]];
    const auto &taenze = effektiveTaenze(t, r);
    QStringList l;
    if (e.art != AjsErgebnisart::Punkte) {
        const bool kreuze = e.art == AjsErgebnisart::Kreuze;
        std::map<int, QString> kennung;
        for (const auto &w : v.wertungsrichter)
            kennung[w.id] = qs(w.kennung.empty() ? w.name : w.kennung);
        l << starterText(v, t, kreuze ? tr("Paar %1: Platz %2, %3 Kreuze") : tr("Paar %1: Platz %2, Summe der Plätze %3"))
                 .arg(p.startnummer).arg(qs(platzText(p.platz)), gesamtText(e, p));
        for (std::size_t d = 0; d < p.taenze.size(); ++d) {
            const AjsTanzergebnis &te = p.taenze[d];
            const QString name = (d < taenze.size() ? anzeigeTanz(taenze[d]) : QString::number(d + 1))
                                 + (istAjsSolotanz(r, static_cast<int>(d)) ? tr(" (Solo)") : QString());
            l << QString();
            if (te.komponenten.empty()) {
                l << tr("%1: nicht getanzt").arg(name);
                continue;
            }
            l << (kreuze ? tr("%1: %2 Kreuze") : tr("%1: Platz %2")).arg(name, anzeigeZahl(ajsTanzText(e, te)));
            for (const AjsKomponentenergebnis &k : te.komponenten) {
                QStringList w;
                for (std::size_t i = 0; i < k.werte.size(); ++i)
                    w << QStringLiteral("%1 %2%3").arg(kennung[k.wertungsrichterIds[i]], anzeigeZahl(ajsWertText(k.werte[i], r.ajs.regeln)),
                                                       kreuze ? (k.stimmen[i] ? QStringLiteral(" ✕") : QString()) : QStringLiteral(" → %1").arg(k.stimmen[i]));
                l << QStringLiteral("  %1: %2").arg(qs(k.kuerzel), w.join(QStringLiteral("  ")));
            }
        }
        return l.join(u'\n');
    }
    if (ajsBuchstaben(r.ajs.regeln) || ajsEinstufung(r.ajs.regeln)) { // je Spalte, was jeder Wertungsrichter gab
        std::map<int, QString> kennung;
        for (const auto &w : v.wertungsrichter)
            kennung[w.id] = qs(w.kennung.empty() ? w.name : w.kennung);
        l << starterText(v, t, ajsEinstufung(r.ajs.regeln) ? tr("Paar %1: %2") : tr("Paar %1: Platz %2, Buchstaben %3 (%4 Stück), Summe der Punkte %5"))
                 .arg(p.startnummer).arg(ajsEinstufung(r.ajs.regeln) ? qs(p.klasse) : qs(platzText(p.platz)));
        if (ajsBuchstaben(r.ajs.regeln))
            l.back() = l.back().arg(anzeigeZahl(ajsPunkteText(p.gesamt))).arg(p.buchstaben).arg(p.punktsumme / 100);
        if (p.redance > 0)
            l << tr("Platz %1 im Redance").arg(p.redance);
        for (const AjsTanzergebnis &te : p.taenze)
            for (std::size_t k = 0; k < te.komponenten.size() && k < r.ajs.regeln.komponenten.size(); ++k) {
                QStringList w;
                for (std::size_t i = 0; i < te.komponenten[k].werte.size(); ++i)
                    w << QStringLiteral("%1 %2").arg(kennung[te.komponenten[k].wertungsrichterIds[i]], anzeigeZahl(ajsWertText(te.komponenten[k].werte[i], r.ajs.regeln, r.ajs.regeln.komponenten[k].wert)));
                l << QStringLiteral("  %1: %2").arg(qs(r.ajs.regeln.komponenten[k].name), w.join(QStringLiteral("  ")));
            }
        return l.join(u'\n');
    }
    l << starterText(v, t, tr("Paar %1: Platz %2, %3 Punkte (Toleranz %4)"))
             .arg(p.startnummer)
             .arg(qs(platzText(p.platz)), anzeigeZahl(ajsPunkteText(p.gesamt)), anzeigeZahl(ajsToleranzText(r.ajs.toleranz)));
    for (std::size_t d = 0; d < p.taenze.size(); ++d) {
        const AjsTanzergebnis &te = p.taenze[d];
        l << QString();
        l << tr("%1%2: %3").arg(d < taenze.size() ? anzeigeTanz(taenze[d]) : QString::number(d + 1),
                                istAjsSolotanz(r, static_cast<int>(d)) ? tr(" (Solo)") : QString(), anzeigeZahl(ajsPunkteText(te.summe)));
        for (const AjsKomponentenergebnis &k : te.komponenten) {
            QStringList w;
            for (std::size_t i = 0; i < k.werte.size(); ++i)
                w << (k.gestrichen[i] ? QStringLiteral("[%1]") : QStringLiteral("%1")).arg(anzeigeZahl(ajsWertText(k.werte[i])));
            l << tr("  %1: Median %2, Werte %3 → %4%5")
                     .arg(qs(k.kuerzel), anzeigeZahl(ajsPunkteText(k.median2 * 5)), w.join(QStringLiteral(" ")), anzeigeZahl(ajsPunkteText(k.ergebnis)),
                          k.rueckfall ? tr(" (kein Wert im Fenster: Mittel aller)") : QString());
        }
        if (kAjsAbzugSichtbar && te.abzug)
            l << tr("  Abzug der Chairperson: −%1").arg(anzeigeZahl(ajsPunkteText(te.abzug)));
    }
    l << QString() << tr("[ ] = außerhalb des Toleranzfensters gestrichen");
    return l.join(u'\n');
}

bool AjsRundenDialog::legeFolgerundeAn(int anzahl, int alle)
{
    m_vorFolgerunde = m_vermerke.size();
    const bool automatisch = alle >= 0; // Testmodus
    const auto nichts = [this] { // keine Folgerunde: auch die Antwort zum Gleichstand gilt nicht
        m_vermerke.resize(m_vorFolgerunde);
        return false;
    };
    const AjsAuswertung e = werteAjsRunde(m_t, runde());
    if (!e.auswertbar) {
        if (isVisible())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, zeilen(e.fehler)));
        return nichts();
    }
    // Eigener Ablauf (Formation): welche Runde folgt, sagt der Ablauf, nicht die Zahl.
    const bool eigener = punkteschnittphase(m_t, m_ri, m_regeln) != nullptr;
    Schrittanfrage anfrage;
    anfrage.runde = m_ri;
    anfrage.paare = anzahl;
    const Engineschritt schritt = eigener ? naechsterSchritt(m_t, m_regeln, anfrage) : Engineschritt{};
    const bool zumFinale = eigener ? !schritt.ziele.empty() && schritt.ziele.front().typ == Phasentyp::Platzierung
                                   : anzahl <= m_regeln.regeln.runden.endrundePaare;
    const AjsAuswahl w = ajsWeiterkommende(e, anzahl, zumFinale);
    int n = anzahl;
    // Hälfte und Höchstzahl gehen nicht zusammen: Die Chairperson entscheidet, das Programm wählt nicht.
    const Punkteschnittabwaegung abwaegung = eigener ? punkteschnittWahl(m_t, m_ri, anzahl, m_regeln).abwaegung : Punkteschnittabwaegung{};
    const std::string bisherigerGrund = runde().schnittBegruendung;
    if (abwaegung.noetig()) {
        std::string &grund = runde().schnittBegruendung;
        if (alle >= 0) { // Testmodus
            n = abwaegung.zuViele ? abwaegung.zuViele : abwaegung.zuWenige;
            grund = "Testmodus: automatisch gewählt";
        } else if (isVisible()) {
            const Funktionaer *chair = m_t.rollen.chairmanId ? findeFunktionaer(m_v, m_t.rollen.chairmanId) : nullptr;
            const auto antwort = frageAbwaegung(this, abwaegung, starterText(m_v, m_t, kernText(abwaegung.grund)),
                                                chair ? qs(chair->name) : QString());
            if (!antwort)
                return nichts();
            n = antwort->paare;
            grund = antwort->begruendung;
        } else {
            return nichts();
        }
        vermerke(n < abwaegung.mindest
                     ? satz("AJS: %1 kommen weiter, weniger als die Hälfte (%2), Höchstzahl %3: %4", n, abwaegung.mindest, abwaegung.hoechstens, grund)
                     : satz("AJS: %1 kommen weiter, mehr als die Höchstzahl %2, die Hälfte wären %3: %4", n, abwaegung.hoechstens, abwaegung.mindest, grund));
    } else if (w.gleichstandAnGrenze && !w.wahl) {
        // WDSF (HB 3.11, Rules E.8.1.2): alle Gleichstehenden kommen weiter.
        n = w.mitAllen;
        if (alle < 0 && isVisible())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernText(w.hinweis)));
        vermerke(satz("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (%1 Paare, HB 3.11)", n));
    } else if (w.gleichstandAnGrenze) {
        // Der eigene Ablauf begrenzt das Finale (F.7.3, F.7.4): dann bleibt manchmal nur eine der
        // beiden Zahlen. Geht keine, lehnt das Anlegen unten mit Grund ab.
        Punkteschnittwahl z = eigener ? punkteschnittWahl(m_t, m_ri, anzahl, m_regeln)
                                      : Punkteschnittwahl{w.mitAllen, w.ohne, {}};
        if (!eigener && w.mitAllen >= static_cast<int>(runde().startnummern.size()) && !ajsAlleGleichstehend(runde(), e, zumFinale))
            z.alle = 0; // lehnt das Anlegen ab
        if (z.alle == 0 && z.ohne == 0)
            alle = 1;
        else if (alle == 1 && z.alle == 0)
            alle = 0;
        if (alle < 0) {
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
                alle = 1;
            else if (nein && m.clickedButton() == nein)
                alle = 0;
            else
                return nichts();
        }
        n = alle ? w.mitAllen : w.ohne;
        vermerke(alle ? satz("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (%1 Paare)", n)
                      : satz("AJS: Gleichstand an der Grenze, keines der gleichstehenden Paare kommt weiter (%1 Paare)", n));
    }
    const Rundenart art = eigener ? (zumFinale ? Rundenart::Endrunde : Rundenart::Zwischenrunde)
                          : n <= m_regeln.regeln.runden.endrundePaare
                                  || (zumFinale && w.wahl && n <= m_regeln.regeln.runden.endrundeHoechstens)
                              ? Rundenart::Endrunde
                              : Rundenart::Zwischenrunde;
    if (const std::string offen = redanceOffen(m_t, m_ri, redanceGrenze(n), m_regeln); !offen.empty()) {
        std::string &grund = runde().schnittBegruendung;
        if (automatisch) {
            grund = "Testmodus: ohne Redance";
        } else if (isVisible()) {
            const auto antwort = frageRedanceverzicht(starterText(m_v, m_t, kernText(offen)));
            if (!antwort)
                return nichts();
            grund = *antwort;
        } else {
            return nichts();
        }
        vermerke(satz("Ohne Redance weiter, gleiche Setzplätze werden gelost: %1", grund));
    }
    std::string f;
    // Verlangt der Ablauf (Schema 2) eine Entscheidung der Turnierleitung: Dialog (Schritt 8).
    if (!legeNaechsteRundeMitEntscheidungAn(this, m_t, m_ri, n, art, m_regeln,
                                            QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), &f)) {
        if (isVisible() && !f.empty())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernText(f)));
        runde().schnittBegruendung = bisherigerGrund;
        return nichts();
    }
    vermerke(satz("AJS: %1 Paare kommen weiter, Folgerunde angelegt", n));
    m_ri = static_cast<int>(m_t.runden.size()) - 1;
    setWindowTitle(tr("Absolute Wertung (AJS) – %1").arg(anzeigeRunde(m_v, m_t, m_ri)));
    m_tabs->setCurrentIndex(0);
    fuelleFestlegung();
    return true;
}

} // namespace tz
