// Eingabemaske „alle Wertungsrichter nebeneinander“ im Schritt „Wertungen
// erfassen“ (docs/eingabemasken.md): Zeilen = Paare, Spalten =
// Wertungsrichter. Drei Aufgaben:
//   Kreuze  nach jedem Tanz, Zettel für Zettel; oben die Schnelleingabe, in der
//           nur die Startnummern mit Kreuz getippt werden
//   Plätze  nach jedem Tanz; verdeckt spaltenweise (Zettel für Zettel), offen
//           zeilenweise (Paar für Paar, wie angesagt); daneben die Ausrechnung
//   Summen  nach der Runde: die Kreuzsummen vom Zettel jedes Wertungsrichters
// Die Maske liest das Modell und meldet Eingaben; geändert wird es im Empfänger.
#pragma once

#include "kern/modell.h"
#include "maskeninhalt.h"
#include "papierstand.h"

#include <QElapsedTimer>
#include <QTableWidget>
#include <QWidget>

#include <functional>
#include <utility>
#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;

namespace tz {

class ZettelLeiste;

// Tasten für „Kreuz“ und „kein Kreuz“, in allen Kreuzmasken gleich.
bool istKreuztaste(const QKeyEvent *e);
bool istStrichtaste(const QKeyEvent *e);

// Datenrolle der Zellen, deren Platz im Tanz beim selben Wertungsrichter noch einmal vorkommt (rot, umrandet).
constexpr int kDoppelterPlatz = Qt::UserRole + 1;
void markiereDoppeltenPlatz(QTableWidgetItem *zelle);

// Tastatur wie auf dem Zettel (ablaufseite.h, ZettelTabelle), aber ein Feld je Wertungsrichter.
class MaskenTabelle : public QTableWidget {
    Q_OBJECT
public:
    using Art = Maskenart;
    static constexpr int kLeer = -2, kLift = -1;

    explicit MaskenTabelle(QWidget *eltern = nullptr);
    QSize minimumSizeHint() const override;
    QSize sizeHint() const override { return {QTableWidget::sizeHint().width(), minimumSizeHint().height()}; } // wächst mit dem Platz, sonst rollte der Schritt zu früh
    // `hoechstens` = größter Platz bzw. größte Summe; `richter` = Spalten zur Eingabe, dahinter wird nur angezeigt.
    void setze(Art art, bool quer, int hoechstens, int richter, const std::vector<bool> &gesperrt);
    void setzeKennungen(const QString &buchstaben) { m_kennungen = buchstaben; }
    void setzeUeberallUebernehmen(bool an) { m_ueberall = an; } // Zettel stimmt: Eingabe gilt aus jedem Feld
    void waehle(int zeile, int spalte);
    bool voll() const { return m_voll; }
    void setzeVoll() { m_voll = true; } // letztes Feld schon ausgefüllt: weitere Werte nimmt der Zettel nicht an // Auswahl von außen, verwirft eine angefangene Zahl
    std::pair<int, int> nachbar(int richtung) const; // in Eingabefolge; {-1, -1}: keins
    void verlasseGesperrtes(); // die Zeile der Marke ist gerade ausgefallen: zum nächsten Feld

signals:
    void wert(int zeile, int spalte, int wert); // kLeer, kLift, Kreuz 0/1, Platz oder Summe
    void zuvielGetippt(); // Taste nach dem letzten Feld; danach kommt letztesFeld()
    void letztesFeld();  // Zettel (bei Plätzen: Tanz) zu Ende getippt
    void uebernehmen(bool trotzdem); // Eingabe am letzten Feld; trotzdem = Strg+Eingabe
    void blaettern(int richtung);
    void ungueltig(int zahl);
    void kennungGewaehlt(QChar kennung);

protected:
    bool event(QEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void paintEvent(QPaintEvent *e) override; // Trennlinie nach je 15 Paaren wie auf dem Zettel

private:
    void eingetragen(int wert);
    bool schritt(int &zeile, int &spalte, int richtung) const;
    bool bewegungstaste(QKeyEvent *e);
    void ruecktaste();
    bool wertetaste(const QKeyEvent *e);
    void ziffer(int x);
    Art m_art = Art::Kreuze;
    bool m_quer = false, m_voll = false, m_ueberall = false;
    int m_hoechstens = 0, m_richter = 0, m_puffer = -1;
    std::pair<int, int> m_pufferFeld{-1, -1}, m_nachEingabe{-1, -1};
    std::vector<bool> m_gesperrt; // ausgefallenes Paar ohne Zeile auf dem Papier, wird übersprungen
    QString m_kennungen;
};

class Tanzmaske : public QWidget {
    Q_OBJECT
public:
    struct Daten {
        const Veranstaltung *v = nullptr;
        const Turnier *t = nullptr;
        const Runde *r = nullptr;
    };
    Tanzmaske(std::function<Daten()> daten, Papierstand &papier, QWidget *eltern = nullptr);

    void papierGeaendert(); // Antwort zum gedruckten Zettel: andere Zeilen, notfalls von vorn
    void zeige();    // neu aus dem Modell; Tanz und Feld bleiben
    void beginne();  // erstes offenes Feld, Fokus in die Maske
    void nimmFokus();
    void melde(const QString &text, bool warnung = true); // steht unter der Tabelle bis zur nächsten Eingabe
    bool allesErfasst() const;

    int tanz() const { return m_tanz; }
    int richter() const; // Spalte des gewählten Wertungsrichters
    void waehleTanz(int tanz);
    void waehleRichter(int spalte);
    MaskenTabelle *tabelle() const { return m_tabelle; }
    QLineEdit *schnelleingabe() const { return m_schnell; }
    ZettelLeiste *tanzleiste() const { return m_leiste; }
    QLabel *stand() const { return m_stand; }
    QLabel *richterAnzeige() const { return m_richterName; }
    QPushButton *vorigerKnopf() const { return m_voriger; }
    QPushButton *naechsterKnopf() const { return m_naechster; }

signals:
    void wertEingegeben(int starter, int tanz, int spalte, int wert); // Kreuz 0/1, Platz (0 = leer, -1 = Lift)
    void summeEingegeben(int starter, int spalte, int summe);         // -1 = leer
    void zettelUebernommen(int wertungsrichterId, int tanz);          // Kreuze
    void fertig();                                                    // alles erfasst und bestätigt

protected:
    bool eventFilter(QObject *o, QEvent *e) override; // Schnelleingabe

private:
    using Art = MaskenTabelle::Art;
    void baueSchnelleingabe();
    void verbindeTabelle();
    void getippt(int zeile, int spalte, int wert);
    void zeigeLeiste(const Turnier &t, const Runde &r);
    void ordneZeilen(const Turnier &t, const Runde &r);
    void zeigeSpalten(const Daten &d, const Maskeninhalt &inhalt);
    void fuelleZeile(int zeile, int richter, const Maskeninhalt &inhalt);
    void passeBreitenAn(int richter);
    QString zettelname(const Daten &d) const;
    void waehleErstenOffenen(int richter);
    std::pair<int, int> offeneSumme(bool papierfolge) const;
    void halt(const QString &text);
    bool bestaetigt(bool trotzdem, const QString &text);
    bool ungeklaert(const Turnier &t, const Runde &r, int wertungsrichterId);
    QString zweifelAmZettel() const;
    // Prüfen und übernehmen; false: Es bleibt bei diesem Zettel.
    bool uebernimmKreuze(bool trotzdem);
    bool uebernimmSummen(bool trotzdem);
    bool tanzVollstaendig();
    bool schnelltaste(QKeyEvent *e);
    Art art() const;
    int starter(int zeile) const { return zeile >= 0 && zeile < static_cast<int>(m_folge.size()) ? m_folge[static_cast<std::size_t>(zeile)] : -1; }
    int kreuze(int spalte) const; // im gewählten Tanz
    bool spalteFertig(int spalte) const;
    void eingabe(int zeile, int spalte, int wert);
    void nummer(int startnummer);
    void uebernimm(bool trotzdem);
    void weiterNach(int spalte); // nächster offener Zettel, sonst nächster offener Tanz, sonst fertig
    void blaettere(int richtung);
    void naechster(); // Knopf: übernimmt den getippten Zettel und geht weiter
    void waehleKennung(QChar kennung);
    void zeigeStand();
    void setzeStand(const QString &text, bool warnung);
    void aufAnfang();
    void setzeHinterLetztesKreuz(); // erstes Feld des gewählten Zettels bzw. erstes offenes des Tanzes
    std::pair<int, int> offenesFeld(bool papierfolge = false) const; // papierfolge: auch leere Zeilen Ausgefallener, die auf dem Papier stehen

    bool gesperrt(int zeile) const; // die Marke überspringt die Zeile
    QString nichtDa() const;        // Warnung zu Kreuzen des gewählten Zettels bei Startern, die nicht antreten; sonst leer
    QString zuvielText() const;     // eine Taste zu viel, und Zeilen können verrutscht sein; sonst leer
    QString endeOffen() const;      // Stapel aus verschiedenen Ausdrucken, Zettel nicht bis zum letzten Feld getippt; sonst leer
    int spaltenschluessel() const;  // Tanz bzw. Summenzettel, wie Papierstand
    bool veraltet() const;          // gewählter Zettel mit anderen Zeilen getippt, als auf dem Papier stehen
    void leereVeralteten();         // vor dem ersten neuen Wert

    std::function<Daten()> m_daten;
    Papierstand &m_papier;
    bool m_zuviel = false; // Taste nach dem letzten Feld
    bool m_bisEnde = false; // das letzte Feld ist getippt
    int m_tanz = 0;
    int m_runde = -1, m_turnier = -1;
    std::vector<int> m_folge;        // Zeile → Index in startnummern
    std::vector<std::pair<int, int>> m_striche; // (Starter, Spalte): im gewählten Tanz als Strich getippt
    bool m_fuellt = false;
    bool m_geaendert = false;        // seit der Zettel offen ist
    bool m_gemeldet = false;         // Abweichung gemeldet: Strg+Eingabe übernimmt
    bool m_schnellGewaehlt = true;   // zuletzt in der Schnelleingabe getippt
    QString m_meldung;
    bool m_warnung = false; // m_meldung in Fehlerfarbe
    QElapsedTimer m_gewechselt;      // gegen doppelt gedrückte Eingabetaste

    ZettelLeiste *m_leiste;
    QWidget *m_schnellZeile;
    QLineEdit *m_schnell;
    QLabel *m_richterName, *m_stand;
    MaskenTabelle *m_tabelle;
    QPushButton *m_voriger, *m_naechster;
};

} // namespace tz
