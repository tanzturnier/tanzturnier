#include "ablaufseite.h"

#include "zettelausdrucke.h"

#include "tabellenaufbau.h"
#include "digiseite.h"
#include "app/expertenmodus.h"
#include "app/liveexport.h"

#include "anzeigenamen.h"
#include "gestaltung.h"
#include "sprache.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "ablaufplanansicht.h"
#include "aufstellungsdialog.h"
#include "entscheidungsdialog.h"
#include "hoffnungsrundedialog.h"
#include "esvlizenzen.h"
#include "esv/esvimport.h"
#include "personalplanseite.h"
#include "starterbezeichnung.h"

#include "flaggen.h"
#include "druckdialog.h"
#include "druckoptionen.h"
#include "runden.h"
#include "stichrundendialog.h"
#include "ajsdialog.h"
#include "app/paarsperre.h"
#include "kern/paarsperre.h"
#include "kern/qsatz.h"
#include "kern/satz.h"
#include "kern/testmodus.h"
#include "kern/equality.h"
#include "kern/engine.h"
#include "kern/ajs.h"

#include "kern/annahmen.h"
#include "kern/aufstellung.h"
#include "kern/trickbegrenzung.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/checkin.h"
#include "kern/nachtrag.h"
#include "kern/stammdaten.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"
#include "kern/sonderfaelle.h"
#include "kern/startbuch.h"
#include "kern/startbuchpunkte.h"
#include "kern/partnerlosung.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"
#include "server/webserver.h"
#include "wdsf/wdsfimport.h"
#include "chairfreigabe.h"
#include "radsperre.h"
#include "systemmeldung.h"
#include "checkin.h"
#include "tanzmaske.h"
#include "kern/eingabemaske.h"
#include "zettelleiste.h"

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QToolTip>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QStandardItemModel>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeySequence>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QRegularExpression>
#include <QRadioButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QPointer>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>
#include <map>
#include <ranges>
#include <set>
#include <optional>
#include <tuple>
#include <utility>

namespace tz {

const char *ausfallName(Ausfallart a)
{
    static const char *arten[] = {"nicht angetreten", "Aufgabe", "Verletzung", "Disqualifikation"};
    return arten[static_cast<int>(a)];
}

namespace {
// Objektname der Knöpfe in der Spalte „Unterlagen“.
QString unterlagenknopf(Vorschauweg weg)
{
    return weg == Vorschauweg::Drucken ? QStringLiteral("unterlageDrucken") : QStringLiteral("unterlageVorschau");
}

QString qs(const std::string &s) { return QString::fromStdString(s); }

const QString kKreuzZeichen = QStringLiteral("✕");

QTableWidgetItem *fest(const QString &text, Qt::Alignment a = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(a);
    return i;
}

QString zulaessigkeitText(Zulaessigkeit z)
{
    switch (z) {
    case Zulaessigkeit::Pflicht: return QObject::tr("vorgeschrieben");
    case Zulaessigkeit::Zulaessig: return QObject::tr("zulässig");
    case Zulaessigkeit::Turnierleitung: return QObject::tr("Turnierleiter entscheidet");
    case Zulaessigkeit::Unzulaessig: return QObject::tr("nicht zulässig");
    }
    return {};
}

QString anwesenheitText(Anwesenheit a)
{
    switch (a) {
    case Anwesenheit::Offen: return QObject::tr("offen");
    case Anwesenheit::Anwesend: return QObject::tr("anwesend");
    case Anwesenheit::FehltEntschuldigt: return QObject::tr("fehlt entschuldigt");
    case Anwesenheit::FehltUnentschuldigt: return QObject::tr("fehlt unentschuldigt");
    }
    return {};
}

// Ruft `tun`, wenn sich die Breite des beobachteten Elements ändert.
class Breitenwache final : public QObject {
public:
    Breitenwache(std::function<void()> tun, QObject *eltern) : QObject(eltern), m_tun(std::move(tun)) {}

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::Resize && static_cast<QResizeEvent *>(e)->oldSize().width() != static_cast<QResizeEvent *>(e)->size().width())
            m_tun();
        return false;
    }

private:
    std::function<void()> m_tun;
};

// Gehaltene Eingabetaste löst einen Knopf nicht mehrfach aus.
class Wiederholsperre final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        return e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->isAutoRepeat();
    }
};

constexpr int kZettelsperre = 400; // ms, so lange gilt ein zweiter Druck auf Eingabe nicht dem nächsten Zettel
constexpr int kSchrittsperre = 500; // ms, so lange gilt ein zweiter Druck auf „Weiter“ als versehentlich

// Unterlagen-Einträge: Liste (mit Runde) oder Sonderfälle.
enum Sonder { kStartnummern = 1000, kUrkunden = 1001, kPaket = 1002, kRundenpaket = 1003 };
constexpr int kAktuellerSchritt = -2, kTurnierGesamt = -1; // Auswahl über den Unterlagen, sonst die Runde

} // namespace

// --- ZettelTabelle -------------------------------------------------------------

ZettelTabelle::ZettelTabelle(QWidget *eltern)
    : QTableWidget(eltern)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::SingleSelection);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    connect(this, &QTableWidget::currentCellChanged, this, [this] {
        m_voll = false;
        m_gewechselt.invalidate(); // bewegt sich auf dem Zettel: der nächste Druck gilt ihm
    });
}

bool ZettelTabelle::event(QEvent *e)
{
    if (e->type() == QEvent::ShortcutOverride) {
        auto *k = static_cast<QKeyEvent *>(e);
        if (k->modifiers() == Qt::AltModifier && k->key() >= Qt::Key_A && k->key() <= Qt::Key_Z
            && m_kennungen.contains(QChar(k->key()))) {
            e->accept();
            return true;
        }
    }
    return QTableWidget::event(e);
}

void ZettelTabelle::trageEin(int zeile, int spalte, int wert)
{
    if (zeile < 0 || zeile >= rowCount() || spalte < 0 || spalte >= columnCount())
        return;
    emit wertGeaendert(zeile, spalte, wert);
}

bool ZettelTabelle::setzeAnfang(bool angefangen)
{
    bool mitten = false;
    m_puffer = 0;
    m_voll = m_ueberall = false;
    m_nachEingabe = {-1, -1};
    if (rowCount() && columnCount()) {
        const int erste = ersteZeile();
        setCurrentCell(erste, 0);
        const auto leer = [this](int z, int s) { const auto *i = item(z, s); return !i || i->text().isEmpty(); };
        for (auto ziel = std::pair(erste, 0); m_platz && !leer(ziel.first, ziel.second); setCurrentCell(ziel.first, ziel.second))
            if (ziel = nachbar(1); ziel.first < 0) { // vollständig
                setCurrentCell(erste, 0);
                break;
            }
        // Angefangener Kreuzzettel: leere Felder sind von „kein Kreuz“ nicht zu unterscheiden, also hinter das letzte Kreuz.
        const int je = block();
        for (int von = (rowCount() - 1) / je * je; angefangen && !m_platz && !mitten && von >= 0; von -= je)
            for (int s = columnCount(); !mitten && s-- > 0;)
                for (int v = std::min(von + je, rowCount()); !mitten && v-- > von;)
                    if (const int z = verticalHeader()->logicalIndex(v); item(z, s) && item(z, s)->text().startsWith(kKreuzZeichen)) { // „(A)“ allein ist kein Kreuz
                        setCurrentCell(z, s);
                        weiter();
                        m_voll = nachbar(1).first < 0 && currentRow() == z && currentColumn() == s; // Kreuz im letzten Feld: nichts mehr zu tippen
                        mitten = true;
                    }
    }
    m_gewechselt.start();
    setFocus();
    return mitten;
}

void ZettelTabelle::setzeZeilenfolge(const std::vector<int> &zeilen)
{
    QHeaderView *k = verticalHeader();
    for (int i = 0; i < rowCount(); ++i) {
        const int zeile = i < static_cast<int>(zeilen.size()) ? zeilen[static_cast<size_t>(i)] : i;
        if (k->visualIndex(zeile) != i)
            k->moveSection(k->visualIndex(zeile), i);
    }
}

int ZettelTabelle::zettelseite() const
{
    const Zettelaufteilung &a = m_aufteilung;
    if (currentRow() < 0)
        return 0;
    const int zeile = visualRow(currentRow());
    return a.alleTaenze || a.nummern <= 0 ? zeile / zettelFelder // Block auf dem einen Zettel
                                          : std::max(currentColumn(), 0) * ((papierzeilen() + a.jeZettel - 1) / a.jeZettel) + zeile / a.jeZettel;
}

int ZettelTabelle::zettelseiten() const
{
    const Zettelaufteilung &a = m_aufteilung;
    const int zeilen = papierzeilen();
    return a.alleTaenze || a.nummern <= 0 ? (zeilen + zettelFelder - 1) / zettelFelder
                                          : columnCount() * ((zeilen + a.jeZettel - 1) / a.jeZettel);
}

int ZettelTabelle::papierzeilen() const
{
    return std::max(1, rowCount() - static_cast<int>(std::count(m_ohneZeile.begin(), m_ohneZeile.end(), true)));
}

int ZettelTabelle::ersteZeile() const
{
    for (int v = 0; v < rowCount(); ++v)
        if (const int z = verticalHeader()->logicalIndex(v); !ohneZeile(z))
            return z;
    return verticalHeader()->logicalIndex(0);
}

int ZettelTabelle::letzteZeile() const
{
    for (int v = rowCount(); v-- > 0;)
        if (const int z = verticalHeader()->logicalIndex(v); !ohneZeile(z))
            return z;
    return -1;
}

std::pair<int, int> ZettelTabelle::nachbar(int richtung) const
{
    const int n = rowCount(), taenze = columnCount();
    if (currentRow() < 0 || currentColumn() < 0)
        return {-1, -1};
    int v = visualRow(currentRow()), s = currentColumn();
    do {
        const int von = v / block() * block(), bis = std::min(von + block(), n); // Paare des Blocks
        v += richtung;
        if (v < von || v >= bis) { // Tanz des Blocks zu Ende
            s += richtung;
            v = richtung > 0 ? von : bis - 1;
            if (s < 0 || s >= taenze) { // Block zu Ende
                s = richtung > 0 ? 0 : taenze - 1;
                v = richtung > 0 ? bis : von - 1;
                if (v < 0 || v >= n)
                    return {-1, -1};
            }
        }
    } while (ausgefallen(verticalHeader()->logicalIndex(v), s));
    return {verticalHeader()->logicalIndex(v), s};
}

// Wer nicht antritt, bekommt keinen Platz: Die Marke überspringt das Feld, sonst rutschten alle folgenden Plätze eine Zeile weiter.
// Auf dem Kreuzzettel gilt das nur, wenn die Nummer auch auf dem Papier fehlt.
bool ZettelTabelle::ausgefallen(int zeile, int spalte) const
{
    if (!m_platz)
        return ohneZeile(zeile);
    const auto *i = item(zeile, spalte);
    return i && i->text().endsWith(QLatin1String("(A)"));
}

void ZettelTabelle::weiter()
{
    if (const auto [z, s] = nachbar(1); z >= 0) // sonst stehen bleiben: Eingabe am letzten Feld geht zum nächsten Zettel
        setCurrentCell(z, s);
}

void ZettelTabelle::verlasseAusfall()
{
    if (!m_platz || currentRow() < 0 || currentColumn() < 0 || !ausgefallen(currentRow(), currentColumn()))
        return;
    const bool ende = amLetztenFeld();
    if (const auto [z, s] = nachbar(ende ? -1 : 1); z >= 0) {
        setCurrentCell(z, s);
        m_voll = ende && item(z, s) && !item(z, s)->text().isEmpty();
    }
}

void ZettelTabelle::eingetragen(int wert)
{
    m_puffer = 0;
    const auto ziel = nachbar(1);
    m_gewechselt.invalidate();
    if (ausgefallen(currentRow(), currentColumn())) {
        if (const auto *i = item(currentRow(), currentColumn()); !m_platz && wert == 0 && i && i->text().startsWith(kKreuzZeichen))
            trageEin(currentRow(), currentColumn(), 0); // ein Kreuz von vorher lässt sich löschen
        else
            QApplication::beep();
        if (!m_platz && wert != 0)
            emit ohneZeileGetippt(currentRow());
        return;
    }
    trageEin(currentRow(), currentColumn(), wert);
    m_nachEingabe = ziel; // {-1, -1} am letzten Feld: dort leert die Rücktaste das Feld selbst
    if (ziel.first < 0) {
        m_voll = true;
        emit letztesFeld();
        return;
    }
    weiter();
}

void ZettelTabelle::paintEvent(QPaintEvent *e)
{
    QTableWidget::paintEvent(e);
    QPainter p(viewport());
    // Doppelte Plätze zusätzlich umrandet: Die Auswahlfarbe deckt den roten Grund zu.
    p.setPen(QPen(farbe(Farbrolle::Fehler), 3));
    for (int z = 0; m_platz && z < rowCount(); ++z)
        for (int s = 0; s < columnCount(); ++s)
            if (const QTableWidgetItem *i = item(z, s); i && i->data(kDoppelterPlatz).toBool())
                p.drawRect(visualItemRect(i).adjusted(1, 1, -2, -2));
    p.setPen(QPen(palette().color(QPalette::Text), 2));
    for (int v = zettelFelder; v < rowCount(); v += zettelFelder) {
        const int y = rowViewportPosition(verticalHeader()->logicalIndex(v));
        p.drawLine(0, y, viewport()->width(), y);
    }
}

// B21: Tastenkürzel der Zettelerfassung für Hinweiszeile und Tooltip.
static QString zettelKuerzel()
{
    return QCoreApplication::translate("tz::AblaufSeite",
                                       "Eingabe am letzten Feld = Zettel übernehmen, wenn er stimmt · "
                                       "%1Eingabe = Zettel fertig, nächster Wertungsrichter · Bild ab/auf = Zettel blättern · "
                                       "Alt+Buchstabe = Zettel dieses Wertungsrichters · %1→ = Weiter")
        .arg(strgPlus());
}

void ZettelTabelle::resizeEvent(QResizeEvent *e)
{
    QTableWidget::resizeEvent(e);
    if (currentIndex().isValid())
        scrollTo(currentIndex());
}

void ZettelTabelle::keyPressEvent(QKeyEvent *e)
{
    // B5: Zettelwechsel per Tastatur (Strg = Cmd auf macOS; Ziffernblock-Enter
    // trägt zusätzlich KeypadModifier, daher Maske statt Vergleich).
    const bool eingabe = e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter;
    QToolTip::hideText(); // die Tastenhilfe „?“ bliebe sonst über den ersten Zeilen stehen, solange die Maus auf dem Knopf liegt
    if (eingabe && m_gewechselt.isValid() && m_gewechselt.elapsed() < kZettelsperre) {
        if (!e->isAutoRepeat())
            QApplication::beep();
        return; // zweimal gedrückt: gilt nicht schon dem neuen Zettel
    }
    if (e->modifiers() == Qt::AltModifier && e->key() >= Qt::Key_A && e->key() <= Qt::Key_Z && m_kennungen.contains(QChar(e->key()))) {
        emit kennungGewaehlt(QChar(e->key()));
        return;
    }
    if (eingabe && (e->modifiers() & Qt::ControlModifier)) {
        m_puffer = 0;
        if (!e->isAutoRepeat())
            emit fertigUndWeiter();
        return;
    }
    if (e->key() == Qt::Key_PageDown || e->key() == Qt::Key_PageUp) {
        m_puffer = 0;
        emit blaettern(e->key() == Qt::Key_PageDown ? 1 : -1);
        return;
    }
    if (e->key() == Qt::Key_Tab || e->key() == Qt::Key_Backtab) { // wie Eingabe und Rückschritt, übernimmt aber nie
        const auto ziel = nachbar(e->key() == Qt::Key_Tab ? 1 : -1);
        m_puffer = 0;
        if (ziel.first >= 0)
            setCurrentCell(ziel.first, ziel.second);
        else
            QWidget::focusNextPrevChild(e->key() == Qt::Key_Tab);
        return;
    }
    const int z = currentRow(), s = currentColumn();
    if (z < 0 || s < 0) {
        QTableWidget::keyPressEvent(e);
        return;
    }
    const std::pair feld(z, s);
    if (m_pufferFeld != feld)
        m_puffer = 0; // mit Pfeil oder Maus weitergegangen: die erste Ziffer bleibt als Platz stehen
    const QString t = e->text();
    if (e->key() == Qt::Key_Backspace) {
        if (m_puffer == 0 && m_nachEingabe == feld) // vertippt: zurück zur letzten Eingabe
            if (const auto [vz, vs] = nachbar(-1); vz >= 0)
                setCurrentCell(vz, vs);
        m_puffer = 0;
        m_voll = false;
        trageEin(currentRow(), currentColumn(), 0);
        m_nachEingabe = m_nachEingabe == feld && nachbar(-1).first >= 0 ? std::pair(currentRow(), currentColumn()) : std::pair(-1, -1);
        return;
    }
    if (m_voll && (e->key() == Qt::Key_Delete || (!t.isEmpty() && t.at(0).isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))))) {
        QApplication::beep(); // eine Taste zu viel: verzählt? Das letzte Feld bleibt, wie es ist
        emit zuvielGetippt();
        emit letztesFeld();
        return;
    }
    if (e->key() == Qt::Key_Delete) {
        eingetragen(0);
        return;
    }
    if (eingabe) {
        m_puffer = 0; // steht schon im Feld
        if (!amLetztenFeld() && !m_ueberall)
            weiter();
        else if (!e->isAutoRepeat()) // gehaltene Taste übernimmt keinen Zettel
            emit amZettelende();
        return;
    }
    if (!m_platz) {
        if (t == QStringLiteral("x") || t == QStringLiteral("X") || t == QStringLiteral("1") || t == QStringLiteral("+")
            || t == QStringLiteral("*")
            || e->key() == Qt::Key_Space) {
            eingetragen(1);
            return;
        }
        if (t == QStringLiteral("-") || t == QStringLiteral("0") || t == QStringLiteral("/")) {
            eingetragen(0);
            return;
        }
    } else {
        if (m_lift && (t == QStringLiteral("l") || t == QStringLiteral("L"))) {
            eingetragen(-1);
            return;
        }
        if (t.size() == 1 && t.at(0).isDigit()) {
            if (ausgefallen(z, s)) { // mit Maus oder Pfeil gewählt
                QApplication::beep();
                return;
            }
            const int platz = m_puffer * 10 + t.at(0).digitValue();
            if (platz < 1 || platz > m_paare) {
                if (m_puffer != 0) // auch die erste Ziffer gilt nicht
                    trageEin(z, s, 0);
                m_puffer = 0;
                emit ungueltigerPlatz(platz);
            } else if (platz * 10 > m_paare) {
                eingetragen(platz);
            } else { // zweite Ziffer möglich: schon zeigen, auf sie oder die Eingabetaste warten
                trageEin(z, s, platz);
                m_puffer = platz;
                m_pufferFeld = feld;
            }
            return;
        }
    }
    if (!t.isEmpty() && t.at(0).isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        QApplication::beep(); // gilt hier nicht; ohne Ton fehlte die Eingabe unbemerkt
        return;
    }
    QTableWidget::keyPressEvent(e);
}

// --- AblaufSeite: Aufbau -------------------------------------------------------

AblaufSeite::AblaufSeite(Kontext &k, RundenSeite *runden, QWidget *eltern)
    : Seite(k, eltern)
    , m_runden(runden)
    , m_radsperre(new Radsperre(this))
{
    auto *l = new QVBoxLayout(this);
    m_kopf = new QLabel(this);
    m_kopf->setObjectName(QStringLiteral("ueberschrift"));
    m_leiste = new QLabel(this);
    m_leiste->setTextFormat(Qt::RichText);
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("ablaufstatus"));
    m_status->setProperty("leiste", true); // flach, in der unteren Leiste
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::RichText);
    // Reparaturaktion direkt beim Blocker, beides in der unteren Leiste neben „Weiter“.
    m_wrZuteilen = knopf(tr("Wertungsrichter zuteilen …"), this);
    m_wrZuteilen->setToolTip(tr("Öffnet die Turnierdaten mit der Zuteilung der Wertungsrichter"));
    m_wrZuteilen->setVisible(false);
    m_starterHinzu = knopf(tr("Starter hinzufügen …"), this);
    m_starterHinzu->setObjectName(QStringLiteral("starterHinzufuegen"));
    m_starterHinzu->setToolTip(tr("Öffnet die Startliste dieses Turniers"));
    m_starterHinzu->setVisible(false);
    connect(m_starterHinzu, &QPushButton::clicked, this, &AblaufSeite::starterGewuenscht);
    // Die Zahl des Schritts steht groß neben der Überschrift, damit der Tabelle keine Zeile verloren geht.
    m_kopf->setWordWrap(true);
    m_zahl = new QLabel(this);
    m_zahl->setObjectName(QStringLiteral("standzahl"));
    m_zahl->setTextFormat(Qt::RichText);
    m_zahl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_zahl->hide();
    auto *kopfZeile = new QHBoxLayout;
    kopfZeile->addWidget(m_kopf, 1);
    kopfZeile->addSpacing(abstand::kGruppe);
    kopfZeile->addWidget(m_zahl);
    l->addLayout(kopfZeile);
    l->addWidget(m_leiste);
    // Alles Seltene an einer Stelle: ein Knopf mit Menü; welche Einträge gelten, sagt aktualisiereSonderfaelle.
    m_sonderfall = knopf(tr("Sonderfall …"), this);
    m_sonderfall->setObjectName(QStringLiteral("sonderfall"));
    m_sonderMenue = new QMenu(m_sonderfall);
    m_sonderMenue->setToolTipsVisible(true);
    m_sonderfall->setMenu(m_sonderMenue);
    m_neuBeginnen = new QAction(tr("Alle Runden löschen und neu beginnen …"), this);
    m_storno = new QAction(tr("Runde stornieren …"), this);
    m_storno->setToolTip(tr("Verwirft diese Runde. Danach wählen Sie neu, welche Runde getanzt wird."));
    connect(m_storno, &QAction::triggered, this, [this] { storniere(); });
    // Zeitplan: Startsignal der Runde bzw. der Siegerehrung. Nur sichtbar, wenn
    // sie für heute eingeplant ist.
    m_laufText = new QLabel(this);
    m_laeuft = knopf(tr("Start der Runde melden"), this);
    m_laeuftZurueck = knopf(tr("Start zurücknehmen"), this);
    auto *laufZeile = new QHBoxLayout;
    laufZeile->addWidget(m_laeuft);
    laufZeile->addWidget(m_laufText);
    laufZeile->addWidget(m_laeuftZurueck);
    laufZeile->addStretch(1);
    l->addLayout(laufZeile);
    connect(m_laeuft, &QPushButton::clicked, this, [this] {
        if (startHindernis(*m_k.v, m_planposition, jetzt()).empty() && startePosition(*m_k.v, m_planposition, jetzt()))
            geaendert();
        aktualisiereStatus();
    });
    connect(m_laeuftZurueck, &QPushButton::clicked, this, [this] {
        if (nimmStartZurueck(*m_k.v, m_planposition))
            geaendert();
        aktualisiereStatus();
    });
    // Startwarnungen (Regelverstoß im Wertungsgericht, fehlende Wertungsrichter):
    // eigener, voll gefärbter Kasten, der beim Auftauchen pulst. Sperrt nicht.
    m_warnung = new QLabel(this);
    m_warnung->setObjectName(QStringLiteral("ablaufstatus"));
    m_warnung->setAccessibleName(tr("Warnungen vor dem Start"));
    m_warnung->setWordWrap(true);
    m_warnung->setTextFormat(Qt::RichText);
    m_wrEinchecken = knopf(tr("Wertungsrichter einchecken …"), this);
    m_wrEinchecken->setToolTip(tr("Öffnet den Check-in der Wertungsrichter für dieses Turnier"));
    m_wrPruefen = knopf(tr("Wertungsgericht ändern …"), this);
    m_wrPruefen->setToolTip(m_wrZuteilen->toolTip());
    m_nachtragKnopf = knopf(tr("In die Runde aufnehmen …"), this);
    m_nachtragKnopf->setToolTip(tr("In jedem Tanz in die letzte Gruppe; alle anderen behalten ihre Gruppen"));
    connect(m_nachtragKnopf, &QPushButton::clicked, this, &AblaufSeite::nimmNachtragAuf);
    auto *warnKnoepfe = new QVBoxLayout;
    warnKnoepfe->addWidget(m_nachtragKnopf);
    warnKnoepfe->addWidget(m_wrPruefen); // behebt den Verstoß, steht deshalb oben
    warnKnoepfe->addWidget(m_wrEinchecken);
    auto *warnZeile = new QHBoxLayout;
    warnZeile->addWidget(rollbarerHinweis(m_warnung), 1);
    warnZeile->addLayout(warnKnoepfe);
    l->addLayout(warnZeile);
    m_pulsUhr = new QTimer(this);
    m_pulsUhr->setInterval(500);
    connect(m_pulsUhr, &QTimer::timeout, this, [this] {
        pulse(--m_pulse % 2 != 0);
        if (m_pulse <= 0)
            m_pulsUhr->stop();
    });
    connect(m_wrEinchecken, &QPushButton::clicked, this, [this] {
        if (m_k.wrCheckin)
            m_k.wrCheckin(m_turnier);
    });
    connect(m_wrPruefen, &QPushButton::clicked, this, [this] {
        if (m_k.wertungsrichterZuteilen)
            m_k.wertungsrichterZuteilen(m_turnier);
    });

    auto *mitte = new QHBoxLayout;
    m_stapel = new Seitenstapel(this);
    // Hohe Schritte rollen als Ganzes, damit das Fenster auf ein Notebook passt. In der Erfassung rollt zuerst der Zettel
    // selbst; erst wenn auch zwei seiner Zeilen nicht mehr passen, der ganze Schritt (R4-FL-2).
    m_stapel->addWidget(rollbar(bauePruefung()));
    m_stapel->addWidget(rollbar(baueCheckin()));
    m_stapel->addWidget(rollbar(baueRundenermittlung()));
    m_stapel->addWidget(rollbar(baueWertung()));
    m_stapel->addWidget(rollbar(baueQualifikation()));
    m_stapel->addWidget(rollbar(baueErgebnis()));
    m_stapel->addWidget(rollbar(baueEnde()));
    mitte->addWidget(m_stapel, 4);
    auto *rechts = new QVBoxLayout;
    auto *ul = new QLabel(tr("<b>Unterlagen</b>"), this);
    m_unterlagenFeld = new QWidget(this);
    m_unterlagenFeld->setAccessibleName(tr("Unterlagen für den aktuellen Ablauf"));
    auto *felder = new QVBoxLayout(m_unterlagenFeld);
    felder->setContentsMargins(0, 0, 0, 0);
    // Unter den Listen: Ansicht und Export, kein Druck des Schritts.
    m_druckRaster = new QGridLayout; // links die Liste, rechts bündig Vorschau und Drucken
    m_druckRaster->setColumnStretch(0, 1);
    m_druckRaster->setVerticalSpacing(abstand::kEng);
    felder->addLayout(m_druckRaster);
    felder->addSpacing(abstand::kMittel);
    // Rollt mit den Listen: Neben der Rollfläche schöbe er auf kleinen Bildschirmen mit großer Schrift „Weiter“ hinaus.
    m_druckeinstellungen = knopf(tr("Druckeinstellungen …"), m_unterlagenFeld);
    m_druckeinstellungen->setObjectName(QStringLiteral("druckeinstellungen"));
    m_druckeinstellungen->setToolTip(tr("Drucker, Sprache und Aufteilung der Zettel für jeden Druck an diesem Rechner"));
    connect(m_druckeinstellungen, &QPushButton::clicked, this, [this] {
        DruckeinstellungenDialog d(this);
        fuehreAus(d);
    });
    felder->addWidget(m_druckeinstellungen);
    // Nicht als Zeile in jedem Schritt: Er geriete sonst in „Rundenunterlagen (alles)“.
    m_berichtKnopf = knopf(kernText(listenName(Liste::Turnierbericht)) + QStringLiteral(" …"), m_unterlagenFeld);
    m_berichtKnopf->setObjectName(QStringLiteral("turnierberichtJederzeit"));
    m_berichtKnopf->setToolTip(tr("Zeigt den Turnierbericht mit dem bisherigen Stand. Zum Abschluss zählt er erst nach der Endrunde."));
    connect(m_berichtKnopf, &QPushButton::clicked, this, [this] {
        druckeUnterlage({kernText(listenName(Liste::Turnierbericht)), static_cast<int>(Liste::Turnierbericht), -1});
    }, Qt::QueuedConnection);
    felder->addWidget(m_berichtKnopf);
    m_ablaufplan = knopf(tr("Ablaufplan …"), m_unterlagenFeld);
    m_ablaufplan->setObjectName(QStringLiteral("ablaufplanTurnier"));
    connect(m_ablaufplan, &QPushButton::clicked, this, [this] {
        if (!turnier())
            return;
        auto *d = new AblaufplanAnsicht(*m_k.v, m_turnier, this);
        d->setAttribute(Qt::WA_DeleteOnClose);
        d->show();
    });
    felder->addWidget(m_ablaufplan);
    m_webseiten = knopf(tr("Webseiten für dieses Turnier …"), m_unterlagenFeld);
    m_webseiten->setObjectName(QStringLiteral("webseitenTurnier"));
    connect(m_webseiten, &QPushButton::clicked, this, [this] {
        if (m_k.htmlExport && turnier())
            m_k.htmlExport(m_turnier);
    });
    felder->addWidget(m_webseiten);
    felder->addStretch(1);
    rechts->addWidget(ul);
    m_unterlagenWahl = new QComboBox(this);
    m_unterlagenWahl->setAccessibleName(tr("Unterlagen von"));
    m_unterlagenWahl->setToolTip(tr("Unterlagen einer anderen Runde oder des ganzen Turniers zeigen. Der Ablauf bleibt stehen.\n"
                                    "Was es noch nicht gibt, steht mit Grund unter „Drucken …“."));
    m_unterlagenWahl->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); // lange Rundennamen verbreitern die Spalte nicht
    m_unterlagenWahl->setMinimumContentsLength(10);
    m_unterlagenWahl->installEventFilter(new Radsperre(this));
    connect(m_unterlagenWahl, &QComboBox::activated, this, &AblaufSeite::fuelleUnterlagen);
    rechts->addWidget(m_unterlagenWahl);
    m_unterlagenRolle = rollbar(m_unterlagenFeld);
    rechts->addWidget(m_unterlagenRolle, 1);
    mitte->addLayout(rechts, 1);
    l->addLayout(mitte, 1);

    m_hinweise = new QLabel(this);
    m_hinweise->setObjectName(QStringLiteral("hinweis"));
    m_hinweise->setWordWrap(true);
    m_hinweise->setTextFormat(Qt::RichText);
    l->addWidget(rollbarerHinweis(m_hinweise));

    auto *unten = new QHBoxLayout;
    m_zurueck = knopf(tr("‹ Zurück"), this);
    m_zurueck->setAccessibleName(tr("Zum vorherigen Ablaufsschritt zurück"));
    m_weiter = knopf(tr("Weiter ›"), this);
    m_weiter->setAccessibleName(tr("Nächsten Ablaufsschritt ausführen"));
    m_weiter->setDefault(true);
    setzeHauptaktion(m_weiter, true);
    unten->addWidget(m_zurueck);
    unten->addWidget(m_sonderfall);
    // Beim Festlegen der Runde fällt die falsche Wahl auf, deshalb steht der Weg heraus dort offen; sonst im Menü.
    m_stornoKnopf = knopf(m_storno->text(), this);
    m_stornoKnopf->setObjectName(QStringLiteral("rundeStornieren"));
    m_stornoKnopf->setToolTip(m_storno->toolTip());
    connect(m_stornoKnopf, &QPushButton::clicked, m_storno, &QAction::trigger);
    unten->addWidget(m_stornoKnopf);
    m_sperren = m_sonderMenue->addAction(tr("Vorläufig sperren …"));
    m_sperren->setObjectName(QStringLiteral("starterSperren"));
    m_sperren->setToolTip(tr("Der Starter ist nirgends mehr öffentlich zu sehen und tanzt nicht weiter. Nichts wird gelöscht; "
                             "die Sperre lässt sich jederzeit aufheben."));
    m_entsperren = m_sonderMenue->addAction(tr("Sperre aufheben …"));
    m_entsperren->setObjectName(QStringLiteral("starterEntsperren"));
    connect(m_sperren, &QAction::triggered, this, [this] { sperreDialog(false); });
    connect(&Expertenmodus::instanz(), &Expertenmodus::geaendert, this, [this] { aktualisiere(); });
    connect(m_entsperren, &QAction::triggered, this, [this] { sperreDialog(true); });
    m_sonderMenue->addSeparator();
    m_sonderMenue->addAction(m_storno);
    m_sonderMenue->addAction(m_neuBeginnen); // löscht am meisten, steht deshalb zuletzt
    // Kein Sonderfall: Wo die Regel gilt, gehört der Beschluss zum Ablauf und ist kein offener Abschlusspunkt.
    m_beschlussKnopf = knopf(tr("Aufstieg durch Beschluss …"), this);
    unten->addWidget(m_beschlussKnopf);
    connect(m_beschlussKnopf, &QPushButton::clicked, this, [this] { m_beschluss->trigger(); });
    // Testmodus (kern/testmodus.h): nur bei Veranstaltungen „Test: …“ sichtbar.
    m_durchlauf = knopf(tr("Test: bis zur Endrunde durchlaufen"), this);
    m_durchlauf->setToolTip(tr("Testmodus: führt alle Schritte bis zur Wertung der Endrunde aus, mit zufälligen Wertungen. "
                               "Schon eingetragene Wertungen bleiben."));
    unten->addWidget(m_durchlauf);
    connect(m_durchlauf, &QPushButton::clicked, this, [this] { laufeBisEndrunde(); });
    unten->addSpacing(abstand::kKlein);
    unten->addWidget(m_status, 1); // nimmt die freie Breite, damit auch ein langer Sperrgrund kaum umbricht
    unten->addWidget(m_wrZuteilen);
    unten->addWidget(m_starterHinzu);
    unten->addStretch(); // greift nur ohne Statuszeile
    unten->addWidget(m_trotzdem); // links: der gewohnte Platz ganz rechts bleibt die Hauptaktion
    unten->addWidget(m_weiter);
    l->addLayout(unten);

    m_weiter->installEventFilter(new Wiederholsperre(this));
    m_losen->installEventFilter(new Wiederholsperre(this));
    connect(m_weiter, &QPushButton::clicked, this, [this] {
        // Doppelklick oder doppeltes Enter: der zweite Druck gilt nicht dem Schritt, der gerade erst erscheint.
        if (m_nurAnsicht || (m_schrittUhr.isValid() && m_schrittUhr.elapsed() < kSchrittsperre)) {
            QApplication::beep();
            return;
        }
        if (weiter())
            fokusNachSchritt();
    });
    // B5: Kürzel für „Weiter“ (Strg+→, macOS Cmd+→). Über den Knopf, damit eine
    // Sperre (gesperrter Knopf, Nur-Ansicht im Mehrplatzbetrieb) gilt.
    auto *weiterKuerzel = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Right), this, nullptr, nullptr,
                                        Qt::WidgetWithChildrenShortcut);
    weiterKuerzel->setObjectName(QStringLiteral("weiterKuerzel"));
    connect(weiterKuerzel, &QShortcut::activated, this, [this] {
        if (m_weiter->isEnabled())
            m_weiter->click();
    });
    m_weiter->setToolTip(tr("Nächsten Schritt ausführen (Tastenkürzel %1→)").arg(strgPlus()));
    connect(m_wrZuteilen, &QPushButton::clicked, this, [this] {
        if (m_k.wertungsrichterZuteilen)
            m_k.wertungsrichterZuteilen(m_turnier);
    });
    connect(m_zurueck, &QPushButton::clicked, this, &AblaufSeite::zurueck);
}

QWidget *AblaufSeite::bauePruefung()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    m_pruefInfo = new QLabel(w);
    m_pruefInfo->setTextFormat(Qt::RichText);
    m_pruefInfo->setWordWrap(true);
    auto *form = new QFormLayout;
    m_tl = new QComboBox(w);
    m_beisitzer = new QComboBox(w);
    m_chair = new QComboBox(w);
    m_pruefForm = form;
    m_chair->setObjectName(QStringLiteral("ablaufChairperson"));
    form->addRow(tr("Turnierleiter"), m_tl);
    form->addRow(tr("Beisitzer"), m_beisitzer);
    form->addRow(tr("Chairperson"), m_chair); // Platz und Beschriftung je Verband: fuellePruefung()
    auto *knoepfe = new QHBoxLayout;
    auto *bearbeiten = knopf(tr("Turnierdaten bearbeiten …"), w);
    m_kombiOeffnen = m_sonderMenue->addAction(tr("Mit anderem Turnier kombinieren …"));
    m_uebernehmen = m_sonderMenue->addAction(tr("Meldungen übernehmen …"));
    m_uebernehmen->setObjectName(QStringLiteral("kombiUebernehmen"));
    m_uebernehmen->setToolTip(tr("Meldungen, die noch im Partnerturnier stehen, in das gemeinsam getanzte Turnier holen"));
    connect(m_uebernehmen, &QAction::triggered, this, &AblaufSeite::meldungenUebernehmen);
    m_sonderMenue->addSeparator();
    m_ausfall = m_sonderMenue->addAction(tr("Turnier fällt aus …"));
    m_kombiOeffnen->setObjectName(QStringLiteral("kombiOeffnen"));
    m_kombiOeffnen->setToolTip(tr("Zwei Turniere gemeinsam tanzen, Plätze und Aufstiegspunkte getrennt (TSO F I 6.1/6.2). "
                                  "Nur auf Antrag und mit Genehmigung."));
    connect(m_kombiOeffnen, &QAction::triggered, this, [this] {
        m_kombiOffen = true;
        aktualisiere();
        m_kombiPartner->setFocus();
    });
    knoepfe->addWidget(bearbeiten);
    m_aufstellungVorher = knopf(tr("Aufstellungen …"), w);
    connect(m_aufstellungVorher, &QPushButton::clicked, this, [this] { aufstellungen(); });
    knoepfe->addWidget(m_aufstellungVorher);
    m_onlineVorher = knopf(tr("Aufstellungen aus der ESV …"), w);
    m_onlineVorher->setToolTip(tr("Sieht nach, welche Teams online aufgestellt haben. Übernommen wird erst danach im Fenster."));
    connect(m_onlineVorher, &QPushButton::clicked, this, [this] { aufstellungen(true); });
    knoepfe->addWidget(m_onlineVorher);
    knoepfe->addStretch();
    // F1 (TSO D 8.1.8, 8.1.9): Prüfpunkt Genehmigung bei anderer Zahl der Wertungsrichter als vorgesehen.
    m_genehmigungBox = new QGroupBox(tr("Genehmigung der Wertungsrichterzahl"), w);
    auto *gl = new QFormLayout(m_genehmigungBox);
    m_genehmigungText = new QLabel(m_genehmigungBox);
    m_genehmigungText->setWordWrap(true);
    m_genehmigungBox->setObjectName(QStringLiteral("genehmigungWrZahl"));
    m_genehmigungDurch = new QLineEdit(m_genehmigungBox);
    m_genehmigungDurch->setPlaceholderText(tr("z. B. LTV-Sportwart Name, 12.01.2027"));
    m_genehmigungKnopf = knopf(tr("Genehmigung liegt vor"), m_genehmigungBox);
    gl->addRow(m_genehmigungText);
    gl->addRow(tr("Genehmigt durch, am"), m_genehmigungDurch);
    gl->addRow(QString(), m_genehmigungKnopf);
    // Kombiniertes Turnier (TSO F I 6.1/6.2): zwei Turniere gemeinsam tanzen,
    // Plätze getrennt je Ursprungsturnier (F I 7.1.10). Nur vor dem Start.
    m_kombiBox = new QGroupBox(tr("Kombiniertes Turnier (TSO F I 6.1/6.2)"), w);
    m_kombiBox->setObjectName(QStringLiteral("kombiniertesTurnier"));
    auto *kl = new QFormLayout(m_kombiBox);
    m_kombiText = new QLabel(m_kombiBox);
    m_kombiText->setWordWrap(true);
    m_kombiText->setTextFormat(Qt::PlainText);
    m_kombiPartner = new QComboBox(m_kombiBox);
    m_kombiPartner->setToolTip(tr("Gemeinsam getanzt wird in diesem Turnier; die Paare des anderen Turniers behalten ihre "
                                  "Zugehörigkeit und bekommen ein eigenes Teilergebnis."));
    m_kombiVon = new QLineEdit(m_kombiBox);
    m_kombiVon->setPlaceholderText(tr("Name und Funktion, z. B. LTV-Sportwart Max Muster"));
    m_kombiAm = new QLineEdit(m_kombiBox);
    m_kombiAm->setPlaceholderText(tr("z. B. 13.03.2027 09:30"));
    m_kombiKnopf = knopf(tr("Kombinieren"), m_kombiBox);
    m_kombiLoesen = knopf(tr("Kombination lösen"), m_kombiBox);
    auto *kk = new QHBoxLayout;
    kk->addWidget(m_kombiKnopf);
    kk->addWidget(m_kombiLoesen);
    kk->addStretch();
    kl->addRow(m_kombiText);
    kl->addRow(tr("Gemeinsam tanzen mit"), m_kombiPartner);
    kl->addRow(tr("Genehmigt von"), m_kombiVon);
    kl->addRow(tr("Genehmigt am"), m_kombiAm);
    kl->addRow(kk);
    connect(m_kombiKnopf, &QPushButton::clicked, this, [this] { kombinieren(); });
    connect(m_kombiLoesen, &QPushButton::clicked, this, [this] { kombinationLoesen(); });
    l->addWidget(m_pruefInfo);
    m_wrPruefliste = baueWrListe(1, w);
    l->addWidget(m_wrPruefliste);
    l->addSpacing(m_pruefInfo->fontMetrics().lineSpacing()); // Leerzeile nach dem Wertungsgericht
    l->addLayout(form);
    l->addWidget(m_genehmigungBox);
    l->addWidget(m_kombiBox);
    l->addLayout(knoepfe);
    l->addStretch();
    connect(m_genehmigungKnopf, &QPushButton::clicked, this, [this] {
        Turnier *t = turnier();
        if (!t)
            return;
        if (genehmigungWrZahlBestaetigt(*t))
            widerrufeGenehmigungWrZahl(*t, jetzt());
        else if (!bestaetigeGenehmigung(m_genehmigungDurch->text()))
            meldung(tr("Genehmigung"), tr("Bitte eintragen, wer die Genehmigung wann erteilt hat."));
        geaendert();
        aktualisiere();
    });
    connect(m_tl, &QComboBox::activated, this, [this] { rolleGewaehlt(Planrolle::Turnierleiter); });
    connect(m_chair, &QComboBox::activated, this, [this] { rolleGewaehlt(Planrolle::Chairperson); });
    connect(m_beisitzer, &QComboBox::activated, this, [this] { rolleGewaehlt(Planrolle::Beisitzer); });
    connect(bearbeiten, &QPushButton::clicked, this, [this] {
        if (m_k.wertungsrichterZuteilen)
            m_k.wertungsrichterZuteilen(m_turnier);
        else if (m_k.zeigeTurnier)
            m_k.zeigeTurnier(m_turnier);
    });
    m_ausfallmeldung = m_sonderMenue->addAction(tr("ESV-Ausfallmeldung speichern …"));
    connect(m_ausfallmeldung, &QAction::triggered, this, [this] {
        if (turnier() && m_k.esvDatei)
            m_k.esvDatei(m_turnier, true);
    });
    connect(m_ausfall, &QAction::triggered, this, [this] {
        Turnier *t = turnier();
        if (!t)
            return;
        if (t->ablauf.zustand == Ablaufzustand::Ausgefallen) {
            const QString titel = tr("Ausfall zurücknehmen"), feld = tr("Grund (für den Turnierbericht):");
            const QString grund = m_text ? m_text(titel, feld) : QInputDialog::getText(this, titel, feld);
            if (grund.isNull())
                return;
            nimmAusfallZurueck(*t, jetzt(), grund.toStdString());
            geaendert();
            aktualisiere();
            return;
        }
        const QString grund = m_text ? m_text(tr("Turnier fällt aus"), tr("Grund (für den Turnierbericht):"))
                                     : QInputDialog::getText(this, tr("Turnier fällt aus"),
                                                             tr("Grund (für den Turnierbericht):"));
        if (grund.isNull())
            return;
        if (!frage(tr("Turnier fällt aus"), tr("Das Turnier wird als ausgefallen vermerkt. Fortfahren?"), tr("Als ausgefallen vermerken")))
            return;
        lasseTurnierAusfallen(*t, jetzt(), grund.toStdString());
        geaendert();
        aktualisiere();
    });
    return w;
}

namespace {
// Kennung, Name und Herkunft: Verein und LTV, bei WDSF das Land.
QStringList gerichtsspalten(const Wertungsrichter &w, bool wdsf)
{
    const Verein &v = w.verein;
    // Manche Quellen liefern das Land nur als Vereinsnamen („Belgium“).
    QString land = laenderkennung(v.nation.empty() ? v.name : v.nation);
    if (land.isEmpty() && v.nation.empty() && !v.ltv.empty())
        land = QStringLiteral("GER");
    QStringList spalten{qs(w.kennung), qs(w.name)};
    if (wdsf)
        return spalten << (!land.isEmpty() ? laendername(land) : qs(v.nation.empty() ? v.name : v.nation));
    const bool nurLand = !land.isEmpty() && laenderkennung(v.name) == land;
    const bool ausland = !land.isEmpty() && land != QLatin1String("GER");
    return spalten << (nurLand ? laendername(land) : qs(v.name))
                   << (!v.ltv.empty() ? qs(v.ltv) : ausland && !nurLand ? laendername(land) : QString());
}

} // namespace

// Rückmeldung aus der Praxis (2027-01-01): Wertungsrichter beim Turnierstart einchecken wie die Paare, ohne
// eigenes Fenster. Gebucht wird wie dort (kern/checkin), das Fenster bleibt für den ganzen Tag erreichbar.
WrAnwesenheitsliste *AblaufSeite::baueWrListe(int nebeneinander, QWidget *eltern)
{
    auto *l = new WrAnwesenheitsliste(nebeneinander, eltern);
    l->setzeUhr([this] { return jetzt(); });
    connect(l, &WrAnwesenheitsliste::gebucht, this, [this] {
        geaendert();
        if (m_k.verteile)
            m_k.verteile();
        aktualisiereStatus(); // die Warnung oben gilt nicht mehr
    });
    connect(l, &WrAnwesenheitsliste::uebertragen, this, [this] { aktualisiereStatus(); });
    return l;
}

void AblaufSeite::fuelleWrListe()
{
    Turnier *t = turnier();
    if (!t)
        return;
    const bool checkin = t->ablauf.schritt == Ablaufschritt::Checkin;
    if (!checkin)
        m_wrFeldFuer = 0;
    if (!checkin && t->ablauf.schritt != Ablaufschritt::Pruefung)
        return;
    QList<WrAnwesenheitsliste::Zeile> zeilen;
    for (int id : t->wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(*m_k.v, id)) {
            const QStringList spalten = gerichtsspalten(*w, verbandDesTurniers(*t) == Verband::WDSF);
            zeilen.append({id, checkin ? spalten.mid(0, 2) : spalten});
        }
    // Ohne Datum kein Tag; gemeinsam getanzt wird im führenden Turnier, dort steht auch die Warnung.
    const std::string tag = fuehrendesTurnier(*m_k.v, *t) ? std::string() : checkintag(*m_k.v, {{}, m_turnier});
    WrAnwesenheitsliste *l = wrListe(t->ablauf.schritt);
    l->setzeCheckinweg(m_k.arbeitsplatz && m_k.arbeitsplatz() ? m_k.checkinStellen : Checkinweg());
    l->zeige(*m_k.v, tag, zeilen);
    if (!checkin)
        return;
    // Sind alle da, braucht der Check-in der Paare den Platz. Wer hier gerade wählt, behält die Liste.
    if (!tag.empty() && !zeilen.isEmpty() && !l->allesAnwesend())
        m_wrFeldFuer = t->id;
    m_wrCheckinfeld->setVisible(!tag.empty() && !zeilen.isEmpty() && m_wrFeldFuer == t->id);
}

bool AblaufSeite::wrCheckinErgebnis(const QString &kennung, bool gebucht, const QString &grund)
{
    return m_wrPruefliste->ergebnis(kennung, gebucht, grund) || m_wrCheckinliste->ergebnis(kennung, gebucht, grund);
}

void AblaufSeite::wrStandNeu()
{
    m_wrPruefliste->standNeu();
    m_wrCheckinliste->standNeu();
    aktualisiereStatus();
}

QWidget *AblaufSeite::baueCheckin()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    m_checkin = new QTableWidget(w);
    m_checkin->setAccessibleName(tr("Check-in-Liste der gemeldeten Paare"));
    m_checkin->setColumnCount(4);
    m_checkin->setHorizontalHeaderLabels({tr("Nr."), tr("Paar"), tr("Verein"), tr("Anwesenheit")});
    m_checkin->verticalHeader()->hide();
    m_checkin->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_checkin->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_checkin->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_checkin->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    auto *knoepfe = new QHBoxLayout;
    auto *alle = m_alleAnwesend = knopf(tr("Alle offenen anwesend"), w);
    auto *nach = knopf(tr("Paar nachmelden …"), w);
    auto *suchen = knopf(tr("Paare einchecken …"), w);
    suchen->setToolTip(tr("Öffnet das Check-in-Fenster für dieses Turnier: suchen, scannen, einchecken"));
    m_nachmeldenKnopf = nach;
    knoepfe->addWidget(alle);
    knoepfe->addWidget(nach);
    knoepfe->addWidget(suchen);
    knoepfe->addStretch();
    m_wrCheckinfeld = new QWidget(w);
    auto *wl = new QVBoxLayout(m_wrCheckinfeld);
    wl->setContentsMargins(0, 0, 0, abstand::kMittel);
    wl->addWidget(new QLabel(tr("<b>Wertungsrichter</b>"), m_wrCheckinfeld));
    m_wrCheckinliste = baueWrListe(2, m_wrCheckinfeld);
    wl->addWidget(m_wrCheckinliste);
    l->addWidget(m_wrCheckinfeld);
    m_checkin->setMinimumHeight(180); // neben den Wertungsrichtern; die Seite rollt dann
    l->addWidget(m_checkin, 1);
    l->addLayout(knoepfe);
    connect(alle, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        if (!t)
            return;
        const auto n = std::count_if(t->meldungen.begin(), t->meldungen.end(), [](const Meldung &m) {
            return m.status != Meldestatus::Abgemeldet && m.anwesenheit == Anwesenheit::Offen;
        });
        if (n > 0 && frage(tr("Alle offenen anwesend"), n == 1 ? starterText(*m_k.v, *t, tr("1 Paar als anwesend vermerken?"))
                                                               : starterText(*m_k.v, *t, tr("%1 Paare als anwesend vermerken?")).arg(n),
                           tr("Als anwesend vermerken")))
            alleAnwesend();
    });
    connect(nach, &QPushButton::clicked, this, &AblaufSeite::nachmeldeDialog);
    connect(suchen, &QPushButton::clicked, this, [this] {
        if (m_k.checkin)
            m_k.checkin(m_turnier);
    });
    return w;
}

QWidget *AblaufSeite::baueRundenermittlung()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    // Hinweise dieses Schritts (vor allem die Pause seit der vorigen Runde): im Kasten
    // oben statt in der Fußzeile, sie entscheiden über den Beginn der Wertung.
    m_rundenHinweise = new QLabel(w);
    m_rundenHinweise->setObjectName(QStringLiteral("ablaufstatus"));
    m_rundenHinweise->setProperty("zustand", QStringLiteral("hinweis")); // sperrt nichts
    m_rundenHinweise->setAccessibleName(tr("Hinweise vor dem Start der Runde"));
    m_rundenHinweise->setWordWrap(true);
    m_rundenHinweise->setTextFormat(Qt::RichText);
    m_rundeInfo = new QLabel(w);
    m_rundeInfo->setWordWrap(true);
    m_rundeInfo->setTextFormat(Qt::PlainText);
    m_rundeInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_rundenForm = new QFormLayout;
    m_wertungsverfahren = new QComboBox(w);
    m_wertungsverfahren->setObjectName(QStringLiteral("wertungsverfahren"));
    m_ajsFestlegung = knopf(tr("Absolute Wertung festlegen …"), w);
    m_vorgabe = new QSpinBox(w);
    m_vorgabe->setRange(0, 999);
    m_vorgabe->setToolTip(tr("Kreuze je Wertungsrichter und Tanz = Zielgröße der nächsten Runde"));
    m_eingabeart = new QComboBox(w);
    for (QWidget *feld : std::initializer_list<QWidget *>{m_wertungsverfahren, m_vorgabe, m_eingabeart})
        feld->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed); // nur so breit wie nötig
    for (QComboBox *c : {m_wertungsverfahren, m_eingabeart})
        c->setSizeAdjustPolicy(QComboBox::AdjustToContents); // Einträge wechseln je Runde
    m_rundenForm->addRow(tr("Wertungssystem"), m_wertungsverfahren);
    m_rundenForm->addRow(m_ajsFestlegung);
    m_rundenForm->addRow(tr("Kreuzvorgabe"), m_vorgabe);
    m_vorgabeHinweis = new Umbruchtext(w);
    m_vorgabeHinweis->setObjectName(QStringLiteral("vorgabeHinweis"));
    m_rundenForm->addRow(m_vorgabeHinweis);
    m_rundenForm->addRow(tr("Eingabe"), m_eingabeart);
    m_aufstellungRunde = knopf(tr("Aufstellungen …"), w);
    m_aufstellungRunde->setToolTip(tr("Wer aus den Teams in dieser Runde tanzt"));
    connect(m_aufstellungRunde, &QPushButton::clicked, this, [this] { aufstellungen(); });
    m_rundenForm->addRow(m_aufstellungRunde);
    m_onlineRunde = knopf(tr("Aufstellungen aus der ESV …"), w);
    m_onlineRunde->setToolTip(m_onlineVorher->toolTip());
    connect(m_onlineRunde, &QPushButton::clicked, this, [this] { aufstellungen(true); });
    m_rundenForm->addRow(m_onlineRunde);
    m_tanzfolge = knopf(tr("Tanzfolge ändern …"), w);
    m_tanzfolge->setObjectName(QStringLiteral("tanzfolge"));
    m_tanzfolge->setToolTip(tr("Reihenfolge der Tänze in dieser Runde, solange nichts gewertet ist"));
    connect(m_tanzfolge, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        const Runde *r = runde();
        if (!t || !r)
            return;
        QDialog d(this);
        d.setWindowTitle(tr("Tanzfolge"));
        auto *dl = new QVBoxLayout(&d);
        dl->addWidget(new QLabel(tr("Tänze in die gewünschte Reihenfolge ziehen oder mit den Knöpfen verschieben:"), &d));
        auto *liste = new QListWidget(&d);
        liste->setDragDropMode(QAbstractItemView::InternalMove);
        for (const std::string &tanz : effektiveTaenze(*t, *r)) {
            auto *e = new QListWidgetItem(anzeigeTanz(tanz), liste);
            e->setData(Qt::UserRole, qs(tanz));
        }
        liste->setCurrentRow(0);
        dl->addWidget(liste);
        auto *kz = new QHBoxLayout;
        const auto schieber = [&](const QString &text, int um) {
            QPushButton *k = knopf(text, &d);
            connect(k, &QPushButton::clicked, &d, [liste, um] {
                const int von = liste->currentRow(), nach = von + um;
                if (von < 0 || nach < 0 || nach >= liste->count())
                    return;
                liste->insertItem(nach, liste->takeItem(von));
                liste->setCurrentRow(nach);
            });
            kz->addWidget(k);
        };
        schieber(tr("Früher"), -1);
        schieber(tr("Später"), 1);
        kz->addStretch();
        dl->addLayout(kz);
        auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
        connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        dl->addWidget(b);
        if (!fuehreAus(d))
            return;
        std::vector<std::string> neu;
        for (int i = 0; i < liste->count(); ++i)
            neu.push_back(liste->item(i)->data(Qt::UserRole).toString().toStdString());
        setzeTanzfolgeDerRunde(neu);
    });
    m_solotaenze = knopf(tr("Solotänze …"), w);
    m_solotaenze->setObjectName(QStringLiteral("solotaenze"));
    connect(m_solotaenze, &QPushButton::clicked, this, &AblaufSeite::waehleSolotaenze);
    m_tanzWeglassen = knopf(tr("Tanz weglassen …"), w);
    m_tanzWeglassen->setObjectName(QStringLiteral("tanzWeglassen"));
    m_tanzWeglassen->setToolTip(tr("Vier statt fünf Tänze in dieser Runde (Entscheidung der Chairperson), solange nichts gewertet ist"));
    connect(m_tanzWeglassen, &QPushButton::clicked, this, &AblaufSeite::waehleWeggelassenenTanz);
    m_rundenForm->addRow(m_tanzfolge);
    m_rundenForm->addRow(m_tanzWeglassen);
    m_rundenForm->addRow(m_solotaenze);
    auto *los = m_losGruppe = new QGroupBox(tr("Auslosung der Gruppen"), w);
    auto *ll = new QVBoxLayout(los);
    auto *lz = new QHBoxLayout;
    m_gruppen = new QSpinBox(los);
    m_gruppen->setRange(1, 40);
    m_gruppen->setPrefix(tr("Gruppen: "));
    m_gruppen->setToolTip(tr("Zahl der Gruppen für das nächste Auslosen"));
    m_losen = knopf(tr("Auslosen"), los);
    m_losen->setAutoDefault(true); // Eingabetaste löst aus: der Knopf hat nach dem Schrittwechsel den Fokus
    // Vorgabe je Tanz neu (TSO F I 6.5.3); bei großen Feldern wählt der Turnierleiter eine Auslosung für alle Tänze.
    m_losart = new QComboBox(los);
    m_losart->setObjectName(QStringLiteral("losart"));
    m_losart->addItems({tr("je Tanz neu"), tr("gleich für alle Tänze")});
    m_losart->setToolTip(tr("Wie die Gruppen gebildet werden"));
    connect(m_losart, &QComboBox::activated, this, [this](int i) {
        const Losart wahl = static_cast<Losart>(i);
        if (Turnier *t = turnier(); t && runde() && losartDerRunde(*t, *runde(), regelnDesTurniers(*m_k.v, *t)) != wahl) {
            t->losart = wahl;
            t->losartGewaehlt = true;
            geaendert();
        }
        zeigeLoshinweis();
    });
    connect(m_gruppen, &QSpinBox::valueChanged, this, [this] {
        if (!m_fuellt)
            zeigeLoshinweis();
    });
    lz->addWidget(m_gruppen);
    lz->addWidget(m_losart);
    lz->addWidget(m_losen);
    m_partnerLosen = knopf(tr("Partner losen"), los);
    m_partnerLosen->setObjectName(QStringLiteral("partnerLosen"));
    m_partnerLosen->setToolTip(tr("Lost die Partner für diese Runde in beiden Turnieren zugleich, Leader und Follower, und bildet daraus die Gruppen"));
    connect(m_partnerLosen, &QPushButton::clicked, this, [this] { losePartnerDerRunde(); });
    lz->addWidget(m_partnerLosen);
    // Nur Vortragswettbewerbe: von Hand gezogen, sortiert oder umgekehrt zur vorigen Runde.
    m_folge = knopf(tr("Startfolge festlegen …"), los);
    m_folge->setObjectName(QStringLiteral("startfolgeFestlegen"));
    m_folge->setToolTip(tr("Von Hand gezogene Startfolge eintragen, nach Startnummern sortieren oder die vorige Runde umkehren"));
    connect(m_folge, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        if (t && runde() && !runde()->einzelvortrag)
            solofolgenDialog();
        else if (t)
            startfolgeDialog(t->ablauf.runde);
    });
    lz->addWidget(m_folge);
    // Nur Vortragswettbewerbe mit WR-Gruppen (Formation, TSO G I 18.1)
    m_wrGruppen = m_sonderMenue->addAction(tr("WR-Gruppen ändern …"));
    m_wrGruppen->setObjectName(QStringLiteral("wrGruppen"));
    connect(m_wrGruppen, &QAction::triggered, this, [this] { wrGruppenDialog(); });
    lz->addStretch();
    m_losText = new QLabel(los);
    m_losText->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_losText->setWordWrap(true);
    m_losText->setTextFormat(Qt::RichText);
    ll->addLayout(lz);
    m_losHinweis = new Umbruchtext(los);
    m_losHinweis->setObjectName(QStringLiteral("losHinweis"));
    m_losHinweis->hide();
    ll->addWidget(m_losHinweis);
    ll->addWidget(m_losText);
    m_extern = m_sonderMenue->addAction(tr("Auslosung eingeben …"));
    m_nachmeldenSonder = m_sonderMenue->addAction(tr("Paar nachmelden …")); // nach der Auslosung sonst schwer zu finden
    m_nachmeldenSonder->setObjectName(QStringLiteral("nachmeldenSonderfall"));
    connect(m_nachmeldenSonder, &QAction::triggered, this, &AblaufSeite::nachmeldeDialog);
    m_rueckzug = m_sonderMenue->addAction(tr("Paar zieht zurück …"));
    m_nachruecken = m_sonderMenue->addAction(tr("Paar nachrücken lassen …"));
    m_rueckzug->setObjectName(QStringLiteral("rueckzug"));
    l->addWidget(m_rundenHinweise);
    l->addWidget(m_rundeInfo);
    l->addLayout(m_rundenForm);
    m_losSpaeter = new QGroupBox(w);
    m_losSpaeter->setObjectName(QStringLiteral("losSpaeter"));
    {
        auto *sl = new QVBoxLayout(m_losSpaeter);
        auto *sz = new QHBoxLayout;
        m_losenSpaeter = knopf(tr("Auslosen"), m_losSpaeter);
        m_folgeSpaeter = knopf(tr("Startfolge festlegen …"), m_losSpaeter);
        m_folgeSpaeter->setToolTip(m_folge->toolTip());
        m_losenSpaeter->installEventFilter(new Wiederholsperre(this));
        connect(m_losenSpaeter, &QPushButton::clicked, this, [this] {
            if (const int ri = spaetereVortragsrunde(); ri >= 0 && lose(1, ri))
                fokusNachSchritt();
        });
        connect(m_folgeSpaeter, &QPushButton::clicked, this, [this] {
            if (const int ri = spaetereVortragsrunde(); ri >= 0)
                startfolgeDialog(ri);
        });
        sz->addWidget(m_losenSpaeter);
        sz->addWidget(m_folgeSpaeter);
        sz->addStretch();
        m_losTextSpaeter = new QLabel(m_losSpaeter);
        m_losTextSpaeter->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_losTextSpaeter->setWordWrap(true);
        m_losTextSpaeter->setTextFormat(Qt::RichText);
        sl->addLayout(sz);
        sl->addWidget(m_losTextSpaeter);
        sl->addStretch();
    }
    ll->addStretch();
    auto *losungen = new QHBoxLayout;
    losungen->addWidget(los, 1);
    losungen->addWidget(m_losSpaeter, 1);
    l->addLayout(losungen);
    // Zurückgezogene mit dem Weg zurück; erscheint mit dem ersten Rückzug.
    m_rueckzugListe = new QLabel(w);
    m_rueckzugListe->setObjectName(QStringLiteral("rueckzugListe"));
    m_rueckzugListe->setWordWrap(true);
    m_rueckzugWeg = knopf(tr("Rückzug zurücknehmen …"), w);
    m_rueckzugWeg->setObjectName(QStringLiteral("rueckzugWeg"));
    m_nachrueckenWeg = knopf(tr("Nachrücken zurücknehmen …"), w);
    m_nachrueckenWeg->setObjectName(QStringLiteral("nachrueckenWeg"));
    connect(m_nachrueckenWeg, &QPushButton::clicked, this, &AblaufSeite::nimmNachrueckenZurueckMitFrage);
    connect(m_rueckzugWeg, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        const Runde *r = runde();
        if (!t || !r)
            return;
        QStringList wahl;
        for (const Rundenausfall &a : r->ausfaelle)
            if (a.abTanz <= 0 && a.art != Ausfallart::Disqualifikation && !a.sperre) {
                const Starter *s = starterMitNummer(*m_k.v, *t, a.startnummer);
                wahl << QStringLiteral("%1 %2").arg(a.startnummer).arg(s ? paarName(*s) : QString());
            }
        QString wer = wahl.value(0);
        if (wahl.size() > 1) {
            bool ok = false;
            wer = QInputDialog::getItem(this, tr("Rückzug zurücknehmen"), starterText(*m_k.v, *t, tr("Paar")), wahl, 0, false, &ok);
            if (!ok)
                return;
        }
        nimmRueckzugZurueckMitFrage(wer.section(QLatin1Char(' '), 0, 0).toInt());
    });
    auto *rz = new QHBoxLayout;
    rz->addWidget(m_rueckzugListe, 1);
    rz->addWidget(m_rueckzugWeg, 0, Qt::AlignTop);
    rz->addWidget(m_nachrueckenWeg, 0, Qt::AlignTop);
    l->addLayout(rz);
    l->addStretch();
    // Der Schritt rollt als Ganzes.
    for (QWidget *feld : std::initializer_list<QWidget *>{m_vorgabe, m_gruppen, m_wertungsverfahren, m_eingabeart})
        feld->installEventFilter(m_radsperre);
    connect(m_wertungsverfahren, &QComboBox::activated, this, &AblaufSeite::waehleWertungsverfahren);
    connect(m_ajsFestlegung, &QPushButton::clicked, this, [this] { ajsDialog(AjsDialogSeite::Festlegung); });
    connect(m_vorgabe, &QSpinBox::valueChanged, this, [this](int n) {
        if (m_fuellt)
            return;
        if (Runde *r = runde()) {
            if (Turnier *t = turnier(); !r->beendet.empty()) { // mit „Zurück“ noch einmal hier: eine Korrektur
                unterlagenVeraltet(*t);
                vermerkeKorrektur(*t, t->ablauf.runde, jetzt(), satz("Kreuzvorgabe"), std::to_string(r->zuQualifizieren), std::to_string(n));
            }
            r->zuQualifizieren = n;
            gibPhaseFrei(*r); // Vorgabe geändert: Phase neu ableiten (z. B. General Look)
            zeigeVorgabehinweis();
            geaendert();
            aktualisiereStatus();
        }
    });
    connect(m_eingabeart, &QComboBox::activated, this, &AblaufSeite::waehleEingabe);
    connect(m_losen, &QPushButton::clicked, this, [this] {
        if (lose(m_gruppen->value()))
            fokusNachSchritt();
    });
    connect(m_extern, &QAction::triggered, this, [this] {
        if (!m_runden)
            return;
        m_runden->zeige(m_turnier);
        m_runden->waehleRunde(turnier() ? turnier()->ablauf.runde : -1);
        m_runden->externKnopf();
        aktualisiere();
    });
    // Im Reiter der laufenden Runde steht diese Seite; der Neubeginn der RundenSeite ist deshalb hier.
    connect(m_neuBeginnen, &QAction::triggered, this, [this] {
        if (!m_runden)
            return;
        m_runden->zeige(m_turnier);
        m_runden->ersteRundeKnopf();
        aktualisiere();
    });
    connect(m_nachruecken, &QAction::triggered, this, &AblaufSeite::nachrueckDialog);
    connect(m_rueckzug, &QAction::triggered, this, &AblaufSeite::rueckzugDialog);
    return w;
}

QWidget *AblaufSeite::baueWertung()
{
    auto *w = new QWidget(this);
    auto *seite = new QVBoxLayout(w);
    // Testmodus (kern/testmodus.h): nur bei Veranstaltungen „Test: …“ sichtbar.
    m_testleiste = new QWidget(w);
    auto *testLayout = new QHBoxLayout(m_testleiste);
    testLayout->setContentsMargins(0, 0, 0, 0);
    auto *testHinweis = new QLabel(tr("<b>TESTMODUS</b>"), m_testleiste);
    testHinweis->setObjectName(QStringLiteral("warnung"));
    m_zufall = knopf(tr("Offene Wertungen zufällig ausfüllen"), m_testleiste);
    m_zufall->setToolTip(tr("Füllt alle noch offenen Zettel dieser Runde mit zufälligen Wertungen. "
                            "Schon eingetragene Wertungen bleiben."));
    testLayout->addWidget(testHinweis);
    testLayout->addWidget(m_zufall);
    testLayout->addStretch();
    seite->addWidget(m_testleiste);
    connect(m_zufall, &QPushButton::clicked, this, &AblaufSeite::fuelleZufaellig);
    m_ansichtLeiste = new QWidget(w);
    auto *ansicht = new QHBoxLayout(m_ansichtLeiste);
    ansicht->setContentsMargins(0, 0, 0, 0);
    ansicht->setSpacing(0);
    m_zurErfassung = knopf(tr("Erfassung"), m_ansichtLeiste);
    m_zuDigis = knopf(tr("Digis"), m_ansichtLeiste);
    m_zuDigis->setObjectName(QStringLiteral("zuDigis"));
    for (QPushButton *k : {m_zurErfassung, m_zuDigis}) {
        k->setCheckable(true);
        k->setAutoExclusive(true);
        ansicht->addWidget(k);
    }
    ansicht->addStretch();
    m_ansichtLeiste->hide();
    seite->addWidget(m_ansichtLeiste);
    connect(m_zurErfassung, &QPushButton::clicked, this, [this] { zeigeDigiAnsicht(false); });
    connect(m_zuDigis, &QPushButton::clicked, this, [this] { zeigeDigiAnsicht(true); });
    m_klassischeWertung = new QWidget(w);
    auto *l = new QVBoxLayout(m_klassischeWertung);
    l->setContentsMargins(0, 0, 0, 0);
    seite->addWidget(m_klassischeWertung, 1);
    m_sperrHinweis = new QLabel(m_klassischeWertung);
    m_sperrHinweis->setObjectName(QStringLiteral("warnung"));
    m_sperrHinweis->setWordWrap(true);
    m_sperrHinweis->hide();
    l->addWidget(m_sperrHinweis);
    m_paarungen = new QLabel(m_klassischeWertung);
    m_paarungen->setObjectName(QStringLiteral("paarungen"));
    m_paarungen->setWordWrap(true);
    m_paarungen->hide();
    l->addWidget(m_paarungen);
    m_ajsWertung = new QWidget(w);
    auto *ajsLayout = new QVBoxLayout(m_ajsWertung);
    ajsLayout->setContentsMargins(0, 0, 0, 0);
    m_ajsErfassen = knopf(tr("Wertungen erfassen …"), m_ajsWertung); // Hauptaktion des Schritts
    m_ajsErfassen->setObjectName(QStringLiteral("ajsErfassen"));
    m_ajsErfassen->setToolTip(tr("Öffnet den ersten offenen Zettel"));
    m_ajsErfassen->setMinimumSize(m_ajsErfassen->sizeHint() + QSize(32, 10));
    auto *aktionen = new QHBoxLayout;
    aktionen->addWidget(m_ajsErfassen);
    aktionen->addStretch();
    m_ajsKopf = new QLabel(m_ajsWertung);
    m_ajsKopf->setWordWrap(true);
    m_ajsStand = new QTableWidget(m_ajsWertung);
    m_ajsStand->setObjectName(QStringLiteral("ajsStand"));
    m_ajsStand->setAccessibleName(tr("Stand der Zettel je Wertungsrichter und Tanz"));
    m_ajsStand->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ajsStand->setSelectionMode(QAbstractItemView::SingleSelection);
    m_ajsStand->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_ajsStand->horizontalHeader()->setSectionsClickable(false);
    m_ajsStand->verticalHeader()->setSectionsClickable(false);
    ajsLayout->addLayout(aktionen);
    ajsLayout->addWidget(m_ajsKopf);
    ajsLayout->addWidget(m_ajsStand, 1);
    ajsLayout->addStretch();
    seite->addWidget(m_ajsWertung, 1);
    connect(m_ajsErfassen, &QPushButton::clicked, this, [this] { ajsDialog(AjsDialogSeite::Erfassung); });
    // Doppelklick oder Eingabe; bei fremder Bearbeitungssperre ist der Knopf gesperrt, dann auch hier nichts.
    connect(m_ajsStand, &QTableWidget::cellActivated, this, [this](int zeile, int spalte) {
        const QTableWidgetItem *i = m_ajsStand->item(zeile, spalte);
        if (!i || !m_ajsErfassen->isEnabled())
            return;
        const int wr = i->data(Qt::UserRole).toInt();
        ajsDialog(AjsDialogSeite::Erfassung, wr, spalte);
    });
    m_wertungStapel = new Seitenstapel(w);
    // Zettel je Wertungsrichter
    auto *zw = new QWidget(w);
    auto *zl = new QVBoxLayout(zw);
    zl->setContentsMargins(0, 0, 0, 0);
    auto *kopf = new QHBoxLayout;
    m_zettelLeiste = new ZettelLeiste(zw);
    m_zettelName = new QLabel(zw);
    m_zettelName->setObjectName(QStringLiteral("zettelname"));
    m_zettelFertig = new QCheckBox(tr("Zettel vollständig"), zw);
    // B21: Kürzel auch hier, nicht nur im Hilfe-Menü.
    m_zettelFertig->setToolTip(zettelKuerzel());
    m_zettelFertig->setFocusPolicy(Qt::TabFocus); // nach einem Klick bleibt die Tastatur auf dem Zettel
    kopf->addWidget(m_zettelLeiste);
    kopf->addSpacing(abstand::kKlein);
    kopf->addWidget(m_zettelName);
    m_zettelSeite = new QLabel(zw);
    m_zettelSeite->setObjectName(QStringLiteral("hinweis"));
    kopf->addSpacing(abstand::kKlein);
    kopf->addWidget(m_zettelSeite);
    kopf->addStretch(1);
    kopf->addWidget(m_zettelFertig);
    // Tastenhilfe auf Abruf statt als Dauertext unter dem Zettel (Text setzt fuelleZettel).
    m_tastenhilfe = knopf(QStringLiteral("?"), zw);
    m_tastenhilfe->setObjectName(QStringLiteral("tastenhilfe"));
    m_tastenhilfe->setFocusPolicy(Qt::TabFocus);
    m_tastenhilfe->setAccessibleName(tr("Tasten für die Eingabe"));
    m_tastenhilfe->setMaximumWidth(m_tastenhilfe->sizeHint().height());
    kopf->addWidget(m_tastenhilfe);
    connect(m_tastenhilfe, &QPushButton::clicked, this, [this] {
        QToolTip::showText(m_tastenhilfe->mapToGlobal(QPoint(0, m_tastenhilfe->height())), m_tastenhilfe->toolTip(), m_tastenhilfe);
    });
    m_zettel = new ZettelTabelle(zw);
    m_zettel->setAccessibleName(tr("Wertungszettel des ausgewählten Wertungsrichters"));
    m_zettelStand = new QLabel(zw);
    m_zettelStand->setObjectName(QStringLiteral("hinweis"));
    m_zettelStand->setWordWrap(true);
    m_zettelGruppen = new QLabel(tr("Achtung: Zettel sind nach Gruppen gedruckt, hier gilt die Reihenfolge der Startnummern"), zw);
    m_zettelGruppen->setObjectName(QStringLiteral("warnung"));
    m_zettelGruppen->setWordWrap(true); // eigene Zeile: in der Kopfzeile würde das Fenster zu breit
    zl->addLayout(kopf);
    zl->addWidget(m_zettelGruppen);
    zl->addWidget(m_zettel, 1);
    zl->addWidget(m_zettelStand);
    // Kreuzsummen
    m_summen = new EingabeTabelle(w);
    m_summen->setAccessibleName(tr("Kreuzsummen der Paare"));
    m_summen->setColumnCount(3);
    m_summen->setHorizontalHeaderLabels({tr("Nr."), tr("Paar"), tr("Kreuzsumme")});
    m_summen->verticalHeader()->hide();
    m_summen->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_wertungStapel->addWidget(zw);
    auto *sw = new QWidget(w);
    auto *sl = new QVBoxLayout(sw);
    sl->setContentsMargins(0, 0, 0, 0);
    m_summenStand = new QLabel(sw);
    m_summenStand->setObjectName(QStringLiteral("hinweis"));
    m_summenStand->setWordWrap(true);
    sl->addWidget(m_summen, 1);
    sl->addWidget(m_summenStand);
    m_wertungStapel->addWidget(sw);
    // Alle Wertungsrichter nebeneinander: nach jedem Tanz, Kreuzsummen je Zettel
    m_maske = new Tanzmaske([this] { return Tanzmaske::Daten{m_k.v, turnier(), runde()}; }, m_papier, w);
    m_wertungStapel->addWidget(m_maske);
    connect(m_maske, &Tanzmaske::wertEingegeben, this, [this](int starter, int tanz, int spalte, int wert) {
        if (!setzeWertung(starter, tanz, spalte, wert)) {
            m_maske->zeige();
            m_maske->melde(tr("Nur Ansicht: nichts eingetragen"));
            return;
        }
        m_maske->zeige();
        aktualisiereStatus();
    });
    connect(m_maske, &Tanzmaske::summeEingegeben, this, [this](int starter, int spalte, int summe) {
        Turnier *t = turnier();
        Runde *r = runde();
        if (!t || !r)
            return;
        if (m_nurAnsicht) {
            QApplication::beep();
            m_maske->melde(tr("Nur Ansicht: nichts eingetragen"));
            return;
        }
        const int id = effektiveWertungsrichter(*t, *r)[static_cast<size_t>(spalte)], nr = r->startnummern[static_cast<size_t>(starter)];
        if (!chairFreigabe(this, *m_k.v, *t, *r, id)) {
            m_maske->zeige();
            return;
        }
        const Wertungsrichter *w = findeWertungsrichter(*m_k.v, id);
        auto text = [](int x) { return x < 0 ? satz("leer") : std::to_string(x); };
        vermerkeKorrektur(*t, t->ablauf.runde, jetzt(), satz("Kreuzsumme Nr. %1 auf Zettel %2", nr, w && !w->kennung.empty() ? w->kennung : wrKennung(spalte)),
                          text(zettelsumme(*r, id, nr)), text(summe));
        setzeZettelsumme(*t, *r, id, nr, summe);
        wertungGeaendert();
        geaendert();
        m_maske->zeige();
        aktualisiereStatus();
    });
    connect(m_maske, &Tanzmaske::zettelUebernommen, this, [this](int wrId, int tanz) {
        Turnier *t = turnier();
        Runde *r = runde();
        if (!t || !r)
            return;
        if (m_nurAnsicht) {
            QApplication::beep();
            m_maske->melde(tr("Nur Ansicht: nichts eingetragen"));
            return;
        }
        uebernehmeTanzzettel(*t, *r, wrId, tanz);
        m_papier.uebernommen(*t, wrId, tanz);
        geaendert();
        m_maske->zeige();
        aktualisiereStatus();
    });
    connect(m_maske, &Tanzmaske::fertig, this, [this] {
        const Runde *r = runde();
        if (r && r->eingabeart == Eingabeart::Kreuzsumme && summenWeichenAb())
            m_maske->melde(tr("Alle Zettel sind erfasst, die Kreuzzahl weicht wie bestätigt ab. Weiter mit „%1“ (%2→).")
                               .arg(m_weiter->text().remove(QStringLiteral(" ›")), strgPlus()), false);
        else
            m_maske->melde(tr("Alle Zettel sind erfasst. Weiter mit „%1“ (%2→).").arg(m_weiter->text().remove(QStringLiteral(" ›")), strgPlus()), false);
        if (m_weiter->isEnabled()) {
            m_weiter->setFocus();
            m_schrittUhr.start(); // die nächste Eingabetaste darf nicht versehentlich auswerten
        }
    });
    // Die Liste der Vermerke und „Vermerk entfernen“ erscheinen erst mit dem ersten Vermerk.
    auto *knoepfe = new QHBoxLayout;
    m_ausfallPaar = m_sonderMenue->addAction(tr("Ausfall / Disqualifikation …"));
    m_ausfallPaar->setObjectName(QStringLiteral("ausfallPaar"));
    // R2-UX-2: Vorkommnisse nicht erst am Turnierende, solange man sie noch weiß.
    m_vorkommnis = m_sonderMenue->addAction(tr("Vorkommnis notieren …"));
    m_vorkommnis->setObjectName(QStringLiteral("vorkommnis"));
    connect(m_vorkommnis, &QAction::triggered, this, [this] {
        Turnier *t = turnier();
        if (!t)
            return;
        const QString titel = tr("Vorkommnis notieren"), feld = tr("Besonderes Vorkommnis (steht im Turnierbericht):");
        const QString text = (m_text ? m_text(titel, feld) : QInputDialog::getMultiLineText(this, titel, feld)).trimmed();
        t = turnier(); // während des Dialogs kann das Netz den Stand ersetzt haben
        if (!t || text.isEmpty())
            return;
        std::string &alle = t->ablauf.vorkommnisse;
        alle += (alle.empty() ? "" : "\n") + text.toStdString();
        t->ablauf.berichtErstellt = false;
        geaendert();
        aktualisiereStatus();
    });
    m_nichtAngetreten = m_sonderMenue->addAction(tr("Nicht angetreten …"));
    m_kreuzeUmsetzen = m_sonderMenue->addAction(tr("Kreuze umsetzen …"));
    m_kreuzeUmsetzen->setObjectName(QStringLiteral("kreuzeUmsetzen"));
    m_schritt = m_sonderMenue->addAction(tr("Schrittbegrenzung …"));
    m_verwarnung = m_sonderMenue->addAction(tr("Verwarnung …"));
    m_verwarnung->setObjectName(QStringLiteral("verwarnung"));
    connect(m_verwarnung, &QAction::triggered, this, &AblaufSeite::verwarnungDialog);
    m_trick = m_sonderMenue->addAction(tr("Trickbegrenzung …"));
    m_trick->setObjectName(QStringLiteral("trickbegrenzung"));
    m_relegation = m_sonderMenue->addAction(tr("Relegation …"));
    m_relegation->setObjectName(QStringLiteral("relegation"));
    m_relegation->setToolTip(tr("Wer bei dieser Meisterschaft um die Startplätze in der 1. Bundesliga tanzt (TSO I 24.5, 25.5)"));
    connect(m_relegation, &QAction::triggered, this, [this] { relegationDialog(); });
    m_wrAusfall = m_sonderMenue->addAction(tr("Wertungsrichter: Ausfall / Tausch …"));
    m_wrAusfall->setObjectName(QStringLiteral("wrAusfall"));
    m_wrWechselZurueck = m_sonderMenue->addAction(tr("Ausfall / Tausch eines Wertungsrichters zurücknehmen …"));
    connect(m_wrWechselZurueck, &QAction::triggered, this, &AblaufSeite::nimmWrWechselZurueck);
    connect(m_sonderMenue, &QMenu::aboutToShow, this, &AblaufSeite::aktualisiereSonderfaelle);
    auto *weg = m_vermerkWeg = knopf(tr("Vermerk entfernen …"), w);
    knoepfe->addWidget(weg);
    knoepfe->addStretch();
    m_ausfaelle = new QListWidget(w);
    m_ausfaelle->setAccessibleName(tr("Vermerke dieser Runde"));
    m_ausfaelle->setMaximumHeight(70);
    m_papierwahl = new QWidget(w);
    m_papierwahl->setObjectName(QStringLiteral("papierwahl"));
    auto *papier = new Umbruchzeile(m_papierwahl);
    m_papierText = new QLabel(m_papierwahl);
    m_papierText->setObjectName(QStringLiteral("papierfrage"));
    papier->addWidget(m_papierText);
    m_papierJa = knopf(tr("Ja (J)"), m_papierwahl);
    m_papierNein = knopf(tr("Nein (N)"), m_papierwahl);
    for (QPushButton *k : {m_papierJa, m_papierNein}) {
        k->setFocusPolicy(Qt::TabFocus); // nach einem Klick bleibt die Tastatur auf dem Zettel
        papier->addWidget(k);
        connect(k, &QPushButton::clicked, this, [this, k] {
            if (const int nr = papierfrage(); nr > 0)
                beantworte(nr, k == m_papierJa);
        });
    }
    for (QWidget *x : std::initializer_list<QWidget *>{m_zettel, m_maske->tabelle(), m_maske->schnelleingabe()})
        x->installEventFilter(this);
    m_papierwahl->hide();
    l->addWidget(m_papierwahl);
    l->addWidget(m_wertungStapel, 1);
    l->addWidget(m_ausfaelle);
    l->addLayout(knoepfe);
    connect(m_zettelLeiste, &ZettelLeiste::gewaehlt, this, [this] {
        m_zettelGeaendert = m_abweichungGemeldet = m_strgUebernimmt = m_tasteZuviel = m_bisEnde = false;
        m_zettel->setzeUeberallUebernehmen(false);
        fuelleZettel();
    });
    connect(m_zettelLeiste, &ZettelLeiste::geklickt, this, &AblaufSeite::waehleWertungsrichter);
    connect(m_zettel, &ZettelTabelle::wertGeaendert, this, &AblaufSeite::zettelWert);
    connect(m_zettel, &ZettelTabelle::fertigUndWeiter, this, &AblaufSeite::zettelFertigUndWeiter);
    connect(m_zettel, &ZettelTabelle::blaettern, this, &AblaufSeite::blaettereWertungsrichter);
    connect(m_zettel, &ZettelTabelle::amZettelende, this, &AblaufSeite::zettelEnde);
    connect(m_zettel, &ZettelTabelle::letztesFeld, this, [this] {
        m_bisEnde = true;
        pruefeNachEingabe(-1);
    });
    connect(&Zettelausdrucke::hier(), &Zettelausdrucke::gedruckt, this, [this](int turnierId, int ri) {
        const Turnier *t = turnier();
        if (!t || t->id != turnierId || t->ablauf.runde != ri)
            return;
        m_papier.vergissAntworten(*t); // auf dem neuen Ausdruck fehlt, wer inzwischen ausgefallen ist
        if (t->ablauf.schritt == Ablaufschritt::Wertung)
            zeigePapierwahl();
    });
    connect(m_zettel, &ZettelTabelle::zuvielGetippt, this, [this] {
        const Turnier *t = turnier();
        const Runde *r = runde();
        m_tasteZuviel = t && r && !istPlatzierungsrunde(*r) && !m_papier.ohneZeile(*t, *r).empty();
    });
    connect(m_zettel, &ZettelTabelle::ohneZeileGetippt, this, [this](int zeile) {
        m_zettelStand->setText(tr("⚠ Nr. %1 tanzt hier nicht, nichts eingetragen. Steht die Nummer auf diesem Zettel? F8 fragt neu.")
                                   .arg(runde()->startnummern[static_cast<size_t>(zeile)]));
        m_zettelStand->setVisible(true);
    });
    connect(m_zettel, &ZettelTabelle::kennungGewaehlt, this, [this](QChar k) {
        const Turnier *t = turnier();
        const Runde *r = runde();
        const auto ids = t && r ? effektiveWertungsrichter(*t, *r) : std::vector<int>{};
        const int n = m_zettelLeiste->anzahl();
        for (int i = 1; i <= n; ++i) { // mehrere mit demselben Buchstaben: der nächste
            const int z = (m_zettelLeiste->index() + i) % n;
            const Wertungsrichter *w = findeWertungsrichter(*m_k.v, m_zettelLeiste->id(z));
            const auto s = std::find(ids.begin(), ids.end(), m_zettelLeiste->id(z)) - ids.begin();
            if (qs(w && !w->kennung.empty() ? w->kennung : wrKennung(static_cast<int>(s))).startsWith(k, Qt::CaseInsensitive)) {
                if (z == m_zettelLeiste->index())
                    break; // liegt schon da: nicht wieder von vorn anfangen
                waehleWertungsrichter(z);
                return;
            }
        }
        QApplication::beep();
    });
    connect(m_zettel, &ZettelTabelle::ungueltigerPlatz, this, [this](int platz) {
        QApplication::beep(); // der Blick ist auf dem Papier
        m_zettelStand->setText(tr("Platz %1 gibt es nicht, nur 1 bis %2").arg(platz).arg(m_zettel->rowCount()));
        m_zettelStand->setVisible(true);
    });
    connect(m_zettel, &QTableWidget::currentCellChanged, this, [this] { zeigeZettelseite(); });
    connect(m_summen, &EingabeTabelle::eingabe, this, &AblaufSeite::summeWeiter);
    connect(m_zettelFertig, &QCheckBox::toggled, this, [this](bool an) {
        Runde *r = runde();
        if (m_fuellt || !r)
            return;
        if (an && zettelLeer()) {
            QApplication::beep();
            fuelleZettel();
            m_zettelStand->setText(tr("Noch kein Kreuz eingetragen"));
            m_zettelStand->setVisible(true);
            return;
        }
        if (an && papierfrage() > 0) {
            fuelleZettel();
            meldePapierfrage();
            return;
        }
        if (!an && !chairFreigabe(this, *m_k.v, *turnier(), *r, m_zettelLeiste->gewaehlteId())) {
            fuelleZettel();
            return;
        }
        if (an && !m_strgUebernimmt && (zettelVeraltet() || !zettelEndeOffen().isEmpty() || !ausfallkreuze(*turnier(), *r, m_zettelLeiste->gewaehlteId()).empty())) { // der zweite Klick übernimmt
            fuelleZettel();
            meldeAbweichung();
            return;
        }
        setzeZettelErfasst(*r, m_zettelLeiste->gewaehlteId(), an);
        for (int d = 0; an && d < static_cast<int>(effektiveTaenze(*turnier(), *r).size()); ++d)
            m_papier.uebernommen(*turnier(), m_zettelLeiste->gewaehlteId(), d);
        geaendert();
        aktualisiereStatus();
        fuelleZettel();
    });
    connect(m_summen, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *i) {
        Runde *r = runde();
        if (m_fuellt || !r || i->column() != 2)
            return;
        if (!chairFreigabe(this, *m_k.v, *turnier(), *r, 0)) {
            QMetaObject::invokeMethod(this, [this] { aktualisiere(); }, Qt::QueuedConnection);
            return;
        }
        const size_t z = static_cast<size_t>(i->row());
        if (r->kreuzsummen.size() < r->startnummern.size())
            r->kreuzsummen.resize(r->startnummern.size(), -1);
        bool ok = false;
        const Turnier *t = turnier();
        const QString text = i->text().trimmed();
        const int n = text.toInt(&ok);
        // Mehr als ein Kreuz je Wertungsrichter und Tanz gibt es nicht: Tippfehler gleich zeigen, nicht werten.
        const int hoechstens = static_cast<int>(effektiveWertungsrichter(*t, *r).size() * effektiveTaenze(*t, *r).size());
        const bool gilt = text.isEmpty() || (ok && n >= 0 && n <= hoechstens);
        if (z < r->kreuzsummen.size()) {
            auto wert = [](int x) { return x < 0 ? satz("leer") : std::to_string(x); };
            const int neu = gilt && ok ? n : -1;
            vermerkeKorrektur(*turnier(), t->ablauf.runde, jetzt(), satz("Kreuzsumme Nr. %1", r->startnummern[z]), wert(r->kreuzsummen[z]), wert(neu));
            r->kreuzsummen[z] = neu;
        }
        {
            const QSignalBlocker sperre(m_summen);
            i->setBackground(gilt ? QBrush() : QBrush(markierung(Farbrolle::Fehler, 70)));
            i->setToolTip(gilt ? QString() : tr("Keine gültige Kreuzsumme: erlaubt sind 0 bis %1.").arg(hoechstens));
        }
        zeigeSummenstand();
        if (!gilt)
            m_summenStand->setText(QStringLiteral("⚠ ") + tr("Nr. %1:").arg(r->startnummern[z]) + QLatin1Char(' ') + i->toolTip());
        if (!gilt || (n > 0 && feldDurchAusfall(*r, 0, static_cast<int>(z))))
            QApplication::beep();
        wertungGeaendert();
        geaendert();
        aktualisiereStatus();
    });
    connect(m_ausfallPaar, &QAction::triggered, this, &AblaufSeite::ausfallDialog);
    connect(m_nichtAngetreten, &QAction::triggered, this, &AblaufSeite::nichtAngetretenDialog);
    connect(m_kreuzeUmsetzen, &QAction::triggered, this, &AblaufSeite::kreuzeUmsetzenDialog);
    connect(m_schritt, &QAction::triggered, this, &AblaufSeite::schrittDialog);
    connect(m_trick, &QAction::triggered, this, &AblaufSeite::trickDialog);
    connect(weg, &QPushButton::clicked, this, [this] {
        Runde *r = runde();
        int z = m_ausfaelle->currentRow();
        if (z < 0 && m_ausfaelle->count() == 1)
            z = 0; // ein einziger Vermerk braucht keine Auswahl
        if (!r || z < 0) {
            if (r)
                meldung(tr("Vermerk entfernen"), tr("Bitte zuerst den Vermerk in der Liste anklicken."));
            return;
        }
        const int na = static_cast<int>(r->ausfaelle.size());
        if (z >= na) { // Zeilen nach den Ausfällen: Schritt-, dann Trickvermerke
            if (z - na < static_cast<int>(r->schrittvermerke.size())) {
                const int nr = r->schrittvermerke[static_cast<size_t>(z - na)].startnummer;
                if (frage(tr("Vermerk entfernen"),
                          tr("Der Vermerk wegen Schrittbegrenzung für Nr. %1 wird entfernt.").arg(nr)
                              + tr("\n\nDie Rücknahme wird im Turnierbericht vermerkt. Fortfahren?"),
                          tr("Entfernen")))
                    entferneSchrittvermerkFuer(nr);
            } else if (const auto k = static_cast<std::size_t>(z - na) - r->schrittvermerke.size(); k < r->trickvermerke.size()) {
                const Trickvermerk x = r->trickvermerke[k];
                if (frage(tr("Vermerk entfernen"),
                          (x.disqualifikation ? tr("Die Disqualifikation von Nr. %1 wegen Trickbegrenzung wird zurückgenommen.")
                                              : tr("Die Verwarnung von Nr. %1 wegen Trickbegrenzung wird zurückgenommen."))
                                  .arg(x.startnummer)
                              + tr("\n\nDie Rücknahme wird im Turnierbericht vermerkt. Fortfahren?"),
                          tr("Zurücknehmen")))
                    entferneTrickvermerkFuer(turnier()->ablauf.runde, x.startnummer);
            } else if (const auto w = k - r->trickvermerke.size(); w < r->verwarnungen.size()) {
                const Verwarnung x = r->verwarnungen[w];
                if (frage(tr("Vermerk entfernen"),
                          tr("Die Verwarnung von Nr. %1 wird zurückgenommen.").arg(x.startnummer)
                              + tr("\n\nDie Rücknahme wird im Turnierbericht vermerkt. Fortfahren?"),
                          tr("Zurücknehmen"))) {
                    r->verwarnungen.erase(r->verwarnungen.begin() + static_cast<std::ptrdiff_t>(w));
                    vermerke(*turnier(), jetzt(), "Turnierleitung", satz("Nr. %1: Verwarnung zurückgenommen (%2)", x.startnummer, x.grund));
                    geaendert();
                    fuelleWertung();
                    aktualisiereStatus();
                }
            }
            return;
        }
        // Rücknahme mit Rückfrage und Vermerk: Die Zeile im Turnierbericht verschwindet mit dem
        // Eintrag, die Entscheidung selbst gehört aber in den Bericht (TSO C 16.3.2, C 19.2).
        Turnier *t = turnier();
        const Rundenausfall weg = r->ausfaelle[static_cast<size_t>(z)];
        const bool dq = weg.art == Ausfallart::Disqualifikation;
        if (t && !dq && (!weg.gruppen.empty() || std::any_of(r->nachgerueckt.begin(), r->nachgerueckt.end(), [&](const Nachruecker &x) { return x.fuer == weg.startnummer; }))) {
            nimmRueckzugZurueckMitFrage(weg.startnummer); // Platz in der Auslosung zurück, der Nachrücker geht
            fokusErfassung();
            return;
        }
        if (!t || !frage(dq ? tr("Disqualifikation zurücknehmen") : tr("Ausfall zurücknehmen"),
                         (dq ? tr("Die Disqualifikation von Nr. %1 wird zurückgenommen; das Paar wird wieder gewertet.")
                             : tr("Der Ausfall von Nr. %1 wird zurückgenommen; das Paar wird wieder gewertet."))
                                 .arg(weg.startnummer)
                             + tr("\n\nDie Rücknahme wird im Turnierbericht vermerkt. Fortfahren?"),
                         tr("Zurücknehmen")))
            return;
        std::string grund;
        if (dq) { // wie beim Eintragen: Entscheidung mit Begründung (C 19.2)
            const QString titel = tr("Disqualifikation zurücknehmen"), feld = tr("Begründung (steht im Turnierbericht):");
            grund = (m_text ? m_text(titel, feld) : QInputDialog::getText(this, titel, feld)).trimmed().toStdString();
            if (grund.empty()) {
                meldung(titel, tr("Ohne Begründung bleibt die Disqualifikation bestehen."));
                return;
            }
        }
        const std::string name = rundenName(*t, t->ablauf.runde);
        r->ausfaelle.erase(r->ausfaelle.begin() + z);
        wertungGeaendert();
        vermerke(*t, jetzt(), "Ausfall",
                 dq ? satz("%1: Disqualifikation von Nr. %2 (%3) zurückgenommen. Begründung: %4", name, weg.startnummer, weg.begruendung.empty() ? "–" : weg.begruendung, grund)
                    : satz("%1: Ausfall von Nr. %2 zurückgenommen.", name, weg.startnummer));
        geaendert();
        fuelleWertung();
        aktualisiereStatus();
        fokusErfassung();
    });
    connect(m_wrAusfall, &QAction::triggered, this, &AblaufSeite::wrAusfallDialog);
    return w;
}

QWidget *AblaufSeite::baueQualifikation()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    m_quali = new QTableWidget(w);
    m_quali->setColumnCount(5);
    m_quali->setHorizontalHeaderLabels({tr("Platz"), tr("Nr."), tr("Paar"), tr("Kreuze"), tr("Ergebnis")});
    m_quali->verticalHeader()->hide();
    m_quali->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    auto *form = new QFormLayout;
    m_schnittWahl = new QComboBox(w);
    m_begruendung = new QLineEdit(w);
    m_schnittInfo = new QLabel(w);
    m_schnittInfo->setObjectName(QStringLiteral("hinweis"));
    m_schnittInfo->setWordWrap(true);
    form->addRow(tr("Nächste Runde"), m_schnittWahl);
    m_begruendungZeile = new QLabel(tr("Begründung"), w);
    m_begruendungZeile->setBuddy(m_begruendung);
    form->addRow(m_begruendungZeile, m_begruendung);
    l->addWidget(m_quali, 1);
    l->addLayout(form);
    l->addWidget(m_schnittInfo);
    auto *hoffnung = new Umbruchzeile; // beim ersten Anzeigen zählen noch alle fünf Knöpfe zur Fensterbreite
    m_hoffnung = knopf(tr("Hoffnungsrunde …"), w);
    m_hoffnungWeg = knopf(tr("Hoffnungsrunde zurücknehmen …"), w);
    hoffnung->addWidget(m_hoffnung);
    hoffnung->addWidget(m_hoffnungWeg);
    m_finale = knopf(tr("Kleines und Großes Finale …"), w);
    m_finaleWeg = knopf(tr("Kleines Finale zurücknehmen …"), w);
    m_redance = knopf(tr("Redance am Schnitt …"), w);
    m_redance->setToolTip(tr("Paare mit gleich vielen Kreuzen am Schnitt noch einmal platzieren lassen, getanzt oder auf dem Papier"));
    hoffnung->addWidget(m_finale);
    hoffnung->addWidget(m_finaleWeg);
    hoffnung->addWidget(m_redance);
    connect(m_finale, &QPushButton::clicked, this, [this] { legeFinaleFest(); });
    connect(m_finaleWeg, &QPushButton::clicked, this, &AblaufSeite::nimmFinaleWeg);
    connect(m_redance, &QPushButton::clicked, this, &AblaufSeite::redance);
    hoffnung->addStretch();
    l->addLayout(hoffnung);
    connect(m_hoffnung, &QPushButton::clicked, this, [this] { legeHoffnungsrundeFest(); });
    connect(m_hoffnungWeg, &QPushButton::clicked, this, &AblaufSeite::nimmHoffnungsrundeWeg);
    connect(m_schnittWahl, &QComboBox::activated, this,
            [this] { waehleSchnitt(m_schnittWahl->currentData().toInt()); });
    connect(m_begruendung, &QLineEdit::textEdited, this, [this](const QString &s) {
        if (Runde *r = runde()) {
            r->schnittBegruendung = s.trimmed().toStdString();
            geaendert();
            aktualisiereStatus();
        }
    });
    return w;
}

QWidget *AblaufSeite::baueErgebnis()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    m_ergebnis = new ErgebnisTabelle(w);
    auto *stich = knopf(tr("Stichrunde um Platz 1 …"), w);
    m_stichKnopf = stich; // Hinweis je Regelwerksfassung (F7a) in fuelleSchritt
    m_meisterStichKnopf = knopf(tr("Stichrunde Meisterschaftsqualifikation …"), w);
    m_meisterStichKnopf->setToolTip(tr("Gleichstand über den letzten zur Meisterschaft berechtigenden Platz (TSO F I 6.5.6)"));
    m_stichStand = new QLabel(w);
    m_stichStand->setObjectName(QStringLiteral("hinweis"));
    m_stichStand->setWordWrap(true);
    auto *z = new QHBoxLayout;
    z->addWidget(stich);
    z->addWidget(m_meisterStichKnopf);
    m_stichWeg = m_sonderMenue->addAction(tr("Stichrunde entfernen …"));
    m_stichWeg->setToolTip(tr("Eine irrtümlich angesetzte, nicht getanzte oder nach einer Korrektur überholte Stichrunde "
                                   "entfernen. Der Grund kommt in den Turnierbericht."));
    // D 5.5.6: Erfassungsmaske für Aufstiege durch Beschluss (F I 7.2.4).
    m_beschluss = new QAction(tr("Aufstieg durch Beschluss …"), this);
    m_beschluss->setObjectName(QStringLiteral("aufstiegDurchBeschluss"));
    z->addStretch();
    l->addWidget(m_ergebnis, 1);
    l->addWidget(m_stichStand);
    m_beschlussHinweis = new QLabel(w);
    m_beschlussHinweis->setObjectName(QStringLiteral("hinweis"));
    m_beschlussHinweis->setWordWrap(true);
    l->addWidget(m_beschlussHinweis);
    m_teilErgebnis = new QLabel(w);
    m_teilErgebnis->setObjectName(QStringLiteral("teilergebnis"));
    m_teilErgebnis->setTextFormat(Qt::RichText);
    m_teilErgebnis->setWordWrap(true);
    m_teilErgebnis->setVisible(false);
    l->addWidget(m_teilErgebnis);
    l->addLayout(z);
    connect(stich, &QPushButton::clicked, this, [this] { stichrunde(true); });
    connect(m_meisterStichKnopf, &QPushButton::clicked, this, [this] { stichrunde(false); });
    connect(m_stichWeg, &QAction::triggered, this, [this] { stichrundeEntfernen(); });
    connect(m_beschluss, &QAction::triggered, this, &AblaufSeite::beschlussDialog);
    return w;
}

void AblaufSeite::stichrundeEntfernen()
{
    Turnier *t = turnier();
    if (!t || t->stichrunden.empty())
        return;
    const QString titel = tr("Stichrunde entfernen");
    // Überholte zuerst, sonst die zuletzt angesetzte.
    std::size_t i = t->stichrunden.size() - 1;
    for (std::size_t k = 0; k < t->stichrunden.size(); ++k)
        if (stichrundeUeberholt(*t, t->stichrunden[k]))
            i = k;
    const Stichrunde &s = t->stichrunden[i];
    QStringList nr;
    for (int n : s.startnummern)
        nr << QString::number(n);
    const QString welche = s.zweck == Stichrundenzweck::PlatzEins       ? tr("Stichrunde um Platz %1").arg(std::max(1, s.platzVon))
                           : s.zweck == Stichrundenzweck::Qualifikation ? tr("Platzierungsrunde zur Qualifikation")
                           : s.zweck == Stichrundenzweck::Relegation    ? tr("Platzierungsrunde zur Relegation")
                           : s.zweck == Stichrundenzweck::Schnitt       ? tr("Redance am Schnitt")
                                                                        : tr("Stichrunde Meisterschaftsqualifikation");
    const QString frageText = tr("%1 (Nr. %2) samt ihren Wertungen entfernen? Bitte den Grund angeben:")
                                  .arg(welche, nr.join(QStringLiteral(", ")));
    const QString grund = (m_text ? m_text(titel, frageText) : QInputDialog::getText(this, titel, frageText)).trimmed();
    if (grund.isEmpty())
        return;
    entferneStichrunde(*t, static_cast<int>(i), jetzt(), grund.toStdString());
    geaendert();
    aktualisiere();
}

void AblaufSeite::relegationDialog()
{
    Turnier *t = turnier();
    if (!t)
        return;
    const QString titel = tr("Relegation");
    QStringList alt;
    for (int n : t->relegation)
        alt << QString::number(n);
    const QString frageText = tr("Startnummern der Formationen auf Platz 7 und 8 der 1. Bundesliga und Platz 2 und 3 der beiden 2. Bundesligen, mit Komma getrennt:");
    bool ok = true;
    const QString text = m_text ? m_text(titel, frageText)
                                : QInputDialog::getText(this, titel, frageText, QLineEdit::Normal, alt.join(QStringLiteral(", ")), &ok);
    if (!ok)
        return;
    std::vector<int> nummern;
    QStringList fremd;
    for (const QString &x : text.split(QRegularExpression(QStringLiteral("[^0-9]+")), Qt::SkipEmptyParts)) {
        const int n = x.toInt();
        if (std::none_of(t->meldungen.begin(), t->meldungen.end(), [n](const Meldung &m) { return m.startnummer == n && m.status != Meldestatus::Abgemeldet; }))
            fremd << x;
        else if (std::find(nummern.begin(), nummern.end(), n) == nummern.end())
            nummern.push_back(n);
    }
    if (!fremd.isEmpty()) {
        meldung(titel, tr("Nicht gemeldet: Nr. %1. Es wurde nichts geändert.").arg(fremd.join(QStringLiteral(", "))));
        return;
    }
    std::sort(nummern.begin(), nummern.end());
    if (nummern == t->relegation)
        return;
    const auto liste = [](const std::vector<int> &l) {
        std::string s;
        for (int n : l)
            s += (s.empty() ? "" : ", ") + std::to_string(n);
        return s.empty() ? std::string("–") : s;
    };
    vermerke(*t, jetzt(), "Turnierleitung", satz("Teilnehmer der Relegation: Nr. %1 (vorher %2)", liste(nummern), liste(t->relegation)));
    t->relegation = nummern;
    unterlagenVeraltet(*t);
    geaendert();
    aktualisiere();
}

void AblaufSeite::stichrunde(bool platzEins)
{
    Turnier *t = turnier();
    if (!t)
        return;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const Stichrundenanlass a = platzEins ? stichrundeUmPlatzEins(*t, regeln) : stichrundeZurMeisterschaft(*t, regeln);
    const Stichrundenzweck zweck = a.zweck;
    const bool qualifikation = zweck == Stichrundenzweck::Qualifikation; // JMC, TSO I 21.3
    int index = a.moeglich ? -1 : stichrundeIndex(*t, zweck);
    if (platzEins && !a.moeglich) // mehrere möglich (Formation): die erste noch nicht ausgewertete
        for (std::size_t i = 0; i < t->stichrunden.size(); ++i)
            if (t->stichrunden[i].zweck == zweck && !werteStichrundeImTurnier(*t, t->stichrunden[i], regeln).auswertbar) {
                index = static_cast<int>(i);
                break;
            }
    const int platz = a.moeglich ? a.platz.von : index >= 0 ? t->stichrunden[static_cast<std::size_t>(index)].platzVon : 1;
    const QString titel = platzEins ? tr("Stichrunde um Platz %1").arg(std::max(1, platz))
                          : qualifikation ? tr("Platzierungsrunde zur Qualifikation")
                          : zweck == Stichrundenzweck::Relegation ? tr("Platzierungsrunde zur Relegation") : tr("Stichrunde Meisterschaftsqualifikation");
    // Nach den Regeln des Ablaufs angeordnet, keine Wahl des Veranstalters (Formation G I 15.4).
    const bool pflicht = platzEins && !stichrundeNachWahl(*t, regeln);
    if (index < 0) {
        if (!a.moeglich) {
            meldung(titel, regelsatz(a.grund));
            return;
        }
        QStringList nr;
        for (int n : a.startnummern)
            nr << QString::number(n);
        std::string durch;
        if (pflicht) {
            if (!frage(titel, (a.siegerDisqualifiziert ? tr("Der Sieger ist disqualifiziert. Nach dem Regelwerk tanzen die beiden Nächsten um Platz %1 (Nr. %2). Jetzt ansetzen?")
                                                       : tr("Platz %1 ist geteilt (Nr. %2). Das Regelwerk sieht dafür eine Stichrunde vor. Jetzt ansetzen?"))
                                  .arg(a.siegerDisqualifiziert ? QStringLiteral("1") : qs(platzText(a.platz)), nr.join(QStringLiteral(", "))),
                       tr("Stichrunde ansetzen")))
                return;
            durch = "Regelwerk";
        } else if (platzEins) {
            const QString wer = qs(zustaendigFuerPlatzEins(regeln));
            const auto wahl = frageGleichstand(titel, tr("Platz 1 ist auch nach Regel 11 geteilt (Nr. %1).\n\nÜber Stichrunde oder geteilten Platz "
                                 "entscheidet: %2 (%3).\n\nHat %2 eine Stichrunde angeordnet?")
                                  .arg(nr.join(QStringLiteral(", ")), wer, qs(tsoFundstelle(regeln, Fundstelle::GleichstandPlatzEins))));
            if (wahl == Gleichstandwahl::Abbruch)
                return; // nur weggeklickt: keine Entscheidung, also auch kein Vermerk
            if (wahl == Gleichstandwahl::Geteilt) {
                vermerke(*t, jetzt(), "Stichrunde", gleichstandPlatzEinsVermerk(regeln));
                t->ablauf.platzGeteilt = a.startnummern;
                unterlagenVeraltet(*t); // im gedruckten Bericht fehlt die Entscheidung
                geaendert();
                aktualisiere();
                return;
            }
            durch = wer.toStdString();
        } else if (zweck == Stichrundenzweck::Relegation) {
            if (!frage(titel, tr("Nr. %1 sind in derselben Runde ausgeschieden oder teilen den Platz, frei sind noch %2 Startplätze in der 1. Bundesliga. "
                                 "Nach TSO I 21.3 entscheidet eine Platzierungsrunde. Das Ergebnis der Meisterschaft bleibt davon unberührt. "
                                 "Jetzt ansetzen?")
                                  .arg(nr.join(QStringLiteral(", "))).arg(a.freiePlaetze),
                       tr("Platzierungsrunde ansetzen")))
                return;
        } else if (qualifikation) {
            if (!frage(titel, tr("Die letzten berechtigten Plätze fallen in die Ausgeschiedenen einer Runde (Platz %1, noch %2 berechtigt). "
                                 "Nach TSO I 21.3 entscheiden darüber nicht die Kreuze: Nr. %3 tanzen eine Platzierungsrunde, und ihr Ergebnis "
                                 "ändert die Plätze. Jetzt ansetzen?")
                                  .arg(qs(platzText(a.platz))).arg(a.freiePlaetze).arg(nr.join(QStringLiteral(", "))),
                       tr("Platzierungsrunde ansetzen")))
                return;
        } else if (!frage(titel, tr("Gleichstand über den letzten berechtigten Platz (Nr. %1, Platz %2, noch %3 berechtigt). "
                                    "Die Stichrunde ist Pflicht (%4). Jetzt ansetzen?")
                                     .arg(nr.join(QStringLiteral(", ")), qs(platzText(a.platz)))
                                     .arg(a.freiePlaetze)
                                     .arg(qs(tsoFundstelle(regeln, Fundstelle::StichrundePflicht))),
                          tr("Stichrunde ansetzen"))) {
            return;
        }
        std::string fehler;
        // Los der WR-Gruppen (Formation, TSO G I 18.1)
        const std::uint64_t startwert = m_losung ? std::uint64_t{(*m_losung)()} : static_cast<std::uint64_t>(QRandomGenerator::global()->generate64());
        if (!legeStichrundeAn(*t, a, jetzt(), durch, regeln, &fehler, startwert)) {
            meldung(titel, kernText(fehler));
            return;
        }
        // Erst Zettel drucken und tanzen, dann erfassen: der Knopf heißt jetzt „Stichrunde erfassen …“.
        geaendert();
        aktualisiere();
        return;
    }
    // F I 6.5.6: Seit einer Korrektur geht es um andere Paare oder Plätze; ihre Wertung hilft nicht weiter.
    if (zweck == Stichrundenzweck::Meisterschaft && stichrundeUeberholt(*t, t->stichrunden[static_cast<std::size_t>(index)])) {
        meldung(titel, regelsatz(a.grund) + QStringLiteral("\n\n") + tr("Entfernen: „Sonderfall …“ › „Stichrunde entfernen …“."));
        return;
    }
    erfasseStichrunde(index, titel);
}

void AblaufSeite::erfasseStichrunde(int index, const QString &titel)
{
    Turnier *t = turnier();
    if (!t || index < 0 || index >= static_cast<int>(t->stichrunden.size()))
        return;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const std::string vorher = stichrundenText(*t, t->stichrunden[static_cast<std::size_t>(index)], regeln);
    const auto ausVorher = vorher.empty() ? std::vector<std::string>() : stichrundenausfallSaetze(*t, t->stichrunden[static_cast<std::size_t>(index)]);
    StichrundenDialog d(*m_k.v, *t, t->stichrunden[static_cast<std::size_t>(index)], regeln, this);
    // Steht der Ausfall im Verlauf und ist dort nicht wieder zurückgenommen?
    const auto vermerkt = [](const Turnier &x, const std::string &satz, const std::string &zurueck) {
        const auto &l = x.ablauf.vermerke;
        const auto letzter = std::find_if(l.rbegin(), l.rend(), [&](const Vermerk &e) { return e.text == satz || e.text == zurueck; });
        return letzter != l.rend() && letzter->text == satz;
    };
    const auto zurueckgenommen = [](int nr) { return satz("Nr. %1: Ausfall in der Stichrunde zurückgenommen.", nr); };
    const auto ausfallSatz = [](const Turnier &x, Stichrunde s, const Rundenausfall &a) {
        s.ausfaelle = {a};
        const auto l = stichrundenausfallSaetze(x, s);
        return l.empty() ? std::string() : l.front();
    };
    // Jeder Platz ist sofort gespeichert, auch eine halbe Stichrunde; sie gilt erst als offen, bis alles da ist.
    const int turnierId = t->id;
    const auto speichere = [&, this](const Stichrunde &s) {
        Turnier *x = turnier();
        if (!x || x->id != turnierId || index >= static_cast<int>(x->stichrunden.size()))
            return;
        const Stichrunde bisher = std::exchange(x->stichrunden[static_cast<std::size_t>(index)], s);
        // Die Rücknahme gleich vermerken: Danach fehlen Plätze, und ein Ergebnis zum Vermerken kommt vielleicht erst später.
        for (const Rundenausfall &a : bisher.ausfaelle)
            if (std::none_of(s.ausfaelle.begin(), s.ausfaelle.end(), [&](const Rundenausfall &b) { return b.startnummer == a.startnummer; })
                && vermerkt(*x, ausfallSatz(*x, bisher, a), zurueckgenommen(a.startnummer)))
                vermerke(*x, jetzt(), "Stichrunde", zurueckgenommen(a.startnummer));
        unterlagenVeraltet(*x);
        geaendert();
    };
    d.setzeSofortspeicher(speichere);
    const bool uebernommen = fuehreAus(d);
    if (uebernommen || d.geaendert()) {
        speichere(d.stichrunde());
        t = turnier();
        if (!t)
            return;
        const std::string erg = stichrundeUnvollstaendig(*t, d.stichrunde(), regeln).empty() ? stichrundenText(*t, d.stichrunde(), regeln) : std::string();
        const auto aus = stichrundenausfallSaetze(*t, d.stichrunde());
        const bool neuerAusfall = std::ranges::any_of(d.stichrunde().ausfaelle, [&](const Rundenausfall &a) {
            return !vermerkt(*t, ausfallSatz(*t, d.stichrunde(), a), zurueckgenommen(a.startnummer));
        });
        if (!erg.empty() && (erg != vorher || aus != ausVorher || neuerAusfall)) { // nur ansehen gibt keinen zweiten Vermerk
            vermerke(*t, jetzt(), "Stichrunde", erg);
            for (const std::string &x : aus)
                vermerke(*t, jetzt(), "Stichrunde", x);
            geaendert();
        }
        if (erneuterUploadNoetig(*t, regeln)) {
            t->ablauf.esvErstellt = false; // steht damit wieder unter „noch offen“
            meldung(tr("Ergebnis noch einmal hochladen"),
                    tr("Das Endergebnis wurde vor dieser Stichrunde an die ESV gegeben. Es muss jetzt zwingend noch einmal hochgeladen werden. "
                       "Die ESV nimmt es bis zu vier Stunden lang an, solange es dort nicht bestätigt ist."));
        }
    }
    aktualisiere();
}

bool AblaufSeite::ajsDialog(AjsDialogSeite seite, int wertungsrichterId, int tanz)
{
    Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || !istAjsRunde(*r))
        return false;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const int ri = t->ablauf.runde;
    AjsRundenDialog d(*m_k.v, *t, ri, regeln, this, seite);
    d.setzeRedanceErfassen([&regeln](const Veranstaltung &v, const Turnier &x, Stichrunde &s, QWidget *eltern) {
        StichrundenDialog sd(v, x, s, regeln, eltern);
        if (!fuehreAus(sd))
            return false;
        s = sd.stichrunde();
        return true;
    });
    if (seite == AjsDialogSeite::Erfassung) {
        // Wie gedruckt, alle Tänze eines Wertungsrichters: der erste Zettel, auf dem noch etwas fehlt.
        const int taenze = static_cast<int>(effektiveTaenze(*t, *r).size());
        for (int id : effektiveWertungsrichter(*t, *r))
            for (int i = 0; i < taenze && wertungsrichterId == 0; ++i)
                if (ajsGruppeVon(r->ajs, id) >= 0 && !ajsAusgefallen(r->ajs, id) 
                    && (!ajsZettelstand(*t, *r, id, i).vollstaendig() || !ajsUnklareWerte(*t, *r, id, i).empty())) {
                    wertungsrichterId = id;
                    tanz = i;
                    break;
                }
        if (wertungsrichterId != 0)
            d.waehleZettel(wertungsrichterId, tanz);
        d.zumErstenOffenen(); // gleich tippen können
        d.erfassung()->setFocus();
    }
    AjsRunde beginn = r->ajs;
    // Wertungen liegen nicht nur im Dialog: jeder Wert geht gleich in die Veranstaltung, wie beim Kreuzzettel.
    const int turnierId = t->id;
    d.setzeSofortspeicher([this, &beginn, turnierId, ri](const AjsRunde &stand, int tz, int nr, int id) {
        Turnier *jetzt = turnier();
        if (!jetzt || jetzt->id != turnierId || ri >= static_cast<int>(jetzt->runden.size())
            || !istAjsRunde(jetzt->runden[static_cast<std::size_t>(ri)]))
            return false;
        const Runde &lr = jetzt->runden[static_cast<std::size_t>(ri)];
        AjsRunde &ziel = jetzt->runden[static_cast<std::size_t>(ri)].ajs;
        if (!chairFreigabe(QApplication::activeWindow(), *m_k.v, *jetzt, lr, id))
            return false;
        unterlagenVeraltet(*jetzt);
        {
            const auto &ids = effektiveWertungsrichter(*jetzt, lr);
            const int w = static_cast<int>(std::find(ids.begin(), ids.end(), id) - ids.begin());
            const int s = static_cast<int>(std::find(lr.startnummern.begin(), lr.startnummern.end(), nr) - lr.startnummern.begin());
            auto werte = [&](const AjsRunde &a) {
                if (id < 0)
                    return ajsPunkteText(ajsAbzug(a, tz, nr));
                const AjsEintrag *e = ajsWertung(a, tz, nr, id);
                if (!e)
                    return satz("leer");
                int bis = kAjsWerteHoechstens;
                while (bis > 1 && ajsWert(e, bis - 1) < 0)
                    --bis;
                std::string l;
                for (int i = 0; i < bis; ++i)
                    l += (i ? " / " : "") + (ajsWert(e, i) < 0 ? satz("leer") : ajsWertText(ajsWert(e, i), a.regeln, i));
                return l;
            };
            const auto &taenze = effektiveTaenze(*jetzt, lr);
            vermerkeKorrektur(*jetzt, ri, this->jetzt(),
                              id < 0 ? satz("Abzug, %1, Nr. %2", taenze[static_cast<std::size_t>(tz)], nr) : wertungsfeld(*m_k.v, *jetzt, lr, w, tz, s),
                              werte(ziel), werte(stand));
        }
        for (AjsRunde *a : {&ziel, &beginn}) { // auch „beginn“: sonst gälte der eigene Wert später als eingetroffen
            if (id < 0) {
                std::string grund;
                for (const auto &x : stand.abzuege)
                    if (x.tanz == tz && x.startnummer == nr)
                        grund = x.grund;
                setzeAjsAbzug(*a, tz, nr, ajsAbzug(stand, tz, nr), grund);
            } else if (const AjsEintrag *e = ajsWertung(stand, tz, nr, id)) {
                setzeAjsWerte(*a, tz, nr, id, {e->wert1, e->wert2, e->wert3, e->wert4, e->wert5});
            }
        }
        geaendert();
        return true;
    });
    if (!fuehreAus(d)) {
        aktualisiere(); // erfasste Wertungen sind schon gespeichert
        if (seite == AjsDialogSeite::Erfassung)
            fokusAjs();
        return false;
    }
    // Nicht sofort gespeicherte Eingaben zu abgegebenen Wertungen: nur mit der Chairperson (WDSF 1.1).
    if (t = turnier(); t && ri < static_cast<int>(t->runden.size()) && ri < static_cast<int>(d.turnier().runden.size())) {
        const AjsRunde &neu = d.turnier().runden[static_cast<std::size_t>(ri)].ajs;
        const auto gleich = [](const auto &a, const auto &b, auto wert) {
            return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&](const auto &x, const auto &y) { return wert(x) == wert(y); });
        };
        if (!gleich(neu.wertungen, beginn.wertungen,
                    [](const AjsEintrag &e) { return std::tuple(e.tanz, e.startnummer, e.wertungsrichterId, e.wert1, e.wert2, e.wert3, e.wert4, e.wert5); })
            || !gleich(neu.abzuege, beginn.abzuege, [](const AjsAbzug &a) { return std::tuple(a.tanz, a.startnummer, a.tausendstel, a.grund); }))
            for (int id : effektiveWertungsrichter(*t, t->runden[static_cast<std::size_t>(ri)]))
                if (!chairFreigabe(this, *m_k.v, *t, t->runden[static_cast<std::size_t>(ri)], id)) {
                    aktualisiere();
                    return false;
                }
    }
    // Der Dialog arbeitet auf einer Kopie: Digi-Bögen, die inzwischen eintrafen, nicht überschreiben.
    t = turnier();
    if (t && ri < static_cast<int>(t->runden.size()))
        d.uebernehmeEingetroffene(beginn, t->runden[static_cast<std::size_t>(ri)].ajs);
    return uebernehmeAjs(d);
}

AblaufSeite::Folgerunde AblaufSeite::frageFolgerunde(int ri, const std::vector<int> &soll)
{
    Turnier *t = turnier();
    if (!t || ri + 1 >= static_cast<int>(t->runden.size()))
        return Folgerunde::Abbruch;
    if (bestaetigeRundenErsetzen(this, m_k, *t, ri + 1, false, tr("Nächste Runde"),
                                 tr("Die schon angelegte nächste Runde hat ein anderes Starterfeld und wird neu angelegt."), m_frage, m_meldung))
        return Folgerunde::Ersetzen;
    // Ohne diese Wahl gäbe es keinen Weg zurück in die laufende Runde (z. B. nach einem Nachrücken).
    if (!frage(tr("Nächste Runde"), tr("Mit der schon angelegten Runde unverändert weitermachen? Starterfeld, Auslosung und Wertungen "
                                       "bleiben, wie sie sind. Das wird im Turnierbericht vermerkt."), tr("Runde behalten")))
        return Folgerunde::Abbruch;
    const QString titel = tr("Runde behalten"), warum = tr("Begründung (steht im Turnierbericht):");
    const QString grund = (m_text ? m_text(titel, warum) : QInputDialog::getText(this, titel, warum)).trimmed();
    if (grund.isEmpty()) {
        meldung(titel, tr("Ohne Begründung ist noch nichts entschieden. Bitte „%1“ erneut wählen.").arg(m_weiter->text().remove(QStringLiteral(" ›"))));
        return Folgerunde::Abbruch;
    }
    // Wer zu viel tanzt und wer fehlt, gehört in den Bericht (C 16.3.2).
    Runde &folge = t->runden[static_cast<size_t>(ri) + 1];
    auto ohne = [](const std::vector<int> &a, const std::vector<int> &b) {
        std::string l;
        for (int nr : a)
            if (std::find(b.begin(), b.end(), nr) == b.end())
                l += (l.empty() ? "" : ", ") + std::to_string(nr);
        return l.empty() ? std::string("–") : l;
    };
    vermerke(*t, jetzt(), "Schnitt", satz("%1 trotz abweichendem Starterfeld beibehalten (zusätzlich dabei: %2; fehlen: %3). Begründung: %4",
                                          rundenName(*t, ri + 1), ohne(folge.startnummern, soll), ohne(soll, folge.startnummern), grund.toStdString()));
    folge.feldBehalten = soll; // entschieden: dieselbe Abweichung nicht noch einmal fragen
    return Folgerunde::Behalten;
}

bool AblaufSeite::uebernehmeAjs(const AjsRundenDialog &d)
{
    Turnier *t = turnier();
    if (!t)
        return false;
    const int ri = t->ablauf.runde;
    bool naechsteRunde = d.rundenIndex() != ri;
    // Eine Korrektur darf die schon begonnene Folgerunde nicht still löschen: Bei gleichem Feld geht es mit ihr weiter,
    // sonst dieselbe Rückfrage samt Sicherung wie nach Kreuzrunden.
    auto wahl = Folgerunde::Ersetzen;
    if (naechsteRunde && ri + 1 < static_cast<int>(t->runden.size())) {
        const Runde &neu = d.turnier().runden[static_cast<std::size_t>(ri) + 1];
        const Runde &da = t->runden[static_cast<std::size_t>(ri) + 1];
        wahl = feldPasst(da, neu.startnummern) && istPlatzierungsrunde(da) == istPlatzierungsrunde(neu) ? Folgerunde::Behalten
                                                                                                        : frageFolgerunde(ri, neu.startnummern);
        t = turnier(); // nach der Sicherung neu holen
        if (!t)
            return false;
        naechsteRunde = wahl != Folgerunde::Abbruch;
    }
    const bool bisherige = wahl != Folgerunde::Ersetzen;
    const std::vector<Runde> alte = bisherige ? t->runden : std::vector<Runde>();
    // Der Dialog rechnet auf einer Kopie vom Öffnen; Vermerke, Unterlagen und Ablauf schreibt inzwischen der Sofortspeicher.
    Turnierablauf ablauf = std::move(t->ablauf);
    *t = d.turnier();
    t->ablauf = std::move(ablauf);
    if (bisherige) {
        Runde &r = t->runden[static_cast<std::size_t>(ri)];
        const Runde &vorher = alte[static_cast<std::size_t>(ri)];
        r.phase = vorher.phase;
        r.phasentyp = vorher.phasentyp;
        r.schnappschuss = vorher.schnappschuss;
        if (!naechsteRunde)
            r.schnitt = vorher.schnitt;
        t->runden.resize(static_cast<std::size_t>(ri) + 1);
        t->runden.insert(t->runden.end(), alte.begin() + ri + 1, alte.end());
    }
    unterlagenVeraltet(*t);
    const std::string zeit = jetzt();
    auto texte = d.vermerke();
    if (wahl == Folgerunde::Abbruch)
        texte.resize(std::min(texte.size(), d.vermerkeVorFolgerunde())); // auch der Gleichstand ist damit nicht entschieden
    else if (bisherige && d.rundenIndex() != ri && !texte.empty())
        texte.pop_back(); // „Folgerunde angelegt“ stimmt hier nicht
    for (const auto &x : texte)
        vermerke(*t, zeit, "AJS", x);
    if (bisherige && naechsteRunde && alte[static_cast<std::size_t>(ri)].schnitt != t->runden[static_cast<std::size_t>(ri)].schnitt)
        vermerke(*t, zeit, "AJS", satz("AJS: %1 Paare kommen weiter, die schon angelegte Runde bleibt", t->runden[static_cast<std::size_t>(ri)].schnitt));
    if (naechsteRunde) {
        Runde &alt = t->runden[static_cast<std::size_t>(ri)];
        if (alt.beendet.empty())
            alt.beendet = zeit;
        t->ablauf.runde = ri + 1;
        t->ablauf.schritt = Ablaufschritt::Rundenermittlung;
    }
    const int id = t->id;
    geaendert();
    aktualisiere();
    if (!naechsteRunde && t->ablauf.schritt == Ablaufschritt::Wertung)
        fokusAjs();
    if (naechsteRunde && m_k.rundeAbgeschlossen) // AJS-Runde entschieden, nächste Runde angelegt
        m_k.rundeAbgeschlossen(id);
    return true;
}

QWidget *AblaufSeite::baueEnde()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    auto *form = new QFormLayout;
    m_zuschauer = new QSpinBox(w);
    m_zuschauer->setObjectName(QStringLiteral("zuschauer"));
    m_zuschauer->setRange(0, 100000);
    m_vorkommnisse = new QPlainTextEdit(w);
    m_vorkommnisse->setPlaceholderText(tr("für den Turnierbericht"));
    m_vorkommnisse->setMaximumHeight(80);
    // Aufgabe 5 / TSO D 7.2: Unterschriften nur bei papierhafter Durchführung. Im Normalfall
    // gehen die Unterlagen in die ESV; Turnierleiter und Beisitzer signieren dort digital.
    m_papierhaft = new QCheckBox(tr("Papierhafte Durchführung"), w);
    m_papierhaft->setObjectName(QStringLiteral("papierhaft"));
    m_papierhaft->setToolTip(tr("Nur ankreuzen, wenn das Turnier ausnahmsweise papierhaft durchgeführt wird. Dann "
                                "verlangt TSO D 7.2 die Unterschriften von Turnierleiter und Beisitzer unter den "
                                "Turnierunterlagen."));
    m_unterschrieben = new QCheckBox(tr("Unterlagen von Turnierleiter und Beisitzer unterschrieben"), w);
    m_eingesandt = new QCheckBox(tr("Wertungszettel zur Einsendung bereitgelegt"), w);
    m_genehmigt = new QCheckBox(tr("Abweichende Zahl der Wertungsrichter genehmigt"), w);
    form->addRow(tr("Zuschauer"), m_zuschauer);
    form->addRow(tr("Vorkommnisse"), m_vorkommnisse);
    m_offen = new QListWidget(w);
    m_offen->setAccessibleName(tr("Offene Punkte vor dem Abschluss"));
    m_offen->setSelectionMode(QAbstractItemView::NoSelection);
    // B20: kein inneres Scrollen; die Höhe folgt der Zahl der Punkte (fuelleEnde).
    m_offen->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_offen->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_offen->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_offen->setResizeMode(QListView::Adjust); // sonst bleiben die Zeilen beim Verkleinern breit und die Knöpfe rutschen hinaus
    m_offen->viewport()->installEventFilter(new Breitenwache([this] {
        passeOffeneAn();
        // R4-FL-1: Die Zeilen behalten sonst die alte Breite; neu anordnen geht erst, wenn die Liste die neue kennt.
        QTimer::singleShot(0, m_offen, [this] { m_offen->doItemsLayout(); });
    }, m_offen));
    m_wiederOeffnen = knopf(tr("Korrektur: Turnier wieder öffnen …"), w);
    // B20: „Trotzdem abschließen …“ links neben dem (gesperrten) Hauptknopf; sichtbar nur
    // am Turnierende mit offenen Punkten. Ein normaler Knopf, damit der Weg zu finden ist,
    // aber weder Hauptaktion noch Standardknopf; der Abschluss verlangt eine Begründung.
    m_trotzdem = new QPushButton(tr("Trotzdem abschließen …"), this); // sitzt in der unteren Leiste (Konstruktor)
    m_trotzdem->setObjectName(QStringLiteral("trotzdemAbschliessen"));
    m_trotzdem->setAutoDefault(false);
    m_trotzdem->setDefault(false);
    m_trotzdem->setToolTip(tr("Abschluss trotz offener Punkte. Verlangt eine Begründung; sie steht mit den "
                              "offenen Punkten im Turnierbericht."));
    m_trotzdem->setVisible(false);
    // Reihenfolge der Arbeit: erst die Angaben, die in den Turnierbericht gehören, dann die offenen Punkte.
    // Nach dem Drucken geändert, wäre der Bericht wieder offen.
    l->addLayout(form);
    l->addWidget(m_papierhaft);
    l->addSpacing(abstand::kKlein);
    l->addWidget(m_offen);
    l->addSpacing(abstand::kKlein);
    l->addWidget(m_unterschrieben);
    l->addWidget(m_eingesandt);
    l->addWidget(m_genehmigt);
    l->addStretch(1);
    m_esvDatei = knopf(tr("ESV-Ergebnisdatei speichern …"), w);
    m_esvDatei->setToolTip(tr("Speichert die Datei nur; es wird nichts gesendet."));
    auto *z = new QHBoxLayout;
    z->addWidget(m_wiederOeffnen);
    z->addStretch();
    z->addWidget(m_esvDatei);
    l->addLayout(z);
    connect(m_esvDatei, &QPushButton::clicked, this, [this] {
        if (Turnier *t = turnier(); t && m_k.esvDatei)
            m_k.esvDatei(m_turnier, t->ablauf.zustand == Ablaufzustand::Ausgefallen);
    });
    connect(m_zuschauer, &QSpinBox::valueChanged, this, [this](int n) {
        if (Turnier *t = turnier(); t && !m_fuellt && berichtsangabeErlaubt()) {
            t->ablauf.zuschauer = n;
            berichtsangabeGeaendert();
        }
    });
    connect(m_vorkommnisse, &QPlainTextEdit::textChanged, this, [this] {
        if (Turnier *t = turnier(); t && !m_fuellt && berichtsangabeErlaubt()) {
            t->ablauf.vorkommnisse = m_vorkommnisse->toPlainText().toStdString();
            berichtsangabeGeaendert();
        }
    });
    auto haken = [this](QCheckBox *c, bool Turnierablauf::*feld) {
        connect(c, &QCheckBox::toggled, this, [this, feld](bool an) {
            // Unterschrieben wird auch nach dem Abschluss.
            if (Turnier *t = turnier(); t && !m_fuellt && (feld == &Turnierablauf::unterschrieben || berichtsangabeErlaubt())) {
                t->ablauf.*feld = an;
                geaendert();
                fuelleEnde();
                aktualisiereStatus();
            }
        });
    };
    haken(m_papierhaft, &Turnierablauf::papierhaft);
    haken(m_unterschrieben, &Turnierablauf::unterschrieben);
    haken(m_eingesandt, &Turnierablauf::zettelZurEinsendung);
    connect(m_genehmigt, &QCheckBox::toggled, this, [this](bool an) {
        Turnier *t = turnier();
        if (!t || m_fuellt || !berichtsangabeErlaubt())
            return;
        // Wie in der Prüfung vor dem Start: mit „wer, wann“ und Vermerk.
        if (!an) {
            widerrufeGenehmigungWrZahl(*t, jetzt());
        } else {
            const QString titel = tr("Genehmigung"), feld = tr("Genehmigt durch, am:");
            const QString durch = m_text ? m_text(titel, feld) : QInputDialog::getText(this, titel, feld);
            if (Turnier *u = turnier(); u && !durch.trimmed().isEmpty())
                bestaetigeGenehmigungWrZahl(*u, jetzt(), durch.trimmed().toStdString(), regelnDesTurniers(*m_k.v, *u));
        }
        geaendert();
        fuelleEnde();
        aktualisiereStatus();
    });
    connect(m_trotzdem, &QPushButton::clicked, this, [this] {
        Turnier *t = turnier();
        if (!t)
            return;
        const QString titel = tr("Trotzdem abschließen");
        const QString frageText = tr("Begründung für den Abschluss trotz offener Punkte (steht im Turnierbericht):");
        // R2-UX-6: „OK“ ohne Text liefert auch einen Null-String; abgebrochen hat nur, wer nicht „OK“ gedrückt hat.
        bool ok = true;
        const QString grund = m_text ? m_text(titel, frageText) : QInputDialog::getMultiLineText(this, titel, frageText, {}, &ok);
        if (!ok || (m_text && grund.isNull()))
            return;
        if (grund.trimmed().isEmpty()) {
            meldung(titel, tr("Ohne Begründung ist ein Abschluss trotz offener Punkte nicht möglich."));
            return;
        }
        schliesseTrotzdemAb(grund);
    });
    connect(m_wiederOeffnen, &QPushButton::clicked, this, [this] {
        Turnier *t = turnier();
        if (!t)
            return;
        const QString grund = m_text ? m_text(tr("Korrektur"), tr("Grund der Korrektur:"))
                                     : QInputDialog::getText(this, tr("Korrektur"), tr("Grund der Korrektur:"));
        if (grund.isNull())
            return;
        if (grund.trimmed().isEmpty()) {
            meldung(tr("Korrektur"), tr("Bitte den Grund angeben, er steht im Turnierbericht."));
            return;
        }
        oeffneTurnierWieder(*t, jetzt(), grund.toStdString());
        geaendert();
        aktualisiere();
    });
    return w;
}

// --- Hilfen -----------------------------------------------------------------------

Ablaufkontext AblaufSeite::kontext() const { return kontextFuer(*m_k.v, turnier(), m_k.regelwerk); }

Ablaufkontext AblaufSeite::kontextFuer(const Veranstaltung &v, const Turnier *t, const Regelwerk *regelwerk)
{
    Ablaufkontext k;
    if (t && verbandDesTurniers(*t) != Verband::DTV)
        regelwerk = &regelnDerVeranstaltung(v, verbandDesTurniers(*t)); // `regelwerk` ist das des DTV
    if (t && regelwerk)
        if (const Wettbewerbsart *w = regelwerk->wettbewerbsart(t->wettbewerbsart.empty() ? "Einzel" : t->wettbewerbsart)) {
            k.wettbewerbsart = w;
            k.sollWertungsrichter = w->sollWertungsrichter(t->turnierform);
        }
    k.abschluss.sollAnzahlWertungsrichter = k.sollWertungsrichter;
    k.abschluss.aufstiegBerechnen = v.aufstiegBerechnen;
    k.abschluss.aufstiegstabelleGeladen = false;
    k.abschluss.datensicherung = true;
    return k;
}

QString AblaufSeite::weiterText(Ablaufschritt schritt, bool trotzdem)
{
    switch (schritt) {
    case Ablaufschritt::Pruefung: return trotzdem ? tr("Trotzdem beginnen ›") : tr("Turnier beginnen ›");
    case Ablaufschritt::Checkin: return tr("Erste Runde festlegen ›");
    case Ablaufschritt::Rundenermittlung: return tr("Wertungen erfassen ›");
    case Ablaufschritt::Wertung: return trotzdem ? tr("Trotzdem auswerten ›") : tr("Auswertung anzeigen ›");
    case Ablaufschritt::Turnierende: return tr("Turnier abschließen");
    case Ablaufschritt::Qualifikation:
    case Ablaufschritt::Endrundenergebnis: break; // hängt an der Folgerunde
    }
    return {};
}

std::string AblaufSeite::jetzt() const
{
    if (m_uhr)
        return m_uhr();
    return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
}

bool AblaufSeite::frage(const QString &titel, const QString &text, const QString &verb) const
{
    if (m_frage)
        return m_frage(titel, text);
    auto *eltern = const_cast<AblaufSeite *>(this);
    return verb.isEmpty() ? Systemmeldung::question(eltern, titel, text) == QMessageBox::Yes
                          : Systemmeldung::bestaetige(eltern, titel, text, verb);
}

QString AblaufSeite::netzhinweis() const
{
    const QString monitor = QStringLiteral("\n\n") + tr("Auf dem Saalmonitor erscheint das Ergebnis damit sofort.");
    const auto e = m_k.v ? ladeExportEinstellungen(*m_k.v) : std::nullopt;
    if (!e || !e->live || !e->hochladen)
        return monitor;
    return monitor + QStringLiteral("\n\n") + tr("Das Endergebnis geht damit ins Internet. Bitte erst nach der Siegerehrung.");
}

AblaufSeite::Gleichstandwahl AblaufSeite::frageGleichstand(const QString &titel, const QString &text) const
{
    if (m_frage)
        return m_frage(titel, text) ? Gleichstandwahl::Stichrunde : Gleichstandwahl::Geteilt;
    QMessageBox box(QMessageBox::Question, titel, text, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
                    const_cast<AblaufSeite *>(this));
    box.button(QMessageBox::Yes)->setText(tr("&Stichrunde ansetzen"));
    box.button(QMessageBox::No)->setText(tr("&Platz bleibt geteilt"));
    box.button(QMessageBox::Cancel)->setText(tr("Abbrechen"));
    box.setDefaultButton(QMessageBox::Cancel);
    box.setEscapeButton(QMessageBox::Cancel);
    switch (Systemmeldung::zeige(box, titel)) {
    case QMessageBox::Yes: return Gleichstandwahl::Stichrunde;
    case QMessageBox::No: return Gleichstandwahl::Geteilt;
    default: return Gleichstandwahl::Abbruch;
    }
}

void AblaufSeite::meldung(const QString &titel, const QString &text) const
{
    if (m_meldung)
        m_meldung(titel, text);
    else
        Systemmeldung::information(const_cast<AblaufSeite *>(this), titel, text);
}

Runde *AblaufSeite::runde() const
{
    Turnier *t = turnier();
    if (!t || t->ablauf.runde < 0 || t->ablauf.runde >= static_cast<int>(t->runden.size()))
        return nullptr;
    return &t->runden[static_cast<size_t>(t->ablauf.runde)];
}

void AblaufSeite::geaendert()
{
    if (m_k.geaendert)
        m_k.geaendert();
}

// --- Anzeigen ---------------------------------------------------------------------

void AblaufSeite::zeige(int turnier)
{
    if (turnier != m_turnier)
        m_warnungAlt.clear(); // anderes Turnier: Warnungen wieder pulsen lassen
    m_turnier = turnier;
    aktualisiere();
}

void AblaufSeite::aktualisiere()
{
    Turnier *t = turnier();
    if (!t)
        return;
    begrenzeSchritt(*t); // nur Anzeige-Stand; gespeichert wird mit der nächsten Änderung
    m_stapel->setCurrentIndex(static_cast<int>(t->ablauf.schritt));
    const bool anfang = !m_zettelAnfang.isEmpty() && m_zettelStand->text() == m_zettelAnfang;
    fuelleSchritt();
    fuelleUnterlagen();
    aktualisiereStatus();
    const std::pair jetzt = t->ablauf.schritt == Ablaufschritt::Wertung ? std::pair(t->id, t->ablauf.runde) : std::pair(-1, -1);
    const bool eintritt = jetzt != m_erfasst && jetzt.first >= 0;
    m_erfasst = jetzt;
    if (eintritt) { // nicht bei jedem Auffrischen: die Wahl gehört dem Benutzer
        m_beginnOffen = !isVisible() || m_nurAnsicht;
        beginneErfassung();
    } else if (anfang && m_zettelStand->text().isEmpty()) { // „weiter bei Nr. …“ übersteht den Abgleich mit anderen Fenstern
        m_zettelStand->setText(m_zettelAnfang);
        m_zettelStand->setVisible(true);
    }
}

// Das Turnierfenster füllt die Seite, bevor sie zu sehen ist: Fokus und Marke „weiter bei Nr. …“ kommen erst hier.
void AblaufSeite::showEvent(QShowEvent *e)
{
    Seite::showEvent(e);
    holeBeginnNach();
}

void AblaufSeite::holeBeginnNach()
{
    const Turnier *t = turnier();
    if (!m_beginnOffen || m_nurAnsicht || !isVisible() || !t || t->ablauf.schritt != Ablaufschritt::Wertung)
        return;
    m_beginnOffen = false;
    beginneErfassung();
}

void AblaufSeite::beginneErfassung()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    if (istAjsRunde(*r)) {
        fokusAjs();
        return;
    }
    if (maskeOffen()) {
        m_maske->beginne();
        if (m_maske->allesErfasst() && m_weiter->isEnabled() && m_maske->isVisible())
            m_weiter->setFocus(); // zurückgekommen: eine Taste soll keinen fertigen Zettel ändern
        return;
    }
    if (m_wertungStapel->currentIndex() == 1) { // Kreuzsummen: erstes offene Paar
        int z = 0;
        while (z < m_summen->rowCount() && !m_summen->item(z, 2)->text().isEmpty())
            ++z;
        m_summen->setCurrentCell(z < m_summen->rowCount() ? z : 0, 2);
        if (m_summen->isVisible())
            z < m_summen->rowCount() ? m_summen->setFocus() : m_weiter->setFocus();
        return;
    }
    if (m_zettelLeiste->anzahl() == 0)
        return;
    // R4-PF-1: Ein angefangener Zettel geht vor, auch wenn davor noch einer fehlt; sonst landen die nächsten Tasten dort.
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const auto angefangen = [&](int i) {
        const auto w = static_cast<size_t>(std::find(ids.begin(), ids.end(), m_zettelLeiste->id(i)) - ids.begin());
        return zettelzustand(*t, *r, m_zettelLeiste->id(i)) == Zettelzustand::Offen
               && std::any_of(r->wertungen.begin(), r->wertungen.end(), [w](const auto &tanz) {
                      return std::any_of(tanz.begin(), tanz.end(), [w](const auto &z) { return w < z.size() && z[w] != 0; });
                  });
    };
    int index = 0;
    while (index < m_zettelLeiste->anzahl() && !angefangen(index))
        ++index;
    if (index == m_zettelLeiste->anzahl()) // keiner angefangen: der erste offene
        for (index = 0; index < m_zettelLeiste->anzahl() && zettelErfasst(*t, *r, m_zettelLeiste->id(index));)
            ++index;
    const bool alleDa = index == m_zettelLeiste->anzahl();
    m_zettelLeiste->waehle(alleDa ? 0 : index);
    if (alleDa && m_weiter->isEnabled()) {
        // Zurückgekommen, alles erfasst: Eine Taste soll keinen fertigen Zettel ändern. Ein Klick wählt ihn.
        m_zettel->setCurrentCell(0, 0);
        if (m_zettel->isVisible())
            m_weiter->setFocus();
        return;
    }
    if (m_zettel->isVisible())
        beginneZettel();
    else
        m_zettel->setCurrentCell(0, 0); // anderer Reiter offen: Fokus dort lassen
}

void AblaufSeite::auffrischen()
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (t->ablauf.schritt == Ablaufschritt::Pruefung) {
        // Angefangene Eingabe „Genehmigt durch, am“ nicht verwerfen.
        const QString durch = m_genehmigungDurch->text();
        const bool frei = !m_genehmigungDurch->isReadOnly();
        fuellePruefung();
        if (frei && !m_genehmigungDurch->isReadOnly())
            m_genehmigungDurch->setText(durch);
    }
    if (t->ablauf.schritt == Ablaufschritt::Checkin)
        fuelleWrListe();
    if (t->ablauf.schritt == Ablaufschritt::Wertung)
        fuelleAjsStand();
    aktualisiereStatus();
}

namespace {
// Es gibt nichts mehr bis zur Endrunde durchzulaufen.
bool vorEndrundeFertig(const Turnier &t)
{
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen
        || t.ablauf.schritt > Ablaufschritt::Qualifikation)
        return true;
    return t.ablauf.schritt == Ablaufschritt::Wertung && t.ablauf.runde >= 0
           && t.ablauf.runde < static_cast<int>(t.runden.size())
           && istPlatzierungsrunde(t.runden[static_cast<size_t>(t.ablauf.runde)]);
}
} // namespace

void AblaufSeite::aktualisiereStart()
{
    const Turnier *t = turnier();
    const Ablaufschritt s = t->ablauf.schritt;
    const bool ehrung = s == Ablaufschritt::Endrundenergebnis || s == Ablaufschritt::Turnierende;
    m_planposition = ehrung ? positionDerRunde(*m_k.v, t->id, -1)
                     : s == Ablaufschritt::Rundenermittlung || s == Ablaufschritt::Wertung
                         ? positionDerRunde(*m_k.v, t->id, t->ablauf.runde)
                         : 0;
    const Istzeit *i = istzeitDerPosition(*m_k.v, m_planposition);
    const bool laeuft = i && !i->start.empty();
    const bool startbar = m_planposition != 0 && startHindernis(*m_k.v, m_planposition, jetzt()).empty();
    m_laeuft->setVisible(startbar);
    m_laeuftZurueck->setVisible(laeuft && t->ablauf.zustand != Ablaufzustand::Abgeschlossen);
    m_laufText->setVisible(startbar || laeuft);
    if (!startbar && !laeuft)
        return;
    const QString was = ehrung ? tr("Siegerehrung") : tr("Runde");
    m_laeuft->setText(ehrung ? tr("Start der Siegerehrung melden") : tr("Start der Runde melden"));
    m_laeuft->setToolTip(ehrung ? tr("Beginn der Siegerehrung für den Zeitplan festhalten")
                                : tr("Beim ersten Tanz drücken: hält den Beginn für den Zeitplan fest. Bei digitaler Wertung "
                                     "geschieht das mit der Freigabe von selbst."));
    if (laeuft) {
        m_laufText->setText(i->ende.empty() ? tr("▶ %1 läuft seit %2 Uhr").arg(was, qs(i->start.substr(11, 5)))
                                            : tr("✓ %1 von %2 bis %3 Uhr").arg(was, qs(i->start.substr(11, 5)), qs(i->ende.substr(11, 5))));
        return;
    }
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, m_planposition);
    std::string geplant = p->veroeffentlicht;
    if (geplant.empty()) {
        const Zeitplanrechnung e = berechneZeitplan(*m_k.v);
        geplant = e.zeit(m_planposition)->start;
    }
    m_laufText->setText(geplant.empty() ? tr("im Zeitplan") : tr("geplant um %1 Uhr").arg(qs(geplant.substr(11, 5))));
}

QString AblaufSeite::zahltext(const Hindernis &h) const
{
    QString was;
    switch (h.einheit) {
    case Hindernis::Einheit::Paare: was = starterText(*m_k.v, *const_cast<AblaufSeite *>(this)->turnier(), tr("Paare anwesend")); break;
    case Hindernis::Einheit::Zettel: was = tr("Zettel erfasst"); break;
    case Hindernis::Einheit::Kreuzsummen: was = tr("Kreuzsummen erfasst"); break;
    case Hindernis::Einheit::Taenze: was = tr("Tänze erfasst"); break;
    }
    return QStringLiteral("<span style='font-size:%1; font-weight:600'>%2</span>&nbsp; <span style='color:%3'>%4</span>")
        .arg(schriftmass(Schriftstufe::Zahl), tr("%1 von %2").arg(h.ist).arg(h.soll).toHtmlEscaped().replace(QLatin1Char(' '), QStringLiteral("&nbsp;")),
             htmlFarbe(Farbrolle::Gedaempft), was.toHtmlEscaped().replace(QLatin1Char(' '), QStringLiteral("&nbsp;")));
}

void AblaufSeite::aktualisiereStatus()
{
    Turnier *t = turnier();
    if (!t)
        return;
    aktualisiereStart();
    if (m_nurAnsicht)
        sperreSchritte(); // ein neu gefüllter Schritt schaltet seine Felder wieder ein
    zeigeWertungsansicht();
    const bool test = istTestveranstaltung(*m_k.v); // folgt dem Namen der Veranstaltung
    m_testleiste->setVisible(test);
    m_durchlauf->setVisible(test && !vorEndrundeFertig(*t));
    const Ablaufkontext k = kontext();
    QString kopf = anzeigeTitelMitForm(*m_k.v, *t, m_turnier);
    if (const Runde *r = runde(); r && t->ablauf.schritt >= Ablaufschritt::Rundenermittlung)
        kopf += starterText(*m_k.v, *t, tr(" – %1 (%2 Paare)")).arg(anzeigeRunde(*m_k.v, *t, t->ablauf.runde)).arg(antretendePaare(*r).size());
    else
        kopf += starterText(*m_k.v, *t, tr(" (%1 Paare gemeldet)")).arg(nummernErsteRunde(*t, false).size());
    m_kopf->setText(kopf);
    QStringList teile;
    for (int s = 0; s <= static_cast<int>(Ablaufschritt::Turnierende); ++s) {
        const QString name = kernText(schrittName(static_cast<Ablaufschritt>(s)));
        teile << (s == static_cast<int>(t->ablauf.schritt) ? QStringLiteral("<b>%1</b>").arg(name.toHtmlEscaped())
                                                           : QStringLiteral("<span style='color:%1'>%2</span>")
                                                                 .arg(htmlFarbe(Farbrolle::Gedaempft), name.toHtmlEscaped()));
    }
    m_leiste->setText(teile.join(QStringLiteral(" › "))); // abgeschlossen/ausgefallen sagt der Kasten darunter
    const std::vector<Startwarnung> warnungen = startwarnungen(*m_k.v, *t, k);
    QStringList h;
    for (const auto &x : schrittHinweise(*m_k.v, *t, k, jetzt())) {
        if (std::any_of(warnungen.begin(), warnungen.end(), [&](const Startwarnung &w) { return w.text == x; }))
            continue; // steht schon im Warnkasten
        h << regelsatz(x).toHtmlEscaped();
    }
    if (h.size() > 1)
        for (QString &x : h)
            x.prepend(QStringLiteral("• "));
    const bool ermittlung = t->ablauf.schritt == Ablaufschritt::Rundenermittlung;
    const QString hinweise = h.join(QStringLiteral("<br>"));
    m_hinweise->setText(ermittlung ? QString() : hinweise);
    m_hinweise->setVisible(!m_hinweise->text().isEmpty());
    m_rundenHinweise->setText(ermittlung ? hinweise : QString());
    m_rundenHinweise->setVisible(ermittlung && !h.isEmpty());
    const Hindernis hindernis = weiterHindernis(*m_k.v, *t, k);
    const std::string &grund = hindernis.text;
    const bool ende = t->ablauf.zustand == Ablaufzustand::Abgeschlossen || t->ablauf.zustand == Ablaufzustand::Ausgefallen;
    m_weiter->setEnabled(grund.empty() && !m_nurAnsicht);
    m_trotzdem->setVisible(t->ablauf.schritt == Ablaufschritt::Turnierende && !ende && !grund.empty());
    // Bleiben nur Punkte, die im Programm niemand mehr beheben kann, ist die Begründung der einzige Weg.
    bool nurMitBegruendung = false;
    if (!m_trotzdem->isHidden()) {
        const auto punkte = offeneAbschlusspunkte(abschlusslageImTurnier(*m_k.v, *t, k.abschluss));
        nurMitBegruendung = !punkte.empty() && std::none_of(punkte.begin(), punkte.end(), [](const Abschlusspunkt &p) { return p.korrigierbar; });
    }
    setzeHauptaktion(m_trotzdem, nurMitBegruendung);
    m_weiter->setVisible(!nurMitBegruendung && !ende);
    // Blau ist nur, was jetzt dran ist: nicht der Weg an einem roten Kasten, an offenen Paaren oder an
    // Kreuzsummen vorbei, die nicht aufgehen.
    const bool startfehler = t->ablauf.schritt == Ablaufschritt::Pruefung
                             && std::any_of(warnungen.begin(), warnungen.end(),
                                            [](const Startwarnung &w) { return w.schwere == Pruefhinweis::Schwere::Fehler; });
    const bool paareOffen = t->ablauf.schritt == Ablaufschritt::Checkin && t->runden.empty() && annahmen().nurAnwesendeInErsteRunde
                            && offeneAnwesenheiten(*t, regelnDesTurniers(*m_k.v, *t)) > 0;
    const bool summenFalsch = t->ablauf.schritt == Ablaufschritt::Wertung && runde() && erfassungsart(*runde()) == Erfassungsart::Kreuze
                              && runde()->eingabeart == Eingabeart::Kreuzsumme && summenWeichenAb();
    setzeHauptaktion(m_weiter, !startfehler && !paareOffen && !summenFalsch);
    // Abgeschlossen: Zurück führte in die Erfassung, Änderungen blieben ohne Vermerk (TSO C 16.3.2).
    const bool zu = t->ablauf.zustand == Ablaufzustand::Abgeschlossen;
    m_zurueck->setEnabled(t->ablauf.schritt != Ablaufschritt::Pruefung && !zu && !m_nurAnsicht);
    m_zurueck->setToolTip(zu ? tr("Das Turnier ist abgeschlossen. Zum Ändern zuerst „Korrektur: Turnier wieder öffnen …“.")
                             : tr("Auslosung und Wertungen bleiben erhalten."));
    m_ausfall->setText(t->ablauf.zustand == Ablaufzustand::Ausgefallen ? tr("Ausfall zurücknehmen …")
                                                                      : tr("Turnier fällt aus …"));
    switch (t->ablauf.schritt) {
    case Ablaufschritt::Qualifikation: m_weiter->setText(folgerundenText(*t)); break;
    case Ablaufschritt::Endrundenergebnis: {
        // Danach noch das Große Finale (Formation)? Dann dorthin.
        Turnier folge = *t;
        schrittWeiter(folge);
        m_weiter->setText(folge.ablauf.runde > t->ablauf.runde
                              ? tr("Weiter zu: %1 ›").arg(anzeigeRunde(*m_k.v, *t, folge.ablauf.runde))
                              : tr("Turnierende vorbereiten ›"));
        break;
    }
    default: m_weiter->setText(weiterText(t->ablauf.schritt, startfehler || summenFalsch)); break;
    }

    // Reparaturaktion beim Blocker: Wertungsrichter fehlen, ihre Zahl ist unzulässig oder braucht eine Genehmigung.
    const bool wrFehlt = hindernis.art == Hindernisart::Blockiert && wrZahlHindernis(*m_k.v, *t, k);
    m_wrZuteilen->setVisible(wrFehlt && m_k.wertungsrichterZuteilen);
    const auto hindernisse = t->ablauf.schritt == Ablaufschritt::Pruefung && hindernis.art == Hindernisart::Blockiert
                                 ? starthindernisse(*m_k.v, *t, k) : std::vector<Starthindernis>();
    // Nur neben dem Satz, der in der Statuszeile steht (dem ersten).
    m_starterHinzu->setVisible(!m_nurAnsicht && !hindernisse.empty() && hindernisse.front().thema == Startthema::Meldungen
                               && hindernisse.front().text == grund);
    zeigeStartwarnungen(warnungen);

    // Der Stand steht genau einmal, in einer Zeile neben „Weiter“: was fehlt oder sperrt, sonst nur Zahlen,
    // die für den nächsten Schritt zählen. Was der Knopf schon sagt, steht nicht noch einmal da.
    QString status, wort; // wort: nur für Vorlesehilfen, am Schirm trägt es das Zeichen
    QString statusZustand;
    // Die Überschrift nennt die Runde schon („Vorrunde: 3 von 50 Zetteln …“ → „3 von 50 Zetteln …“).
    QString grundText = regelsatz(grund);
    if (const QString vorn = anzeigeRundenname(qs(rundenName(*t, t->ablauf.runde))) + QStringLiteral(": "); runde() && grundText.startsWith(vorn))
        grundText = grundText.mid(vorn.size());
    if (t->ablauf.zustand == Ablaufzustand::Abgeschlossen) {
        statusZustand = QStringLiteral("erledigt");
        wort = tr("Erledigt");
        // Die gespeicherte Datei ist noch nicht übermittelt; das sagt sonst nichts mehr.
        const Abschlusslage lage = abschlusslageImTurnier(*m_k.v, *t, kontext().abschluss);
        if ((lage.esvNoetig && !lage.esvErstellt) || !lage.esvPartnerOffen.empty()) {
            statusZustand = QStringLiteral("wartet");
            wort = tr("Wartet");
            status = tr("Abgeschlossen · ESV-Ergebnisdatei noch nicht gespeichert");
        } else {
            status = lage.esvNoetig && !istTestveranstaltung(*m_k.v) ? tr("Abgeschlossen · ESV-Datei hochladen und in der ESV signieren")
                                    : tr("Das Turnier ist abgeschlossen.");
        }
    } else if (t->ablauf.zustand == Ablaufzustand::Ausgefallen) {
        statusZustand = QStringLiteral("hinweis");
        wort = tr("Ausgefallen");
        status = grundText;
    } else if (hindernis.art == Hindernisart::Wartet) {
        statusZustand = QStringLiteral("wartet");
        wort = tr("Wartet");
        status = grundText;
    } else if (hindernis.art == Hindernisart::Blockiert) {
        statusZustand = QStringLiteral("blockiert");
        wort = tr("Blockiert");
        status = grundText;
    } else {
        statusZustand = QStringLiteral("bereit");
        wort = tr("Bereit");
        // In den übrigen Schritten steht die Zahl schon in der Überschrift, Tabelle oder Auswahl.
        if (t->ablauf.schritt == Ablaufschritt::Checkin || t->ablauf.schritt == Ablaufschritt::Wertung
            || t->ablauf.schritt == Ablaufschritt::Turnierende)
            status = regelsatz(hindernis.stand);
        if (runde() && t->ablauf.schritt == Ablaufschritt::Rundenermittlung && !losungOhneCheckinOffen(*t, *runde()).empty()) { // „Weiter“ fragt nach
            statusZustand = QStringLiteral("wartet");
            wort = tr("Wartet");
            status = tr("Noch nicht ausgelost");
        }
        if (paareOffen || summenFalsch) { // geht weiter, ist aber noch nicht fertig
            statusZustand = QStringLiteral("wartet");
            wort = tr("Wartet");
        }
        if (summenFalsch) {
            const Summenkontrolle s = kreuzsummenkontrolle(*t, *runde());
            status = tr("Kreuze: %1 von %2").arg(s.summe).arg(s.soll);
        }
    }
    if (t->ablauf.schritt == Ablaufschritt::Wertung && !m_zettelAbweichung.isEmpty() && !zu) {
        statusZustand = QStringLiteral("wartet");
        wort = tr("Wartet");
        status = m_zettelAbweichung;
    }
    // Die Zahl steht groß im Kopf; neben „Weiter“ bleibt nur, was sie nicht sagt.
    const bool mitZahl = hindernis.soll > 0 && !ende;
    m_status->setAccessibleDescription(status.isEmpty() ? wort : wort + QStringLiteral(": ") + status);
    if (mitZahl && (status == grundText || status == regelsatz(hindernis.stand)))
        status = regelsatz(hindernis.rest);
    m_zahl->setText(mitZahl ? zahltext(hindernis) : QString());
    m_zahl->setVisible(mitZahl);
    m_status->setText(status.isEmpty() ? QString()
                                          : (statusZustand == QStringLiteral("bereit") ? QString() : statuszeichen(statusZustand))
                                                + status.toHtmlEscaped());
    m_status->setVisible(!status.isEmpty());
    m_status->setToolTip(regelsatz(grund));
    m_status->setProperty("zustand", statusZustand);
    m_status->style()->unpolish(m_status);
    m_status->style()->polish(m_status);
    aktualisiereSonderfaelle();
}

void AblaufSeite::aktualisiereSonderfaelle()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    const Runde *r = runde();
    const Ablaufschritt s = t->ablauf.schritt;
    const bool ermittlung = s == Ablaufschritt::Rundenermittlung && r;
    const bool ajs = r && istAjsRunde(*r);
    const bool wertung = s == Ablaufschritt::Wertung && r && !ajs; // bei absoluter Wertung im Dialog der Erfassung
    const bool vorStart = t->runden.empty() && !fuehrendesTurnier(*m_k.v, *t);
    m_kombiOeffnen->setVisible(verbandDesTurniers(*t) != Verband::TAF && s == Ablaufschritt::Pruefung && vorStart && !t->kombination.gesetzt() && !m_kombiOffen);
    const auto partner = partnerturniere(*m_k.v, *t);
    m_uebernehmen->setVisible(nachmeldungZuSpaet(*m_k.v, *t).empty()
                              && std::any_of(partner.begin(), partner.end(), [](const Turnier *p) { return !p->meldungen.empty(); }));
    // Auch im Check-in: dass zu wenige Paare kommen, zeigt sich erst dort.
    m_ausfall->setVisible(s == Ablaufschritt::Pruefung || s == Ablaufschritt::Checkin);
    m_ausfallmeldung->setVisible(t->ablauf.zustand == Ablaufzustand::Ausgefallen && meldetAnEsv(*t));
    m_vorkommnis->setVisible(s != Ablaufschritt::Turnierende && t->ablauf.zustand != Ablaufzustand::Abgeschlossen); // dort steht das Feld
    m_extern->setVisible(ermittlung && (istAuswahlrunde(*r) || istDuellfinale(*r)) && !r->einzelvortrag); // Vorträge: „Startfolge festlegen …“
    m_wrGruppen->setVisible(ermittlung && !r->wrGruppen.empty());
    m_rueckzug->setVisible(ermittlung || (s == Ablaufschritt::Qualifikation && r && !ajs));
    m_nachmeldenSonder->setVisible(ermittlung && t->ablauf.runde == 0);
    m_nachmeldenSonder->setText(starterText(*m_k.v, *t, tr("Paar nachmelden …")));
    const auto gesperrt = [&](const Meldung &m) { return istGesperrt(*m_k.v, m.starterId); };
    m_sperren->setVisible(expertenmodus() && !std::all_of(t->meldungen.begin(), t->meldungen.end(), gesperrt));
    m_entsperren->setVisible(std::any_of(t->meldungen.begin(), t->meldungen.end(), gesperrt));
    const Runde *jetzige = runde(); // TAF-A49: In einem Battle rückt niemand nach
    m_nachruecken->setVisible(ermittlung && !ajs && t->ablauf.runde > 0 && verbandDesTurniers(*t) != Verband::DTV && !(jetzige && jetzige->begegnungen && verbandDesTurniers(*t) == Verband::TAF)); // erst ab der zweiten Runde, nicht bei absoluter Wertung und nicht beim DTV (F5)
    // R2-UX-3: Auch beim Blick auf die Qualifikation wird disqualifiziert oder zurückgezogen.
    const bool quali = s == Ablaufschritt::Qualifikation && r && !ajs;
    // R4-UX-1: ebenso nach der Endrunde. Bei absoluter Wertung nennt der Eintrag dann den Weg.
    const bool gewertet = r && t->ablauf.zustand != Ablaufzustand::Abgeschlossen && s > Ablaufschritt::Wertung;
    m_ausfallPaar->setVisible(wertung || gewertet);
    // Auch noch bei der Qualifikation: Oft fällt erst dort auf, dass jemand gar nicht getanzt hat.
    m_nichtAngetreten->setVisible(r && erfassungsart(*r) == Erfassungsart::Kreuze && (wertung || s == Ablaufschritt::Qualifikation));
    m_kreuzeUmsetzen->setVisible(wertung && !m_nurAnsicht && std::ranges::any_of(effektiveWertungsrichter(*t, *r), [&](int id) { return !umsetzbareKreuze(*t, *r, id).empty(); }));
    m_schritt->setVisible(wertung && verbandDesTurniers(*t) == Verband::DTV); // Regel der TSO
    m_verwarnung->setVisible(wertung && verbandDesTurniers(*t) == Verband::TAF); // TAF H.9
    // In der Wertung für die Runde, davor (und nachträglich) für die Probe.
    m_trick->setVisible((s == Ablaufschritt::Pruefung || s == Ablaufschritt::Checkin || ermittlung || wertung)
                        && trickregel(*t, regelnDesTurniers(*m_k.v, *t)));
    m_relegation->setVisible(s < Ablaufschritt::Turnierende && t->stichrunden.empty() && relegationsregel(*t, regelnDesTurniers(*m_k.v, *t)));
    m_wrAusfall->setVisible(ermittlung || wertung);
    const QString sperre = kernText(gerichtswechselRuecknahmeGesperrt(*t));
    m_wrWechselZurueck->setVisible((ermittlung || wertung) && letzterGerichtswechsel(*t));
    m_wrWechselZurueck->setEnabled(sperre.isEmpty());
    m_wrWechselZurueck->setToolTip(sperre.isEmpty() ? wrWechselText() : sperre);
    const bool ergebnis = s == Ablaufschritt::Endrundenergebnis;
    m_neuBeginnen->setVisible(r && s >= Ablaufschritt::Rundenermittlung && s <= Ablaufschritt::Endrundenergebnis
                              && t->ablauf.zustand == Ablaufzustand::Laeuft);
    m_storno->setVisible(stornoAb(*t) >= 0);
    m_stornoKnopf->setVisible(ermittlung && stornoAb(*t) >= 0);
    m_stornoKnopf->setEnabled(!m_nurAnsicht);
    m_stichWeg->setVisible(ergebnis && !t->stichrunden.empty());
    {
        const Beschlussrahmen rahmen = beschlussrahmen(*m_k.v, *t);
        QStringList erfasst;
        for (const Meldung &m : t->meldungen)
            if (m.beschluss.erfasst && m.status != Meldestatus::Abgemeldet)
                erfasst << QString::number(m.startnummer);
        QString tip = regelsatz(rahmen.text);
        if (!erfasst.isEmpty())
            tip += u'\n' + tr("Erfasst: Nr. %1").arg(erfasst.join(QStringLiteral(", ")));
        // Nur zeigen, wo die Regel für dieses Turnier gilt oder schon etwas erfasst ist.
        m_beschluss->setVisible((ergebnis || s == Ablaufschritt::Turnierende) && (rahmen.erlaubt || !erfasst.isEmpty()));
        m_beschluss->setToolTip(tip);
        m_beschlussKnopf->setVisible(m_beschluss->isVisible());
        m_beschlussKnopf->setEnabled(!m_nurAnsicht);
        m_beschlussKnopf->setToolTip(tip);
        // Rückmeldung aus der Praxis (2027-01-01): Gesucht wird der „Beschlussaufsteiger“, der Knopf heißt wie in der TSO.
        m_beschlussHinweis->setVisible(m_beschluss->isVisible());
        m_beschlussHinweis->setText(erfasst.isEmpty() ? tr("Beschlussaufsteiger tragen Sie unten mit „Aufstieg durch Beschluss …“ ein.")
                                                      : tr("Beschlussaufsteiger: Nr. %1").arg(erfasst.join(QStringLiteral(", "))));
    }
    const auto eintraege = m_sonderMenue->actions();
    m_sonderfall->setVisible(std::any_of(eintraege.begin(), eintraege.end(), [](const QAction *a) { return a->isVisible() && !a->isSeparator(); }));
    m_sonderfall->setEnabled(!m_nurAnsicht);
}

// Satz des Kerns zum Turnier: Fundstellen und Bezeichnung der Art (Solo, Synchro Duo).
QString AblaufSeite::regelsatz(const QString &deutsch) const
{
    const Turnier *t = const_cast<AblaufSeite *>(this)->turnier();
    return t ? regelText(*m_k.v, *t, kernText(deutsch)) : kernText(deutsch);
}
QString AblaufSeite::regelsatz(const std::string &deutsch) const { return regelsatz(QString::fromStdString(deutsch)); }

QString AblaufSeite::folgerundenText(const Turnier &t) const
{
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, t);
    const int ri = t.ablauf.runde;
    const int schnitt = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? t.runden[static_cast<size_t>(ri)].schnitt : 0;
    if ((folgtHoffnungsrunde(t, ri) && !hoffnungsrundeWeichtAb(t, ri)) || (folgtKleinesFinale(t, ri) && !folgerundeWeichtAb(t, ri, schnitt, regeln)))
        return tr("Weiter zu: %1 ›").arg(anzeigeRunde(*m_k.v, t, ri + 1));
    // Ohne Schnitt oder mit eigenem Ablauf (Kleines Finale, Hoffnungsrunde …) steht das Ziel noch nicht als End-/Zwischenrunde fest.
    if (schnitt < 2 || (!ablaufDesTurniers(t, regeln, false).implizit && !zielzahlphase(t, ri, regeln)))
        return tr("Nächste Runde anlegen ›");
    if (ri + 1 < static_cast<int>(t.runden.size()) && !folgerundeWeichtAb(t, ri, schnitt, regeln))
        return tr("Weiter zu: %1 ›").arg(anzeigeRunde(*m_k.v, t, ri + 1)); // schon angelegt
    // Ziel wie in der Auswahl daneben: beste Einstufung dieser Paarzahl.
    const Schnittanalyse a = schnittanalyse(t, ri, regeln);
    const Schnittoption *beste = nullptr;
    for (const Schnittoption &o : a.optionen)
        if (o.paare == schnitt && (!beste || o.zulaessigkeit < beste->zulaessigkeit))
            beste = &o;
    if (!beste)
        return tr("Nächste Runde anlegen ›");
    return beste->ziel == Rundenziel::Endrunde ? tr("Endrunde anlegen ›") : tr("Zwischenrunde anlegen ›");
}

void AblaufSeite::zeigeStartwarnungen(const std::vector<Startwarnung> &warnungen)
{
    auto gibt = [&](auto pruefe) { return std::any_of(warnungen.begin(), warnungen.end(), pruefe); };
    const bool fehler = gibt([](const Startwarnung &w) { return w.schwere == Pruefhinweis::Schwere::Fehler; });
    m_warnung->setVisible(!warnungen.empty());
    m_wrEinchecken->setVisible(
        m_k.wrCheckin && gibt([](const Startwarnung &w) { return w.thema == Startwarnung::Thema::Anwesenheit; }));
    const std::vector<int> fehlen = turnier() ? fehltInErsterRunde(*m_k.v, *turnier()) : std::vector<int>();
    m_nachtragKnopf->setVisible(!m_nurAnsicht && gibt([](const Startwarnung &w) { return w.thema == Startwarnung::Thema::Nachtrag; })
                                && nachtragHindernis(*m_k.v, *turnier(), fehlen).empty());
    // Sobald etwas erfasst ist, zeigt die Zuteilung nur noch an.
    m_wrPruefen->setText(turnier() && wertungsgerichtGesperrt(*turnier()) ? tr("Wertungsgericht ansehen …") : tr("Wertungsgericht ändern …"));
    m_wrPruefen->setVisible(m_k.wertungsrichterZuteilen && !m_wrZuteilen->isVisibleTo(this)
                            && gibt([](const Startwarnung &w) {
                                   // Fehlt ein einzelner Wertungsrichter, ist der Ersatz der andere Weg neben dem Einchecken.
                                   return w.thema == Startwarnung::Thema::Wertungsgericht
                                          || (w.thema == Startwarnung::Thema::Anwesenheit && w.schwere == Pruefhinweis::Schwere::Fehler);
                               }));
    // Roter Kasten vor dem Start: Blau ist die Abhilfe, „Trotzdem beginnen“ bleibt ein normaler Knopf.
    const bool vorStart = fehler && turnier() && turnier()->ablauf.schritt == Ablaufschritt::Pruefung;
    const bool gericht = gibt([](const Startwarnung &w) {
        return w.thema == Startwarnung::Thema::Wertungsgericht && w.schwere == Pruefhinweis::Schwere::Fehler;
    });
    setzeHauptaktion(m_wrPruefen, vorStart && gericht);
    setzeHauptaktion(m_wrEinchecken, vorStart && !gericht);
    QStringList zeilen;
    for (const Startwarnung &w : warnungen)
        zeilen << regelsatz(w.text).toHtmlEscaped();
    const QString text = zeilen.join(QStringLiteral("<br>"));
    m_warnung->setText(text);
    m_warnung->setAccessibleDescription(QString(text).remove(QRegularExpression(QStringLiteral("<[^>]*>"))));
    const QString alarm = fehler ? text : QString();
    const QString zustand = fehler ? QStringLiteral("alarm") : QStringLiteral("wartet");
    if (alarm == m_warnungAlt && m_warnung->property("zustand").toString() == zustand)
        return;
    m_warnungAlt = alarm;
    m_warnung->setProperty("zustand", zustand);
    // Drei Pulse im Sekundentakt (deutlich unter 3 Hz), danach steht der Kasten ruhig rot.
    m_pulse = fehler ? 6 : 0;
    if (fehler)
        m_pulsUhr->start();
    else
        m_pulsUhr->stop();
    pulse(false);
}

void AblaufSeite::pulse(bool an)
{
    m_warnung->setProperty("puls", an);
    m_warnung->style()->unpolish(m_warnung);
    m_warnung->style()->polish(m_warnung);
}

namespace {
QString teilergebnisHtml(const Veranstaltung &v, const Turnier &fuehrend, int nurTurnier = 0);
} // namespace

void AblaufSeite::fuelleSchritt()
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (t->ablauf.schritt != Ablaufschritt::Wertung)
        m_papier.vergissAntworten(*t); // bis zur nächsten Erfassung kann neu gedruckt werden
    if (t->ablauf.schritt != Ablaufschritt::Checkin)
        m_wrFeldFuer = 0; // beim nächsten Betreten neu entscheiden
    switch (t->ablauf.schritt) {
    case Ablaufschritt::Pruefung: fuellePruefung(); break;
    case Ablaufschritt::Checkin: fuelleCheckin(); break;
    case Ablaufschritt::Rundenermittlung: fuelleRundenermittlung(); break;
    case Ablaufschritt::Wertung: fuelleWertung(); break;
    case Ablaufschritt::Qualifikation: fuelleQualifikation(); break;
    case Ablaufschritt::Endrundenergebnis:
    {
        m_ergebnis->zeige(*m_k.v, *t);
        if (m_teilErgebnis) {
            const QString teil = t->kombination.gesetzt() && platzierungAusgewertet(*t) ? teilergebnisHtml(*m_k.v, *t) : QString();
            m_teilErgebnis->setText(teil.isEmpty() ? QString()
                                                   : QStringLiteral("<p><b>%1</b></p>").arg(regelText(*m_k.v, *t, tr("Teilergebnisse (TSO F I 7.1.10)"))) + teil);
            m_teilErgebnis->setVisible(!teil.isEmpty());
        }
        const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
        m_stichKnopf->setToolTip(regelsatz(gleichstandPlatzEinsHinweis(regeln)));
        // Nur, wenn ein Platz geteilt ist, um den das Regelwerk eine Stichrunde vorsieht
        // (Einzel: Platz 1, Anhang 2 Regel 11), oder eine angesetzte noch zu öffnen ist.
        const bool eigener = !stichrundeNachWahl(*t, regeln);
        const Stichrundenanlass anlass = stichrundeUmPlatzEins(*t, regeln);
        const int angesetzt = stichrundeIndex(*t, Stichrundenzweck::PlatzEins);
        // Gewertet und keine weitere fällig: Der Knopf öffnet nur noch die vorhandene.
        const bool gewertet = !anlass.moeglich && angesetzt >= 0
                              && std::all_of(t->stichrunden.begin(), t->stichrunden.end(), [&](const Stichrunde &st) {
                                     return st.zweck != Stichrundenzweck::PlatzEins || werteStichrundeImTurnier(*t, st, regeln).auswertbar;
                                 });
        m_stichKnopf->setText(gewertet ? tr("Stichrunde ansehen/ändern …")
                              : !anlass.moeglich && angesetzt >= 0 ? tr("Stichrunde erfassen …")
                                       : tr("Stichrunde um Platz %1 …")
                                  .arg(anlass.moeglich  ? anlass.platz.von
                                       : angesetzt >= 0 ? std::max(1, t->stichrunden[static_cast<size_t>(angesetzt)].platzVon)
                                                        : 1));
        m_stichKnopf->setVisible(anlass.moeglich || angesetzt >= 0);
        // Solange der Gleichstand offen ist, ist die Stichrunde der nächste Handgriff.
        setzeHauptaktion(m_stichKnopf, anlass.moeglich ? !bleibtGeteilt(*t, anlass) : angesetzt >= 0 && !gewertet);
        if (eigener)
            m_stichKnopf->setToolTip(anlass.siegerDisqualifiziert ? tr("Der Sieger ist disqualifiziert: Die beiden Nächsten tanzen um Platz 1.")
                                                                  : tr("Das Regelwerk sieht bei geteiltem Platz in dieser Turnierform eine Stichrunde vor."));
        // Die JMC-Platzierungsrunde (I 21.3) nur, wenn sie nötig oder angesetzt ist; sonst wie bisher nach den eingetragenen Plätzen.
        const Stichrundenanlass quali = stichrundeZurMeisterschaft(*t, regeln);
        const bool relegation = quali.zweck == Stichrundenzweck::Relegation;
        const bool platzierung = relegation || quali.zweck == Stichrundenzweck::Qualifikation;
        const int qualiIndex = stichrundeIndex(*t, quali.zweck);
        const bool qualiGewertet = qualiIndex >= 0 && werteStichrundeImTurnier(*t, t->stichrunden[static_cast<size_t>(qualiIndex)], regeln).auswertbar;
        m_meisterStichKnopf->setText(!platzierung    ? tr("Stichrunde Meisterschaftsqualifikation …")
                                     : qualiGewertet ? tr("Platzierungsrunde ansehen/ändern …")
                                     : qualiIndex >= 0 ? tr("Platzierungsrunde erfassen …")
                                     : relegation      ? tr("Platzierungsrunde zur Relegation …")
                                                       : tr("Platzierungsrunde zur Qualifikation …"));
        m_meisterStichKnopf->setToolTip(relegation ? tr("Die Relegationsteilnehmer, die in derselben Runde ausgeschieden sind, tanzen um die Startplätze in der 1. Bundesliga (TSO I 21.3)")
                                        : platzierung ? tr("Alle in dieser Runde Ausgeschiedenen tanzen um die letzten Plätze zur Deutschen Meisterschaft (TSO I 21.3)")
                                                    : tr("Gleichstand über den letzten zur Meisterschaft berechtigenden Platz (TSO F I 6.5.6)"));
        m_meisterStichKnopf->setVisible(qualiIndex >= 0 || quali.moeglich || (!platzierung && t->meisterschaftsplaetze > 0 && qualifikationsregel(*t, regeln)));
        if (platzierung && (quali.moeglich || (qualiIndex >= 0 && !qualiGewertet)))
            setzeHauptaktion(m_meisterStichKnopf, true);
        else
            setzeHauptaktion(m_meisterStichKnopf, false);
        QStringList stand;
        for (const Stichrunde &st : t->stichrunden) {
            const std::string x = stichrundenText(*t, st, regeln);
            // Angesetzt, aber noch leer: das sagen Knopf und Statuszeile.
            if (x.empty() && st.erfassteZettel.empty() && !stichrundeUeberholt(*t, st))
                continue;
            stand << regelsatz(x.empty() ? stichrundeUnvollstaendig(*t, st, regeln) : x);
        }
        if (const std::string x = relegationsstand(*t, regeln); !x.empty())
            stand << regelsatz(x);
        if (const auto pz = platzziffern(*t, regeln); !pz.empty() && !istKombiniert(*m_k.v, *t)) { // G I 20, G II 70, I 22
            QStringList l;
            for (const Platzziffer &p : pz)
                l << tr("Nr. %1: %2").arg(p.startnummer).arg(qs(platzzifferText(p.zehntel)));
            stand << tr("Platzziffern: %1").arg(l.join(QStringLiteral(", ")));
        }
        m_stichStand->setText(stand.join(QStringLiteral("\n")));
        m_stichStand->setVisible(!stand.isEmpty());
        break;
    }
    case Ablaufschritt::Turnierende: fuelleEnde(); break;
    }
    aktualisiereSonderfaelle();
}

void AblaufSeite::fuelleUnterlagenWahl(const Turnier &t)
{
    const std::tuple stand(t.id, t.ablauf.schritt, t.ablauf.runde);
    const int wahl = stand == m_unterlagenStand ? m_unterlagenWahl->currentData().toInt() : kAktuellerSchritt;
    m_unterlagenStand = stand;
    QList<std::pair<QString, int>> neu{{tr("Aktueller Schritt"), kAktuellerSchritt}, {tr("Turnier gesamt"), kTurnierGesamt}};
    const int spaeter = spaetereVortragsrunde(); // schon gelost, also auch schon zu drucken
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
        // Mit „Zurück“ verlassene Runden gelten gerade nicht: Ihr Feld kann sich noch ändern.
        if (t.ablauf.zustand != Ablaufzustand::Laeuft || i <= t.ablauf.runde || i == spaeter)
            neu.emplace_back(anzeigeRunde(*m_k.v, t, i), i);
    bool gleich = neu.size() == m_unterlagenWahl->count();
    for (int i = 0; gleich && i < neu.size(); ++i)
        gleich = m_unterlagenWahl->itemText(i) == neu.at(i).first;
    if (!gleich) { // sonst stehen lassen: die Liste kann gerade offen sein
        m_unterlagenWahl->clear();
        for (const auto &[name, wert] : std::as_const(neu))
            m_unterlagenWahl->addItem(name, wert);
    }
    m_unterlagenWahl->setCurrentIndex(std::max(0, m_unterlagenWahl->findData(wahl)));
    QFont f = font();
    f.setBold(m_unterlagenWahl->currentIndex() > 0); // fällt auf: nicht die Listen des Schritts
    m_unterlagenWahl->setFont(f);
    // Das Auswahlfeld nimmt seine Höhe der Rollfläche ab: Sonst wüchse die Mindesthöhe des Fensters und
    // „Weiter“ geriete auf kleinen Bildschirmen mit großer Schrift hinaus. Erst hier steht die Schrift fest.
    m_unterlagenRolle->setMinimumHeight(
        std::max(1, m_unterlagenRolle->minimumSizeHint().height() - m_unterlagenWahl->sizeHint().height() - abstand::kMittel));
}

void AblaufSeite::hideEvent(QHideEvent *e)
{
    // Anderer Reiter: Wer zurückkommt, sieht wieder die Unterlagen des Schritts und druckt nicht die falsche Runde.
    if (!e->spontaneous())
        m_unterlagenStand = {-1, Ablaufschritt::Pruefung, -1};
    Seite::hideEvent(e);
}

void AblaufSeite::fuelleUnterlagen()
{
    Turnier *t = turnier();
    if (!t)
        return;
    QList<Unterlage> neu;
    const int ri = t->ablauf.runde;
    const Runde *r = runde();
    const bool ajs = r && istAjsRunde(*r);
    auto add = [&neu](const QString &name, int code, int runde) { neu << Unterlage{name, code, runde}; };
    auto liste = [&](Liste l, int runde = -1) { add(kernText(listenName(l)), static_cast<int>(l), runde); };
    fuelleUnterlagenWahl(*t);
    const int wahl = m_unterlagenWahl->currentData().toInt();
    if (wahl != kAktuellerSchritt) {
        // Dasselbe Angebot wie „Drucken …“, aber nur, was es schon gibt.
        Druckauswahl auswahl(*m_k.v);
        auswahl.waehle(m_turnier, wahl);
        for (Liste l : auswahl.angebot()) {
            if (l == Liste::Startnummern) {
                add(tr("Startnummern …"), kStartnummern, -1);
            } else if (l == Liste::StichrundenZettel || l == Liste::Stichrundenwertung) {
                for (int i = 0; i < static_cast<int>(t->stichrunden.size()); ++i)
                    if (nichtVerfuegbar(*m_k.v, druckauftrag(l, m_turnier, i)).isEmpty())
                        liste(l, i);
            } else if (!auswahl.verfuegbar(l)) {
                continue;
            } else if (l == Liste::Urkunden) {
                add(tr("Urkunden …"), kUrkunden, -1);
            } else {
                liste(l, wahl);
                if (l == Liste::Wertungen && istAjsRunde(t->runden[static_cast<std::size_t>(wahl)]))
                    liste(Liste::AjsEinzelwertungen, wahl);
            }
        }
    } else switch (t->ablauf.schritt) {
    case Ablaufschritt::Pruefung:
        liste(Liste::Startliste);
        liste(Liste::Deckblatt);
        // Partner eines kombinierten Turniers bleibt in „Prüfung“: Teilergebnis
        // (Ergebnisliste) und Turnierbericht von hier, mit Vorschau. Steht das
        // gemeinsame Ergebnis, auch Siegerehrung und Urkunden mit eigenen Plätzen.
        if (const Turnier *f = fuehrendesTurnier(*m_k.v, *t)) {
            liste(Liste::Ergebnisliste);
            liste(Liste::Turnierbericht);
            if (endergebnisSteht(*f)) {
                liste(Liste::Siegerehrungsliste);
                liste(Liste::StartlisteMitErgebnis);
                add(tr("Urkunden …"), kUrkunden, -1);
            }
        }
        break;
    case Ablaufschritt::Checkin:
        liste(Liste::Startliste);
        liste(Liste::KorrigierteStartliste);
        add(tr("Startnummern …"), kStartnummern, -1);
        break;
    case Ablaufschritt::Rundenermittlung:
        add(tr("Rundenunterlagen (alles)"), kRundenpaket, ri); // eine Vorschau, ein Druck
        if (r && r->einzelvortrag) { // eine Liste genügt: keine Gruppen, ein Vortrag
            add(tr("Startfolge"), static_cast<int>(Liste::AuslosungGruppen), ri);
        } else if (r && (istAuswahlrunde(*r) || istDuellfinale(*r))) { // sonst wird nicht gelost
            liste(Liste::AuslosungGruppen, ri);
            liste(Liste::AuslosungPaare, ri);
        } else if (r && hatSolotaenze(*t, *r)) {
            add(tr("Startfolge der Solotänze"), static_cast<int>(Liste::AuslosungGruppen), ri);
        }
        liste(ajs ? Liste::AjsZettel : Liste::Wertungsrichterzettel, ri);
        liste(Liste::Vorstellungsliste, ri);
        // Schon vor dem Kleinen Finale gelost: auch das Große gleich drucken.
        if (const int s = spaetereVortragsrunde(); s >= 0 && hatAuslosung(t->runden[static_cast<std::size_t>(s)])) {
            const Liste zettel = istAjsRunde(t->runden[static_cast<std::size_t>(s)]) ? Liste::AjsZettel : Liste::Wertungsrichterzettel;
            const QString name = anzeigeRunde(*m_k.v, *t, s);
            add(tr("Startfolge: %1").arg(name), static_cast<int>(Liste::AuslosungGruppen), s);
            add(QStringLiteral("%1: %2").arg(kernText(listenName(zettel)), name), static_cast<int>(zettel), s);
        }
        if (!t->runden[static_cast<std::size_t>(ri)].partner.empty())
            liste(Liste::Partnerliste, ri);
        if (ri > 0)
            add(starterText(*m_k.v, *t, tr("Ausgeschiedene Paare (vorige Runde)")), static_cast<int>(Liste::AusgeschiedenePaare),
                ri - 1);
        break;
    case Ablaufschritt::Wertung:
        liste(ajs ? Liste::AjsEinzelwertungen : Liste::Wertungen, ri);
        liste(ajs ? Liste::AjsZettel : Liste::Wertungsrichterzettel, ri);
        break;
    case Ablaufschritt::Qualifikation:
        liste(Liste::QualifiziertePaare, ri);
        liste(Liste::AusgeschiedenePaare, ri);
        liste(ajs ? Liste::AjsErgebnis : Liste::Wertungen, ri);
        if (ajs) {
            liste(Liste::AjsEinzelwertungen, ri);
        } else {
            liste(Liste::VorlaeufigeWertungstabelle);
            liste(Liste::AusgefuellteZettel, ri);
        }
        liste(Liste::Qualifikationsuebersicht);
        break;
    case Ablaufschritt::Endrundenergebnis:
        liste(Liste::Ergebnisliste);
        if (const Runde *p = platzierungsrunde(*t); p && istAjsRunde(*p)) {
            const int pi = static_cast<int>(p - t->runden.data());
            liste(Liste::AjsErgebnis, pi);
            liste(Liste::AjsEinzelwertungen, pi);
            if (!istAjsPunkterunde(*p)) // AJS 24: Plätze nach Skating
                liste(Liste::WertungstabelleSkating);
        } else {
            liste(Liste::Wertungstabelle);
            liste(Liste::WertungstabelleSkating);
        }
        liste(Liste::Siegerehrungsliste);
        for (int i = 0; i < static_cast<int>(t->stichrunden.size()); ++i) {
            liste(Liste::StichrundenZettel, i);
            liste(Liste::Stichrundenwertung, i);
        }
        add(tr("Urkunden …"), kUrkunden, -1);
        break;
    case Ablaufschritt::Turnierende:
        add(tr("Unterlagenpaket (alles)"), kPaket, -1); // das Übliche zuerst, Einzelnes darunter
        liste(Liste::Turnierbericht);
        liste(Liste::Ergebnisliste);
        liste(Liste::Siegerehrungsliste);
        liste(Liste::StartlisteMitErgebnis);
        liste(Liste::WertungstabelleGesamt);
        if (const Runde *p = platzierungsrunde(*t); p && istAjsRunde(*p)) {
            liste(Liste::AjsErgebnis, static_cast<int>(p - t->runden.data()));
            liste(Liste::AjsEinzelwertungen, static_cast<int>(p - t->runden.data()));
        }
        if (std::any_of(t->runden.begin(), t->runden.end(), [](const Runde &x) { return !istAjsRunde(x); }))
            liste(Liste::IndividuelleWertungen);
        if (verbandDesTurniers(*t) != Verband::TAF)
            liste(Liste::ErgebnisNachLtv);
        if (startbuchregel(*m_k.v, *t))
            liste(Liste::Startbuchpunkte);
        liste(Liste::Qualifikationsuebersicht);
        liste(Liste::Deckblatt);
        for (int i = 0; i < static_cast<int>(t->stichrunden.size()); ++i)
            liste(Liste::Stichrundenwertung, i);
        add(tr("Urkunden …"), kUrkunden, -1);
        break;
    }
    m_webseiten->setVisible(t->ablauf.schritt == Ablaufschritt::Turnierende);
    m_berichtKnopf->setVisible(std::none_of(neu.begin(), neu.end(), [](const Unterlage &u) { // steht er oben, genügt die Zeile
        return u.code == static_cast<int>(Liste::Turnierbericht);
    }));
    if (neu == m_unterlagen && std::exchange(m_unterlagenGezeigt, wahl) == wahl)
        return; // Knöpfe stehen lassen (Tastaturfokus)
    m_unterlagen = neu;
    m_unterlagenGezeigt = wahl;
    QList<QWidget *> alt = m_unterlagenFeld->findChildren<QWidget *>(QStringLiteral("unterlageText"), Qt::FindDirectChildrenOnly);
    for (const Vorschauweg weg : {Vorschauweg::Ansehen, Vorschauweg::Drucken})
        for (QPushButton *b : unterlagenKnoepfe(weg))
            alt << b;
    for (QWidget *w : std::as_const(alt)) {
        w->hide();
        w->setParent(nullptr);
        w->deleteLater();
    }
    int zeile = 0;
    for (const Unterlage &u : std::as_const(m_unterlagen)) {
        auto *text = new QLabel(u.name, m_unterlagenFeld);
        text->setObjectName(QStringLiteral("unterlageText"));
        text->setTextFormat(Qt::PlainText);
        text->setWordWrap(true);
        const QString name = m_unterlagenWahl->currentIndex() > 0 ? QStringLiteral("%1: %2").arg(m_unterlagenWahl->currentText(), u.name) : u.name;
        // Zwei Wege wie im Dialog „Drucken“: ansehen oder drucken. Gedruckt wird auch dort erst aus der Vorschau.
        for (const Vorschauweg weg : {Vorschauweg::Ansehen, Vorschauweg::Drucken}) {
            const bool drucken = weg == Vorschauweg::Drucken;
            auto *b = knopf(QString(), m_unterlagenFeld);
            b->setObjectName(unterlagenknopf(weg));
            drucken ? setzeDrucksymbol(b) : setzeVorschausymbol(b);
            b->setFixedSize(32, 32);
            // Der Mac-Stil zieht im Layout 12 px der Höhe ab: Die Knöpfe stießen aneinander, ihre Klickflächen überlappten.
            b->setAttribute(Qt::WA_LayoutUsesWidgetRect);
            const QString zweck = (drucken ? tr("Drucken: %1") : tr("Vorschau: %1")).arg(name);
            b->setAccessibleName(zweck);
            b->setToolTip(zweck + QLatin1Char('\n')
                          + (drucken ? tr("Öffnet die Vorschau, „Drucken …“ ist vorgewählt: Die Eingabetaste führt zum Druckdialog.")
                                     : tr("Öffnet die Vorschau; dort drucken oder als PDF speichern.")));
            // Eingereiht: der Druck kann die Seite und damit diesen Knopf neu aufbauen.
            connect(b, &QPushButton::clicked, this, [this, u, weg] { druckeUnterlage(u, weg); }, Qt::QueuedConnection);
            m_druckRaster->addWidget(b, zeile, drucken ? 2 : 1);
            b->show();
        }
        if (u.code == kPaket || u.code == kRundenpaket) { // das Übliche hebt sich vom Einzelnen darunter ab
            QFont f = text->font();
            f.setBold(true);
            text->setFont(f);
        }
        m_druckRaster->addWidget(text, zeile++, 0);
        text->show();
    }
}

QList<QPushButton *> AblaufSeite::unterlagenKnoepfe(Vorschauweg weg) const
{
    return m_unterlagenFeld->findChildren<QPushButton *>(unterlagenknopf(weg), Qt::FindDirectChildrenOnly);
}

void AblaufSeite::aufstellungen(bool online)
{
    Turnier *t = turnier();
    if (!t)
        return;
    const int runde = t->runden.empty() ? 0 : t->ablauf.runde, id = t->id;
    AufstellungsDialog d(*m_k.v, id, runde, this);
    if (online)
        QTimer::singleShot(0, &d, &AufstellungsDialog::seheNach); // erst, wenn das Fenster steht: der Schlüsselring kann nachfragen
    if (!fuehreAus(d) || (d.geaendert().empty() && d.stammaenderungen().empty() && d.abrufe().empty() && d.bestaetigteStartkarten().empty()
                          && d.ersatzmeldungen().empty()))
        return;
    t = turnier();
    if (!t || t->id != id)
        return;
    std::map<int, Teamaenderung> teams; // steht am Starter, reist also nicht mit dem Turnier
    if (t->runden.empty())
        for (const AufstellungsDialog::Aenderung &a : d.geaendert())
            if (const Starter *s = findeStarter(*m_k.v, a.starterId)) {
                teams[a.starterId].startende = true;
                teams[a.starterId].vorher = {aufgestellte(*s)}; // bevor hier etwas geändert ist
            }
    for (const Aktivenaenderung &a : d.stammaenderungen())
        if (aendereAktive(*m_k.v, a) == Aktivenfehler::Keiner)
            merkeAenderung(teams[a.starterId], a);
    const auto nummer = [&](int starterId) {
        const Meldung *m = meldungVon(*t, starterId);
        return m ? m->startnummer : 0;
    };
    for (const int s : d.bestaetigteStartkarten())
        if (const Starter *x = findeStarter(*m_k.v, s)) {
            bestaetigeStartkarte(*t, *x);
            vermerke(*t, jetzt(), "Aufstellung", satz("Startkarte von Nr. %1 geprüft, es gilt Version %2.", nummer(s), x->startkarteEsv));
        }
    for (const AufstellungsDialog::Abruf &a : d.abrufe()) {
        merkeAbruf(*t, a.runde, a.aufstellung);
        if (a.aufstellung.stand == Abrufstand::Konflikt && !kDigitaleAufstellungErprobung)
            vermerke(*t, jetzt(), "Aufstellung", satz("%1: Aufstellung der ESV für Nr. %2 nicht übernommen (%3).", rundenName(*t, a.runde),
                                                      nummer(a.aufstellung.starterId), a.aufstellung.meldung));
    }
    const auto ausEsv = [&](const AufstellungsDialog::Aenderung &a) -> const DigitaleAufstellung * { // in diesem Dialog geholt und so geblieben
        const Starter *s = findeStarter(*m_k.v, a.starterId);
        const bool geholt = std::any_of(d.abrufe().begin(), d.abrufe().end(), [&](const AufstellungsDialog::Abruf &x) {
            return x.runde == a.runde && x.aufstellung.starterId == a.starterId && x.aufstellung.stand != Abrufstand::Vorschau;
        });
        return s && geholt && entsprichtAbruf(*t, a.runde, *s) ? rundenabruf(*t, a.runde, a.starterId) : nullptr;
    };
    for (const AufstellungsDialog::Aenderung &a : d.geaendert()) {
        berichtigeStartende(*m_k.v, *t, a.runde, a.starterId, a.aktive);
        if (!t->runden.empty()) // nach dem Start nachvollziehbar
            for (const Meldung &m : t->meldungen)
                if (m.starterId != a.starterId)
                    continue;
                else if (const DigitaleAufstellung *e = ausEsv(a); e && e->stand == Abrufstand::Uebernommen)
                    vermerke(*t, jetzt(), "Aufstellung", satz("%1: Aufstellung von Nr. %2 aus der ESV übernommen, Version %3, %4 Aktive.", rundenName(*t, a.runde),
                                                              m.startnummer, e->version, a.aktive.size()));
                else if (e)
                    vermerke(*t, jetzt(), "Aufstellung", satz("%1: ESV nicht erreichbar, für Nr. %2 gilt der letzte bekannte Stand, Version %3, %4 Aktive.",
                                                              rundenName(*t, a.runde), m.startnummer, e->version, a.aktive.size()));
                else
                    vermerke(*t, jetzt(), "Aufstellung", satz("%1: Aufstellung von Nr. %2 geändert, %3 Aktive.", rundenName(*t, a.runde), m.startnummer, a.aktive.size()));
    }
    for (const Rundenaufstellung &a : d.ersatzmeldungen())
        if (const Starter *s = findeStarter(*m_k.v, a.starterId)) {
            meldeErsatz(*t, *s, a.aktive);
            if (!t->runden.empty())
                vermerke(*t, jetzt(), "Aufstellung", satz("Ersatz von Nr. %1 gemeldet: %2 Aktive.", nummer(a.starterId), a.aktive.size()));
        }
    if (m_k.teamGeaendert)
        for (const auto &[starter, a] : teams)
            m_k.teamGeaendert(id, starter, a);
    geaendert();
    aktualisiere();
}

bool AblaufSeite::aufstellungGeprueft(int runde)
{
    const Turnier *t = turnier();
    const auto hinweise = aufstellungshinweise(*m_k.v, *t, runde);
    if (hinweise.empty())
        return true;
    QStringList l;
    for (const std::string &h : hinweise)
        l << regelsatz(h);
    return frage(tr("Aufstellung prüfen"), tr("Diese Teams erfüllen die Vorgaben für den Start nicht:\n%1\n\nTrotzdem fortfahren?").arg(l.join(QLatin1Char('\n'))),
                 tr("Trotzdem fortfahren"));
}

void AblaufSeite::fuellePruefung()
{
    Turnier *t = turnier();
    m_aufstellungVorher->setVisible(hatAufstellung(*t));
    m_onlineVorher->setVisible(hatDigitaleAufstellung(*m_k.v, *t, true));
    const Veranstaltung &v = *m_k.v;
    std::vector<const Wertungsrichter *> gericht;
    for (int id : t->wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            gericht.push_back(w);
    const QDate tag = QDate::fromString(qs(t->datum), Qt::ISODate);
    QString info = tr("<b>Angesetzt:</b> %1 %2")
                       .arg((tag.isValid() ? tag.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))) : qs(t->datum)).toHtmlEscaped(),
                            qs(t->uhrzeit).toHtmlEscaped())
                   + QStringLiteral("<br><br>");
    if (t->taenze.size() == 1 && t->taenze.front() == "Vortrag") {
        // „Vortrag“ steht nur in den Daten für „keine einzelnen Tänze“ (Formation u. a.):
        // Dann sagt die Zeile, was getanzt wird, z. B. „Formation Latein“.
        const QString art = anzeigeWettbewerbsart(t->wettbewerbsart), tanzart = anzeigeBezeichnung(qs(t->turnierart));
        const bool nurTanzart = t->wettbewerbsart.empty() || t->wettbewerbsart == "Einzel";
        info += tr("<b>Disziplin:</b> %1")
                    .arg((nurTanzart ? tanzart : tanzart.isEmpty() || art.contains(tanzart) ? art : art + u' ' + tanzart).toHtmlEscaped());
    } else if (t->taenze.size() > 1) { // mehrere untereinander
        QString liste;
        for (const auto &x : t->taenze)
            liste += QStringLiteral("<br>•&nbsp;") + anzeigeTanz(x).toHtmlEscaped();
        info += tr("<b>Tänze:</b> %1").arg(liste);
    } else {
        info += tr("<b>Tänze:</b> %1").arg(t->taenze.empty() ? tr("–") : anzeigeTanz(t->taenze.front()).toHtmlEscaped());
    }
    // Dürfen Equality-Paare starten (TSO 2027 Anhang 8)? Nur, wenn eines gemeldet ist.
    if (equalityImTurnierGemeldet(v, *t))
        info += QStringLiteral("<br><br>") + kernText(equalityImTurnier(v, *t).zeile()).toHtmlEscaped();
    // Leerzeile auch vor dem Wertungsgericht, seine Liste steht darunter (fuelleWrListe). Die Zahl der gemeldeten Paare steht in der Überschrift.
    info += QStringLiteral("<br><br>")
            + tr("<b>Wertungsgericht (%1):</b> %2").arg(gericht.size()).arg(gericht.empty() ? tr("–") : QString());
    m_pruefInfo->setText(QStringLiteral("<p>%1</p>").arg(info));
    fuelleWrListe();
    {
        const WrZahlPruefung z = wertungsrichterzahlImTurnier(v, *t, kontext());
        const bool noetig = z.status == WrZahl::GenehmigungNoetig;
        const bool ok = genehmigungWrZahlBestaetigt(*t);
        m_genehmigungBox->setVisible(noetig);
        // Nur die Regel; dass der Start gesperrt ist, sagt der Kasten oben.
        // Für eine andere Zahl erteilt: nennen, aber nicht als Vorgabe eintragen.
        const QString frueher = qs(t->ablauf.genehmigungDurch).trimmed();
        const bool andereZahl = !ok && t->ablauf.abweichungGenehmigt && t->ablauf.genehmigteZahl > 0 && !frueher.isEmpty();
        m_genehmigungText->setText(regelsatz(z.text) + (ok ? tr("\nBestätigt.") : QString())
                                   + (andereZahl ? QLatin1Char('\n') + tr("Die bisherige Genehmigung (%1) gilt nur für %2 Wertungsrichter.")
                                                                           .arg(frueher).arg(t->ablauf.genehmigteZahl)
                                                 : QString()));
        m_genehmigungDurch->setText(andereZahl ? QString() : frueher);
        m_genehmigungDurch->setReadOnly(ok);
        m_genehmigungKnopf->setText(ok ? tr("Bestätigung zurücknehmen") : tr("Genehmigung liegt vor"));
    }
    fuelleKombination();
    m_fuellt = true;
    {
        // WDSF: Chairperson ist Pflicht und steht oben. Sonst nur, wenn eine eingesetzt ist (TSO D 6), daher zuletzt.
        const bool wdsf = verbandDesTurniers(*t) == Verband::WDSF;
        const int soll = wdsf ? 0 : m_pruefForm->rowCount() - 1;
        int zeile = -1;
        m_pruefForm->getWidgetPosition(m_chair, &zeile, nullptr);
        if (zeile != soll) {
            const QFormLayout::TakeRowResult r = m_pruefForm->takeRow(m_chair);
            m_pruefForm->insertRow(soll, r.labelItem->widget(), m_chair);
            delete r.labelItem;
            delete r.fieldItem;
            QWidget::setTabOrder(wdsf ? m_chair : m_tl, wdsf ? m_tl : m_beisitzer);
            QWidget::setTabOrder(wdsf ? m_tl : m_beisitzer, wdsf ? m_beisitzer : m_chair);
        }
        if (auto *text = qobject_cast<QLabel *>(m_pruefForm->labelForField(m_chair)))
            text->setText(wdsf ? tr("Chairperson") : tr("Chairperson (freiwillig)"));
        if (auto *text = qobject_cast<QLabel *>(m_pruefForm->labelForField(m_tl)))
            text->setText(kernText(leiterbezeichnung(*t)));
        // Ein eingetragener Beisitzer bleibt sichtbar, damit er sich austragen lässt.
        m_pruefForm->setRowVisible(m_beisitzer, verbandDesTurniers(*t) != Verband::TAF || !t->rollen.beisitzerIds.empty());
    }
    for (QComboBox *c : {m_tl, m_beisitzer, m_chair}) {
        c->clear();
        c->addItem(tr("– keiner –"), 0);
        for (const Funktionaer &f : v.funktionaere)
            c->addItem(qs(f.name) + (f.funktion.empty() ? QString() : QStringLiteral(" (") + qs(f.funktion) + u')'), f.id);
    }
    m_tl->setCurrentIndex(std::max(0, m_tl->findData(t->rollen.turnierleiterId)));
    m_chair->setCurrentIndex(std::max(0, m_chair->findData(t->rollen.chairmanId)));
    m_beisitzer->setCurrentIndex(
        std::max(0, m_beisitzer->findData(t->rollen.beisitzerIds.empty() ? 0 : t->rollen.beisitzerIds.front())));
    m_fuellt = false;
}

namespace {

// Teilergebnisse als kleine Tabellen (Oberfläche; Druck und HTML eigene).
// Anzeigename wie in der Turnierliste (Titel oder Gruppe/Klasse/Art).
QString titelVon(const Veranstaltung &v, const Turnier &t)
{
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        if (v.turniere[i].id == t.id)
            return anzeigeTitel(t, static_cast<int>(i));
    return QString::fromStdString(t.titel);
}

QString teilergebnisHtml(const Veranstaltung &v, const Turnier &fuehrend, int nurTurnier)
{
    QString s;
    for (const Teilergebnis &te : teilergebnisse(v, fuehrend)) {
        if (nurTurnier && te.turnierId != nurTurnier)
            continue;
        s += QStringLiteral("<p><b>%1</b> – %2</p><table cellspacing=\"0\" cellpadding=\"2\">")
                 .arg([&] {
                          for (const Turnier &u : v.turniere)
                              if (u.id == te.turnierId)
                                  return titelVon(v, u);
                          return QString::fromStdString(te.titel);
                      }().toHtmlEscaped(),
                      (te.lautGesamt ? QCoreApplication::translate("tz::AblaufSeite", "Plätze laut Gesamtergebnis (%1)")
                                     : QCoreApplication::translate("tz::AblaufSeite", "Plätze in der eigenen Startgruppe/Startklasse, "
                                                                                  "neu durchnummeriert (%1)"))
                          .arg(QString::fromStdString(te.fundstelle))
                          .toHtmlEscaped());
        s += QStringLiteral("<tr><th align=\"left\">%1</th><th align=\"left\">%2</th><th align=\"left\">%3</th>"
                            "<th align=\"left\">%4</th></tr>")
                 .arg(QCoreApplication::translate("tz::AblaufSeite", "Platz"), QCoreApplication::translate("tz::AblaufSeite", "Gesamt"),
                      QCoreApplication::translate("tz::AblaufSeite", "Nr."), QCoreApplication::translate("tz::AblaufSeite", "Paar"));
        for (const Teilzeile &z : te.zeilen) {
            const Starter *st = starterMitNummer(v, fuehrend, z.startnummer);
            s += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td></tr>")
                     .arg(z.turnier.ohnePlatz() ? QStringLiteral("–") : QString::fromStdString(platzText(z.turnier)),
                          z.gesamt.ohnePlatz() ? QStringLiteral("–") : QString::fromStdString(platzText(z.gesamt)))
                     .arg(z.startnummer)
                     .arg(st ? QString::fromStdString(anzeigename(*st)).toHtmlEscaped() : QString());
        }
        s += QStringLiteral("</table>");
    }
    return s;
}

} // namespace

void AblaufSeite::fuelleKombination()
{
    Turnier *t = turnier();
    if (!t || !m_kombiBox)
        return;
    const Veranstaltung &v = *m_k.v;
    QStringList text;
    for (const std::string &x : kombinationshinweise(v, *t))
        text << regelsatz(x);
    const Turnier *fuehrend = fuehrendesTurnier(v, *t);
    m_fuellt = true;
    m_kombiPartner->clear();
    if (fuehrend) {
        // Partnerturnier: nur anzeigen, verknüpft wird im führenden Turnier.
        m_kombiPartner->addItem(titelVon(v, *fuehrend), fuehrend->id);
        m_kombiVon->setText(qs(fuehrend->kombination.genehmigtVon));
        m_kombiAm->setText(qs(fuehrend->kombination.genehmigtAm));
    } else {
        m_kombiPartner->addItem(tr("– kein anderes Turnier –"), 0);
        for (const Turnier &o : v.turniere) {
            if (o.id == t->id || !gemeinsamTanzbar(o, *t) || o.kombination.gesetzt() || verbandDesTurniers(o) == Verband::TAF)
                continue;
            if (const Turnier *x = fuehrendesTurnier(v, o); x && x->id != t->id)
                continue;
            if (!o.runden.empty())
                continue;
            m_kombiPartner->addItem(titelVon(v, o), o.id);
        }
        const int partner = t->kombination.gesetzt() ? t->kombination.mitTurnierIds.front() : 0;
        m_kombiPartner->setCurrentIndex(std::max(0, m_kombiPartner->findData(partner)));
        m_kombiVon->setText(qs(t->kombination.genehmigtVon));
        m_kombiAm->setText(qs(t->kombination.genehmigtAm));
        if (text.isEmpty())
            text << regelText(*m_k.v, *t, tr("Zwei Turniere gemeinsam tanzen, Plätze und Aufstiegspunkte getrennt (TSO F I 6.1). Nur auf Antrag, wenn "
                       "ein Turnier allein nicht durchführbar wäre (F I 6.2.2); die Entscheidung muss vor Turnierbeginn "
                       "vorliegen (F I 6.2.6)."));
    }
    m_fuellt = false;
    const bool vorStart = t->runden.empty() && !fuehrend;
    const bool kombiniert = t->kombination.gesetzt() || fuehrend;
    m_kombiBox->setVisible(kombiniert || m_kombiOffen);
    m_kombiBox->setTitle(regelText(*m_k.v, *t, tr("Kombiniertes Turnier (TSO F I 6.1/6.2)")));
    m_kombiOeffnen->setToolTip(regelText(*m_k.v, *t, tr("Zwei Turniere gemeinsam tanzen, Plätze und Aufstiegspunkte getrennt (TSO F I 6.1/6.2). "
                                                        "Nur auf Antrag und mit Genehmigung.")));
    m_kombiPartner->setEnabled(vorStart && !t->kombination.gesetzt());
    m_kombiVon->setReadOnly(!vorStart);
    m_kombiAm->setReadOnly(!vorStart);
    m_kombiKnopf->setVisible(vorStart);
    m_kombiKnopf->setText(t->kombination.gesetzt() ? tr("Genehmigung speichern / Meldungen übernehmen") : tr("Kombinieren"));
    m_kombiLoesen->setVisible(vorStart && t->kombination.gesetzt());
    QString html = text.join(QStringLiteral("\n"));
    if (fuehrend) {
        const QString teil = teilergebnisHtml(v, *fuehrend, t->id);
        if (platzierungAusgewertet(*fuehrend) && !teil.isEmpty()) {
            m_kombiText->setTextFormat(Qt::RichText);
            m_kombiText->setText(html.toHtmlEscaped().replace(QStringLiteral("\n"), QStringLiteral("<br>")) + teil);
            return;
        }
    }
    m_kombiText->setTextFormat(Qt::PlainText);
    m_kombiText->setText(html);
}

// Kombinieren und Lösen ändern zwei Turniere (Meldungen wandern). Am
// Arbeitsplatz ginge nur das gehaltene Turnier an den Hauptrechner; daher nur
// am Hauptrechner bzw. ohne Netz (Arbeitsplatz erkennbar an starterGesperrt).
QString AblaufSeite::kombiNurAmHauptrechner() const
{
    if (m_k.starterGesperrt && !m_k.starterGesperrt().isEmpty())
        return tr("Kombinieren und Lösen ändern zwei Turniere und gehen nur am Hauptrechner.");
    return {};
}

// Änderungen an zwei Turnieren gehen nur, wenn kein anderer Rechner eines der übrigen führt: Dessen nächste Eingabe
// überschriebe sie. Vor und nach einer Rückfrage prüfen.
bool AblaufSeite::anderswoBearbeitet(const std::vector<int> &turnierIds, const QString &titel)
{
    for (int id : turnierIds)
        if (const QString wer = m_k.turnierBearbeitetVon ? m_k.turnierBearbeitetVon(id) : QString(); !wer.isEmpty()) {
            meldung(titel, tr("Das andere Turnier wird gerade an %1 bearbeitet.").arg(wer));
            return true;
        }
    return false;
}

void AblaufSeite::kombinieren()
{
    Turnier *t = turnier();
    if (!t || m_fuellt)
        return;
    Veranstaltung &v = *m_k.v;
    const int partner = t->kombination.gesetzt() ? t->kombination.mitTurnierIds.front() : m_kombiPartner->currentData().toInt();
    if (partner == 0) {
        meldung(tr("Kombiniertes Turnier"), tr("Bitte das Turnier wählen, das gemeinsam getanzt wird."));
        return;
    }
    if (const QString grund = kombiNurAmHauptrechner(); !grund.isEmpty()) {
        meldung(tr("Kombiniertes Turnier"), regelsatz(grund));
        return;
    }
    if (anderswoBearbeitet({partner}, tr("Kombiniertes Turnier")))
        return;
    const Turnier *p = nullptr;
    for (const Turnier &o : v.turniere)
        if (o.id == partner)
            p = &o;
    if (!p)
        return;
    if (!t->kombination.gesetzt()) {
        const Kombinationspruefung pr = pruefeKombination(v, *t, *p);
        QString frageText = regelsatz(pr.zeile) + QStringLiteral(".\n\n");
        for (const std::string &z : pr.zusatz)
            frageText += regelsatz(z) + u'\n';
        if (const std::string x = startgeldluecke({t, p}); !x.empty())
            frageText += kernText(x) + QStringLiteral("\n\n");
        frageText += tr("Die Meldungen von „%1“ werden in dieses Turnier übernommen und behalten ihre Zugehörigkeit. "
                        "Kombinieren?")
                         .arg(titelVon(v, *p));
        if (!frage(tr("Kombiniertes Turnier"), frageText, tr("Kombinieren")))
            return;
    }
    if (anderswoBearbeitet({partner}, tr("Kombiniertes Turnier"))) // während der Rückfrage geöffnet
        return;
    const std::string f = kombiniere(v, t->id, partner, m_kombiVon->text().trimmed().toStdString(),
                                     m_kombiAm->text().trimmed().toStdString());
    if (!f.empty()) {
        meldung(tr("Kombiniertes Turnier"), regelsatz(f));
        return;
    }
    geaendert();
    aktualisiere();
}

void AblaufSeite::meldungenUebernehmen()
{
    Turnier *t = turnier();
    if (!t || !t->kombination.gesetzt())
        return;
    const QString titel = tr("Kombiniertes Turnier");
    if (const QString grund = kombiNurAmHauptrechner(); !grund.isEmpty()) {
        meldung(titel, regelsatz(grund));
        return;
    }
    const std::vector<int> partner = t->kombination.mitTurnierIds;
    if (anderswoBearbeitet(partner, titel))
        return;
    for (int id : partner)
        if (const std::string f = kombiniere(*m_k.v, t->id, id, t->kombination.genehmigtVon, t->kombination.genehmigtAm); !f.empty())
            meldung(titel, regelsatz(f));
    geaendert();
    aktualisiere();
}

void AblaufSeite::kombinationLoesen()
{
    Turnier *t = turnier();
    if (!t || !t->kombination.gesetzt())
        return;
    if (const QString grund = kombiNurAmHauptrechner(); !grund.isEmpty()) {
        meldung(tr("Kombiniertes Turnier"), regelsatz(grund));
        return;
    }
    const std::vector<int> andere = t->kombination.mitTurnierIds;
    if (anderswoBearbeitet(andere, tr("Kombiniertes Turnier")))
        return;
    if (!frage(tr("Kombiniertes Turnier"), tr("Kombination lösen? Die Meldungen gehen zurück in ihre Turniere."), tr("Kombination lösen")))
        return;
    if (anderswoBearbeitet(andere, tr("Kombiniertes Turnier"))) // während der Rückfrage geöffnet
        return;
    if (const std::string f = loeseKombination(*m_k.v, t->id); !f.empty()) {
        meldung(tr("Kombiniertes Turnier"), regelsatz(f));
        return;
    }
    geaendert();
    aktualisiere();
}

void AblaufSeite::waehleTurnierleiter(int index)
{
    m_tl->setCurrentIndex(index);
    rolleGewaehlt(Planrolle::Turnierleiter);
}

void AblaufSeite::rolleGewaehlt(Planrolle rolle)
{
    Turnier *t = turnier();
    if (!t || m_fuellt)
        return;
    QComboBox *c = rolle == Planrolle::Beisitzer ? m_beisitzer : rolle == Planrolle::Chairperson ? m_chair : m_tl;
    const int neu = c->currentData().toInt();
    Rollen r = t->rollen;
    if (rolle == Planrolle::Beisitzer) {
        if (neu == (r.beisitzerIds.empty() ? 0 : r.beisitzerIds.front()))
            return;
        r.beisitzerIds = neu ? std::vector<int>{neu} : std::vector<int>{};
    } else {
        int &id = rolle == Planrolle::Chairperson ? r.chairmanId : r.turnierleiterId;
        if (std::exchange(id, neu) == neu)
            return;
    }
    // TSO D 2.2: nach Turnierbeginn nur mit Begründung, Vermerk im Turnierbericht.
    if (!leitungswechselBestaetigt(this, *m_k.v, *t, r, jetzt(), m_text)) {
        fuellePruefung();
        return;
    }
    const Rollen vorher = std::exchange(t->rollen, r);
    geaendert();
    aktualisiereStatus();
    warneLeitungslizenz(this, *m_k.v, *t, vorher);
}

QString AblaufSeite::nameMitSperre(const Starter &s) const
{
    return istGesperrt(s) ? tr("%1 (gesperrt)").arg(paarName(s)) : paarName(s);
}

void AblaufSeite::fuelleCheckin()
{
    Turnier *t = turnier();
    fuelleWrListe();
    m_fuellt = true;
    std::vector<Meldung *> ms;
    for (auto &m : t->meldungen)
        if (m.status != Meldestatus::Abgemeldet)
            ms.push_back(&m);
    std::sort(ms.begin(), ms.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    const Tabellenaufbau aufbau(m_checkin);
    m_checkin->setRowCount(static_cast<int>(ms.size()));
    m_checkin->horizontalHeaderItem(1)->setText(starterText(*m_k.v, *t, tr("Paar")));
    m_checkin->setAccessibleName(starterText(*m_k.v, *t, tr("Check-in-Liste der gemeldeten Paare")));
    m_nachmeldenKnopf->setText(starterText(*m_k.v, *t, tr("Paar nachmelden …")));
    for (int z = 0; z < static_cast<int>(ms.size()); ++z) {
        const Meldung &m = *ms[static_cast<size_t>(z)];
        const Starter *s = findeStarter(*m_k.v, m.starterId);
        m_checkin->setItem(z, 0, fest(QString::number(m.startnummer), Qt::AlignRight | Qt::AlignVCenter));
        m_checkin->setItem(z, 1, fest((s ? nameMitSperre(*s) : QString())
                                      + (m.status == Meldestatus::Nachgemeldet ? tr(" (nachgemeldet)") : QString())
                                      + sonderstartZusatz(m.sonderstart)));
        m_checkin->setItem(z, 2, fest(s ? qs(vereinOderNation(s->verein)) : QString()));
        auto *box = new QComboBox(m_checkin);
        for (Anwesenheit a : {Anwesenheit::Offen, Anwesenheit::Anwesend, Anwesenheit::FehltEntschuldigt,
                              Anwesenheit::FehltUnentschuldigt})
            box->addItem(anwesenheitText(a), static_cast<int>(a));
        box->setCurrentIndex(static_cast<int>(m.anwesenheit));
        const int nr = m.startnummer;
        connect(box, &QComboBox::activated, this,
                [this, box, nr] { setzeAnwesenheit(nr, static_cast<Anwesenheit>(box->currentData().toInt())); });
        box->installEventFilter(m_radsperre);
        m_checkin->setCellWidget(z, 3, box);
    }
    m_fuellt = false;
}

void AblaufSeite::setzeAnwesenheit(int startnummer, Anwesenheit a)
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (Meldung *m = findeMeldung(*t, startnummer)) {
        if (const std::string grund = anwesenheitGesperrt(*m_k.v, *t, m->starterId, a); !grund.empty()) {
            meldung(tr("Check-in"), kernText(grund));
        } else {
            m->anwesenheit = a;
            geaendert();
        }
    }
    if (t->ablauf.schritt == Ablaufschritt::Checkin)
        fuelleCheckin();
    aktualisiereStatus();
}

void AblaufSeite::alleAnwesend()
{
    Turnier *t = turnier();
    if (!t)
        return;
    for (Meldung &m : t->meldungen)
        if (m.status != Meldestatus::Abgemeldet && m.anwesenheit == Anwesenheit::Offen)
            m.anwesenheit = Anwesenheit::Anwesend;
    geaendert();
    fuelleCheckin();
    aktualisiereStatus();
}

void AblaufSeite::nachmeldeDialog()
{
    Turnier *t = turnier();
    if (!t)
        return;
    const auto gesperrt = [this] {
        const QString grund = m_k.nachmeldenGesperrt ? m_k.nachmeldenGesperrt() : QString();
        if (!grund.isEmpty())
            meldung(tr("Paar nachmelden"), grund);
        return !grund.isEmpty();
    };
    if (gesperrt())
        return;
    const bool arbeitsplatz = m_k.arbeitsplatz && m_k.arbeitsplatz();
    QDialog d(this);
    d.setWindowTitle(starterText(*m_k.v, *t, tr("Paar nachmelden")));
    auto *form = new QFormLayout(&d);
    // Gemeinsam getanzt: Zu welchem der Turniere das Paar gehört, entscheidet über Platz, Startgeld und ESV-Datei (F I 7.1.10).
    std::vector<const Turnier *> gemeinsam{t};
    for (const Turnier *p : partnerturniere(*m_k.v, *t))
        gemeinsam.push_back(p);
    auto *zuTurnier = new QComboBox(&d);
    zuTurnier->setObjectName(QStringLiteral("nachmeldenZu"));
    zuTurnier->setPlaceholderText(tr("Bitte wählen"));
    for (const Turnier *p : gemeinsam)
        zuTurnier->addItem(titelVon(*m_k.v, *p), p->id);
    zuTurnier->setCurrentIndex(gemeinsam.size() > 1 ? -1 : 0);
    if (gemeinsam.size() > 1)
        form->addRow(tr("Nachmelden zu"), zuTurnier);
    else
        zuTurnier->hide();
    const auto ursprung = [&]() -> const Turnier & { return *gemeinsam[static_cast<std::size_t>(std::max(0, zuTurnier->currentIndex()))]; };
    auto *partner = new QLineEdit(&d);
    auto *partnerin = new QLineEdit(&d);
    auto *verein = new QLineEdit(&d);
    // Formation/Mannschaft: ein Name; Solo: eine Person.
    const StarterArt starterart = starterartDesTurniers(*t, regelnDesTurniers(*m_k.v, *t));
    form->addRow(starterart == StarterArt::Team ? tr("Name") : starterart == StarterArt::Einzel ? tr("Starter") : tr("Partner"),
                 partner);
    if (starterart == StarterArt::Paar)
        form->addRow(tr("Partnerin"), partnerin);
    else
        partnerin->hide();
    form->addRow(tr("Verein"), verein);
    // F I 6.6, C 12.4.1: mittanzender Sieger / Aufsteiger als solche vermerken.
    auto *art = new QComboBox(&d);
    form->addRow(tr("Art der Nachmeldung"), art);
    auto *esv = new QLabel(tr("Die ESV erlaubt zu diesem Turnier keine Nachmeldungen, nur mittanzende Sieger und Aufsteiger."), &d);
    esv->setObjectName(QStringLiteral("hinweis"));
    esv->setWordWrap(true);
    form->addRow(esv);
    const auto zeigeArten = [&, form, art, esv] { // was die ESV erlaubt, gilt je Turnier
        const QVariant vorher = art->currentData();
        art->clear();
        for (Sonderstart s : {Sonderstart::Keine, Sonderstart::MittanzenderSieger, Sonderstart::Aufsteiger})
            if (nachmeldungGesperrt(ursprung(), s).empty())
                art->addItem(sonderstartName(s), static_cast<int>(s));
        art->setCurrentIndex(std::max(0, art->findData(vorher)));
        form->setRowVisible(esv, !nachmeldungGesperrt(ursprung()).empty());
    };
    zeigeArten();
    connect(zuTurnier, &QComboBox::currentIndexChanged, &d, zeigeArten);
    // Nachmelder mit der Starterliste der ESV abgleichen (docs/anforderungen-dtv.md 5.1): nur per Nummer, nur hier.
    std::optional<EsvStarter> esvStarter;
    if (std::any_of(gemeinsam.begin(), gemeinsam.end(), [](const Turnier *p) { return p->ausEsv && p->esvNachmeldung; })) {
        auto *nummer = new QLineEdit(&d);
        nummer->setPlaceholderText(tr("DE-Nummer einer Person oder Starter-ID"));
        auto *holen = new QPushButton(tr("Aus der ESV ergänzen"), &d);
        holen->setAutoDefault(false);
        auto *befund = new QLabel(&d);
        befund->setWordWrap(true);
        auto *zeile = new QHBoxLayout;
        zeile->addWidget(nummer, 1);
        zeile->addWidget(holen);
        form->addRow(tr("Nummer bei der ESV"), zeile);
        form->addRow(befund);
        const EsvBestand bestand = esvBestand();
        const QString wettbewerbsart = esvWettbewerbsartSchluessel(*t);
        if (!bestand.hatNachmelder(wettbewerbsart)) {
            holen->setEnabled(false);
            befund->setText(tr("Auf diesem Rechner liegt keine Starterliste der ESV vor. Sie kommt mit „ESV: Startliste aktualisieren …“."));
        }
        connect(nummer, &QLineEdit::textChanged, &d, [&, befund] { // andere Nummer: der Fund gilt nicht mehr
            if (esvStarter)
                befund->clear();
            esvStarter.reset();
            for (QLineEdit *e : {partner, partnerin, verein})
                e->setReadOnly(false);
        });
        connect(holen, &QPushButton::clicked, &d, [&, nummer, befund, bestand, wettbewerbsart] {
            const QList<EsvStarter> treffer = bestand.nachmelder(wettbewerbsart, nummer->text());
            if (treffer.isEmpty()) {
                befund->setText(tr("Zu dieser Nummer führt die Starterliste der ESV niemanden."));
                return;
            }
            const auto text = [&](const EsvStarter &es) {
                Starter x;
                uebernimmNachmelder(x, es, *t);
                QStringList buch;
                for (const Startbuchstand &b : x.startbuch)
                    buch << QStringLiteral("%1 %2 %3").arg(qs(b.turnierart), qs(b.startgruppe), qs(b.startklasse)).simplified();
                const QString name = paarName(x).trimmed();
                return QStringLiteral("%1 %2 (%3)").arg(QString::number(es.id), name, buch.join(QStringLiteral(", "))).simplified();
            };
            int wahl = 0;
            if (treffer.size() > 1) {
                QStringList l;
                for (const EsvStarter &es : treffer)
                    l << text(es);
                bool ok = false;
                wahl = static_cast<int>(l.indexOf(QInputDialog::getItem(&d, tr("Mehrere Starter"), tr("Welcher Starter?"), l, 0, false, &ok)));
                if (!ok || wahl < 0)
                    return;
            }
            Starter x;
            x.art = starterart;
            uebernimmNachmelder(x, treffer.at(wahl), *t);
            if (x.art != starterart) {
                befund->setText(tr("Dieser Eintrag passt nicht zur Wettbewerbsart des Turniers."));
                return;
            }
            esvStarter = treffer.at(wahl);
            befund->setText(tr("Gefunden: %1").arg(text(*esvStarter)));
            const auto name = [](const Person &p) { return qs(p.vorname + " " + p.nachname).simplified(); };
            const std::pair<QLineEdit *, QString> felder[] = {
                {partner, starterart == StarterArt::Team ? qs(x.teamname) : name(x.partner)}, {partnerin, name(x.partnerin)}, {verein, qs(x.verein.name)}};
            for (const auto &[feld, wert] : felder)
                if (!wert.isEmpty()) {
                    feld->setText(wert);
                    feld->setReadOnly(true);
                }
        });
    }
    // Aus der Starterliste vervollständigen, damit niemand ein zweites Mal angelegt wird (eine Sperre gälte dann nicht).
    {
        const auto voll = [](const Person &p) { return qs(p.vorname + " " + p.nachname).simplified(); };
        auto *modell = new QStandardItemModel(&d);
        for (const Starter &x : m_k.v->starter) {
            if (x.art != starterart)
                continue;
            const QString eins = starterart == StarterArt::Team ? qs(x.teamname) : voll(x.partner);
            auto *item = new QStandardItem(starterart == StarterArt::Paar ? eins + QStringLiteral(" / ") + voll(x.partnerin) : eins);
            if (!x.verein.name.empty())
                item->setText(item->text() + QStringLiteral(" – ") + qs(x.verein.name));
            item->setData(eins, Qt::UserRole + 1);
            item->setData(x.id, Qt::UserRole);
            modell->appendRow(item);
        }
        auto *fertig = new QCompleter(modell, partner);
        fertig->setObjectName(QStringLiteral("starterVorschlag"));
        fertig->setCaseSensitivity(Qt::CaseInsensitive);
        fertig->setFilterMode(Qt::MatchContains);
        partner->setCompleter(fertig);
        // So breit wie der längste Eintrag: Erst Partnerin und Verein unterscheiden gleiche Namen.
        int breite = 0;
        for (int z = 0; z < modell->rowCount(); ++z)
            breite = std::max(breite, partner->fontMetrics().horizontalAdvance(modell->item(z)->text()));
        fertig->popup()->setMinimumWidth(std::min(breite + 48, 760));
        connect(fertig, qOverload<const QModelIndex &>(&QCompleter::activated), &d, [this, partner, partnerin, verein, voll](const QModelIndex &wahl) {
            const Starter *x = findeStarter(*m_k.v, wahl.data(Qt::UserRole).toInt());
            if (!x)
                return;
            const QString eins = wahl.data(Qt::UserRole + 1).toString(), zwei = voll(x->partnerin), v = qs(x->verein.name);
            // Nach dem Vervollständiger setzen: Er schreibt sonst den ganzen Eintrag ins Feld.
            QMetaObject::invokeMethod(partner, [=] {
                partner->setText(eins);
                partnerin->setText(zwei);
                verein->setText(v);
            }, Qt::QueuedConnection);
        });
    }
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    form->addRow(k);
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    k->button(QDialogButtonBox::Ok)->setEnabled(zuTurnier->currentIndex() >= 0);
    connect(zuTurnier, &QComboBox::currentIndexChanged, &d, [k](int i) { k->button(QDialogButtonBox::Ok)->setEnabled(i >= 0); });
    if (d.exec() != QDialog::Accepted || partner->text().trimmed().isEmpty() || gesperrt())
        return;
    // Schon in der Veranstaltung (anderes Turnier): denselben Starter melden, nicht verdoppeln.
    Starter *vorhanden = nullptr;
    if (esvStarter)
        for (Starter &x : m_k.v->starter)
            if (istDerselbeStarter(x, *esvStarter))
                vorhanden = &x;
    // Ohne Treffer der ESV: dieselben Namen (und kein anderer Verein) sind derselbe Starter.
    if (!vorhanden) {
        const auto gleich = [](const QString &a, const QString &b) { return a.simplified().compare(b.simplified(), Qt::CaseInsensitive) == 0; };
        const auto voll = [](const Person &p) { return qs(p.vorname + " " + p.nachname); };
        for (Starter &x : m_k.v->starter)
            if (x.art == starterart && gleich(partner->text(), starterart == StarterArt::Team ? qs(x.teamname) : voll(x.partner))
                && (starterart != StarterArt::Paar || gleich(partnerin->text(), voll(x.partnerin)))
                && (verein->text().trimmed().isEmpty() || x.verein.name.empty() || gleich(verein->text(), qs(x.verein.name))))
                vorhanden = &x;
    }
    // Im anderen Turnier der Kombination abgemeldet: nach Rückfrage hierher (Befund KG-3).
    const Turnier *bisher = vorhanden ? bisherigesTurnierDerAbmeldung(*m_k.v, ursprung(), vorhanden->id) : nullptr;
    const QString bisherTitel = bisher ? titelVon(*m_k.v, *bisher) : QString();
    if (bisher
        && !frage(tr("Paar nachmelden"), tr("%1 ist für „%2“ gemeldet und dort abgemeldet.\n\nSoll das Paar stattdessen in „%3“ starten? „%2“ führt es dann "
                                            "nicht mehr, auch nicht als fehlend in der Ergebnisdatei für die ESV.")
                                             .arg(paarName(*vorhanden), bisherTitel, titelVon(*m_k.v, ursprung()))))
        return;
    if (!bisher && vorhanden && meldungVon(*t, vorhanden->id)) {
        Systemmeldung::information(this, tr("Paar nachmelden"), tr("%1 ist in diesem Turnier schon gemeldet.").arg(paarName(*vorhanden)));
        return;
    }
    if (const std::string grund = vorhanden && !bisher ? kombinationSperrtMeldung(*m_k.v, ursprung(), vorhanden->id) : std::string(); !grund.empty()) {
        meldung(tr("Paar nachmelden"), regelsatz(grund));
        return;
    }
    if (vorhanden && ursprung().id != t->id && meldungVon(ursprung(), vorhanden->id)) { // ältere Datei; ändert zwei Turniere
        meldung(tr("Paar nachmelden"), tr("Die Meldung steht noch in „%1“. Bitte „Sonderfall …“, „Meldungen übernehmen …“ wählen (im Netz am Hauptrechner).")
                                           .arg(titelVon(*m_k.v, ursprung())));
        return;
    }
    // Die gemeinsame Nummer eines schon geführten Starters steht in der Starterliste des Hauptrechners.
    if (arbeitsplatz && vorhanden && m_k.v->startnummernModus != StartnummernModus::JeTurnier && brauchtNeueNummer(*m_k.v, *t, vorhanden->id)) {
        meldung(tr("Paar nachmelden"), m_k.starterGesperrt());
        return;
    }
    Starter s;
    // Am Arbeitsplatz aus einem eigenen Bereich: Der Hauptrechner oder ein anderer
    // Arbeitsplatz vergibt vielleicht gerade dieselbe nächste ID.
    s.id = vorhanden ? vorhanden->id
           : arbeitsplatz ? QRandomGenerator::global()->bounded(1'000'000, 1'000'000'000)
                          : naechsteId(m_k.v->starter);
    s.art = starterart;
    if (starterart == StarterArt::Team) {
        s.teamname = partner->text().trimmed().toStdString();
    } else {
        s.partner = personAus(partner->text());
        s.partnerin = personAus(partnerin->text());
    }
    s.verein.name = verein->text().trimmed().toStdString();
    if (esvStarter && !(arbeitsplatz && vorhanden)) // vorhandene Starterdaten ändert nur der Hauptrechner
        uebernimmNachmelder(vorhanden ? *vorhanden : s, *esvStarter, *t);
    if (!vorhanden)
        m_k.v->starter.push_back(s);
    Turnier *zu = t;
    for (Turnier &x : m_k.v->turniere)
        if (x.id == ursprung().id)
            zu = &x;
    if (bisher)
        setzeMeldungUm(*m_k.v, *zu, s.id);
    Meldung &m = melde(*m_k.v, *zu, s.id);
    m.status = Meldestatus::Nachgemeldet;
    m.anwesenheit = Anwesenheit::Anwesend;
    m.sonderstart = static_cast<Sonderstart>(art->currentData().toInt());
    merkeNachmeldung(*zu, m);
    vermerke(*t, jetzt(), "Nachmeldung",
             m.sonderstart == Sonderstart::Keine
                 ? satz("Nr. %1 nachgemeldet.", m.startnummer)
                 : satz("Nr. %1 nachgemeldet als %2.", m.startnummer, m.sonderstart == Sonderstart::Aufsteiger ? SATZTEXT("Aufsteiger") : SATZTEXT("mittanzender Sieger")));
    if (!bisherTitel.isEmpty())
        vermerke(*t, jetzt(), "Nachmeldung",
                 satz("Nr. %1 war in „%2“ abgemeldet und startet stattdessen in „%3“.", m.startnummer, bisherTitel.toStdString(), titelVon(*m_k.v, *zu).toStdString()));
    geaendert();
    aktualisiere();
}

namespace {
QString nummernText(const std::vector<int> &nummern, const QString &trenner)
{
    QStringList l;
    for (int n : nummern)
        l << QString::number(n);
    return l.join(trenner);
}

// Was angesagt wird, etwas größer als die übrige Seite.
QString grossesHtml(const QString &html)
{
    return QStringLiteral("<div style='font-size:%1'>%2</div>").arg(schriftmass(Schriftstufe::Titel), html);
}

int gruppenzahl(const Auslosung &a)
{
    std::size_t n = 0;
    for (const auto &tanz : a)
        n = std::max(n, tanz.size());
    return static_cast<int>(n);
}
} // namespace

// Gruppen je Tanz: bis vier nebeneinander, mehr untereinander (sonst wird es zu schmal).
QStringList AblaufSeite::begegnungsZeilen(const Runde &r) const
{
    QStringList l;
    if (r.auslosung.gruppen.empty())
        return l;
    int i = 0;
    for (const std::vector<int> &p : r.auslosung.gruppen.front()) {
        ++i;
        l << (p.size() == 2 ? tr("Battle %1: %2 gegen %3").arg(i).arg(p[0]).arg(p[1])
                            : tr("Battle %1: %2 (Freilos)").arg(i).arg(p.empty() ? 0 : p[0]));
    }
    return l;
}

QString AblaufSeite::partnerHtml(const Turnier &t, const Turnier &anderes, const Runde &r) const
{
    const auto zelle = [](const QString &x) { return QStringLiteral("<td style='padding:3px 20px 3px 0; vertical-align:top'>%1</td>").arg(x.toHtmlEscaped()); };
    const auto &taenze = effektiveTaenze(t, r);
    QString zeilen = QStringLiteral("<tr>") + zelle(tr("Tanz")) + zelle(istPlatzierungsrunde(r) ? tr("Durchgang") : tr("Gruppe"))
                     + zelle(tr("Nr. %1 + Nr. %2").arg(anzeigeWettbewerbsart(t.wettbewerbsart), anzeigeWettbewerbsart(anderes.wettbewerbsart)))
                     + QStringLiteral("</tr>");
    for (std::size_t d = 0; d < r.partner.size(); ++d) {
        std::map<int, QStringList> gruppen;
        for (const Partnerzuteilung &p : r.partner[d])
            gruppen[p.gruppe] << QStringLiteral("%1 + %2%3").arg(p.startnummer).arg(p.partner).arg(p.gewertet ? QString() : QStringLiteral("*"));
        bool erste = true;
        for (const auto &[g, paare] : gruppen) {
            zeilen += QStringLiteral("<tr>") + zelle(erste && d < taenze.size() ? anzeigeTanz(taenze[d]) : QString()) + zelle(QString::number(g))
                      + zelle(paare.join(QStringLiteral(",   "))) + QStringLiteral("</tr>");
            erste = false;
        }
    }
    QString html = QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen);
    const bool weitere = std::any_of(r.partner.begin(), r.partner.end(), [](const auto &tanz) {
        return std::any_of(tanz.begin(), tanz.end(), [](const Partnerzuteilung &p) { return !p.gewertet; });
    });
    if (weitere)
        html += QStringLiteral("<p>%1</p>").arg(tr("* weiterer Durchgang, wird nicht gewertet").toHtmlEscaped());
    return html;
}

QString AblaufSeite::auslosungHtml(const Turnier &t, const Runde &r) const
{
    if (r.begegnungen) // K.-o.: die Gruppen sind Paarungen, für alle Tänze dieselben
        return grossesHtml(begegnungsZeilen(r).join(QStringLiteral("<br>")));
    const Auslosung &los = r.auslosung.gruppen;
    const auto &taenze = effektiveTaenze(t, r);
    auto tanz = [&](std::size_t d) {
        return QStringLiteral("<b>%1</b>")
            .arg((d < taenze.size() ? anzeigeTanz(taenze[d]) : tr("Tanz %1").arg(d + 1)).toHtmlEscaped());
    };
    auto nummern = [](std::vector<int> g) {
        std::sort(g.begin(), g.end());
        return nummernText(g, QStringLiteral("&nbsp; "));
    };
    auto zelle = [](const QString &x) { return QStringLiteral("<td style='padding:3px 24px 3px 0'>%1</td>").arg(x); };
    auto grau = [](const QString &x) {
        return QStringLiteral("<span style='color:%1'>%2</span>").arg(htmlFarbe(Farbrolle::Gedaempft), x);
    };
    const int anzahl = gruppenzahl(los);
    const bool breit = anzahl <= 4;
    QString zeilen;
    if (breit) {
        zeilen = QStringLiteral("<tr>") + zelle(QString());
        for (int g = 0; g < anzahl; ++g)
            zeilen += zelle(grau(tr("Gruppe %1").arg(g + 1)));
        zeilen += QStringLiteral("</tr>");
    }
    for (std::size_t d = 0; d < los.size(); ++d) {
        if (breit)
            zeilen += QStringLiteral("<tr>") + zelle(tanz(d));
        for (std::size_t g = 0; g < los[d].size(); ++g)
            zeilen += breit ? zelle(nummern(los[d][g]))
                            : QStringLiteral("<tr>") + zelle(g == 0 ? tanz(d) : QString())
                                  + zelle(grau(tr("Gruppe %1").arg(g + 1))) + zelle(nummern(los[d][g]))
                                  + QStringLiteral("</tr>");
        if (breit)
            zeilen += QStringLiteral("</tr>");
    }
    return grossesHtml(QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen));
}

QString AblaufSeite::vortragLosHtml(const Turnier &t, const Runde &r) const
{
    const std::vector<int> folge = startfolge(t, r);
    QString los = !hatAuslosung(r) ? QString()
          : folge.empty() ? QStringLiteral("<p style='color:%1'><b>%2</b></p>")
                                .arg(htmlFarbe(Farbrolle::Fehler),
                                     tr("Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen.").toHtmlEscaped())
                          : startfolgeHtml(t, folge);
    QStringList gruppen;
    for (const Wrgruppe &g : r.wrGruppen) {
        QStringList wr;
        for (int id : g.wertungsrichterIds)
            wr << wrName(id);
        const QString gebiete = qs(gebieteText(g));
        gruppen << tr("WR-Gruppe „%1“%2: %3")
                       .arg(qs(g.name), gebiete.isEmpty() ? QString() : QStringLiteral(" (") + gebiete + QLatin1Char(')'),
                            wr.isEmpty() ? tr("noch nicht gelost") : wr.join(QStringLiteral(", ")));
    }
    if (istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln)) // AJS 24: alle werten alles
        for (std::size_t i = 0; i < r.ajs.gruppen.size() && i < r.ajs.regeln.gruppen.size(); ++i) {
            QStringList wr;
            for (int id : r.ajs.gruppen[i])
                wr << wrName(id);
            gruppen << tr("Gruppe %1: %2").arg(qs(r.ajs.regeln.gruppen[i]), wr.join(QStringLiteral(", ")));
        }
    if (!gruppen.isEmpty())
        los += QStringLiteral("<p>%1</p>").arg(gruppen.join(QLatin1Char('\n')).toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")));
    return los;
}

int AblaufSeite::spaetereVortragsrunde() const
{
    const Turnier *t = turnier();
    if (!t || !runde() || !runde()->einzelvortrag)
        return -1;
    const int ri = t->ablauf.runde + 1;
    return ri < static_cast<int>(t->runden.size()) && t->runden[static_cast<std::size_t>(ri)].einzelvortrag ? ri : -1;
}

void AblaufSeite::fuelleSpaetereLosung()
{
    const int ri = spaetereVortragsrunde();
    m_losSpaeter->setVisible(ri >= 0);
    if (ri < 0)
        return;
    const Turnier &t = *turnier();
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    m_losGruppe->setTitle(tr("Startfolge: %1").arg(anzeigeRunde(*m_k.v, t, t.ablauf.runde)));
    m_losSpaeter->setTitle(tr("Startfolge: %1").arg(anzeigeRunde(*m_k.v, t, ri)));
    m_losenSpaeter->setText(r.folgeNachNummer ? tr("Startfolge neu bilden") : hatAuslosung(r) ? tr("Neu auslosen …") : tr("Auslosen"));
    m_losTextSpaeter->setText(hatAuslosung(r) ? vortragLosHtml(t, r)
                                              : QStringLiteral("<p style='color:%1'>%2</p>")
                                                    .arg(htmlFarbe(Farbrolle::Gedaempft),
                                                         tr("Kann schon jetzt gelost werden, spätestens vor dieser Runde.").toHtmlEscaped()));
}

// Startfolge als Liste: Folge, Startnummer, Name.
QString AblaufSeite::startfolgeHtml(const Turnier &t, const std::vector<int> &folge) const
{
    const auto zelle = [](const QString &x, bool rechts) {
        return QStringLiteral("<td%1 style='padding:2px 16px 2px 0'>%2</td>").arg(rechts ? QStringLiteral(" align='right'") : QString(), x);
    };
    QString zeilen;
    for (std::size_t i = 0; i < folge.size(); ++i) {
        const Starter *s = starterMitNummer(*m_k.v, t, folge[i]);
        zeilen += QStringLiteral("<tr>")
                  + zelle(QStringLiteral("<span style='color:%1'>%2.</span>").arg(htmlFarbe(Farbrolle::Gedaempft)).arg(i + 1), true)
                  + zelle(QStringLiteral("<b>%1</b>").arg(folge[i]), true) + zelle(s ? paarName(*s).toHtmlEscaped() : QString(), false)
                  + QStringLiteral("</tr>");
    }
    return grossesHtml(QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen));
}

// Je Solotanz eine Spalte: Folge, Startnummer, Name; mehr als zwei Tänze laufen untereinander weiter.
QString AblaufSeite::solofolgenHtml(const Turnier &t, const Runde &r) const
{
    const auto &taenze = effektiveTaenze(t, r);
    QString zeilen, reihe;
    int spalte = 0;
    for (std::size_t d = 0; d < taenze.size(); ++d) {
        const std::vector<int> folge = solofolge(t, r, static_cast<int>(d));
        if (folge.empty())
            continue;
        reihe += QStringLiteral("<td valign='top' style='padding:6px 32px 0 0'><b>%1</b>%2</td>")
                     .arg(tr("%1 (solo)").arg(anzeigeTanz(taenze[d])).toHtmlEscaped(), startfolgeHtml(t, folge));
        if (++spalte % 2 == 0) {
            zeilen += QStringLiteral("<tr>%1</tr>").arg(reihe);
            reihe.clear();
        }
    }
    if (!reihe.isEmpty())
        zeilen += QStringLiteral("<tr>%1</tr>").arg(reihe);
    return QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen);
}

void AblaufSeite::waehleWeggelassenenTanz()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || !tanzWeglassenMoeglich(*t, t->ablauf.runde))
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Tanz weglassen"));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(tr("Getanzt werden alle fünf Tänze, außer die Chairperson lässt einen weg. Bei mehr als 60 Paaren ist das bis vor der 48er-Runde "
                               "vorgesehen, jede Runde ein anderer Tanz (WDSF Rules E.8.1.1). Die Wahl gilt nur für diese Runde und steht im Turnierbericht."),
                            &d);
    text->setWordWrap(true);
    l->addWidget(text);
    auto *form = new QFormLayout;
    auto *wahl = new QComboBox(&d);
    wahl->setObjectName(QStringLiteral("tanzWeglassenWahl"));
    wahl->addItem(tr("Alle Tänze tanzen"), QString());
    for (const std::string &tanz : t->taenze)
        wahl->addItem(tr("Ohne %1").arg(anzeigeTanz(tanz)), qs(tanz));
    const std::vector<std::string> bisher = weggelasseneTaenze(*t, *r);
    // Noch nichts entschieden: vorbelegt mit dem Tanz, der nach dem Wechsel je Runde an der Reihe ist.
    const std::string vorwahl = bisher.empty() ? faelligerTanz(*t, t->ablauf.runde, regelnDesTurniers(*m_k.v, *t)) : bisher.front();
    wahl->setCurrentIndex(vorwahl.empty() ? 0 : std::max(0, wahl->findData(qs(vorwahl))));
    form->addRow(tr("Tänze"), wahl);
    auto *von = new QLineEdit(&d);
    von->setObjectName(QStringLiteral("tanzWeglassenVon"));
    von->setPlaceholderText(tr("Name der Chairperson"));
    const Funktionaer *cp = t->rollen.chairmanId ? findeFunktionaer(*m_k.v, t->rollen.chairmanId) : nullptr;
    von->setText(!r->tanzwahlVon.empty() ? qs(r->tanzwahlVon) : cp ? qs(cp->name) : QString());
    form->addRow(tr("Entschieden von"), von);
    l->addLayout(form);
    auto *hinweis = new QLabel(&d);
    hinweis->setObjectName(QStringLiteral("tanzWeglassenHinweis"));
    hinweis->setWordWrap(true);
    setzeTextrolle(hinweis, Farbrolle::Fehler);
    l->addWidget(hinweis);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(b);
    const auto tanz = [wahl] { return wahl->currentData().toString().toStdString(); };
    // Die Hinweise sperren nicht: Die Chairperson entscheidet.
    const auto pruefe = [=, this, &d] {
        QStringList zeilen;
        if (const Turnier *jetzt = turnier())
            for (const std::string &x : tanzWeglassenHinweise(*jetzt, jetzt->ablauf.runde, tanz(), regelnDesTurniers(*m_k.v, *jetzt)))
                zeilen << QStringLiteral("⚠ ") + kernText(x);
        hinweis->setText(zeilen.join(QLatin1Char('\n')));
        hinweis->setVisible(!zeilen.isEmpty());
        von->setEnabled(!tanz().empty());
        b->button(QDialogButtonBox::Ok)->setEnabled(tanz().empty() || !von->text().trimmed().isEmpty());
        d.adjustSize();
    };
    connect(wahl, &QComboBox::currentIndexChanged, &d, pruefe);
    connect(von, &QLineEdit::textChanged, &d, pruefe);
    d.setMinimumWidth(460);
    pruefe();
    if (fuehreAus(d))
        lasseTanzDerRundeWeg(tanz(), von->text());
}

bool AblaufSeite::lasseTanzDerRundeWeg(const std::string &tanz, const QString &entschiedenVon)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return false;
    const std::string von = entschiedenVon.trimmed().toStdString();
    const std::vector<std::string> vorher = weggelasseneTaenze(*t, *r);
    if (vorher == (tanz.empty() ? std::vector<std::string>{} : std::vector<std::string>{tanz}) && (tanz.empty() || von == r->tanzwahlVon))
        return false;
    // Erst an einer Kopie: Eine Absage der Rückfrage lässt alles, wie es ist.
    Turnier probe = *t;
    const int ri = t->ablauf.runde;
    if (const std::string grund = tz::lasseTanzWeg(probe, ri, tanz, von); !grund.empty()) {
        meldung(tr("Tanz weglassen"), kernText(grund));
        return false;
    }
    const Runde &neu = probe.runden[static_cast<std::size_t>(ri)];
    const auto &alteFolge = effektiveTaenze(*t, *r);
    const bool neuGelost = r->auslosung.jeTanz && std::any_of(effektiveTaenze(probe, neu).begin(), effektiveTaenze(probe, neu).end(), [&](const std::string &x) {
        return std::find(alteFolge.begin(), alteFolge.end(), x) == alteFolge.end();
    });
    if (hatAuslosung(*r) && effektiveTaenze(probe, neu) != alteFolge
        && !frage(tr("Tanz weglassen"),
                  !hatAuslosung(neu) ? tr("Die Auslosung passt nicht zu den Tänzen: Sie entfällt und muss neu gemacht werden. Bereits gedruckte Zettel und "
                                          "Listen dieser Runde werden ungültig.\n\nWirklich ändern?")
                  : neuGelost        ? tr("Die Gruppen der übrigen Tänze bleiben, nur für den Tanz, der wieder dazukommt, werden neue gelost. Zettel und "
                                          "Listen dieser Runde bitte neu drucken.\n\nWirklich ändern?")
                                     : tr("Die Gruppen der übrigen Tänze bleiben. Bereits gedruckte Zettel und Listen dieser Runde werden ungültig."
                                          "\n\nWirklich ändern?"),
                  tr("Ändern")))
        return false;
    t = turnier(); // die Rückfrage lief dazwischen
    if (!t || !tz::lasseTanzWeg(*t, ri, tanz, von).empty())
        return false;
    vermerkeTanzwahl(*t, ri, tanz, von, jetzt(), regelnDesTurniers(*m_k.v, *t));
    geaendert();
    aktualisiere();
    return true;
}

void AblaufSeite::waehleSolotaenze()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Solotänze"));
    auto *l = new QVBoxLayout(&d);
    const auto vorgabe = solotaenzeVorgabe(*t, regelnDesTurniers(*m_k.v, *t));
    QStringList namen;
    for (const std::string &tanz : vorgabe)
        namen << anzeigeTanz(tanz);
    auto *text = new QLabel(istAjsRunde(*r) ? tr("Welche Tänze werden im Finale solo getanzt? Die übrigen tanzen alle gemeinsam. Üblich sind: %1.")
                                                  .arg(namen.join(QStringLiteral(", ")))
                                            : tr("Welche Tänze werden im Finale erst solo und dann in der Gruppe getanzt? Beide Auftritte zusammen sind eine Wertung. "
                                                 "Üblich sind zwei (%1).")
                                                  .arg(namen.join(QStringLiteral(", "))),
                            &d);
    text->setWordWrap(true);
    l->addWidget(text);
    // Grand Slams tanzen an jedem Ort eine andere Folge; vorgewählt ist der Ort der Veranstaltung.
    const auto folgen = solofolgenDerOrte(*t, regelnDesTurniers(*m_k.v, *t));
    QComboBox *ort = nullptr;
    if (!folgen.empty()) {
        ort = new QComboBox(&d);
        ort->setObjectName(QStringLiteral("solofolgeOrt"));
        ort->addItem(tr("Eigene Auswahl"));
        for (const Solofolge &f : folgen) {
            QStringList l;
            for (const std::string &tanz : f.taenze)
                l << (std::find(f.solo.begin(), f.solo.end(), tanz) != f.solo.end() ? tr("%1 (solo)") : QStringLiteral("%1")).arg(anzeigeTanz(tanz));
            ort->addItem(f.duell ? tr("%1 (Duell-Finale)").arg(qs(f.ort)) : qs(f.ort));
            ort->setItemData(ort->count() - 1,
                             f.duell ? tr("Kein Tanz solo und keiner mit allen: Je Tanz tanzen dreimal zwei Paare, jedes Paar trifft einmal auf jedes andere.")
                                     : l.join(QStringLiteral(", ")),
                             Qt::ToolTipRole);
        }
        auto *lo = new QHBoxLayout;
        auto *lt = new QLabel(tr("Tanzfolge des Grand Slams in:"), &d);
        lt->setBuddy(ort);
        lo->addWidget(lt);
        lo->addWidget(ort, 1);
        l->addLayout(lo);
        auto *folgetext = new QLabel(&d);
        folgetext->setWordWrap(true);
        l->addWidget(folgetext);
        connect(ort, &QComboBox::currentIndexChanged, folgetext, [ort, folgetext](int i) { folgetext->setText(ort->itemData(i, Qt::ToolTipRole).toString()); });
    }
    std::vector<QCheckBox *> kaesten;
    const auto taenze = effektiveTaenze(*t, *r);
    for (std::size_t i = 0; i < taenze.size(); ++i) {
        auto *k = new QCheckBox(anzeigeTanz(taenze[i]), &d);
        k->setChecked(istSoloauftritt(*t, *r, static_cast<int>(i)));
        l->addWidget(k);
        kaesten.push_back(k);
    }
    if (ort) {
        connect(ort, &QComboBox::currentIndexChanged, &d, [kaesten](int i) {
            for (QCheckBox *k : kaesten)
                k->setEnabled(i == 0);
        });
        const auto duell = std::find_if(folgen.begin(), folgen.end(), [](const Solofolge &f) { return f.duell; });
        ort->setCurrentIndex(istDuellfinale(*r) && duell != folgen.end() ? static_cast<int>(duell - folgen.begin()) + 1
                                                                         : solofolgeFuerOrt(folgen, m_k.v->turnierstaette.ort) + 1);
    }
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(b);
    if (!fuehreAus(d))
        return;
    std::vector<std::string> neu;
    Turnier *nt = turnier();
    std::string fehler;
    const Solofolge *folge = ort && ort->currentIndex() > 0 ? &folgen[static_cast<std::size_t>(ort->currentIndex() - 1)] : nullptr;
    for (std::size_t i = 0; i < kaesten.size(); ++i)
        if (folge ? std::find(folge->solo.begin(), folge->solo.end(), taenze[i]) != folge->solo.end() : kaesten[i]->isChecked())
            neu.push_back(taenze[i]);
    const bool duell = folge && folge->duell;
    bool gleich = nt && runde() && duell == istDuellfinale(*runde()) && (!folge || duell || folge->taenze == taenze);
    for (std::size_t i = 0; gleich && i < kaesten.size(); ++i)
        gleich = (std::find(neu.begin(), neu.end(), taenze[i]) != neu.end()) == istSoloauftritt(*nt, *runde(), static_cast<int>(i));
    if (gleich)
        return;
    if (nt && runde() && hatAuslosung(*runde())
        && !frage(tr("Solotänze"), istDuellfinale(*runde())
                                           ? tr("Die Duelle sind schon gelost. Die Auslosung entfällt; bereits gedruckte Zettel und Listen "
                                                "werden ungültig.\n\nWirklich ändern?")
                                           : tr("Die Startfolge der Solotänze ist schon festgelegt. Sie entfällt und muss neu gelost werden; bereits "
                                                "gedruckte Zettel und Listen werden ungültig.\n\nWirklich ändern?"), tr("Ändern")))
        return;
    if (!nt || !(folge ? setzeSolofolge(*nt, nt->ablauf.runde, *folge, regelnDesTurniers(*m_k.v, *nt), &fehler)
                       : setzeSolotaenze(*nt, nt->ablauf.runde, neu, regelnDesTurniers(*m_k.v, *nt), &fehler))) {
        QMessageBox::warning(this, tr("Solotänze"), kernText(fehler));
        return;
    }
    m_k.geaendert();
    aktualisiere(); // Los-Knopf und Hinweise der Rundenseite hängen an der Wahl
}

// Die Felder über der Auslosung gelten für das nächste Auslosen. Sagen sie etwas anderes als die vorhandene, steht das dabei.
void AblaufSeite::zeigeVorgabehinweis()
{
    const Turnier *t = turnier();
    const std::string h = t ? kreuzvorgabeHinweis(*t, t->ablauf.runde, regelnDesTurniers(*m_k.v, *t)) : std::string();
    m_vorgabeHinweis->setText(h.empty() ? QString() : QStringLiteral("⚠ ") + kernText(h));
    m_rundenForm->setRowVisible(m_vorgabeHinweis, !h.empty());
}

void AblaufSeite::zeigeLoshinweis()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    bool anders = false;
    if (t && r && hatAuslosung(*r) && !m_gruppen->isHidden()) {
        const Rundenauslosung &a = r->auslosung;
        const int gruppen = gruppenzahl(a.gruppen);
        const auto wahl = static_cast<Losart>(m_losart->currentIndex());
        // Von Hand oder extern: bekannt ist nur, ob je Tanz andere Gruppen tanzen.
        const bool losart = a.herkunft == Losherkunft::Ausgelost && !a.jeTanz
                                ? wahl == (a.startwert == 0 ? Losart::FesteGruppen : Losart::AlleTaenzeGleich)
                                : (wahl == Losart::JeTanz) == a.jeTanz;
        anders = m_gruppen->value() != gruppen || (gruppen > 1 && !losart); // eine Gruppe ist auf jede Art dieselbe
    }
    m_losHinweis->setText(anders ? QStringLiteral("⚠ ") + tr("Die Auslosung unten gilt weiter. Gruppenzahl und Losart wirken erst mit „Neu auslosen …“.") : QString());
    m_losHinweis->setVisible(anders);
}

void AblaufSeite::fuelleRundenermittlung()
{
    Turnier *t = turnier();
    m_rundenForm->setRowVisible(m_aufstellungRunde, hatAufstellung(*t));
    m_rundenForm->setRowVisible(m_onlineRunde, hatDigitaleAufstellung(*m_k.v, *t, true));
    Runde *r = runde();
    if (!r)
        return;
    m_rundenForm->setRowVisible(m_solotaenze, solofinaleMoeglich(*t, t->ablauf.runde, regelnDesTurniers(*m_k.v, *t)));
    m_solotaenze->setToolTip(istAjsRunde(*r) ? tr("Welche Tänze im Finale solo getanzt werden; bei absoluter Wertung gibt es dafür je Komponente einen Wert")
                                             : tr("Finale mit Solotänzen: Nach jedem Solotanz folgt derselbe Tanz in der Gruppe, beide ergeben eine Wertung"));
    m_rundenForm->setRowVisible(m_tanzfolge, verbandDesTurniers(*t) == Verband::WDSF && effektiveTaenze(*t, *r).size() > 1);
    m_rundenForm->setRowVisible(m_tanzWeglassen, tanzWeglassenMoeglich(*t, t->ablauf.runde));
    m_fuellt = true;
    const bool ajs = istAjsRunde(*r);
    const bool vorrunde = istAuswahlrunde(*r);
    const bool kreuz = vorrunde && !ajs;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    m_wertungsverfahren->clear();
    // Zur Wahl steht, was der Ablauf der Regelfassung für diese Runde zulässt.
    for (const Wertungsangebot &w : zulaessigeWertungen(*t, t->ablauf.runde, regeln)) {
        const auto verfahren = w.erfassung == "ajsWerte" ? Wertungsverfahren::Ajs : Wertungsverfahren::Kreuze;
        m_wertungsverfahren->addItem(anzeigeWertung(w.erfassung, w.auswertung), static_cast<int>(verfahren));
        m_wertungsverfahren->setItemData(m_wertungsverfahren->count() - 1, QString::fromStdString(w.name), Qt::UserRole + 1);
    }
    if (m_wertungsverfahren->findData(static_cast<int>(r->verfahren)) < 0) // Altdaten
        m_wertungsverfahren->addItem(ajs ? kernText("Absolute Wertung (AJS)") : vorrunde ? kernText("Kreuze") : kernText("Skating"),
                                     static_cast<int>(r->verfahren));
    m_wertungsverfahren->setCurrentIndex(m_wertungsverfahren->findData(static_cast<int>(r->verfahren)));
    const bool waehlbar = m_wertungsverfahren->count() > 1 && !r->einzelvortrag;
    m_wertungsverfahren->setEnabled(waehlbar);
    m_rundenForm->setRowVisible(m_wertungsverfahren, waehlbar);
    m_rundenForm->setRowVisible(m_ajsFestlegung, ajs);
    m_rundenForm->setRowVisible(m_vorgabe, kreuz);
    m_rundenForm->setRowVisible(m_eingabeart, !ajs);
    // Runde und Zahl der Paare stehen schon in der Überschrift.
    m_rundeInfo->setText(tr("Startnummern: %1").arg(nummernText(antretendePaare(*r), QStringLiteral(", "))));
    if (const std::string musik = musikangabe(*t, *r, regeln); !musik.empty())
        m_rundeInfo->setText(m_rundeInfo->text() + u'\n' + tr("Musik: %1").arg(kernText(musik)));
    // Vor dem Auslosen sagen, nicht erst am Turnierende (kern/abschluss.cpp): Danach kostet das Ersetzen die Wertungen.
    if (const int davor = t->ablauf.runde - 1; davor >= 0 && feldNachKorrekturOffen(*t, davor, regeln))
        m_rundeInfo->setText(QStringLiteral("⚠ ") + kernText(satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden",
                                                                  rundenName(*t, davor + 1), rundenName(*t, davor)))
                             + u'\n' + m_rundeInfo->text());
    // Der weggelassene Tanz steht auf dem Knopf: So bleibt er auch nach der Auslosung im Blick.
    const std::vector<std::string> ohne = weggelasseneTaenze(*t, *r);
    m_tanzWeglassen->setText(ohne.empty()             ? tr("Tanz weglassen …")
                             : r->tanzwahlVon.empty() ? tr("Ohne %1 (Vorschlag), entscheiden …").arg(anzeigeTanz(ohne.front()))
                                                      : tr("Ohne %1, ändern …").arg(anzeigeTanz(ohne.front())));
    m_vorgabe->setEnabled(kreuz);
    m_vorgabe->setValue(r->zuQualifizieren);
    zeigeVorgabehinweis();
    m_eingabeart->clear();
    auto eingabe = [this](const QString &text, Eingabeart art, Eingabemaske maske) {
        m_eingabeart->addItem(text, static_cast<int>(art) * 10 + static_cast<int>(maske));
    };
    if (kreuz) {
        eingabe(tr("Einzelkreuze nach der Runde (Zettel für Zettel)"), Eingabeart::Einzelkreuze, Eingabemaske::Zettel);
        eingabe(tr("Einzelkreuze nach jedem Tanz"), Eingabeart::Einzelkreuze, Eingabemaske::Tanz);
        // WDSF-Turniere: nur Einzelwertungen (Zertifizierung 2.6); eine schon so eingestellte Runde zeigt ihre Art weiter.
        const bool nurEinzelwertungen = verbandDesTurniers(*t) == Verband::WDSF;
        if (!nurEinzelwertungen || r->eingabeart == Eingabeart::Kreuzsumme) {
            eingabe(tr("Kreuzsummen je Wertungsrichter nach der Runde"), Eingabeart::Kreuzsumme, Eingabemaske::Summenzettel);
            eingabe(starterText(*m_k.v, *t, tr("Kreuzsumme je Paar")), Eingabeart::Kreuzsumme, Eingabemaske::Zettel);
        }
        m_eingabeart->setToolTip(QString());
    } else {
        eingabe(tr("Plätze nach der Runde (Zettel für Zettel)"), Eingabeart::Einzelkreuze, Eingabemaske::Zettel);
        eingabe(tr("Plätze nach jedem Tanz, verdeckt (Zettel für Zettel)"), Eingabeart::Einzelkreuze, Eingabemaske::Tanz);
        const bool offen = offeneWertungErlaubt(*t, regelnDesTurniers(*m_k.v, *t));
        if (offen || r->maske == Eingabemaske::TanzOffen)
            eingabe(tr("Plätze nach jedem Tanz, offen (Paar für Paar, wie angesagt)"), Eingabeart::Einzelkreuze, Eingabemaske::TanzOffen);
        m_eingabeart->setToolTip(offen ? QString()
                                                          : regelText(*m_k.v, *t, tr("Offene Wertung ist bei diesem Turnier nicht erlaubt: Hier wird nach jedem Tanz verdeckt gewertet (TSO F I 6.7.5).")));
    }
    m_eingabeart->setCurrentIndex(std::max(0, eingabeIndex(r->eingabeart, r->maske)));
    const bool vortrag = r->einzelvortrag; // Startfolge in jeder Runde, auch im Finale
    const bool solo = !vortrag && hatSolotaenze(*t, *r); // Finale mit Solotänzen: Startfolge je Solotanz
    const bool duell = istDuellfinale(*r);
    const bool losbar = vorrunde || vortrag || solo || duell;
    const bool gelost = losbar && hatAuslosung(*r);
    // Liegt eine Auslosung vor, zeigt das Feld ihre Gruppenzahl, sonst den Vorschlag.
    m_gruppen->setValue(gelost ? gruppenzahl(r->auslosung.gruppen) : gruppenvorschlag(*m_k.v, *t, t->ablauf.runde));
    m_gruppen->setVisible(vorrunde && !vortrag);
    m_losart->setVisible(vorrunde && !vortrag);
    // Feste Gruppen: WDSF (Zertifizierung 5.3) und DTV (Anforderungen 2014, 1.2), nicht TAF.
    m_losart->removeItem(static_cast<int>(Losart::FesteGruppen));
    if (verbandDesTurniers(*t) != Verband::TAF)
        m_losart->addItem(tr("feste Gruppen nach Startnummer"));
    m_losart->setCurrentIndex(static_cast<int>(losartDerRunde(*t, *r, regelnDesTurniers(*m_k.v, *t))));
    const bool partner = mitPartnerlosung(*t, regeln);
    if (r->begegnungen || partner) { // Paarungen nach Setzliste bzw. zugeloste Partner bilden die Gruppen
        m_gruppen->setVisible(false);
        m_losart->setVisible(false);
    }
    zeigeLoshinweis();
    m_losen->setVisible(losbar && !r->begegnungen && !partner);
    m_partnerLosen->setVisible(partner);
    m_partnerLosen->setText(r->partner.empty() ? tr("Partner losen") : tr("Partner neu losen …"));
    setzeHauptaktion(m_partnerLosen, partner && r->partner.empty());
    m_folge->setVisible((vortrag || solo) && !r->begegnungen && !partner);
    m_folge->setToolTip(solo ? tr("Startfolge jedes Solotanzes von Hand eintragen oder ändern")
                             : tr("Von Hand gezogene Startfolge eintragen, nach Startnummern sortieren oder die vorige Runde umkehren"));
    m_losen->setText(r->folgeNachNummer ? tr("Startfolge neu bilden") : gelost ? tr("Neu auslosen …") : tr("Auslosen"));
    m_losen->setToolTip(r->folgeNachNummer ? tr("Nach Startnummern: in der ersten Runde aufsteigend, danach abwechselnd ab- und aufsteigend (TSO I 17.2, I 60.4.1).") : QString());
    setzeHauptaktion(m_losen, losbar && !gelost); // der nächste Handgriff, solange „Weiter“ gesperrt ist
    m_losGruppe->setTitle(solo                           ? tr("Tänze der Runde, Startfolge der Solotänze")
                          : duell                        ? tr("Tänze der Runde, Auslosung der Duelle")
                          : !losbar                      ? tr("Tänze der Runde")
                          : !vortrag                     ? tr("Auslosung der Gruppen")
                          : r->wrGruppen.empty() && !ajs ? tr("Startfolge")
                                                         : tr("Startfolge und Wertungsrichter-Gruppen"));
    auto fehlerText = [](const QString &x) {
        return QStringLiteral("<p style='color:%1'><b>%2</b></p>").arg(htmlFarbe(Farbrolle::Fehler), x.toHtmlEscaped());
    };
    QString los;
    if (vortrag) {
        los = vortragLosHtml(*t, *r);
    } else if (!vorrunde) {
        const auto auftritte = auftritteDerRunde(*t, *r);
        const bool beides = std::any_of(auftritte.begin(), auftritte.end(), [](const auto &x) { return x.second; }) && !ajs;
        QStringList zeilen;
        for (const auto &[tanz, allein] : auftritte)
            zeilen << QStringLiteral("%1. ").arg(zeilen.size() + 1)
                          + (allein ? tr("%1 (solo)") : beides ? tr("%1 (Gruppe)") : QStringLiteral("%1")).arg(anzeigeTanz(tanz)).toHtmlEscaped();
        los = grossesHtml(zeilen.join(QStringLiteral("<br>")));
        const auto folgen = solofolgenDerOrte(*t, regeln);
        const int hier = ajs ? solofolgeFuerOrt(folgen, m_k.v->turnierstaette.ort) : -1;
        if (duell)
            los += QStringLiteral("<p>%1</p>").arg(tr("Duell-Finale: Je Tanz tanzen dreimal zwei Paare, jedes Paar trifft einmal auf jedes andere.").toHtmlEscaped());
        else if (hier >= 0 && folgen[static_cast<std::size_t>(hier)].duell)
            los += fehlerText(tr("Der Grand Slam in %1 endet mit einem Duell-Finale: bitte unter „Solotänze …“ wählen.").arg(qs(m_k.v->turnierstaette.ort)));
        // Für diese Turnierformen liegt keine Liste der Solotänze vor (Handbook 4.2: Grand Slam eigene Liste).
        else if (solo && ajs && (t->turnierform.find("Grand Slam") != std::string::npos || t->turnierform.find("Grand Prix") != std::string::npos))
            los += QStringLiteral("<p>%1</p>").arg((folgen.empty()
                                                        ? tr("Vorbelegt sind die Solotänze der World Open und der Meisterschaften. "
                                                             "Bitte mit den Vorgaben dieses Turniers vergleichen, zu ändern unter „Solotänze …“.")
                                                        : tr("Vorbelegt sind die Solotänze der World Open und der Meisterschaften. Grand Slams haben je Ort "
                                                             "eine eigene Tanzfolge: unter „Solotänze …“ den Ort wählen.")).toHtmlEscaped());
        else if (const int jahr = solo ? solotaenzeAusJahr(regeln, t->datum.empty() ? m_k.v->datumVon : t->datum) : 0)
            los += QStringLiteral("<p>%1</p>").arg(tr("Vorbelegt sind die Solotänze des Jahres %1. Die WDSF legt sie jedes Jahr neu fest: "
                                                      "bitte vergleichen, zu ändern unter „Solotänze …“.").arg(jahr).toHtmlEscaped());
        if (gelost && duell)
            los += (duelleGelost(*t, *r) ? QString() : fehlerText(tr("Passt nicht mehr zum Starterfeld – bitte neu auslosen oder unter „Sonderfall …“ eingeben.")))
                   + auslosungHtml(*t, *r);
        else if (gelost)
            los += solofolgenGelost(*t, *r) ? solofolgenHtml(*t, *r)
                                            : fehlerText(tr("Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen."));
    } else if (!gelost) {
        // Dass die Auslosung fehlt, steht neben „Weiter“.
        if (const std::string h = heathinweis(*m_k.v, *t, t->ablauf.runde, m_gruppen->value()); !h.empty())
            los = QStringLiteral("<p>%1</p>").arg(kernText(h).toHtmlEscaped());
    } else {
        if (!auslosungPasst(*t, *r))
            los = fehlerText(tr("Passt nicht mehr zum Starterfeld – bitte neu auslosen oder unter „Sonderfall …“ eingeben."));
        los += auslosungHtml(*t, *r);
    }
    if (partner) {
        const int ti = m_k.v->turniere.empty() ? -1 : static_cast<int>(t - m_k.v->turniere.data());
        const std::string h = partnerlosungHindernis(*m_k.v, ti, t->ablauf.runde, regeln);
        if (!h.empty())
            los.prepend(QStringLiteral("<p>%1</p>").arg(kernText(h).toHtmlEscaped()));
        else if (r->partner.empty())
            los.prepend(QStringLiteral("<p>%1</p>").arg(tr("Die Partner sind noch nicht gelost.").toHtmlEscaped()));
        else {
            // Die Paarungen stehen hier: für Ansage, Kontrolle und Rückfragen am Pult.
            const int pi = partnerturnier(*m_k.v, ti, regeln);
            const QString tabelle = partnerHtml(*t, m_k.v->turniere[static_cast<std::size_t>(pi)], *r);
            if (!partnerlosungPasst(*m_k.v, ti, t->ablauf.runde, regeln))
                los = fehlerText(tr("Die Partner passen nicht mehr zu den Antretenden, bitte neu losen.")) + tabelle;
            else if (vorrunde)
                los = tabelle; // die Gruppen stehen mit den Partnern darin
            else
                los.prepend(tabelle);
        }
    }
    m_losText->setText(los);
    m_losText->setVisible(!los.isEmpty());
    fuelleSpaetereLosung();
    m_rundeInfo->setVisible(!gelost); // danach stehen die Nummern in der Auslosung
    // Nachrücken gibt es erst ab der zweiten Runde und nicht bei absoluter Wertung.
    const bool rueckbar = !nachrueckKandidaten(*t, t->ablauf.runde).empty();
    m_nachruecken->setEnabled(rueckbar);
    // Starterbezeichnung (Schritt 8): Texte aus der tr()-Quelle neu setzen, damit
    // der Wechsel zu einem Einzel-Turnier wieder „Paar“ zeigt. Abweichend: Sätze
    // in der Mehrzahl (ohne Genus), Einzel unverändert.
    const bool standard = !starterAbweichend(*m_k.v, *t);
    m_nachruecken->setText(starterText(*m_k.v, *t, tr("Paar nachrücken lassen …")));
    m_rueckzug->setText(starterText(*m_k.v, *t, tr("Paar zieht zurück …")));
    m_rueckzug->setToolTip(verbandDesTurniers(*t) == Verband::WDSF
                               ? tr("Tritt zu dieser Runde nicht an: als nicht angetreten vermerken. Bei der WDSF rückt niemand nach.")
                           : verbandDesTurniers(*t) == Verband::DTV
                               ? tr("Tritt zu dieser Runde nicht an: als nicht angetreten vermerken. Der Platz bleibt frei, niemand rückt nach.")
                               : tr("Tritt zu dieser Runde nicht an: als nicht angetreten vermerken und auf Wunsch gleich nachrücken lassen"));
    if (!rueckbar)
        m_nachruecken->setToolTip(verbandDesTurniers(*t) == Verband::WDSF
                                      ? tr("Aus der vorigen Runde kann niemand nachrücken; nach einem Rückzug rückt bei der "
                                           "WDSF niemand nach.")
                                      : tr("Aus der vorigen Runde kann niemand mehr nachrücken."));
    else
        m_nachruecken->setToolTip(standard ? regelText(*m_k.v, *t, tr("Tritt ein qualifiziertes Paar nicht an, bietet das Programm das nächstplatzierte "
                                            "ausgeschiedene Paar an; der Turnierleiter entscheidet."))
                                       : starterText(*m_k.v, *t, tr("Treten qualifizierte Paare nicht an, bietet das Programm "
                                                                    "die nächstplatzierten ausgeschiedenen Paare an; der "
                                                                    "Turnierleiter entscheidet.")));
    QStringList zurueck;
    bool rueckzuege = false; // eine Sperre endet nur mit „Sperre aufheben …“
    for (const Rundenausfall &a : r->ausfaelle)
        if (a.sperre) {
            zurueck << tr("✓ Nr. %1 vorläufig gesperrt, tritt nicht an").arg(a.startnummer);
        } else if (a.abTanz <= 0 && a.art != Ausfallart::Disqualifikation) {
            rueckzuege = true;
            const auto n = std::find_if(r->nachgerueckt.begin(), r->nachgerueckt.end(), [&](const Nachruecker &x) { return x.fuer == a.startnummer; });
            zurueck << (n != r->nachgerueckt.end() ? tr("✓ Nr. %1 zurückgezogen, Nr. %2 rückt nach").arg(a.startnummer).arg(n->startnummer)
                                                   : tr("✓ Nr. %1 zurückgezogen").arg(a.startnummer));
        }
    m_rueckzugWeg->setVisible(rueckzuege);
    bool vonHand = false;
    for (const Nachruecker &n : r->nachgerueckt)
        if (n.fuer == 0) {
            zurueck << tr("✓ Nr. %1 nachgerückt").arg(n.startnummer);
            vonHand = true;
        }
    m_nachrueckenWeg->setVisible(vonHand);
    m_rueckzugListe->setText(zurueck.join(QLatin1Char('\n')));
    m_rueckzugListe->setVisible(!zurueck.isEmpty());
    m_fuellt = false;
}

int AblaufSeite::eingabeIndex(Eingabeart art, Eingabemaske maske) const
{
    return m_eingabeart->findData(static_cast<int>(art) * 10 + static_cast<int>(maske));
}

void AblaufSeite::waehleEingabe(int index)
{
    Runde *r = runde();
    Turnier *t = turnier();
    if (!r || !t || index < 0)
        return;
    const int wahl = m_eingabeart->itemData(index).toInt();
    const auto art = static_cast<Eingabeart>(wahl / 10);
    const auto maske = static_cast<Eingabemaske>(wahl % 10);
    if (art == r->eingabeart && maske == r->maske)
        return;
    // Einzelkreuze und Plätze liegen in jeder Maske gleich. Aus Summen werden keine Einzelkreuze und umgekehrt;
    // eine Gesamtsumme lässt sich auch nicht auf die Wertungsrichter verteilen (nur der andere Weg geht).
    const bool verwerfen = art != r->eingabeart || (maske == Eingabemaske::Summenzettel && maske != r->maske);
    if (verwerfen && erfassteWertungen(*r) > 0
        && !frage(tr("Eingabe umstellen"), tr("Bereits erfasste Kreuze dieser Runde werden verworfen. Umstellen?"), tr("Umstellen"))) {
        fuelleRundenermittlung();
        return;
    }
    if (verwerfen && !chairFreigabe(this, *m_k.v, *t, *r, 0)) {
        fuelleRundenermittlung();
        return;
    }
    r->eingabeart = art;
    r->maske = maske;
    if (verwerfen) {
        if (erfassteWertungen(*r) > 0)
            r->zettelstandBekannt = true; // neu zu erfassen, auch wenn die Runde schon beendet war (kreuzeOhneZettelstand)
        for (auto &tanz : r->wertungen)
            for (auto &zeile : tanz)
                std::fill(zeile.begin(), zeile.end(), 0);
        if (erfassungsart(*r) == Erfassungsart::Kreuze)
            r->kreuzsummen.assign(r->startnummern.size(), -1);
        r->erfassteZettel.clear();
        r->digitalAbgegeben.clear();
        r->erfassteTanzzettel.clear();
        m_papier.vergissSpalten(*t);
    }
    if (verwerfen || maske != Eingabemaske::Summenzettel)
        r->zettelsummen.clear();
    geaendert();
    aktualisiereStatus();
}

bool AblaufSeite::maskeOffen() const
{
    return m_wertungStapel->currentIndex() == 2;
}

void AblaufSeite::waehleWertungsverfahren()
{
    Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || t->ablauf.schritt != Ablaufschritt::Rundenermittlung)
        return;
    const auto verfahren = static_cast<Wertungsverfahren>(m_wertungsverfahren->currentData().toInt());
    if (verfahren == r->verfahren)
        return;
    const int ri = t->ablauf.runde;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const bool ajs = verfahren == Wertungsverfahren::Ajs;
    std::string fehler;
    const std::string wertung = m_wertungsverfahren->currentData(Qt::UserRole + 1).toString().toStdString();
    // R4-TL-3: Startfolge, eigene Tanzfolge und Solotänze gelten nur für ein Wertungssystem. Verloren geht, was hin und zurück
    // nicht wieder entsteht.
    Turnier probe = *t;
    if (stelleRundeAufWertungUm(probe, ri, wertung, regeln, nullptr)) {
        const bool gelost = hatAuslosung(*r) && !hatAuslosung(probe.runden[static_cast<std::size_t>(ri)]);
        bool eigene = false;
        if (istPlatzierungsrunde(*r)
            && (istAjsRunde(*r) ? stelleRundeAufAjsUm(probe, ri, regeln, nullptr, r->ajs.regeln.fassung) : stelleRundeAufKreuzeUm(probe, ri, nullptr, true))) {
            const Runde &zurueck = probe.runden[static_cast<std::size_t>(ri)];
            eigene = effektiveTaenze(probe, zurueck) != effektiveTaenze(*t, *r) || zurueck.solotaenze != r->solotaenze
                     || zurueck.duell != r->duell || zurueck.ajs.tanzarten != r->ajs.tanzarten;
        }
        if ((gelost || eigene)
            && !frage(tr("Wertungssystem"),
                      gelost ? tr("Die Startfolge dieser Runde ist schon festgelegt. Sie entfällt und muss neu gelost werden; bereits "
                                  "gedruckte Zettel und Listen werden ungültig.\n\nWirklich ändern?")
                             : tr("Ihre Wahl der Tanzfolge und der Solotänze entfällt, es gilt wieder die Vorgabe.\n\nWirklich ändern?"),
                      tr("Ändern"))) {
            aktualisiere(); // die Auswahl zeigt wieder den Stand
            return;
        }
    }
    const bool ok = stelleRundeAufWertungUm(*t, ri, wertung, regeln, &fehler);
    if (ok) {
        vermerke(*t, jetzt(), "AJS",
                 ajs ? satz("Runde auf absolute Wertung (AJS %1) umgestellt", r->ajs.regeln.fassung)
                     : satz("Runde auf Kreuze/Skating zurückgestellt"));
        geaendert();
    } else {
        meldung(tr("Wertungssystem"), regelsatz(fehler));
    }
    aktualisiere();
}

bool AblaufSeite::setzeTanzfolgeDerRunde(const std::vector<std::string> &taenze)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || effektiveTaenze(*t, *r) == taenze)
        return false;
    if (const std::string grund = setzeTanzfolge(*t, t->ablauf.runde, taenze); !grund.empty()) {
        meldung(tr("Tanzfolge"), kernText(grund));
        return false;
    }
    std::string folge;
    for (const std::string &tanz : taenze)
        folge += (folge.empty() ? "" : ", ") + tanz;
    vermerke(*t, jetzt(), "Tanzfolge", satz("%1: Tanzfolge geändert: %2", rundenName(*t, t->ablauf.runde), folge));
    geaendert();
    aktualisiere();
    return true;
}

bool AblaufSeite::losePartnerDerRunde()
{
    Turnier *t = turnier();
    if (!t || !runde())
        return false;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const int ti = static_cast<int>(t - m_k.v->turniere.data()), ri = t->ablauf.runde;
    if (const std::string h = partnerlosungHindernis(*m_k.v, ti, ri, regeln); !h.empty()) {
        meldung(tr("Partner losen"), kernText(h));
        return false;
    }
    const int pi = partnerturnier(*m_k.v, ti, regeln);
    // Die Losung steht in beiden Turnieren; gesperrt ist hier nur dieses.
    if (m_k.arbeitsplatz && m_k.arbeitsplatz()) {
        meldung(tr("Partner losen"), tr("Die Losung ändert beide Turniere und geht nur am Hauptrechner. Bitte beide Turniere dort öffnen und losen."));
        return false;
    }
    const int partnerId = m_k.v->turniere[static_cast<std::size_t>(pi)].id;
    if (anderswoBearbeitet({partnerId}, tr("Partner losen")))
        return false;
    if (partnerrundeGewertet(*m_k.v, ti, ri, regeln)) {
        meldung(tr("Partner losen"), tr("Für diese Runde liegen schon Wertungen vor. Die Partner bleiben, wie sie sind."));
        return false;
    }
    if (!runde()->partner.empty()
        && !frage(tr("Partner neu losen"), tr("Die Partner dieser Runde sind schon gelost. Die bisherige Losung wird in beiden Turnieren ersetzt; gedruckte Listen und Zettel "
                                             "werden ungültig.\n\nWirklich neu losen?"), tr("Neu losen")))
        return false;
    if (anderswoBearbeitet({partnerId}, tr("Partner losen"))) // während der Rückfrage geöffnet
        return false;
    const auto startwert = m_losung ? std::uint64_t{(*m_losung)()} : static_cast<std::uint64_t>(QDateTime::currentMSecsSinceEpoch());
    const Ablaufbezug b = ablaufDesTurniers(*t, regeln);
    const Phase *p = b.ablauf ? b.ablauf->phase(phaseDerRunde(*t, ri)) : nullptr;
    const int je = p && p->gruppengroesse() > 0 ? p->gruppengroesse() : 6;
    losePartner(*m_k.v, ti, ri, je, startwert, jetzt(), regeln);
    geaendert();
    fuelleRundenermittlung();
    fuelleUnterlagen();
    aktualisiereStatus();
    return true;
}

bool AblaufSeite::lose(int gruppen, int ri)
{
    Turnier *t = turnier();
    if (!t || !runde() || (ri >= 0 && ri != t->ablauf.runde && ri != spaetereVortragsrunde()))
        return false;
    if (ri < 0)
        ri = t->ablauf.runde;
    Runde *r = &t->runden[static_cast<std::size_t>(ri)];
    const bool solo = !r->einzelvortrag && hatSolotaenze(*t, *r);
    const bool duell = istDuellfinale(*r);
    if (istPlatzierungsrunde(*r) && !r->einzelvortrag && !solo && !duell)
        return false;
    if (r->begegnungen || mitPartnerlosung(*t, regelnDesTurniers(*m_k.v, *t))) // Setzliste bzw. „Partner losen“
        return false;
    // Liegt schon eine Auslosung vor, wird nie stillschweigend neu gelost.
    if (hatAuslosung(*r)
        && !frage(tr("Neu auslosen: %1").arg(anzeigeRunde(*m_k.v, *t, ri)), tr("Für diese Runde liegt bereits eine Auslosung vor. Sie wird ersetzt; bereits "
                                         "gedruckte Zettel und Listen werden ungültig.\n\nWirklich neu auslosen?"), tr("Neu auslosen")))
        return false;
    const auto startwert = m_losung ? std::uint64_t{(*m_losung)()} : static_cast<std::uint64_t>(QDateTime::currentMSecsSinceEpoch());
    if (r->einzelvortrag) {
        loseStartfolge(*t, ri, startwert, jetzt());
        loseWrGruppen(*t, ri, startwert);
        geaendert();
        fuelleRundenermittlung();
        fuelleUnterlagen();
        aktualisiereStatus();
        return true;
    }
    if (solo)
        loseSolofolgen(*t, *r, startwert, jetzt());
    else if (duell)
        loseDuelle(*t, *r, startwert, jetzt());
    else
        loseRunde(*t, *r, losartDerRunde(*t, *r, regelnDesTurniers(*m_k.v, *t)), gruppen, startwert, jetzt());
    geaendert();
    fuelleRundenermittlung();
    aktualisiereStatus();
    return true;
}

bool AblaufSeite::legeStartfolgeFest(const std::vector<int> &folge, int ri)
{
    Turnier *t = turnier();
    if (!t || !runde() || (ri >= 0 && ri != t->ablauf.runde && ri != spaetereVortragsrunde()))
        return false;
    if (ri < 0)
        ri = t->ablauf.runde;
    Runde *r = &t->runden[static_cast<std::size_t>(ri)];
    if (!r->einzelvortrag)
        return false;
    if (startfolge(*t, *r) == folge && !folge.empty())
        return true; // nichts geändert: Herkunft und Zettel bleiben gültig
    if (hatAuslosung(*r)
        && !frage(tr("Startfolge festlegen: %1").arg(anzeigeRunde(*m_k.v, *t, ri)), tr("Für diese Runde liegt bereits eine Startfolge vor. Sie wird ersetzt; bereits "
                                                 "gedruckte Zettel und Listen werden ungültig.\n\nWirklich ersetzen?"), tr("Ersetzen")))
        return false;
    if (!setzeStartfolge(*t, ri, folge, jetzt()))
        return false;
    // WR-Gruppen (TSO G I 18.1) sind eine eigene Losung; stehen sie schon, bleiben sie.
    if (!wrGruppenHindernis(*t, *r).empty())
        loseWrGruppen(*t, ri, m_losung ? std::uint64_t{(*m_losung)()} : static_cast<std::uint64_t>(QDateTime::currentMSecsSinceEpoch()));
    vermerke(*t, jetzt(), "Auslosung", satz("%1: Startfolge von Hand festgelegt.", rundenName(*t, ri)));
    geaendert();
    fuelleRundenermittlung();
    fuelleUnterlagen();
    aktualisiereStatus();
    return true;
}

bool AblaufSeite::legeSolofolgenFest(const std::vector<std::vector<int>> &folgen)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || r->einzelvortrag || !hatSolotaenze(*t, *r))
        return false;
    std::vector<std::vector<int>> bisher;
    for (int i = 0; i < static_cast<int>(effektiveTaenze(*t, *r).size()); ++i)
        if (istSoloauftritt(*t, *r, i))
            bisher.push_back(solofolge(*t, *r, i));
    if (bisher == folgen && solofolgenGelost(*t, *r))
        return true; // nichts geändert: Herkunft und Zettel bleiben gültig
    if (hatAuslosung(*r)
        && !frage(tr("Startfolge festlegen: %1").arg(anzeigeRunde(*m_k.v, *t, t->ablauf.runde)), tr("Für diese Runde liegt bereits eine Startfolge vor. Sie wird ersetzt; bereits "
                                                 "gedruckte Zettel und Listen werden ungültig.\n\nWirklich ersetzen?"), tr("Ersetzen")))
        return false;
    if (!setzeSolofolgen(*t, *r, folgen, jetzt()))
        return false;
    vermerke(*t, jetzt(), "Auslosung", satz("%1: Startfolge der Solotänze von Hand festgelegt.", rundenName(*t, t->ablauf.runde)));
    geaendert();
    fuelleRundenermittlung();
    fuelleUnterlagen();
    aktualisiereStatus();
    return true;
}

// Je Solotanz eine Liste zum Ziehen, höchstens zwei nebeneinander.
void AblaufSeite::solofolgenDialog()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || !hatSolotaenze(*t, *r))
        return;
    std::vector<int> nummern = antretendePaare(*r);
    std::sort(nummern.begin(), nummern.end());
    QDialog d(this);
    d.setWindowTitle(tr("Startfolge festlegen: %1").arg(anzeigeRunde(*m_k.v, *t, t->ablauf.runde)));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(tr("Startnummern in die gewünschte Reihenfolge ziehen oder mit den Knöpfen verschieben:"), &d);
    text->setWordWrap(true);
    l->addWidget(text);
    auto *gitter = new QGridLayout;
    l->addLayout(gitter, 1);
    std::vector<QListWidget *> listen;
    const auto taenze = effektiveTaenze(*t, *r);
    for (std::size_t i = 0; i < taenze.size(); ++i) {
        if (!istSoloauftritt(*t, *r, static_cast<int>(i)))
            continue;
        auto *kasten = new QGroupBox(tr("%1 (solo)").arg(anzeigeTanz(taenze[i])), &d);
        auto *kl = new QVBoxLayout(kasten);
        auto *liste = new QListWidget(kasten);
        liste->setObjectName(QStringLiteral("solofolge%1").arg(listen.size()));
        liste->setDragDropMode(QAbstractItemView::InternalMove);
        std::vector<int> folge = solofolge(*t, *r, static_cast<int>(i));
        for (int nr : nummern) // noch nicht gelost, oder das Paar scheidet erst später aus
            if (std::find(folge.begin(), folge.end(), nr) == folge.end())
                folge.push_back(nr);
        for (int nr : folge) {
            const Starter *s = starterMitNummer(*m_k.v, *t, nr);
            auto *e = new QListWidgetItem(QStringLiteral("%1   %2").arg(nr).arg(s ? paarName(*s) : QString()), liste);
            e->setData(Qt::UserRole, nr);
        }
        liste->setCurrentRow(0);
        kl->addWidget(liste, 1);
        auto *z = new QHBoxLayout;
        for (const auto &[name, weg] : {std::pair(tr("Früher"), -1), std::pair(tr("Später"), 1)}) {
            auto *k = knopf(name, kasten);
            k->setAutoDefault(false);
            connect(k, &QPushButton::clicked, &d, [liste, weg] {
                const int von = liste->currentRow(), nach = von + weg;
                if (von < 0 || nach < 0 || nach >= liste->count())
                    return;
                liste->insertItem(nach, liste->takeItem(von));
                liste->setCurrentRow(nach);
            });
            z->addWidget(k);
        }
        z->addStretch();
        kl->addLayout(z);
        const int stelle = static_cast<int>(listen.size());
        gitter->addWidget(kasten, stelle / 2, stelle % 2);
        listen.push_back(liste);
    }
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    b->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(b);
    d.resize(listen.size() > 1 ? 760 : 480, listen.size() > 2 ? 640 : 440);
    if (!fuehreAus(d))
        return;
    std::vector<std::vector<int>> folgen;
    for (const QListWidget *liste : listen) {
        folgen.emplace_back();
        for (int i = 0; i < liste->count(); ++i)
            folgen.back().push_back(liste->item(i)->data(Qt::UserRole).toInt());
    }
    if (legeSolofolgenFest(folgen))
        fokusNachSchritt();
}

void AblaufSeite::startfolgeDialog(int ri)
{
    const Turnier *t = turnier();
    if (!t || ri < 0 || ri >= static_cast<int>(t->runden.size()) || !t->runden[static_cast<std::size_t>(ri)].einzelvortrag)
        return;
    const Runde *r = &t->runden[static_cast<std::size_t>(ri)];
    std::vector<int> nummern = antretendePaare(*r);
    std::sort(nummern.begin(), nummern.end());
    QDialog d(this);
    d.setWindowTitle(tr("Startfolge festlegen: %1").arg(anzeigeRunde(*m_k.v, *t, ri)));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(tr("Startnummern in die gewünschte Reihenfolge ziehen oder mit den Knöpfen verschieben:"), &d);
    text->setWordWrap(true);
    l->addWidget(text);
    auto *liste = new QListWidget(&d);
    liste->setObjectName(QStringLiteral("startfolge"));
    liste->setDragDropMode(QAbstractItemView::InternalMove);
    const auto fuelle = [&](const std::vector<int> &folge) {
        liste->clear();
        for (int nr : folge) {
            const Starter *s = starterMitNummer(*m_k.v, *t, nr);
            auto *e = new QListWidgetItem(QStringLiteral("%1   %2").arg(nr).arg(s ? paarName(*s) : QString()), liste);
            e->setData(Qt::UserRole, nr);
        }
        liste->setCurrentRow(0);
    };
    const std::vector<int> bisher = startfolge(*t, *r);
    fuelle(bisher.empty() ? nummern : bisher);
    const auto reihe = [&](std::initializer_list<QPushButton *> knoepfe) {
        auto *z = new QHBoxLayout;
        for (QPushButton *k : knoepfe)
            z->addWidget(k);
        z->addStretch();
        return z;
    };
    auto *auf = knopf(tr("Aufsteigend"), &d), *ab = knopf(tr("Absteigend"), &d), *um = knopf(QString(), &d);
    // Kleines und Großes Finale kommen beide aus der Vorrunde: beim Namen nennen, welche Runde umgekehrt wird.
    // Nach einer Hoffnungsrunde gilt die Runde davor, die letzte mit allen (umgekehrteStartfolge).
    int aus = r->feldAus.runde >= 0 && r->feldAus.runde < ri ? r->feldAus.runde : ri - 1;
    if (folgtHoffnungsrunde(*t, aus - 1))
        --aus;
    um->setText(aus >= 0 ? tr("Umgekehrt zu: %1").arg(anzeigeRunde(*m_k.v, *t, aus)) : tr("Umgekehrt zur vorigen Runde"));
    const std::vector<int> umgekehrt = umgekehrteStartfolge(*t, ri);
    um->setObjectName(QStringLiteral("umgekehrt"));
    um->setEnabled(!umgekehrt.empty());
    connect(auf, &QPushButton::clicked, &d, [&] { fuelle(nummern); });
    connect(ab, &QPushButton::clicked, &d, [&] { fuelle({nummern.rbegin(), nummern.rend()}); });
    connect(um, &QPushButton::clicked, &d, [&] { fuelle(umgekehrt); });
    l->addLayout(reihe({auf, ab, um}));
    l->addWidget(liste, 1);
    const auto schiebe = [liste](int weg) {
        const int von = liste->currentRow(), nach = von + weg;
        if (von < 0 || nach < 0 || nach >= liste->count())
            return;
        liste->insertItem(nach, liste->takeItem(von));
        liste->setCurrentRow(nach);
    };
    auto *frueher = knopf(tr("Früher"), &d), *spaeter = knopf(tr("Später"), &d);
    connect(frueher, &QPushButton::clicked, &d, [schiebe] { schiebe(-1); });
    connect(spaeter, &QPushButton::clicked, &d, [schiebe] { schiebe(1); });
    l->addLayout(reihe({frueher, spaeter}));
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    b->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    for (QPushButton *k : {auf, ab, um, frueher, spaeter})
        k->setAutoDefault(false);
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(b);
    d.resize(480, 520);
    if (!fuehreAus(d))
        return;
    std::vector<int> folge;
    for (int i = 0; i < liste->count(); ++i)
        folge.push_back(liste->item(i)->data(Qt::UserRole).toInt());
    if (legeStartfolgeFest(folge, ri))
        fokusNachSchritt();
}

QString AblaufSeite::wrName(int id) const
{
    const Turnier *t = turnier();
    const Runde *r = runde(); // keine, wenn die erste Runde storniert ist
    const std::vector<int> wr = r ? effektiveWertungsrichter(*t, *r) : std::vector<int>{};
    const auto it = std::find(wr.begin(), wr.end(), id);
    if (it == wr.end()) { // gehört nicht (mehr) zu dieser Runde, etwa Ersatz ab der nächsten
        const Wertungsrichter *w = findeWertungsrichter(*m_k.v, id);
        return w ? qs(w->kennung + " " + w->name) : QStringLiteral("?");
    }
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    const int i = static_cast<int>(it - wr.begin());
    return kennungText(richter, i) + QLatin1Char(' ') + richterName(richter, i);
}

void AblaufSeite::wrGruppenDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || r->wrGruppen.empty())
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Wertungsrichter-Gruppen"));
    auto *l = new QFormLayout(&d);
    std::vector<std::pair<int, QComboBox *>> felder;
    const std::vector<int> wr = effektiveWertungsrichter(*t, *r);
    for (std::size_t i = 0; i < wr.size(); ++i) {
        auto *c = new QComboBox(&d);
        for (const Wrgruppe &g : r->wrGruppen)
            c->addItem(qs(g.name) + QStringLiteral(" (") + qs(gebieteText(g)) + QLatin1Char(')'));
        for (std::size_t g = 0; g < r->wrGruppen.size(); ++g)
            if (wrGruppe(*r, wr[i]) == &r->wrGruppen[g])
                c->setCurrentIndex(static_cast<int>(g));
        l->addRow(wrName(wr[i]), c);
        felder.push_back({wr[i], c});
    }
    auto *hinweis = new QLabel(&d);
    hinweis->setWordWrap(true);
    l->addRow(hinweis);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    l->addRow(knoepfe);
    connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    auto probe = [&] {
        Runde x = *r;
        for (Wrgruppe &g : x.wrGruppen)
            g.wertungsrichterIds.clear();
        for (const auto &[id, c] : felder)
            x.wrGruppen[static_cast<std::size_t>(c->currentIndex())].wertungsrichterIds.push_back(id);
        return x;
    };
    auto pruefe = [&] {
        const QString m = regelsatz(wrGruppenHindernis(*t, probe()));
        hinweis->setText(m);
        knoepfe->button(QDialogButtonBox::Ok)->setEnabled(m.isEmpty());
    };
    for (const auto &f : felder)
        connect(f.second, &QComboBox::currentIndexChanged, &d, pruefe);
    pruefe();
    if (!fuehreAus(d))
        return;
    r->wrGruppen = probe().wrGruppen;
    vergissGruppenluecken(*t, t->ablauf.runde);
    vermerke(*t, jetzt(), "Auslosung", satz("%1: Wertungsrichter-Gruppen von Hand eingetragen.", rundenName(*t, t->ablauf.runde)));
    geaendert();
    fuelleRundenermittlung();
    aktualisiereStatus();
}

void AblaufSeite::nachrueckDialog()
{
    Turnier *t = turnier();
    if (!t)
        return;
    const auto k = nachrueckKandidaten(*t, t->ablauf.runde);
    if (k.empty()) {
        meldung(tr("Nachrücken"), starterAbweichend(*m_k.v, *t)
                                      ? starterText(*m_k.v, *t, tr("Es gibt keine ausgeschiedenen Paare zum Nachrücken."))
                                      : tr("Es gibt kein ausgeschiedenes Paar zum Nachrücken."));
        return;
    }
    QStringList namen;
    for (int nr : k) {
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        namen << QStringLiteral("Nr. %1 %2").arg(nr).arg(s ? paarName(*s) : QString());
        if (const int davor = t->ablauf.runde - 1; davor >= 0)
            for (const Rundenausfall &x : t->runden[static_cast<std::size_t>(davor)].ausfaelle)
                if (x.startnummer == nr)
                    namen.back() += tr(" (Achtung, in der Runde davor vermerkt: %1)").arg(kernText(ausfallName(x.art)));
    }
    if (!frage(tr("Nachrücken"), starterText(*m_k.v, *t, tr("Nächstplatzierte ausgeschiedene Paare:\n%1\n\nIn die Runde aufnehmen? Sie "
                                                            "kommen in die kleinste Gruppe, die übrige Auslosung bleibt. Die "
                                                            "Entscheidung wird im Turnierbericht vermerkt."))
                                     .arg(namen.join(QLatin1Char('\n'))), tr("Aufnehmen")))
        return;
    rueckeNachAn(k);
}

// In der Hoffnungsrunde fehlen die direkt Qualifizierten in der Auswahl: sagen, wo ihr Ausfall hingehört.
void AblaufSeite::direktHinweis(QFormLayout *form, QDialog &d)
{
    const Turnier *t = turnier();
    const std::vector<int> direkt = t ? direktQualifizierte(*t, t->ablauf.runde) : std::vector<int>{};
    if (direkt.empty())
        return;
    QStringList l;
    for (int nr : direkt)
        l << QString::number(nr);
    auto *h = new QLabel(tr("Direkt qualifiziert und deshalb nicht in der Liste: Nr. %1. Einen Ausfall dort nach dem Anlegen der nächsten Runde vermerken.")
                             .arg(l.join(QStringLiteral(", "))), &d);
    h->setObjectName(QStringLiteral("direktHinweis"));
    h->setWordWrap(true);
    form->addRow(h);
}

// Anwesend, aber nach dem Anlegen der ersten Runde dazugekommen (kern/nachtrag.h).
bool AblaufSeite::nimmNachtragAuf()
{
    Turnier *t = turnier();
    if (!t || m_nurAnsicht)
        return false;
    const std::vector<int> fehlen = fehltInErsterRunde(*m_k.v, *t);
    if (fehlen.empty())
        return false;
    const QString titel = tr("In die Runde aufnehmen");
    if (const std::string grund = nachtragHindernis(*m_k.v, *t, fehlen); !grund.empty()) {
        meldung(titel, regelsatz(grund));
        return false;
    }
    const bool gelost = hatAuslosung(t->runden.front());
    const int vorher = t->runden.front().zuQualifizieren, kreuze = kreuzvorgabeMitNachtrag(*m_k.v, *t, fehlen);
    const bool digital = m_k.server && m_k.server->digi().pinsFrei(t->id);
    QStringList namen;
    for (int nr : fehlen) {
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        namen << tr("Nr. %1 %2").arg(nr).arg(s ? paarName(*s) : QString());
    }
    QString text = tr("In die %1 aufnehmen?").arg(anzeigeRunde(*m_k.v, *t, 0)) + QStringLiteral("\n\n") + namen.join(QLatin1Char('\n')) + QStringLiteral("\n\n")
                   + (gelost ? tr("Getanzt wird in jedem Tanz in der letzten Gruppe. Alle anderen behalten ihre Gruppen.")
                             : tr("Ausgelost wird danach wie gewohnt."));
    if (kreuze != vorher)
        text += QLatin1Char('\n') + tr("Die Kreuzvorgabe steigt nach der Rundentabelle von %1 auf %2.").arg(vorher).arg(kreuze);
    if (const std::string warnung = hoechstzahlWarnung(*m_k.v, *t, fehlen); !warnung.empty())
        text += QLatin1Char('\n') + regelsatz(warnung);
    const int leiter = verbandDesTurniers(*t) == Verband::WDSF ? t->rollen.chairmanId : t->rollen.turnierleiterId;
    const Funktionaer *f = leiter ? findeFunktionaer(*m_k.v, leiter) : nullptr;
    QString von = f ? qs(f->name) : QString();
    if (m_frage) { // Tests
        if (!m_frage(titel, text))
            return false;
    } else {
        QInputDialog d(this);
        d.setWindowTitle(titel);
        d.setLabelText(text + QStringLiteral("\n\n") + tr("Zugelassen von (steht im Turnierbericht):"));
        d.setTextValue(von);
        d.setOkButtonText(tr("Aufnehmen"));
        if (!fuehreAus(d))
            return false;
        von = d.textValue().trimmed();
    }
    t = turnier();
    if (!t)
        return false;
    if (const std::string grund = trageInErsteRundeNach(*m_k.v, *t, fehlen, jetzt(), von.toStdString()); !grund.empty()) {
        meldung(titel, regelsatz(grund));
        return false;
    }
    std::size_t groesste = 0;
    for (const auto &tanz : t->runden.front().auslosung.gruppen)
        for (const auto &g : tanz)
            groesste = std::max(groesste, g.size());
    geaendert();
    aktualisiere();
    if (gelost) {
        QStringList l;
        for (int nr : fehlen)
            l << tr("Nr. %1: %2").arg(nr).arg(kernText(gruppenDesStarters(*t, t->runden.front(), nr)));
        QString fertig = l.join(QLatin1Char('\n')) + QStringLiteral("\n\n")
                         + tr("Schon gedruckte Startlisten, Auslosungen und Wertungsrichterzettel gelten nicht mehr: bitte neu drucken und austauschen.");
        if (digital)
            fertig += QLatin1Char('\n') + tr("Die Digis übernehmen die geänderte Runde von selbst. Schon bestätigte Tänze bestätigen die Wertungsrichter noch einmal.");
        fertig += QLatin1Char('\n') + starterText(*m_k.v, *t, tr("Größte Gruppe: %1 Paare.")).arg(groesste);
        meldung(titel, fertig);
    }
    return true;
}

void AblaufSeite::rueckzugDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    if (t->ablauf.schritt == Ablaufschritt::Qualifikation) { // die gewertete Runde bleibt, wie sie ist
        meldung(starterText(*m_k.v, *t, tr("Paar zieht zurück")),
                tr("Diese Runde ist schon gewertet. Der Rückzug wird in der nächsten Runde eingetragen: erst die nächste "
                   "Runde anlegen, dann dort „Sonderfall …“ › „Paar zieht zurück …“."));
        return;
    }
    const auto kandidaten = nachrueckKandidaten(*t, t->ablauf.runde);
    // WDSF HB 1.22: Bei einem Rückzug rückt niemand nach. Mehrere Gleichplatzierte entscheidet „Nachrücken“.
    const bool ruecktNach = kandidaten.size() == 1 && verbandDesTurniers(*t) != Verband::WDSF; // nur WDSF
    QDialog d(this);
    d.setObjectName(QStringLiteral("rueckzugDialog"));
    d.setWindowTitle(starterText(*m_k.v, *t, tr("Paar zieht zurück")));
    auto *form = new QFormLayout(&d);
    auto *paar = new QComboBox(&d);
    const std::vector<int> dq = disqualifizierteBis(*t, t->ablauf.runde);
    for (int nr : r->startnummern) {
        if (feldDurchAusfall(*r, 0, static_cast<int>(std::find(r->startnummern.begin(), r->startnummern.end(), nr) - r->startnummern.begin())))
            continue; // schon zurückgezogen
        if (std::binary_search(dq.begin(), dq.end(), nr))
            continue; // disqualifiziert bleibt disqualifiziert
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        paar->addItem(QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString()), nr);
    }
    paar->setPlaceholderText(tr("bitte wählen"));
    paar->setCurrentIndex(-1);
    auto *entsch = new QCheckBox(tr("entschuldigt"), &d);
    auto *nach = new QCheckBox(&d);
    if (ruecktNach) {
        const Starter *s = starterMitNummer(*m_k.v, *t, kandidaten.front());
        nach->setText(tr("Nr. %1 %2 rückt nach und übernimmt den Platz in der Auslosung").arg(kandidaten.front()).arg(s ? paarName(*s) : QString()));
        // Wer in der Runde davor aufgab oder fehlte, rückt nicht ungefragt nach.
        bool da = true;
        if (const int davor = t->ablauf.runde - 1; davor >= 0)
            for (const Rundenausfall &x : t->runden[static_cast<std::size_t>(davor)].ausfaelle)
                if (x.startnummer == kandidaten.front()) {
                    da = false;
                    nach->setText(nach->text() + QLatin1Char('\n') + tr("Achtung: in der Runde davor vermerkt: %1. Vorher fragen, ob es antritt.").arg(kernText(ausfallName(x.art))));
                }
        nach->setChecked(da && verbandDesTurniers(*t) != Verband::TAF); // das TAF-Reglement kennt Nachrücker nur bei der Qualifikation
    }
    nach->setVisible(ruecktNach);
    auto *mehrere = new QLabel(tr("Zum Nachrücken stehen mehrere gleich platziert (Nr. %1). Danach „Sonderfall …“, „%2“ wählen.")
                                   .arg([&] {
                                       QStringList l;
                                       for (int nr : kandidaten)
                                           l << QString::number(nr);
                                       return l.join(QStringLiteral(", "));
                                   }(), m_nachruecken->text()), &d);
    mehrere->setWordWrap(true);
    mehrere->setVisible(kandidaten.size() > 1 && verbandDesTurniers(*t) != Verband::WDSF); // nur WDSF
    form->addRow(starterText(*m_k.v, *t, tr("Paar")), paar);
    direktHinweis(form, d);
    form->addRow(QString(), entsch);
    form->addRow(QString(), nach);
    if (mehrere->isVisibleTo(&d))
        form->addRow(mehrere);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    k->button(QDialogButtonBox::Ok)->setText(tr("Austragen"));
    k->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(paar, &QComboBox::currentIndexChanged, &d, [k](int i) { k->button(QDialogButtonBox::Ok)->setEnabled(i >= 0); });
    form->addRow(k);
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (!fuehreAus(d) || paar->currentIndex() < 0)
        return;
    zieheZurueck(paar->currentData().toInt(), entsch->isChecked(), ruecktNach && nach->isChecked() ? kandidaten.front() : 0);
}

void AblaufSeite::sperreDialog(bool aufheben, int startnummer)
{
    const Turnier *t = turnier();
    if (!t)
        return;
    std::vector<std::pair<int, int>> wahl; // Startnummer, Starter
    for (const Meldung &m : t->meldungen)
        if (istGesperrt(*m_k.v, m.starterId) == aufheben && (startnummer == 0 || m.startnummer == startnummer))
            wahl.push_back({m.startnummer, m.starterId});
    std::sort(wahl.begin(), wahl.end());
    if (wahl.empty())
        return;
    std::size_t i = 0;
    if (startnummer == 0 && (!aufheben || wahl.size() > 1)) {
        QStringList namen;
        for (const auto &[nr, id] : wahl) {
            const Starter *s = findeStarter(*m_k.v, id);
            namen << QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString());
        }
        bool ok = false;
        const QString wer = QInputDialog::getItem(this, aufheben ? tr("Sperre aufheben") : tr("Vorläufig sperren"),
                                                  starterText(*m_k.v, *t, tr("Paar")), namen, 0, false, &ok);
        const qsizetype z = namen.indexOf(wer);
        if (!ok || z < 0)
            return;
        i = static_cast<std::size_t>(z);
    }
    if (schalteSperre(this, m_k, wahl[i].second, {m_frage, m_meldung}))
        aktualisiere();
}

void AblaufSeite::zieheZurueck(int startnummer, bool entschuldigt, int nachruecker)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const int ri = t->ablauf.runde;
    zieheVorRundeZurueck(*t, ri, startnummer, entschuldigt, nachruecker);
    vermerke(*t, jetzt(), "Nachrücken", nachruecker > 0
                 ? satz("Nr. %1 zieht vor der %2 zurück; Nr. %3 rückt nach und übernimmt den Platz in der Auslosung.", startnummer, rundenName(*t, ri), nachruecker)
                 : satz("Nr. %1 zieht vor der %2 zurück.", startnummer, rundenName(*t, ri)));
    wertungGeaendert();
    geaendert();
    fuelleSchritt();
    fuelleUnterlagen();
    aktualisiereStatus();
}

bool AblaufSeite::nimmRueckzugZurueckMitFrage(int startnummer)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return false;
    const QString titel = tr("Rückzug zurücknehmen");
    const int ri = t->ablauf.runde;
    if (const std::string sperre = nimmRueckzugZurueck(*t, ri, startnummer, true); !sperre.empty()) {
        meldung(titel, regelsatz(sperre));
        return false;
    }
    const auto n = std::find_if(r->nachgerueckt.begin(), r->nachgerueckt.end(), [&](const Nachruecker &x) { return x.fuer == startnummer; });
    const int ersatz = n == r->nachgerueckt.end() ? 0 : n->startnummer;
    if (!frage(titel, ersatz > 0 ? tr("Nr. %1 tritt doch an und bekommt den Platz in der Auslosung zurück. Nr. %2 ist nicht mehr dabei.\n\n"
                                      "Schon gedruckte Listen neu drucken. Das wird im Turnierbericht vermerkt.").arg(startnummer).arg(ersatz)
                                 : tr("Nr. %1 tritt doch an und bekommt den Platz in der Auslosung zurück.\n\n"
                                      "Schon gedruckte Listen neu drucken. Das wird im Turnierbericht vermerkt.").arg(startnummer),
               tr("Zurücknehmen")))
        return false;
    nimmRueckzugZurueck(*t, ri, startnummer);
    vermerke(*t, jetzt(), "Nachrücken", ersatz > 0 ? satz("Nr. %1 tritt zur %2 doch an; Nr. %3 ist nicht mehr nachgerückt.", startnummer, rundenName(*t, ri), ersatz)
                                                   : satz("Nr. %1 tritt zur %2 doch an.", startnummer, rundenName(*t, ri)));
    wertungGeaendert();
    geaendert();
    fuelleSchritt();
    fuelleUnterlagen();
    aktualisiereStatus();
    if (ersatz == 0 && std::any_of(r->nachgerueckt.begin(), r->nachgerueckt.end(), [](const Nachruecker &x) { return x.fuer == 0; }))
        nimmNachrueckenZurueckMitFrage(); // sonst tanzten Zurückgekehrte und Nachgerückte
    return true;
}

bool AblaufSeite::nimmNachrueckenZurueckMitFrage()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return false;
    const QString titel = tr("Nachrücken zurücknehmen");
    const int ri = t->ablauf.runde;
    QStringList wahl;
    for (const Nachruecker &n : r->nachgerueckt)
        if (n.fuer == 0) {
            const Starter *s = starterMitNummer(*m_k.v, *t, n.startnummer);
            wahl << QStringLiteral("%1 %2").arg(n.startnummer).arg(s ? paarName(*s) : QString());
        }
    if (wahl.isEmpty())
        return false;
    QString wer = wahl.front();
    if (wahl.size() > 1) {
        bool ok = false;
        wer = QInputDialog::getItem(this, titel, starterText(*m_k.v, *t, tr("Paar")), wahl, 0, false, &ok);
        if (!ok)
            return false;
    }
    const int nr = wer.section(QLatin1Char(' '), 0, 0).toInt();
    if (const std::string sperre = nimmNachrueckenZurueck(*t, ri, nr, true); !sperre.empty()) {
        meldung(titel, regelsatz(sperre));
        return false;
    }
    if (!frage(titel, tr("Nr. %1 ist doch nicht nachgerückt und tanzt diese Runde nicht. Die übrige Auslosung bleibt.\n\n"
                         "Schon gedruckte Listen neu drucken. Das wird im Turnierbericht vermerkt.").arg(nr), tr("Zurücknehmen")))
        return false;
    nimmNachrueckenZurueck(*t, ri, nr);
    vermerke(*t, jetzt(), "Nachrücken", satz("Nr. %1 ist zur %2 doch nicht nachgerückt.", nr, rundenName(*t, ri)));
    wertungGeaendert();
    geaendert();
    fuelleSchritt();
    fuelleUnterlagen();
    aktualisiereStatus();
    return true;
}

void AblaufSeite::rueckeNachAn(const std::vector<int> &nummern)
{
    Turnier *t = turnier();
    if (!t || nummern.empty())
        return;
    const Rundenauslosung vorher = t->runden[static_cast<std::size_t>(t->ablauf.runde)].auslosung;
    rueckeNach(*t, t->ablauf.runde, nummern);
    // In die kleinste Gruppe (Einzelvortrag: hinten angestellt); neu gelost wird nur auf Wunsch.
    if (Runde &r = t->runden[static_cast<std::size_t>(t->ablauf.runde)]; !vorher.gruppen.empty()) {
        r.auslosung = vorher;
        if (r.einzelvortrag) {
            for (auto &tanz : r.auslosung.gruppen)
                for (int n : nummern)
                    if (std::none_of(tanz.begin(), tanz.end(), [n](const auto &g) { return std::find(g.begin(), g.end(), n) != g.end(); }))
                        tanz.push_back({n});
        } else {
            passeRundenauslosungAn(*t, r, antretendePaare(r));
        }
    }
    std::string liste;
    for (int n : nummern)
        liste += (liste.empty() ? "" : ", ") + std::to_string(n);
    vermerke(*t, jetzt(), "Nachrücken", verbandDesTurniers(*t) == Verband::TAF ? satz("Der Supervisor lässt Nr. %1 in die %2 nachrücken.", liste, rundenName(*t, t->ablauf.runde))
                                                                                    : satz("Der Turnierleiter lässt Nr. %1 in die %2 nachrücken.", liste, rundenName(*t, t->ablauf.runde)));
    geaendert();
    fuelleSchritt();
    aktualisiereStatus();
}

void AblaufSeite::setzeDigis(DigiSeite *digis)
{
    m_digis = digis;
    digis->hide();
    auto *seite = static_cast<QScrollArea *>(m_stapel->widget(static_cast<int>(Ablaufschritt::Wertung)))->widget(); // im Rollbereich
    static_cast<QVBoxLayout *>(seite->layout())->addWidget(digis, 1);
    connect(digis, &DigiSeite::standGeaendert, this, &AblaufSeite::zeigeWertungsansicht);
    connect(digis, &DigiSeite::weitergegangen, this, &AblaufSeite::aktualisiere);
}

void AblaufSeite::zeigeDigiAnsicht(bool digis)
{
    m_digiAnsicht = digis;
    zeigeWertungsansicht();
    if (!digis)
        beginneErfassung();
}

void AblaufSeite::zeigeWertungsansicht()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || t->ablauf.schritt != Ablaufschritt::Wertung)
        return;
    const bool da = m_digis && m_digis->imEinsatz();
    if (da && !m_digisDa)
        m_digiAnsicht = true; // PINs gerade freigegeben: zeigen, was kommt; danach gilt die Wahl des Benutzers
    m_digisDa = da;
    const bool digis = da && m_digiAnsicht;
    m_ansichtLeiste->setVisible(da);
    if (da) {
        const QString stand = m_digis->kurzstand();
        m_zuDigis->setText(stand.isEmpty() ? tr("Digis") : tr("Digis · %1").arg(stand));
        (digis ? m_zuDigis : m_zurErfassung)->setChecked(true);
        for (QWidget *w : {m_ansichtLeiste, static_cast<QWidget *>(m_zurErfassung), static_cast<QWidget *>(m_zuDigis)})
            w->setEnabled(true); // auch bei „Nur Ansicht“: ändert nichts
    }
    m_klassischeWertung->setVisible(!digis && !istAjsRunde(*r));
    m_ajsWertung->setVisible(!digis && istAjsRunde(*r));
    if (!m_digis)
        return;
    const bool neu = digis && m_digis->isHidden();
    m_digis->setVisible(digis);
    if (neu)
        m_digis->zeige(m_turnier);
}

void AblaufSeite::fuelleWertung()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!r)
        return;
    const bool ajs = istAjsRunde(*r);
    zeigeWertungsansicht();
    if (ajs) {
        fuelleAjsStand();
        return;
    }
    // In der begonnenen Runde tanzt ein gesperrtes Paar weiter mit: über der Erfassung nennen.
    QStringList gesperrte;
    for (int nr : r->startnummern)
        if (const Starter *s = starterMitNummer(*m_k.v, *t, nr); s && istGesperrt(*s)
            && std::none_of(r->ausfaelle.begin(), r->ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr && x.sperre; }))
            gesperrte << QString::number(nr);
    m_sperrHinweis->setText(tr("Vorläufig gesperrt, in dieser Runde noch dabei: Nr. %1. Öffentlich nicht nennen.").arg(gesperrte.join(QStringLiteral(", "))));
    m_sperrHinweis->setVisible(!gesperrte.isEmpty());
    // K.-o.: beim Werten sehen, wer gegen wen tanzt (die Erfassung ordnet nach Startnummern).
    m_paarungen->setText(r->begegnungen ? begegnungsZeilen(*r).join(QStringLiteral("  ·  ")) : QString());
    m_paarungen->setVisible(r->begegnungen && !m_paarungen->text().isEmpty());
    const bool summe = erfassungsart(*r) == Erfassungsart::Kreuze && r->eingabeart == Eingabeart::Kreuzsumme; // AJS oben
    const bool maske = r->maske != Eingabemaske::Zettel;
    m_wertungStapel->setCurrentIndex(maske ? 2 : summe ? 1 : 0);
    zeigePapierwahl();
    m_fuellt = true;
    if (maske) {
        m_maske->zeige();
    } else if (summe) {
        m_summen->setRowCount(static_cast<int>(r->startnummern.size()));
        m_summen->horizontalHeaderItem(1)->setText(starterText(*m_k.v, *t, tr("Paar")));
        for (int z = 0; z < static_cast<int>(r->startnummern.size()); ++z) {
            const int nr = r->startnummern[static_cast<size_t>(z)];
            const Starter *s = starterMitNummer(*m_k.v, *t, nr);
            m_summen->setItem(z, 0, fest(QString::number(nr) + (feldDurchAusfall(*r, 0, z) ? QStringLiteral(" (A)") : QString()), Qt::AlignRight | Qt::AlignVCenter));
            m_summen->setItem(z, 1, fest(s ? nameMitSperre(*s) : QString()));
            const int k = z < static_cast<int>(r->kreuzsummen.size()) ? r->kreuzsummen[static_cast<size_t>(z)] : -1;
            const QString text = k >= 0 ? QString::number(k) : QString();
            if (const auto *alt = m_summen->item(z, 2); alt && alt->text() == text)
                continue; // eine Zelle, in der gerade getippt wird, nicht leeren
            auto *i = new QTableWidgetItem(text);
            i->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_summen->setItem(z, 2, i);
        }
        zeigeSummenstand();
    } else {
        const auto richter = richterDerRunde(*m_k.v, *t, *r);
        const auto &ids = effektiveWertungsrichter(*t, *r);
        QList<ZettelLeiste::Eintrag> zettel;
        for (size_t i = 0; i < ids.size(); ++i) {
            const int j = static_cast<int>(i);
            zettel << ZettelLeiste::Eintrag{ids[i], kennungText(richter, j), richterName(richter, j), zettelzustand(*t, *r, ids[i])};
        }
        m_zettelLeiste->setze(zettel, m_zettelLeiste->gewaehlteId());
        // Platz für den längsten Namen, damit die Leiste beim Blättern nicht wandert.
        const QFont fett = schrift(m_zettelName->font(), Schriftstufe::Titel, true); // wie #zettelname (hauptfenster.cpp)
        int breite = 0;
        for (const auto &z : zettel)
            breite = std::max(breite, QFontMetrics(fett).horizontalAdvance(z.kennung + QLatin1Char(' ') + z.name));
        m_zettelName->setMinimumWidth(breite + 2);
    }
    m_ausfaelle->clear();
    for (const Rundenausfall &a : r->ausfaelle) {
        const auto &taenze = effektiveTaenze(*t, *r);
        if (a.abTanz >= static_cast<int>(taenze.size())) {
            m_ausfaelle->addItem(tr("Nr. %1: %2 nach der Runde%3").arg(a.startnummer).arg(kernText(ausfallName(a.art)), a.begruendung.empty() ? QString() : QStringLiteral(" – ") + qs(a.begruendung)));
            continue;
        }
        m_ausfaelle->addItem(tr("Nr. %1: %2 ab %3%4")
                                 .arg(a.startnummer)
                                 .arg(kernText(ausfallName(a.art)))
                                 .arg(a.abTanz < static_cast<int>(taenze.size()) ? anzeigeTanz(taenze[static_cast<size_t>(a.abTanz)]) : QString())
                                 .arg(a.begruendung.empty() ? QString() : QStringLiteral(" – ") + qs(a.begruendung)));
    }
    for (const Schrittvermerk &s : r->schrittvermerke)
        m_ausfaelle->addItem(tr("Nr. %1: %2 wegen Schrittbegrenzung")
                                 .arg(s.startnummer)
                                 .arg(s.disqualifikation ? tr("Disqualifikation") : tr("Verwarnung")));
    for (const Trickvermerk &x : r->trickvermerke)
        m_ausfaelle->addItem((x.disqualifikation ? tr("Nr. %1: Disqualifikation wegen Trickbegrenzung")
                                                 : tr("Nr. %1: Verwarnung wegen Trickbegrenzung")).arg(x.startnummer));
    for (const Verwarnung &x : r->verwarnungen)
        m_ausfaelle->addItem(tr("Nr. %1: Verwarnung – %2").arg(x.startnummer).arg(qs(x.grund)));
    m_schritt->setEnabled(schrittkontrolleFreigegeben());
    m_ausfaelle->setVisible(m_ausfaelle->count() > 0);
    m_vermerkWeg->setVisible(m_ausfaelle->count() > 0);
    // So hoch wie die Vermerke, höchstens drei Zeilen.
    if (m_ausfaelle->count() > 0)
        m_ausfaelle->setFixedHeight(std::min(m_ausfaelle->count(), 3) * m_ausfaelle->sizeHintForRow(0) + 2 * m_ausfaelle->frameWidth());
    m_fuellt = false;
    if (!summe && !maske)
        fuelleZettel();
}

QString AblaufSeite::ajsKopfText(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    if (ajsMitSkating(r.ajs.regeln)) {
        QStringList k;
        for (const AjsSpalte &s : ajsSpalten(r.ajs, -1))
            k << qs(s.kuerzel);
        const QString werte = tr("AJS %1  ·  Werte je Gruppentanz: %2").arg(anzeigeZahl(r.ajs.regeln.fassung), k.join(QStringLiteral(", ")));
        return istPlatzierungsrunde(r) ? werte : werte + tr("  ·  %1 Kreuze").arg(r.zuQualifizieren);
    }
    const auto richter = richterDerRunde(v, t, r);
    const auto &ids = effektiveWertungsrichter(t, r);
    if (ajsBuchstaben(r.ajs.regeln))
        return tr("Punkte und Buchstaben, daraus die Setzliste");
    if (ajsEinstufung(r.ajs.regeln))
        return tr("Sichtung: Das Ergebnis ist die Klasse");
    if (ajsNotensumme(r.ajs.regeln))
        return tr("Noten %1 bis %2, die kleinste Summe gewinnt").arg(anzeigeZahl(ajsWertText(r.ajs.regeln.wertMin, r.ajs.regeln)), anzeigeZahl(ajsWertText(r.ajs.regeln.wertMax, r.ajs.regeln)));
    QStringList kopf{r.ajs.toleranz > 0 ? tr("Toleranz %1").arg(anzeigeZahl(ajsToleranzText(r.ajs.toleranz)))
                                         : tr("Toleranz noch nicht gewählt")};
    for (std::size_t g = 0; g < r.ajs.gruppen.size() && g < r.ajs.regeln.gruppen.size(); ++g) {
        QStringList wer;
        for (std::size_t i = 0; i < ids.size(); ++i)
            if (ajsGruppeVon(r.ajs, ids[i]) == static_cast<int>(g))
                wer << kennungText(richter, static_cast<int>(i));
        kopf << tr("Gruppe %1: %2").arg(qs(r.ajs.regeln.gruppen[g]), wer.join(QStringLiteral(", ")));
    }
    return kopf.join(QStringLiteral("  ·  "));
}

void AblaufSeite::fuelleAjsStand()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || !istAjsRunde(*r))
        return;
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const auto &taenze = effektiveTaenze(*t, *r);
    m_ajsKopf->setText(ajsKopfText(*m_k.v, *t, *r));

    m_ajsStand->setRowCount(static_cast<int>(ids.size()));
    m_ajsStand->setColumnCount(static_cast<int>(taenze.size()));
    QStringList spalten, zeilen;
    for (std::size_t d = 0; d < taenze.size(); ++d)
        spalten << anzeigeTanz(taenze[d]) + (istAjsSolotanz(*r, static_cast<int>(d)) ? tr(" (Solo)") : QString());
    bool allesDa = true;
    for (int z = 0; z < m_ajsStand->rowCount(); ++z) {
        const int id = ids[static_cast<std::size_t>(z)];
        const QString name = (kennungText(richter, z) + QLatin1Char(' ') + richterName(richter, z)).trimmed();
        zeilen << name;
        for (int d = 0; d < m_ajsStand->columnCount(); ++d) {
            const AjsZettelstand s = ajsZettelstand(*t, *r, id, d);
            const bool unklar = s.vollstaendig() && !ajsUnklareWerte(*t, *r, id, d).empty(); // AJS 24
            allesDa = allesDa && s.vollstaendig() && !unklar;
            QString text;
            Farbrolle rolle = Farbrolle::Gedaempft;
            if (ajsAusgefallen(r->ajs, id)) {
                text = tr("– ausgefallen");
            } else if (ajsGruppeVon(r->ajs, id) < 0) {
                text = tr("⚠ ohne Gruppe");
                rolle = Farbrolle::Fehler;
            } else if (s.soll == 0) {
                text = QStringLiteral("–");
            } else if (unklar) {
                text = istPlatzierungsrunde(*r) ? tr("⚠ Wert doppelt") : tr("⚠ Gleichstand an der Grenze");
                rolle = Farbrolle::Fehler;
            } else if (s.vollstaendig()) {
                text = tr("✓ vollständig");
                rolle = Farbrolle::Erfolg;
            } else if (s.ist > 0) {
                text = tr("◐ %1 von %2").arg(s.ist).arg(s.soll);
                rolle = Farbrolle::Wartet;
            } else {
                text = tr("○ offen");
                rolle = Farbrolle::Keine;
            }
            auto *i = fest(text, Qt::AlignCenter);
            i->setData(Qt::UserRole, id);
            i->setForeground(farbe(rolle));
            if (rolle == Farbrolle::Erfolg || rolle == Farbrolle::Wartet)
                i->setBackground(flaechenfarbe(rolle));
            i->setToolTip(tr("%1, %2: %3 von %4 Werten. Doppelklick öffnet den Zettel.")
                              .arg(name, spalten.value(d)).arg(s.ist).arg(s.soll));
            m_ajsStand->setItem(z, d, i);
        }
    }
    m_ajsStand->setHorizontalHeaderLabels(spalten);
    for (int d = 0; d < m_ajsStand->columnCount(); ++d) // über den mittig stehenden Zuständen
        m_ajsStand->horizontalHeaderItem(d)->setTextAlignment(Qt::AlignCenter);
    m_ajsStand->setVerticalHeaderLabels(zeilen);
    // So hoch wie die Zeilen, sonst bliebe darunter eine leere weiße Fläche.
    m_ajsStand->setMaximumHeight(m_ajsStand->horizontalHeader()->sizeHint().height() + m_ajsStand->verticalHeader()->length()
                                 + 2 * m_ajsStand->frameWidth() + 2);
    // Hauptaktion ist die Erfassung, bis alles da ist; dann „Auswertung anzeigen“.
    m_ajsErfassen->setDefault(!allesDa);
    setzeHauptaktion(m_ajsErfassen, !allesDa);
}

int AblaufSeite::papierfrage() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || m_nurAnsicht || t->ablauf.schritt != Ablaufschritt::Wertung || istAjsRunde(*r) || erfassungsart(*r) != Erfassungsart::Kreuze
        || (r->eingabeart == Eingabeart::Kreuzsumme && r->maske == Eingabemaske::Zettel)) // Summe je Paar: keine Folge von Zeilen
        return 0;
    return m_papier.frage(*t, *r);
}

void AblaufSeite::meldePapierfrage()
{
    QApplication::beep();
    const QString text = tr("Erst beantworten: Steht Nr. %1 auf dem gedruckten Zettel? J = ja, N = nein").arg(papierfrage());
    if (maskeOffen()) {
        m_maske->melde(text);
        return;
    }
    m_zettelStand->setText(QStringLiteral("⚠ ") + text);
    m_zettelStand->setVisible(true);
}

bool AblaufSeite::papierTaste(QKeyEvent *e)
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!m_papierwahl->isVisible() || !t || !r || m_nurAnsicht || (e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
        return false;
    if (e->key() == Qt::Key_F8) { // der nächste Zettel stammt aus einem anderen Druck
        for (int nr : Papierstand::nichtDabei(*r))
            m_papier.setze(*t, nr, std::nullopt);
        zeigePapierwahl();
        return true;
    }
    const int nr = papierfrage();
    if (nr == 0)
        return false;
    const QString taste = e->text().toUpper();
    if (taste == QStringLiteral("J") || taste == QStringLiteral("Y") || taste == QStringLiteral("N")) {
        if (!e->isAutoRepeat()) // gehalten beantwortete sie auch die nächste Frage
            beantworte(nr, taste != QStringLiteral("N"));
        return true;
    }
    return false;
}

bool AblaufSeite::eventFilter(QObject *o, QEvent *e)
{
    const bool schnell = o == m_maske->schnelleingabe();
    if (e->type() != QEvent::KeyPress || (o != m_zettel && o != m_maske->tabelle() && !schnell))
        return Seite::eventFilter(o, e);
    auto *k = static_cast<QKeyEvent *>(e);
    if (papierTaste(k))
        return true;
    if (papierfrage() == 0 || (k->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
        return false;
    const QString text = k->text();
    const bool ziffer = text.size() == 1 && text.at(0).isDigit();
    // Startnummern in der Schnelleingabe hängen von keiner Zeile ab, der Sprung in die Tabelle schon.
    const bool wert = schnell ? m_maske->schnelleingabe()->text().isEmpty() && (istKreuztaste(k) || istStrichtaste(k)) && !ziffer
                              : istKreuztaste(k) || istStrichtaste(k) || ziffer || k->key() == Qt::Key_Backspace || k->key() == Qt::Key_Delete;
    if (wert)
        meldePapierfrage();
    return wert;
}

void AblaufSeite::beantworte(int startnummer, std::optional<bool> steht)
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    m_papier.setze(*t, startnummer, steht);
    zeigePapierwahl();
    if (maskeOffen()) {
        m_maske->papierGeaendert();
        return;
    }
    m_abweichungGemeldet = m_strgUebernimmt = m_tasteZuviel = m_bisEnde = false;
    m_zettel->setzeUeberallUebernehmen(false);
    fuelleZettel();
    if (papierfrage() > 0)
        return;
    setzeZettelAbweichung({});
    // Was schon getippt ist, steht womöglich eine Zeile daneben: dann von vorn.
    bool getippt = false;
    for (int d = 0; d < static_cast<int>(effektiveTaenze(*t, *r).size()); ++d)
        getippt = getippt || m_papier.getippt(*t, m_zettelLeiste->gewaehlteId(), d);
    const int zeile = m_zettel->currentRow();
    if (zettelVeraltet() || !getippt || zeile < 0 || m_papier.ohneZeile(*t, *r, zeile))
        m_zettel->setzeAnfang();
    if (zettelVeraltet() && !zettelLeer()) {
        m_zettelGeaendert = true;
        m_zettelStand->setText(tr("Diesen Zettel bitte von vorn abtippen."));
        m_zettelStand->setVisible(true);
    } else if (!m_zettel->voll() && m_zettel->currentRow() >= 0 && !zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId())) {
        m_zettelStand->setText(tr("Weiter bei Nr. %1").arg(r->startnummern[static_cast<size_t>(m_zettel->currentRow())]));
        m_zettelStand->setVisible(true);
    }
}

// Zettel mit und ohne dieselbe Nummer auf einem Stapel: Nur bis zum letzten Feld getippt zeigt sich, ob die Zeilen stimmen.
QString AblaufSeite::zettelEndeOffen() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || erfassungsart(*r) != Erfassungsart::Kreuze || zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId()))
        return {};
    QStringList l;
    for (int nr : Zettelausdrucke::hier().verschieden(*t, *r))
        l << QString::number(nr);
    const int z = m_zettel->letzteZeile();
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const auto w = static_cast<std::size_t>(std::find(ids.begin(), ids.end(), m_zettelLeiste->gewaehlteId()) - ids.begin());
    if (l.isEmpty() || z < 0 || w >= ids.size() || r->wertungen.empty())
        return {};
    const bool kreuz = r->wertungen.back()[static_cast<std::size_t>(z)][w] != 0;
    if (m_bisEnde || kreuz) { // ein Kreuz im letzten Feld: so weit ist getippt, auch vor einer neuen Antwort
        // Hat das Papier eine Zeile mehr als die Maske, endet es nach dem letzten Kreuz oder mit einem vollen Blatt auch im
        // letzten Feld. Die Tasten sind dieselben wie beim kürzeren Zettel: nachsehen lassen.
        if (!(kreuz || m_zettel->blattVoll()) || !Zettelausdrucke::hier().zeileFehlt(*t, *r, m_papier))
            return {};
        return tr("steht Nr. %1 auf dem Papier in der zuletzt getippten Zeile? Es gibt Zettel mit und ohne Nr. %2 (F8 fragt neu)")
            .arg(r->startnummern[static_cast<std::size_t>(z)])
            .arg(l.join(QStringLiteral(", ")));
    }
    return tr("nicht bis zum letzten Feld getippt, es gibt Zettel mit und ohne Nr. %1 (F8 fragt neu)").arg(l.join(QStringLiteral(", ")));
}

bool AblaufSeite::zettelVeraltet(int tanz) const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || erfassungsart(*r) != Erfassungsart::Kreuze || zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId()))
        return false;
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const int id = m_zettelLeiste->gewaehlteId();
    const auto w = static_cast<size_t>(std::find(ids.begin(), ids.end(), id) - ids.begin());
    for (int d = 0; d < static_cast<int>(std::min(effektiveTaenze(*t, *r).size(), r->wertungen.size())); ++d) {
        if (tanz >= 0 && d != tanz)
            continue;
        const auto &zeilen = r->wertungen[static_cast<size_t>(d)];
        const bool belegt = std::any_of(zeilen.begin(), zeilen.end(), [w](const auto &z) { return w < z.size() && z[w] != 0; })
                            && tanzzettelzustand(*t, *r, id, d) == Zettelzustand::Offen; // in der Tanzmaske übernommen
        if (m_papier.veraltet(*t, *r, id, d, belegt))
            return true;
    }
    return false;
}

void AblaufSeite::zeigePapierwahl()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    m_papier.raeumeAuf(*t, *r);
    std::vector<int> wahl;
    if (!m_nurAnsicht && !istAjsRunde(*r) && erfassungsart(*r) == Erfassungsart::Kreuze && (r->eingabeart == Eingabeart::Einzelkreuze || r->maske != Eingabemaske::Zettel))
        wahl = Papierstand::nichtDabei(*r);
    const int frage = wahl.empty() ? 0 : m_papier.frage(*t, *r);
    m_papierText->setText(frage > 0 ? QStringLiteral("<b>%1</b>").arg(tr("Steht Nr. %1 auf dem gedruckten Zettel?").arg(frage))
                                    : tr("Nicht dabei. Angekreuzt steht die Nummer trotzdem auf dem gedruckten Zettel (F8 fragt neu):"));
    m_papierJa->setVisible(frage > 0);
    m_papierNein->setVisible(frage > 0);
    auto alte = m_papierwahl->findChildren<QCheckBox *>();
    bool gleich = alte.size() == static_cast<qsizetype>(wahl.size());
    for (qsizetype i = 0; gleich && i < alte.size(); ++i)
        gleich = alte[i]->property("startnummer").toInt() == wahl[static_cast<size_t>(i)];
    if (!gleich) {
        for (QCheckBox *k : alte)
            delete k;
        alte.clear();
        for (int nr : wahl) {
            auto *k = new QCheckBox(tr("Nr. %1").arg(nr), m_papierwahl);
            k->setProperty("startnummer", nr);
            k->setFocusPolicy(Qt::TabFocus); // nach einem Klick bleibt die Tastatur auf dem Zettel
            k->setToolTip(tr("Angekreuzt: Die Zeile wird mit abgetippt. Nicht angekreuzt: Die Eingabe überspringt sie."));
            connect(k, &QCheckBox::toggled, this, [this, nr](bool an) { beantworte(nr, an); });
            m_papierwahl->layout()->addWidget(k);
            alte << k;
        }
    }
    for (qsizetype i = 0; i < alte.size(); ++i) {
        const QSignalBlocker still(alte[i]);
        alte[i]->setChecked(m_papier.stehtDrauf(*t, wahl[static_cast<size_t>(i)]).value_or(false));
        alte[i]->setVisible(frage == 0);
    }
    m_papierwahl->setVisible(!wahl.empty());
}

void AblaufSeite::fuelleZettel()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const bool platz = istPlatzierungsrunde(*r);
    const auto &taenze = effektiveTaenze(*t, *r);
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const int wrId = m_zettelLeiste->gewaehlteId();
    const int spalte = static_cast<int>(std::find(ids.begin(), ids.end(), wrId) - ids.begin());
    m_fuellt = true;
    m_zettel->setzeModus(platz, static_cast<int>(r->startnummern.size()));
    m_zettel->setRowCount(static_cast<int>(r->startnummern.size()));
    m_zettel->setColumnCount(static_cast<int>(taenze.size()));
    QStringList kopf;
    for (const auto &x : taenze)
        kopf << anzeigeTanzspalte(x); // ausgeschrieben wird bei zehn Tänzen abgeschnitten
    m_zettel->setHorizontalHeaderLabels(kopf);
    for (int d = 0; d < m_zettel->columnCount(); ++d)
        if (auto *kopfzelle = m_zettel->horizontalHeaderItem(d)) {
            kopfzelle->setForeground(QBrush()); // Rot einer früheren Kreuzrunde nicht mitnehmen
            kopfzelle->setToolTip(anzeigeTanz(taenze[static_cast<size_t>(d)]));
        }
    QStringList zeilen;
    int kreuzeJeTanz[64] = {}, ausgefallene[64] = {};
    std::vector<bool> ohneZeile;
    for (int s = 0; s < static_cast<int>(r->startnummern.size()); ++s) {
        const bool fehlt = feldDurchAusfall(*r, 0, s); // tritt in der Runde gar nicht an
        zeilen << QString::number(r->startnummern[static_cast<size_t>(s)]) + (fehlt ? QStringLiteral(" (A)") : QString());
        ohneZeile.push_back(!platz && m_papier.ohneZeile(*t, *r, s));
        for (int d = 0; d < static_cast<int>(taenze.size()); ++d) {
            int x = 0;
            if (d < static_cast<int>(r->wertungen.size()) && s < static_cast<int>(r->wertungen[static_cast<size_t>(d)].size())
                && spalte < static_cast<int>(r->wertungen[static_cast<size_t>(d)][static_cast<size_t>(s)].size()))
                x = r->wertungen[static_cast<size_t>(d)][static_cast<size_t>(s)][static_cast<size_t>(spalte)];
            QString text;
            if (platz && feldIstLift(*t, *r, d, s, spalte))
                text = QStringLiteral("L");
            else if (platz)
                text = x > 0 ? QString::number(x) : QString();
            else
                text = x ? kKreuzZeichen : QString();
            const bool aus = feldDurchAusfall(*r, d, s);
            if (aus)
                text += QStringLiteral(" (A)");
            if (!platz && x && d < 64) // so viele, wie auf dem Zettel stehen
                ++(aus ? ausgefallene : kreuzeJeTanz)[d];
            auto *i = fest(text, Qt::AlignCenter);
            if (aus) {
                i->setForeground(farbe(Farbrolle::Gedaempft));
                i->setBackground(palette().brush(QPalette::Window));
            }
            if (platz && platzDoppelt(*t, *r, d, s, spalte))
                markiereDoppeltenPlatz(i);
            m_zettel->setItem(s, d, i);
        }
    }
    m_zettel->setVerticalHeaderLabels(zeilen);
    for (int s = 0; s < m_zettel->rowCount(); ++s)
        if (feldDurchAusfall(*r, 0, s)) {
            m_zettel->verticalHeaderItem(s)->setForeground(farbe(Farbrolle::Gedaempft));
            m_zettel->verticalHeaderItem(s)->setToolTip(tr("Tanzt in dieser Runde nicht"));
        }
    // Reihenfolge und Aufteilung wie gedruckt; wer in der Startfolge oder auf dem Papier fehlt, steht am Ende:
    // Die Blöcke zu 15 zählen auf dem Zettel ohne ihn.
    std::vector<int> folge;
    for (int nr : zettelfolge(*t, *r))
        if (const auto it = std::find(r->startnummern.begin(), r->startnummern.end(), nr); it != r->startnummern.end())
            folge.push_back(static_cast<int>(it - r->startnummern.begin()));
    for (int s = 0; s < static_cast<int>(r->startnummern.size()); ++s)
        if (std::find(folge.begin(), folge.end(), s) == folge.end())
            folge.push_back(s);
    std::stable_partition(folge.begin(), folge.end(), [&](int s) { return !ohneZeile[static_cast<size_t>(s)]; });
    m_zettel->setzeOhneZeile(std::move(ohneZeile));
    m_zettel->setzeZeilenfolge(folge);
    m_zettel->setzeAufteilung(zettelaufteilung(*t, *r, druckvorgaben().nachGruppen));
    zeigeZettelseite();
    for (int i = 0; i < m_zettelLeiste->anzahl(); ++i)
        m_zettelLeiste->setzeZustand(i, zettelzustand(*t, *r, m_zettelLeiste->id(i)));
    m_zettelName->setText(m_zettelLeiste->gewaehlterName());
    const bool fertig = zettelErfasst(*t, *r, wrId);
    m_zettelFertig->setChecked(fertig);
    // Platzierungsrunde: vollständig folgt aus den Plätzen (kern/auswertung.h), kein Haken nötig.
    m_zettelFertig->setVisible(!platz);
    {
        QString buchstaben;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const Wertungsrichter *w = findeWertungsrichter(*m_k.v, ids[i]);
            buchstaben += qs(w && !w->kennung.empty() ? w->kennung : wrKennung(static_cast<int>(i))).left(1).toUpper();
        }
        m_zettel->setzeKennungen(buchstaben);
    }
    if (!platz) {
        // Kreuze je Tanz gegen das Soll stehen im Spaltenkopf. Farbig erst, wenn es abweicht:
        // zu viele Kreuze oder ein als vollständig vermerkter Zettel mit Abweichung. Kreuze bei Ausgefallenen stehen für sich.
        const std::vector<Ausfallkreuz> beiNichtDabei = ausfallkreuze(*t, *r, wrId, true);
        for (int d = 0; d < static_cast<int>(taenze.size()) && d < 64; ++d) {
            auto *kopfzelle = m_zettel->horizontalHeaderItem(d);
            if (!kopfzelle)
                continue;
            const int alle = kreuzeJeTanz[d] + ausgefallene[d];
            const bool ab = alle > r->zuQualifizieren || (fertig && alle != r->zuQualifizieren)
                            || std::any_of(beiNichtDabei.begin(), beiNichtDabei.end(), [d](const Ausfallkreuz &x) { return x.tanz == d; });
            const QString zahl = ausgefallene[d] ? QStringLiteral("%1+%2 (A)").arg(kreuzeJeTanz[d]).arg(ausgefallene[d]) : QString::number(alle);
            kopfzelle->setText(tr("%1\n%2 von %3").arg(anzeigeTanzspalte(taenze[static_cast<size_t>(d)]), zahl).arg(r->zuQualifizieren));
            kopfzelle->setForeground(ab ? QBrush(farbe(Farbrolle::Wartet)) : QBrush());
        }
        m_zettelStand->setText(QString()); // die Abweichung steht in der Statuszeile und in den Hinweisen unten
        m_tastenhilfe->setToolTip(tr("x, 1, + oder Leertaste = Kreuz · -, 0, / oder Entf = kein Kreuz · Rücktaste = letzte Eingabe zurück\n"
                                     "Eingabe = nächstes Feld ohne Änderung · Pfeiltasten bewegen frei") + QStringLiteral("\n")
                                  + zettelKuerzel());
    } else {
        QStringList maengel;
        for (const Zettelmangel &m : zettelmaengel(*t, *r, wrId)) {
            const QString tanz = anzeigeTanz(taenze[static_cast<size_t>(m.tanz)]);
            maengel << QStringLiteral("%1: %2").arg(tanz, kernText(platzmaengelText(m)));
            if (auto *kopfzelle = m_zettel->horizontalHeaderItem(m.tanz)) {
                kopfzelle->setText(QStringLiteral("⚠ ") + anzeigeTanzspalte(taenze[static_cast<size_t>(m.tanz)]));
                kopfzelle->setForeground(farbe(Farbrolle::Fehler));
            }
        }
        // Die einzige Stelle der Runde nennt schon die Statuszeile; bei mehreren stehen dort nur Zettel und Tänze.
        int stellen = 0;
        for (int id : ids)
            stellen += static_cast<int>(zettelmaengel(*t, *r, id).size());
        m_zettelStand->setText(stellen < 2 ? QString() : QStringLiteral("⚠ ") + maengel.join(QStringLiteral(" · ")));
        if (maengel.isEmpty())
            m_zettelStand->clear();
        m_tastenhilfe->setToolTip(tr("Plätze 1 bis %1 je Tanz · L = Lift (zählt als schlechteste Wertung) · Entf löscht · Rücktaste = letzte Eingabe zurück\n"
                                     "(A) = Ausfall, wird bei der Auswertung eingesetzt")
                                      .arg(r->startnummern.size())
                                  + QStringLiteral("\n") + zettelKuerzel());
    }
    m_zettelStand->setVisible(!m_zettelStand->text().isEmpty());
    setzeZettelAbweichung({});
    if (m_zettel->currentRow() < 0 && m_zettel->rowCount())
        m_zettel->setCurrentCell(m_zettel->ersteZeile(), 0);
    m_fuellt = false;
}

void AblaufSeite::zeigeZettelseite()
{
    m_zettelSeite->setVisible(m_zettel->papierzeilen() > zettelFelder);
    m_zettelSeite->setToolTip(m_zettel->aufteilung().alleTaenze ? tr("Seite des gedruckten Zettels (15 Startnummern je Seite)") : QString());
    m_zettelSeite->setText(tr("Papierseite %1 von %2").arg(m_zettel->zettelseite() + 1).arg(m_zettel->zettelseiten()));
    // Der Zettel hat dann je Tanz eine andere Reihenfolge, die Tabelle hat nur eine.
    const Runde *r = runde();
    m_zettelGruppen->setVisible(r && !r->einzelvortrag && hatAuslosung(*r) && druckvorgaben().nachGruppen);
}

void AblaufSeite::wertungGeaendert()
{
    if (Turnier *t = turnier())
        unterlagenVeraltet(*t);
}

// Nach dem Abschluss gehen Angaben nur noch über „Turnier wieder öffnen“ (mit Vermerk); das Feld zeigt wieder den Stand.
bool AblaufSeite::berichtsangabeErlaubt()
{
    const Turnier *t = turnier();
    if (t && t->ablauf.zustand != Ablaufzustand::Abgeschlossen)
        return true;
    QApplication::beep();
    QTimer::singleShot(0, this, [this] {
        const Turnier *t = turnier();
        if (t && t->ablauf.schritt == Ablaufschritt::Turnierende)
            fuelleEnde();
    });
    return false;
}

void AblaufSeite::berichtsangabeGeaendert()
{
    Turnier *t = turnier();
    if (!t)
        return;
    const bool galt = t->ablauf.berichtErstellt || t->ablauf.esvErstellt || t->ablauf.unterschrieben;
    const bool liste = t->ablauf.ergebnislisteErstellt;
    unterlagenVeraltet(*t);
    t->ablauf.ergebnislisteErstellt = liste; // dort steht es nicht
    geaendert();
    if (galt) { // sonst stünde alles weiter auf ✓ und „Turnier abschließen“ täte nichts
        fuelleEnde();
        aktualisiereStatus();
        // Darüber kommen offene Punkte dazu: Das Feld, in dem gerade getippt wird, bleibt im Blick.
        if (auto *rollbar = qobject_cast<QScrollArea *>(m_stapel->currentWidget()))
            QTimer::singleShot(0, rollbar, [rollbar] {
                if (QWidget *f = rollbar->focusWidget(); f && rollbar->widget() && rollbar->widget()->isAncestorOf(f))
                    rollbar->ensureWidgetVisible(f);
            });
    }
}

void AblaufSeite::zeigeSummenstand()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    int summe = 0;
    for (int n : r->kreuzsummen)
        summe += std::max(0, n);
    const int wr = static_cast<int>(effektiveWertungsrichter(*t, *r).size()), taenze = static_cast<int>(effektiveTaenze(*t, *r).size());
    const int soll = wr * taenze * r->zuQualifizieren;
    const bool falsch = summenWeichenAb();
    QStringList ausfall; // Kreuze ab dem Ausfall zählen nicht (F I 6.7.4); von Hand summiert übersieht man das leicht
    const auto &namen = effektiveTaenze(*t, *r);
    for (const Rundenausfall &a : r->ausfaelle)
        if (a.abTanz > 0 && a.abTanz < static_cast<int>(namen.size()))
            ausfall << tr("Nr. %1: Kreuze ab %2 nicht mitzählen.").arg(a.startnummer).arg(anzeigeTanz(namen[static_cast<std::size_t>(a.abTanz)]));
    // Wer gar nicht antritt, hat keine Kreuze: meist eine verrutschte Zeile.
    QStringList nichtDa;
    for (const Rundenausfall &a : r->ausfaelle)
        if (const auto s = static_cast<size_t>(std::find(r->startnummern.begin(), r->startnummern.end(), a.startnummer) - r->startnummern.begin());
            a.abTanz <= 0 && a.art != Ausfallart::Disqualifikation && s < r->kreuzsummen.size() && r->kreuzsummen[s] > 0)
            nichtDa << QString::number(a.startnummer);
    if (!nichtDa.isEmpty())
        ausfall << tr("⚠ Nr. %1 tanzt in dieser Runde nicht, die Kreuze zählen nicht.").arg(nichtDa.join(QStringLiteral(", ")));
    // Kontrolle gegen Tippfehler; mit Ausfällen oder abweichenden Zetteln kann die Summe zu Recht anders sein.
    if (!falsch) // sonst steht die Zahl in der Statuszeile
        ausfall.prepend(tr("Kreuze: %1 von %2").arg(summe).arg(soll));
    m_summenStand->setText(ausfall.join(QLatin1Char('\n')));
}

bool AblaufSeite::summenWeichenAb() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    return t && r && kreuzsummenkontrolle(*t, *r).weichtAb;
}

void AblaufSeite::summeWeiter(int zeile)
{
    const Runde *r = runde();
    if (!r || zeile < 0 || zeile >= m_summen->rowCount())
        return;
    auto offen = [&](int z) {
        return (z >= static_cast<int>(r->kreuzsummen.size()) || r->kreuzsummen[static_cast<size_t>(z)] < 0) && !feldDurchAusfall(*r, 0, z);
    };
    if (offen(zeile)) { // leer (doppelt gedrückt?) oder ungültig: stehen bleiben, sonst rutschen alle folgenden Summen
        if (m_summen->item(zeile, 2)->text().isEmpty()) {
            QApplication::beep();
            m_summenStand->setText(QStringLiteral("⚠ ") + tr("Nr. %1 ohne Summe · Pfeil ab lässt sie offen").arg(r->startnummern[static_cast<size_t>(zeile)]));
        }
        return;
    }
    int ziel = zeile + 1;
    if (ziel >= m_summen->rowCount()) {
        ziel = 0;
        while (ziel < m_summen->rowCount() && !offen(ziel))
            ++ziel;
        if (ziel >= m_summen->rowCount()) {
            if (summenWeichenAb()) { // nicht mit der nächsten Eingabetaste in die Auswertung laufen
                QApplication::beep();
                m_summen->setCurrentCell(0, 2);
                return;
            }
            m_weiter->setFocus();
            m_schrittUhr.start(); // die nächste Eingabetaste darf nicht versehentlich auswerten
            return;
        }
    }
    m_summen->setCurrentCell(ziel, 2);
}

void AblaufSeite::fokusErfassung()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || t->ablauf.schritt != Ablaufschritt::Wertung)
        return;
    if (istAjsRunde(*r))
        fokusAjs();
    else if (maskeOffen())
        m_maske->nimmFokus();
    else if (QTableWidget *ziel = m_wertungStapel->currentIndex() == 1 ? static_cast<QTableWidget *>(m_summen) : m_zettel; ziel->isVisible())
        ziel->setFocus();
}

void AblaufSeite::fokusAjs()
{
    QPushButton *k = m_ajsErfassen->isDefault() ? m_ajsErfassen : m_weiter; // Hauptaktion, solange Zettel fehlen
    if (k->isEnabled() && k->isVisible())
        k->setFocus();
}

int AblaufSeite::schnittvorschlag() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || erfassungsart(*r) != Erfassungsart::Kreuze)
        return 0;
    const Schnittanalyse a = schnittanalyse(*t, t->ablauf.runde, regelnDesTurniers(*m_k.v, *t));
    return a.vorschlag >= 0 ? a.optionen[static_cast<size_t>(a.vorschlag)].paare : 0;
}

void AblaufSeite::fokusNachSchritt()
{
    m_schrittUhr.start();
    const Turnier *t = turnier();
    if (!t || t->ablauf.schritt == Ablaufschritt::Wertung)
        return; // dort setzt beginneErfassung den Fokus
    if (m_weiter->isEnabled())
        m_weiter->setFocus();
    else if (t->ablauf.schritt == Ablaufschritt::Turnierende && m_zuschauer->isEnabled() && t->ablauf.zuschauer == 0)
        m_zuschauer->setFocus(); // erstes noch leere Feld
    else if (t->ablauf.schritt == Ablaufschritt::Turnierende)
        for (QPushButton *k : unterlagenKnoepfe()) { // offen sind dann Ausdrucke
            if (!k->isEnabled() || !k->isVisible())
                continue;
            k->setFocus();
            break;
        }
    else if (t->ablauf.schritt == Ablaufschritt::Rundenermittlung && m_losen->isVisible())
        m_losen->setFocus();
}

void AblaufSeite::meldeNurAnsicht()
{
    QApplication::beep();
    if (maskeOffen()) {
        m_maske->melde(tr("Nur Ansicht: nichts eingetragen"));
        return;
    }
    m_zettelStand->setText(tr("Nur Ansicht: nichts eingetragen"));
    m_zettelStand->setVisible(true);
}

// Tabellen bleiben zum Lesen rollbar (Tippen ist über ihre Bearbeitungsart gesperrt), alles daneben geht aus.
static constexpr const char *kNurAnsichtAus = "nurAnsichtAus";

static bool hatTabelle(const QWidget *w)
{
    return qobject_cast<const QTableWidget *>(w) || w->findChild<QTableWidget *>();
}

static void sperreAusserTabellen(QWidget *w)
{
    if (qobject_cast<QTableWidget *>(w))
        return;
    for (QObject *k : w->children()) {
        auto *kind = qobject_cast<QWidget *>(k);
        if (!kind || kind->isWindow())
            continue;
        if (hatTabelle(kind)) {
            sperreAusserTabellen(kind);
        } else if (kind->isEnabledTo(w)) {
            kind->setProperty(kNurAnsichtAus, true); // nur das geht später wieder an
            kind->setEnabled(false);
        }
    }
}

static void gibWiederFrei(QWidget *w)
{
    for (QWidget *kind : w->findChildren<QWidget *>())
        if (kind->property(kNurAnsichtAus).toBool()) {
            kind->setProperty(kNurAnsichtAus, QVariant());
            kind->setEnabled(true);
        }
}

// Nur Ansicht: Kein Feld eines Schritts darf etwas ändern, auch wenn der Schritt neu gefüllt wird. Rollen geht weiter.
void AblaufSeite::sperreSchritte()
{
    for (int i = 0; i < m_stapel->count(); ++i) {
        QWidget *w = m_stapel->widget(i);
        const bool lesetabelle = w->isAncestorOf(m_quali) || w->isAncestorOf(m_ergebnis) || w->isAncestorOf(m_maske); // wer kommt weiter, wer hat gewonnen, die Zettel
        auto *rollbar = qobject_cast<QScrollArea *>(w);
        if (rollbar && rollbar->widget())
            w = rollbar->widget(); // die Rollbalken daneben bleiben frei
        if (rollbar && !lesetabelle)
            w->setEnabled(!m_nurAnsicht);
        else if (m_nurAnsicht)
            sperreAusserTabellen(w);
        else
            gibWiederFrei(w);
    }
}

void AblaufSeite::setzeNurAnsicht(bool an)
{
    const bool frei = m_nurAnsicht && !an;
    m_nurAnsicht = an;
    sperreSchritte();
    if (frei && turnier()) { // welche Felder jetzt gelten, sagt der Stand des Turniers (z. B. abgeschlossen)
        std::vector<std::tuple<QPointer<QTableWidget>, int, int>> stellen; // die Eingabemarke bleibt, wo sie war
        for (QTableWidget *w : m_stapel->currentWidget()->findChildren<QTableWidget *>())
            stellen.emplace_back(w, w->currentRow(), w->currentColumn());
        fuelleSchritt();
        fuelleUnterlagen();
        for (const auto &[w, zeile, spalte] : stellen)
            if (w && zeile >= 0 && zeile < w->rowCount() && spalte >= 0 && spalte < w->columnCount())
                w->setCurrentCell(zeile, spalte);
        if (m_abweichungGemeldet)
            pruefeNachEingabe(-1); // die Meldung unter dem Zettel wieder zeigen
    }
    aktualisiereStatus();
    holeBeginnNach(); // Bearbeiten erst nach dem Öffnen freigegeben (Arbeitsplatz)
}

bool AblaufSeite::setzeWertung(int zeile, int tanz, int spalte, int wert)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return false;
    if (m_nurAnsicht) {
        meldeNurAnsicht();
        return false;
    }
    const auto &taenze = effektiveTaenze(*t, *r);
    const auto &ids = effektiveWertungsrichter(*t, *r);
    if (spalte < 0 || spalte >= static_cast<int>(ids.size()) || tanz < 0 || tanz >= static_cast<int>(r->wertungen.size()))
        return false;
    const size_t w = static_cast<size_t>(spalte);
    const int wrId = ids[w];
    if (!chairFreigabe(this, *m_k.v, *t, *r, wrId))
        return false;
    auto &feld = r->wertungen[static_cast<size_t>(tanz)][static_cast<size_t>(zeile)][w];
    const int nr = r->startnummern[static_cast<size_t>(zeile)];
    const std::string name = taenze[static_cast<size_t>(tanz)];
    auto &lifts = r->lifts;
    const bool lift = feldIstLift(*t, *r, tanz, zeile, spalte);
    const bool platzrunde = istPlatzierungsrunde(*r);
    vermerkeKorrektur(*t, t->ablauf.runde, jetzt(), wertungsfeld(*m_k.v, *t, *r, spalte, tanz, zeile),
                      platzrunde ? platzwertText(lift ? -1 : feld) : kreuzText(feld > 0), platzrunde ? platzwertText(wert) : kreuzText(wert > 0));
    if (platzrunde) { // in Vor- und Zwischenrunden steht „L“ vom Digi neben dem Kreuz und bleibt
        std::erase_if(lifts, [&](const Liftwertung &l) { return l.startnummer == nr && l.tanz == name && l.wertungsrichterId == wrId; });
        feld = std::max(0, wert);
        if (wert < 0)
            lifts.push_back({nr, name, wrId});
    } else {
        feld = wert > 0 ? 1 : 0;
    }
    wertungGeaendert();
    geaendert();
    return true;
}

void AblaufSeite::zettelWert(int zeile, int spalte, int wert)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const auto w = std::find(ids.begin(), ids.end(), m_zettelLeiste->gewaehlteId()) - ids.begin();
    const bool platzrunde = istPlatzierungsrunde(*r);
    if (!platzrunde && !m_nurAnsicht && !zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId())) {
        if (zettelVeraltet(spalte)) // mit anderen Zeilen getippt: dieser Tanz beginnt neu
            for (int s = 0; s < static_cast<int>(r->startnummern.size()); ++s)
                setzeWertung(s, spalte, static_cast<int>(w), 0);
        m_papier.zeileGetippt(*t, *r, m_zettelLeiste->gewaehlteId(), spalte);
    }
    if (!setzeWertung(zeile, spalte, static_cast<int>(w), wert))
        return;
    fuelleZettel();
    m_zettel->setCurrentCell(zeile, spalte);
    // Tastatur: weiter springt die Tabelle selbst, hier nur die Auswahl halten.
    aktualisiereStatus();
    m_zettelGeaendert = true;
    m_tasteZuviel = false; // gemeldet war es
    // Was nach dem Berichtigen noch abweicht, war schon gemeldet: Dann übernimmt Strg+Eingabe gleich.
    const QStringList rest = abweichungenText();
    // Endrunde: erst die nächste Lücke oder der doppelte Platz, dann zurücklegen.
    m_strgUebernimmt = !platzrunde && m_abweichungGemeldet && std::all_of(rest.begin(), rest.end(), [this](const QString &x) { return m_gemeldet.contains(x); });
    pruefeNachEingabe(spalte);
    // Übernommen wird, was auf dem Papier steht; meist ist aber eine Zeile verrutscht.
    if (!platzrunde && wert > 0 && feldDurchAusfall(*runde(), spalte, zeile)) {
        QApplication::beep();
        m_zettelStand->setText(tr("⚠ Nr. %1 tanzt hier nicht. Das Kreuz zählt im Ergebnis nicht.").arg(runde()->startnummern[static_cast<size_t>(zeile)]));
        m_zettelStand->setVisible(true);
    }
}

bool AblaufSeite::zettelLeer() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || istPlatzierungsrunde(*r))
        return false;
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const auto w = static_cast<std::size_t>(std::find(ids.begin(), ids.end(), m_zettelLeiste->gewaehlteId()) - ids.begin());
    for (const auto &tanz : r->wertungen)
        for (const auto &zeile : tanz)
            if (w < zeile.size() && zeile[w] != 0)
                return false;
    return true;
}

QStringList AblaufSeite::abweichungenText() const
{
    QStringList wo;
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || istPlatzierungsrunde(*r))
        return wo;
    const auto &taenze = effektiveTaenze(*t, *r);
    for (const Kreuzabweichung &x : kreuzabweichungen(*t, *r, m_zettelLeiste->gewaehlteId()))
        wo << tr("%1 %2 statt %3").arg(anzeigeTanz(taenze[static_cast<size_t>(x.tanz)])).arg(x.kreuze).arg(r->zuQualifizieren);
    std::map<int, QStringList> nichtDa; // Starter → Tänze
    for (const Ausfallkreuz &x : ausfallkreuze(*t, *r, m_zettelLeiste->gewaehlteId()))
        nichtDa[x.starter] << anzeigeTanz(taenze[static_cast<size_t>(x.tanz)]);
    for (const auto &[s, wann] : nichtDa)
        wo << tr("Kreuz bei Nr. %1, tanzt dort nicht (%2)").arg(r->startnummern[static_cast<size_t>(s)]).arg(wann.join(QStringLiteral(", ")));
    if (m_tasteZuviel) {
        QStringList ohne;
        for (int nr : m_papier.ohneZeile(*t, *r))
            ohne << QString::number(nr);
        wo << tr("eine Taste zu viel: Steht Nr. %1 auf diesem Zettel? F8 fragt neu").arg(ohne.join(QStringLiteral(", ")));
    }
    if (papierfrage() == 0 && zettelVeraltet())
        wo << tr("mit anderen Zeilen getippt als auf dem gedruckten Zettel: bitte von vorn abtippen");
    else if (const QString ende = zettelEndeOffen(); !ende.isEmpty())
        wo << ende;
    return wo;
}

void AblaufSeite::meldeAbweichung()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    if (abweichungenText().isEmpty())
        return;
    const auto ab = kreuzabweichungen(*t, *r, m_zettelLeiste->gewaehlteId());
    const auto aus = ausfallkreuze(*t, *r, m_zettelLeiste->gewaehlteId());
    QApplication::beep();
    if (ab.empty() && !aus.empty()) // dorthin, wo nachzusehen ist
        m_zettel->setCurrentCell(aus.front().starter, aus.front().tanz);
    else if (!ab.empty() || m_tasteZuviel || zettelVeraltet()) // sonst fehlt nur das Ende: von hier weiter
        m_zettel->setCurrentCell(m_zettel->ersteZeile(), ab.empty() ? 0 : ab.front().tanz);
    m_zettel->setFocus();
    m_abweichungGemeldet = m_strgUebernimmt = true;
    m_gemeldet = abweichungenText();
    pruefeNachEingabe(-1);
}

void AblaufSeite::pruefeNachEingabe(int spalte)
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r || m_zettelLeiste->anzahl() == 0)
        return;
    if (istPlatzierungsrunde(*r)) {
        if (m_abweichungGemeldet) { // berichtigt: Eingabe übernimmt aus jedem Feld
            const bool stimmt = zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId());
            m_zettel->setzeUeberallUebernehmen(stimmt);
            if (stimmt) {
                m_zettelStand->setText(tr("✓ Zettel stimmt · Eingabe übernimmt"));
                m_zettelStand->setVisible(true);
                return;
            }
        }
        if (spalte < 0)
            return;
        // Tanz voll und ein Platz doppelt: sofort hörbar, der Blick ist auf dem Papier.
        for (int s = 0; s < m_zettel->rowCount(); ++s)
            if (const auto *i = m_zettel->item(s, spalte); !i || i->text().isEmpty())
                return;
        const auto m = zettelmaengel(*t, *r, m_zettelLeiste->gewaehlteId());
        if (std::any_of(m.begin(), m.end(), [spalte](const Zettelmangel &x) { return x.tanz == spalte; }))
            QApplication::beep();
        return;
    }
    const QStringList wo = abweichungenText();
    if (spalte < 0 && (!m_abweichungGemeldet || m_gemeldet.isEmpty()) && !wo.isEmpty()) {
        QApplication::beep(); // fertig getippt, stimmt aber nicht: schon vor der Eingabetaste zu hören
        m_abweichungGemeldet = true; // berichtigt übernimmt Eingabe aus jedem Feld, wie nach der Eingabetaste
        m_gemeldet.clear();          // Strg+Eingabe und Eingabe am letzten Feld zeigen die Stelle trotzdem noch
    }
    if (spalte >= 0 && !m_abweichungGemeldet)
        return; // mitten im Tippen
    // Einmal gemeldet, bleibt die Meldung stehen, bis alle Tänze stimmen; dann übernimmt Eingabe aus jedem Feld.
    m_zettel->setzeUeberallUebernehmen(m_abweichungGemeldet && wo.isEmpty());
    for (const Kreuzabweichung &x : kreuzabweichungen(*t, *r, m_zettelLeiste->gewaehlteId()))
        if (auto *kopfzelle = m_zettel->horizontalHeaderItem(x.tanz))
            kopfzelle->setForeground(farbe(Farbrolle::Wartet));
    m_zettelStand->setText(wo.isEmpty() ? tr("✓ Kreuzzahl stimmt · Eingabe übernimmt") : QString());
    m_zettelStand->setVisible(wo.isEmpty());
    setzeZettelAbweichung(wo.isEmpty() ? QString()
                                       : tr("Zettel %1: %2 · %3Eingabe übernimmt trotzdem")
                                             .arg(m_zettelLeiste->gewaehlterName().section(QLatin1Char(' '), 0, 0), wo.join(QStringLiteral(" · ")), strgPlus()));
}

// Abweichung auf dem gerade getippten Zettel: steht in der Statuszeile, solange er nicht übernommen ist.
void AblaufSeite::setzeZettelAbweichung(const QString &text)
{
    if (std::exchange(m_zettelAbweichung, text) != text)
        aktualisiereStatus();
}

void AblaufSeite::fuelleZufaellig()
{
    Turnier *t = turnier();
    if (!t || !runde() || !istTestveranstaltung(*m_k.v) || t->ablauf.schritt != Ablaufschritt::Wertung)
        return;
    const int ri = t->ablauf.runde;
    if (fuelleRundeZufaellig(*t, ri, static_cast<unsigned>(m_startwerte())) == 0) {
        meldung(tr("Testmodus"), tr("In dieser Runde sind keine Wertungen mehr offen."));
        return;
    }
    // Steht im Turnierbericht: die Wertungen stammen nicht von Wertungsrichtern.
    vermerke(*t, jetzt(), "Testmodus", satz("%1: offene Wertungen zufällig ausgefüllt.", rundenName(*t, ri)));
    geaendert();
    aktualisiere();
    if (m_weiter->isEnabled())
        m_weiter->setFocus();
}

bool AblaufSeite::testWertung()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return false;
    const int ri = t->ablauf.runde;
    const Runde vorher = *r;
    // Bei Gleichstand am Schnitt ist manchmal keine Paarzahl zulässig: dann neu würfeln.
    for (int versuch = 0; versuch < 20; ++versuch) {
        *r = vorher;
        if (fuelleRundeZufaellig(*t, ri, static_cast<unsigned>(m_startwerte())) == 0)
            return true; // schon vollständig von Hand
        if (testrundeHatSchnitt(*t, ri, regelnDesTurniers(*m_k.v, *t)))
            break;
    }
    vermerke(*t, jetzt(), "Testmodus", satz("%1: offene Wertungen zufällig ausgefüllt.", rundenName(*t, ri)));
    geaendert();
    aktualisiere();
    return true;
}

void AblaufSeite::testSchnitt()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || weiterGesperrt(*m_k.v, *t, kontext()).empty())
        return;
    // Beste Einstufung zuerst, dann am nächsten an der Vorgabe; gewählt wird, was „Weiter“ freigibt.
    std::vector<Schnittoption> optionen = schnittanalyse(*t, t->ablauf.runde, regelnDesTurniers(*m_k.v, *t)).optionen;
    const int ziel = zielDerRunde(*r);
    std::stable_sort(optionen.begin(), optionen.end(), [ziel](const Schnittoption &a, const Schnittoption &b) {
        return std::pair(a.zulaessigkeit, std::abs(a.paare - ziel)) < std::pair(b.zulaessigkeit, std::abs(b.paare - ziel));
    });
    const int alterSchnitt = r->schnitt;
    const std::string alteBegruendung = r->schnittBegruendung;
    if (r->schnittBegruendung.empty())
        r->schnittBegruendung = "Testmodus: automatisch gewählt";
    bool frei = weiterGesperrt(*m_k.v, *t, kontext()).empty(); // gewählte Zahl behalten, nur die Begründung fehlte
    for (std::size_t i = 0; i < optionen.size() && !frei; ++i) {
        r->schnitt = optionen[i].paare;
        frei = weiterGesperrt(*m_k.v, *t, kontext()).empty();
    }
    if (!frei) {
        r->schnitt = alterSchnitt;
        r->schnittBegruendung = alteBegruendung;
        return;
    }
    geaendert();
    fuelleQualifikation();
    aktualisiereStatus();
}

bool AblaufSeite::testAjsFolgerunde()
{
    Turnier *t = turnier();
    if (!t || !runde())
        return false;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    AjsRundenDialog d(*m_k.v, *t, t->ablauf.runde, regeln, this, AjsDialogSeite::Ergebnis); // wird nicht angezeigt
    return d.legeFolgerundeAn(ajsTestziel(*t, t->ablauf.runde, regeln), 1) && uebernehmeAjs(d);
}

bool AblaufSeite::laufeBisEndrunde()
{
    if (!turnier() || !istTestveranstaltung(*m_k.v))
        return false;
    // Je Runde drei Schritte; die Grenze schützt nur vor einem Ablauf ohne Ende.
    for (int i = 0; i < 60; ++i) {
        Turnier *t = turnier();
        if (vorEndrundeFertig(*t))
            return true;
        const Runde *r = runde();
        bool weitergegangen = false;
        switch (t->ablauf.schritt) {
        case Ablaufschritt::Checkin:
            alleAnwesend();
            break;
        case Ablaufschritt::Rundenermittlung:
            if (r && (r->einzelvortrag || hatSolotaenze(*t, *r) || istDuellfinale(*r) || (istAuswahlrunde(*r) && !istAjsRunde(*r))) && !hatAuslosung(*r))
                lose(standardGruppenzahl(static_cast<int>(r->startnummern.size())));
            if (r && istAjsRunde(*r)) {
                // Toleranz wählt sonst die Chairperson: wie in der Runde davor, sonst eine mittlere der Fassung.
                AjsRunde &ajs = runde()->ajs;
                const int ri = t->ablauf.runde;
                if (ajs.toleranz == 0 && ri > 0)
                    ajs.toleranz = t->runden[static_cast<std::size_t>(ri - 1)].ajs.toleranz;
                if (ajs.toleranz == 0 && !ajs.regeln.toleranzen.empty())
                    ajs.toleranz = ajs.regeln.toleranzen[ajs.regeln.toleranzen.size() / 2];
                if (const auto maengel = pruefeAjsFestlegung(*t, *r); !maengel.empty()) {
                    meldung(tr("Testmodus"), tr("Angehalten: %1").arg(qs(maengel.front())));
                    return false;
                }
            }
            break;
        case Ablaufschritt::Wertung:
            testWertung();
            r = runde();
            if (r && istAjsRunde(*r) && istAuswahlrunde(*r) && weiterGesperrt(*m_k.v, *turnier(), kontext()).empty()) {
                weitergegangen = testAjsFolgerunde();
                if (!weitergegangen) { // „Weiter“ öffnete hier den AJS-Dialog mitten im Durchlauf
                    meldung(tr("Testmodus"), tr("Angehalten: Wegen Punktgleichheit an der Grenze ist die übliche Paarzahl nicht möglich. "
                                                "Bitte die nächste Runde von Hand anlegen."));
                    return false;
                }
            }
            break;
        case Ablaufschritt::Qualifikation:
            testSchnitt();
            break;
        default:
            break;
        }
        if (weitergegangen)
            continue;
        const std::string grund = weiterGesperrt(*m_k.v, *turnier(), kontext());
        if (!grund.empty()) {
            meldung(tr("Testmodus"), tr("Angehalten bei „%1“: %2")
                                         .arg(kernText(schrittName(turnier()->ablauf.schritt)), kernText(grund)));
            return false;
        }
        if (!weiter()) // abgelehnte Rückfrage; Meldungen kommen von dort
            return false;
    }
    return false;
}

void AblaufSeite::waehleWertungsrichter(int index)
{
    if (index < 0 || index >= m_zettelLeiste->anzahl())
        return;
    m_zettelLeiste->waehle(index); // füllt den Zettel neu
    m_zettelGeaendert = m_abweichungGemeldet = m_strgUebernimmt = m_tasteZuviel = m_bisEnde = false;
    beginneZettel();
}

void AblaufSeite::beginneZettel()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    // Endrunde: Ist die letzte Lücke gefüllt, übernimmt die Eingabetaste aus jedem Feld, auch auf einem zurückgeholten Zettel.
    m_abweichungGemeldet = t && r && istPlatzierungsrunde(*r) && !zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId());
    const bool vonVorn = papierfrage() == 0 && zettelVeraltet() && !zettelLeer();
    if (!m_zettel->setzeAnfang(t && r && !vonVorn && !zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId()))) {
        if (vonVorn) {
            m_zettelStand->setText(tr("Diesen Zettel bitte von vorn abtippen."));
            m_zettelStand->setVisible(true);
        }
        return;
    }
    if (m_zettel->voll()) {
        m_zettelStand->setText(tr("Zettel ausgefüllt · Eingabe übernimmt"));
        m_zettelStand->setVisible(true);
        return;
    }
    m_zettelAnfang = tr("Angefangener Zettel, weiter bei Nr. %1, %2")
                         .arg(r->startnummern[static_cast<size_t>(m_zettel->currentRow())])
                         .arg(anzeigeTanz(effektiveTaenze(*t, *r)[static_cast<size_t>(m_zettel->currentColumn())]));
    m_zettelStand->setText(m_zettelAnfang);
    m_zettelStand->setVisible(true);
}

void AblaufSeite::keyPressEvent(QKeyEvent *e)
{
    // Fokus auf „Weiter“ (alles erfasst): Bild auf/ab holt trotzdem die Zettel.
    if (papierTaste(e))
        return;
    const Turnier *t = turnier();
    if ((e->key() == Qt::Key_PageDown || e->key() == Qt::Key_PageUp) && t && t->ablauf.schritt == Ablaufschritt::Wertung
        && m_zettel->isVisible()) {
        blaettereWertungsrichter(e->key() == Qt::Key_PageDown ? 1 : -1);
        return;
    }
    Seite::keyPressEvent(e);
}

void AblaufSeite::blaettereWertungsrichter(int richtung)
{
    const int n = m_zettelLeiste->anzahl();
    if (n == 0)
        return;
    const int ziel = std::clamp(m_zettelLeiste->index() + richtung, 0, n - 1);
    if (ziel == m_zettelLeiste->index()) {
        QApplication::beep(); // Ende des Stapels: Zettel und Feld bleiben
        return;
    }
    waehleWertungsrichter(ziel);
}

void AblaufSeite::zettelFertigUndWeiter()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || m_zettelLeiste->anzahl() == 0 || !m_zettelFertig->isEnabled())
        return;
    if (m_nurAnsicht) {
        meldeNurAnsicht();
        return;
    }
    if (!istPlatzierungsrunde(*r)) {
        if (zettelLeer()) { // nie als abgegeben vermerken: der Zettel fehlt noch
            QApplication::beep();
            m_zettelStand->setText(tr("Noch kein Kreuz eingetragen"));
            m_zettelStand->setVisible(true);
            return;
        }
        if (!m_zettelFertig->isChecked() && papierfrage() > 0) { // offen ist, in welcher Zeile getippt wurde
            meldePapierfrage();
            return;
        }
        // Weicht die Kreuzzahl ab, meldet es der erste Druck; der zweite übernimmt wie abgegeben (F I 6.7.3).
        if ((!m_zettelFertig->isChecked() || m_zettelGeaendert) && !m_strgUebernimmt && !abweichungenText().isEmpty()) {
            meldeAbweichung();
            return;
        }
        if (!m_zettelFertig->isChecked())
            m_zettelFertig->setChecked(true); // vermerkt und füllt neu (wie der Haken)
        m_zettelGeaendert = false;
    } else if (!m_strgUebernimmt && !zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId())) {
        // Lücke oder doppelter Platz: der erste Druck zeigt die Stelle, der zweite legt den Zettel zurück.
        if (!springeZumOffenenFeld())
            zeigePlatzmangel();
        m_strgUebernimmt = m_abweichungGemeldet = true;
        int offen = 0; // nur zurücklegen, wenn ein anderer Zettel wartet
        for (int i = 0; i < m_zettelLeiste->anzahl(); ++i)
            offen += zettelErfasst(*t, *r, m_zettelLeiste->id(i)) ? 0 : 1;
        if (offen > 1)
            {
            const QString weg = tr("%1Eingabe legt den Zettel zurück").arg(strgPlus());
            m_zettelStand->setText(m_zettelStand->text().isEmpty() ? weg : m_zettelStand->text() + QStringLiteral(" · ") + weg);
            m_zettelStand->setVisible(true);
        }
        return;
    }
    // Nächster noch nicht erfasster Zettel, ab dem gewählten im Kreis.
    const int n = m_zettelLeiste->anzahl(), jetzt = m_zettelLeiste->index();
    for (int i = 1; i < n; ++i) {
        const int k = (jetzt + i) % n;
        if (!zettelErfasst(*t, *r, m_zettelLeiste->id(k))) {
            waehleWertungsrichter(k);
            return;
        }
    }
    if (springeZumOffenenFeld()) // der gewählte ist der letzte offene Zettel
        return;
    if (zeigePlatzmangel())
        return;
    // Alle erfasst: weiter mit dem Ablauf.
    m_zettelStand->setVisible(false); // dass alle erfasst sind, steht neben „Weiter“
    if (m_weiter->isEnabled()) {
        m_weiter->setFocus();
        m_schrittUhr.start();
    }
}

bool AblaufSeite::zeigePlatzmangel()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return false;
    const auto m = zettelmaengel(*t, *r, m_zettelLeiste->gewaehlteId());
    if (m.empty())
        return false;
    QApplication::beep();
    const int tanz = m.front().tanz; // was zu korrigieren ist, steht unter dem Zettel
    int zeile = m_zettel->verticalHeader()->logicalIndex(0);
    for (int v = 0; v < m_zettel->rowCount(); ++v) // zum ersten der doppelten Plätze
        if (const int z = m_zettel->verticalHeader()->logicalIndex(v); m_zettel->item(z, tanz) && m_zettel->item(z, tanz)->data(kDoppelterPlatz).toBool()) {
            zeile = z;
            break;
        }
    m_zettel->setCurrentCell(zeile, tanz);
    m_zettel->setFocus();
    m_abweichungGemeldet = true;
    return true;
}

bool AblaufSeite::springeZumOffenenFeld()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || !istPlatzierungsrunde(*r) || zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId()))
        return false;
    int offen = 0, zeile = -1, spalte = -1;
    for (int d = 0; d < m_zettel->columnCount(); ++d)
        for (int s = 0; s < m_zettel->rowCount(); ++s)
            if (const auto *i = m_zettel->item(s, d); i && i->text().isEmpty() && offen++ == 0) {
                zeile = s;
                spalte = d;
            }
    if (offen == 0)
        return false;
    QApplication::beep(); // der Blick ist auf dem Papier
    m_zettel->setCurrentCell(zeile, spalte);
    m_zettel->setFocus();
    m_abweichungGemeldet = true; // die Lücke gefüllt: Eingabe übernimmt aus jedem Feld
    m_zettelStand->setText(tr("Offene Felder: %1").arg(offen));
    m_zettelStand->setVisible(true);
    return true;
}

void AblaufSeite::zettelEnde()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (t && r && m_nurAnsicht) {
        meldeNurAnsicht();
        return;
    }
    if (!t || !r || springeZumOffenenFeld())
        return;
    if (zeigePlatzmangel())
        return;
    if (zettelLeer()) {
        zettelFertigUndWeiter(); // meldet den leeren Zettel
        return;
    }
    const bool erfasst = zettelErfasst(*t, *r, m_zettelLeiste->gewaehlteId());
    if (!erfasst && papierfrage() > 0) {
        meldePapierfrage();
        return;
    }
    if (erfasst && m_zettelGeaendert && !abweichungenText().isEmpty()) { // nachträglich geändert: wieder prüfen
        meldeAbweichung();
        return;
    }
    // Gerade vervollständigter Endrundenzettel: gleich zum nächsten offenen oder zu „Weiter“, nicht durch die fertigen blättern.
    if (erfasst && !(m_zettelGeaendert && istPlatzierungsrunde(*r)) && m_zettelLeiste->index() + 1 < m_zettelLeiste->anzahl()) {
        blaettereWertungsrichter(1);
        return;
    }
    if (erfasst) {
        zettelFertigUndWeiter(); // letzter Zettel: offenen suchen oder zu „Weiter“
        return;
    }
    if (abweichungenText().isEmpty())
        zettelFertigUndWeiter(); // Kreuzzahl stimmt in jedem Tanz: übernehmen, nächster Zettel
    else
        meldeAbweichung();
}

void AblaufSeite::ausfallDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const bool gewertet = t->ablauf.schritt > Ablaufschritt::Wertung;
    if (gewertet && istAjsRunde(*r)) {
        meldung(tr("Ausfall / Disqualifikation"),
                tr("Bei absoluter Wertung steht das im Fenster der Erfassung: mit „‹ Zurück“ zum Schritt „Wertungen erfassen“, "
                   "dort „Rückzug / Disqualifikation …“."));
        return;
    }
    QDialog d(this);
    d.setWindowTitle(tr("Ausfall / Disqualifikation"));
    auto *form = new QFormLayout(&d);
    auto *paar = new QComboBox(&d);
    for (int nr : r->startnummern) {
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        paar->addItem(QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString()), nr);
    }
    paar->setPlaceholderText(tr("bitte wählen"));
    paar->setCurrentIndex(-1); // nichts vorgewählt: ein schnelles OK trifft kein falsches Paar; die Startnummer lässt sich tippen
    auto *ab = new QComboBox(&d);
    for (const auto &x : effektiveTaenze(*t, *r))
        ab->addItem(anzeigeTanz(x));
    ab->setPlaceholderText(tr("bitte wählen"));
    ab->setCurrentIndex(-1);
    ab->addItem(tr("nach der Runde (nur Disqualifikation)")); // nur Disqualifikation: Die Wertungen bleiben gültig
    const int danach = ab->count() - 1;
    auto *art = new QComboBox(&d);
    art->addItems({tr("nicht angetreten"), tr("Aufgabe"), tr("Verletzung"), tr("Disqualifikation")});
    art->setPlaceholderText(tr("bitte wählen"));
    art->setCurrentIndex(-1);
    if (gewertet) { // nach der Wertung: in der Regel eine Disqualifikation
        ab->setCurrentIndex(danach);
        art->setCurrentIndex(static_cast<int>(Ausfallart::Disqualifikation));
    }
    auto *entsch = new QCheckBox(tr("entschuldigt"), &d);
    auto *grund = new QLineEdit(&d);
    form->addRow(starterText(*m_k.v, *t, tr("Paar")), paar);
    direktHinweis(form, d);
    form->addRow(tr("ab Tanz"), ab);
    form->addRow(tr("Art"), art);
    form->addRow(QString(), entsch);
    form->addRow(tr("Begründung"), grund);
    auto *flaeche = new QLabel(tr("Hat das Paar die Fläche nicht betreten, bitte „nicht angetreten“ wählen: Dann zählt es nicht zum Feld. "
                                  "Sonst bekommt es die schlechteste Wertung."), &d);
    flaeche->setWordWrap(true);
    form->addRow(flaeche);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    k->button(QDialogButtonBox::Ok)->setText(tr("Vermerken"));
    form->addRow(k);
    auto freigabe = [=] {
        k->button(QDialogButtonBox::Ok)->setEnabled(paar->currentIndex() >= 0 && art->currentIndex() >= 0 && ab->currentIndex() >= 0
                                                    && (ab->currentIndex() != danach || art->currentIndex() == static_cast<int>(Ausfallart::Disqualifikation)));
    };
    connect(paar, &QComboBox::currentIndexChanged, &d, freigabe);
    connect(ab, &QComboBox::currentIndexChanged, &d, freigabe);
    connect(art, &QComboBox::currentIndexChanged, &d, [=](int i) {
        if (i == static_cast<int>(Ausfallart::NichtAngetreten) && ab->currentIndex() < 0)
            ab->setCurrentIndex(0); // wer nicht antritt, fehlt vom ersten Tanz an
    });
    connect(art, &QComboBox::currentIndexChanged, &d, freigabe);
    freigabe();
    connect(k, &QDialogButtonBox::accepted, &d, [&] {
        if (art->currentIndex() == 3 && grund->text().trimmed().isEmpty()) {
            meldung(tr("Disqualifikation"), tr("Eine Disqualifikation braucht eine Begründung (Turnierbericht)."));
            return;
        }
        d.accept();
    });
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    const bool ja = fuehreAus(d);
    fokusErfassung();
    if (!ja)
        return;
    Rundenausfall a;
    a.startnummer = paar->currentData().toInt();
    a.abTanz = ab->currentIndex();
    a.art = static_cast<Ausfallart>(art->currentIndex());
    a.entschuldigt = entsch->isChecked();
    a.begruendung = grund->text().trimmed().toStdString();
    trageAusfallEin(a);
}

void AblaufSeite::nichtAngetretenDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || erfassungsart(*r) != Erfassungsart::Kreuze)
        return;
    const bool liegtVor = kreuzeLiegenVor(*r);
    const std::vector<int> verdacht = ohneJedesKreuz(*r);
    QDialog d(this);
    d.setObjectName(QStringLiteral("nichtAngetretenDialog"));
    d.setWindowTitle(tr("Nicht angetreten: %1").arg(anzeigeRunde(*m_k.v, *t, t->ablauf.runde)));
    d.resize(620, 560);
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(starterText(*m_k.v, *t, tr("Paare ankreuzen, die in dieser Runde nicht getanzt haben. Haben sie im ganzen Turnier nicht getanzt, "
                                                       "gehören sie nicht zum Starterfeld und bekommen keinen Platz.")), &d);
    text->setWordWrap(true);
    l->addWidget(text);
    auto *nummer = new QLineEdit(&d);
    nummer->setObjectName(QStringLiteral("nichtAngetretenNummer"));
    nummer->setPlaceholderText(tr("Startnummer, dann Eingabetaste"));
    nummer->setAccessibleName(tr("Startnummer"));
    l->addWidget(nummer);
    auto *nur = new QCheckBox(tr("nur ohne Kreuz zeigen (%1)").arg(verdacht.size()), &d);
    nur->setObjectName(QStringLiteral("nichtAngetretenFilter"));
    nur->setVisible(!verdacht.empty());
    l->addWidget(nur);
    auto *liste = new QTableWidget(static_cast<int>(r->startnummern.size()), 3, &d);
    liste->setObjectName(QStringLiteral("nichtAngetretenListe"));
    liste->setHorizontalHeaderLabels({tr("Nr."), starterText(*m_k.v, *t, tr("Paar")), tr("Stand")});
    liste->verticalHeader()->hide();
    liste->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
    liste->setSelectionBehavior(QAbstractItemView::SelectRows);
    std::vector<int> summen;
    {
        Runde roh = *r; // wie abgegeben, auch für schon ausgetragene Paare
        roh.ausfaelle.clear();
        summen = kreuzsummenDerRunde(roh);
    }
    for (int z = 0; z < liste->rowCount(); ++z) {
        const auto i = static_cast<std::size_t>(z);
        const int nr = r->startnummern[i];
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        const auto a = std::find_if(r->ausfaelle.begin(), r->ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
        const bool frei = nachtragAenderbar(*r, nr);
        const bool offen = r->eingabeart == Eingabeart::Kreuzsumme && (i >= r->kreuzsummen.size() || r->kreuzsummen[i] < 0);
        auto *n = fest(QString::number(nr));
        n->setFlags(frei ? Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable : Qt::ItemIsSelectable);
        n->setCheckState(a != r->ausfaelle.end() && a->art == Ausfallart::NichtAngetreten && a->abTanz <= 0 ? Qt::Checked : Qt::Unchecked);
        liste->setItem(z, 0, n);
        liste->setItem(z, 1, fest(s ? nameMitSperre(*s) : QString()));
        QString stand = !liegtVor || offen ? QString() : summen[i] == 0 ? tr("ohne Kreuz") : tr("%n Kreuz(e)", nullptr, summen[i]);
        if (a != r->ausfaelle.end())
            stand += (stand.isEmpty() ? QString() : QStringLiteral(", ")) + kernText(ausfallName(a->art));
        auto *st = fest(stand);
        if (!frei)
            st->setToolTip(tr("Dieser Vermerk lässt sich hier nicht ändern. Dazu „Sonderfall …“ in der Wertung benutzen."));
        liste->setItem(z, 2, st);
    }
    liste->resizeColumnToContents(0);
    liste->resizeColumnToContents(2);
    l->addWidget(liste, 1);
    const auto filtere = [&, liste, nur] {
        for (int z = 0; z < liste->rowCount(); ++z) {
            const bool da = std::find(verdacht.begin(), verdacht.end(), r->startnummern[static_cast<std::size_t>(z)]) != verdacht.end();
            liste->setRowHidden(z, nur->isChecked() && !da && liste->item(z, 0)->checkState() != Qt::Checked);
        }
    };
    connect(nur, &QCheckBox::toggled, &d, filtere);
    auto *entsch = new QCheckBox(tr("neu ausgetragene entschuldigt"), &d);
    l->addWidget(entsch);
    auto *stand = new QLabel(&d);
    stand->setObjectName(QStringLiteral("nichtAngetretenStand"));
    l->addWidget(stand);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    k->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    k->button(QDialogButtonBox::Ok)->setAutoDefault(false); // die Eingabetaste gehört dem Nummernfeld
    k->button(QDialogButtonBox::Ok)->setDefault(false);
    k->button(QDialogButtonBox::Cancel)->setAutoDefault(false);
    l->addWidget(k);
    const auto gewaehlt = [liste, r] {
        std::vector<int> n;
        for (int z = 0; z < liste->rowCount(); ++z)
            if (liste->item(z, 0)->checkState() == Qt::Checked)
                n.push_back(r->startnummern[static_cast<std::size_t>(z)]);
        return n;
    };
    const auto zeige = [=] { stand->setText(tr("%n nicht angetreten", nullptr, static_cast<int>(gewaehlt().size()))); };
    connect(liste, &QTableWidget::itemChanged, &d, zeige);
    connect(nummer, &QLineEdit::returnPressed, &d, [=] {
        const int nr = nummer->text().trimmed().toInt();
        const auto i = std::find(r->startnummern.begin(), r->startnummern.end(), nr);
        nummer->clear();
        if (i == r->startnummern.end() || !nachtragAenderbar(*r, nr)) {
            QApplication::beep();
            stand->setText(i == r->startnummern.end() ? tr("Nr. %1 steht nicht in dieser Runde.").arg(nr) : tr("Nr. %1 hat schon einen anderen Vermerk.").arg(nr));
            return;
        }
        const int z = static_cast<int>(i - r->startnummern.begin());
        auto *n = liste->item(z, 0);
        n->setCheckState(n->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
        liste->setRowHidden(z, false);
        liste->scrollToItem(n);
    });
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    nur->setChecked(!verdacht.empty() && t->ablauf.schritt == Ablaufschritt::Qualifikation);
    zeige();
    nummer->setFocus();
    const bool ja = fuehreAus(d);
    if (t->ablauf.schritt == Ablaufschritt::Wertung)
        fokusErfassung();
    if (!ja)
        return;
    const std::vector<int> nicht = gewaehlt();
    // Wer Kreuze hat, hat wohl doch getanzt: nachfragen, bevor sie wegfallen.
    QStringList mitKreuz;
    for (std::size_t i = 0; i < r->startnummern.size(); ++i) {
        const int nr = r->startnummern[i];
        const auto gilt = [nr](const Rundenausfall &x) { return x.startnummer == nr; };
        if (liegtVor && summen[i] > 0 && std::find(nicht.begin(), nicht.end(), nr) != nicht.end() && std::none_of(r->ausfaelle.begin(), r->ausfaelle.end(), gilt))
            mitKreuz << QString::number(nr);
    }
    if (!mitKreuz.isEmpty()
        && !frage(tr("Nicht angetreten"),
                  tr("Für Nr. %1 liegen Kreuze vor. Haben die Wertungsrichter sich vertan? Diese Kreuze zählen dann nicht mehr, und der Schnitt wird neu vorgeschlagen.")
                      .arg(mitKreuz.join(QStringLiteral(", "))),
                  tr("Trotzdem austragen")))
        return;
    std::string aus, zurueck;
    for (int nr : trageNichtAngetreteneNach(*t, t->ablauf.runde, nicht, entsch->isChecked())) {
        std::string &ziel = std::find(nicht.begin(), nicht.end(), nr) != nicht.end() ? aus : zurueck;
        ziel += (ziel.empty() ? "" : ", ") + std::to_string(nr);
    }
    if (aus.empty() && zurueck.empty())
        return;
    const std::string name = rundenName(*t, t->ablauf.runde);
    if (!aus.empty())
        vermerke(*t, jetzt(), "Ausfall", satz("%1: nicht angetreten, nach der Runde ausgetragen: Nr. %2.", name, aus));
    if (!zurueck.empty())
        vermerke(*t, jetzt(), "Ausfall", satz("%1: „nicht angetreten“ zurückgenommen: Nr. %2.", name, zurueck));
    wertungGeaendert();
    geaendert();
    fuelleSchritt();
    fuelleUnterlagen();
    aktualisiereStatus();
}

// Ein Wertungsrichter hat ein Paar angekreuzt, das nicht getanzt hat: Die Chairperson lässt ihn ein anderes nennen.
void AblaufSeite::kreuzeUmsetzenDialog()
{
    if (!turnier() || !runde() || m_nurAnsicht || !chairFreigabe(this, *m_k.v, *turnier()))
        return;
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return;
    const int turnierId = t->id, ri = t->ablauf.runde;
    const auto &taenze = effektiveTaenze(*t, *r);
    const auto &ids = effektiveWertungsrichter(*t, *r);
    QDialog d(this);
    d.setObjectName(QStringLiteral("kreuzeUmsetzenDialog"));
    d.setWindowTitle(tr("Kreuze umsetzen: %1").arg(anzeigeRunde(*m_k.v, *t, ri)));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(tr("Diese Kreuze stehen bei Paaren, die nicht getanzt haben, und zählen nicht. Die Chairperson fragt den Wertungsrichter, welches "
                               "Paar das Kreuz stattdessen bekommt. Die Änderung steht im Turnierbericht."), &d);
    text->setWordWrap(true);
    l->addWidget(text);
    struct Zeile {
        int wrId, tanz, von;
        QComboBox *wahl;
    };
    std::vector<Zeile> zeilen;
    auto *innen = new QWidget;
    auto *form = new QFormLayout(innen);
    for (std::size_t j = 0; j < ids.size(); ++j) {
        const Wertungsrichter *w = findeWertungsrichter(*m_k.v, ids[j]);
        const QString kennung = qs(w && !w->kennung.empty() ? w->kennung : wrKennung(static_cast<int>(j)));
        for (const Ausfallkreuz &x : umsetzbareKreuze(*t, *r, ids[j])) {
            const int von = r->startnummern[static_cast<std::size_t>(x.starter)];
            auto *wahl = new QComboBox(innen);
            wahl->setObjectName(QStringLiteral("umsetzen_%1_%2_%3").arg(kennung).arg(x.tanz).arg(von));
            wahl->addItem(tr("bleibt stehen, zählt nicht"), 0);
            for (int nr : kreuzempfaenger(*t, *r, ids[j], x.tanz))
                wahl->addItem(tr("Nr. %1").arg(nr), nr);
            form->addRow(tr("%1, %2: statt Nr. %3").arg(kennung, anzeigeTanz(taenze[static_cast<std::size_t>(x.tanz)])).arg(von), wahl);
            zeilen.push_back({ids[j], x.tanz, von, wahl});
        }
    }
    auto *rolle = new QScrollArea(&d);
    rolle->setWidgetResizable(true);
    rolle->setFrameShape(QFrame::NoFrame);
    rolle->setWidget(innen);
    l->addWidget(rolle, 1);
    auto *unten = new QFormLayout;
    auto *von = new QLineEdit(&d);
    von->setObjectName(QStringLiteral("umsetzenVon"));
    von->setPlaceholderText(tr("Name der Chairperson"));
    if (const Funktionaer *cp = t->rollen.chairmanId ? findeFunktionaer(*m_k.v, t->rollen.chairmanId) : nullptr)
        von->setText(qs(cp->name));
    unten->addRow(tr("Angeordnet von"), von);
    l->addLayout(unten);
    auto *hinweis = new QLabel(tr("Das Chairperson's Handbook (3.6, Stand 2023) sieht nach der Abgabe keine Änderung mehr vor, auch nicht in diesem Fall. "
                                  "Die Chairperson entscheidet."), &d);
    hinweis->setObjectName(QStringLiteral("umsetzenHinweis"));
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    auto *doppelt = new QLabel(tr("⚠ Ein Wertungsrichter kann einem Paar je Tanz nur ein Kreuz geben."), &d);
    doppelt->setWordWrap(true);
    setzeTextrolle(doppelt, Farbrolle::Fehler);
    l->addWidget(doppelt);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    b->button(QDialogButtonBox::Ok)->setText(tr("Umsetzen"));
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(b);
    const auto pruefe = [&zeilen, von, doppelt, b] {
        std::set<std::tuple<int, int, int>> ziele;
        int gewaehlt = 0;
        for (const Zeile &z : zeilen)
            if (const int nach = z.wahl->currentData().toInt()) {
                ++gewaehlt;
                ziele.insert({z.wrId, z.tanz, nach});
            }
        const bool zweimal = static_cast<int>(ziele.size()) < gewaehlt;
        doppelt->setVisible(zweimal);
        b->button(QDialogButtonBox::Ok)->setEnabled(gewaehlt > 0 && !zweimal && !von->text().trimmed().isEmpty());
    };
    for (const Zeile &z : zeilen)
        connect(z.wahl, &QComboBox::currentIndexChanged, &d, pruefe);
    connect(von, &QLineEdit::textChanged, &d, pruefe);
    pruefe();
    d.resize(520, std::min(620, 300 + 36 * static_cast<int>(zeilen.size())));
    if (!fuehreAus(d))
        return;
    std::map<int, std::vector<Kreuztausch>> jeWr;
    for (const Zeile &z : zeilen)
        if (const int nach = z.wahl->currentData().toInt())
            jeWr[z.wrId].push_back({z.tanz, z.von, nach});
    Turnier *jetzig = turnier(); // während des Dialogs kann das Netz den Stand ersetzt haben
    if (!jetzig || jetzig->id != turnierId || jetzig->ablauf.runde != ri)
        return;
    Turnier probe = *jetzig; // alle Zettel oder keiner
    for (const auto &[id, tausch] : jeWr)
        if (const std::string grund = setzeKreuzeUm(*m_k.v, probe, ri, id, tausch, von->text().trimmed().toStdString(), jetzt()); !grund.empty()) {
            meldung(tr("Kreuze umsetzen"), kernText(grund));
            return;
        }
    *jetzig = std::move(probe);
    if (m_k.server) // sonst fehlte im Protokoll der digitalen Wertung der Anlass
        m_k.server->digi().pruefeHandaenderungen(*m_k.v, qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")), false,
                                                 QSATZ("Kreuz für ein Paar, das nicht getanzt hat, umgesetzt; angeordnet von %1").arg(von->text().trimmed()));
    geaendert();
    fuelleSchritt();
    fuelleUnterlagen();
    aktualisiereStatus();
}

void AblaufSeite::trageAusfallEin(const Rundenausfall &a)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    // Ein vorhandener Vermerk (vor allem eine Disqualifikation) verschwindet nie stillschweigend.
    const auto alt = std::find_if(r->ausfaelle.begin(), r->ausfaelle.end(), [&](const Rundenausfall &x) { return x.startnummer == a.startnummer; });
    if (alt != r->ausfaelle.end()) {
        if (alt->abTanz == a.abTanz && alt->art == a.art && alt->entschuldigt == a.entschuldigt && alt->begruendung == a.begruendung)
            return;
        const auto &taenze = effektiveTaenze(*t, *r);
        const auto text = [&](const Rundenausfall &x) {
            const auto d = static_cast<std::size_t>(std::max(0, x.abTanz));
            return (d < taenze.size() ? satz("%1 ab %2", ausfallName(x.art), taenze[d]) : satz("%1 nach der Runde", ausfallName(x.art))) + (x.entschuldigt ? ", " + satz("entschuldigt") : std::string())
                   + (x.begruendung.empty() ? "" : " (" + x.begruendung + ")");
        };
        if (!frage(tr("Vermerk ersetzen"), tr("Für Nr. %1 ist schon vermerkt: %2.\n\nDurch „%3“ ersetzen? Das wird im Turnierbericht vermerkt.")
                                               .arg(a.startnummer).arg(kernText(text(*alt)), kernText(text(a))),
                   tr("Ersetzen")))
            return;
        vermerke(*t, jetzt(), "Ausfall", satz("%1, Nr. %2: Vermerk „%3“ ersetzt durch „%4“.", rundenName(*t, t->ablauf.runde), a.startnummer, text(*alt), text(a)));
    }
    wertungGeaendert();
    r->ausfaelle.erase(std::remove_if(r->ausfaelle.begin(), r->ausfaelle.end(),
                                      [&](const Rundenausfall &x) { return x.startnummer == a.startnummer; }),
                       r->ausfaelle.end());
    r->ausfaelle.push_back(a);
    geaendert();
    fuelleWertung();
    if (t->ablauf.schritt > Ablaufschritt::Wertung)
        fuelleSchritt();
    if (istPlatzierungsrunde(*r)) // wer nicht mehr tanzt, bekommt keinen Platz: weiter zum nächsten Feld
        maskeOffen() ? m_maske->tabelle()->verlasseGesperrtes() : m_zettel->verlasseAusfall();
    aktualisiereStatus();
}

bool AblaufSeite::schrittkontrolleFreigegeben() const
{
    const Turnier *t = const_cast<AblaufSeite *>(this)->turnier();
    if (!t || t->runden.empty() || verbandDesTurniers(*t) != Verband::DTV) // Regel der TSO (F I 10)
        return false;
    const Runde &erste = t->runden.front();
    return schrittkontrolleMoeglich(static_cast<int>(erste.startnummern.size()), istGeneralLook(erste));
}

void AblaufSeite::trageSchrittvermerkEin(int startnummer, bool disqualifikation)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    setzeSchrittvermerk(*r, startnummer, disqualifikation);
    wertungGeaendert();
    const std::string stelle = mitFundstellen("TSO F I 10", starterbezeichnung(*t, regelnDesTurniers(*m_k.v, *t)).fundstellenErsatz);
    vermerke(*t, jetzt(), "Kontrollkommission",
             disqualifikation ? satz("Nr. %1: Disqualifikation wegen Schrittbegrenzung (%2)", startnummer, stelle)
                              : satz("Nr. %1: Verwarnung wegen Schrittbegrenzung (%2)", startnummer, stelle));
    geaendert();
    fuelleWertung();
    aktualisiereStatus();
}

bool AblaufSeite::vermerkeSchrittbegrenzung(int startnummer, bool disqualifikation)
{
    const Turnier *t = turnier();
    if (!t || !runde())
        return false;
    if (const std::string wo = disqualifikation ? std::string() : schrittverwarnungVorhanden(*m_k.v, *t, startnummer, t->ablauf.runde); !wo.empty()) {
        if (!frage(tr("Zweite Verwarnung"),
                   tr("Nr. %1 ist in dieser Turnierart schon wegen Schrittbegrenzung verwarnt (%2).\n\nEine weitere Verwarnung führt zur "
                      "Disqualifikation wegen Schrittbegrenzung. Jetzt disqualifizieren?")
                       .arg(startnummer)
                       .arg(kernText(wo)),
                   tr("Disqualifizieren")))
            return false;
        disqualifikation = true;
    }
    trageSchrittvermerkEin(startnummer, disqualifikation);
    return true;
}

void AblaufSeite::entferneSchrittvermerkFuer(int startnummer)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    entferneSchrittvermerk(*r, startnummer);
    wertungGeaendert();
    vermerke(*t, jetzt(), "Kontrollkommission",
             satz("Nr. %1: Vermerk wegen Schrittbegrenzung zurückgenommen", startnummer));
    geaendert();
    fuelleWertung();
    aktualisiereStatus();
}

void AblaufSeite::schrittDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Schrittbegrenzung"));
    auto *form = new QFormLayout(&d);
    auto *paar = new QComboBox(&d);
    for (int nr : r->startnummern) {
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        QString text = QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString());
        if (!schrittverwarnungVorhanden(*m_k.v, *t, nr).empty())
            text += QStringLiteral(" – ") + tr("schon verwarnt");
        paar->addItem(text, nr);
    }
    paar->setPlaceholderText(tr("bitte wählen"));
    paar->setCurrentIndex(-1);
    auto *art = new QComboBox(&d);
    art->setPlaceholderText(tr("bitte wählen"));
    {
        const Regelwerk &fa = regelnDesTurniers(*m_k.v, *t);
        art->addItems({tr("Verwarnung wegen Schrittbegrenzung (%1)").arg(qs(fundstelle(fa, Fundstelle::VerwarnungSchrittbegrenzung))),
                       tr("Disqualifikation wegen Schrittbegrenzung (%1)").arg(qs(fundstelle(fa, Fundstelle::DisqualifikationSchritt)))});
    }
    art->setCurrentIndex(-1);
    form->addRow(starterText(*m_k.v, *t, tr("Paar")), paar);
    form->addRow(tr("Vermerk"), art);
    auto *hinweis = new QLabel(starterAbweichend(*m_k.v, *t)
                                   ? tr("Ein vorhandener Vermerk zu dieser Startnummer in dieser Runde wird ersetzt. "
                                        "Das Protokoll der Kontrollkommission dem Turnierbericht beilegen.")
                                   : tr("Ein vorhandener Vermerk des Paares in dieser Runde wird ersetzt. "
                                        "Das Protokoll der Kontrollkommission dem Turnierbericht beilegen."),
                               &d);
    hinweis->setWordWrap(true);
    form->addRow(hinweis);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    k->button(QDialogButtonBox::Ok)->setText(tr("Vermerken"));
    form->addRow(k);
    auto freigabe = [=] { k->button(QDialogButtonBox::Ok)->setEnabled(paar->currentIndex() >= 0 && art->currentIndex() >= 0); };
    connect(paar, &QComboBox::currentIndexChanged, &d, freigabe);
    connect(art, &QComboBox::currentIndexChanged, &d, freigabe);
    freigabe();
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    const bool ja = fuehreAus(d);
    fokusErfassung();
    if (!ja)
        return;
    const int nr = paar->currentData().toInt();
    const bool dq = art->currentIndex() == 1;
    for (const Schrittvermerk &x : r->schrittvermerke)
        if (x.startnummer == nr) {
            if (x.disqualifikation == dq)
                return; // steht schon da
            if (!frage(tr("Vermerk ersetzen"), tr("Für Nr. %1 ist schon vermerkt: %2.\n\nDurch „%3“ ersetzen? Das wird im Turnierbericht vermerkt.")
                                                   .arg(nr).arg(x.disqualifikation ? tr("Disqualifikation") : tr("Verwarnung"), dq ? tr("Disqualifikation") : tr("Verwarnung")),
                       tr("Ersetzen")))
                return;
            break;
        }
    vermerkeSchrittbegrenzung(nr, dq);
}

// TAF H.9: Der Wertungsrichter meldet einen Verstoß, der Supervisor verwarnt; die Wertung bleibt unberührt.
void AblaufSeite::verwarnungDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    const auto frueher = [this, t](int nr) {
        QStringList l;
        for (int i = 0; i < static_cast<int>(t->runden.size()); ++i)
            for (const Verwarnung &x : t->runden[static_cast<std::size_t>(i)].verwarnungen)
                if (x.startnummer == nr)
                    l << QStringLiteral("%1: %2").arg(anzeigeRunde(*m_k.v, *t, i), qs(x.grund));
        return l;
    };
    QDialog d(this);
    d.setWindowTitle(tr("Verwarnung"));
    auto *form = new QFormLayout(&d);
    auto *wer = new QComboBox(&d);
    for (int nr : r->startnummern) {
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        wer->addItem(QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString()) + (frueher(nr).isEmpty() ? QString() : QStringLiteral(" – ") + tr("schon verwarnt")), nr);
    }
    wer->setPlaceholderText(tr("bitte wählen"));
    wer->setCurrentIndex(-1);
    auto *grund = new QLineEdit(&d);
    grund->setPlaceholderText(tr("z. B. Hebefigur"));
    form->addRow(starterText(*m_k.v, *t, tr("Paar")), wer);
    form->addRow(tr("Verstoß"), grund);
    auto *hinweis = new QLabel(&d);
    hinweis->setWordWrap(true);
    hinweis->setMinimumWidth(380);
    form->addRow(hinweis);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    k->button(QDialogButtonBox::Ok)->setText(tr("Vermerken"));
    form->addRow(k);
    const auto zeige = [&] {
        const QStringList l = wer->currentIndex() >= 0 ? frueher(wer->currentData().toInt()) : QStringList();
        hinweis->setText(l.isEmpty() ? tr("Die Verwarnung steht im Turnierbericht und ändert die Wertung nicht. Der Supervisor gibt sie an Trainer oder Betreuer weiter.")
                                     : tr("Schon verwarnt (%1). Beim zweiten Verstoß folgt die Disqualifikation: Sonderfall „Ausfall / Disqualifikation …“.").arg(l.join(QStringLiteral("; "))));
        k->button(QDialogButtonBox::Ok)->setEnabled(wer->currentIndex() >= 0 && !grund->text().trimmed().isEmpty());
    };
    connect(wer, &QComboBox::currentIndexChanged, &d, zeige);
    connect(grund, &QLineEdit::textChanged, &d, zeige);
    zeige();
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    const bool ja = fuehreAus(d);
    fokusErfassung();
    if (!ja)
        return;
    const Verwarnung x{wer->currentData().toInt(), grund->text().trimmed().toStdString()};
    r->verwarnungen.push_back(x);
    vermerke(*t, jetzt(), "Turnierleitung", satz("Nr. %1: Verwarnung (%2)", x.startnummer, x.grund));
    geaendert();
    fuelleWertung();
    aktualisiereStatus();
}

void AblaufSeite::trageTrickvermerkEin(int ri, int startnummer, bool disqualifikation)
{
    Turnier *t = turnier();
    if (!t || (ri != kTrickProbe && ri >= static_cast<int>(t->runden.size())))
        return;
    disqualifikation = disqualifikation && ri != kTrickProbe;
    setzeTrickvermerk(*t, ri, startnummer, disqualifikation);
    vermerke(*t, jetzt(), "Turnierleitung",
             disqualifikation ? satz("%1, Nr. %2: Disqualifikation wegen Trickbegrenzung (TSO G I 8.3.1)", trickOrt(*t, ri), startnummer)
                              : satz("%1, Nr. %2: Verwarnung wegen Trickbegrenzung (TSO G I 8.3.1)", trickOrt(*t, ri), startnummer));
    trickGeaendert(ri);
}

void AblaufSeite::entferneTrickvermerkFuer(int ri, int startnummer)
{
    Turnier *t = turnier();
    if (!t)
        return;
    entferneTrickvermerk(*t, ri, startnummer);
    vermerke(*t, jetzt(), "Turnierleitung", satz("%1, Nr. %2: Vermerk wegen Trickbegrenzung zurückgenommen", trickOrt(*t, ri), startnummer));
    trickGeaendert(ri);
}

void AblaufSeite::trickGeaendert(int ri)
{
    if (ri != kTrickProbe)
        wertungGeaendert();
    geaendert();
    if (turnier()->ablauf.schritt == Ablaufschritt::Wertung)
        fuelleWertung();
    aktualisiereStatus();
}

void AblaufSeite::trickDialog()
{
    Turnier *t = turnier();
    const Trickregel *regel = t ? trickregel(*t, regelnDesTurniers(*m_k.v, *t)) : nullptr;
    if (!regel)
        return;
    const int ri = t->ablauf.schritt == Ablaufschritt::Wertung && runde() ? t->ablauf.runde : kTrickProbe;
    QDialog d(this);
    d.setWindowTitle(tr("Trickbegrenzung"));
    auto *form = new QFormLayout(&d);
    auto *wo = new QComboBox(&d);
    if (ri != kTrickProbe)
        wo->addItem(kernText(trickOrt(*t, ri)), ri);
    wo->addItem(tr("Probe"), kTrickProbe);
    auto *team = new QComboBox(&d);
    team->setPlaceholderText(tr("bitte wählen"));
    auto *art = new QComboBox(&d);
    art->addItems({tr("Verwarnung durch die Turnierleitung"), tr("Disqualifikation")});
    form->addRow(tr("Festgestellt in"), wo);
    form->addRow(tr("Formation"), team);
    form->addRow(tr("Vermerk"), art);
    auto *vorschlag = new QLabel(&d);
    vorschlag->setWordWrap(true);
    vorschlag->setMinimumWidth(380);
    form->addRow(vorschlag);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    k->button(QDialogButtonBox::Ok)->setText(tr("Vermerken"));
    auto *zurueck = k->addButton(tr("Vermerk zurücknehmen"), QDialogButtonBox::ActionRole);
    form->addRow(k);
    const auto ort = [wo] { return wo->currentData().toInt(); };
    const auto vorhanden = [&](int nr) -> std::optional<bool> { // Vermerk an der gewählten Stelle
        for (const Trickverstoss &x : trickverstoesse(*t, nr))
            if (x.runde == ort())
                return x.disqualifikation;
        return std::nullopt;
    };
    const auto zeige = [&] {
        const bool probe = ort() == kTrickProbe, gewaehlt = team->currentIndex() >= 0;
        const int nr = team->currentData().toInt();
        const auto da = gewaehlt ? vorhanden(nr) : std::nullopt;
        const bool dq = gewaehlt && trickDisqualifikationVorgesehen(*t, ort(), nr);
        QString text;
        if (gewaehlt && dq && istPlatzierungsrunde(t->runden[static_cast<std::size_t>(ort())]))
            text = tr("Verstoß in einer Platzierungsrunde: Disqualifikation (%1).").arg(qs(regel->fundstelle));
        else if (gewaehlt && dq)
            text = tr("Schon verwarnt (%1). Zweiter Verstoß im selben Turnier: Disqualifikation (%2).")
                       .arg(kernText(trickOrt(*t, trickverstoesse(*t, nr).front().runde)), qs(regel->fundstelle));
        else if (gewaehlt)
            text = tr("Erster Verstoß in diesem Turnier: Verwarnung (%1).").arg(qs(regel->fundstelle));
        if (da)
            text += QLatin1Char('\n') + (*da ? tr("Hier ist schon eine Disqualifikation vermerkt.") : tr("Hier ist schon eine Verwarnung vermerkt."));
        vorschlag->setText(text);
        art->setEnabled(!probe);
        k->button(QDialogButtonBox::Ok)->setEnabled(gewaehlt && (!da || *da != (art->currentIndex() == 1)));
        zurueck->setVisible(da.has_value());
    };
    const auto waehle = [&] { // Vorschlag nach der Regel; die Turnierleitung kann abweichen
        art->setCurrentIndex(team->currentIndex() >= 0 && trickDisqualifikationVorgesehen(*t, ort(), team->currentData().toInt()) ? 1 : 0);
        zeige();
    };
    const auto fuelle = [&] {
        const QSignalBlocker still(team);
        team->clear();
        std::vector<int> nummern;
        if (ort() == kTrickProbe) {
            for (const Meldung &m : t->meldungen)
                if (m.status != Meldestatus::Abgemeldet)
                    nummern.push_back(m.startnummer);
            std::sort(nummern.begin(), nummern.end());
        } else {
            nummern = t->runden[static_cast<std::size_t>(ort())].startnummern;
        }
        for (int nr : nummern) {
            const Starter *s = starterMitNummer(*m_k.v, *t, nr);
            QString text = QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString());
            const auto bisher = trickverstoesse(*t, nr);
            if (std::any_of(bisher.begin(), bisher.end(), [](const Trickverstoss &x) { return !x.disqualifikation; }))
                text += QStringLiteral(" – ") + tr("schon verwarnt");
            team->addItem(text, nr);
        }
        team->setCurrentIndex(-1);
        waehle();
    };
    connect(wo, &QComboBox::currentIndexChanged, &d, fuelle);
    connect(team, &QComboBox::currentIndexChanged, &d, waehle);
    connect(art, &QComboBox::currentIndexChanged, &d, zeige);
    bool weg = false;
    connect(zurueck, &QPushButton::clicked, &d, [&] { weg = true; d.accept(); });
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    fuelle();
    const bool ja = fuehreAus(d);
    if (t->ablauf.schritt == Ablaufschritt::Wertung)
        fokusErfassung();
    if (!ja || team->currentIndex() < 0)
        return;
    const int nr = team->currentData().toInt();
    if (weg)
        entferneTrickvermerkFuer(ort(), nr);
    else
        trageTrickvermerkEin(ort(), nr, art->currentIndex() == 1);
}

void AblaufSeite::beschlussDialog()
{
    Turnier *t = turnier();
    if (!t)
        return;
    const QString titel = tr("Aufstieg durch Beschluss");
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const Beschlussrahmen rahmen = beschlussrahmen(*m_k.v, *t);
    bool schonErfasst = false;
    for (const Meldung &m : t->meldungen)
        schonErfasst |= m.beschluss.erfasst;
    if (!rahmen.erlaubt && !schonErfasst) {
        meldung(titel, regelsatz(rahmen.text));
        return;
    }
    switch (beschlusssperre(*t)) {
    case Beschlusssperre::Abgeschlossen:
        meldung(titel, tr("Das Turnier ist abgeschlossen. Änderungen nur über „Korrektur: Turnier wieder öffnen …“ "
                          "(mit Vermerk)."));
        return;
    case Beschlusssperre::EsvDateiErstellt:
        if (frage(titel, tr("Die ESV-Ergebnisdatei ist schon gespeichert.\n\nWurde sie bereits in die ESV hochgeladen?"))) {
            meldung(titel, rahmen.ersatzbestaetigung.empty()
                               ? tr("Nach der Übermittlung ändert das Programm keine Aufstiege durch Beschluss mehr.")
                               : tr("Nach der Übermittlung ändert das Programm keine Aufstiege durch Beschluss mehr. Fehlt "
                                    "ein verkündeter Aufstieg im übermittelten Ergebnis, gilt ersatzweise die Bestätigung "
                                    "durch den LTV (%1).")
                                     .arg(qs(rahmen.ersatzbestaetigung)));
            return;
        }
        break;
    case Beschlusssperre::Frei: break;
    }
    const Gesamtergebnis g = gesamtergebnisImTurnier(*t, regeln);
    const Beschlussangaben angaben = beschlussangaben(*m_k.v, *t); // Equality-Paare (TSO Anhang 8), Landesverbände (AdB7)
    std::vector<int> nummern = beschlussKandidaten(*t, regeln, g, angaben);
    for (const Meldung &m : t->meldungen) // erfasst, aber nicht mehr zulässig: zur Rücknahme anbieten
        if (m.beschluss.erfasst && std::find(nummern.begin(), nummern.end(), m.startnummer) == nummern.end())
            nummern.push_back(m.startnummer);
    if (nummern.empty()) {
        meldung(titel, regelsatz(rahmen.text) + QStringLiteral("\n\n")
                           + (starterAbweichend(*m_k.v, *t)
                                  ? starterText(*m_k.v, *t, tr("Zurzeit kann für keine Paare ein Aufstieg durch Beschluss "
                                                               "erfasst werden (das Ergebnis der Endrunde steht noch nicht fest)."))
                                  : tr("Zurzeit kann für kein Paar ein Aufstieg durch Beschluss erfasst werden "
                                       "(das Ergebnis der Endrunde steht noch nicht fest).")));
        return;
    }
    QDialog d(this);
    d.setWindowTitle(titel);
    auto *l = new QVBoxLayout(&d);
    auto *info = new QLabel(regelsatz(rahmen.text) + QStringLiteral("\n")
                                + tr("Leertaste kreuzt den gewählten Eintrag an oder ab, Eingabe übernimmt.")
                                + (rahmen.ersatzbestaetigung.empty()
                                       ? QString()
                                       : tr(" Wirksam mit der Verkündung; die Eintragung beaufsichtigt der Beisitzer "
                                            "(TSO D 5.5.6).")),
                            &d);
    if (!angaben.ltv.empty())
        info->setText(info->text() + QLatin1Char('\n') + tr("Gemeinsame Landesmeisterschaft: Es zählt der Platz im eigenen Landesverband."));
    info->setWordWrap(true);
    l->addWidget(info);
    auto *liste = new QListWidget(&d);
    liste->setAccessibleName(starterText(*m_k.v, *t, tr("Paare, für die ein Aufstieg durch Beschluss erfasst werden kann")));
    for (int nr : nummern) {
        QString platz;
        for (const Ergebniszeile &z : g.zeilen)
            if (z.startnummer == nr)
                platz = qs(platzText(z.platz));
        if (!platz.isEmpty() && !angaben.ltv.empty() && !angaben.ltv.at(nr).empty())
            platz = tr("%1 (im Landesverband %2: %3)").arg(platz, qs(angaben.ltv.at(nr)), qs(platzText(beschlussplatz(g, nr, angaben))));
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        bool erfasst = false;
        for (const Meldung &m : t->meldungen)
            erfasst |= m.startnummer == nr && m.beschluss.erfasst;
        QString text = tr("Platz %1   Nr. %2   %3").arg(platz).arg(nr).arg(s ? paarName(*s) : QString());
        const std::string grund = beschlussUnzulaessig(*t, regeln, g, nr, angaben);
        if (!grund.empty())
            text += tr("   – nicht mehr zulässig: %1").arg(regelsatz(grund));
        auto *i = new QListWidgetItem(text, liste);
        i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        i->setCheckState(erfasst ? Qt::Checked : Qt::Unchecked);
        i->setData(Qt::UserRole, nr);
    }
    liste->setCurrentRow(0);
    l->addWidget(liste, 1);
    auto *form = new QFormLayout;
    auto *bemerkung = new QLineEdit(&d);
    bemerkung->setPlaceholderText(tr("optional, z. B. Beschluss des LTV vom …"));
    form->addRow(starterText(*m_k.v, *t, tr("&Bemerkung (für neu angekreuzte Paare)")), bemerkung);
    l->addLayout(form);
    if (rahmen.pflicht) {
        auto *pflicht = new QLabel(tr("Pflicht: Die Plätze 1 bis 3 müssen aufsteigen (%1).").arg(qs(rahmen.fundstelle)), &d);
        pflicht->setObjectName(QStringLiteral("hinweis"));
        pflicht->setWordWrap(true);
        l->addWidget(pflicht);
    }
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    liste->setFocus();
    if (d.exec() != QDialog::Accepted)
        return;
    QStringList fehler;
    bool geaendertJa = false;
    // Geteilter Platz über Platz 3 hinaus: Die TSO sagt nicht, ob beide aufsteigen (AdB1).
    const std::vector<int> geteilt = beschlussGeteilterGrenzplatz(*t, regeln, g, angaben);
    bool geteilteUebernehmen = true;
    {
        QStringList alle, gewaehlt;
        bool neu = false;
        for (int r = 0; r < liste->count(); ++r) {
            const QListWidgetItem *i = liste->item(r);
            const int nr = i->data(Qt::UserRole).toInt();
            if (std::find(geteilt.begin(), geteilt.end(), nr) == geteilt.end())
                continue;
            alle << QString::number(nr);
            const bool soll = i->checkState() == Qt::Checked;
            if (soll)
                gewaehlt << QString::number(nr);
            for (const Meldung &m : t->meldungen)
                neu |= m.startnummer == nr && m.beschluss.erfasst != soll;
        }
        if (neu) {
            const QString frageText = tr("Nr. %1 teilen einen Platz über Platz %2 hinaus. Ob sie alle aufsteigen, regelt die TSO nicht.")
                                          .arg(alle.join(QStringLiteral(", "))).arg(rahmen.bisPlatz)
                                      + QLatin1Char(' ')
                                      + (rahmen.pflicht ? tr("Beim Deutschland-Cup sollten alle aufsteigen.") : tr("Darüber entscheidet der LTV."))
                                      + QStringLiteral("\n\n")
                                      + (gewaehlt.isEmpty() ? tr("Angekreuzt ist davon niemand. So übernehmen?")
                                                            : tr("Angekreuzt sind davon: Nr. %1. So übernehmen?").arg(gewaehlt.join(QStringLiteral(", "))));
            geteilteUebernehmen = frage(titel, frageText, tr("Übernehmen"));
            t = turnier(); // ein Netzstand kann das Turnier neu angelegt haben
            if (!t)
                return;
        }
    }
    for (int r = 0; r < liste->count(); ++r) {
        const QListWidgetItem *i = liste->item(r);
        const int nr = i->data(Qt::UserRole).toInt();
        if (!geteilteUebernehmen && std::find(geteilt.begin(), geteilt.end(), nr) != geteilt.end())
            continue;
        bool erfasst = false;
        for (const Meldung &m : t->meldungen)
            erfasst |= m.startnummer == nr && m.beschluss.erfasst;
        const bool soll = i->checkState() == Qt::Checked;
        if (soll == erfasst)
            continue;
        const std::string f = soll ? setzeAufstiegDurchBeschluss(*t, regeln, g, nr, bemerkung->text().trimmed().toStdString(), jetzt(), angaben)
                                   : nimmAufstiegDurchBeschlussZurueck(*t, nr, jetzt());
        if (f.empty())
            geaendertJa = true;
        else
            fehler << regelsatz(f);
    }
    if (geaendertJa) {
        geaendert();
        fuelleSchritt();
        aktualisiereStatus();
    }
    if (!fehler.isEmpty())
        meldung(titel, fehler.join(u'\n'));
}

bool AblaufSeite::gerichtswechselAbDieserRunde() const
{
    const Turnier *t = turnier();
    return t && gerichtswechselAbRunde(*t) <= std::max(0, t->ablauf.runde);
}

bool AblaufSeite::hatInDerRundeGewertet(int wrId) const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return false;
    const auto &ids = effektiveWertungsrichter(*t, *r);
    if (istAjsRunde(*r)) {
        for (int d = 0; d < static_cast<int>(effektiveTaenze(*t, *r).size()); ++d)
            if (ajsZettelstand(*t, *r, wrId, d).ist > 0)
                return true;
        return false;
    }
    if (r->eingabeart == Eingabeart::Kreuzsumme && erfassungsart(*r) == Erfassungsart::Kreuze)
        return r->maske == Eingabemaske::Summenzettel
                   ? std::any_of(r->zettelsummen.begin(), r->zettelsummen.end(), [wrId](const Zettelsumme &z) { return z.wertungsrichterId == wrId; })
                   : std::any_of(r->kreuzsummen.begin(), r->kreuzsummen.end(), [](int n) { return n >= 0; }); // seine Kreuze stecken in jeder Summe
    const auto w = static_cast<std::size_t>(std::find(ids.begin(), ids.end(), wrId) - ids.begin());
    if (w == ids.size())
        return false;
    for (const auto &tanz : r->wertungen)
        for (const auto &zeile : tanz)
            if (w < zeile.size() && zeile[w] != 0)
                return true;
    return std::find(r->erfassteZettel.begin(), r->erfassteZettel.end(), wrId) != r->erfassteZettel.end()
           || std::any_of(r->lifts.begin(), r->lifts.end(), [wrId](const Liftwertung &l) { return l.wertungsrichterId == wrId; });
}

bool AblaufSeite::letzteRunde() const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    return t && r && istPlatzierungsrunde(*r) && t->ablauf.runde + 1 >= static_cast<int>(t->runden.size());
}

QString AblaufSeite::gerichtswechselText(bool auchLaufende) const
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    if (!t || !r)
        return {};
    const QString name = kernText(rundenName(*t, t->ablauf.runde));
    if (gerichtswechselAbDieserRunde())
        return tr("Der Wechsel gilt ab dieser Runde (%1).\n"
                  "Schon gedruckte Zettel neu drucken; Digis übernehmen den Wechsel von selbst.").arg(name);
    if (auchLaufende)
        return tr("Der Wechsel gilt schon in der laufenden Runde (%1): Sie wird ohne den Ausgefallenen zu Ende gewertet.").arg(name);
    QStringList wer;
    for (int id : effektiveWertungsrichter(*t, *r)) {
        const Wertungsrichter *w = findeWertungsrichter(*m_k.v, id);
        wer << (w && !w->kennung.empty() ? qs(w->kennung) : wrName(id));
    }
    if (letzteRunde())
        return tr("Die laufende Runde (%1) ist die letzte; sie wird mit %2 zu Ende gewertet.").arg(name, wer.join(QStringLiteral(", ")));
    return tr("Der Wechsel gilt ab der nächsten Runde; die laufende Runde (%1) wird mit %2 zu Ende gewertet.")
        .arg(name, wer.join(QStringLiteral(", ")));
}

QString AblaufSeite::wrWechselText() const
{
    const Turnier *t = turnier();
    const Gerichtswechsel *w = t ? letzterGerichtswechsel(*t) : nullptr;
    if (!w)
        return {};
    // Vor dem ersten Eintrag in der Folgerunde kann diese noch fehlen.
    const QString ab = w->abRunde < static_cast<int>(t->runden.size()) ? kernText(rundenName(*t, w->abRunde)) : tr("nächste Runde");
    return w->neuId ? tr("Zuletzt geändert: %1 wertet für %2 (ab: %3).").arg(wrName(w->neuId), wrName(w->altId), ab)
                    : tr("Zuletzt geändert: %1 fällt aus, ohne Ersatz (ab: %2).").arg(wrName(w->altId), ab);
}

bool AblaufSeite::nimmWrWechselZurueck()
{
    Turnier *t = turnier();
    if (!t)
        return false;
    const QString titel = tr("Ausfall / Tausch eines Wertungsrichters zurücknehmen");
    if (const std::string sperre = gerichtswechselRuecknahmeGesperrt(*t); !sperre.empty()) {
        meldung(titel, regelsatz(sperre));
        return false;
    }
    const Gerichtswechsel &w = *letzterGerichtswechsel(*t);
    QStringList wer;
    for (int id : w.vorher)
        wer << wrName(id);
    const QString eingesetztVon = qs(w.entschiedenVon);
    const auto text = [&](const QString &feld) {
        return (m_text ? m_text(titel, feld) : QInputDialog::getText(this, titel, feld)).trimmed();
    };
    const QString grund = text(tr("%1\n\nDas bisherige Wertungsgericht gilt wieder: %2.\nSchon gedruckte Zettel neu drucken; Digis "
                                  "übernehmen den Wechsel von selbst.\n\nZum Zurücknehmen bitte den Grund angeben, er steht im Turnierbericht:")
                                   .arg(wrWechselText(), wer.join(QStringLiteral(", "))));
    if (grund.isEmpty())
        return false;
    QString durch;
    if (!eingesetztVon.isEmpty()) { // wie beim Einsetzen: wer entschieden hat, steht im Vermerk
        durch = text(tr("Den Ersatz hat %1 entschieden.\nWer hat die Rücknahme entschieden? (Name)").arg(eingesetztVon)); // nichts vorgeben: Es kann jemand anders sein
        if (durch.isEmpty())
            return false;
    }
    if (!nimmGerichtswechselZurueck(*m_k.v, *t, jetzt(), grund.toStdString(), durch.toStdString())) {
        // während der Rückfrage erfasst, z. B. über ein Digi
        meldung(titel, regelsatz(gerichtswechselRuecknahmeGesperrt(*t)));
        return false;
    }
    geaendert();
    aktualisiere();
    return true;
}

void AblaufSeite::wrAusfallDialog()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return;
    // Wechsel nach einer inzwischen gelöschten Eingabe: Die wieder leere Runde folgt dem Turnier.
    if (gerichtswechselAbDieserRunde() && effektiveWertungsrichter(*t, *r) != t->wertungsrichterIds) {
        setzeWertungsrichter(*t, t->wertungsrichterIds);
        geaendert();
        aktualisiere();
    }
    const Regelwerk &fassung = regelnDesTurniers(*m_k.v, *t);
    const bool chair = t->rollen.chairmanId && findeFunktionaer(*m_k.v, t->rollen.chairmanId);
    const Ersatzpruefung ersatz = pruefeWertungsrichterErsatz(turnierHatBegonnen(*t), chair, fassung);
    QDialog d(this);
    d.setWindowTitle(tr("Wertungsrichter: Ausfall / Tausch"));
    // R2-FL-2: Bei großer Schrift rollt der Inhalt, die Knöpfe darunter bleiben auf dem Bildschirm.
    auto *aussen = new QVBoxLayout(&d);
    auto *inhalt = new QWidget;
    auto *form = new QFormLayout(inhalt);
    form->setContentsMargins(0, 0, 0, 0);
    aussen->addWidget(rollbar(inhalt, true));
    auto *wr = new QComboBox(&d);
    wr->setObjectName(QStringLiteral("wrAusfallWer"));
    wr->setPlaceholderText(tr("bitte wählen"));
    const bool ajs = istAjsRunde(*r);
    // Die Datenbank der WDSF nimmt nach Erfahrung aus der Praxis keine wechselnde Zahl von Wertungsrichtern an (Annahme,
    // docs/schnittstelle-wdsf.md): erst den Ersatz anbieten, beim Weiterwerten warnen, späteres Einrücken zulassen.
    const bool wdsf = fassung.verband == "WDSF" || wdsfWettbewerbsnummer(*t) > 0;
    constexpr int kEinruecken = Qt::UserRole + 1; // true: schon ohne Ersatz ausgefallen
    const auto dabei = [](const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); };
    for (int id : t->wertungsrichterIds)
        if (!dabei(t->ablauf.ajsAusgefallen, id))
            wr->addItem(wrName(id), id);
    // Schon ausgetauscht, wertet aber die laufende Runde noch zu Ende: Dort lässt er sich noch streichen.
    const bool inDerRunde = !gerichtswechselAbDieserRunde();
    const int inRunde = static_cast<int>(effektiveWertungsrichter(*t, *r).size()) - static_cast<int>(ajs ? r->ajs.ausgefallen.size() : 0);
    // Ist die Runde schon ausgewertet, liegen alle Zettel vor: Daran ändert ein späterer Ausfall nichts mehr.
    const bool streichbar = inDerRunde && inRunde > kMindestWertungsrichter && r->beendet.empty();
    if (streichbar)
        for (int id : effektiveWertungsrichter(*t, *r))
            if (wr->findData(id) < 0 && !(ajs && ajsAusgefallen(r->ajs, id)))
                wr->addItem(tr("%1 (nur noch in der laufenden Runde)").arg(wrName(id)), id);
    if (wdsf)
        for (int id : ausgefalleneOhneErsatz(*t)) {
            wr->addItem(tr("%1 (ausgefallen, noch ohne Ersatz)").arg(wrName(id)), id);
            wr->setItemData(wr->count() - 1, true, kEinruecken);
        }
    const auto einruecken = [=] { return wr->currentIndex() >= 0 && wr->currentData(kEinruecken).toBool(); };
    wr->setCurrentIndex(-1); // niemand vorgewählt: eine schnelle Eingabetaste nimmt keinen heraus
    const int rest = aktiveWertungsrichter(*t) - 1;
    const int soll = kontext().sollWertungsrichter;
    QStringList lage;
    const Wertungsgerichtslage gericht = wertungsgerichtslage(*m_k.v, *t, soll);
    for (const Pruefhinweis &h : pruefeWertungsrichterAusfall(rest + 1, 1, soll, fassung, gericht.zulaessig, gericht.genehmigungMoeglich, gericht.breitensport))
        lage << regelsatz(h.text);
    // Die Regeln im Wortlaut auf Abruf; im Dialog stehen nur Wirkung und Sperrgründe.
    auto *regeln = knopf(QStringLiteral("?"), &d);
    regeln->setObjectName(QStringLiteral("wrAusfallRegeln"));
    regeln->setAccessibleName(tr("Regeln zum Ausfall und Ersatz"));
    regeln->setToolTip(lage.join(QStringLiteral("\n")) + QStringLiteral("\n\n") + regelsatz(ersatz.text));
    regeln->setAutoDefault(false);
    regeln->setMaximumWidth(regeln->sizeHint().height());
    connect(regeln, &QPushButton::clicked, &d, [regeln] {
        QToolTip::showText(regeln->mapToGlobal(QPoint(0, regeln->height())), regeln->toolTip(), regeln);
    });
    auto *geltung = new QLabel(gerichtswechselText(), &d);
    geltung->setObjectName(QStringLiteral("ablaufstatus"));
    geltung->setProperty("zustand", QStringLiteral("hinweis"));
    geltung->setWordWrap(true);
    const bool genug = rest >= kMindestWertungsrichter;
    auto *weiter = new QRadioButton(genug ? tr("Mit den verbliebenen Wertungsrichtern weiterwerten")
                                          : tr("Mit den verbliebenen weiterwerten: gesperrt, nur noch %1 (mindestens %2)")
                                                .arg(rest)
                                                .arg(kMindestWertungsrichter),
                                    &d);
    weiter->setObjectName(QStringLiteral("wrAusfallWeiter"));
    weiter->setEnabled(genug);
    // Was mit einem weniger anders ist als vorgesehen (Wortlaut hinter „?“).
    auto *weniger = new QLabel(&d);
    weniger->setObjectName(QStringLiteral("hinweis"));
    const QString fundWr = gericht.breitensport ? QString() : qs(fundstelle(fassung, Fundstelle::GenehmigungWrZahl));
    if (genug && fundWr.isEmpty()) // WDSF, Breitensport: ohne Fundstelle; bei absoluter Wertung ist die gerade Zahl der Regelfall
        weniger->setText(rest % 2 == 0 && !ajs ? tr("Danach werten nur noch %1: gerade Zahl, Mehrheiten können unentschieden bleiben").arg(rest)
                                               : tr("Danach werten nur noch %1").arg(rest));
    else if (const WrZahl zahl = pruefeWertungsrichterzahl(rest, gericht.zulaessig, gericht.genehmigungMoeglich, {}, fassung).status;
             genug && zahl == WrZahl::Unzulaessig)
        weniger->setText(tr("Danach werten nur noch %1: Mit dieser Zahl dürfte das Turnier nicht beginnen (%2)")
                             .arg(rest).arg(qs(gericht.geradeVorgesehen ? genehmigungsFundstelle(fassung, true)
                                                                        : tsoFundstelle(fassung, Fundstelle::WertungsrichterZahl))));
    else if (genug && zahl == WrZahl::GenehmigungNoetig)
        weniger->setText(tr("Danach werten nur noch %1 statt %2: nur mit Genehmigung (%3)")
                             .arg(rest).arg(soll).arg(qs(genehmigungsFundstelle(fassung, gericht.geradeVorgesehen))));
    else if (std::find(gericht.zulaessig.begin(), gericht.zulaessig.end(), rest) != gericht.zulaessig.end())
        weniger->clear(); // auch so vorgesehen
    else if (genug && rest % 2 == 0)
        weniger->setText(tr("Danach werten nur noch %1: gerade Zahl (%2)").arg(rest).arg(qs(fundstelle(fassung, Fundstelle::GenehmigungWrZahl))));
    else if (genug && rest < soll)
        weniger->setText(tr("Danach werten nur noch %1 statt %2: nur mit Genehmigung (%3)")
                             .arg(rest).arg(soll).arg(qs(fundstelle(fassung, Fundstelle::GenehmigungWrZahl))));
    else if (!genug)
        weniger->setText(tr("Ausweg: Ersatzwertungsrichter einsetzen. Steht keiner bereit, nur vermerken; über den Fortgang entscheidet die Turnierleitung."));
    auto *ersetzen = new QRadioButton(&d);
    auto *offen = new QRadioButton(tr("Nur vermerken, noch nichts ändern"), &d);
    // Mitten in der Runde ausgefallen: Ohne seine Zettel ließe sich die laufende Runde sonst nie beenden.
    auto *streichen = new QCheckBox(tr("Auch in der laufenden Runde: dort schon erfasste Wertungen streichen"), &d);
    streichen->setObjectName(QStringLiteral("wrAusfallStreichen"));
    streichen->setVisible(streichbar);
    const auto zeigeGeltung = [=, this] { // folgt dem Haken und dem gewählten Wertungsrichter
        const bool mit = streichbar && streichen->isEnabled() && streichen->isChecked();
        const bool gewertet = wr->currentIndex() >= 0 && hatInDerRundeGewertet(wr->currentData().toInt());
        streichen->setText(gewertet ? tr("Auch in der laufenden Runde: dort schon erfasste Wertungen streichen")
                                    : tr("Auch in der laufenden Runde: ohne den Ausgefallenen zu Ende werten"));
        geltung->setText(gerichtswechselText(mit)
                         + (streichbar && !mit && letzteRunde() ? QLatin1Char('\n') + tr("Kommt vom Ausgefallenen kein Zettel mehr, unten „Auch in der laufenden Runde“ ankreuzen.")
                                                                : QString()));
        geltung->setMinimumHeight(geltung->heightForWidth(520));
    };
    ersetzen->setObjectName(QStringLiteral("wrAusfallErsatz"));
    offen->setObjectName(QStringLiteral("wrAusfallOffen"));
    auto *kandidat = new QComboBox(&d);
    kandidat->setObjectName(QStringLiteral("wrAusfallKandidat"));
    kandidat->setPlaceholderText(tr("bitte wählen"));
    // Die Geeigneten zuerst (docs/personalplanung.md); bei 60 Wertungsrichtern sucht sonst jemand von Hand.
    const Personalplan plan(*m_k.v, lizenzquellen(*m_k.v), jetzt());
    std::map<int, Eignung> eignung;
    const auto reiheErsatz = [&, kandidat, wr] {
        const QSignalBlocker still(kandidat);
        const QVariant gewaehlt = kandidat->currentData();
        while (kandidat->count() > 0 && kandidat->itemData(0).toInt() != 0) // „Neue Person“ bleibt stehen
            kandidat->removeItem(0);
        eignung.clear();
        int z = 0;
        const Turnier *jetztT = turnier(); // ein Netzstand kann das Turnier neu angelegt haben
        if (!jetztT)
            return;
        for (const Eignung &e : plan.kandidaten(*jetztT, Planrolle::Wertungsrichter, wr->currentData().toInt())) {
            if (e.personId == wr->currentData().toInt()) // der Ausgefallene selbst; kommt er zurück, den Ausfall zurücknehmen
                continue;
            kandidat->insertItem(z, eignungszeichen(e.stufe()) + QLatin1Char(' ') + wrName(e.personId), e.personId);
            kandidat->setItemData(z, eignungsliste(e), Qt::ToolTipRole);
            kandidat->setItemData(z++, eignungsfarbe(e.stufe()), Qt::ForegroundRole);
            eignung[e.personId] = e;
        }
        kandidat->setCurrentIndex(gewaehlt.isValid() ? kandidat->findData(gewaehlt) : -1);
    };
    reiheErsatz();
    auto *eignungsHinweis = new QLabel(&d);
    eignungsHinweis->setObjectName(QStringLiteral("wrAusfallEignung"));
    eignungsHinweis->setWordWrap(true);
    eignungsHinweis->setMinimumWidth(430);
    // Jemand aus dem Saal springt ein: gleich hier eintragen, ohne den Ablauf zu verlassen.
    const QString neuGesperrt = m_k.wertungsrichterGesperrt ? m_k.wertungsrichterGesperrt() : QString();
    const bool nurNeu = kandidat->count() == 0 && neuGesperrt.isEmpty();
    if (neuGesperrt.isEmpty())
        kandidat->addItem(tr("Neue Person eintragen …"), 0); // 0 = noch ohne ID
    kandidat->setCurrentIndex(nurNeu ? 0 : -1);
    auto *neueName = new QLineEdit(&d);
    auto *neueVerein = new QLineEdit(&d);
    auto *neueLtv = new QLineEdit(&d);
    auto *neueNation = new QLineEdit(&d);
    auto *neuePerson = new QWidget(&d);
    {
        auto *z = new QHBoxLayout(neuePerson);
        z->setContentsMargins(0, 0, 0, 0);
        const auto feld = [&](QLineEdit *e, const QString &name, const QString &was, int dehnung) {
            e->setObjectName(name);
            e->setPlaceholderText(was);
            e->setAccessibleName(was);
            z->addWidget(e, dehnung);
        };
        feld(neueName, QStringLiteral("wrNeuName"), tr("Vorname Nachname"), 4);
        feld(neueVerein, QStringLiteral("wrNeuVerein"), tr("Verein"), 4);
        feld(neueLtv, QStringLiteral("wrNeuLtv"), tr("LTV"), 1);
        feld(neueNation, QStringLiteral("wrNeuNation"), tr("Nation"), 1);
    }
    // Bekannte Vereine anbieten: Die Vereinsregel vergleicht den Namen, und LTV und Nation stehen dann schon fest.
    std::map<QString, Verein> vereine;
    for (const Wertungsrichter &w : m_k.v->wertungsrichter)
        if (!w.verein.name.empty())
            vereine.emplace(qs(w.verein.name), w.verein);
    for (const Starter &s : m_k.v->starter)
        if (!s.verein.name.empty())
            vereine.emplace(qs(s.verein.name), s.verein);
    QStringList vereinsnamen;
    for (const auto &[name, x] : vereine)
        vereinsnamen << name;
    auto *vorschlag = new QCompleter(vereinsnamen, neueVerein);
    vorschlag->setCaseSensitivity(Qt::CaseInsensitive);
    vorschlag->setFilterMode(Qt::MatchContains);
    neueVerein->setCompleter(vorschlag);
    connect(neueVerein, &QLineEdit::textChanged, &d, [=](const QString &text) {
        if (const auto v = vereine.find(text.trimmed()); v != vereine.end()) {
            neueLtv->setText(qs(v->second.ltv));
            neueNation->setText(qs(v->second.nation));
        }
    });
    auto *neuHinweis = new QLabel(neuGesperrt.isEmpty() ? tr("Ohne Verein wird die Vereinsregel nicht geprüft. Lizenz und Verbandsnummer später unter „Wertungsrichter“ ergänzen.")
                                                       : neuGesperrt,
                                  &d);
    neuHinweis->setObjectName(QStringLiteral("hinweis"));
    neuHinweis->setWordWrap(true);
    neuHinweis->ensurePolished();
    neuHinweis->setMinimumHeight(neuHinweis->heightForWidth(430));
    const auto istNeu = [=] { return kandidat->currentIndex() >= 0 && kandidat->currentData().toInt() == 0; };
    const Funktionaer *cp = chair ? findeFunktionaer(*m_k.v, t->rollen.chairmanId) : nullptr;
    auto *bestaetigt = new QCheckBox(cp ? tr("Die Chairperson %1 hat den Ersatz entschieden").arg(qs(cp->name))
                                        : tr("Entscheidung der Chairperson"),
                                     &d);
    // Keine Chairperson benannt: kein Riegel, aber eine deutliche Warnung und die Pflichtangabe, wer entschieden hat.
    const bool ohneChair = ersatz.regel == Ersatzregel::OhneChairperson;
    auto *warnung = new QLabel(QStringLiteral("⚠ ") + regelsatz(ersatz.text), &d);
    warnung->setObjectName(QStringLiteral("wrAusfallWarnung"));
    warnung->setWordWrap(true);
    setzeTextrolle(warnung, Farbrolle::Fehler);
    warnung->ensurePolished();
    warnung->setMinimumWidth(430);
    warnung->setMinimumHeight(warnung->heightForWidth(430));
    auto *zahlWarnung = new QLabel(QStringLiteral("⚠ ") + tr("WDSF: Nach Erfahrung aus der Praxis nimmt ihre Datenbank keine wechselnde Zahl von "
                                                             "Wertungsrichtern an; bestätigt ist das nicht. Besser einen Ersatz einsetzen. Ohne Ersatz "
                                                             "bleibt der Ausgefallene bis zum Ende gemeldet, ohne Wertung; gerechnet wird mit den "
                                                             "übrigen. Ein Ersatz kann später noch einrücken."),
                                   &d);
    zahlWarnung->setObjectName(QStringLiteral("wrAusfallZahlWarnung"));
    zahlWarnung->setWordWrap(true);
    setzeTextrolle(zahlWarnung, Farbrolle::Fehler);
    zahlWarnung->ensurePolished();
    zahlWarnung->setMinimumWidth(430);
    zahlWarnung->setMinimumHeight(zahlWarnung->heightForWidth(430));
    // R3-DTV-Z-02: Formation mit WR-Gruppen. Nur Warnung, die Sperre greift erst vor der nächsten Runde.
    std::size_t gruppen = 0;
    for (const Runde &x : t->runden)
        gruppen = std::max(gruppen, x.wrGruppen.size());
    auto *gruppenWarnung = new QLabel(QStringLiteral("⚠ ") + tr("Ohne Ersatz werden die Gruppen der Wertungsrichter ungleich groß. Die nächste Runde "
                                                             "lässt sich dann erst starten, wenn ein Ersatz da ist oder ein weiterer herausgenommen wird."),
                                      &d);
    gruppenWarnung->setObjectName(QStringLiteral("wrAusfallGruppenWarnung"));
    gruppenWarnung->setWordWrap(true);
    setzeTextrolle(gruppenWarnung, Farbrolle::Fehler);
    gruppenWarnung->ensurePolished();
    gruppenWarnung->setMinimumWidth(430);
    gruppenWarnung->setMinimumHeight(gruppenWarnung->heightForWidth(430));
    const bool gruppenUngleich = gruppen > 1 && !t->wertungsrichterIds.empty() && (t->wertungsrichterIds.size() - 1) % gruppen != 0;
    auto *entschieden = new QLineEdit(&d);
    entschieden->setObjectName(QStringLiteral("wrAusfallEntschieden"));
    entschieden->setPlaceholderText(tr("Name und Funktion, z. B. LTV-Sportwart, telefonisch"));
    const bool ersatzMoeglich = kandidat->count() > 0;
    const QString durchChair = qs(fundstelle(fassung, Fundstelle::ErsatzDurchChairperson));
    ersetzen->setText(!ersatzMoeglich ? tr("Ersatzwertungsrichter einsetzen: gesperrt, kein weiterer in der Liste")
                      : ersatz.regel == Ersatzregel::NurDurchChairperson
                          ? (durchChair.isEmpty() ? tr("Ersatzwertungsrichter einsetzen (Entscheidung der Chairperson)")
                                                     : tr("Ersatzwertungsrichter einsetzen (Entscheidung der Chairperson, %1)").arg(durchChair))
                      : ohneChair ? tr("Ersatzwertungsrichter einsetzen (keine Chairperson benannt)")
                                  : tr("Ersatzwertungsrichter einsetzen"));
    ersetzen->setEnabled(ersatzMoeglich);
    bestaetigt->setVisible(ersatz.regel == Ersatzregel::NurDurchChairperson);
    (genug && !(wdsf && ersatzMoeglich) ? weiter : ersatzMoeglich ? ersetzen : offen)->setChecked(true);
    const auto nurLaufend = [=, ids = t->wertungsrichterIds, aus = t->ablauf.ajsAusgefallen] {
        const int id = wr->currentData().toInt();
        return wr->currentIndex() >= 0 && !einruecken() && (!dabei(ids, id) || dabei(aus, id));
    };
    const auto wirkung = [=, &d, &eignung] {
        const bool nur = nurLaufend(); // sein Wechsel gilt schon, es geht nur noch um diese Runde
        const bool rein = einruecken(); // schon ausgefallen: Für ihn kann nur noch jemand einrücken
        if (rein && ersatzMoeglich && !ersetzen->isChecked()) {
            ersetzen->setChecked(true); // ruft wirkung erneut auf
            return;
        }
        for (QWidget *x : std::initializer_list<QWidget *>{weiter, ersetzen, offen})
            x->setEnabled(!nur && (x != weiter || (genug && !rein)) && (x != ersetzen || ersatzMoeglich) && (x != offen || !rein));
        weniger->setVisible(!nur && !rein && !weniger->text().isEmpty()); // dann ändert sich für die nächste Runde nichts
        if (nur || rein)
            streichen->setChecked(nur);
        streichen->setEnabled(!nur && !rein && !offen->isChecked());
        zeigeGeltung();
        kandidat->setEnabled(!nur && ersetzen->isChecked());
        bestaetigt->setEnabled(!nur && ersetzen->isChecked());
        const bool neu = kandidat->isEnabled() && istNeu();
        const auto e = eignung.find(kandidat->currentData().toInt());
        const bool zeigeEignung = kandidat->isEnabled() && e != eignung.end();
        if (zeigeEignung) {
            eignungsHinweis->setText(eignungsliste(e->second));
            setzeTextrolle(eignungsHinweis, e->second.stufe() == Eignungsstufe::Nein ? Farbrolle::Fehler : Farbrolle::Keine);
            eignungsHinweis->ensurePolished();
            eignungsHinweis->setMinimumHeight(eignungsHinweis->heightForWidth(430)); // siehe unten: Formular schneidet sonst ab
        }
        form->setRowVisible(eignungsHinweis, zeigeEignung);
        form->setRowVisible(warnung, ohneChair && kandidat->isEnabled());
        form->setRowVisible(zahlWarnung, wdsf && !nur && weiter->isChecked() && weiter->isEnabled());
        form->setRowVisible(gruppenWarnung, gruppenUngleich && !nur && weiter->isChecked() && weiter->isEnabled());
        form->setRowVisible(entschieden, ohneChair && kandidat->isEnabled());
        form->setRowVisible(neuePerson, neu);
        form->setRowVisible(neuHinweis, neu || (kandidat->isEnabled() && !neuGesperrt.isEmpty()));
        d.adjustSize();
    };
    connect(wr, &QComboBox::currentIndexChanged, &d, reiheErsatz); // wer geht, zählt im Gericht nicht mehr mit
    connect(wr, &QComboBox::currentIndexChanged, &d, wirkung);
    connect(weiter, &QRadioButton::toggled, &d, wirkung);
    connect(ersetzen, &QRadioButton::toggled, &d, wirkung);
    connect(offen, &QRadioButton::toggled, &d, wirkung);
    connect(streichen, &QCheckBox::toggled, &d, wirkung);
    connect(kandidat, &QComboBox::currentIndexChanged, &d, wirkung);
    connect(kandidat, &QComboBox::activated, &d, [=] {
        if (istNeu())
            neueName->setFocus();
    });
    auto *grund = new QLineEdit(&d);
    grund->setObjectName(QStringLiteral("wrAusfallGrund"));
    grund->setPlaceholderText(tr("z. B. Erkrankung, Befangenheit, Tausch"));
    // Umbrechende Texte brauchen im Formular eine feste Mindesthöhe, sonst schneidet es sie ab.
    geltung->ensurePolished();
    geltung->setMinimumWidth(520);
    geltung->setMinimumHeight(geltung->heightForWidth(520));
    auto *oben = new QHBoxLayout;
    oben->addWidget(geltung, 1);
    oben->addWidget(regeln, 0, Qt::AlignTop);
    form->addRow(oben);
    // Falsch gemeldet: der letzte Wechsel lässt sich zurücknehmen, bis mit dem neuen Gericht etwas erfasst ist.
    constexpr int kZuruecknehmen = 2;
    if (letzterGerichtswechsel(*t)) {
        const QString sperre = regelsatz(gerichtswechselRuecknahmeGesperrt(*t));
        auto *text = new QLabel(sperre.isEmpty() ? wrWechselText() : wrWechselText() + QLatin1Char('\n') + sperre, &d);
        text->setObjectName(QStringLiteral("wrAusfallZuletzt"));
        text->setWordWrap(true);
        text->ensurePolished();
        text->setMinimumWidth(430); // neben dem Knopf, siehe oben
        text->setMinimumHeight(text->heightForWidth(430));
        auto *zurueck = knopf(tr("Zurücknehmen …"), &d);
        zurueck->setObjectName(QStringLiteral("wrAusfallZurueck"));
        zurueck->setAutoDefault(false);
        zurueck->setEnabled(sperre.isEmpty());
        connect(zurueck, &QPushButton::clicked, &d, [&d] { d.done(kZuruecknehmen); });
        auto *zeile = new QHBoxLayout;
        zeile->addWidget(text, 1);
        zeile->addWidget(zurueck);
        form->addRow(zeile);
    }
    form->addRow(tr("Wertungsrichter"), wr);
    form->addRow(QString(), weiter);
    if (weniger->text().isEmpty())
        weniger->hide();
    else
        form->addRow(QString(), weniger);
    form->addRow(QString(), zahlWarnung);
    form->addRow(QString(), gruppenWarnung);
    form->addRow(QString(), ersetzen);
    form->addRow(tr("Ersatz"), kandidat);
    form->addRow(QString(), eignungsHinweis);
    form->addRow(tr("Neue Person"), neuePerson);
    form->addRow(QString(), neuHinweis);
    form->addRow(QString(), bestaetigt);
    form->addRow(QString(), warnung);
    form->addRow(tr("Entschieden von"), entschieden);
    form->addRow(QString(), offen);
    if (streichbar)
        form->addRow(QString(), streichen);
    form->addRow(tr("Begründung"), grund);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    aussen->addWidget(k);
    wirkung(); // erst jetzt stehen alle Zeilen im Formular
    auto freigabe = [=] {
        // Wer getauscht wird, muss nicht ausgefallen sein: Der Knopf nennt, was geschieht.
        k->button(QDialogButtonBox::Ok)->setText(!nurLaufend() && ersetzen->isChecked() ? tr("Ersatz einsetzen") : tr("Ausfall eintragen"));
        k->button(QDialogButtonBox::Ok)->setEnabled(wr->currentIndex() >= 0
                                                    && (nurLaufend() || (!ersetzen->isChecked() && !einruecken())
                                                        || (istNeu() ? !neueName->text().trimmed().isEmpty() : kandidat->currentIndex() >= 0)));
    };
    connect(neueName, &QLineEdit::textChanged, &d, freigabe);
    connect(wr, &QComboBox::currentIndexChanged, &d, freigabe);
    connect(kandidat, &QComboBox::currentIndexChanged, &d, freigabe);
    connect(ersetzen, &QRadioButton::toggled, &d, freigabe);
    freigabe();
    connect(k, &QDialogButtonBox::accepted, &d, [&] {
        if ((weiter->isChecked() || nurLaufend()) && grund->text().trimmed().isEmpty()) {
            meldung(tr("Wertungsrichter fällt aus"), tr("Bitte eine Begründung angeben, sie steht im Turnierbericht."));
            grund->setFocus();
            return;
        }
        if (!nurLaufend() && ersetzen->isChecked() && ersatz.regel == Ersatzregel::NurDurchChairperson
            && (!bestaetigt->isChecked() || grund->text().trimmed().isEmpty())) {
            meldung(tr("Ersatzwertungsrichter"), tr("Der Ersatz nach Turnierbeginn braucht die bestätigte "
                                                    "Entscheidung der Chairperson und eine Begründung."));
            (bestaetigt->isChecked() ? static_cast<QWidget *>(grund) : bestaetigt)->setFocus();
            return;
        }
        if (!nurLaufend() && ersetzen->isChecked() && ohneChair && (entschieden->text().trimmed().isEmpty() || grund->text().trimmed().isEmpty())) {
            meldung(tr("Ersatzwertungsrichter"), tr("Ohne Chairperson braucht der Ersatz die Angabe, wer entschieden hat, und eine Begründung. "
                                                    "Beides steht im Turnierbericht."));
            (entschieden->text().trimmed().isEmpty() ? entschieden : grund)->setFocus();
            return;
        }
        if (!nurLaufend() && ersetzen->isChecked() && istNeu()) { // steht schon in der Liste: keinen zweiten Eintrag anlegen
            const QString name = neueName->text().simplified(), verein = neueVerein->text().simplified();
            for (const Wertungsrichter &w : m_k.v->wertungsrichter) {
                if (qs(w.name).simplified().compare(name, Qt::CaseInsensitive) != 0
                    || (!verein.isEmpty() && !w.verein.name.empty() && qs(w.verein.name).simplified().compare(verein, Qt::CaseInsensitive) != 0))
                    continue;
                const int i = kandidat->findData(w.id);
                meldung(tr("Ersatzwertungsrichter"), i < 0 ? tr("%1 gehört schon zum Wertungsgericht dieses Turniers.").arg(qs(w.kennung + " " + w.name))
                                                           : tr("%1 steht schon in der Liste und ist jetzt ausgewählt.").arg(qs(w.kennung + " " + w.name)));
                if (i >= 0)
                    kandidat->setCurrentIndex(i);
                else
                    neueName->setFocus();
                return;
            }
        }
        d.accept();
    });
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    const int ergebnis = d.exec();
    fokusErfassung();
    if (ergebnis == kZuruecknehmen) {
        nimmWrWechselZurueck();
        fokusErfassung();
        return;
    }
    if (ergebnis != QDialog::Accepted)
        return;
    t = turnier(); // während der Dialog offen war, kann ein Netzstand gekommen sein
    r = runde();
    if (!t || !r)
        return;
    const int wer = wr->currentData().toInt();
    std::optional<Wertungsrichter> neueR; // in die Liste erst, wenn der Ersatz gilt
    if (!nurLaufend() && ersetzen->isChecked() && istNeu()) {
        neueR = neuerWertungsrichter(*m_k.v);
        neueR->name = neueName->text().simplified().toStdString();
        neueR->verein = {neueVerein->text().simplified().toStdString(), neueLtv->text().trimmed().toStdString(), neueNation->text().trimmed().toUpper().toStdString()};
    }
    QString jetztSchon; // was in der laufenden Runde geschieht
    if (streichen->isVisibleTo(&d) && streichen->isChecked() && (nurLaufend() || !offen->isChecked())) {
        jetztSchon = hatInDerRundeGewertet(wer)
                         ? tr("Seine Wertungen der laufenden Runde werden gestrichen, sie wird ohne ihn zu Ende gewertet. Digis der übrigen werten weiter.")
                         : tr("Die laufende Runde wird ohne ihn zu Ende gewertet; erfasst ist von ihm dort noch nichts. Digis der übrigen werten weiter.");
        if (r->eingabeart == Eingabeart::Kreuzsumme && r->maske != Eingabemaske::Summenzettel && erfassungsart(*r) == Erfassungsart::Kreuze)
            jetztSchon += QLatin1Char('\n') + tr("Die Kreuzsummen enthalten seine Kreuze: Sie werden geleert und sind ohne seinen Zettel neu einzugeben.");
        jetztSchon += QLatin1Char('\n') + tr("Zurücknehmen geht, solange die Runde nicht ausgewertet ist.");
    }
    if (nurLaufend()) {
        if (frage(tr("Wertungsrichter fällt aus"), wrName(wer) + QStringLiteral("\n") + jetztSchon, tr("Aus der Runde nehmen")))
            streicheWertungsrichter(wer, grund->text().trimmed());
        fokusErfassung();
        return;
    }
    const bool laufendeRunde = !jetztSchon.isEmpty();
    if (stichrundeOhneWertungsrichter(*t, wer) >= 0) {
        const QString stich = tr("In der laufenden Stichrunde werden seine Wertungen gestrichen, sie wird ohne ihn zu Ende gewertet. Das lässt sich nicht zurücknehmen.");
        jetztSchon += (jetztSchon.isEmpty() ? gerichtswechselText() : QString()) + QLatin1Char('\n') + stich;
    }
    const QString ersatzName = neueR ? qs(neueR->kennung + " " + neueR->name)
                                     : wrName(kandidat->currentData().toInt());
    if (weiter->isChecked()) {
        QStringList bleiben;
        for (int id : t->wertungsrichterIds)
            if (id != wer && !dabei(t->ablauf.ajsAusgefallen, id))
                bleiben << wrName(id);
        if (!frage(tr("Wertungsrichter fällt aus"), tr("%1 wird aus dem Wertungsgericht genommen.\n%2\n\nEs werten weiter: %3.\n\nFortfahren?")
                                                        .arg(wr->currentText(),
                                                             jetztSchon.isEmpty() ? gerichtswechselText() : jetztSchon,
                                                             bleiben.join(QStringLiteral(", "))),
                   tr("Aus dem Gericht nehmen")))
            return;
    } else if (ersetzen->isChecked()
               && !frage(tr("Ersatzwertungsrichter"), (einruecken() ? tr("%1 ist ausgefallen, %2 rückt für ihn ein.\n%3\n\nFortfahren?")
                                                                    : tr("%1 wird aus dem Wertungsgericht genommen, %2 wertet dafür.\n%3\n\nFortfahren?"))
                                                          .arg(einruecken() ? wrName(wer) : wr->currentText(), ersatzName,
                                                               jetztSchon.isEmpty() ? gerichtswechselText()
                                                               : letzteRunde() ? tr("Das ist die letzte Runde, der Ersatz wertet nur noch, falls eine Stichrunde folgt.") + QLatin1Char(' ') + jetztSchon
                                                                                    : tr("Der Ersatz wertet ab der nächsten Runde.") + QLatin1Char(' ') + jetztSchon),
                         tr("Ersatz einsetzen"))) {
        return;
    }
    if (ersetzen->isChecked()) {
        if (neueR)
            m_k.v->wertungsrichter.push_back(*neueR);
        const int neuId = neueR ? neueR->id : kandidat->currentData().toInt();
        if (!ersetzeWertungsrichter(wer, neuId, grund->text().trimmed(), bestaetigt->isChecked(), laufendeRunde,
                                   entschieden->text().trimmed()) && neueR)
            std::erase_if(m_k.v->wertungsrichter, [neuId](const Wertungsrichter &w) { return w.id == neuId; }); // nichts bleibt zurück
    } else
        wertungsrichterFaelltAus(wer, grund->text().trimmed(), weiter->isChecked(), laufendeRunde);
    fokusErfassung();
}

bool AblaufSeite::bestaetigeGenehmigung(const QString &durch)
{
    Turnier *t = turnier();
    const QString d = durch.trimmed();
    if (!t || d.isEmpty())
        return false;
    bestaetigeGenehmigungWrZahl(*t, jetzt(), d.toStdString(), regelnDesTurniers(*m_k.v, *t));
    geaendert();
    aktualisiere();
    return true;
}

std::string AblaufSeite::streicheInDieserRunde(int wrId)
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r)
        return {};
    const bool summen = r->eingabeart == Eingabeart::Kreuzsumme && r->maske != Eingabemaske::Summenzettel && erfassungsart(*r) == Erfassungsart::Kreuze;
    if (!r->beendet.empty() || !streicheAusLaufenderRunde(*t, t->ablauf.runde, wrId))
        return {};
    unterlagenVeraltet(*t);
    const int rest = static_cast<int>(effektiveWertungsrichter(*t, *r).size()) - static_cast<int>(istAjsRunde(*r) ? r->ajs.ausgefallen.size() : 0);
    std::string text = satz(". Seine Wertungen in dieser Runde (%1) sind gestrichen; sie wird mit den verbliebenen %2 Wertungsrichtern zu Ende "
                            "gewertet (Entscheidung der Turnierleitung).", rundenName(*t, t->ablauf.runde), rest);
    if (summen)
        text += satz(" Die Kreuzsummen dieser Runde wurden geleert und ohne seinen Zettel neu eingegeben.");
    return text;
}

bool AblaufSeite::streicheWertungsrichter(int wrId, const QString &begruendung)
{
    Turnier *t = turnier();
    if (!t)
        return false;
    const Wertungsrichter *w = findeWertungsrichter(*m_k.v, wrId);
    const std::string gestrichen = streicheInDieserRunde(wrId);
    if (gestrichen.empty()) {
        meldung(tr("Wertungsrichter fällt aus"), tr("Weiterwerten mit den verbliebenen Wertungsrichtern ist nicht möglich: Es braucht "
                                                    "mindestens %1.").arg(kMindestWertungsrichter));
        return false;
    }
    vermerke(*t, jetzt(), "Wertungsgericht", satz("Wertungsrichter %1 fällt auch in der laufenden Runde aus", w ? w->kennung + " " + w->name : std::to_string(wrId))
                                                 + (begruendung.isEmpty() ? "" : ": " + begruendung.toStdString()) + gestrichen);
    geaendert();
    aktualisiere();
    return true;
}

// Für den Turnierbericht, vor dem Wechsel zu fragen.
static std::string stichrundeOhneIhn(const Turnier &t, int wrId)
{
    const int i = stichrundeOhneWertungsrichter(t, wrId);
    return i < 0 ? std::string()
                 : satz(" Seine Wertungen in der laufenden Stichrunde sind gestrichen; sie wird mit den verbliebenen %1 Wertungsrichtern zu Ende gewertet.",
                        richterDerStichrunde(t, t.stichrunden[static_cast<std::size_t>(i)]).size() - 1);
}

bool AblaufSeite::ersetzeWertungsrichter(int altId, int neuId, const QString &begruendung, bool chairpersonBestaetigt, bool auchLaufendeRunde,
                                         const QString &entschiedenVon)
{
    Turnier *t = turnier();
    if (!t)
        return false;
    const Regelwerk &fassung = regelnDesTurniers(*m_k.v, *t);
    const Funktionaer *cp = t->rollen.chairmanId ? findeFunktionaer(*m_k.v, t->rollen.chairmanId) : nullptr;
    const Ersatzpruefung e = pruefeWertungsrichterErsatz(turnierHatBegonnen(*t), cp != nullptr, fassung);
    const bool ohneChair = e.regel == Ersatzregel::OhneChairperson;
    if (ohneChair && (entschiedenVon.trimmed().isEmpty() || begruendung.trimmed().isEmpty())) {
        meldung(tr("Ersatzwertungsrichter"), regelsatz(e.text));
        return false;
    }
    if (e.regel == Ersatzregel::NurDurchChairperson && (!chairpersonBestaetigt || begruendung.trimmed().isEmpty())) {
        meldung(tr("Ersatzwertungsrichter"), regelsatz(e.text));
        return false;
    }
    const Wertungsrichter *alt = findeWertungsrichter(*m_k.v, altId);
    const Wertungsrichter *neu = findeWertungsrichter(*m_k.v, neuId);
    // Das künftige Wertungsgericht wie vor dem Start prüfen (D 8.3.3 u. a.): Einsetzen bleibt möglich, mit Vermerk.
    std::string verstoesse;
    QStringList zeilen;
    if (neu)
        for (const std::string &x : verstoesseNachErsatz(*m_k.v, *t, kontext(), altId, neuId)) {
            verstoesse += (verstoesse.empty() ? "" : "; ") + x;
            zeilen << regelsatz(x);
        }
    if (!verstoesse.empty()
        && !frage(tr("Ersatzwertungsrichter"), tr("Mit diesem Ersatz passt das Wertungsgericht nicht zu den Regeln:\n\n%1\n\n"
                                                  "Trotzdem einsetzen? Der Verstoß wird im Turnierbericht vermerkt.")
                                                   .arg(zeilen.join(u'\n')), tr("Trotzdem einsetzen")))
        return false;
    const bool begonnen = turnierHatBegonnen(*t);
    const bool abDieser = gerichtswechselAbDieserRunde();
    const std::string stichrunde = stichrundeOhneIhn(*t, altId);
    if (!neu || !setzeErsatzwertungsrichter(*t, altId, neuId,
                                            e.regel == Ersatzregel::NurDurchChairperson ? cp->name
                                            : ohneChair                                 ? entschiedenVon.trimmed().toStdString()
                                                                                        : std::string())) {
        meldung(tr("Ersatzwertungsrichter"), tr("Dieser Ersatz ist nicht möglich (schon im Wertungsgericht?)."));
        return false;
    }
    auto name = [](const Wertungsrichter *w, int id) { return w ? w->kennung + " " + w->name : std::to_string(id); };
    std::string text = begonnen && abDieser
                           ? satz("Ersatzwertungsrichter %1 für %2 ab dieser Runde (%3)", name(neu, neuId), name(alt, altId),
                                  rundenName(*t, t->ablauf.runde))
                       : begonnen
                           ? satz("Ersatzwertungsrichter %1 für %2 ab der nächsten Runde", name(neu, neuId), name(alt, altId))
                           : satz("Ersatzwertungsrichter %1 für %2 ab Turnierbeginn", name(neu, neuId), name(alt, altId));
    if (e.regel == Ersatzregel::NurDurchChairperson)
        text = regelGilt(fassung, Fundstelle::ErsatzDurchChairperson)
                   ? satz("Entscheidung der Chairperson %1 (%2): %3", cp->name, tsoFundstelle(fassung, Fundstelle::ErsatzDurchChairperson), text)
                   : satz("Entscheidung der Chairperson %1: %2", cp->name, text);
    else if (ohneChair)
        text = regelGilt(fassung, Fundstelle::ErsatzDurchChairperson)
                   ? satz("Einsatz nach Turnierbeginn (%1), keine Chairperson benannt (%2). Ersatz entschieden von %3: %4", tsoFundstelle(fassung, Fundstelle::KeinAustauschWertungsrichter),
                          fundstelle(fassung, Fundstelle::ErsatzDurchChairperson), entschiedenVon.trimmed().toStdString(), text)
                   : satz("Keine Chairperson benannt. Ersatz entschieden von %1: %2", entschiedenVon.trimmed().toStdString(), text);
    else if (regelGilt(fassung, Fundstelle::ErsatzBeiTurnierbeginn))
        text += " (" + tsoFundstelle(fassung, Fundstelle::ErsatzBeiTurnierbeginn) + ")";
    if (!begruendung.trimmed().isEmpty())
        text += satz(". Begründung: %1", begruendung.trimmed().toStdString());
    if (!verstoesse.empty())
        text += satz(". Trotz Regelverstoß eingesetzt – %1", verstoesse);
    if (auchLaufendeRunde && !abDieser)
        text += streicheInDieserRunde(altId);
    if (!stichrunde.empty())
        text += "." + stichrunde;
    vermerke(*t, jetzt(), e.regel == Ersatzregel::NurDurchChairperson ? "Chairperson" : "Wertungsgericht", text);
    geaendert();
    aktualisiere(); // auch Zettelleiste und Gruppen: der Wechsel kann schon für diese Runde gelten
    return true;
}

bool AblaufSeite::wertungsrichterFaelltAus(int wrId, const QString &begruendung, bool weiterOhne, bool auchLaufendeRunde)
{
    Turnier *t = turnier();
    if (!t)
        return false;
    const Wertungsrichter *w = findeWertungsrichter(*m_k.v, wrId);
    std::string text = satz("Wertungsrichter %1 fällt aus (%2)", w ? w->kennung + " " + w->name : std::to_string(wrId),
                            rundenName(*t, t->ablauf.runde));
    if (!begruendung.isEmpty())
        text += ": " + begruendung.toStdString();
    if (weiterOhne) {
        const bool abDieser = gerichtswechselAbDieserRunde();
        const std::string stichrunde = stichrundeOhneIhn(*t, wrId);
        if (!nimmWertungsrichterHeraus(*t, wrId)) { // gewertete Runden behalten ihres
            meldung(tr("Wertungsrichter fällt aus"), tr("Weiterwerten mit den verbliebenen Wertungsrichtern ist nicht möglich: Es braucht "
                                                        "mindestens %1.").arg(kMindestWertungsrichter));
            return false;
        }
        const int rest = aktiveWertungsrichter(*t);
        const std::string fs = istBreitensportwettbewerb(*t) ? std::string()
                                                             : tsoFundstelle(regelnDesTurniers(*m_k.v, *t), Fundstelle::KeinAustauschWertungsrichter);
        const std::string gestrichen = auchLaufendeRunde && !abDieser ? streicheInDieserRunde(wrId) : std::string();
        if (!gestrichen.empty())
            text += gestrichen;
        else if (fs.empty()) // WDSF, Breitensport: keine Vorschrift dazu
            text += abDieser ? satz(". Ab dieser Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet.", rest)
                             : satz(". Ab der nächsten Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet.", rest);
        else
            text += abDieser ? satz(". Ab dieser Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet "
                                    "(kein Austausch während des Turniers, %2).", rest, fs)
                             : satz(". Ab der nächsten Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet "
                                    "(kein Austausch während des Turniers, %2).", rest, fs);
        text += stichrunde;
        if (regelnDesTurniers(*m_k.v, *t).verband == "WDSF" || wdsfWettbewerbsnummer(*t) > 0)
            text += satz(" Ohne Ersatz bleibt er bei der WDSF gemeldet, ohne Wertung.");
    } else {
        text += satz(". Vorerst nur vermerkt.");
    }
    vermerke(*t, jetzt(), "Wertungsgericht", text);
    geaendert();
    aktualisiere();
    return true;
}

// B20: Liste so hoch wie ihre Zeilen, ohne inneres Scrollen; jede Zeile bricht bei der jeweiligen Breite um.
void AblaufSeite::passeOffeneAn()
{
    const int breite = m_offen->viewport()->width() > 100 ? m_offen->viewport()->width() : 800;
    int hoehe = 2 * m_offen->frameWidth();
    for (int i = 0; i < m_offen->count(); ++i) {
        auto *eintrag = m_offen->item(i);
        QWidget *zeile = m_offen->itemWidget(eintrag);
        if (!zeile)
            continue;
        const auto *knopfDarin = zeile->findChild<QPushButton *>();
        const int rest = std::max(200, breite - (knopfDarin ? knopfDarin->sizeHint().width() + 8 : 0) - 24);
        const auto *text = zeile->findChild<QLabel *>();
        const int textHoehe = text->fontMetrics().boundingRect(QRect(0, 0, rest, 1000), Qt::TextWordWrap, eintrag->text()).height();
        const int h = std::max({knopfDarin ? knopfDarin->sizeHint().height() + 6 : 0, textHoehe + 8, 34});
        eintrag->setSizeHint(QSize(0, h));
        hoehe += h;
    }
    m_offen->setFixedHeight(std::max(hoehe, 2 * m_offen->frameWidth() + 8));
}

void AblaufSeite::fuelleQualifikation()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || istPlatzierungsrunde(*r))
        return;
    const int ri = t->ablauf.runde;
    const Schnittanalyse a = schnittanalyse(*t, ri, regelnDesTurniers(*m_k.v, *t));
    const bool folgtFinale = folgtKleinesFinale(*t, ri), folgtHoffnung = folgtHoffnungsrunde(*t, ri);
    const int direkt = static_cast<int>(direktQualifizierte(*t, ri).size()); // nur in der Hoffnungsrunde
    const int mindest = mindestschnitt(*t, *r); // 0: In der Hoffnungsrunde ist niemand übrig, eine frühere Wahl gilt nicht mehr
    if (a.vorschlag >= 0 && (r->schnitt < mindest || (mindest == 0 && r->schnitt > 0))) {
        r->schnitt = r->schnittVorschlag = a.optionen[static_cast<size_t>(a.vorschlag)].paare; // Vorschlag vorbelegen
        r->schnittBegruendung.clear(); // wie waehleSchnitt
        geaendert();
    }
    m_fuellt = true;
    const auto zeilen = qualifikationszeilen(*t, ri, r->schnitt, regelnDesTurniers(*m_k.v, *t));
    const int n = static_cast<int>(zeilen.size());
    m_quali->setRowCount(n);
    m_quali->horizontalHeaderItem(2)->setText(starterText(*m_k.v, *t, tr("Paar")));
    const bool summiert = !r->kreuzeAusRunden.empty(); // Diamond Cup: beide Runden zusammen
    m_quali->horizontalHeaderItem(3)->setText(summiert ? tr("Kreuze gesamt") : tr("Kreuze"));
    for (int z = 0; z < n; ++z) {
        const Qualifikationszeile &q = zeilen[static_cast<size_t>(z)];
        const Starter *s = starterMitNummer(*m_k.v, *t, q.startnummer);
        const bool weiter = q.lage == Qualifikationszeile::Lage::Weiter;
        const bool aus = q.lage == Qualifikationszeile::Lage::Ausgeschieden;
        const bool dq = q.lage == Qualifikationszeile::Lage::Disqualifiziert;
        m_quali->setItem(z, 0, fest(qs(platzText(q.platz)), Qt::AlignRight | Qt::AlignVCenter));
        m_quali->setItem(z, 1, fest(QString::number(q.startnummer), Qt::AlignRight | Qt::AlignVCenter));
        m_quali->setItem(z, 2, fest(s ? nameMitSperre(*s) : QString()));
        m_quali->setItem(z, 3, fest(qs(wertungskreuzeText(*t, *r, q.startnummer)), Qt::AlignRight | Qt::AlignVCenter));
        // Ausgang in Worten, nicht nur als Farbe; am Schnitt gleichstehende Paare mit Grund.
        QString ausgang = weiter ? tr("weiter") : aus ? tr("ausgeschieden") : q.lage == Qualifikationszeile::Lage::NichtAngetreten ? tr("nicht angetreten") : dq ? tr("disqualifiziert") : kernText(q.runde);
        if (q.gleichstandAmSchnitt && !folgtHoffnung) // der direkte Schnitt trennt keine Gleichstände
            ausgang = ausgang.isEmpty() ? tr("Gleichstand am Schnitt") : tr("%1 (Gleichstand am Schnitt)").arg(ausgang);
        for (const Rundenausfall &x : r->ausfaelle) // weiter trotz Aufgabe: gehört vor dem Anlegen der Runde gesehen
            if (weiter && x.startnummer == q.startnummer && x.art != Ausfallart::Disqualifikation) {
                const auto &namen = effektiveTaenze(*t, *r);
                const auto d = static_cast<std::size_t>(std::max(0, x.abTanz));
                ausgang = tr("%1 (%2 ab %3)").arg(ausgang, kernText(ausfallName(x.art)), d < namen.size() ? anzeigeTanz(namen[d]) : QString());
            }
        auto *ergebnis = fest(ausgang);
        // Trennt ein (nach einer Korrektur überholter) Schnitt die Gleichstehenden, gilt „alle“ nicht; die Statuszeile sperrt.
        const bool getrennt = std::any_of(zeilen.begin(), zeilen.end(), [&q](const Qualifikationszeile &x) {
            return x.kreuze == q.kreuze && x.lage != q.lage && x.lage != Qualifikationszeile::Lage::Disqualifiziert;
        });
        if (q.gleichstandAmSchnitt && !getrennt && (weiter || aus))
            ergebnis->setToolTip(starterText(*m_k.v, *t, weiter ? tr("Vorgesehen waren %1 Paare. Alle %2 Paare mit %3 Kreuzen kommen weiter.")
                                                                : tr("Vorgesehen waren %1 Paare. Alle %2 Paare mit %3 Kreuzen scheiden aus."))
                                     .arg(zielDerRunde(*r))
                                     .arg(q.gleichstehende)
                                     .arg(q.kreuze));
        m_quali->setItem(z, 4, ergebnis);
        for (int c = 0; c < 5; ++c)
            if (weiter)
                m_quali->item(z, c)->setBackground(markierung(Farbrolle::Erfolg, 45));
    }
    if (summiert)
        m_quali->resizeColumnToContents(3);
    m_quali->resizeColumnToContents(4);
    m_schnittWahl->clear();
    std::vector<int> gezeigt;
    for (const Schnittoption &o : a.optionen) {
        if (std::find(gezeigt.begin(), gezeigt.end(), o.paare) != gezeigt.end())
            continue;
        // beste Einstufung je Paarzahl
        const Schnittoption *beste = &o;
        for (const Schnittoption &p : a.optionen)
            if (p.paare == o.paare && p.zulaessigkeit < beste->zulaessigkeit)
                beste = &p;
        gezeigt.push_back(o.paare);
        const QString ziel = beste->ziel == Rundenziel::Endrunde ? tr("Endrunde") : tr("Zwischenrunde");
        QString eintrag;
        if (folgtFinale)
            eintrag = tr("%1 im Großen Finale, %2 im Kleinen Finale").arg(beste->paare).arg(t->runden[static_cast<size_t>(ri) + 1].startnummern.size());
        else if (folgtHoffnung)
            eintrag = tr("%1 direkt weiter, %2 in der Hoffnungsrunde").arg(beste->paare).arg(t->runden[static_cast<size_t>(ri) + 1].startnummern.size());
        else if (direkt > 0)
            eintrag = tr("%1 Aufsteiger + %2 direkt = %3 → %4 (%5)").arg(beste->paare).arg(direkt).arg(beste->paare + direkt).arg(ziel, regelsatz(zulaessigkeitText(beste->zulaessigkeit)));
        else
            eintrag = starterText(*m_k.v, *t, tr("%1 Paare → %2 (%3)")).arg(beste->paare).arg(ziel, regelsatz(zulaessigkeitText(beste->zulaessigkeit)));
        m_schnittWahl->addItem(eintrag, beste->paare);
        m_schnittWahl->setItemData(m_schnittWahl->count() - 1, regelsatz(beste->begruendung), Qt::ToolTipRole);
    }
    m_schnittWahl->setCurrentIndex(m_schnittWahl->findData(folgtFinale     ? static_cast<int>(direktImGrossenFinale(*t, ri).size())
                                                             : folgtHoffnung ? static_cast<int>(direktQualifizierte(*t, ri + 1).size())
                                                                             : r->schnitt));
    // Mit angelegter Hoffnungsrunde ändert der Dialog beide Zahlen zusammen.
    const bool vorgesehen = hoffnungsrundenangebot(*t, ri, regelnDesTurniers(*m_k.v, *t)).vorgesehen;
    m_schnittWahl->setEnabled(!folgtHoffnung && !folgtFinale && !m_nurAnsicht);
    const Finalangebot finale = finalangebot(*t, ri, regelnDesTurniers(*m_k.v, *t));
    m_finale->setVisible((finale.vorgesehen || folgtFinale) && !folgtHoffnung);
    m_finale->setText(folgtFinale ? tr("Kleines und Großes Finale ändern …") : tr("Kleines und Großes Finale …"));
    m_finale->setEnabled(!m_nurAnsicht);
    m_finaleWeg->setVisible(folgtFinale);
    m_finaleWeg->setEnabled(!m_nurAnsicht);
    // Redance: wenn am Schnitt oder an der verlangten Zahl Paare gleich stehen, oder schon einer angesetzt ist.
    {
        const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
        const int angesetzt = redanceIndex(*t, ri);
        const bool faellig = redanceAmSchnitt(*t, ri, r->zuQualifizieren, regeln).moeglich;
        m_redance->setVisible(!folgtHoffnung && !folgtFinale && (angesetzt >= 0 || faellig));
        m_redance->setText(angesetzt < 0                                                                              ? tr("Redance am Schnitt …")
                           : werteStichrundeImTurnier(*t, t->stichrunden[static_cast<size_t>(angesetzt)], regeln).auswertbar ? tr("Redance am Schnitt ansehen/ändern …")
                                                                                                                             : tr("Redance am Schnitt erfassen …"));
        m_redance->setEnabled(!m_nurAnsicht);
    }
    m_hoffnung->setVisible(vorgesehen && !folgtFinale);
    m_hoffnung->setText(folgtHoffnung ? tr("Hoffnungsrunde ändern …") : tr("Hoffnungsrunde …"));
    m_hoffnung->setEnabled(!m_nurAnsicht);
    m_hoffnungWeg->setVisible(folgtHoffnung);
    m_hoffnungWeg->setEnabled(!m_nurAnsicht);
    m_begruendung->setText(qs(r->schnittBegruendung));
    m_begruendung->setPlaceholderText(regelsatz(tr("Begründung des Turnierleiters (für den Turnierbericht)")));
    // Nur, wo eine Begründung verlangt oder schon eingetragen ist.
    // Mit Hoffnungsrunde steht die Entscheidung dort; hier wird keine Begründung zum Schnitt verlangt.
    // Eine unzulässige Zahl gibt keine Begründung frei; die Statuszeile nennt die zulässigen.
    const int gewaehlt = schnittoption(a, r->schnitt);
    const bool unzulaessig = !folgtHoffnung && !folgtFinale
                             && (gewaehlt < 0 || a.optionen[static_cast<std::size_t>(gewaehlt)].zulaessigkeit == Zulaessigkeit::Unzulaessig);
    const bool begruenden = !unzulaessig
                            && ((!folgtHoffnung && schnittBrauchtBegruendung(a, r->schnitt)) || !r->schnittBegruendung.empty() || m_begruendung->hasFocus());
    m_begruendung->setVisible(begruenden);
    m_begruendungZeile->setVisible(begruenden);
    QString info;
    if (const int o = m_schnittWahl->currentIndex(); o >= 0)
        info = m_schnittWahl->itemData(o, Qt::ToolTipRole).toString();
    // Vorgeschriebenes braucht keine Erklärung; bei einer Wahl hilft die Fundstelle.
    const bool pflicht = gewaehlt >= 0 && a.optionen[static_cast<std::size_t>(gewaehlt)].zulaessigkeit == Zulaessigkeit::Pflicht;
    m_schnittWahl->setToolTip(info);
    m_schnittInfo->setText(info);
    m_schnittInfo->setVisible(!info.isEmpty() && !pflicht);
    if (folgtHoffnung && hoffnungsrundeWeichtAb(*t, ri)) { // nach einer Korrektur: sagen, wo es hängt und wie weiter
        QStringList gleich;
        int kreuze = 0;
        for (const Qualifikationszeile &q : zeilen)
            if (std::any_of(zeilen.begin(), zeilen.end(), [&q](const Qualifikationszeile &x) {
                    return x.kreuze == q.kreuze && (x.lage == Qualifikationszeile::Lage::Weiter) != (q.lage == Qualifikationszeile::Lage::Weiter)
                           && x.lage != Qualifikationszeile::Lage::Disqualifiziert && q.lage != Qualifikationszeile::Lage::Disqualifiziert;
                })) {
                gleich << QString::number(q.startnummer);
                kreuze = q.kreuze;
            }
        const QString wo = gleich.isEmpty() ? tr("Der Schnitt passt nicht mehr zum korrigierten Ergebnis.")
                                            : tr("Der Schnitt passt nicht mehr: Nr. %1 stehen mit %2 Kreuzen gleichauf, sind aber getrennt.")
                                                  .arg(gleich.join(QStringLiteral(", ")))
                                                  .arg(kreuze);
        m_schnittInfo->setText(wo + u' ' + tr("Entweder „Hoffnungsrunde ändern …“ oder „Nächste Runde anlegen“ und die Runde mit Begründung behalten."));
        m_schnittInfo->setVisible(true);
    }
    m_fuellt = false;
}

void AblaufSeite::waehleSchnitt(int paare)
{
    Runde *r = runde();
    if (!r)
        return;
    if (paare != r->schnitt) // die Begründung galt der verworfenen Zahl und stünde sonst im Turnierbericht
        r->schnittBegruendung.clear();
    r->schnitt = paare;
    r->schnittVorschlag = schnittvorschlag();
    geaendert();
    fuelleQualifikation();
    aktualisiereStatus();
}

bool AblaufSeite::legeHoffnungsrundeFest(bool ersetzenBestaetigt)
{
    Turnier *t = turnier();
    if (!t || !runde() || t->ablauf.schritt != Ablaufschritt::Qualifikation || t->ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return false;
    const int ri = t->ablauf.runde;
    const bool vorhanden = ri + 1 < static_cast<int>(t->runden.size());
    std::optional<Hoffnungsrundenwahl> bisher;
    if (folgtHoffnungsrunde(*t, ri)) {
        const Runde &h = t->runden[static_cast<size_t>(ri) + 1];
        bisher = Hoffnungsrundenwahl{static_cast<int>(h.direktWeiter.size()), h.zuQualifizieren};
    }
    const auto wahl = frageHoffnungsrunde(this, *t, ri, regelnDesTurniers(*m_k.v, *t),
                                          [&](const QString &x) { return starterText(*m_k.v, *t, x); }, bisher);
    if (!wahl)
        return false;
    if (vorhanden && !ersetzenBestaetigt
        && !bestaetigeRundenErsetzen(this, m_k, *t, ri + 1, false, tr("Hoffnungsrunde"),
                                     tr("Mit diesen Zahlen wird die Hoffnungsrunde neu angelegt."), m_frage, m_meldung))
        return false;
    t = turnier(); // nach der Sicherung neu holen
    if (!t)
        return false;
    std::string f;
    if (!legeHoffnungsrundeAn(*t, ri, wahl->direkt, wahl->aufsteiger, regelnDesTurniers(*m_k.v, *t), &f)) {
        meldung(tr("Hoffnungsrunde"), regelsatz(f));
        return false;
    }
    if (vorhanden)
        vermerke(*t, jetzt(), "Schnitt", satz("Die schon angelegte Runde nach der %1 wurde verworfen und neu angelegt.", rundenName(*t, ri)));
    vermerke(*t, jetzt(), "Schnitt",
             satz("%1: %2 direkt weiter, %3 in der Hoffnungsrunde, %4 davon kommen weiter.", rundenName(*t, ri), wahl->direkt,
                  t->runden[static_cast<size_t>(ri) + 1].startnummern.size(), wahl->aufsteiger));
    return weiter();
}

bool AblaufSeite::legeFinaleFest(bool ersetzenBestaetigt)
{
    Turnier *t = turnier();
    if (!t || !runde() || t->ablauf.schritt != Ablaufschritt::Qualifikation || t->ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return false;
    const int ri = t->ablauf.runde;
    const bool vorhanden = ri + 1 < static_cast<int>(t->runden.size());
    const int bisher = folgtKleinesFinale(*t, ri) ? static_cast<int>(direktImGrossenFinale(*t, ri).size()) : 0;
    const auto wahl = frageFinale(this, *t, ri, regelnDesTurniers(*m_k.v, *t), [&](const QString &x) { return starterText(*m_k.v, *t, x); }, bisher);
    if (!wahl)
        return false;
    if (vorhanden && !ersetzenBestaetigt
        && !bestaetigeRundenErsetzen(this, m_k, *t, ri + 1, false, tr("Kleines und Großes Finale"),
                                     tr("Mit dieser Aufteilung werden beide Finals neu angelegt."), m_frage, m_meldung))
        return false;
    t = turnier(); // nach der Sicherung neu holen
    if (!t)
        return false;
    std::string f;
    if (!legeFinaleAn(*t, ri, *wahl, regelnDesTurniers(*m_k.v, *t), &f)) {
        meldung(tr("Kleines und Großes Finale"), regelsatz(f));
        return false;
    }
    for (std::size_t i = static_cast<std::size_t>(ri) + 1; i < t->runden.size(); ++i)
        t->runden[i].maske = maskeWieZuletzt(*m_k.v, *t, t->runden[i]);
    if (vorhanden)
        vermerke(*t, jetzt(), "Schnitt", satz("Die schon angelegte Runde nach der %1 wurde verworfen und neu angelegt.", rundenName(*t, ri)));
    vermerke(*t, jetzt(), "Schnitt",
             satz("%1: %2 im Großen Finale, %3 im Kleinen Finale; dessen Sieger tanzt auch das Große.", rundenName(*t, ri), *wahl,
                  t->runden[static_cast<size_t>(ri) + 1].startnummern.size()));
    return weiter();
}

bool AblaufSeite::nimmFinaleWeg()
{
    Turnier *t = turnier();
    if (!t || !folgtKleinesFinale(*t, t->ablauf.runde))
        return false;
    const int ri = t->ablauf.runde;
    if (!bestaetigeRundenErsetzen(this, m_k, *t, ri + 1, false, tr("Kleines Finale zurücknehmen"),
                                  tr("Kleines und Großes Finale werden gelöscht. Die Kreuze dieser Runde bleiben."), m_frage, m_meldung, tr("Finale zurücknehmen")))
        return false;
    t = turnier(); // nach der Sicherung neu holen
    if (!t || !nimmFinaleZurueck(*t, ri, jetzt()))
        return false;
    vermerke(*t, jetzt(), "Schnitt", satz("%1: Kleines und Großes Finale zurückgenommen.", rundenName(*t, ri)));
    geaendert();
    aktualisiere();
    return true;
}

void AblaufSeite::redance()
{
    Turnier *t = turnier();
    Runde *r = runde();
    if (!t || !r || t->ablauf.schritt != Ablaufschritt::Qualifikation || t->ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return;
    const Regelwerk &regeln = regelnDesTurniers(*m_k.v, *t);
    const int ri = t->ablauf.runde;
    const QString titel = tr("Redance am Schnitt");
    int index = redanceIndex(*t, ri);
    if (index >= 0 && stichrundeUeberholt(*t, t->stichrunden[static_cast<size_t>(index)])) {
        if (!frage(titel, tr("Die Kreuze wurden seitdem geändert, der Redance passt nicht mehr und zählt nicht. Entfernen?"), tr("Redance entfernen")))
            return;
        entferneStichrunde(*t, index, jetzt(), satz("Kreuze geändert"));
        geaendert();
        aktualisiere();
        return;
    }
    if (index < 0) {
        const Stichrundenanlass a = redanceAmSchnitt(*t, ri, r->zuQualifizieren, regeln);
        if (!a.moeglich) {
            meldung(titel, regelsatz(a.grund));
            return;
        }
        QStringList nr;
        for (int n : a.startnummern)
            nr << QString::number(n);
        if (!frage(titel, starterText(*m_k.v, *t, tr("Um %1 Plätze in der nächsten Runde stehen %2 Paare mit gleich vielen Kreuzen (Nr. %3). Sie werden "
                                                     "platziert, nach einem Redance oder auf dem Papier (Paper-Redance). Jetzt ansetzen?"))
                              .arg(a.freiePlaetze).arg(a.startnummern.size()).arg(nr.join(QStringLiteral(", "))),
                   tr("Redance ansetzen")))
            return;
        std::string fehler;
        if (!legeStichrundeAn(*t, a, jetzt(), regeln.verband == "TAF" ? "Supervisor" : "Turnierleiter", regeln, &fehler)) {
            meldung(titel, kernText(fehler));
            return;
        }
        geaendert();
        aktualisiere();
        return;
    }
    erfasseStichrunde(index, titel);
    t = turnier();
    r = runde();
    // Der neue Schnitt folgt dem Redance: vorgeschlagen ist jetzt die verlangte Zahl.
    if (t && r && index < static_cast<int>(t->stichrunden.size())
        && werteStichrundeImTurnier(*t, t->stichrunden[static_cast<size_t>(index)], regelnDesTurniers(*m_k.v, *t)).auswertbar)
        if (const int neu = schnittvorschlag(); neu > 0 && neu != r->schnitt) {
            r->schnitt = r->schnittVorschlag = neu;
            r->schnittBegruendung.clear();
            geaendert();
            aktualisiere();
        }
}

bool AblaufSeite::nimmHoffnungsrundeWeg()
{
    Turnier *t = turnier();
    if (!t || !folgtHoffnungsrunde(*t, t->ablauf.runde))
        return false;
    const int ri = t->ablauf.runde;
    if (!bestaetigeRundenErsetzen(this, m_k, *t, ri + 1, false, tr("Hoffnungsrunde zurücknehmen"),
                                  tr("Die Hoffnungsrunde wird gelöscht, mit allen Runden danach. Die Kreuze dieser Runde bleiben."), m_frage, m_meldung, tr("Hoffnungsrunde zurücknehmen")))
        return false;
    t = turnier(); // nach der Sicherung neu holen
    if (!t || !nimmHoffnungsrundeZurueck(*t, ri, jetzt()))
        return false;
    vermerke(*t, jetzt(), "Schnitt", satz("%1: Hoffnungsrunde zurückgenommen.", rundenName(*t, ri)));
    geaendert();
    aktualisiere();
    return true;
}

void AblaufSeite::fuelleEnde()
{
    Turnier *t = turnier();
    if (!t)
        return;
    m_fuellt = true;
    m_zuschauer->setValue(t->ablauf.zuschauer);
    if (m_vorkommnisse->toPlainText().toStdString() != t->ablauf.vorkommnisse)
        m_vorkommnisse->setPlainText(qs(t->ablauf.vorkommnisse));
    m_papierhaft->setChecked(t->ablauf.papierhaft);
    m_unterschrieben->setChecked(t->ablauf.unterschrieben);
    m_unterschrieben->setVisible(t->ablauf.papierhaft);
    // „Wertungszettel bereitgelegt“: offen steht der Punkt mit Knopf in der Liste; der Haken
    // erscheint erst gesetzt (zum Zurücknehmen), sonst stünde dasselbe zweimal da.
    m_eingesandt->setVisible(t->ablauf.zettelZurEinsendung);
    const bool ohneEsv = !meldetAnEsv(*t);
    // „papierhaft“ ist TSO D 7.2, also nur beim DTV, auch wenn die Datei an die ESV geht.
    m_papierhaft->setVisible((!ohneEsv && verbandDesTurniers(*t) == Verband::DTV) || t->ablauf.papierhaft);
    m_eingesandt->setChecked(t->ablauf.zettelZurEinsendung);
    m_genehmigt->setChecked(t->ablauf.abweichungGenehmigt);
    // B14: Nachweis nur, wenn eine Genehmigung nötig war (oder schon vermerkt ist);
    // der Haken kommt aus der Prüfung vor dem Start (dasselbe Feld).
    {
        const bool noetig = wertungsrichterzahlImTurnier(*m_k.v, *t, kontext()).status == WrZahl::GenehmigungNoetig;
        m_genehmigt->setVisible(noetig || t->ablauf.abweichungGenehmigt);
        const QString durch = qs(t->ablauf.genehmigungDurch).trimmed();
        const int fuer = t->ablauf.genehmigteZahl;
        m_genehmigt->setText(durch.isEmpty() ? tr("Abweichende Zahl der Wertungsrichter genehmigt")
                             : fuer > 0      ? tr("Abweichende Zahl von %1 Wertungsrichtern genehmigt (%2)").arg(fuer).arg(durch)
                                             : tr("Abweichende Zahl der Wertungsrichter genehmigt (%1)").arg(durch));
        m_genehmigt->setToolTip(tr("Aus der Prüfung vor dem Start übernommen (%1).")
                                    .arg(qs(genehmigungsFundstelle(*t, regelnDesTurniers(*m_k.v, *t)))));
    }
    m_esvDatei->setText(t->ablauf.zustand == Ablaufzustand::Ausgefallen ? tr("ESV-Ausfallmeldung speichern …")
                                                                        : tr("ESV-Ergebnisdatei speichern …"));
    m_offen->clear();
    const Ablaufkontext k = kontext();
    const Abschlusslage lage = abschlusslageImTurnier(*m_k.v, *t, k.abschluss);
    const auto offen = offeneAbschlusspunkte(lage);
    const bool zu = t->ablauf.zustand == Ablaufzustand::Abgeschlossen;
    // Die ESV-Datei steht als offener Punkt mit Knopf in der Liste; der Knopf unten kommt
    // erst danach (erneut speichern), sonst stünde er doppelt da.
    const bool esvOffen = std::any_of(offen.begin(), offen.end(), [](const Abschlusspunkt &p) {
        return p.aktion == Abschlussaktion::EsvDatei && p.turnierId == 0;
    });
    m_esvDatei->setVisible(!esvOffen && !ohneEsv);
    // Nur was offen ist, je mit passender Aktion.
    for (const Abschlusspunkt &p : offen) {
        auto *i = new QListWidgetItem(regelsatz(p.text), m_offen);
        i->setFlags(Qt::ItemIsEnabled);
        i->setData(Qt::UserRole, static_cast<int>(p.aktion));
        QString aktion;
        switch (p.aktion) {
        case Abschlussaktion::Ergebnisliste: aktion = tr("Ergebnisliste erstellen …"); break;
        case Abschlussaktion::Turnierbericht: aktion = tr("Turnierbericht erstellen …"); break;
        case Abschlussaktion::Unterschriften: aktion = tr("Als unterschrieben vermerken"); break;
        case Abschlussaktion::Wertungszettel: aktion = tr("Als bereitgelegt vermerken"); break;
        case Abschlussaktion::EsvDatei: aktion = tr("ESV-Ergebnisdatei speichern …"); break;
        case Abschlussaktion::Wertungsgericht:
            // Nach gewerteten Runden bleibt das Gericht; berichtigen lassen sich nur die Angaben zu den Personen.
            if (!p.korrigierbar ? !!m_k.wertungsrichterStammdaten : !!m_k.wertungsrichterZuteilen)
                aktion = p.korrigierbar ? tr("Wertungsgericht prüfen …") : tr("Angaben der Wertungsrichter …");
            break;
        case Abschlussaktion::Turnierleitung:
            if (m_k.turnierleitungEintragen)
                aktion = tr("Turnierleitung eintragen …");
            break;
        case Abschlussaktion::Keine: break;
        }
        const bool mitKnopf = !aktion.isEmpty() && !(zu && p.aktion != Abschlussaktion::EsvDatei); // die Datei lässt sich auch danach speichern
        // Text und Knopf in einer deckenden Zeile: der Text bricht um, statt unter dem Knopf
        // zu verschwinden (der Eintrag behält seinen Text für Vorlesehilfen).
        auto *zeile = new QWidget(m_offen);
        zeile->setAutoFillBackground(true);
        zeile->setBackgroundRole(QPalette::Base);
        auto *zl = new QHBoxLayout(zeile);
        zl->setContentsMargins(abstand::kEng, 0, abstand::kEng, 0);
        auto *text = new QLabel(i->text(), zeile);
        text->setTextFormat(Qt::PlainText);
        text->setWordWrap(true);
        zl->addWidget(text, 1);
        QPushButton *b = nullptr;
        if (mitKnopf) {
            b = knopf(aktion, zeile);
            b->setAccessibleDescription(regelsatz(p.text));
            setzeHauptaktion(b, zu); // nach dem Abschluss das Einzige, was noch fehlt
            zl->addWidget(b);
        }
        m_offen->setItemWidget(i, zeile);
        if (!b)
            continue;
        const Abschlussaktion art = p.aktion;
        const bool zuteilung = p.korrigierbar;
        const int fuer = p.turnierId ? p.turnierId : t->id;
        connect(b, &QPushButton::clicked, this, [this, art, zuteilung, fuer] {
            switch (art) {
            case Abschlussaktion::Ergebnisliste: zeigeListe(Liste::Ergebnisliste); return;
            case Abschlussaktion::Turnierbericht: zeigeListe(Liste::Turnierbericht); return;
            case Abschlussaktion::Unterschriften: m_unterschrieben->setChecked(true); return;
            case Abschlussaktion::Wertungszettel: m_eingesandt->setChecked(true); return;
            case Abschlussaktion::EsvDatei:
                if (const auto i = std::ranges::find(m_k.v->turniere, fuer, &Turnier::id); m_k.esvDatei && i != m_k.v->turniere.end()) {
                    m_k.esvDatei(static_cast<int>(i - m_k.v->turniere.begin()), false);
                    auffrischen();
                }
                return;
            case Abschlussaktion::Wertungsgericht:
                if (const auto &oeffne = zuteilung ? m_k.wertungsrichterZuteilen : m_k.wertungsrichterStammdaten)
                    oeffne(m_turnier);
                return;
            case Abschlussaktion::Turnierleitung:
                if (m_k.turnierleitungEintragen)
                    m_k.turnierleitungEintragen(m_turnier);
                return;
            case Abschlussaktion::Keine: return;
            }
        }, Qt::QueuedConnection); // die Aktion baut die Liste samt diesem Knopf neu auf
    }
    passeOffeneAn();
    m_offen->setVisible(m_offen->count() > 0);
    m_wiederOeffnen->setVisible(zu);
    m_trotzdem->setVisible(!zu && !offen.empty());
    for (QWidget *w : std::initializer_list<QWidget *>{m_zuschauer, m_vorkommnisse, m_papierhaft, m_eingesandt, m_genehmigt}) // unterschrieben wird auch danach noch
        w->setEnabled(!zu);
    m_fuellt = false;
}

// --- Weiter / Zurück ------------------------------------------------------------

bool AblaufSeite::weiter()
{
    Turnier *t = turnier();
    if (!t)
        return false;
    if (!weiterGesperrt(*m_k.v, *t, kontext()).empty())
        return false;
    const int ri = t->ablauf.runde;
    // Automatischer Export erst, wenn die Runde entschieden ist (nächste Runde
    // angelegt), das Endrundenergebnis feststeht oder das Turnier abgeschlossen ist.
    const Ablaufschritt schritt = t->ablauf.schritt;
    const bool veroeffentlichen = schritt == Ablaufschritt::Qualifikation || schritt == Ablaufschritt::Endrundenergebnis
                                  || schritt == Ablaufschritt::Turnierende;
    const int id = t->id;
    // Sperren (kern/paarsperre.h), die gesetzt oder aufgehoben wurden, während dieser Rechner das Turnier bearbeitete.
    if (schritt == Ablaufschritt::Rundenermittlung)
        if (const Sperrabgleich e = gleicheSperrenAb(*m_k.v, *t, jetzt()); !e.leer()) {
            geaendert();
            aktualisiere();
            QStringList zeilen;
            for (int nr : e.herausgenommen)
                zeilen << tr("Nr. %1 ist vorläufig gesperrt und tritt nicht an.").arg(nr);
            for (int nr : e.wiederDabei)
                zeilen << tr("Nr. %1 ist nicht mehr gesperrt und tritt wieder an.").arg(nr);
            meldung(tr("Feld der Runde geändert"), zeilen.join(QLatin1Char('\n')) + QStringLiteral("\n\n") + tr("Bitte die Auslosung prüfen, gedruckte Listen neu drucken und dann noch einmal auf „Weiter“."));
            return false;
        }
    if (const bool offen = !offeneNachmeldungen(*t).empty(); !nachmeldungenBestaetigen(this, *m_k.v, *t, jetzt(), m_frage)) {
        return false;
    } else if (offen) {
        geaendert();
    }
    switch (t->ablauf.schritt) {
    case Ablaufschritt::Pruefung:
        // ESV-Zertifizierung 2015, 1.2: Der vergessene Download fällt spätestens beim Turnierstart auf.
        if (esvMeldestandFehlt(*m_k.v, QDate::currentDate())
            && !frage(tr("Finaler Meldestand fehlt"),
                      tr("Die Startliste ist nicht der finale Meldestand der ESV (Stand: %1). Laden Sie ihn vor dem Turnier mit Turnier → „ESV: "
                         "Startliste aktualisieren …“.\n\nTrotzdem beginnen?")
                          .arg(esvMeldestandText(m_k.v->esv.status)),
                      tr("Turnier beginnen")))
            return false;
        if (const auto abweichend = abweichendeKlassen(*m_k.v, *t); !abweichend.empty()) {
            // Wortlaut vorgegeben (docs/anforderungen-dtv.md 2.7)
            QStringList paare;
            for (int nr : abweichend) {
                const Starter *s = starterMitNummer(*m_k.v, *t, nr);
                paare << QStringLiteral("%1 %2").arg(nr).arg(s ? paarName(*s) : QString());
            }
            if (!frage(tr("Startberechtigung prüfen"),
                       tr("Folgende Paare haben in Ihrem Startbuch eine abweichende Klassenangabe:\n%1\nBitte prüfen Sie, ob noch "
                          "Laufzetteldaten nicht eingetragen wurden oder das \"Sieger\"-Flag vergessen wurde. Ist dies beides nicht der "
                          "Fall, so müssen Sie ggf. den Start einzelner Paare ablehnen.")
                           .arg(paare.join(QLatin1Char('\n'))),
                       tr("Turnier beginnen")))
                return false;
        }
        // Digital aufgestellt wird erst zur Runde; dann prüft der Schritt davor.
        if (!(t->runden.empty() && hatDigitaleAufstellung(*m_k.v, *t)) && !aufstellungGeprueft(0))
            return false;
        beginneTurnier(*t, jetzt());
        break;
    case Ablaufschritt::Checkin: {
        if (rundenOhneCheckin(*t)) { // keine Anwesenheit erfasst: kein Anlass, die Runden zu ersetzen
            schrittWeiter(*t);
            break;
        }
        const bool nurAnwesende = annahmen().nurAnwesendeInErsteRunde;
        Turnier ohne = *t; // Gesperrte tanzen nicht mit und zählen nicht für Rundenart und Kreuze
        lasseGesperrteAus(*m_k.v, ohne, nurAnwesende, regelnDesTurniers(*m_k.v, *t));
        const auto nummern = nummernErsteRunde(ohne, nurAnwesende), alle = nummernErsteRunde(*t, nurAnwesende);
        const bool neu = t->runden.empty();
        // Nach der Auslosung gesperrt: Eine schon gewertete Runde bleibt, eine leere wird mit der richtigen Zahl neu angelegt.
        // Die erste Runde führt das Starterfeld, ohne Freilose und Sternchenpaare (G-A12).
        const auto feld = starterfeldErsteRunde(ohne, nurAnwesende, regelnDesTurniers(*m_k.v, *t));
        const bool nurSperre = !neu && t->runden.front().startnummern == starterfeldErsteRunde(*t, nurAnwesende, regelnDesTurniers(*m_k.v, *t));
        const int starter = static_cast<int>(feld.size());
        if (const int offen = nurAnwesende ? offeneAnwesenheiten(*t, regelnDesTurniers(*m_k.v, *t)) : 0; neu && offen > 0
            && !frage(tr("Erste Runde"),
                      starterText(*m_k.v, *t, offen == 1 ? tr("1 Paar ist noch offen. Runde mit %1 Paaren anlegen?").arg(starter)
                                                         : tr("%1 Paare sind noch offen. Runde mit %2 Paaren anlegen?").arg(offen).arg(starter)),
                      tr("Runde anlegen")))
            return false;
        if (neu || (t->runden.front().startnummern != feld && !(nurSperre && erfassteWertungen(t->runden.front()) > 0))) {
            // Wie im Reiter „Runden“: Zahl der Wertungen nennen, vorher sichern, Vorgabe „Nein“.
            if (!neu
                && !bestaetigeRundenErsetzen(this, m_k, *t, 0, true, tr("Erste Runde"),
                                             starterText(*m_k.v, *t, nurSperre ? tr("Gesperrte Paare tanzen nicht mit. Die erste Runde wird mit %1 Paaren neu angelegt.")
                                                                               : tr("Die Anwesenheit hat sich geändert. Die erste Runde "
                                                                                    "wird mit %1 Paaren neu angelegt."))
                                                 .arg(starter),
                                             m_frage, m_meldung))
                return false;
            t = turnier(); // nach der Sicherung neu holen
            if (!t)
                return false;
            QString f;
            if (!legeErsteRundeMitDialogAn(this, *m_k.v, *t, nurAnwesende, regelnDesTurniers(*m_k.v, *t), f)) {
                if (!f.isEmpty())
                    meldung(tr("Erste Runde"), f);
                return false;
            }
            for (Runde &x : t->runden)
                x.maske = maskeWieZuletzt(*m_k.v, *t, x);
        }
        schrittWeiter(*t);
        break;
    }
    case Ablaufschritt::Rundenermittlung:
        if (const std::string offen = losungOhneCheckinOffen(*t, t->runden[static_cast<std::size_t>(ri)]); !offen.empty()
            && !frage(tr("Noch nicht ausgelost"), tr("%1\n\nWurde diese Runde schon getanzt? Dann geht es ohne Auslosung zu den Wertungen. "
                                                     "Bei „Nein“ losen Sie die Runde zuerst aus.").arg(regelsatz(offen)))) {
            if (m_losen->isVisible() && m_losen->isEnabled())
                m_losen->setFocus();
            return false;
        }
        if (!aufstellungGeprueft(ri))
            return false;
        beginneErsteRunde(*t, jetzt());
        schrittWeiter(*t);
        break;
    case Ablaufschritt::Wertung:
        if (ri == 0)
            vermerkeAbweichendeWrZahl(*m_k.v, *t, kontext(), jetzt());
        if (const Runde *r = runde(); r && istAjsRunde(*r) && istAuswahlrunde(*r))
            return ajsDialog(AjsDialogSeite::Ergebnis);
        if (Runde *r = runde(); r && r->beendet.empty())
            r->beendet = jetzt();
        // Korrigierte Wertungen: der alte Schnitt gilt nur, wenn ihn jemand bewusst abweichend gewählt hat.
        if (Runde *r = runde(); r && r->schnittVorschlag > 0 && r->schnitt >= mindestschnitt(*t, *r) && !folgtHoffnungsrunde(*t, ri))
            if (const int neu = schnittvorschlag(); neu > 0 && neu != r->schnittVorschlag) {
                const int vorher = std::exchange(r->schnittVorschlag, neu);
                vermerke(*t, jetzt(), "Schnitt", satz("%1: Nach Korrektur der Wertungen %2 statt %3 Paare vorgeschlagen.", rundenName(*t, ri), neu, vorher));
                if (r->schnitt == vorher && r->schnittBegruendung.empty())
                    r->schnitt = neu;
                else
                    meldung(tr("Schnitt prüfen"), starterText(*m_k.v, *t, tr("Die Wertungen haben sich geändert. Gewählt sind %1 Paare für die nächste "
                                                                               "Runde, der Vorschlag ist jetzt %2.")).arg(r->schnitt).arg(neu));
            }
        schrittWeiter(*t);
        break;
    case Ablaufschritt::Qualifikation: {
        const bool vorhanden = ri + 1 < static_cast<int>(t->runden.size());
        if (vorhanden && folgerundeWeichtAb(*t, ri, t->runden[static_cast<size_t>(ri)].schnitt, regelnDesTurniers(*m_k.v, *t))) {
            const auto wahl = frageFolgerunde(ri, feldDerFolgerunde(*t, ri, t->runden[static_cast<size_t>(ri)].schnitt, regelnDesTurniers(*m_k.v, *t)));
            t = turnier(); // nach der Sicherung neu holen
            if (!t || wahl == Folgerunde::Abbruch)
                return false;
            if (wahl == Folgerunde::Behalten) {
                schrittWeiter(*t);
                break;
            }
            if (folgtHoffnungsrunde(*t, ri)) // neu festlegen; führt selbst weiter
                return legeHoffnungsrundeFest(true);
            if (folgtKleinesFinale(*t, ri))
                return legeFinaleFest(true);
        }
        Runde &r = t->runden[static_cast<size_t>(ri)];
        if (!vorhanden || folgerundeWeichtAb(*t, ri, r.schnitt, regelnDesTurniers(*m_k.v, *t))) {
            std::string f;
            const int paare = r.schnitt;
            // Verlangt der Ablauf (Schema 2) eine Entscheidung der Turnierleitung: Dialog (Schritt 8).
            if (!legeNaechsteRundeMitEntscheidungAn(this, *t, ri, paare, zielFuerSchnitt(*t, ri, paare, regelnDesTurniers(*m_k.v, *t)),
                                                    regelnDesTurniers(*m_k.v, *t), jetzt(), &f, m_frage)) {
                if (!f.empty())
                    meldung(tr("Nächste Runde"), regelsatz(f));
                return false;
            }
            for (std::size_t i = static_cast<std::size_t>(ri) + 1; i < t->runden.size(); ++i)
                if (istPlatzierungsrunde(t->runden[i])) // Kreuzrunden folgen der Vorrunde
                    t->runden[i].maske = maskeWieZuletzt(*m_k.v, *t, t->runden[i]);
            const Runde &rr = t->runden[static_cast<size_t>(ri)];
            if (vorhanden)
                vermerke(*t, jetzt(), "Schnitt", satz("Die schon angelegte Runde nach der %1 wurde verworfen und neu angelegt.", rundenName(*t, ri)));
            const std::string ziel = zielDerGewaehlten(*t, ri), &grund = rr.schnittBegruendung;
            const auto direkt = direktQualifizierte(*t, ri).size();
            vermerke(*t, jetzt(), "Schnitt",
                     direkt > 0 ? (grund.empty() ? satz("%1: %2 Aufsteiger, mit %3 direkt Qualifizierten weiter in %4.", rundenName(*t, ri), paare, direkt, ziel)
                                                 : satz("%1: %2 Aufsteiger, mit %3 direkt Qualifizierten weiter in %4 – %5", rundenName(*t, ri), paare, direkt, ziel, grund))
                     : grund.empty() ? satz("%1: %2 Paare weiter in %3.", rundenName(*t, ri), paare, ziel)
                                     : satz("%1: %2 Paare weiter in %3 – %4", rundenName(*t, ri), paare, ziel, grund));
        }
        schrittWeiter(*t);
        break;
    }
    case Ablaufschritt::Endrundenergebnis:
        // Der Sieger des Kleinen Finales kommt ins Große; nach einer Korrektur gegebenenfalls ein anderer.
        if (siegerFehltImGrossenFinale(*t, ri)) {
            const Runde &gross = t->runden[static_cast<size_t>(ri) + 1];
            const bool gewertet = erfassteWertungen(gross) > 0;
            if (gewertet
                && !bestaetigeRundenErsetzen(this, m_k, *t, ri + 1, false, tr("Großes Finale"),
                                             tr("Der Sieger des Kleinen Finales hat sich geändert. Das Große Finale bekommt ein anderes Feld, seine Wertungen fallen weg."),
                                             m_frage, m_meldung))
                return false;
            t = turnier(); // nach der Sicherung neu holen
            if (!t)
                return false;
            trageSiegerInsGrosseFinale(*t, ri, jetzt());
        }
        if (Runde *r = runde(); r && r->beendet.empty())
            r->beendet = jetzt();
        schrittWeiter(*t);
        break;
    case Ablaufschritt::Turnierende: {
        if (!frage(tr("Turnier abschließen"), tr("Das Turnier abschließen? Korrekturen sind danach nur über "
                                                 "„Turnier wieder öffnen“ möglich (mit Vermerk).") + ohneRundeHinweis(*t) + netzhinweis(), tr("Turnier abschließen")))
            return false;
        schliesseTurnierAb(*t, jetzt());
        vermerke(*t, jetzt(), "Abschluss", satz("Turnier abgeschlossen."));
        break;
    }
    }
    if (t->ablauf.schritt == Ablaufschritt::Rundenermittlung)
        gleicheSperrenAb(*m_k.v, *t, jetzt()); // neue Runde: Gesperrte treten nicht an
    geaendert();
    aktualisiere();
    if (veroeffentlichen && m_k.rundeAbgeschlossen)
        m_k.rundeAbgeschlossen(id);
    return true;
}

bool AblaufSeite::beginneMitErsterRunde(int index, QString *grund)
{
    m_turnier = index;
    const auto gesperrt = [this, grund](const Turnier &x) {
        const std::string s = weiterGesperrt(*m_k.v, x, kontext());
        if (!s.empty() && grund)
            *grund = regelsatz(s) + QStringLiteral("\n\n") + tr("Bitte im Turnierfenster im Reiter „Check-in“ erledigen; dort beginnt das Turnier.");
        return !s.empty();
    };
    Turnier *t = turnier();
    if (!t || !t->runden.empty())
        return false;
    if (t->ablauf.zustand != Ablaufzustand::Laeuft)
        t->ablauf.schritt = Ablaufschritt::Pruefung;
    if (t->ablauf.schritt == Ablaufschritt::Pruefung && (gesperrt(*t) || !weiter()))
        return false;
    t = turnier();
    if (!t)
        return false;
    if (std::none_of(t->meldungen.begin(), t->meldungen.end(), [](const Meldung &m) { return startet(m) && m.anwesenheit != Anwesenheit::Offen; })) {
        // Alles, was `weiter` noch fragt oder sperrt, vor dem Anlegen: Danach stünde die Runde schon da.
        Turnier probe = *t;
        probe.runden.emplace_back();
        if (gesperrt(probe))
            return false;
        if (!offeneNachmeldungen(*t).empty()) {
            if (!nachmeldungenBestaetigen(this, *m_k.v, *t, jetzt(), m_frage))
                return false;
            geaendert();
            t = turnier();
            if (!t)
                return false;
        }
        QString f;
        if (!legeErsteRundeMitDialogAn(this, *m_k.v, *t, false, regelnDesTurniers(*m_k.v, *t), f)) {
            if (grund)
                *grund = f;
            return false;
        }
        for (Runde &x : t->runden)
            x.maske = maskeWieZuletzt(*m_k.v, *t, x);
    }
    t = turnier();
    return t && !gesperrt(*t) && weiter();
}

// Absatz für die Rückfrage am Turnierende: wer anwesend war und nie in eine Runde kam. Leer, wenn es niemanden gibt.
QString AblaufSeite::ohneRundeHinweis(const Turnier &t) const
{
    QStringList l;
    for (int nr : anwesendOhneRunde(t))
        if (const Starter *s = starterMitNummer(*m_k.v, t, nr); !s || !s->gesperrt)
            l << QString::number(nr);
    return l.isEmpty() ? QString()
                       : QStringLiteral("\n\n") + tr("Als anwesend eingecheckt, aber in keiner Runde: Nr. %1. Im Turnierbericht und in der Meldung an den Verband "
                                                     "gilt das als „fehlt entschuldigt“. Stimmt das nicht, bitte erst die Anwesenheit ändern.").arg(l.join(QStringLiteral(", ")));
}

bool AblaufSeite::schliesseTrotzdemAb(const QString &begruendung)
{
    Turnier *t = turnier();
    if (!t || t->ablauf.schritt != Ablaufschritt::Turnierende || t->ablauf.zustand == Ablaufzustand::Abgeschlossen
        || t->ablauf.zustand == Ablaufzustand::Ausgefallen || begruendung.trimmed().isEmpty())
        return false;
    const auto offen = offenePunkteImTurnier(*m_k.v, *t, kontext().abschluss);
    if (offen.empty())
        return false; // regulärer Abschluss über „Turnier abschließen“
    if (!frage(tr("Trotzdem abschließen"),
               (offen.size() == 1 ? tr("1 Punkt ist noch offen.") : tr("%1 Punkte sind noch offen.").arg(offen.size()))
                   + QStringLiteral(" ")
                   + tr("Das Turnier trotzdem abschließen? Die offenen Punkte und die Begründung werden im "
                        "Turnierbericht vermerkt; Korrekturen danach nur über „Turnier wieder öffnen“.") + ohneRundeHinweis(*t) + netzhinweis(),
               tr("Trotzdem abschließen")))
        return false;
    const bool berichtWarDa = t->ablauf.berichtErstellt, unterschrieben = t->ablauf.unterschrieben;
    if (!schliesseTurnierTrotzdemAb(*t, jetzt(), begruendung.toStdString(), offen))
        return false;
    t->ablauf.berichtErstellt = t->ablauf.unterschrieben = false; // Begründung und offene Punkte stehen im bisherigen Ausdruck noch nicht
    const int id = t->id;
    geaendert();
    aktualisiere();
    if (m_k.rundeAbgeschlossen)
        m_k.rundeAbgeschlossen(id);
    if (berichtWarDa
        && frage(tr("Turnierbericht"),
                 unterschrieben ? tr("Die offenen Punkte und die Begründung stehen jetzt im Turnierbericht. Auf dem schon unterschriebenen fehlen sie: "
                                     "bitte neu drucken und noch einmal unterschreiben lassen.\n\nJetzt neu anzeigen und drucken?")
                                : tr("Die offenen Punkte und die Begründung stehen jetzt im Turnierbericht. Auf einem schon gedruckten "
                                     "fehlen sie.\n\nJetzt neu anzeigen und drucken?"),
                 tr("Turnierbericht anzeigen …")))
        zeigeListe(Liste::Turnierbericht);
    return true;
}

void AblaufSeite::zurueck()
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (m_nurAnsicht) {
        meldeNurAnsicht();
        return;
    }
    schrittZurueck(*t);
    geaendert();
    aktualisiere();
}

bool AblaufSeite::storniere()
{
    Turnier *t = turnier();
    if (!t)
        return false;
    if (m_nurAnsicht) {
        meldeNurAnsicht();
        return false;
    }
    const int ab = stornoAb(*t);
    if (ab < 0)
        return false;
    QStringList namen;
    for (int i = ab; i < static_cast<int>(t->runden.size()); ++i)
        namen << anzeigeRunde(*m_k.v, *t, i);
    const QString danach = ab == 0 ? tr("Danach stehen Sie wieder im Check-in und legen die erste Runde neu fest.")
                                   : tr("Danach stehen Sie wieder nach der Runde „%1“ und wählen neu.").arg(anzeigeRunde(*m_k.v, *t, ab - 1));
    if (!bestaetigeRundenErsetzen(this, m_k, *t, ab, ab == 0, tr("Runde stornieren"),
                                  tr("Storniert wird: %1.").arg(namen.join(QStringLiteral(", "))) + QLatin1Char(' ') + danach, m_frage, m_meldung,
                                  namen.size() == 1 ? tr("Runde stornieren") : tr("Runden stornieren")))
        return false;
    t = turnier(); // nach der Sicherung neu holen
    if (!t || !storniereRunde(*t, jetzt()))
        return false;
    geaendert();
    aktualisiere();
    return true;
}

// --- Unterlagen ---------------------------------------------------------------------

void AblaufSeite::zeigeListe(Liste liste, int ri)
{
    Turnier *t = turnier();
    if (!t)
        return;
    const QList<Dokument> docs{erzeuge(*m_k.v, druckauftrag(liste, m_turnier, ri))};
    if (!docs.front().fehler.isEmpty()) {
        meldung(kernText(listenName(liste)), tr("Die Unterlage lässt sich noch nicht drucken:\n\n%1").arg(kernText(docs.front().fehler)));
        return;
    }
    if (liste == Liste::Turnierbericht)
        t->ablauf.berichtErstellt = true;
    if (liste == Liste::Ergebnisliste)
        t->ablauf.ergebnislisteErstellt = true;
    geaendert();
    if (m_k.vorschau)
        m_k.vorschau(docs);
    aktualisiereStatus();
    if (t->ablauf.schritt == Ablaufschritt::Turnierende)
        fuelleEnde();
}

void AblaufSeite::druckeUnterlage(const Unterlage &u, Vorschauweg weg)
{
    Turnier *t = turnier();
    if (!t)
        return;
    const int code = u.code;
    const int ri = u.runde;
    QList<Dokument> docs;
    if (code == kStartnummern) {
        StartnummernDialog d(*m_k.v, m_turnier, this);
        const bool ok = fuehreAus(d);
        if (d.uebernimm(*m_k.v, ok)) // Layouts aus dem Designer, gewähltes Layout
            geaendert();
        if (!ok)
            return;
        docs << startnummern(*m_k.v, d.auftrag());
    } else if (code == kUrkunden) {
        UrkundenDialog d(*m_k.v, m_turnier, this);
        const bool ok = fuehreAus(d);
        if (d.uebernimm(*m_k.v, ok)) // Darstellung, Layouts je Veranstaltung gespeichert
            geaendert();
        if (!ok)
            return;
        docs << urkunden(*m_k.v, d.auftrag());
    } else if (code == kPaket) {
        docs = unterlagenpaket(*m_k.v, m_turnier, druckSprache());
        if (docs.isEmpty()) {
            meldung(tr("Unterlagenpaket"), tr("Noch keine Unterlagen verfügbar."));
            return;
        }
    } else if (code == kRundenpaket) {
        for (const Unterlage &x : std::as_const(m_unterlagen))
            if (x.code < kStartnummern)
                docs << erzeuge(*m_k.v, druckauftrag(static_cast<Liste>(x.code), m_turnier, x.runde));
    } else {
        const auto liste = static_cast<Liste>(code);
        docs << erzeuge(*m_k.v, druckauftrag(liste, m_turnier, ri));
        if (docs.front().fehler.isEmpty() && ausdruckZaehlt(*t)) {
            if (liste == Liste::Turnierbericht)
                t->ablauf.berichtErstellt = true;
            if (liste == Liste::Ergebnisliste)
                t->ablauf.ergebnislisteErstellt = true;
        }
    }
    for (const Dokument &d : docs)
        if (!d.fehler.isEmpty()) {
            meldung(u.name, tr("Die Unterlage lässt sich noch nicht drucken:\n\n%1").arg(kernText(d.fehler)));
            return;
        }
    if (code == kPaket) {
        t->ablauf.berichtErstellt = true;
        t->ablauf.ergebnislisteErstellt = true;
    }
    geaendert();
    if (const auto &zeige = weg == Vorschauweg::Drucken && m_k.druckvorschau ? m_k.druckvorschau : m_k.vorschau)
        zeige(docs);
    aktualisiereStatus();
    if (t->ablauf.schritt == Ablaufschritt::Turnierende)
        fuelleEnde();
}

} // namespace tz
