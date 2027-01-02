// Startseite: Auswahl der Veranstaltungen im Veranstaltungsordner dieses
// Rechners. Öffnen, neu anlegen, umbenennen, duplizieren, in den
// Papierkorb legen; Ordner änderbar (wird gemerkt).
#pragma once

#include "kern/modell.h"
#include "ordner.h"
#include "umbruchzeile.h"

#include <QDateTime>
#include <QWidget>

class QFrame;
class QLabel;
class QComboBox;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class QVBoxLayout;

namespace tz {

// Im Netz gefundene Veranstaltung für die Startauswahl (Mehrplatz). Die
// Seite kennt kein Netzmodul; NetzAnbindung füllt die Liste.
struct AuswahlNetzeintrag {
    QString schluessel;   // eindeutig: Kennung + Hauptrechner
    QString kennung;
    QString titel;
    QString datum;        // ISO
    QString hauptrechner; // Name
    QString adresse;
    quint64 stand = 0;
    QString hinweis;      // Versionen passen nicht: Grund und Abhilfe
};

class AuswahlSeite : public QWidget {
    Q_OBJECT
public:
    explicit AuswahlSeite(QWidget *eltern = nullptr);

    QString ordner() const { return m_ordner; }
    // merken = in QSettings ablegen (der Selbsttest merkt nichts).
    void setzeOrdner(const QString &pfad, bool merken);
    void aktualisiere();
    // Einzeln liegende Veranstaltungen in eigene Unterordner legen (ordner::raeumeEin),
    // danach neu lesen. Nur aufrufen, solange keine Veranstaltung geöffnet ist.
    // Liefert den heutigen Pfad zu `pfad`; was geschah, meldet eingeordnet().
    QString raeumeEin(const QString &pfad = {});
    // Zeile des Pfads markieren (falls in der Liste).
    void markiere(const QString &pfad);

    // Ohne Dialoge (auch für den Selbsttest).
    QString neueVeranstaltung(const QString &titel, const QString &datumIso, const QString &ort,
                              QString *fehler = nullptr);
    QString dupliziere(const QString &pfad, QString *fehler = nullptr);
    bool benenneUm(const QString &pfad, const QString &titel, QString *fehler = nullptr); // ordner::benenneUm
    // Weitergeben als einzelne Datei (ordner::exportiere, ordner::importiere).
    bool exportiere(const QString &pfad, const QString &ziel, QString *fehler = nullptr, QString *fremdesBild = nullptr);
    QString importiere(const QString &quelle, bool alsKopie, QString *fehler = nullptr);
    // Demo-Veranstaltung mitten im Turniertag (demoturnier.h) im Ordner anlegen;
    // liefert den Pfad. `jetzt`: Uhrzeit, zu der die Demo steht (Selbsttest).
    QString demoVeranstaltung(const QDateTime &jetzt, QString *fehler = nullptr);
    // Speichert eine fertig gebaute Veranstaltung (z. B. aus der WDSF-Datenbank)
    // unter neuer Kennung im Ordner; liefert den Pfad, leer bei Fehler.
    QString uebernimmVeranstaltung(Veranstaltung v, QString *fehler = nullptr);
    const QList<Veranstaltungseintrag> &eintraege() const { return m_eintraege; }
    // Unlesbare Veranstaltungsdatei durch ihre neueste lesbare Sicherung ersetzen; `aufgehoben`: Ort der alten Datei.
    bool stelleWiederHer(const QString &pfad, QString *fehler = nullptr, QString *aufgehoben = nullptr);
    QTableWidget *tabelle() const { return m_tabelle; }
    QString gewaehlterPfad() const;
    // Mehrplatz: Netzeinträge unter den lokalen (live), ruhiger Hinweis.
    void setzeNetzeintraege(const QList<AuswahlNetzeintrag> &l);
    void setzeNetzhinweis(const QString &text);
    const QList<AuswahlNetzeintrag> &netzeintraege() const { return m_netz; }
    QString gewaehlterNetzschluessel() const;
    void markiereNetz(const QString &schluessel);
    // Öffnen (Doppelklick/Enter/Knopf): lokal -> oeffnen, Netz -> netzOeffnen.
    void oeffnenGewaehlt();
    // Fortschritt beim Anlegen und Öffnen, über der Liste. Beides rechnet im Thread der Oberfläche, deshalb
    // rückt der Balken je Schritt vor und läuft nicht von selbst. beginneFortschritt() während eines laufenden
    // Fortschritts ändert nichts: Anlegen mit anschließendem Öffnen ist ein Balken.
    void beginneFortschritt(int schritte);
    void naechsterSchritt(const QString &text); // zeichnet sofort; ohne beginneFortschritt() ohne Wirkung
    void verbergeFortschritt();                 // solange eine Meldung offen ist; der Stand bleibt
    void beendeFortschritt();
    QFrame *fortschrittsfeld() const { return m_fortschrittsfeld; }
    QPushButton *knopfUmbenennen() const { return m_umbenennen; }
    QPushButton *knopfDuplizieren() const { return m_duplizieren; }
    QPushButton *knopfExport() const { return m_export; }
    QPushButton *knopfImport() const { return m_import; }
    QPushButton *knopfLoeschen() const { return m_loeschen; }
    Kurztext *ordnerText() const { return m_ordnerText; }
    QLabel *leertext() const { return m_leer; }
    QPushButton *knopfOeffnen() const { return m_oeffnen; }
    QPushButton *knopfWiederherstellen() const { return m_wiederherstellen; }
    QPushButton *knopfDemo() const { return m_demo; }
    QPushButton *knopfZugang() const { return m_zugang; }
    QComboBox *feldSprache() const { return m_sprache; }

signals:
    void eingeordnet(const QString &meldung);
    void oeffnen(const QString &pfad);
    // Nach oeffnen(): Die Veranstaltung ist frisch aus der WDSF-Datenbank angelegt.
    void ausWdsfAngelegt();
    // Mehrplatz (Stufe 2a): laufende Veranstaltung im Netz suchen.
    void netzSuchen();
    // Netzeintrag öffnen = als Arbeitsplatz verbinden.
    void netzOeffnen(const QString &schluessel);
    // Andere Oberflächensprache gewählt und gespeichert; sie gilt erst nach
    // einem Neustart des Programms.
    void spracheGewechselt();

private:
    QComboBox *baueSprachfeld(QWidget *eltern);
    QPushButton *baueKopf(QWidget *spalte, QVBoxLayout *layout); // liefert „Ordner ändern …“
    void baueListe(QWidget *spalte, QVBoxLayout *layout);
    QPushButton *baueKnoepfe(QWidget *spalte, QVBoxLayout *layout); // liefert „Neue Veranstaltung …“
    void verbinde(const QPushButton *ordnerKnopf, const QPushButton *neu);
    void baueFortschritt();
    void neuDialog();
    void demoAnlegen();
    void wdsfAnlegen(); // „Aus WDSF-Datenbank …“
    void warneNachbartage(const QString &pfad); // andere Veranstaltung am Vor- oder Folgetag
    void esvAnlegen();  // „Aus der ESV …“
    void ordnerDialog();
    void umbenennenGewaehlt();
    void duplizierenGewaehlt();
    void exportierenGewaehlt();
    void importDialog();
    void loeschenGewaehlt();
    void wiederherstellenGewaehlt();
    void auswahlGeaendert();
    void fuelleTabelle();
    void fuelleZeile(int z, const Veranstaltungseintrag &e);
    void fuelleNetzzeile(int z, const AuswahlNetzeintrag &n);

    QString m_ordner;
    QList<Veranstaltungseintrag> m_eintraege;
    Kurztext *m_ordnerText;
    QStackedWidget *m_inhalt;
    QTableWidget *m_tabelle;
    QLabel *m_leer;
    QLabel *m_netzHinweis;
    QList<AuswahlNetzeintrag> m_netz;
    QPushButton *m_oeffnen, *m_umbenennen, *m_duplizieren, *m_export, *m_import, *m_loeschen, *m_demo, *m_zugang, *m_wiederherstellen;
    QComboBox *m_sprache;
    QFrame *m_fortschrittsfeld;
    QLabel *m_fortschrittstext;
    QProgressBar *m_fortschritt;
};

} // namespace tz
