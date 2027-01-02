// Seite „Personalplanung“ (docs/personalplanung.md): links die Turniere mit dem
// Stand ihrer Besetzung, rechts die Eingeteilten und darunter alle, die für die
// gewählte Aufgabe infrage kommen, die Geeigneten zuerst. Der Reiter „Personen“
// führt die Verfügbarkeiten. Geprüft wird im Kern (kern/personalplan.h).
//
// Eingeteilt wird direkt in den Turnieren. Im Netz geht das am Hauptrechner.
#pragma once

#include "kern/personalplan.h"
#include "personalplantexte.h" // Urteile und Listen als Text
#include "seiten.h"

#include <QDialog>

#include <functional>
#include <memory>

class QTreeWidget;
class QTreeWidgetItem;

namespace tz {

// Örtliche Bestände der ESV und der WDSF als Quelle für Lizenzen. Sie werden erst
// gelesen, wenn eine Prüfung sie braucht. `v` muss die Quellen überleben.
Lizenzquellen lizenzquellen(const Veranstaltung &v);

QColor eignungsfarbe(Eignungsstufe s);

class PersonalplanSeite : public Seite {
    Q_OBJECT
public:
    explicit PersonalplanSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    void nachziehen(); // Veranstaltung hat sich auf anderem Weg geändert

    // --- Handlungen; öffentlich für den Selbsttest ---
    void waehleTurnier(int turnierId);
    void setzeRolle(Planrolle r);
    void waehleEingeteilten(Planrolle r, int personId); // der nächste Vorschlag ersetzt ihn
    bool teileEin(int personId);                        // statt des gewählten Eingeteilten, sonst zusätzlich
    bool nimmHeraus();
    struct Wer {
        bool richter = true;
        int id = 0;
    };
    // Trägt den Tag ein (kein Zustand = Angabe löschen). Rückgabe: Zahl der Turniere, in denen
    // danach jemand davon eingeteilt ist, obwohl er nicht kann.
    int setzeVerfuegbarkeiten(const QList<Wer> &wer, const std::vector<Verfuegbarkeit> &neu, const std::vector<std::string> &ohneAngabe);

    QTableWidget *turniere() const { return m_turniere; }
    QTreeWidget *besetzung() const { return m_besetzung; }
    QTableWidget *kandidaten() const { return m_kandidaten; }
    QTableWidget *personen() const { return m_personen; }
    QTabWidget *reiter() const { return m_reiter; }
    QLabel *meldung() const { return m_meldung; }
    QCheckBox *nurGeeignete() const { return m_nurGeeignete; }
    // Den gewählten Wertungsrichter (waehleEingeteilten) in allen noch nicht begonnenen Turnieren des Tages durch `neuId`
    // ersetzen, nach Vorschau und Bestätigung (R2-GV-5). Liefert die Zahl der geänderten Turniere.
    int ersetzeAmTag(int neuId);
    void setzeRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_frage = std::move(f); }
    void setzeUhr(std::function<std::string()> f) { m_uhr = std::move(f); }
    // Ersatz für die Sperrliste des Netzes (Selbsttest).
    void setzeSperrpruefung(std::function<QString(int)> f) { m_sperrpruefung = std::move(f); }

protected:
    void showEvent(QShowEvent *e) override;

private:
    void baueTurniere(QWidget *seite);
    void baueTurnierliste(QWidget *teiler);
    void baueBesetzung(QWidget *senkrecht);
    void baueKandidaten(QWidget *senkrecht);
    void verbindeTurniere();
    void verbindeKandidaten();
    void bauePersonen(QWidget *seite);
    void aktualisiere();
    void rechne();
    void fuelleTage();
    void fuelleTurniere();
    void waehleTurnierzeile();
    void zeigeTurnier(); // rechte Seite
    QTreeWidgetItem *zeigeEingeteilten(const Turnier &t, Planrolle r, int id, const QString &aufgabe);
    void fuelleBesetzung();
    template <typename P> void zeigeKandidat(const P &p, const Eignung &e, const Turnier &t, const QDate &lizenztag);
    void fuelleKandidaten();
    template <typename P> int zeigePerson(const P &p, bool richter, const QString &aufgabe, const QStringList &wo, const QDate &lizenztag);
    void fuellePersonen();
    void stelleKnoepfe();
    void bearbeiteVerfuegbarkeit(const QList<Wer> &wer);
    bool gesperrt(const Turnier *t);
    void melde(const QString &text, bool fehler = true);
    std::string jetzt() const;
    Turnier *gewaehltes() const;
    QString personName(Planrolle r, int id) const;
    QList<Wer> gewaehltePersonen() const;

    QTabWidget *m_reiter = nullptr;
    QComboBox *m_tag = nullptr;
    QCheckBox *m_nurOffene = nullptr, *m_nurGeeignete = nullptr;
    QTableWidget *m_turniere = nullptr, *m_kandidaten = nullptr, *m_personen = nullptr;
    QTreeWidget *m_besetzung = nullptr;
    QLabel *m_meldung = nullptr, *m_titel = nullptr, *m_bedarf = nullptr, *m_stand = nullptr;
    QComboBox *m_rolle = nullptr;
    QLineEdit *m_suche = nullptr, *m_personenSuche = nullptr;
    QPushButton *m_einteilen = nullptr, *m_tagErsetzen = nullptr, *m_herausnehmen = nullptr, *m_zeiten = nullptr, *m_personenZeiten = nullptr;
    int m_turnierId = 0, m_statt = 0;
    Planrolle m_planrolle = Planrolle::Wertungsrichter;
    std::unique_ptr<Personalplan> m_plan;
    Lizenzquellen m_quellen;
    std::string m_minute;
    bool m_fuellt = false, m_aendert = false;
    std::function<bool(const QString &, const QString &)> m_frage;
    std::function<std::string()> m_uhr;
    std::function<QString(int)> m_sperrpruefung;
};

// Verfügbarkeit einer oder mehrerer Personen je Tag der Veranstaltung.
class VerfuegbarkeitDialog : public QDialog {
    Q_OBJECT
public:
    // `stand`: bisherige Angaben (bei mehreren Personen die gemeinsamen).
    VerfuegbarkeitDialog(const QString &wer, const std::vector<std::string> &tage, const std::vector<Verfuegbarkeit> &stand, QWidget *eltern = nullptr);
    std::vector<Verfuegbarkeit> angaben() const;
    std::vector<std::string> ohneAngabe() const;
    void accept() override;

private:
    struct Zeile {
        std::string tag;
        QComboBox *art;
        QLineEdit *von, *bis;
    };
    QList<Zeile> m_zeilen;
    QLabel *m_fehler;
};

} // namespace tz
