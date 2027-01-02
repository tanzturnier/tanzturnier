// Seite „Runden“ eines Turniers: Rundenplan, Kreuzeingabe
// für Vor- und Zwischenrunden mit Auswertung und Gruppenauslosung. Endrunden
// zeigt die eingebettete EndrundeSeite (Platzeingabe und Ergebnis).
#pragma once

#include "kern/rundenablauf.h"
#include "kern/vorrunde.h"
#include "seiten.h"

#include <QTableWidget>

#include <functional>
#include <vector>

class QPlainTextEdit;
class QComboBox;
class QGroupBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTabWidget;
class QSplitter;
class QToolButton;

namespace tz {

// Kreuzauswertung, werteKreuzrunde, letzteKreuzrunde, qualifizierte: kern/rundenablauf.h

QString rundenName(Rundenart art);
// Von Hand Nachgemeldete zu bestätigen (kern/nachtrag.h)? true: keine offen oder eben bestätigt und vermerkt.
bool nachmeldungenBestaetigen(QWidget *eltern, const Veranstaltung &v, Turnier &t, const std::string &jetzt,
                              const std::function<bool(const QString &, const QString &)> &frage = {});
// Beginnt das Turnier ohne Runden wie „Turnier beginnen“ im geführten Ablauf und legt die erste Runde an (AblaufSeite::beginneMitErsterRunde).
// false = nicht möglich (`grund`) oder in einer Rückfrage abgebrochen (`grund` leer).
bool beginneMitErsterRunde(Kontext &k, int turnier, const std::function<bool(const QString &, const QString &)> &frage, QString *grund, QWidget *eltern);
bool legeErsteRundeMitDialogAn(QWidget *eltern, const Veranstaltung &v, Turnier &t, bool nurAnwesende,
                              const Regelwerk &regeln, QString &fehler);

// Kreuzeingabe eines Tanzes: Zeilen = Paare, Spalten = Wertungsrichter.
// Tasten wie beim Erfassen: Leertaste x 1 + * setzt das Kreuz, - 0 / Entf löscht es, beides springt zum
// nächsten Paar. Eingabetaste springt ohne Änderung weiter, Rücktaste nimmt die letzte Eingabe zurück.
class KreuzTabelle : public QTableWidget {
    Q_OBJECT
public:
    explicit KreuzTabelle(QWidget *eltern = nullptr);
    void setzeKreuz(int zeile, int spalte, bool an);
    bool kreuz(int zeile, int spalte) const;
    void setzeNurLesen(bool an) { m_nurLesen = an; } // abgeschlossenes Turnier: Tasten und Doppelklick ändern nichts

signals:
    void kreuzGeaendert(int starter, int wertungsrichter, bool an);
    void ende(); // letzte Zelle verlassen

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void schalte(int zeile, int spalte, bool an);
    void weiter();
    bool m_nurLesen = false;
    std::pair<int, int> m_getippt{-1, -1}, m_nachEingabe{-1, -1}; // letzte Eingabe und Feld danach, für die Rücktaste
};

class Kreuzrundenstand;

class RundenSeite : public Seite {
    Q_OBJECT
public:
    explicit RundenSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;

    // Zeigt Runde `index` aus Turnier::runden.
    void waehleRunde(int index);
    int aktuelleRunde() const { return m_runde; }
    // Turnier und Runde zugleich, ohne vorher eine andere Runde aufzubauen (Reiter des Turnierfensters).
    void zeigeRunde(int turnier, int runde);
    // Voraussichtliche Rundenfolge mit Paaren und Kreuzen als Satz.
    QString planText(const Turnier &t) const;

    // Erste Runde aus den startenden Paaren der Startliste (alle Runden werden ersetzt).
    bool legeErsteRundeAn(QString *fehler = nullptr);
    // Nächste Runde aus der gezeigten Kreuzrunde: die ersten `anzahl` Paare der
    // Reihenfolge (muss ein möglicher Schnitt sein). Folgende Runden werden ersetzt.
    bool legeNaechsteRundeAn(int anzahl, Rundenart art, QString *fehler = nullptr);

    // Auslosung der gezeigten Kreuzrunde (Runde::auslosung). Nichts wird
    // stillschweigend ersetzt: liegt schon eine vor, fragt `rueckfrage` nach
    // (Vorgabe „Abbrechen“). Rückgabe: true, wenn die Auslosung geändert wurde.
    bool lose();                // mit Gruppenzahl/Startwert der Eingabefelder
    bool passeAuslosungAn();    // nur wenn sie nicht mehr zum Starterfeld passt
    // Externe Auslosung: je Tanz ein Text (eine Zeile je Gruppe/Position);
    // alleGleich = nur der erste Text gilt für alle Tänze. Fehler in `fehler`.
    bool uebernehmeExtern(const QStringList &textJeTanz, bool alleGleich, QString *fehler = nullptr);
    // Rückfrage ersetzen (Selbsttest); Standard ist ein Meldungsfenster.
    void setzeRueckfrage(std::function<bool(const QString &, const QString &)> frage) { m_frage = std::move(frage); }
    QLabel *auslosungInfo() const { return m_losInfo; }
    QPushButton *losKnopf() const { return m_losen; }
    QPushButton *anpassenKnopf() const { return m_anpassen; }
    // Dialog „Auslosung eingeben“ für die gezeigte Runde.
    void externKnopf();

    // Für den Selbsttest.
    EndrundeSeite *endrundeSeite() const { return m_endrunde; }
    QStackedWidget *inhalt() const { return m_inhalt; }
    QTableWidget *ajsErgebnis() const { return m_ajsErgebnis; }
    QWidget *kreuzAnsicht() const { return m_kreuzAnsicht; }
    QTabWidget *kreuzTaenze() const { return m_tabs; }
    KreuzTabelle *kreuzTabelle(int tanz) const;
    QTableWidget *auswertung() const { return m_auswertung; }
    QTableWidget *auslosung() const { return m_gruppen; }
    QSpinBox *gruppenzahl() const { return m_gruppenzahl; }
    QSpinBox *startwert() const { return m_startwert; }
    QToolButton *erweitertKnopf() const { return m_erweitertKnopf; }
    QPushButton *neuBeginnenKnopf() const { return m_erste; }
    // Text der Rückfrage vor dem Ersetzen der Runden ab Index `ab` (Selbsttest);
    // leer, wenn es nichts zu ersetzen gibt.
    QString ersetzenText(int ab, bool ersteRunde) const;
    void ersteRundeKnopf();
    // Rückfrage vor dem Ersetzen der Runden ab Index `ab`, mit Zahl der Wertungen;
    // legt vorher eine Sicherung an, wenn möglich (scheitert sie: Abbruch).
    // Ersetzt selbst nichts.
    bool bestaetigeErsetzen(const QString &titel, int ab, bool ersteRunde);
    QComboBox *schnitt() const { return m_schnitt; }
    QPushButton *naechsteRundeKnopf() const { return m_naechste; }
    QLabel *abweichung() const { return m_abweichung; }
    QLabel *entscheidung() const { return m_entscheidung; }
    void leereKreuzTanz(int tanz);
    QPushButton *korrigierenKnopf() const { return m_korrigieren; }

signals:
    void rundeGewaehlt(int runde); // vor dem Aufbau der Seite; -1 = noch keine Runde

private:
    Runde *runde() const;
    QWidget *baueAjsAnsicht();
    QWidget *baueKreuzAnsicht();
    QLayout *baueRundenzeile();
    void baueEingabe(QSplitter *split);
    QWidget *baueAuswertung();
    QWidget *baueAuslosung();
    QWidget *baueErweitert(QWidget *los);
    void gibKorrekturFrei();
    void vorgabeGeaendert(int wert);
    QString ohneRundeText(const Turnier &t) const;
    void zeigeKreuzrunde(const Turnier &t, const Runde &r);
    void zeigeBedienhinweise(const Turnier &t);
    void zeigeLosfelder(const Turnier &t, const Runde &r);
    void fuelleAuswertung(const Kreuzrundenstand &stand);
    void zeigePlan();
    void fuelleAjs();
    void baueKreuzTabellen();
    void markiere(int tanz);
    void aktualisiereAuswertung();
    void aktualisiereAuslosung();
    void kreuzGeaendert(int tanz, int starter, int wr, bool an);
    void naechsteRundeKnopf_();
    bool beendetGesperrt() const; // beendete Runde, noch nicht über „Korrigieren …“ freigegeben

    int m_runde = -1;
    bool m_fuellt = false;
    bool m_schnittVomNutzer = false;

    QLabel *m_kopf;
    QLabel *m_plan;
    QPushButton *m_erste;
    QStackedWidget *m_inhalt;
    QLabel *m_leer;
    QWidget *m_ajsAnsicht; // AJS-Runde: Toleranz, Gruppen, Ergebnis; gewertet wird im Ablauf
    QLabel *m_ajsInfo;
    QTableWidget *m_ajsErgebnis;
    QPlainTextEdit *m_ajsDetail;
    EndrundeSeite *m_endrunde;

    QWidget *m_kreuzAnsicht;
    QLabel *m_rundenInfo;
    QSpinBox *m_vorgabe;
    QPushButton *m_korrigieren = nullptr;
    std::pair<int, int> m_entsperrt{-1, -1}; // Turnier-ID, Runde
    QTabWidget *m_tabs;
    QLabel *m_abweichung;
    QLabel *m_bedienung = nullptr; // Bedienhinweis der Kreuzerfassung (Starterbezeichnung)
    QTableWidget *m_auswertung;
    QLabel *m_entscheidung;
    QComboBox *m_schnitt;
    QComboBox *m_naechsteArt;
    QPushButton *m_naechste;
    QSpinBox *m_gruppenzahl;
    QComboBox *m_losart; // nur WDSF-Turniere
    QSpinBox *m_startwert;
    QToolButton *m_erweitertKnopf;
    QTableWidget *m_gruppen;
    QLabel *m_losInfo;
    QPushButton *m_losen;
    QPushButton *m_anpassen;
    QPushButton *m_extern;
    std::function<bool(const QString &, const QString &)> m_frage;
};

} // namespace tz
