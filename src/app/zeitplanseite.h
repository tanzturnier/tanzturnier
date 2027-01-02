// Seite „Zeitplan“ (docs/zeitplan.md, Schritt 2): links die Tabelle des Tages
// und der Vorrat, rechts die Zeitachse mit einer Spalte je Fläche. Beide zeigen
// denselben Plan. Jede Änderung läuft über `aendere` und ist damit
// widerrufbar; gerechnet und geprüft wird im Kern (kern/zeitplan.h).
//
// Im Netz plant nur der Hauptrechner, Arbeitsplätze sehen den Plan.
#pragma once

#include "kern/planregeln.h"
#include "kern/zeitplan.h"
#include "seiten.h"
#include "zeitplantabelle.h"

#include <QDialog>
#include <QHash>

#include <map>
#include <optional>

class QAction;
class QCheckBox;
class QDoubleSpinBox;
class QFormLayout;
class QMenu;
class QSpinBox;
class QTabBar;
class QTreeWidget;
class QTreeWidgetItem;
class QUndoStack;

namespace tz {

class Umbruchzeile;
class Zeitachse;
struct Vorratseintrag;

class ZeitplanSeite : public Seite {
    Q_OBJECT
public:
    explicit ZeitplanSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    // Meldungen, Flächen oder Turniere haben sich auf anderem Weg geändert,
    // während die Seite sichtbar ist (Netz, Turnierfenster).
    void nachziehen();

    // --- Handlungen; öffentlich für den Selbsttest ---
    bool planeEin(int turnierId, const QString &tag, int flaecheId, int vorId = 0);
    int planeAlleEin(); // Zahl der eingeplanten Turniere
    // Leer = Ablegen möglich. Nutzlast siehe zeitachse.h (kZeitplanMime).
    QString pruefeAblage(const QByteArray &nutzlast, int flaecheId, int vorId) const;
    void legeAb(const QByteArray &nutzlast, int flaecheId, int vorId);
    void veroeffentliche();
    void zeigeDisplays();
    // Regelprüfung: läuft nach jeder Änderung; das Fenster bleibt offen und zieht mit.
    void zeigeRegeln();
    bool optimiere(); // Vorschlag für den gezeigten Tag, nach Rückfrage übernommen
    // Turniertag: Startsignal von Hand, für jeden Block.
    bool starte(int positionId);
    bool beende(int positionId);
    bool nimmZurueck(int positionId);
    void setzeUhr(std::function<std::string()> f) { m_uhr = std::move(f); } // Selbsttest, ISO 8601
    void setzeTag(const QString &iso);
    QString tag() const;

    enum class Umfang { Abbruch, NurRunde, GanzesTurnier };
    void setzeUmfangfrage(std::function<Umfang(const QString &)> f) { m_umfang = std::move(f); }
    void setzeRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_frage = std::move(f); }

    Zeitachse *achse() const { return m_achse; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QTreeWidget *vorrat() const { return m_vorrat; }
    QTreeWidget *hinweise() const { return m_hinweise; }
    QTabBar *tagesleiste() const { return m_tage; }
    QUndoStack *verlauf() const { return m_verlauf; }
    QLabel *stand() const { return m_stand; }
    QLabel *meldung() const { return m_meldung; }
    QPushButton *regelknopf() const { return m_regeln; }
    void zeigePosition(int positionId); // wechselt auf den Tag und wählt den Block
    QTreeWidget *regelliste() const { return m_regelliste; }

protected:
    void showEvent(QShowEvent *e) override;

private:
    friend class Planbefehl;
    // Alles, was diese Seite ändert; Grundlage von Widerrufen und Wiederholen.
    struct Planstand {
        Zeitplan plan;
        std::map<int, ZeitvorgabenTurnier> vorgaben; // je Turnier-ID
        // Nur zum Vergleich: Mit jedem Start beginnt der Verlauf neu, Widerrufen
        // könnte sonst einen laufenden Block verschieben.
        std::map<int, std::vector<Istzeit>> istzeiten;
        std::map<int, int> flaechen; // je Turnier-ID, nach ihr richtet sich der Saalmonitor
        bool operator==(const Planstand &) const = default;
    };

    // Aufbau in der Reihenfolge des Konstruktors
    QLayout *erstelleKopf();
    void erstelleTagesleiste();
    QLayout *erstelleBefehle();
    void erstellePlanbefehle(Umbruchzeile *zeile); // mit der Auswahl, Turniertag, Vorgaben
    QAction *befehl(Umbruchzeile *zeile, const QString &text, const QString &hilfe, const QKeySequence &taste, const std::function<void()> &f,
                    bool mitAuswahl);
    QWidget *erstelleAnsichten();
    void erstelleTabelle(QWidget *eltern);
    QWidget *erstelleVorratsseite();
    QWidget *erstelleHinweisseite();
    void verbindeKopf();
    void verbindeTabelle();
    void verbindeAchse();
    void verbindeVorrat();
    void hinweisGewaehlt();
    void uebernimmVorschlag();

    Planstand planstand() const;
    void pruefeVerlauf();
    bool gesperrt(); // Arbeitsplatz „nur Ansicht“, mit Meldung
    bool wendeAn(const Planstand &s); // Widerrufen, Wiederholen
    void stelleTurniereZurueck(const Planstand &s);
    bool aendere(const QString &name, const std::function<bool(Veranstaltung &)> &f);
    void aktualisiere();
    void rechne(); // Plan und, am Turniertag, Prognose
    void tick();
    bool inEingabe() const;
    std::string jetzt() const;
    bool aendereIstzeit(int positionId, const std::function<bool(Veranstaltung &)> &f);
    const Prognosezeit *lauf(int positionId) const { return m_prognose ? m_prognose->zeit(positionId) : nullptr; }
    void fuelleTage();
    void fuelleTabelle();
    static QTableWidgetItem *zelle(const Planzeile &z, int spalte);
    void fuelleAchse();
    void fuelleVorrat();
    QTreeWidgetItem *vorratszeile(QTreeWidgetItem *eltern, const Vorratseintrag &e, const QByteArray &gewaehlt);
    void fuelleHinweise();
    void aktualisiereStand();
    void aktualisiereRegeln(); // Knopf und offenes Fenster aus m_pruefung
    void zelleGeaendert(QTableWidgetItem *item);
    void uebernimmUhrzeit(const QString &text, const QString &name, const std::function<void(Veranstaltung &, const std::string &)> &setze);
    void uebernimmZahl(int id, const QString &text, bool gruppen);
    void lehneEingabeAb(const QString &grund);
    void uebernimmAuswahl(const QList<int> &ids);
    void melde(const QString &text, bool fehler = true);

    void verschiebeAuswahl(int schritt);
    void wechsleFlaeche(int richtung);
    void entferneAuswahl();
    void bearbeite(int id);
    void bearbeiteVorgaben(int turnierId); // 0 = Veranstaltung
    void zeigeMenue(int id, const QPoint &wo);
    void fuelleStartmenue(QMenu &m, int id);
    void fuelleTurniermenue(QMenu &m, int turnierId);
    void planeAuswahlEin();
    Umfang frageUmfang(const QByteArray &nutzlast, int flaecheId, int vorId);
    bool bestaetigt(const QString &titel, const QString &text, int vorgabe); // QMessageBox::Yes oder No
    // R4-GV-2: Fragt einmal, ob der Saalmonitor mit umzieht, wenn Turniere ganz in einen anderen Saal wechseln.
    // Ergebnis: neue Fläche je Turnier-ID; `gesperrt`: Meldung zu Turnieren, die gerade anderswo bearbeitet werden.
    std::map<int, int> frageSaalmonitor(const Zeitplan &neu, QString *gesperrt);
    QString bearbeitetVon(int turnierId) const; // Rechner im Netz, leer = frei

    // Namen und Zeiten für die Anzeige; nur für einen Durchgang, verweist auf Plan und Rechnung.
    Zeitplantexte texte() const { return texte(m_rechnung); }
    Zeitplantexte texte(const Zeitplanrechnung &e) const;

    QTabBar *m_tage = nullptr;
    QLabel *m_stand = nullptr;
    QLabel *m_meldung = nullptr;
    QTableWidget *m_tabelle = nullptr;
    QTreeWidget *m_vorrat = nullptr;
    QTreeWidget *m_hinweise = nullptr;
    QTabWidget *m_unten = nullptr;
    Zeitachse *m_achse = nullptr;
    QPushButton *m_einplanen = nullptr, *m_alle = nullptr, *m_vorschlag = nullptr;
    QPushButton *m_displays = nullptr;
    QPushButton *m_regeln = nullptr;
    QAction *m_optimieren = nullptr;
    QDialog *m_regelfenster = nullptr;
    QLabel *m_regelstand = nullptr;
    QTreeWidget *m_regelliste = nullptr;
    std::vector<Regelergebnis> m_pruefung;
    QPushButton *m_veroeffentlichen = nullptr, *m_drucken = nullptr;
    QUndoStack *m_verlauf = nullptr;
    QList<QAction *> m_auswahlAktionen;
    QList<Planhinweis> m_hinweisliste;
    QList<int> m_auswahl;
    Planstand m_letzter;
    std::string m_kennung;
    Zeitplanrechnung m_rechnung;
    std::optional<Zeitplanprognose> m_prognose;
    std::string m_minute;
    std::function<std::string()> m_uhr;
    QAction *m_start = nullptr, *m_ende = nullptr;
    bool m_fuellt = false;
    bool m_aendert = false; // eigene Änderung wird gerade gemeldet
    std::function<Umfang(const QString &)> m_umfang;
    std::function<bool(const QString &, const QString &)> m_frage;
};

// Eine Position bearbeiten (Gruppen, Paare je Gruppe, Tänze, Dauer, „nicht vor“;
// freier Block: Titel und Verhalten am Turniertag).
class PositionDialog : public QDialog {
    Q_OBJECT
public:
    PositionDialog(const Veranstaltung &v, const Zeitplanposition &p, const QString &name, QWidget *eltern);
    Zeitplanposition ergebnis() const;

private:
    QSpinBox *zahl(int hoechstens, const QString &nullText, const QString &einheit = {});
    void fuegeRundenfelderEin(QFormLayout *form, const Veranstaltung &v, const Turnier &t);
    void fuegeTanzwahlEin(QFormLayout *form, const Turnier &t, const std::vector<std::string> &rundentaenze);
    void fuegeBlockfelderEin(QFormLayout *form);
    QString hindernis() const;

    Zeitplanposition m_p;
    QLineEdit *m_titel = nullptr, *m_nichtVor = nullptr;
    QSpinBox *m_gruppen = nullptr, *m_paare = nullptr, *m_dauer = nullptr, *m_mindest = nullptr;
    QCheckBox *m_vonSelbst = nullptr, *m_endet = nullptr;
    QList<QCheckBox *> m_taenze;
    std::vector<std::string> m_rundentaenze; // was die Runde ohne Angabe im Plan tanzt
};

// Zeitvorgaben der Veranstaltung (turnierId 0) oder Abweichungen eines Turniers.
class ZeitvorgabenDialog : public QDialog {
    Q_OBJECT
public:
    ZeitvorgabenDialog(const Veranstaltung &v, int turnierId, const QString &name, QWidget *eltern);
    Zeitvorgaben vorgaben() const { return m_vorgaben; }
    ZeitvorgabenTurnier abweichungen() const { return m_abweichungen; }
    void accept() override;

private:
    struct Feld {
        int Zeitvorgaben::*wert;
        std::optional<int> ZeitvorgabenTurnier::*abweichung;
        QDoubleSpinBox *feld;
        QCheckBox *abweichend;
        double faktor; // Sekunden je Anzeigeeinheit; 1 = Anzahl
    };
    Zeitvorgaben m_vorgaben;
    ZeitvorgabenTurnier m_abweichungen;
    bool m_turnier;
    QList<Feld> m_felder;
};

} // namespace tz
