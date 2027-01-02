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

#include <QDialog>
#include <QHash>

#include <map>
#include <optional>

class QAction;
class QCheckBox;
class QDoubleSpinBox;
class QMenu;
class QSpinBox;
class QTabBar;
class QTreeWidget;
class QTreeWidgetItem;
class QUndoStack;

namespace tz {

class Zeitachse;

// "9", "9:30", "0930", "9.30" → "09:30"; leer bleibt leer, sonst nullopt.
std::optional<QString> leseUhrzeit(const QString &eingabe);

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
    struct Hinweis {
        QString text;
        int positionId = 0;
        QString knopf;                                  // leer: nichts zu tun
        std::function<bool(Veranstaltung &)> vorschlag; // Handlung zum Knopf
        int art = 0;                                    // 0 Vorschlag, 1 weich, 2 hart
    };

    Planstand planstand() const;
    void pruefeVerlauf();
    bool gesperrt(); // Arbeitsplatz „nur Ansicht“, mit Meldung
    bool wendeAn(const Planstand &s); // Widerrufen, Wiederholen
    bool aendere(const QString &name, const std::function<bool(Veranstaltung &)> &f);
    void aktualisiere();
    void rechne(); // Plan und, am Turniertag, Prognose
    void tick();
    bool inEingabe() const;
    std::string jetzt() const;
    bool aendereIstzeit(int positionId, const std::function<bool(Veranstaltung &)> &f);
    // Angezeigte Zeiten: Prognose bzw. Ist-Zeiten, sonst der Plan.
    std::pair<std::string, std::string> zeiten(int positionId) const;
    const Prognosezeit *lauf(int positionId) const { return m_prognose ? m_prognose->zeit(positionId) : nullptr; }
    void fuelleTage();
    void fuelleTabelle();
    void fuelleAchse();
    void fuelleVorrat();
    void fuelleHinweise();
    void aktualisiereStand();
    void aktualisiereRegeln(); // Knopf und offenes Fenster aus m_pruefung
    void zelleGeaendert(QTableWidgetItem *item);
    void uebernimmAuswahl(const QList<int> &ids);
    void melde(const QString &text, bool fehler = true);

    void verschiebeAuswahl(int schritt);
    void wechsleFlaeche(int richtung);
    void entferneAuswahl();
    void bearbeite(int id);
    void bearbeiteVorgaben(int turnierId); // 0 = Veranstaltung
    void zeigeMenue(int id, const QPoint &wo);
    void planeAuswahlEin();
    // Probe auf einer Kopie: Plan nach dem Ablegen oder Grund.
    std::optional<Veranstaltung> probe(const QByteArray &nutzlast, int flaecheId, int vorId, bool ganzesTurnier,
                                       QString *grund) const;
    // R4-GV-2: Fragt einmal, ob der Saalmonitor mit umzieht, wenn Turniere ganz in einen anderen Saal wechseln.
    // Ergebnis: neue Fläche je Turnier-ID; `gesperrt`: Meldung zu Turnieren, die gerade anderswo bearbeitet werden.
    std::map<int, int> frageSaalmonitor(const Zeitplan &neu, QString *gesperrt);
    int teilweiseGewaehlt(const QList<int> &ids, int flaecheId) const; // Turnier-ID oder 0

    QList<int> flaechenDesTags() const;
    QString flaechenName(int id) const;
    QString turnierName(int id) const;
    QString positionsName(const Zeitplanposition &p, const Planzeit *z) const; // ohne Turnier
    QString nennung(int positionId, const Zeitplanrechnung &e) const;          // mit Turnier
    QString verspaetungText(int flaecheId) const;
    bool istVerspaetet(int flaecheId) const;
    QString verstossText(const Planverstoss &x) const;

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
    QList<Hinweis> m_hinweisliste;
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
