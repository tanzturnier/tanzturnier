#include "zetteltabelle.h"

#include "seiten.h"
#include "systemfarben.h"
#include "tanzmaske.h"

#include <QApplication>
#include <QCoreApplication>
#include <QHeaderView>
#include <QKeyEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>

namespace tz {

namespace {
constexpr int kZettelsperre = 400; // ms, so lange gilt ein zweiter Druck auf Eingabe nicht dem nächsten Zettel

// Eine Taste, die ein Zeichen tippt.
bool istZeichen(const QKeyEvent *e)
{
    const QString t = e->text();
    return !t.isEmpty() && t.at(0).isPrint() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
}
} // namespace

// B21: Tastenkürzel der Zettelerfassung für Hinweiszeile und Tooltip.
QString zettelKuerzel()
{
    return QCoreApplication::translate("tz::AblaufSeite",
                                       "Eingabe am letzten Feld = Zettel übernehmen, wenn er stimmt · "
                                       "%1Eingabe = Zettel fertig, nächster Wertungsrichter · Bild ab/auf = Zettel blättern · "
                                       "Alt+Buchstabe = Zettel dieses Wertungsrichters · %1→ = Weiter")
        .arg(strgPlus());
}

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
        setCurrentCell(ersteZeile(), 0);
        if (m_platz)
            waehleErstesLeere();
        else
            mitten = angefangen && geheHinterLetztesKreuz();
    }
    m_gewechselt.start();
    setFocus();
    return mitten;
}

void ZettelTabelle::waehleErstesLeere()
{
    const int erste = ersteZeile();
    const auto leer = [this](int z, int s) { const auto *i = item(z, s); return !i || i->text().isEmpty(); };
    for (auto ziel = std::pair(erste, 0); !leer(ziel.first, ziel.second); setCurrentCell(ziel.first, ziel.second))
        if (ziel = nachbar(1); ziel.first < 0) { // vollständig
            setCurrentCell(erste, 0);
            break;
        }
}

// Angefangener Kreuzzettel: leere Felder sind von „kein Kreuz“ nicht zu unterscheiden, also hinter das letzte Kreuz.
bool ZettelTabelle::geheHinterLetztesKreuz()
{
    const int je = block();
    for (int von = (rowCount() - 1) / je * je; von >= 0; von -= je)
        for (int s = columnCount(); s-- > 0;)
            for (int v = std::min(von + je, rowCount()); v-- > von;)
                if (const int z = verticalHeader()->logicalIndex(v); item(z, s) && item(z, s)->text().startsWith(kKreuzZeichen)) { // „(A)“ allein ist kein Kreuz
                    setCurrentCell(z, s);
                    weiter();
                    m_voll = nachbar(1).first < 0 && currentRow() == z && currentColumn() == s; // Kreuz im letzten Feld: nichts mehr zu tippen
                    return true;
                }
    return false;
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
    if (std::min(currentRow(), currentColumn()) < 0)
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
    if (zettelTaste(e, eingabe))
        return;
    if (currentRow() < 0 || currentColumn() < 0) {
        QTableWidget::keyPressEvent(e);
        return;
    }
    if (feldTaste(e, eingabe) || (m_platz ? platzTaste(e->text()) : kreuzTaste(e)))
        return;
    if (istZeichen(e)) {
        QApplication::beep(); // gilt hier nicht; ohne Ton fehlte die Eingabe unbemerkt
        return;
    }
    QTableWidget::keyPressEvent(e);
}

// Tasten für den ganzen Zettel, unabhängig vom gewählten Feld.
bool ZettelTabelle::zettelTaste(QKeyEvent *e, bool eingabe)
{
    if (e->modifiers() == Qt::AltModifier && e->key() >= Qt::Key_A && e->key() <= Qt::Key_Z && m_kennungen.contains(QChar(e->key()))) {
        emit kennungGewaehlt(QChar(e->key()));
        return true;
    }
    if (eingabe && (e->modifiers() & Qt::ControlModifier)) {
        m_puffer = 0;
        if (!e->isAutoRepeat())
            emit fertigUndWeiter();
        return true;
    }
    if (e->key() == Qt::Key_PageDown || e->key() == Qt::Key_PageUp) {
        m_puffer = 0;
        emit blaettern(e->key() == Qt::Key_PageDown ? 1 : -1);
        return true;
    }
    if (e->key() == Qt::Key_Tab || e->key() == Qt::Key_Backtab) { // wie Eingabe und Rückschritt, übernimmt aber nie
        const auto ziel = nachbar(e->key() == Qt::Key_Tab ? 1 : -1);
        m_puffer = 0;
        if (ziel.first >= 0)
            setCurrentCell(ziel.first, ziel.second);
        else
            QWidget::focusNextPrevChild(e->key() == Qt::Key_Tab);
        return true;
    }
    return false;
}

// Löschen und Bestätigen im gewählten Feld, für Kreuze und Plätze gleich.
bool ZettelTabelle::feldTaste(QKeyEvent *e, bool eingabe)
{
    const std::pair feld(currentRow(), currentColumn());
    if (m_pufferFeld != feld)
        m_puffer = 0; // mit Pfeil oder Maus weitergegangen: die erste Ziffer bleibt als Platz stehen
    if (e->key() == Qt::Key_Backspace) {
        nimmZurueck(feld);
        return true;
    }
    if (m_voll && (e->key() == Qt::Key_Delete || istZeichen(e))) {
        QApplication::beep(); // eine Taste zu viel: verzählt? Das letzte Feld bleibt, wie es ist
        emit zuvielGetippt();
        emit letztesFeld();
        return true;
    }
    if (e->key() == Qt::Key_Delete) {
        eingetragen(0);
        return true;
    }
    if (eingabe) {
        m_puffer = 0; // steht schon im Feld
        if (!amLetztenFeld() && !m_ueberall)
            weiter();
        else if (!e->isAutoRepeat()) // gehaltene Taste übernimmt keinen Zettel
            emit amZettelende();
        return true;
    }
    return false;
}

void ZettelTabelle::nimmZurueck(std::pair<int, int> feld)
{
    if (m_puffer == 0 && m_nachEingabe == feld) // vertippt: zurück zur letzten Eingabe
        if (const auto [vz, vs] = nachbar(-1); vz >= 0)
            setCurrentCell(vz, vs);
    m_puffer = 0;
    m_voll = false;
    trageEin(currentRow(), currentColumn(), 0);
    m_nachEingabe = m_nachEingabe == feld && nachbar(-1).first >= 0 ? std::pair(currentRow(), currentColumn()) : std::pair(-1, -1);
}

bool ZettelTabelle::kreuzTaste(QKeyEvent *e)
{
    const QString t = e->text();
    if (t == QStringLiteral("x") || t == QStringLiteral("X") || t == QStringLiteral("1") || t == QStringLiteral("+")
        || t == QStringLiteral("*")
        || e->key() == Qt::Key_Space) {
        eingetragen(1);
        return true;
    }
    if (t == QStringLiteral("-") || t == QStringLiteral("0") || t == QStringLiteral("/")) {
        eingetragen(0);
        return true;
    }
    return false;
}

bool ZettelTabelle::platzTaste(const QString &t)
{
    const int z = currentRow(), s = currentColumn();
    if (m_lift && (t == QStringLiteral("l") || t == QStringLiteral("L"))) {
        eingetragen(-1);
        return true;
    }
    if (t.size() != 1 || !t.at(0).isDigit())
        return false;
    if (ausgefallen(z, s)) { // mit Maus oder Pfeil gewählt
        QApplication::beep();
        return true;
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
        m_pufferFeld = {z, s};
    }
    return true;
}

} // namespace tz
