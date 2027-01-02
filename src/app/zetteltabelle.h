// Tabelle zum Abtippen eines Wertungszettels (Ablaufseite).
#pragma once

#include "druck/druck.h"

#include <QElapsedTimer>
#include <QTableWidget>

#include <utility>
#include <vector>

namespace tz {

inline const QString kKreuzZeichen = QStringLiteral("✕");

// Tastenkürzel der Zettelerfassung für Hinweiszeile und Tooltip.
QString zettelKuerzel();

// Eingabe eines Wertungszettels: Zeilen = Paare, Spalten = Tänze.
// Kreuzrunde: x, 1, + oder Leertaste setzen das Kreuz, -, 0, / oder Entf
// löschen es. Endrunde: Ziffern tragen den Platz ein (ab 10 Paaren zwei
// Ziffern oder Eingabetaste), L = Lift, Entf löscht; einen Platz, den es
// nicht gibt, nimmt die Tabelle nicht an. Danach geht es zum nächsten Paar,
// nach dem letzten Paar zum ersten des nächsten Tanzes. Der gedruckte Zettel
// ist in druck.h aufgeteilt (zettelaufteilung): Stehen alle Tänze auf einem
// Zettel, läuft die Eingabe in Blöcken zu 15 Paaren, erst alle Tänze des
// Blocks, dann der nächste; hat jeder Tanz seinen Zettel, Tanz für Tanz über
// das ganze Feld. Am letzten Feld bleibt die Auswahl stehen.
// Rücktaste gleich nach einer Eingabe nimmt diese zurück und geht dorthin;
// sonst leert sie das gewählte Feld. Tasten ohne Bedeutung piepen, damit beim
// Abtippen mit Blick aufs Papier keine Eingabe unbemerkt fehlt.
// B5: Strg+Eingabe = Zettel fertig, nächster Wertungsrichter (fertigUndWeiter);
// Bild ab/auf = nächster/voriger Wertungsrichter (blaettern); Eingabe am
// letzten Feld meldet amZettelende.
class ZettelTabelle : public QTableWidget {
    Q_OBJECT
public:
    explicit ZettelTabelle(QWidget *eltern = nullptr);
    void setzeModus(bool platz, int paare) { m_platz = platz; m_paare = paare; }
    // Zeilen in dieser Folge zeigen und durchlaufen (Startfolge bei Einzelvorträgen, wie gedruckt); leer: von oben.
    void setzeZeilenfolge(const std::vector<int> &zeilen);
    void setzeAufteilung(const Zettelaufteilung &a) { m_aufteilung = a; } // ohne: Tanz für Tanz
    const Zettelaufteilung &aufteilung() const { return m_aufteilung; }
    int zettelseite() const;  // Seite des gedruckten Zettels, auf der das gewählte Feld steht (ab 0)
    int zettelseiten() const;
    // Für Tastatur und Selbsttest: Wert eintragen (-1 = Lift, 0 = leer).
    void trageEin(int zeile, int spalte, int wert);
    // Erstes Feld wählen, Fokus setzen, angefangene Zifferneingabe verwerfen. Auf einem halb
    // eingegebenen Platzzettel das erste leere Feld.
    // `angefangen`: auf einem Kreuzzettel hinter das letzte Kreuz; liefert, ob es dort weitergeht.
    bool setzeAnfang(bool angefangen = false);
    // Eingabe übernimmt aus jedem Feld (nach einer berichtigten Abweichung), nicht erst am letzten.
    void setzeUeberallUebernehmen(bool an) { m_ueberall = an; }
    // Anfangsbuchstaben der Wertungsrichter: Alt + Buchstabe holt den Zettel.
    void setzeKennungen(const QString &buchstaben) { m_kennungen = buchstaben; }
    bool voll() const { return m_voll; } // das letzte Feld ist ausgefüllt, die Marke steht darauf
    void setzeLiftErlaubt(bool an) { m_lift = an; } // Stichrunde: kein Lift
    // Kreuzzettel: Zeilen, die auf dem Papier fehlen. Die Marke überspringt sie, sonst rutschten alle folgenden Kreuze.
    void setzeOhneZeile(std::vector<bool> zeilen) { m_ohneZeile = std::move(zeilen); }
    void verlasseAusfall(); // Platzzettel: von einem ausgefallenen Feld zum nächsten
    int papierzeilen() const; // ohne die fehlenden
    int ersteZeile() const; // erste Zeile, die auf dem Papier steht
    int letzteZeile() const; // -1: keine
    bool blattVoll() const { return papierzeilen() % block() == 0; } // eine Zeile mehr stünde auf dem nächsten Blatt

signals:
    void wertGeaendert(int zeile, int spalte, int wert);
    void fertigUndWeiter();
    void blaettern(int richtung);
    void amZettelende();
    void letztesFeld();             // das letzte Feld ist getippt; weitere Werte nimmt der Zettel nicht an
    void kennungGewaehlt(QChar kennung);
    void ungueltigerPlatz(int platz); // nichts eingetragen, die Marke bleibt stehen
    void ohneZeileGetippt(int zeile); // Kreuz in einer Zeile, die auf dem Papier fehlt: nichts eingetragen
    void zuvielGetippt();             // Taste nach dem letzten Feld; danach kommt letztesFeld()

protected:
    bool event(QEvent *e) override; // Alt + Kennbuchstabe vor den Menükürzeln
    void keyPressEvent(QKeyEvent *e) override;
    void paintEvent(QPaintEvent *e) override; // Trennlinie zwischen den Zettelseiten
    void resizeEvent(QResizeEvent *e) override; // eine Meldung unter dem Zettel verdeckt nie das gewählte Feld

private:
    // Feld nach (richtung 1) oder vor (-1) dem gewählten in Zettelfolge; {-1, -1}: keins.
    std::pair<int, int> nachbar(int richtung) const;
    bool ausgefallen(int zeile, int spalte) const;
    bool ohneZeile(int zeile) const { return !m_platz && zeile >= 0 && zeile < static_cast<int>(m_ohneZeile.size()) && m_ohneZeile[static_cast<std::size_t>(zeile)]; }
    void weiter();
    void waehleErstesLeere();      // Platzzettel; vollständig: das erste Feld
    bool geheHinterLetztesKreuz(); // false: kein Kreuz auf dem Zettel
    // Die Taste gehört hierher und ist erledigt; sonst false.
    bool zettelTaste(QKeyEvent *e, bool eingabe);
    bool feldTaste(QKeyEvent *e, bool eingabe);
    bool kreuzTaste(QKeyEvent *e);
    bool platzTaste(const QString &t);
    void nimmZurueck(std::pair<int, int> feld); // Rücktaste
    void eingetragen(int wert); // Wert ins gewählte Feld, dann weiter; Rücktaste nimmt ihn zurück
    bool amLetztenFeld() const { return nachbar(1).first < 0; }
    int block() const { return m_aufteilung.nummern > 0 ? m_aufteilung.block() : std::max(rowCount(), 1); }
    bool m_platz = false;
    int m_paare = 0;
    Zettelaufteilung m_aufteilung;
    std::vector<bool> m_ohneZeile; // je Zeile (Modell)
    int m_puffer = 0;                       // erste Ziffer eines zweistelligen Platzes, steht schon im Feld
    std::pair<int, int> m_pufferFeld{-1, -1};
    bool m_voll = false;     // letztes Feld getippt: eine Taste zu viel darf es nicht überschreiben
    bool m_ueberall = false;
    bool m_lift = true;
    QString m_kennungen;
    QElapsedTimer m_gewechselt; // läuft ab dem Zettelwechsel bis zur ersten Eingabe
    std::pair<int, int> m_nachEingabe{-1, -1}; // Feld, in das die letzte Eingabe weitergesprungen ist
};

} // namespace tz
