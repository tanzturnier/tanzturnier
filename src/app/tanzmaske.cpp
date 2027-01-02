#include "tanzmaske.h"

#include "maskeninhalt.h"
#include "zettelausdrucke.h"

#include "anzeigenamen.h"
#include "druck/druck.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "seiten.h"
#include "sprache.h"
#include "systemfarben.h"
#include "zettelleiste.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QStyle>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

constexpr int kZettelsperre = 400; // ms, so lange gilt ein zweiter Druck auf Eingabe nicht dem nächsten Zettel
constexpr int kSpaltenbreite = 64;

bool istEingabe(const QKeyEvent *e) { return e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter; }

} // namespace

void markiereDoppeltenPlatz(QTableWidgetItem *zelle)
{
    zelle->setBackground(markierung(Farbrolle::Fehler, 70));
    zelle->setData(kDoppelterPlatz, true);
}

bool istKreuztaste(const QKeyEvent *e)
{
    const QString t = e->text();
    return e->key() == Qt::Key_Space || t == QStringLiteral("x") || t == QStringLiteral("X") || t == QStringLiteral("1")
           || t == QStringLiteral("+") || t == QStringLiteral("*");
}

bool istStrichtaste(const QKeyEvent *e)
{
    const QString t = e->text();
    return t == QStringLiteral("-") || t == QStringLiteral("0") || t == QStringLiteral("/");
}

namespace {

bool istZeichen(const QKeyEvent *e)
{
    return !e->text().isEmpty() && e->text().at(0).isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
}

QTableWidgetItem *zelle(const QString &text)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(Qt::AlignCenter);
    return i;
}

QTableWidgetItem *anzeige(const QString &text) // nur gerechnet, nicht anwählbar
{
    auto *i = zelle(text);
    i->setFlags(Qt::ItemIsEnabled);
    return i;
}

} // namespace

// --- MaskenTabelle ---------------------------------------------------------------

MaskenTabelle::MaskenTabelle(QWidget *eltern)
    : QTableWidget(eltern)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::SingleSelection);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    horizontalHeader()->setSectionsClickable(false);
    verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    verticalHeader()->setSectionsClickable(false);
    connect(this, &QTableWidget::currentCellChanged, this, [this] { m_voll = false; });
}

void MaskenTabelle::resizeEvent(QResizeEvent *e)
{
    QTableWidget::resizeEvent(e);
    if (currentIndex().isValid())
        scrollTo(currentIndex()); // ein Vermerk nimmt der Tabelle Höhe, die gewählte Zeile bleibt zu sehen
}

// R4-FL-2: Kopf und zwei Zeilen bleiben immer stehen, auch mit großer Schrift; dann rollt der ganze Schritt.
QSize MaskenTabelle::minimumSizeHint() const
{
    const int kopf = horizontalHeader()->isVisibleTo(this) ? horizontalHeader()->sizeHint().height() : 0;
    const int zeile = rowCount() > 0 ? rowHeight(0) : verticalHeader()->defaultSectionSize();
    return {QTableWidget::minimumSizeHint().width(), kopf + 2 * zeile + 2 * frameWidth()};
}

void MaskenTabelle::setze(Art art, bool quer, int hoechstens, int richter, const std::vector<bool> &gesperrt)
{
    m_art = art;
    m_quer = quer;
    m_hoechstens = hoechstens;
    m_richter = richter;
    m_gesperrt = gesperrt;
}

void MaskenTabelle::waehle(int zeile, int spalte)
{
    m_puffer = -1;
    m_nachEingabe = {-1, -1};
    setCurrentCell(zeile, spalte);
    m_voll = false;
}

// Ein Feld weiter in Eingabefolge, auch auf gesperrte Zeilen; false: der Zettel ist zu Ende
bool MaskenTabelle::schritt(int &z, int &s, int richtung) const
{
    if (m_quer) {
        s += richtung;
        if (s < 0 || s >= m_richter) {
            s = richtung > 0 ? 0 : m_richter - 1;
            z += richtung;
        }
    } else {
        z += richtung;
        if (z < 0 || z >= rowCount()) {
            if (m_art != Art::Plaetze) // Kreuze und Summen enden mit der Spalte
                return false;
            z = richtung > 0 ? 0 : rowCount() - 1;
            s += richtung;
        }
    }
    return z >= 0 && z < rowCount() && s >= 0 && s < m_richter;
}

std::pair<int, int> MaskenTabelle::nachbar(int richtung) const
{
    int z = currentRow(), s = currentColumn();
    if (z < 0 || s < 0 || m_richter == 0)
        return {-1, -1};
    s = std::min(s, m_richter - 1);
    do {
        if (!schritt(z, s, richtung))
            return {-1, -1};
    } while (static_cast<std::size_t>(z) < m_gesperrt.size() && m_gesperrt[static_cast<std::size_t>(z)]);
    return {z, s};
}

void MaskenTabelle::verlasseGesperrtes()
{
    const auto z = static_cast<std::size_t>(currentRow());
    if (currentRow() < 0 || z >= m_gesperrt.size() || !m_gesperrt[z])
        return;
    const auto naechstes = nachbar(1), ziel = naechstes.first >= 0 ? naechstes : nachbar(-1);
    if (ziel.first < 0)
        return;
    waehle(ziel.first, ziel.second);
    m_voll = naechstes.first < 0 && item(ziel.first, ziel.second) && !item(ziel.first, ziel.second)->text().isEmpty();
}

bool MaskenTabelle::event(QEvent *e)
{
    if (e->type() == QEvent::ShortcutOverride) { // Alt + Kennbuchstabe vor den Menükürzeln
        auto *k = static_cast<QKeyEvent *>(e);
        if (k->modifiers() == Qt::AltModifier && k->key() >= Qt::Key_A && k->key() <= Qt::Key_Z && m_kennungen.contains(QChar(k->key()))) {
            e->accept();
            return true;
        }
    }
    return QTableWidget::event(e);
}

void MaskenTabelle::eingetragen(int x)
{
    m_puffer = -1;
    const auto ziel = nachbar(1);
    emit wert(currentRow(), currentColumn(), x);
    m_nachEingabe = ziel;
    if (ziel.first < 0) {
        m_voll = true;
        emit letztesFeld();
        return;
    }
    setCurrentCell(ziel.first, ziel.second);
}

void MaskenTabelle::paintEvent(QPaintEvent *e)
{
    QTableWidget::paintEvent(e);
    QPainter p(viewport());
    p.setPen(QPen(palette().color(QPalette::Text), 2));
    if (m_art != Art::Plaetze)
        for (int z = zettelFelder; z < rowCount(); z += zettelFelder)
            p.drawLine(0, rowViewportPosition(z), viewport()->width(), rowViewportPosition(z));
    // Doppelte Plätze zusätzlich umrandet: Die Auswahlfarbe deckt den roten Grund zu.
    p.setPen(QPen(farbe(Farbrolle::Fehler), 3));
    for (int z = 0; m_art == Art::Plaetze && z < rowCount(); ++z)
        for (int s = 0; s < m_richter; ++s)
            if (const QTableWidgetItem *i = item(z, s); i && i->data(kDoppelterPlatz).toBool())
                p.drawRect(visualItemRect(i).adjusted(1, 1, -2, -2));
    p.setPen(QPen(palette().color(QPalette::Text), 2));
    if (m_richter > 0 && m_richter < columnCount()) // links tippen, rechts gerechnet
        p.drawLine(columnViewportPosition(m_richter), 0, columnViewportPosition(m_richter), rowViewportPosition(rowCount() - 1) + rowHeight(rowCount() - 1));
}

void MaskenTabelle::keyPressEvent(QKeyEvent *e)
{
    if (e->modifiers() == Qt::AltModifier && e->key() >= Qt::Key_A && e->key() <= Qt::Key_Z && m_kennungen.contains(QChar(e->key()))) {
        emit kennungGewaehlt(QChar(e->key()));
        return;
    }
    if (e->key() == Qt::Key_PageDown || e->key() == Qt::Key_PageUp) {
        m_puffer = -1;
        emit blaettern(e->key() == Qt::Key_PageDown ? 1 : -1);
        return;
    }
    const std::pair feld(currentRow(), currentColumn());
    if (feld.first < 0 || feld.second < 0 || feld.second >= m_richter) {
        QTableWidget::keyPressEvent(e);
        return;
    }
    if (bewegungstaste(e))
        return;
    if (m_pufferFeld != feld)
        m_puffer = -1; // weitergegangen: die erste Ziffer bleibt stehen
    if (e->key() == Qt::Key_Backspace) {
        ruecktaste();
        return;
    }
    if (m_voll && (e->key() == Qt::Key_Delete || istZeichen(e))) {
        QApplication::beep(); // eine Taste zu viel: das letzte Feld bleibt, wie es ist
        emit zuvielGetippt();
        emit letztesFeld();
        return;
    }
    if (e->key() == Qt::Key_Delete) {
        eingetragen(kLeer);
        return;
    }
    if (wertetaste(e))
        return;
    if (istZeichen(e)) {
        QApplication::beep(); // gilt hier nicht; ohne Ton fehlte die Eingabe unbemerkt
        return;
    }
    QTableWidget::keyPressEvent(e);
}

// Eingabe- und Tabulatortaste: weiter, ohne etwas einzutragen
bool MaskenTabelle::bewegungstaste(QKeyEvent *e)
{
    if (istEingabe(e)) {
        m_puffer = -1; // steht schon im Feld
        const bool strg = e->modifiers() & Qt::ControlModifier;
        if (const auto ziel = nachbar(1); !strg && !m_ueberall && ziel.first >= 0)
            setCurrentCell(ziel.first, ziel.second);
        else if (!e->isAutoRepeat()) // gehaltene Taste übernimmt keinen Zettel
            emit uebernehmen(strg);
        return true;
    }
    if (e->key() == Qt::Key_Tab || e->key() == Qt::Key_Backtab) {
        m_puffer = -1;
        if (const auto ziel = nachbar(e->key() == Qt::Key_Tab ? 1 : -1); ziel.first >= 0)
            setCurrentCell(ziel.first, ziel.second);
        else
            QWidget::focusNextPrevChild(e->key() == Qt::Key_Tab);
        return true;
    }
    return false;
}

void MaskenTabelle::ruecktaste()
{
    const bool zurueck = m_puffer < 0 && m_nachEingabe == std::pair(currentRow(), currentColumn()); // vertippt: zurück zur letzten Eingabe
    if (const auto v = nachbar(-1); zurueck && v.first >= 0)
        setCurrentCell(v.first, v.second);
    m_puffer = -1;
    m_voll = false;
    emit wert(currentRow(), currentColumn(), kLeer);
    m_nachEingabe = zurueck ? std::pair(currentRow(), currentColumn()) : std::pair(-1, -1);
}

// Kreuz, Strich, Lift oder Ziffer; false: gilt in dieser Maske nicht
bool MaskenTabelle::wertetaste(const QKeyEvent *e)
{
    const QString t = e->text();
    if (m_art == Art::Kreuze) {
        if (!istKreuztaste(e) && !istStrichtaste(e))
            return false;
        eingetragen(istKreuztaste(e) ? 1 : 0);
        return true;
    }
    if (m_art == Art::Plaetze && (t == QStringLiteral("l") || t == QStringLiteral("L"))) {
        eingetragen(kLift);
        return true;
    }
    if (t.size() != 1 || !t.at(0).isDigit())
        return false;
    ziffer(t.at(0).digitValue());
    return true;
}

void MaskenTabelle::ziffer(int x)
{
    const std::pair feld(currentRow(), currentColumn());
    const int zahl = std::max(m_puffer, 0) * 10 + x;
    if (zahl > m_hoechstens || (m_art == Art::Plaetze && zahl < 1)) {
        if (m_puffer >= 0) // auch die erste Ziffer gilt nicht
            emit wert(feld.first, feld.second, kLeer);
        m_puffer = -1;
        emit ungueltig(zahl);
    } else if (zahl == 0 || zahl * 10 > m_hoechstens) {
        eingetragen(zahl);
    } else { // zweite Ziffer möglich: schon zeigen, auf sie oder die Eingabetaste warten
        emit wert(feld.first, feld.second, zahl);
        m_puffer = zahl;
        m_pufferFeld = feld;
    }
}

// --- Tanzmaske: Aufbau -------------------------------------------------------------

Tanzmaske::Tanzmaske(std::function<Daten()> daten, Papierstand &papier, QWidget *eltern)
    : QWidget(eltern)
    , m_daten(std::move(daten))
    , m_papier(papier)
{
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    m_leiste = new ZettelLeiste(this);
    m_leiste->setObjectName(QStringLiteral("tanzleiste"));
    l->addWidget(m_leiste);
    auto *kopf = new QHBoxLayout;
    m_richterName = new QLabel(this);
    m_richterName->setObjectName(QStringLiteral("zettelname"));
    kopf->addWidget(m_richterName);
    kopf->addStretch(1);
    m_voriger = knopf(QString(), this);
    m_naechster = knopf(QString(), this);
    for (QPushButton *k : {m_voriger, m_naechster}) {
        k->setFocusPolicy(Qt::TabFocus); // nach einem Klick bleibt die Tastatur in der Maske
        kopf->addWidget(k);
    }
    l->addLayout(kopf);
    baueSchnelleingabe();
    l->addWidget(m_schnellZeile);
    m_tabelle = new MaskenTabelle(this);
    m_tabelle->setAccessibleName(tr("Wertungen aller Wertungsrichter"));
    l->addWidget(m_tabelle, 1);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("hinweis"));
    m_stand->setWordWrap(true);
    l->addWidget(m_stand);

    connect(m_leiste, &ZettelLeiste::geklickt, this, &Tanzmaske::waehleTanz);
    connect(m_voriger, &QPushButton::clicked, this, [this] { blaettere(-1); });
    connect(m_naechster, &QPushButton::clicked, this, &Tanzmaske::naechster);
    verbindeTabelle();
}

void Tanzmaske::baueSchnelleingabe()
{
    m_schnellZeile = new QWidget(this);
    auto *sl = new QHBoxLayout(m_schnellZeile);
    sl->setContentsMargins(0, 0, 0, 0);
    auto *was = new QLabel(tr("Startnummern mit Kreuz"), m_schnellZeile);
    m_schnell = new QLineEdit(m_schnellZeile);
    m_schnell->setObjectName(QStringLiteral("schnelleingabe"));
    m_schnell->setValidator(new QIntValidator(1, 99999, m_schnell));
    m_schnell->setFixedWidth(90);
    m_schnell->setAccessibleName(was->text());
    m_schnell->installEventFilter(this);
    was->setBuddy(m_schnell);
    auto *wie = new QLabel(tr("Nummer und Eingabe: Kreuz setzen, nochmals: zurücknehmen · Eingabe im leeren Feld: Zettel übernehmen"), m_schnellZeile);
    wie->setObjectName(QStringLiteral("hinweis"));
    wie->setWordWrap(true); // sonst macht die Maske das Turnierfenster zu breit für 1280 Punkte
    sl->addWidget(was);
    sl->addWidget(m_schnell);
    sl->addWidget(wie, 1);
}

void Tanzmaske::verbindeTabelle()
{
    connect(m_tabelle, &MaskenTabelle::wert, this, &Tanzmaske::getippt);
    connect(m_tabelle, &MaskenTabelle::zuvielGetippt, this, [this] {
        if (std::exchange(m_zuviel, true) || zuvielText().isEmpty())
            return;
        m_gemeldet = false; // ein neuer Zweifel: die Meldung von vorher deckt ihn nicht
        m_meldung.clear();
    });
    connect(m_tabelle, &MaskenTabelle::letztesFeld, this, [this] {
        m_bisEnde = true;
        const Daten d = m_daten();
        if (d.r && art() == Art::Kreuze && kreuze(richter()) != d.r->zuQualifizieren)
            QApplication::beep(); // fertig getippt, stimmt aber nicht: schon vor der Eingabetaste zu hören
        zeigeStand();
    });
    connect(m_tabelle, &MaskenTabelle::uebernehmen, this, &Tanzmaske::uebernimm);
    connect(m_tabelle, &MaskenTabelle::blaettern, this, &Tanzmaske::blaettere);
    connect(m_tabelle, &MaskenTabelle::kennungGewaehlt, this, &Tanzmaske::waehleKennung);
    connect(m_tabelle, &MaskenTabelle::ungueltig, this, [this](int zahl) {
        QApplication::beep(); // der Blick ist auf dem Papier
        const Daten d = m_daten();
        if (d.r)
            melde(art() == Art::Plaetze
                      ? tr("Platz %1 gibt es in dieser Runde nicht, nur 1 bis %2.").arg(zahl).arg(d.r->startnummern.size())
                      : tr("Mehr als %1 Kreuze kann ein Wertungsrichter einem Paar in dieser Runde nicht geben.").arg(effektiveTaenze(*d.t, *d.r).size()));
    });
    connect(m_tabelle, &QTableWidget::currentCellChanged, this, [this](int, int spalte, int, int vorher) {
        if (m_fuellt)
            return;
        if (spalte != vorher && art() != Art::Plaetze) { // anderer Zettel
            m_geaendert = m_gemeldet = m_zuviel = m_bisEnde = false;
            m_meldung.clear();
        }
        zeigeStand();
    });
}

// Ein Wert aus der Tabelle
void Tanzmaske::getippt(int z, int s, int x)
{
    m_schnellGewaehlt = false;
    leereVeralteten();
    if (const Daten d = m_daten(); d.r && art() != Art::Plaetze) {
        const int id = effektiveWertungsrichter(*d.t, *d.r)[static_cast<std::size_t>(s)];
        if (!spalteFertig(s) || (art() != Art::Kreuze && !m_papier.zeilenEgal(*d.t, id, spaltenschluessel())))
            m_papier.zeileGetippt(*d.t, *d.r, id, spaltenschluessel());
    }
    eingabe(z, s, x);
}

MaskenTabelle::Art Tanzmaske::art() const
{
    const Daten d = m_daten();
    return d.r ? maskenart(*d.r) : Art::Plaetze;
}

int Tanzmaske::richter() const
{
    const Daten d = m_daten();
    const int n = d.r ? static_cast<int>(effektiveWertungsrichter(*d.t, *d.r).size()) : 0;
    return n == 0 ? 0 : std::clamp(m_tabelle->currentColumn(), 0, n - 1);
}

int Tanzmaske::kreuze(int spalte) const
{
    const Daten d = m_daten();
    return d.r ? Maskeninhalt(*d.v, *d.t, *d.r, m_tanz).kreuze(spalte) : 0;
}

bool Tanzmaske::spalteFertig(int spalte) const
{
    const Daten d = m_daten();
    return Maskeninhalt(*d.v, *d.t, *d.r, m_tanz).spalteFertig(spalte);
}

bool Tanzmaske::allesErfasst() const
{
    const Daten d = m_daten();
    if (!d.r)
        return false;
    const auto &ids = effektiveWertungsrichter(*d.t, *d.r);
    return !ids.empty() && std::all_of(ids.begin(), ids.end(), [&](int id) {
        return art() == Art::Summen ? summenzettelErfasst(*d.t, *d.r, id) : zettelErfasst(*d.t, *d.r, id);
    });
}

// --- Anzeigen ------------------------------------------------------------------------

void Tanzmaske::zeige()
{
    const Daten d = m_daten();
    if (!d.v || !d.t || !d.r)
        return;
    const Turnier &t = *d.t;
    const Runde &r = *d.r;
    if (m_turnier != t.id || m_runde != t.ablauf.runde) {
        m_turnier = t.id;
        m_runde = t.ablauf.runde;
        m_tanz = 0;
        m_striche.clear();
        m_meldung.clear();
        m_geaendert = m_gemeldet = m_zuviel = m_bisEnde = false;
        m_schnellGewaehlt = true;
    }
    m_fuellt = true;
    const int n = static_cast<int>(r.startnummern.size()), nw = static_cast<int>(effektiveWertungsrichter(t, r).size());
    m_tanz = std::clamp(m_tanz, 0, std::max(0, static_cast<int>(effektiveTaenze(t, r).size()) - 1));
    zeigeLeiste(t, r);
    ordneZeilen(t, r);
    const Maskeninhalt inhalt(*d.v, t, r, m_tanz);
    zeigeSpalten(d, inhalt);
    QStringList zeilen;
    for (int z = 0; z < n; ++z) {
        zeilen << QString::number(r.startnummern[static_cast<std::size_t>(starter(z))]) + (inhalt.ausgefallen(starter(z)) ? QStringLiteral(" (A)") : QString());
        fuelleZeile(z, nw, inhalt);
    }
    m_tabelle->setVerticalHeaderLabels(zeilen);
    for (int z = 0; z < n; ++z)
        if (const Starter *s = starterMitNummer(*d.v, t, r.startnummern[static_cast<std::size_t>(starter(z))]))
            m_tabelle->verticalHeaderItem(z)->setToolTip(paarName(*s));
    for (int w = 0; w < nw; ++w) {
        const Maskeninhalt::Spaltenstand stand = inhalt.spaltenstand(w);
        auto *k = m_tabelle->horizontalHeaderItem(w);
        k->setText(stand.text);
        if (stand.falsch)
            k->setForeground(farbe(Farbrolle::Fehler));
    }
    passeBreitenAn(nw);
    if (n > 0 && nw > 0 && (m_tabelle->currentRow() < 0 || m_tabelle->currentColumn() < 0 || m_tabelle->currentColumn() >= nw))
        m_tabelle->waehle(0, 0);
    m_fuellt = false;
    m_tabelle->updateGeometry(); // die Mindesthöhe hängt an Kopf und Zeilen
    zeigeStand();
}

void Tanzmaske::zeigeLeiste(const Turnier &t, const Runde &r)
{
    const auto &taenze = effektiveTaenze(t, r);
    QList<ZettelLeiste::Eintrag> leiste;
    for (int i = 0; i < static_cast<int>(taenze.size()); ++i)
        leiste << ZettelLeiste::Eintrag{i + 1, anzeigeTanz(taenze[static_cast<std::size_t>(i)]), QString(), tanzzustand(t, r, i)};
    m_leiste->setze(leiste, m_tanz + 1);
    m_leiste->setVisible(art() != Art::Summen);
    m_schnellZeile->setVisible(art() == Art::Kreuze);
}

void Tanzmaske::ordneZeilen(const Turnier &t, const Runde &r)
{
    const int gewaehlt = starter(m_tabelle->currentRow());
    m_folge = maskenfolge(t, r);
    if (art() != Art::Plaetze) // wer auf dem Papier fehlt, steht am Ende
        std::stable_partition(m_folge.begin(), m_folge.end(), [&](int st) { return !m_papier.ohneZeile(t, r, st); });
    if (const auto it = std::find(m_folge.begin(), m_folge.end(), gewaehlt); gewaehlt >= 0 && it != m_folge.end() && gewaehlt != starter(m_tabelle->currentRow())) // die Marke bleibt beim Paar
        m_tabelle->waehle(static_cast<int>(it - m_folge.begin()), m_tabelle->currentColumn());
}

void Tanzmaske::zeigeSpalten(const Daten &d, const Maskeninhalt &inhalt)
{
    const Runde &r = *d.r;
    const QStringList kopf = inhalt.spalten();
    const auto leute = richterDerRunde(*d.v, *d.t, r);
    const int n = static_cast<int>(r.startnummern.size()), nw = static_cast<int>(effektiveWertungsrichter(*d.t, r).size());
    m_tabelle->setzeKennungen(inhalt.kennungen());
    std::vector<bool> ohneZeile(static_cast<std::size_t>(n), false);
    for (int z = 0; z < n; ++z)
        ohneZeile[static_cast<std::size_t>(z)] = gesperrt(z);
    m_tabelle->setze(art(), art() == Art::Plaetze && r.maske == Eingabemaske::TanzOffen, inhalt.hoechstwert(), nw, ohneZeile);
    m_tabelle->setRowCount(n);
    m_tabelle->setColumnCount(static_cast<int>(kopf.size()));
    m_tabelle->setHorizontalHeaderLabels(kopf);
    for (int s = 0; s < m_tabelle->columnCount(); ++s)
        if (auto *k = m_tabelle->horizontalHeaderItem(s)) {
            k->setForeground(QBrush());
            k->setToolTip(s < nw ? kennungText(leute, s) + QLatin1Char(' ') + tz::richterName(leute, s) : QString());
        }
}

void Tanzmaske::fuelleZeile(int z, int nw, const Maskeninhalt &inhalt)
{
    const int st = starter(z), n = static_cast<int>(m_folge.size());
    const bool aus = inhalt.ausgefallen(st);
    for (int w = 0; w < nw; ++w) {
        const bool strich = std::find(m_striche.begin(), m_striche.end(), std::pair(st, w)) != m_striche.end();
        auto *i = zelle(inhalt.zelle(st, w, strich) + (aus ? QStringLiteral(" (A)") : QString()));
        if (aus) {
            i->setForeground(farbe(Farbrolle::Gedaempft));
            i->setBackground(palette().brush(QPalette::Window));
        }
        if (inhalt.doppelt(st, w))
            markiereDoppeltenPlatz(i);
        m_tabelle->setItem(z, w, i);
    }
    const QStringList rechnung = inhalt.rechnung(st);
    for (int c = 0; c < static_cast<int>(rechnung.size()); ++c) {
        auto *i = anzeige(rechnung[c]);
        if (inhalt.rechnen() && c < n)
            i->setForeground(farbe(Farbrolle::Gedaempft));
        if (inhalt.rechnen() && c == n) { // der Platz
            QFont fett = m_tabelle->font();
            fett.setBold(true);
            i->setFont(fett);
        }
        m_tabelle->setItem(z, nw + c, i);
    }
}

void Tanzmaske::passeBreitenAn(int nw)
{
    const QFontMetrics fm(m_tabelle->horizontalHeader()->font());
    for (int s = 0; s < m_tabelle->columnCount(); ++s) {
        int breite = s < nw ? kSpaltenbreite : 48;
        for (const QString &x : m_tabelle->horizontalHeaderItem(s)->text().split(QLatin1Char('\n')))
            breite = std::max(breite, fm.horizontalAdvance(x) + 18);
        m_tabelle->setColumnWidth(s, breite);
    }
}

bool Tanzmaske::gesperrt(int zeile) const
{
    const Daten d = m_daten();
    const int st = starter(zeile);
    if (!d.r || st < 0)
        return false;
    return art() == Art::Plaetze ? feldDurchAusfall(*d.r, m_tanz, st) : m_papier.ohneZeile(*d.t, *d.r, st);
}

QString Tanzmaske::nichtDa() const
{
    const Daten d = m_daten();
    const auto &ids = effektiveWertungsrichter(*d.t, *d.r);
    const int sp = richter();
    if (sp >= static_cast<int>(ids.size()))
        return {};
    const int id = ids[static_cast<std::size_t>(sp)];
    QStringList l;
    if (art() == Art::Summen) {
        for (const Rundenausfall &a : d.r->ausfaelle)
            if (a.art != Ausfallart::Disqualifikation && a.abTanz <= 0 && zettelsumme(*d.r, id, a.startnummer) > 0)
                l << QString::number(a.startnummer);
    } else if (art() == Art::Kreuze) {
        for (const Ausfallkreuz &x : ausfallkreuze(*d.t, *d.r, id, true))
            if (x.tanz == m_tanz)
                l << QString::number(d.r->startnummern[static_cast<std::size_t>(x.starter)]);
    }
    return l.isEmpty() ? QString() : tr("Kreuz bei Nr. %1, tanzt in dieser Runde nicht. Es zählt im Ergebnis nicht.").arg(l.join(QStringLiteral(", ")));
}

QString Tanzmaske::zuvielText() const
{
    const Daten d = m_daten();
    QStringList ohne;
    for (int nr : m_papier.ohneZeile(*d.t, *d.r))
        ohne << QString::number(nr);
    if (!m_zuviel || (ohne.isEmpty() && art() != Art::Summen)) // Kreuze verrutschen dabei nur mit übersprungener Zeile
        return {};
    return ohne.isEmpty() ? tr("Eine Taste zu viel. Bitte mit dem Zettel vergleichen.")
                          : tr("Eine Taste zu viel. Steht Nr. %1 auf diesem Zettel? F8 fragt neu.").arg(ohne.join(QStringLiteral(", ")));
}

QString Tanzmaske::endeOffen() const
{
    const Daten d = m_daten();
    const auto &ids = effektiveWertungsrichter(*d.t, *d.r);
    const int sp = richter();
    if (art() == Art::Plaetze || sp >= static_cast<int>(ids.size()) || m_papier.zeilenEgal(*d.t, ids[static_cast<std::size_t>(sp)], spaltenschluessel()))
        return {};
    QStringList l;
    for (int nr : Zettelausdrucke::hier().verschieden(*d.t, *d.r))
        l << QString::number(nr);
    if (l.isEmpty())
        return {};
    int z = m_tabelle->rowCount() - 1;
    while (z > 0 && gesperrt(z)) // stehen am Ende
        --z;
    const auto st = static_cast<std::size_t>(std::max(0, starter(z)));
    const int nr = d.r->startnummern[st];
    const bool kreuz = art() == Art::Summen ? zettelsumme(*d.r, ids[static_cast<std::size_t>(sp)], nr) > 0
                                            : d.r->wertungen[static_cast<std::size_t>(m_tanz)][st][static_cast<std::size_t>(sp)] != 0;
    if (m_bisEnde || kreuz) { // ein Kreuz im letzten Feld: so weit ist getippt, auch vor einer neuen Antwort
        // Hat das Papier eine Zeile mehr als die Maske, endet es nach dem letzten Kreuz oder mit einem vollen Blatt auch im
        // letzten Feld. Die Tasten sind dieselben wie beim kürzeren Zettel: nachsehen lassen.
        if (!(kreuz || (z + 1) % zettelFelder == 0) || !Zettelausdrucke::hier().zeileFehlt(*d.t, *d.r, m_papier))
            return {};
        return tr("Steht Nr. %1 auf dem Papier in der zuletzt getippten Zeile? Es gibt Zettel mit und ohne Nr. %2, F8 fragt neu.").arg(nr).arg(l.join(QStringLiteral(", ")));
    }
    return tr("Nicht bis zum letzten Feld getippt. Es gibt Zettel mit und ohne Nr. %1, F8 fragt neu.").arg(l.join(QStringLiteral(", ")));
}

int Tanzmaske::spaltenschluessel() const { return art() == Art::Summen ? Papierstand::kSummen : m_tanz; }

bool Tanzmaske::veraltet() const
{
    const Daten d = m_daten();
    const auto &ids = effektiveWertungsrichter(*d.t, *d.r);
    const int sp = richter();
    if (art() == Art::Plaetze || sp >= static_cast<int>(ids.size()))
        return false;
    const int id = ids[static_cast<std::size_t>(sp)];
    bool belegt = false;
    if (!spalteFertig(sp)) {
        belegt = art() == Art::Kreuze && kreuze(sp) > 0;
        for (int nr : d.r->startnummern)
            belegt = belegt || (art() == Art::Summen && zettelsumme(*d.r, id, nr) >= 0);
    }
    return m_papier.veraltet(*d.t, *d.r, id, spaltenschluessel(), belegt);
}

void Tanzmaske::leereVeralteten()
{
    const Daten d = m_daten();
    if (!d.r || m_papier.frage(*d.t, *d.r) > 0 || !veraltet())
        return;
    const int sp = richter(), id = effektiveWertungsrichter(*d.t, *d.r)[static_cast<std::size_t>(sp)];
    std::erase_if(m_striche, [sp](const auto &x) { return x.second == sp; });
    for (int st = 0; st < static_cast<int>(d.r->startnummern.size()); ++st) {
        if (art() == Art::Summen && zettelsumme(*d.r, id, d.r->startnummern[static_cast<std::size_t>(st)]) >= 0)
            emit summeEingegeben(st, sp, -1);
        else if (art() == Art::Kreuze && d.r->wertungen[static_cast<std::size_t>(m_tanz)][static_cast<std::size_t>(st)][static_cast<std::size_t>(sp)] != 0)
            emit wertEingegeben(st, m_tanz, sp, 0);
    }
}

void Tanzmaske::papierGeaendert()
{
    zeige();
    const Daten d = m_daten();
    if (!d.r || art() == Art::Plaetze || m_papier.frage(*d.t, *d.r) > 0)
        return;
    const auto &ids = effektiveWertungsrichter(*d.t, *d.r);
    if (ids.empty())
        return;
    const bool alt = veraltet();
    if (window()->focusWidget() == m_tabelle)
        m_schnellGewaehlt = false; // beantwortet in der Tabelle: dort geht es weiter
    m_gemeldet = m_zuviel = m_bisEnde = false;
    m_meldung.clear();
    if (alt)
        m_striche.clear();
    if (alt || !m_papier.getippt(*d.t, ids[static_cast<std::size_t>(richter())], spaltenschluessel()) || gesperrt(m_tabelle->currentRow())) {
        zeige();
        aufAnfang();
    }
    if (alt)
        melde(tr("Diesen Zettel bitte von vorn abtippen."));
    else if (const int st = starter(m_tabelle->currentRow()); st >= 0 && !spalteFertig(richter()) && !m_tabelle->voll())
        melde(tr("Weiter bei Nr. %1").arg(d.r->startnummern[static_cast<std::size_t>(st)]), false);
    else
        zeigeStand();
}

void Tanzmaske::zeigeStand()
{
    const Daten d = m_daten();
    if (!d.v || !d.t || !d.r || effektiveWertungsrichter(*d.t, *d.r).empty())
        return;
    const int sp = richter();
    m_richterName->setText(zettelname(d));
    const Maskeninhalt inhalt(*d.v, *d.t, *d.r, m_tanz);
    m_voriger->setText(inhalt.voriger(sp));
    m_naechster->setText(inhalt.naechster(sp));
    m_voriger->setEnabled(inhalt.hatVorigen(sp));
    const bool zweifel = !zuvielText().isEmpty() || !endeOffen().isEmpty() || veraltet();
    const Maskeninhalt::Stand stand = inhalt.stand(sp, nichtDa(), zweifel, m_geaendert);
    m_tabelle->setzeUeberallUebernehmen(stand.stimmt);
    if (m_meldung.isEmpty())
        setzeStand(stand.text, stand.text.startsWith(QStringLiteral("⚠")));
    else
        setzeStand(m_meldung, m_warnung);
}

// Wessen Zettel gerade dran ist; bei offener Wertung das Paar
QString Tanzmaske::zettelname(const Daten &d) const
{
    if (art() != Art::Plaetze || d.r->maske != Eingabemaske::TanzOffen) {
        const auto leute = richterDerRunde(*d.v, *d.t, *d.r);
        return (kennungText(leute, richter()) + QLatin1Char(' ') + tz::richterName(leute, richter())).trimmed();
    }
    const int st = starter(m_tabelle->currentRow());
    const int nr = st >= 0 ? d.r->startnummern[static_cast<std::size_t>(st)] : 0;
    const Starter *s = st >= 0 ? starterMitNummer(*d.v, *d.t, nr) : nullptr;
    return tr("Nr. %1 %2").arg(nr).arg(s ? paarName(*s) : QString()).trimmed();
}

void Tanzmaske::setzeStand(const QString &text, bool warnung)
{
    m_stand->setText(text);
    const QString name = warnung ? QStringLiteral("warnung") : QStringLiteral("hinweis"); // Farben im Stylesheet des Hauptfensters
    if (m_stand->objectName() == name)
        return;
    m_stand->setObjectName(name);
    m_stand->style()->unpolish(m_stand);
    m_stand->style()->polish(m_stand);
}

void Tanzmaske::melde(const QString &text, bool warnung)
{
    m_meldung = text;
    m_warnung = warnung;
    setzeStand(text, warnung);
}

// --- Bedienen --------------------------------------------------------------------------

std::pair<int, int> Tanzmaske::offenesFeld(bool papierfolge) const
{
    const Daten d = m_daten();
    const int n = m_tabelle->rowCount(), nw = d.r ? static_cast<int>(effektiveWertungsrichter(*d.t, *d.r).size()) : 0;
    if (art() == Art::Summen)
        return richter() < nw ? offeneSumme(papierfolge) : std::pair(-1, -1);
    const bool quer = d.r && d.r->maske == Eingabemaske::TanzOffen;
    auto offen = [&](int z, int s) {
        return !feldDurchAusfall(*d.r, m_tanz, starter(z)) && m_tabelle->item(z, s) && m_tabelle->item(z, s)->text().isEmpty();
    };
    for (int a = 0; a < (quer ? n : nw); ++a)
        for (int b = 0; b < (quer ? nw : n); ++b)
            if (const auto [z, s] = quer ? std::pair(a, b) : std::pair(b, a); offen(z, s))
                return {z, s};
    return {-1, -1};
}

std::pair<int, int> Tanzmaske::offeneSumme(bool papierfolge) const
{
    const Daten d = m_daten();
    const int id = effektiveWertungsrichter(*d.t, *d.r)[static_cast<std::size_t>(richter())];
    // Ein nicht angetretenes Paar auf dem Papier hat dort eine Zeile wie jedes andere; fehlen darf seine Summe trotzdem.
    const auto offen = [&](int z) {
        return zettelsumme(*d.r, id, d.r->startnummern[static_cast<std::size_t>(starter(z))]) < 0
               && !(papierfolge && !spalteFertig(richter()) ? gesperrt(z) : feldDurchAusfall(*d.r, 0, starter(z)));
    };
    for (int z = 0; z < m_tabelle->rowCount(); ++z)
        if (offen(z))
            return {z, richter()};
    return {-1, -1};
}

void Tanzmaske::aufAnfang()
{
    if (m_tabelle->rowCount() == 0)
        return;
    std::pair ziel(0, richter());
    while (ziel.first + 1 < m_tabelle->rowCount() && gesperrt(ziel.first))
        ++ziel.first;
    if (art() != Art::Kreuze) {
        if (const auto x = offenesFeld(true); x.first >= 0 && !(art() == Art::Summen && veraltet())) // sonst von vorn
            ziel = x;
        else if (art() == Art::Plaetze)
            ziel = {0, 0};
    }
    m_tabelle->waehle(ziel.first, ziel.second);
    m_schnell->clear();
    m_gewechselt.start();
    nimmFokus();
}

void Tanzmaske::nimmFokus()
{
    if (isVisible())
        art() == Art::Kreuze && m_schnellGewaehlt ? m_schnell->setFocus() : m_tabelle->setFocus();
}

void Tanzmaske::beginne()
{
    const Daten d = m_daten();
    if (!d.r)
        return;
    m_schnellGewaehlt = true;
    const int nw = static_cast<int>(effektiveWertungsrichter(*d.t, *d.r).size());
    const bool quer = art() == Art::Plaetze && d.r->maske == Eingabemaske::TanzOffen; // Zeile für Zeile, kein einzelner Zettel
    const auto [tanz, angefangen] = maskenanfang(*d.t, *d.r);
    waehleTanz(tanz);
    if (angefangen >= 0 && !quer) {
        waehleRichter(angefangen);
        if (art() == Art::Kreuze)
            setzeHinterLetztesKreuz();
        else if (const int st = starter(m_tabelle->currentRow()); st >= 0 && m_tabelle->currentItem() && m_tabelle->currentItem()->text().isEmpty() && !veraltet())
            melde(tr("Angefangener Zettel, weiter bei Nr. %1").arg(d.r->startnummern[static_cast<std::size_t>(st)]), false);
        return;
    }
    if (art() != Art::Plaetze)
        waehleErstenOffenen(nw);
}

void Tanzmaske::waehleErstenOffenen(int nw)
{
    for (int w = 0; w < nw; ++w)
        if (!spalteFertig(w)) {
            waehleRichter(w);
            if (art() == Art::Kreuze)
                setzeHinterLetztesKreuz();
            return;
        }
}

// Angefangener Kreuzzettel, wie ZettelTabelle::setzeAnfang: Leere Felder sind von „kein Kreuz“ nicht zu unterscheiden.
void Tanzmaske::setzeHinterLetztesKreuz()
{
    const Daten d = m_daten();
    const int sp = richter();
    int n = m_tabelle->rowCount();
    while (n > 1 && gesperrt(n - 1)) // stehen am Ende
        --n;
    if (!d.r || m_tanz >= static_cast<int>(d.r->wertungen.size()))
        return;
    if (m_papier.frage(*d.t, *d.r) == 0 && veraltet()) {
        melde(tr("Diesen Zettel bitte von vorn abtippen."));
        return;
    }
    const auto &tanz = d.r->wertungen[static_cast<std::size_t>(m_tanz)];
    for (int z = n; z-- > 0;) {
        const auto &zeile = tanz[static_cast<std::size_t>(starter(z))];
        if (sp >= static_cast<int>(zeile.size()) || zeile[static_cast<std::size_t>(sp)] == 0)
            continue;
        const int ziel = std::min(z + 1, n - 1);
        m_tabelle->waehle(ziel, sp);
        if (z + 1 == n) {
            m_tabelle->setzeVoll();
        }
        melde(z + 1 < n ? tr("Angefangener Zettel, weiter bei Nr. %1").arg(d.r->startnummern[static_cast<std::size_t>(starter(ziel))])
                        : tr("Zettel ausgefüllt · Eingabe übernimmt"),
              false);
        return;
    }
}

void Tanzmaske::waehleTanz(int tanz)
{
    m_tanz = tanz;
    m_striche.clear();
    m_geaendert = m_gemeldet = m_zuviel = m_bisEnde = false;
    m_meldung.clear();
    m_fuellt = true;
    m_tabelle->waehle(0, 0);
    m_fuellt = false;
    zeige();
    aufAnfang();
}

void Tanzmaske::waehleRichter(int spalte)
{
    m_geaendert = m_gemeldet = m_zuviel = m_bisEnde = false;
    m_meldung.clear();
    m_tabelle->waehle(0, spalte);
    aufAnfang();
    if (art() == Art::Plaetze) { // aufAnfang nimmt das erste offene Feld des Tanzes, gewählt ist aber dieser Wertungsrichter
        int ziel = -1;
        for (int z = 0; z < m_tabelle->rowCount(); ++z) {
            if (gesperrt(z))
                continue;
            if (ziel < 0)
                ziel = z;
            if (const auto *i = m_tabelle->item(z, spalte); i && i->text().isEmpty()) {
                ziel = z;
                break;
            }
        }
        m_tabelle->waehle(std::max(0, ziel), spalte);
    }
    zeigeStand();
}

void Tanzmaske::waehleKennung(QChar kennung)
{
    const Daten d = m_daten();
    const auto leute = richterDerRunde(*d.v, *d.t, *d.r);
    const int n = static_cast<int>(leute.size());
    for (int i = 1; i <= n; ++i) { // mehrere mit demselben Buchstaben: der nächste
        const int w = (richter() + i) % n;
        if (kennungText(leute, w).startsWith(kennung, Qt::CaseInsensitive)) {
            if (w != richter())
                waehleRichter(w);
            return;
        }
    }
    QApplication::beep();
}

void Tanzmaske::blaettere(int richtung)
{
    const Daten d = m_daten();
    if (!d.r)
        return;
    const int nw = static_cast<int>(effektiveWertungsrichter(*d.t, *d.r).size()), nt = static_cast<int>(effektiveTaenze(*d.t, *d.r).size());
    const Art was = art();
    const int spalte = richter() + richtung, tanz = m_tanz + richtung;
    if (was != Art::Plaetze && spalte >= 0 && spalte < nw) {
        waehleRichter(spalte);
    } else if (was != Art::Summen && tanz >= 0 && tanz < nt) {
        waehleTanz(tanz);
        if (was == Art::Kreuze && richtung < 0)
            waehleRichter(nw - 1);
    } else {
        QApplication::beep(); // Ende des Stapels: Zettel und Feld bleiben
    }
}

void Tanzmaske::naechster()
{
    const Daten d = m_daten();
    if (!d.r)
        return;
    const int nt = static_cast<int>(effektiveTaenze(*d.t, *d.r).size()), nw = static_cast<int>(effektiveWertungsrichter(*d.t, *d.r).size());
    const Art was = art();
    const bool ende = (was == Art::Plaetze || richter() + 1 >= nw) && (was == Art::Summen || m_tanz + 1 >= nt);
    m_gewechselt.invalidate(); // ein Klick ist kein doppelter Tastendruck
    // Getippt: wie die Eingabetaste prüfen und übernehmen; der zweite Klick übernimmt eine gemeldete Abweichung.
    if (ende || (was == Art::Kreuze && kreuze(richter()) > 0 && (m_geaendert || !spalteFertig(richter()))))
        uebernimm(m_gemeldet);
    else
        blaettere(1);
}

void Tanzmaske::eingabe(int zeile, int spalte, int x)
{
    const int st = starter(zeile);
    if (st < 0)
        return;
    m_gewechselt.invalidate();
    m_geaendert = true;
    m_zuviel = false;
    m_meldung.clear();
    const Art was = art();
    if (was == Art::Kreuze) {
        std::erase(m_striche, std::pair(st, spalte));
        if (x == 0)
            m_striche.push_back({st, spalte});
        emit wertEingegeben(st, m_tanz, spalte, x == 1 ? 1 : 0);
        // Übernommen wird, was auf dem Papier steht; meist ist aber eine Zeile verrutscht.
        if (const Daten d = m_daten(); x == 1 && d.r && feldDurchAusfall(*d.r, m_tanz, st)) {
            QApplication::beep();
            melde(tr("Nr. %1 tanzt hier nicht. Das Kreuz zählt im Ergebnis nicht.").arg(d.r->startnummern[static_cast<std::size_t>(st)]));
        }
    } else if (was == Art::Plaetze) {
        emit wertEingegeben(st, m_tanz, spalte, x == MaskenTabelle::kLeer ? 0 : x);
        // Zettel voll und ein Platz doppelt: sofort hörbar, der Blick ist auf dem Papier.
        const Daten d = m_daten();
        const auto &ids = effektiveWertungsrichter(*d.t, *d.r);
        if (spalte < static_cast<int>(ids.size())
            && tanzzettelzustand(*d.t, *d.r, ids[static_cast<std::size_t>(spalte)], m_tanz) == Zettelzustand::Fehlerhaft)
            QApplication::beep();
    } else {
        emit summeEingegeben(st, spalte, x == MaskenTabelle::kLeer ? -1 : x);
        if (const Daten d = m_daten(); x > 0 && d.r && feldDurchAusfall(*d.r, 0, st)) {
            QApplication::beep();
            melde(tr("Nr. %1 tanzt hier nicht. Das Kreuz zählt im Ergebnis nicht.").arg(d.r->startnummern[static_cast<std::size_t>(st)]));
        }
    }
}

void Tanzmaske::nummer(int startnummer)
{
    const Daten d = m_daten();
    m_schnell->clear();
    for (int z = 0; d.r && z < static_cast<int>(m_folge.size()); ++z) {
        const int st = starter(z), sp = richter();
        if (d.r->startnummern[static_cast<std::size_t>(st)] != startnummer)
            continue;
        leereVeralteten(); // auch diese Kreuze kämen aus falschen Zeilen
        const int id = effektiveWertungsrichter(*d.t, *d.r)[static_cast<std::size_t>(sp)];
        if (!spalteFertig(sp))
            m_papier.nummerGetippt(*d.t, id, m_tanz, kreuze(sp) == 0 && std::none_of(m_striche.begin(), m_striche.end(), [sp](const auto &x) { return x.second == sp; }));
        const bool an = d.r->wertungen[static_cast<std::size_t>(m_tanz)][static_cast<std::size_t>(st)][static_cast<std::size_t>(sp)] != 0;
        m_tabelle->waehle(z, sp); // zeigt, welches Paar gemeint war
        eingabe(z, sp, an ? MaskenTabelle::kLeer : 1);
        return;
    }
    QApplication::beep();
    melde(tr("Nr. %1 tanzt in dieser Runde nicht. Es ist nichts eingetragen.").arg(startnummer));
}

void Tanzmaske::uebernimm(bool trotzdem)
{
    if (m_gewechselt.isValid() && m_gewechselt.elapsed() < kZettelsperre) {
        QApplication::beep();
        return; // zweimal gedrückt: gilt nicht schon dem neuen Zettel
    }
    const Daten d = m_daten();
    if (!d.r)
        return;
    if (effektiveWertungsrichter(*d.t, *d.r).empty())
        return;
    const int sp = richter();
    bool gilt = trotzdem; // bei Plätzen: was fehlt, bleibt in der Tanzleiste sichtbar
    if (art() == Art::Kreuze)
        gilt = uebernimmKreuze(trotzdem);
    else if (art() == Art::Summen)
        gilt = uebernimmSummen(trotzdem);
    else if (!trotzdem)
        gilt = tanzVollstaendig();
    if (gilt)
        weiterNach(sp);
}

void Tanzmaske::halt(const QString &text)
{
    QApplication::beep();
    melde(text);
}

// Eine Abweichung gilt erst, wenn sie gemeldet ist und mit Strg bestätigt wird.
bool Tanzmaske::bestaetigt(bool trotzdem, const QString &text)
{
    if (trotzdem && m_gemeldet)
        return true;
    m_gemeldet = true;
    halt(text);
    return false;
}

// Ohne Antwort ist offen, in welcher Zeile getippt wurde.
bool Tanzmaske::ungeklaert(const Turnier &t, const Runde &r, int id)
{
    const int nr = m_papier.zeilenEgal(t, id, spaltenschluessel()) ? 0 : m_papier.frage(t, r);
    if (nr > 0)
        halt(tr("Erst beantworten: Steht Nr. %1 auf dem gedruckten Zettel? J = ja, N = nein").arg(nr));
    return nr > 0;
}

// Was sonst am Zettel fraglich ist; leer = nichts
QString Tanzmaske::zweifelAmZettel() const
{
    for (const QString &x : {nichtDa(), zuvielText()})
        if (!x.isEmpty())
            return x;
    return endeOffen();
}

bool Tanzmaske::uebernimmKreuze(bool trotzdem)
{
    const Daten d = m_daten();
    const int sp = richter(), id = effektiveWertungsrichter(*d.t, *d.r)[static_cast<std::size_t>(sp)];
    if (spalteFertig(sp) && !m_geaendert)
        return true;
    const QString ende = endeOffen(), dennoch = tr(" Steht es so auf dem Papier, übernimmt %1Eingabe den Zettel.").arg(strgPlus());
    const int k = kreuze(sp), soll = d.r->zuQualifizieren;
    if (k == 0 && soll > 0) { // nie als abgegeben vermerken: der Zettel fehlt noch
        halt(tr("Auf diesem Zettel ist noch kein Kreuz eingetragen. Bild ab geht zum nächsten Zettel."));
        return false;
    }
    if (ungeklaert(*d.t, *d.r, id))
        return false;
    if (veraltet() && !bestaetigt(trotzdem, tr("⚠ Noch nicht übernommen: %1").arg(tr("Diesen Zettel bitte von vorn abtippen.")) + dennoch))
        return false;
    if (k != soll
        && !bestaetigt(trotzdem, tr("⚠ Noch nicht übernommen: %1 Kreuze statt %2.").arg(k).arg(soll) + (ende.isEmpty() ? QString() : QLatin1Char(' ') + ende) + dennoch))
        return false;
    // Die Zahl stimmt, aber ein Kreuz steht bei einem Paar, das gar nicht angetreten ist. Fällt ein Paar erst später aus,
    // hat der Wertungsrichter richtig gekreuzt.
    if (const QString zweifel = zweifelAmZettel(); !zweifel.isEmpty() && !bestaetigt(trotzdem, tr("⚠ Noch nicht übernommen: %1").arg(zweifel) + dennoch))
        return false;
    emit zettelUebernommen(id, m_tanz);
    return spalteFertig(sp); // sonst nur Ansicht
}

bool Tanzmaske::uebernimmSummen(bool trotzdem)
{
    const Daten d = m_daten();
    const Turnier &t = *d.t;
    const Runde &r = *d.r;
    const int sp = richter(), id = effektiveWertungsrichter(t, r)[static_cast<std::size_t>(sp)], nt = static_cast<int>(effektiveTaenze(t, r).size());
    const QString ende = endeOffen(), dennoch = tr(" Steht es so auf dem Papier, übernimmt %1Eingabe den Zettel.").arg(strgPlus());
    int summe = 0;
    for (int nr : r.startnummern)
        summe += std::max(0, zettelsumme(r, id, nr));
    if (const auto x = offenesFeld(); x.first >= 0) {
        m_tabelle->waehle(x.first, x.second);
        halt(tr("Dieser Zettel ist noch nicht vollständig."));
        return false;
    }
    if (ungeklaert(t, r, id))
        return false;
    const QString zweifel = veraltet() ? tr("Diesen Zettel bitte von vorn abtippen.") : zweifelAmZettel();
    if (!zweifel.isEmpty() && !bestaetigt(trotzdem, tr("⚠ Noch nicht übernommen: %1").arg(zweifel) + dennoch))
        return false;
    const int soll = r.zuQualifizieren * nt;
    if ((r.ausfaelle.empty() ? summe != soll : summe > soll) && !(trotzdem && m_gemeldet)) {
        m_tabelle->waehle(0, sp);
        return bestaetigt(false, tr("⚠ Zusammen %1 Kreuze statt %2 (%3 Tänze × %4). Bitte nachsehen.").arg(summe).arg(soll).arg(nt).arg(r.zuQualifizieren)
                                     + (ende.isEmpty() ? QString() : QLatin1Char(' ') + ende) + dennoch);
    }
    emit zettelUebernommen(id, -1);
    if (!spalteFertig(sp))
        return false; // nur Ansicht
    m_papier.uebernommen(t, id, Papierstand::kSummen);
    return true;
}

// Plätze: Sonst geht es zum ersten Feld, das fehlt oder nicht stimmt.
bool Tanzmaske::tanzVollstaendig()
{
    const Daten d = m_daten();
    const Turnier &t = *d.t;
    const Runde &r = *d.r;
    const auto &ids = effektiveWertungsrichter(t, r);
    if (const auto x = offenesFeld(); x.first >= 0) {
        m_tabelle->waehle(x.first, x.second);
        halt(tr("Dieser Tanz ist noch nicht vollständig."));
        return false;
    }
    if (tanzzustand(t, r, m_tanz) == Zettelzustand::Fehlerhaft) {
        for (std::size_t w = 0; w < ids.size(); ++w)
            if (tanzzettelzustand(t, r, ids[w], m_tanz) == Zettelzustand::Fehlerhaft) {
                m_tabelle->waehle(0, static_cast<int>(w));
                break;
            }
        QApplication::beep();
        zeigeStand(); // nennt den doppelten und den fehlenden Platz
        return false;
    }
    return true;
}

void Tanzmaske::weiterNach(int spalte)
{
    const Daten d = m_daten();
    const Art was = art();
    const int nw = static_cast<int>(effektiveWertungsrichter(*d.t, *d.r).size()), nt = static_cast<int>(effektiveTaenze(*d.t, *d.r).size());
    if (was != Art::Plaetze)
        for (int i = 1; i < nw; ++i)
            if (const int w = (spalte + i) % nw; !spalteFertig(w)) {
                waehleRichter(w);
                return;
            }
    if (was != Art::Summen)
        for (int i = 1; i < nt; ++i) {
            const int tanz = (m_tanz + i) % nt;
            const Zettelzustand z = tanzzustand(*d.t, *d.r, tanz);
            if (z != Zettelzustand::Offen && z != Zettelzustand::Fehlerhaft)
                continue;
            waehleTanz(tanz);
            if (was == Art::Kreuze)
                for (int w = 0; w < nw; ++w)
                    if (!spalteFertig(w)) {
                        waehleRichter(w);
                        break;
                    }
            return;
        }
    if (allesErfasst())
        emit fertig();
    else
        QApplication::beep(); // nur dieser Tanz ist noch offen
}

bool Tanzmaske::eventFilter(QObject *o, QEvent *e)
{
    if (o != m_schnell)
        return QWidget::eventFilter(o, e);
    if (e->type() == QEvent::FocusIn)
        m_schnellGewaehlt = true;
    if (e->type() != QEvent::KeyPress && e->type() != QEvent::ShortcutOverride)
        return false;
    auto *k = static_cast<QKeyEvent *>(e);
    if (k->modifiers() == Qt::AltModifier && k->key() >= Qt::Key_A && k->key() <= Qt::Key_Z) {
        if (e->type() == QEvent::ShortcutOverride)
            e->accept();
        else
            waehleKennung(QChar(k->key()));
        return true;
    }
    if (e->type() == QEvent::ShortcutOverride)
        return false;
    return schnelltaste(k);
}

bool Tanzmaske::schnelltaste(QKeyEvent *k)
{
    if (istEingabe(k)) {
        if (k->isAutoRepeat())
            return true;
        if (const int nr = m_schnell->text().toInt(); nr > 0)
            nummer(nr);
        else
            uebernimm(k->modifiers() & Qt::ControlModifier);
        return true;
    }
    if (k->key() == Qt::Key_PageDown || k->key() == Qt::Key_PageUp) {
        blaettere(k->key() == Qt::Key_PageDown ? 1 : -1);
        return true;
    }
    // Kreuz- und Strichtasten im leeren Feld: Zeile für Zeile in der Tabelle weiter.
    const bool feldtaste = (istKreuztaste(k) || istStrichtaste(k)) && !k->text().at(0).isDigit();
    if (m_schnell->text().isEmpty() && (feldtaste || k->key() == Qt::Key_Down)) {
        m_tabelle->setFocus();
        if (feldtaste)
            QApplication::sendEvent(m_tabelle, k);
        return true;
    }
    return false;
}

} // namespace tz
