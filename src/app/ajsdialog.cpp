#include "ajsdialog.h"

#include "anzeigenamen.h"
#include "systemfarben.h"
#include "eingabetabelle.h"
#include "entscheidungsdialog.h"
#include "starterbezeichnung.h"


#include "kern/satz.h"
#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/regelwerk.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "systemmeldung.h"

#include <algorithm>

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

} // namespace

AjsRundenDialog::AjsRundenDialog(const Veranstaltung &v, const Turnier &t, int ri, const Regelwerk &regeln,
                                 QWidget *eltern, AjsDialogSeite seite)
    : QDialog(eltern), m_v(v), m_regeln(regeln), m_t(t), m_ri(ri), m_beginn(ri)
{
    m_start = runde().ajs;
    setWindowTitle(tr("Absolute Wertung (AJS) – %1").arg(anzeigeRunde(t, ri)));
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
    form->addRow(tr("Toleranz (Pflicht)"), m_toleranz);
    m_gruppen = new QTableWidget(fw);
    m_gruppen->setColumnCount(3);
    m_gruppen->setHorizontalHeaderLabels({tr("Wertungsrichter"), tr("Gruppe"), tr("Für diese Runde ausgefallen")});
    m_gruppen->verticalHeader()->hide();
    m_gruppen->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    auto *vorschlag = new QPushButton(tr("Abwechselnd vorschlagen"), fw);
    m_festStand = new QLabel(fw);
    m_festStand->setObjectName(QStringLiteral("hinweis"));
    m_festStand->setWordWrap(true);
    fl->addWidget(m_geltung);
    fl->addLayout(form);
    fl->addWidget(m_gruppen, 1);
    fl->addWidget(vorschlag, 0, Qt::AlignLeft);
    fl->addWidget(m_festStand);
    m_tabs->addTab(fw, tr("Gruppen und Toleranz"));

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
    m_erfassung->setToolTip(tr("Eingabe ohne Komma möglich: 875 = 8,75; 9 = 9,00; 85 = 8,50. Eingabe springt zur nächsten Zeile, am Ende zum nächsten Tanz, danach zum nächsten Wertungsrichter; Bild ab/auf blättert ebenso. Jeder Wert ist sofort gespeichert."));
    m_erfStand = new QLabel(ew);
    m_erfStand->setObjectName(QStringLiteral("hinweis"));
    m_erfStand->setWordWrap(true);
    el->addLayout(kopf);
    el->addWidget(m_fortschritt);
    el->addWidget(m_erfassung, 1);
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
    if (tv.chairperson)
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
                         : f.empty() ? tr("Festlegung vollständig: AJS %1, Verfahren %2.")
                                           .arg(qs(r.ajs.regeln.fassung), qs(r.ajs.regeln.verfahren))
                                     : zeilen(f));
    // Zettelauswahl
    m_wr->clear();
    for (int id : wr)
        m_wr->addItem(wrName(id), id);
    if (ajs && r.ajs.regeln.abzug != "keiner")
        m_wr->addItem(tr("Abzüge (Chairperson)"), -1);
    m_tanz->clear();
    const auto &taenze = effektiveTaenze(m_t, r);
    for (int i = 0; i < static_cast<int>(taenze.size()); ++i)
        m_tanz->addItem(anzeigeTanz(taenze[static_cast<std::size_t>(i)])
                            + (istAjsSolotanz(r, i) ? tr(" (Solo)") : QString()),
                        i);
    if (const Phase *p = punkteschnittphase(m_t, m_ri, m_regeln))
        m_weiter->setValue(punkteschnittVorschlag(*p, static_cast<int>(r.startnummern.size())));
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
        if (art == AjsTanzart::Solo) {
            for (int w = 0; w < 2; ++w)
                for (const auto &k : r.ajs.regeln.komponenten)
                    if (k.gruppe == g && k.wert == w)
                        kopf << qs(k.kuerzel);
            spalten = 2;
        } else {
            kopf << qs(ajsKomponentenDerGruppe(r.ajs.regeln, g, art));
        }
    }
    m_erfassung->setColumnCount(1 + spalten);
    m_erfassung->setHorizontalHeaderLabels(kopf);
    m_erfassung->setRowCount(static_cast<int>(r.startnummern.size()));
    int fehlend = 0;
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
            const int w = !e ? -1 : s == 0 ? e->wert1 : e->wert2;
            fehlend += w < 0;
            m_erfassung->setItem(z, 1 + s, new QTableWidgetItem(w >= 0 ? anzeigeZahl(ajsWertText(w)) : QString()));
        }
    }
    m_erfassung->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_erfStand->setText(id < 0 ? starterText(m_v, m_t, tr("Abzug der Chairperson je Paar und Tanz (Vorgabe 0); wird vom Tanzergebnis abgezogen."))
                        : fehlend ? tr("%1 Feld(er) dieses Zettels offen. Erlaubt: %2 bis %3 in Schritten von %4.")
                                        .arg(fehlend)
                                        .arg(anzeigeZahl(ajsWertText(r.ajs.regeln.wertMin)), anzeigeZahl(ajsWertText(r.ajs.regeln.wertMax)),
                                             anzeigeZahl(ajsWertText(r.ajs.regeln.schritt)))
                                  : tr("Zettel vollständig."));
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
        int w1 = e ? e->wert1 : -1, w2 = e ? e->wert2 : -1;
        const int h = text.isEmpty() ? -1 : ajsWertAusEingabe(text.toStdString());
        if (!text.isEmpty() && h < 0)
            fehler = tr("„%1“ ist keine Wertung.").arg(text);
        else if (h >= 0)
            fehler = kernText(pruefeAjsWert(h, r.ajs.regeln));
        if (fehler.isEmpty()) { // unzulässige Eingabe nicht übernehmen, Zelle bleibt rot
            (spalte == 1 ? w1 : w2) = h;
            setzeAjsWertung(r.ajs, tanz, nr, id, w1, w2);
            gespeichert(tanz, nr, id);
        }
    }
    {
        const QSignalBlocker sperre(m_erfassung);
        i->setBackground(fehler.isEmpty() ? QBrush() : QBrush(markierung(Farbrolle::Fehler, 70)));
        i->setToolTip(fehler);
        if (fehler.isEmpty() && !text.isEmpty())
            i->setText(anzeigeZahl(ajsWertText(ajsWertAusEingabe(text.toStdString())))); // „875“ → „8,75“
    }
    if (!fehler.isEmpty()) {
        m_erfStand->setText(fehler);
        return;
    }
    zeigeErfassungsstand();
    zeigeFortschritt();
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
                ist += ajsZettelstand(m_t, r, id, i).vollstaendig();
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
        if (ajsGruppeVon(r.ajs, id) >= 0 && !ajsAusgefallen(r.ajs, id) && !ajsZettelstand(m_t, r, id, k % taenze).vollstaendig()) {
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
    const bool festlegung = a.toleranz != m_start.toleranz || a.gruppen != m_start.gruppen || a.ausgefallen != m_start.ausgefallen;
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
    const int spalten = ajsTanzart(r, tanz) == AjsTanzart::Solo ? 2 : 1;
    int fehlend = 0;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        if (feldDurchAusfall(r, tanz, static_cast<int>(i)))
            continue;
        const AjsEintrag *e = ajsWertung(r.ajs, tanz, r.startnummern[i], id);
        fehlend += !e || e->wert1 < 0;
        fehlend += spalten == 2 && (!e || e->wert2 < 0);
    }
    m_erfStand->setText(fehlend ? tr("%1 Feld(er) dieses Zettels offen. Erlaubt: %2 bis %3 in Schritten von %4.")
                                      .arg(fehlend)
                                      .arg(anzeigeZahl(ajsWertText(r.ajs.regeln.wertMin)), anzeigeZahl(ajsWertText(r.ajs.regeln.wertMax)),
                                           anzeigeZahl(ajsWertText(r.ajs.regeln.schritt)))
                                : tr("Zettel vollständig."));
}

void AjsRundenDialog::fuelleErgebnis()
{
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
    kopf << tr("Gesamt");
    tabelle->setColumnCount(static_cast<int>(kopf.size()));
    tabelle->setHorizontalHeaderLabels(kopf);
    if (!e.auswertbar) {
        tabelle->setRowCount(0);
        return tr("Noch nicht auswertbar:\n") + starterText(v, t, zeilen(e.fehler));
    }
    tabelle->setRowCount(static_cast<int>(e.rangfolge.size()));
    for (int z = 0; z < static_cast<int>(e.rangfolge.size()); ++z) {
        const AjsPaarergebnis &p = e.paare[e.rangfolge[static_cast<std::size_t>(z)]];
        tabelle->setItem(z, 0, festesItem(qs(platzText(p.platz))
                                             + (p.disqualifiziert ? tr(" (D)")
                                                : p.gewertetBis >= 0 ? tr(" (Rückzug)")
                                                                     : QString())));
        tabelle->setItem(z, 1, festesItem(QString::number(p.startnummer)));
        for (int d = 0; d < static_cast<int>(p.taenze.size()); ++d)
            tabelle->setItem(z, 2 + d, festesItem(anzeigeZahl(ajsPunkteText(p.taenze[static_cast<std::size_t>(d)].summe))));
        tabelle->setItem(z, 2 + static_cast<int>(p.taenze.size()), festesItem(anzeigeZahl(ajsPunkteText(p.gesamt))));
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
        if (te.abzug)
            l << tr("  Abzug der Chairperson: −%1").arg(anzeigeZahl(ajsPunkteText(te.abzug)));
    }
    l << QString() << tr("[ ] = außerhalb des Toleranzfensters gestrichen");
    return l.join(u'\n');
}

bool AjsRundenDialog::legeFolgerundeAn(int anzahl, int alle)
{
    m_vorFolgerunde = m_vermerke.size();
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
    if (w.gleichstandAnGrenze && !w.wahl) {
        // WDSF (HB 3.11, Rules E.8.1.2): alle Gleichstehenden kommen weiter.
        n = w.mitAllen;
        if (alle < 0 && isVisible())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernText(w.hinweis)));
        vermerke(satz("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (%1 Paare, HB 3.11)", n));
    } else if (w.gleichstandAnGrenze) {
        // Der eigene Ablauf begrenzt das Finale (F.7.3, F.7.4): dann bleibt manchmal nur eine der
        // beiden Zahlen. Geht keine, lehnt das Anlegen unten mit Grund ab.
        const Punkteschnittwahl z = eigener ? punkteschnittWahl(m_t, m_ri, anzahl, m_regeln)
                                            : Punkteschnittwahl{w.mitAllen, w.ohne, {}};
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
    std::string f;
    // Verlangt der Ablauf (Schema 2) eine Entscheidung der Turnierleitung: Dialog (Schritt 8).
    if (!legeNaechsteRundeMitEntscheidungAn(this, m_t, m_ri, n, art, m_regeln,
                                            QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), &f)) {
        if (isVisible() && !f.empty())
            Systemmeldung::information(this, windowTitle(), starterText(m_v, m_t, kernText(f)));
        return nichts();
    }
    vermerke(satz("AJS: %1 Paare kommen weiter, Folgerunde angelegt", n));
    m_ri = static_cast<int>(m_t.runden.size()) - 1;
    setWindowTitle(tr("Absolute Wertung (AJS) – %1").arg(anzeigeRunde(m_t, m_ri)));
    m_tabs->setCurrentIndex(0);
    fuelleFestlegung();
    return true;
}

} // namespace tz
