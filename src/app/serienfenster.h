// Turnier → „Serienwertung …“ (kern/serienwertung.h): stellt die Turniere der Serie Senioren Gold
// Cup oder Senioren Diamond Cup aus mehreren Veranstaltungsdateien zusammen, ergänzt fehlende von
// Hand, zeigt die Wertung und druckt sie. Eigene Datei (*.serie); die Veranstaltungsdateien werden
// nur gelesen, auch die geöffnete Veranstaltung bleibt unberührt.
#pragma once

#include "kern/serienwertung.h"

#include <QDialog>

#include <functional>

class QCloseEvent;
class QLabel;
class QHBoxLayout;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QSplitter;
class QTableWidget;
class QTextEdit;

namespace tz {

class SerienFenster : public QDialog {
    Q_OBJECT
public:
    // `startordner`: Vorgabe für die Dateiauswahl.
    explicit SerienFenster(const QString &startordner, QWidget *eltern = nullptr);

    // Ohne Dialoge (Selbsttest). Liest die Serienturniere einer Veranstaltungsdatei; `wahl` entscheidet,
    // wenn es mehrere sind (leer: alle). Rückgabe: Zahl der aufgenommenen, `meldung`: Gründe für den Rest.
    using Auswahl = std::function<QList<int>(const QStringList &titel)>;
    int nimmDatei(const QString &pfad, const Auswahl &wahl, QString *meldung);
    bool nimmHandturnier(const QString &ort, const QString &datum, bool abschluss, QString *meldung);
    bool speichereUnter(const QString &pfad);
    bool ladeVon(const QString &pfad);
    void leseNeuEin(int turnier, QString *meldung);
    void zeigeDruck();

    const Serienzusammenstellung &zusammenstellung() const { return m_z; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QTableWidget *turniere() const { return m_turniere; }
    QTextEdit *befund() const { return m_befund; }
    QSpinBox *qualifikationen() const { return m_zahl; }
    QPushButton *abschlussKnopf() const { return m_abschluss; }
    bool geaendert() const { return m_geaendert; }

public slots:
    void reject() override; // Esc und „Schließen“ fragen wie das Fensterkreuz

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    void baueTurnierliste(QSplitter *teiler);
    void baueWertung(QSplitter *teiler);
    QHBoxLayout *baueKnopfzeile();
    void zeigeKnoepfe();
    void fuelleTurniere();
    void fuelleZeile(int zeile, const Serienzeile &x, int gewertet);
    void fuelleOhneWertung(int zeile, const Serienpaar &p);
    void fuelleTabelle(const Serienwertung &e);
    void aktualisiere();
    void aendere();
    void uebernimmRegeln(const Serienregeln &r, const std::string &regelwerk);
    bool darfVerwerfen();
    void waehleDateien();
    void frageHandturnier();
    void fragePaar();
    void zeigeZuordnung();
    void wechsleWertung();
    void oeffne();
    bool speichere();
    void uebernimmZelle(int zeile, int spalte);
    int gewaehltesTurnier() const;
    int gewaehltesPaar() const;

    Serienzusammenstellung m_z;
    QString m_pfad, m_ordner;
    bool m_geaendert = false, m_fuellt = false;
    QLineEdit *m_titel;
    QSpinBox *m_zahl;
    QLabel *m_zaehlt;
    QTableWidget *m_turniere, *m_tabelle;
    QTextEdit *m_befund;
    QPushButton *m_einlesen, *m_entfernen, *m_abschluss, *m_zuordnung, *m_wertung, *m_drucken;
};

// Zuordnung der Teilnehmer aller Turniere zu den Zeilen der Wertung.
class SerienzuordnungDialog : public QDialog {
    Q_OBJECT
public:
    SerienzuordnungDialog(const Serienzusammenstellung &z, QWidget *eltern = nullptr);
    const Serienzusammenstellung &ergebnis() const { return m_z; }
    QTableWidget *tabelle() const { return m_tabelle; }
    // Zeile der Tabelle einem Paar zuordnen (Id, 0 oder kNeuesSerienpaar).
    bool ordneZu(int zeile, int paarId);

private:
    void fuelle();
    Serienzusammenstellung m_z;
    QTableWidget *m_tabelle;
    QLabel *m_meldung;
};

} // namespace tz
