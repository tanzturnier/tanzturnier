// Turnier → „Ligatabelle …“ (kern/ligatabelle.h): stellt die Ligaturniere einer Saison
// aus mehreren Veranstaltungsdateien zusammen, ergänzt frühere Ergebnisse von Hand,
// zeigt die Rangliste und druckt sie. Eigene Datei (*.liga); die Veranstaltungsdateien
// werden nur gelesen, auch die geöffnete Veranstaltung bleibt unberührt.
#pragma once

#include "kern/ligatabelle.h"

#include <QDialog>

#include <functional>

class QCloseEvent;
class QLabel;
class QHBoxLayout;
class QLineEdit;
class QPushButton;
class QSplitter;
class QTableWidget;
class QTextEdit;

namespace tz {

class LigaFenster : public QDialog {
    Q_OBJECT
public:
    // `startordner`: Vorgabe für die Dateiauswahl.
    explicit LigaFenster(const QString &startordner, QWidget *eltern = nullptr);

    // Ohne Dialoge (Selbsttest). Liest die Ligaturniere einer Veranstaltungsdatei; `wahl` entscheidet,
    // wenn es mehrere sind (leer: alle). Rückgabe: Zahl der aufgenommenen, `meldung`: Gründe für den Rest.
    using Auswahl = std::function<QList<int>(const QStringList &titel)>;
    int nimmDatei(const QString &pfad, const Auswahl &wahl, QString *meldung);
    bool nimmHandturnier(const QString &ort, const QString &datum, QString *meldung);
    bool speichereUnter(const QString &pfad);
    bool ladeVon(const QString &pfad);
    void leseNeuEin(int turnier, QString *meldung);
    void zeigeDruck();

    const Ligazusammenstellung &zusammenstellung() const { return m_z; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QTableWidget *turniere() const { return m_turniere; }
    QTextEdit *befund() const { return m_befund; }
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
    void fuelleZeile(int zeile, const Ligazeile &x);
    void fuelleOhneWertung(int zeile, const Ligaformation &f);
    void fuelleTabelle(const Ligatabelle &e);
    void aktualisiere();
    void aendere();
    bool darfVerwerfen();
    void waehleDateien();
    void frageHandturnier();
    void frageFormation();
    void zeigeZuordnung();
    void wechsleWertung();
    void oeffne();
    bool speichere();
    void uebernimmZelle(int zeile, int spalte);
    int gewaehltesTurnier() const;
    int gewaehlteFormation() const;

    Ligazusammenstellung m_z;
    QString m_pfad, m_ordner;
    bool m_geaendert = false, m_fuellt = false;
    QLineEdit *m_titel;
    QTableWidget *m_turniere, *m_tabelle;
    QTextEdit *m_befund;
    QPushButton *m_einlesen, *m_entfernen, *m_zuordnung, *m_wertung, *m_drucken;
};

// Zuordnung der Teilnehmer aller Turniere zu den Zeilen der Tabelle.
class LigazuordnungDialog : public QDialog {
    Q_OBJECT
public:
    LigazuordnungDialog(const Ligazusammenstellung &z, QWidget *eltern = nullptr);
    const Ligazusammenstellung &ergebnis() const { return m_z; }
    QTableWidget *tabelle() const { return m_tabelle; }
    // Zeile der Tabelle einer Formation zuordnen (Id, 0 oder kNeueFormation).
    bool ordneZu(int zeile, int formationId);

private:
    void fuelle();
    Ligazusammenstellung m_z;
    QTableWidget *m_tabelle;
    QLabel *m_meldung;
};

} // namespace tz
