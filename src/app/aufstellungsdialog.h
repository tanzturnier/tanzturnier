// Dialog „Aufstellungen …“: wer aus einer Formation oder Gruppe in der
// anstehenden Runde tanzt (docs/anforderungen-dtv.md 2.10 bis 2.10.2). Links die
// Teams mit ihrem Prüfergebnis, rechts die Aktiven in der Reihenfolge des
// Formblatts, mit Haken für „tanzt“ und in der ersten Runde des Teams auch für „Ersatz“.
// In den Folgerunden lässt sich nur einsetzen, wer dort getanzt hat oder gemeldet ist. Namen und Nummern aus der ESV sind nicht änderbar, nur die
// Aufstellung. Bei allen anderen Teams lassen sich Aktive eintragen, ändern und
// entfernen (kern/aufstellung.h, aktiveBearbeitbar).
//
// Digitale Startaufstellung (docs/schnittstelle-esv.md 9.5c): Bei Turnieren aus der ESV
// sieht der Dialog auf Knopfdruck nach, welche Teams online aufgestellt haben, und
// holt die Haken von dort. Von Hand ändern geht
// davor und danach wie immer. Der verbindliche Abruf legt die Teams fest und fragt
// deshalb nach; die Vorschau ändert nichts.
#pragma once

#include "esv/esvclient.h"
#include "kern/aufstellung.h"

#include <QDialog>
#include <QHash>

class QHBoxLayout;
class QComboBox;
class QGroupBox;
class QLabel;
class QListWidget;
class QTableWidget;
class QTableWidgetItem;
class QPushButton;

namespace tz {

class AufstellungsDialog : public QDialog {
    Q_OBJECT
public:
    AufstellungsDialog(const Veranstaltung &v, int turnierId, int runde, QWidget *eltern = nullptr);

    // Geänderte Aufstellungen je Runde und Team, in der Folge der ersten Änderung; anwenden mit berichtigeStartende
    struct Aenderung {
        int runde = 0, starterId = 0;
        std::vector<std::string> aktive;
    };
    const std::vector<Aenderung> &geaendert() const { return m_geaendert; }

    // Teams, deren Ersatzmeldung geändert wurde, mit dem neuen Stand; nach `geaendert` anwenden mit meldeErsatz
    std::vector<Rundenaufstellung> ersatzmeldungen() const;

    // Eingetragene, geänderte und entfernte Aktive in dieser Folge; vor `geaendert` anwenden (aendereAktive)
    const std::vector<Aktivenaenderung> &stammaenderungen() const { return m_stamm; }

    // Antworten der ESV in dieser Folge; mit merkeAbruf übernehmen (vor `geaendert`)
    struct Abruf {
        int runde = 0;
        DigitaleAufstellung aufstellung;
    };
    const std::vector<Abruf> &abrufe() const { return m_abrufe; }
    // Teams, deren neue Startkarte als geprüft bestätigt wurde (bestaetigeStartkarte)
    const std::vector<int> &bestaetigteStartkarten() const { return m_bestaetigt; }

    // Fragt für alle Teams nach, wer online aufgestellt hat. Nur ansehen: ändert nichts, auch nicht bei der ESV.
    void seheNach();

    void reject() override; // hält einen laufenden Abruf an; fragt nach, wenn sonst Gelesenes verloren ginge

    // Wendet eine Änderung auf das gewählte Team an; leer = angenommen, sonst der Grund.
    QString aendere(const std::string &alt, const std::optional<Aktiver> &neu);
    void kreuzeAlleAn();

    // Für den Selbsttest
    QComboBox *rundenwahl() const { return m_rundenwahl; }
    QListWidget *teams() const { return m_teams; }
    enum Spalte { Tanzt, Ersatz };
    QTableWidget *aktive() const { return m_aktive; }
    QLabel *befund() const { return m_befund; }
    QGroupBox *esvKasten() const { return m_esv; }
    QPushButton *esvNachsehen() const { return m_esvNachsehen; }
    QPushButton *esvAlle() const { return m_esvAlle; }
    QPushButton *esvTeam() const { return m_esvTeam; }
    QPushButton *esvVorschau() const { return m_esvVorschau; }
    QPushButton *esvStartkarte() const { return m_esvStartkarte; }
    QLabel *esvStand() const { return m_esvStand; }
    QLabel *esvMeldung() const { return m_esvMeldung; }
    bool laeuft() const { return m_laeuft; }

private:
    QHBoxLayout *baueTeams();
    void baueEsv();
    void zeigeRunde();
    void zeigeTeam();
    void uebernimm(QTableWidgetItem *was = nullptr);
    void bearbeite(bool neu);
    void entferne();
    void setzeKnoepfe();
    const Starter *gewaehlt() const;
    std::vector<std::string> stand(int starterId) const;
    void pruefeTeam(int zeile);
    void setzeAufstellung(int starterId, const std::vector<std::string> &aktive);
    void setzeErsatz(int starterId, const std::vector<std::string> &ersatz);
    int startnummer(int starterId) const;
    bool meldetErsatz(int starterId) const; // die gewählte Runde ist die erste des Teams, und das Regelwerk kennt Ersatz

    // ESV
    const Turnier *turnier() const;
    QString verbindlichGrund() const; // leer = für die gewählte Runde darf verbindlich abgerufen werden
    QDateTime rundenbeginn() const;   // nur bei einer früheren Runde
    bool fruehereRunde() const;
    QList<int> offeneTeams() const;   // für die Runde noch nicht abgerufen
    QString onlineText(int starterId) const; // Zusatz in der Teamliste, leer = noch nicht nachgesehen
    QStringList nachsehergebnis() const;
    void rufeAb(const QList<int> &starter, bool verbindlich);
    void naechsterAbruf();
    void beantworte(int starterId, const EsvErgebnis<EsvStartaufstellung> &e);
    void uebernimmAntwort(const Starter &s, DigitaleAufstellung &a);
    void behalteLetztenStand(const Turnier &t, const std::string &kuerzel, const std::string &meldung);
    void merke(const DigitaleAufstellung &a);
    void beendeAbruf(const QString &fehler = {});
    void bestaetigeKarte();
    const DigitaleAufstellung *bekannteAufstellung(const Turnier &t, int starterId) const;
    void setzeEsvKnoepfe(bool digital);
    QStringList abrufstand(const Turnier &t, const Starter &s) const;
    void zeigeEsv();
    bool frage(const QString &text, const QString &verb);

    Veranstaltung m_v; // Arbeitskopie
    int m_turnier, m_runde;
    bool m_fuellt = false;
    std::vector<Aenderung> m_geaendert;
    QComboBox *m_rundenwahl = nullptr; // nur, wenn es mehrere Runden gibt
    std::vector<Aktivenaenderung> m_stamm;
    std::vector<int> m_ersatz; // Teams mit geänderter Ersatzmeldung
    QListWidget *m_teams;
    QTableWidget *m_aktive;
    QPushButton *m_neu, *m_bearbeiten, *m_entfernen, *m_alle;
    QLabel *m_befund;

    const int m_aktuell; // Runde, vor der oder in der das Turnier steht
    EsvClient m_client;
    QList<int> m_offen; // Teams des laufenden Abrufs
    bool m_laeuft = false, m_verbindlich = false, m_gelesen = false, m_alleNachsehen = false;
    int m_uebernommen = 0, m_ohne = 0, m_konflikte = 0;
    QHash<int, DigitaleAufstellung> m_vorschau; // Starter → zuletzt angesehen, für die gewählte Runde
    std::vector<Abruf> m_abrufe;
    std::vector<int> m_bestaetigt;
    QGroupBox *m_esv;
    QPushButton *m_esvNachsehen, *m_esvAlle, *m_esvTeam, *m_esvVorschau, *m_esvStartkarte, *m_ok;
    QLabel *m_esvStand, *m_esvMeldung;
};

} // namespace tz
