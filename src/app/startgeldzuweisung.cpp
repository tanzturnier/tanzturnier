#include "startgeldzuweisung.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"
#include "spaltenbreiten.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "umbruchzeile.h"

#include "kern/regelfassung.h"
#include "kern/regelwerk.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <set>

namespace tz {

namespace {

constexpr int RolleId = Qt::UserRole;

QString qs(const std::string &s) { return QString::fromStdString(s); }
QString euro(Cent c) { return anzeigeZahl(betragText(c)); }
// 0 heißt im Modell „kein Startgeld“; in der Tabelle steht dafür ein Strich.
QString betrag(Cent c) { return c > 0 ? euro(c) : QStringLiteral("–"); }

QString beginnText(const Turnier &t)
{
    const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate);
    QString text = d.isValid() ? anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM."))) : QString();
    if (!t.uhrzeit.empty())
        text += (text.isEmpty() ? QString() : QStringLiteral("  ")) + qs(t.uhrzeit);
    return text;
}

QString filterwert(const Turnier &t, int art)
{
    switch (art) {
    case StartgeldzuweisungDialog::NachVerband: return QString::fromLatin1(verbandKennung(verbandDesTurniers(t)));
    case StartgeldzuweisungDialog::NachWettbewerbsart: return qs(t.wettbewerbsart);
    case StartgeldzuweisungDialog::NachGruppe: return qs(t.startgruppe);
    case StartgeldzuweisungDialog::NachKlasse: return qs(t.startklasse);
    case StartgeldzuweisungDialog::NachTurnierart: return qs(t.turnierart);
    }
    return {};
}

QString filtertext(const QString &wert, int art)
{
    if (art == StartgeldzuweisungDialog::NachWettbewerbsart)
        return anzeigeWettbewerbsart(wert.toStdString());
    return art == StartgeldzuweisungDialog::NachVerband ? wert : anzeigeBezeichnung(wert);
}

// Werte in der Reihenfolge des Regelwerks (E, D, C … statt Reihenfolge der Turnierliste).
QStringList reihenfolge(const Regelwerk *r, int art)
{
    QStringList l;
    if (!r)
        return l;
    auto dazu = [&l](const std::string &s) {
        if (!l.contains(qs(s)))
            l << qs(s);
    };
    for (const Wettbewerbsart &w : r->wettbewerbsarten) {
        if (art == StartgeldzuweisungDialog::NachWettbewerbsart)
            dazu(w.name);
        if (art == StartgeldzuweisungDialog::NachGruppe)
            std::ranges::for_each(w.startgruppen, dazu);
        if (art == StartgeldzuweisungDialog::NachKlasse)
            std::ranges::for_each(w.startklassen, dazu);
        if (art == StartgeldzuweisungDialog::NachTurnierart)
            for (const auto &a : w.turnierarten)
                dazu(a.name);
    }
    return l;
}

// Kurze Suchwörter sind Klassen und Gruppen („D“, „II“) und gelten nur als ganzes Wort: „d“ steckt auch in
// „Standard“. „Hgr“ steht wie auf Papier für Hauptgruppe.
bool enthaeltWort(const QString &text, QString wort)
{
    while (wort.endsWith(QLatin1Char('.')))
        wort.chop(1);
    if (wort.isEmpty() || (wort.compare(QLatin1String("hgr"), Qt::CaseInsensitive) == 0
                           && text.contains(QLatin1String("Hauptgruppe"), Qt::CaseInsensitive)))
        return true;
    if (wort.size() > 2)
        return text.contains(wort, Qt::CaseInsensitive);
    static const QRegularExpression trenner(QStringLiteral("[^\\p{L}\\p{N}]+"));
    return text.split(trenner, Qt::SkipEmptyParts).contains(wort, Qt::CaseInsensitive);
}

QTableWidgetItem *zelle(const QString &text, Qt::Alignment a = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(a);
    return i;
}

QPushButton *knopf(const QString &text, QWidget *eltern)
{
    auto *k = new QPushButton(text, eltern);
    k->setAutoDefault(false); // Eingabetaste gehört den Betragsfeldern
    return k;
}

} // namespace

Umbruchzeile *StartgeldzuweisungDialog::baueFilter()
{
    auto *filterzeile = new Umbruchzeile;
    m_suche = new QLineEdit(this);
    m_suche->setPlaceholderText(tr("Turnier suchen"));
    m_suche->setAccessibleName(tr("Turnier suchen"));
    m_suche->setClearButtonEnabled(true);
    m_suche->setMinimumWidth(170);
    filterzeile->addWidget(m_suche);
    const QStringList namen{tr("Verband"), tr("Wettbewerbsart"), tr("Altersgruppe"), tr("Klasse"), tr("Turnierart")};
    for (const QString &n : namen) {
        auto *b = new QComboBox(this); // ohne Beschriftung: „alle Klassen“ sagt, wonach gefiltert wird
        b->setAccessibleName(n);
        b->setToolTip(n);
        b->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        filterzeile->addWidget(b);
        connect(b, &QComboBox::currentIndexChanged, this, [this] { filtere(); });
        m_filter.push_back(b);
    }
    m_nurOhne = new QCheckBox(tr("Nur &ohne Startgeld"), this);
    filterzeile->addWidget(m_nurOhne);
    return filterzeile;
}

void StartgeldzuweisungDialog::baueTabelle()
{
    m_tabelle = new QTableWidget(0, 6, this);
    m_tabelle->setHorizontalHeaderLabels(
        {tr("Turnier"), tr("Beginn"), tr("Meldungen"), tr("Startgeld"), tr("Zuschlag"), tr("Hinweis")});
    m_tabelle->horizontalHeaderItem(SpMeldungen)->setToolTip(tr("ohne Abgemeldete"));
    m_tabelle->horizontalHeaderItem(SpStartgeld)->setToolTip(tr("Startgeld je Meldung"));
    m_tabelle->horizontalHeaderItem(SpZuschlag)->setToolTip(tr("Zuschlag bei Nachmeldung"));
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setAlternatingRowColors(true);
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    // Der Hinweis nimmt den Rest und wird gekürzt (Sprechblase), nie der Name: Breite in fuelle().
    m_tabelle->horizontalHeader()->setSectionResizeMode(SpTurnier, QHeaderView::Interactive);
    m_tabelle->horizontalHeader()->setSectionResizeMode(SpHinweis, QHeaderView::Stretch);
    m_tabelle->setProperty(kRestKuerzen, true);
    m_tabelle->setToolTip(tr("Mehrere Zeilen markieren und Leertaste: alle zugleich ankreuzen"));
    m_tabelle->setMinimumHeight(160);
    m_tabelle->installEventFilter(this);
    m_leer = new QLabel(m_tabelle->viewport());
    m_leer->setObjectName(QStringLiteral("hinweis"));
    m_leer->setAlignment(Qt::AlignCenter);
    m_leer->setWordWrap(true);
    m_leer->setAttribute(Qt::WA_TransparentForMouseEvents);
    (new QVBoxLayout(m_tabelle->viewport()))->addWidget(m_leer);
}

QComboBox *StartgeldzuweisungDialog::baueBetragsfeld(const QString &text, const QString &name, Umbruchzeile *betraege)
{
    auto *paar = new QWidget(this);
    auto *p = new QHBoxLayout(paar);
    p->setContentsMargins(0, 0, 0, 0);
    auto *b = new QComboBox(paar);
    b->setEditable(true);
    b->setInsertPolicy(QComboBox::NoInsert);
    b->setCompleter(nullptr); // sonst wird aus „1“ von selbst „15,00“
    b->lineEdit()->setPlaceholderText(tr("unverändert"));
    b->setAccessibleName(name);
    b->setMinimumWidth(130);
    auto *t = new QLabel(text, paar);
    t->setBuddy(b);
    p->addWidget(t);
    p->addWidget(b);
    betraege->addWidget(paar);
    connect(b, &QComboBox::editTextChanged, this, [this] {
        melde(QString(), "hinweis");
        zeigeKnoepfe();
    });
    connect(b->lineEdit(), &QLineEdit::returnPressed, this, [this] {
        if (angekreuzt() > 0 || betragOffen()) // zweites Enter nach dem Zuweisen: nichts zu tun
            weiseZu();
    });
    return b;
}

Umbruchzeile *StartgeldzuweisungDialog::baueBetraege()
{
    auto *betraege = new Umbruchzeile;
    m_startgeld = baueBetragsfeld(tr("&Startgeld je Meldung (€)"), tr("Startgeld je Meldung"), betraege);
    m_zuschlag = baueBetragsfeld(tr("&Zuschlag bei Nachmeldung (€)"), tr("Nachmeldezuschlag"), betraege);
    m_zuweisen = knopf(QString(), this);
    betraege->addWidget(m_zuweisen);
    return betraege;
}

// Meldung und Stand
QWidget *StartgeldzuweisungDialog::baueTexte()
{
    auto *texte = new QWidget(this);
    auto *tl = new QVBoxLayout(texte);
    tl->setContentsMargins(0, 0, 0, 0);
    texte->setMinimumHeight(3 * fontMetrics().lineSpacing() + tl->spacing() + 4);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    tl->addWidget(m_meldung);

    // Was ändert sich?
    m_stand = new QLabel(this);
    m_stand->setWordWrap(true);
    m_stand->setTextFormat(Qt::RichText);
    tl->addWidget(m_stand);
    tl->addStretch();
    return texte;
}

QHBoxLayout *StartgeldzuweisungDialog::baueKnopfzeile()
{
    auto *unten = new QHBoxLayout;
    m_zurueck = knopf(QString(), this);
    m_entfernen = knopf(QString(), this);
    m_schliessen = knopf(tr("Schließen"), this);
    m_uebernehmen = knopf(QString(), this);
    unten->addWidget(m_zurueck);
    unten->addWidget(m_entfernen);
    unten->addStretch();
    unten->addWidget(m_schliessen);
    unten->addWidget(m_uebernehmen);
    return unten;
}

void StartgeldzuweisungDialog::verbinde()
{
    connect(m_suche, &QLineEdit::textChanged, this, [this] { filtere(); });
    connect(m_nurOhne, &QCheckBox::toggled, this, [this] { filtere(); });
    connect(m_alle, &QCheckBox::clicked, this, [this] {
        const bool an = m_alle->checkState() != Qt::Unchecked;
        for (int z = 0; z < m_tabelle->rowCount(); ++z)
            if (QTableWidgetItem *i = m_tabelle->item(z, SpTurnier); i->flags().testFlag(Qt::ItemIsUserCheckable))
                m_zeilen[i->data(RolleId).toInt()].gewaehlt = an;
        melde(QString(), "hinweis");
        fuelle();
    });
    connect(m_tabelle, &QTableWidget::itemChanged, this, &StartgeldzuweisungDialog::auswahlGeaendert);
    connect(m_zuweisen, &QPushButton::clicked, this, [this] { weiseZu(); });
    connect(m_entfernen, &QPushButton::clicked, this, &StartgeldzuweisungDialog::entferneVormerkungen);
    connect(m_uebernehmen, &QPushButton::clicked, this, [this] { uebernimm(); });
    connect(m_zurueck, &QPushButton::clicked, this, [this] { nimmZurueck(); });
    connect(m_schliessen, &QPushButton::clicked, this, &QDialog::reject);
}

// Gleich hoch, ob Hauptaktion oder nicht
void StartgeldzuweisungDialog::gleicheKnopfhoehenAn()
{
    for (QPushButton *k : {m_zuweisen, m_uebernehmen}) {
        const bool war = k->property("hauptaktion").toBool();
        const int h = k->sizeHint().height();
        setzeHauptaktion(k, !war);
        k->setMinimumHeight(std::max(h, k->sizeHint().height()));
        setzeHauptaktion(k, war);
    }
}

StartgeldzuweisungDialog::StartgeldzuweisungDialog(Veranstaltung &v, Startgeldverlauf &verlauf, Startgeldumgebung umgebung,
                                                   QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_verlauf(verlauf)
    , m_u(std::move(umgebung))
{
    setWindowTitle(tr("Startgelder festlegen"));
    auto *l = new QVBoxLayout(this);

    // 1. Welche Turniere?
    l->addLayout(baueFilter());

    m_alle = new QCheckBox(this);
    l->addWidget(m_alle);
    baueTabelle();
    l->addWidget(m_tabelle, 1);

    // 2. Welcher Betrag? Schon benutzte Beträge stehen in der Liste.
    l->addLayout(baueBetraege());
    // Meldung und Stand in einem Bereich fester Mindesthöhe, damit die Betragsfelder nicht unter der Maus wandern.
    l->addWidget(baueTexte());

    l->addLayout(baueKnopfzeile());
    setMinimumWidth(640);
    resize(940, 620);

    verbinde();
    aktualisiere();
    gleicheKnopfhoehenAn();
    m_suche->setFocus();
}

QLineEdit *StartgeldzuweisungDialog::startgeldFeld() const { return m_startgeld->lineEdit(); }
QLineEdit *StartgeldzuweisungDialog::zuschlagFeld() const { return m_zuschlag->lineEdit(); }

QString StartgeldzuweisungDialog::name(int turnierId) const
{
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i)
        if (m_v.turniere[i].id == turnierId)
            return m_u.titel(m_v.turniere[i], static_cast<int>(i));
    return tr("gelöschtes Turnier");
}

void StartgeldzuweisungDialog::aktualisiere()
{
    std::map<int, Zeile> neu;
    for (const Turnier &t : m_v.turniere) {
        const Startgeldsatz jetzt = startgeldsatz(t);
        const auto alt = m_zeilen.find(t.id);
        Zeile z = alt == m_zeilen.end() ? Zeile{} : alt->second;
        if (z.neu && z.gesehen != jetzt)
            z.fremdGeaendert = true;
        z.gesehen = jetzt;
        if (z.neu && *z.neu == jetzt)
            z.neu.reset();
        if (!z.neu)
            z.fremdGeaendert = false;
        neu[t.id] = z;
    }
    m_zeilen = std::move(neu);
    fuelleFilter();
    fuelleBetraege();
    fuelle();
}

void StartgeldzuweisungDialog::fuelleFilter()
{
    const QString alle[] = {tr("alle Verbände"), tr("alle Wettbewerbsarten"), tr("alle Altersgruppen"), tr("alle Klassen"),
                            tr("alle Turnierarten")};
    for (int art = 0; art < static_cast<int>(m_filter.size()); ++art) {
        QStringList werte;
        for (const Turnier &t : m_v.turniere)
            if (const QString w = filterwert(t, art); !werte.contains(w))
                werte << w;
        const QStringList folge = reihenfolge(m_u.regelwerk, art);
        auto rang = [&folge](const QString &w) {
            const auto i = folge.indexOf(w);
            return w.isEmpty() ? folge.size() + 1 : i < 0 ? folge.size() : i;
        };
        std::stable_sort(werte.begin(), werte.end(), [&](const QString &a, const QString &b) { return rang(a) < rang(b); });
        QComboBox *b = m_filter[static_cast<std::size_t>(art)];
        const QSignalBlocker sperre(b);
        const QVariant bisher = b->currentData();
        b->clear();
        b->addItem(alle[art]);
        for (const QString &w : std::as_const(werte))
            b->addItem(w.isEmpty() ? tr("ohne Angabe") : filtertext(w, art), w);
        b->setCurrentIndex(bisher.isValid() ? std::max(0, b->findData(bisher)) : 0);
        b->setVisible(werte.size() > 1); // ein einziger Wert filtert nichts
    }
}

void StartgeldzuweisungDialog::fuelleBetraege()
{
    std::set<Cent> startgelder, zuschlaege;
    for (const auto &[id, z] : m_zeilen)
        for (const Startgeldsatz &s : {z.gesehen, z.neu.value_or(z.gesehen)}) {
            startgelder.insert(s.startgeld);
            zuschlaege.insert(s.zuschlag);
        }
    auto fuelle = [](QComboBox *b, const std::set<Cent> &werte) {
        const QSignalBlocker sperre(b);
        const QString text = b->currentText();
        b->clear();
        for (Cent c : werte)
            if (c > 0)
                b->addItem(betragFuerEingabe(betragText(c)));
        b->setCurrentIndex(-1);
        b->setEditText(text);
    };
    fuelle(m_startgeld, startgelder);
    fuelle(m_zuschlag, zuschlaege);
}

bool StartgeldzuweisungDialog::passt(const Turnier &t, int index) const
{
    for (std::size_t art = 0; art < m_filter.size(); ++art)
        if (const QVariant w = m_filter[art]->currentData(); w.isValid() && filterwert(t, static_cast<int>(art)) != w.toString())
            return false;
    if (m_nurOhne->isChecked()) { // Vorgemerktes zählt mit: „der Rest“ sind die Turniere ganz ohne Betrag
        const auto z = m_zeilen.find(t.id);
        if ((z != m_zeilen.end() && z->second.neu ? z->second.neu->startgeld : t.startgeld) > 0)
            return false;
    }
    // Jedes Wort für sich: „hgr latein“ findet auch „Hauptgruppe II C Latein“.
    const QString titel = m_u.titel(t, index) + QLatin1Char(' ') + qs(t.kuerzel) + QLatin1Char(' ') + qs(t.turnierNummer);
    for (const QString &wort : m_suche->text().split(QLatin1Char(' '), Qt::SkipEmptyParts))
        if (!enthaeltWort(titel, wort))
            return false;
    return true;
}

// „3,00 € mehr offen, 2,00 € weniger überzahlt“; leer, wenn sich die Summen aufheben.
QString StartgeldzuweisungDialog::differenz(const Startgeldfolgen &f)
{
    QStringList teile;
    if (f.mehrOffen != 0)
        teile << (f.mehrOffen > 0 ? tr("%1 mehr offen") : tr("%1 weniger offen")).arg(euro(std::abs(f.mehrOffen)));
    if (f.mehrUeberzahlt != 0)
        teile << (f.mehrUeberzahlt > 0 ? tr("%1 mehr überzahlt") : tr("%1 weniger überzahlt")).arg(euro(std::abs(f.mehrUeberzahlt)));
    return teile.join(QStringLiteral(", "));
}

void StartgeldzuweisungDialog::filtere()
{
    const int vorher = angekreuzt();
    melde(QString(), "hinweis");
    fuelle();
    if (const int weg = vorher - angekreuzt(); weg > 0)
        melde(tr("%n Kreuz(e) entfernt: Das Turnier ist nicht mehr in der Liste.", nullptr, weg), "hinweis");
}

QString StartgeldzuweisungDialog::standtext(std::size_t vorgemerkt, const Startgeldfolgen &folgen) const
{
    QString text;
    if (vorgemerkt == 0) {
        text = tr("Turniere ankreuzen, Betrag eintragen, zuweisen. Gespeichert wird erst mit „Übernehmen“.");
    } else {
        text = tr("<b>Vorgemerkt: %1</b>, noch nicht übernommen.").arg(vorgemerkt);
        if (folgen.starter > 0) {
            const QString summe = differenz(folgen);
            text += QStringLiteral("<br><span style=\"color:%1\"><b>%2</b></span> ")
                        .arg(htmlFarbe(Farbrolle::Wartet),
                             tr("%n Paar(e) haben schon bezahlt, ihr Soll ändert sich.", nullptr, folgen.starter))
                    + (summe.isEmpty() ? QString() : tr("Zusammen %1.").arg(summe) + QLatin1Char(' ')) + tr("Gebuchte Zahlungen bleiben.");
        }
        if (folgen.eigeneGebuehr > 0)
            text += QStringLiteral("<br>")
                    + tr("%n Meldung(en) mit Befreiung oder eigenem Betrag bleiben, wie sie sind.", nullptr, folgen.eigeneGebuehr);
    }
    return text;
}

QStringList StartgeldzuweisungDialog::zeilenhinweise(const Turnier &t, const Zeile &z, const QString &bei, const Startgeldfolgen &folgen) const
{
    const Startgeldsatz neu = z.neu.value_or(z.gesehen);
    QStringList hinweise;
    if (!bei.isEmpty())
        hinweise << tr("wird an „%1“ bearbeitet").arg(bei);
    if (z.fremdGeaendert)
        hinweise << tr("inzwischen geändert");
    if ((z.gesehen.startgeld > 0 && neu.startgeld != z.gesehen.startgeld) || (z.gesehen.zuschlag > 0 && neu.zuschlag != z.gesehen.zuschlag))
        hinweise << tr("ersetzt Betrag");
    if (const auto g = startgeldgrenze(t); g && neu.startgeld > g->jeTurnier)
        hinweise << tr("mehr als %1 (%2)").arg(betrag(g->jeTurnier), QString::fromStdString(g->fundstelle));
    if (const auto b = folgen.bezahlteMeldungen.find(t.id); b != folgen.bezahlteMeldungen.end())
        hinweise << tr("%n schon bezahlt", nullptr, b->second);
    return hinweise;
}

// `meldungen`: gemeinsam getanzte zählen beim Ursprungsturnier.
void StartgeldzuweisungDialog::fuelleZeile(int r, int index, const Zeile &z, const QString &bei, int meldungen, const Startgeldfolgen &folgen)
{
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(index)];
    auto *erste = zelle(m_u.titel(t, index));
    erste->setData(RolleId, t.id);
    erste->setToolTip(erste->text());
    if (bei.isEmpty())
        erste->setFlags(erste->flags() | Qt::ItemIsUserCheckable);
    else
        erste->setFlags(Qt::ItemIsSelectable); // Name und Kästchen grau
    erste->setCheckState(z.gewaehlt ? Qt::Checked : Qt::Unchecked);
    m_tabelle->setItem(r, SpTurnier, erste);
    m_tabelle->setItem(r, SpBeginn, zelle(beginnText(t)));
    m_tabelle->setItem(r, SpMeldungen, zelle(QString::number(meldungen), Qt::AlignCenter));
    const Startgeldsatz neu = z.neu.value_or(z.gesehen);
    auto geld = [&](Spalte sp, Cent vorher, Cent nachher) {
        auto *g = zelle(vorher == nachher ? betrag(vorher) : QStringLiteral("%1 → %2").arg(betrag(vorher), betrag(nachher)),
                        Qt::AlignRight | Qt::AlignVCenter);
        if (vorher != nachher) {
            QFont f = g->font();
            f.setBold(true);
            g->setFont(f);
            g->setBackground(markierung(vorher > 0 ? Farbrolle::Wartet : Farbrolle::Erfolg, 50));
        }
        m_tabelle->setItem(r, sp, g);
    };
    geld(SpStartgeld, z.gesehen.startgeld, neu.startgeld);
    geld(SpZuschlag, z.gesehen.zuschlag, neu.zuschlag);
    auto *h = zelle(zeilenhinweise(t, z, bei, folgen).join(QStringLiteral(" · ")));
    h->setToolTip(h->text());
    m_tabelle->setItem(r, SpHinweis, h);
}

void StartgeldzuweisungDialog::fuelle()
{
    m_fuellt = true;
    const std::vector<Startgeldaenderung> plan = vorgemerkt();
    const Startgeldfolgen folgen = startgeldfolgen(m_v, plan);
    const Startgeldabrechnung abrechnung = berechneStartgeld(m_v);
    const int gemerkt = m_tabelle->currentRow() >= 0 ? m_tabelle->item(m_tabelle->currentRow(), SpTurnier)->data(RolleId).toInt() : 0;
    int aktuell = -1;
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(0);
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        const Turnier &t = m_v.turniere[i];
        Zeile &z = m_zeilen[t.id];
        const QString bei = m_u.gesperrtBei ? m_u.gesperrtBei(t.id) : QString();
        // Angekreuzt ist nur, was zu sehen ist und geändert werden darf.
        if (!passt(t, static_cast<int>(i))) {
            z.gewaehlt = false;
            continue;
        }
        if (!bei.isEmpty())
            z.gewaehlt = false;
        const int r = m_tabelle->rowCount();
        m_tabelle->insertRow(r);
        if (t.id == gemerkt)
            aktuell = r;
        fuelleZeile(r, static_cast<int>(i), z, bei, abrechnung.turniere[i].meldungen, folgen);
    }
    if (aktuell >= 0)
        m_tabelle->setCurrentCell(aktuell, SpTurnier);
    m_tabelle->setColumnWidth(SpTurnier, std::clamp(static_cast<QAbstractItemView *>(m_tabelle)->sizeHintForColumn(SpTurnier), 180, 340));
    m_fuellt = false;
    m_leer->setVisible(m_tabelle->rowCount() == 0);
    m_leer->setText(m_v.turniere.empty() ? tr("Noch keine Turniere. Zuerst auf der Seite „Turniere“ anlegen.")
                                         : tr("Kein Turnier passt zu Suche und Filter."));

    m_stand->setText(standtext(plan.size(), folgen));
    m_stand->setVisible(!plan.empty() || m_meldung->isHidden()); // Anleitung weicht der Meldung
    zeigeKnoepfe();
}

int StartgeldzuweisungDialog::angekreuzt() const
{
    return static_cast<int>(std::ranges::count_if(m_zeilen, [](const auto &z) { return z.second.gewaehlt; }));
}

bool StartgeldzuweisungDialog::betragOffen() const
{
    return !m_startgeld->currentText().trimmed().isEmpty() || !m_zuschlag->currentText().trimmed().isEmpty();
}

void StartgeldzuweisungDialog::zeigeKnoepfe()
{
    const int n = angekreuzt();
    const int vor = static_cast<int>(vorgemerkt().size());
    {
        const QSignalBlocker sperre(m_alle);
        int waehlbar = 0;
        for (int z = 0; z < m_tabelle->rowCount(); ++z)
            waehlbar += m_tabelle->item(z, SpTurnier)->flags().testFlag(Qt::ItemIsUserCheckable) ? 1 : 0;
        m_alle->setTristate(n > 0 && n < waehlbar);
        m_alle->setCheckState(n == 0 ? Qt::Unchecked : n < waehlbar ? Qt::PartiallyChecked : Qt::Checked);
        m_alle->setEnabled(waehlbar > 0);
        m_alle->setText(tr("&Alle gezeigten ankreuzen (%1 von %2 angekreuzt)").arg(n).arg(m_tabelle->rowCount()));
    }
    m_zuweisen->setText(n > 0 ? tr("&Zuweisen (%1)").arg(n) : tr("&Zuweisen"));
    m_zuweisen->setEnabled(n > 0 && betragOffen());
    m_zuweisen->setToolTip(m_zuweisen->isEnabled() ? QString() : tr("Turniere ankreuzen und mindestens einen Betrag eintragen"));
    m_entfernen->setVisible(vor > 0);
    m_entfernen->setText(n > 0 ? tr("&Vormerkung der angekreuzten entfernen") : tr("Alle &Vormerkungen entfernen"));
    m_uebernehmen->setText(vor > 0 ? tr("Ü&bernehmen (%1)").arg(vor) : tr("Ü&bernehmen"));
    m_uebernehmen->setEnabled(vor > 0 && !m_zuweisen->isEnabled()); // ein getippter Betrag bliebe sonst liegen
    m_uebernehmen->setToolTip(vor > 0 && m_zuweisen->isEnabled() ? tr("Erst den eingetragenen Betrag zuweisen") : QString());
    // Betrifft Gespeichertes, nicht die Vormerkungen: mit offenen Vormerkungen gesperrt, damit niemand beides verwechselt.
    const int letzte = m_verlauf.empty() ? 0 : static_cast<int>(m_verlauf.back().size());
    m_zurueck->setText(letzte > 0 ? tr("&Letzte Übernahme zurücknehmen (%1)").arg(letzte) : tr("&Letzte Übernahme zurücknehmen"));
    m_zurueck->setEnabled(letzte > 0 && vor == 0);
    m_zurueck->setToolTip(letzte == 0 ? tr("In dieser Sitzung wurde noch nichts übernommen")
                          : vor > 0   ? tr("Erst die Vormerkungen übernehmen oder entfernen")
                                      : QString());
    // Eine Hauptaktion: erst zuweisen, dann übernehmen.
    setzeHauptaktion(m_zuweisen, m_zuweisen->isEnabled());
    setzeHauptaktion(m_uebernehmen, vor > 0 && !m_zuweisen->isEnabled());
}

void StartgeldzuweisungDialog::auswahlGeaendert(QTableWidgetItem *item)
{
    if (m_fuellt || item->column() != SpTurnier)
        return;
    m_zeilen[item->data(RolleId).toInt()].gewaehlt = item->checkState() == Qt::Checked;
    melde(QString(), "hinweis");
    zeigeKnoepfe();
}

// Leertaste kreuzt alle markierten Zeilen zugleich an, egal in welcher Spalte die Marke steht.
bool StartgeldzuweisungDialog::eventFilter(QObject *o, QEvent *e)
{
    if (o != m_tabelle || e->type() != QEvent::KeyPress || static_cast<QKeyEvent *>(e)->key() != Qt::Key_Space)
        return QDialog::eventFilter(o, e);
    QList<QTableWidgetItem *> zeilen;
    for (const QModelIndex &x : m_tabelle->selectionModel()->selectedRows(SpTurnier))
        if (QTableWidgetItem *i = m_tabelle->item(x.row(), SpTurnier); i->flags().testFlag(Qt::ItemIsUserCheckable))
            zeilen << i;
    const bool an = std::ranges::any_of(zeilen, [](const QTableWidgetItem *i) { return i->checkState() == Qt::Unchecked; });
    for (QTableWidgetItem *i : std::as_const(zeilen))
        i->setCheckState(an ? Qt::Checked : Qt::Unchecked);
    return true;
}

void StartgeldzuweisungDialog::waehle(int turnierId, bool an)
{
    for (int z = 0; z < m_tabelle->rowCount(); ++z)
        if (QTableWidgetItem *i = m_tabelle->item(z, SpTurnier);
            i->data(RolleId).toInt() == turnierId && i->flags().testFlag(Qt::ItemIsUserCheckable))
            i->setCheckState(an ? Qt::Checked : Qt::Unchecked);
}

void StartgeldzuweisungDialog::melde(const QString &text, const char *art)
{
    m_meldung->setObjectName(QString::fromLatin1(art));
    m_meldung->style()->unpolish(m_meldung);
    m_meldung->style()->polish(m_meldung);
    m_meldung->setText(text);
    m_meldung->setVisible(!text.isEmpty());
    m_stand->setVisible(text.isEmpty() || !vorgemerkt().empty());
}

bool StartgeldzuweisungDialog::frage(const QString &text)
{
    if (rueckfrage)
        return rueckfrage(text);
    return Systemmeldung::bestaetige(this, windowTitle(), text, tr("Übernehmen"));
}

std::vector<Startgeldaenderung> StartgeldzuweisungDialog::vorgemerkt() const
{
    std::vector<Startgeldaenderung> r;
    for (const Turnier &t : m_v.turniere)
        if (const auto z = m_zeilen.find(t.id); z != m_zeilen.end() && z->second.neu && *z->second.neu != z->second.gesehen)
            r.push_back({t.id, z->second.gesehen, *z->second.neu});
    return r;
}

bool StartgeldzuweisungDialog::weiseZu()
{
    const QString g = m_startgeld->currentText().trimmed(), z = m_zuschlag->currentText().trimmed();
    const auto geld = leseBetrag(g.toStdString());
    const auto zuschlag = leseBetrag(z.toStdString());
    if (g.isEmpty() && z.isEmpty()) {
        melde(tr("Bitte mindestens einen Betrag eintragen. Ein leeres Feld bleibt unverändert, 0 heißt ohne Startgeld."), "warnung");
        return false;
    }
    if (!geld || !zuschlag) {
        melde(tr("Bitte Beträge in Euro eingeben, z. B. 12,50 (höchstens zwei Nachkommastellen)."), "warnung");
        return false;
    }
    const int n = angekreuzt();
    if (n == 0) {
        melde(tr("Bitte zuerst Turniere ankreuzen."), "warnung");
        return false;
    }
    int ersetzt = 0;
    for (auto &[id, zeile] : m_zeilen) {
        if (!zeile.gewaehlt)
            continue;
        Startgeldsatz s = zeile.neu.value_or(zeile.gesehen);
        if (zeile.neu
            && ((!g.isEmpty() && s.startgeld != zeile.gesehen.startgeld && s.startgeld != *geld)
                || (!z.isEmpty() && s.zuschlag != zeile.gesehen.zuschlag && s.zuschlag != *zuschlag)))
            ++ersetzt;
        if (!g.isEmpty())
            s.startgeld = *geld;
        if (!z.isEmpty())
            s.zuschlag = *zuschlag;
        zeile.neu = s;
        zeile.gewaehlt = false; // bereit für den nächsten Betrag
        zeile.fremdGeaendert = false;
        if (s == zeile.gesehen)
            zeile.neu.reset();
    }
    fuelleBetraege();
    m_startgeld->clearEditText();
    m_zuschlag->clearEditText();
    fuelle();
    if (ersetzt > 0)
        melde(tr("Bei %n Turnier(en) wurde ein schon vorgemerkter Betrag ersetzt.", nullptr, ersetzt), "warnung");
    return true;
}

void StartgeldzuweisungDialog::entferneVormerkungen()
{
    const bool alle = angekreuzt() == 0;
    for (auto &[id, z] : m_zeilen)
        if (alle || z.gewaehlt) {
            z.neu.reset();
            z.gewaehlt = false;
            z.fremdGeaendert = false;
        }
    melde(QString(), "hinweis");
    fuelleBetraege();
    fuelle();
}

QString StartgeldzuweisungDialog::ausgelassen(const Startgeldergebnis &e) const
{
    QStringList r;
    auto namen = [this](const std::vector<Startgeldaenderung> &l) {
        QStringList n;
        constexpr std::size_t kHoechstens = 4; // sonst verdrängt die Meldung die Tabelle
        for (std::size_t i = 0; i < l.size() && i < kHoechstens; ++i)
            n << name(l[i].turnierId);
        if (l.size() > kHoechstens)
            n << tr("und %n weitere", nullptr, static_cast<int>(l.size() - kHoechstens));
        return n.join(QStringLiteral(", "));
    };
    if (!e.gesperrt.empty())
        r << tr("Wird gerade an einem anderen Rechner bearbeitet und bleibt unverändert: %1.").arg(namen(e.gesperrt));
    if (!e.veraltet.empty())
        r << tr("Inzwischen anders eingetragen und bleibt unverändert: %1.").arg(namen(e.veraltet));
    if (!e.geloescht.empty())
        r << tr("%n Turnier(e) gibt es nicht mehr.", nullptr, static_cast<int>(e.geloescht.size()));
    return r.join(QLatin1Char('\n'));
}

namespace {

// „Hauptgruppe D Standard: 12,00 € → 15,00 €“, je Zeile ein Turnier; lange Listen gekürzt.
QString aenderungsliste(const std::vector<Startgeldaenderung> &l, const std::function<QString(int)> &name)
{
    constexpr std::size_t kHoechstens = 8;
    QStringList r;
    for (std::size_t i = 0; i < l.size() && i < kHoechstens; ++i) {
        const Startgeldaenderung &a = l[i];
        QStringList teile;
        if (a.vorher.startgeld != a.nachher.startgeld)
            teile << QStringLiteral("%1 → %2").arg(betrag(a.vorher.startgeld), betrag(a.nachher.startgeld));
        if (a.vorher.zuschlag != a.nachher.zuschlag)
            teile << StartgeldzuweisungDialog::tr("Zuschlag %1 → %2").arg(betrag(a.vorher.zuschlag), betrag(a.nachher.zuschlag));
        r << QStringLiteral("%1: %2").arg(name(a.turnierId), teile.join(QStringLiteral(", ")));
    }
    if (l.size() > kHoechstens)
        r << StartgeldzuweisungDialog::tr("und %n weitere", nullptr, static_cast<int>(l.size() - kHoechstens));
    return r.join(QLatin1Char('\n'));
}

} // namespace

bool StartgeldzuweisungDialog::uebernimm()
{
    const std::vector<Startgeldaenderung> plan = vorgemerkt();
    if (plan.empty())
        return false;
    std::vector<Startgeldaenderung> ersetzt;
    for (const Startgeldaenderung &a : plan)
        if ((a.vorher.startgeld > 0 && a.vorher.startgeld != a.nachher.startgeld)
            || (a.vorher.zuschlag > 0 && a.vorher.zuschlag != a.nachher.zuschlag))
            ersetzt.push_back(a);
    const Startgeldfolgen folgen = startgeldfolgen(m_v, plan);
    QStringList frageteile;
    if (!ersetzt.empty())
        frageteile << tr("Bei %n Turnier(en) steht schon ein Betrag, er wird ersetzt:", nullptr, static_cast<int>(ersetzt.size()))
                          + QLatin1Char('\n') + aenderungsliste(ersetzt, [this](int id) { return name(id); });
    if (folgen.starter > 0) {
        QString t = tr("%n Paar(e) haben schon bezahlt, ihr Soll ändert sich.", nullptr, folgen.starter) + QLatin1Char(' ');
        if (const QString summe = differenz(folgen); !summe.isEmpty())
            t += tr("Zusammen %1.").arg(summe) + QLatin1Char(' ');
        frageteile << t + tr("Gebuchte Zahlungen bleiben; Differenzen stehen danach als offen oder überzahlt in der "
                             "Startgeld-Übersicht.");
    }
    if (!frageteile.isEmpty() && !frage(frageteile.join(QStringLiteral("\n\n"))))
        return false;
    const Startgeldergebnis e = setzeStartgelder(m_v, plan, [this](int id) { return m_u.gesperrtBei && !m_u.gesperrtBei(id).isEmpty(); });
    for (const Startgeldaenderung &a : e.gesetzt)
        m_zeilen[a.turnierId] = {false, std::nullopt, a.nachher, false};
    if (!e.gesetzt.empty()) {
        m_verlauf.push_back(e.gesetzt);
        if (m_u.uebernommen)
            m_u.uebernommen();
    }
    aktualisiere();
    const QString rest = ausgelassen(e);
    QString text = tr("Startgeld für %n Turnier(e) übernommen.", nullptr, static_cast<int>(e.gesetzt.size()));
    if (!rest.isEmpty())
        text += QLatin1Char('\n') + rest;
    melde(text, rest.isEmpty() ? "erfolg" : "warnung");
    return true;
}

bool StartgeldzuweisungDialog::nimmZurueck()
{
    if (m_verlauf.empty())
        return false;
    const std::vector<Startgeldaenderung> plan = umgekehrt(m_verlauf.back());
    if (const Startgeldfolgen folgen = startgeldfolgen(m_v, plan);
        folgen.starter > 0
        && !frage(tr("%n Paar(e) haben inzwischen bezahlt, ihr Soll ändert sich durch das Zurücknehmen. Gebuchte Zahlungen bleiben.",
                     nullptr, folgen.starter)))
        return false;
    const Startgeldergebnis e = setzeStartgelder(m_v, plan, [this](int id) { return m_u.gesperrtBei && !m_u.gesperrtBei(id).isEmpty(); });
    // Gesperrte bleiben zum Zurücknehmen stehen, bis der andere Rechner fertig ist.
    if (e.gesperrt.empty())
        m_verlauf.pop_back();
    else
        m_verlauf.back() = umgekehrt(e.gesperrt);
    for (const Startgeldaenderung &a : e.gesetzt)
        if (auto z = m_zeilen.find(a.turnierId); z != m_zeilen.end())
            z->second.gesehen = a.nachher;
    if (!e.gesetzt.empty() && m_u.uebernommen)
        m_u.uebernommen();
    aktualisiere();
    const QString rest = ausgelassen(e);
    QString text = tr("Für %n Turnier(e) zurückgenommen.", nullptr, static_cast<int>(e.gesetzt.size()));
    if (!rest.isEmpty())
        text += QLatin1Char('\n') + rest;
    melde(text, rest.isEmpty() ? "erfolg" : "warnung");
    return true;
}

void StartgeldzuweisungDialog::reject()
{
    if (const int n = static_cast<int>(vorgemerkt().size()); n > 0) {
        const QString text = tr("%n Turnier(e) sind vorgemerkt, aber nicht übernommen. Ohne Übernehmen schließen?", nullptr, n);
        if (!(rueckfrage ? rueckfrage(text) : Systemmeldung::bestaetige(this, windowTitle(), text, tr("Verwerfen"))))
            return;
    } else if (angekreuzt() > 0 && betragOffen()) {
        const QString text = tr("Der eingetragene Betrag ist noch keinem Turnier zugewiesen. Trotzdem schließen?");
        if (!(rueckfrage ? rueckfrage(text) : Systemmeldung::bestaetige(this, windowTitle(), text, tr("Verwerfen"))))
            return;
    }
    QDialog::reject();
}

} // namespace tz
