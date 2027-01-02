// Seiten der zentralen Listen einer Veranstaltung: Wertungsrichter,
// Turnierleitung/Offizielle und Starter. Die Turniere verweisen über IDs auf
// diese Einträge (Zuteilung, Rollen, Meldungen).
#pragma once

#include <QHash>
#include <QPair>

#include "esvlizenzen.h"
#include "seiten.h"
#include "wdsflizenzen.h"
#include "zweabgleich.h"

#include <functional>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QGridLayout;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QSpinBox;
class QSplitter;
class QStackedWidget;
class QVBoxLayout;

namespace tz {

// Spalte „Lizenzen (WDSF)“ der Seiten Wertungsrichter und Turnierleitung samt
// Abfrage: von selbst, sobald eine MIN eingetragen ist, oder für die ganze Liste.
class WdsfLizenzspalte : public QObject {
    Q_OBJECT
public:
    // `fuellt`: Merker der Seite, unter dem Änderungen an der Tabelle keine Eingabe sind.
    WdsfLizenzspalte(Kontext &k, bool richter, QTableWidget *tabelle, int spalteMin, int spalteLizenz, bool &fuellt, QWidget *eltern);
    QPushButton *knopf() const { return m_knopf; }
    QLabel *meldung() const { return m_meldung; }
    void zeige(int zeile);
    // Fragt zur MIN dieser Person; ohne MIN, Token und Bestand geschieht nichts.
    void pruefe(int personId);
    enum class Umfang { Alle, Fehlende }; // Fehlende: ohne gespeicherten Stand zur MIN
    // `vonHand`: Der Schlüsselspeicher darf nachfragen, und es gibt immer eine Meldung.
    void holeAlle(Umfang umfang, bool vonHand);
    bool laeuft() const;
    std::function<void(int zeile)> beiStammdaten; // Name oder Nation kam von der WDSF

private:
    struct Frage {
        int id = 0, min = 0;
        bool bestandZuerst = true;
    };
    void frage(const QList<Frage> &wen, bool vonHand);
    // Antwort zu einer eben eingetragenen MIN bzw. aus dem Abruf der ganzen Liste
    void uebernimmEinzelne(int personId, int min, const WdsfMinPruefer::Ergebnis &e);
    void uebernimmAusListe(int personId, int min, const WdsfMinPruefer::Ergebnis &e);
    void zeigeStammdaten(int zeile, const QString &name, const QString &nation);
    template <typename F> bool mit(int personId, F f); // f(person, zeile)
    void melde(const QString &text, bool fehler);
    void beende();
    Kontext &m_k;
    bool m_richter;
    QTableWidget *m_tabelle;
    int m_spalteMin, m_spalteLizenz;
    bool &m_fuellt;
    WdsfMinPruefer *m_pruefer;
    QPushButton *m_knopf;
    QLabel *m_meldung;
    // Laufender Abruf der ganzen Liste
    int m_offen = 0, m_gesamt = 0, m_ohneMin = 0, m_auffaellig = 0, m_ausBestand = 0;
    std::string m_bestandstag;
    bool m_geaendert = false, m_wartetAufBestand = false;
    QString m_fehler;
    QStringList m_andereNamen;
};

class WertungsrichterSeite : public Seite {
    Q_OBJECT
public:
    explicit WertungsrichterSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    QTableWidget *tabelle() const { return m_tabelle; }
    // Neuer Eintrag mit nächster Kennung; liefert die ID.
    int fuegeHinzu();
    // Export des ZWE-Portals (*.zwex) in die Liste übernehmen; das Ergebnis steht unter der Tabelle.
    // Ist ein Zugang zur ESV hinterlegt, prüft das Programm die Eingelesenen danach dort anhand der DTV-ID.
    // false: nichts übernommen, der Grund steht in `fehler`.
    bool importiereZwe(const QString &pfad, QString *fehler = nullptr);

private:
    void zelleGeaendert(QTableWidgetItem *item);
    void zeigeNationssprache(int zeile);
    void entferne();
    void pruefeEsv(int personId);
    void zeigeEsvStand(int zeile);
    void gleicheMitEsvAb(const std::vector<int> &personen, const QString &importtext, bool auffaellig);
    struct Importlauf {
        Zweabgleich abgleich;
        QString importtext;
        bool auffaellig = false; // schon der Import hatte Hinweise
        bool geaendert = false;
    };
    void meldeImport(const Importlauf &lauf, const QString &zusatz, bool rot);
    void uebernimmAbgleich(Importlauf &lauf, const QString &dtvId, const EsvIdPruefer::Ergebnis &e);
    void beendeAbgleich(const Importlauf &lauf);
    QTableWidget *m_tabelle;
    QLabel *m_zaehler;
    EsvIdPruefer *m_abgleich; // Eingelesene bei der ESV gegenprüfen; eigener, damit eine einzelne Prüfung ihn nicht abbricht
    QPushButton *m_zwe;
    QLabel *m_esvMeldung;
    EsvIdPruefer *m_esv;
    WdsfLizenzspalte *m_wdsf;
    bool m_fuellt = false;

public:
    QLabel *esvMeldung() const { return m_esvMeldung; } // Selbsttest
    bool esvLaeuft() const;
    WdsfLizenzspalte *wdsf() const { return m_wdsf; }
};

class OffizielleSeite : public Seite {
    Q_OBJECT
public:
    explicit OffizielleSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    QTableWidget *tabelle() const { return m_tabelle; }

private:
    void zelleGeaendert(QTableWidgetItem *item);
    void pruefeEsv(int personId);
    void zeigeEsvStand(int zeile);
    QTableWidget *m_tabelle;
    QLabel *m_esvMeldung;
    EsvIdPruefer *m_esv;
    WdsfLizenzspalte *m_wdsf;
    bool m_fuellt = false;

public:
    QLabel *esvMeldung() const { return m_esvMeldung; } // Selbsttest
    bool esvLaeuft() const;
    WdsfLizenzspalte *wdsf() const { return m_wdsf; }
};

// Zentrale Starterliste mit Suche und Auswahl nach Art (Paare, Einzel, Formationen)
// und Disziplin (Latein, Formation Latein, …); rechts die Angaben des gewählten Starters
// und seine Teilnahme an den Turnieren (ankreuzbar). Umschaltbar auf „nach
// Turnieren“: Turnier wählen, darunter dessen Meldungen (Startliste).
class StarterSeite : public Seite {
    Q_OBJECT
public:
    explicit StarterSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;

    // Für den Selbsttest.
    QTableWidget *liste() const { return m_liste; }
    QLineEdit *suche() const { return m_suche; }
    QListWidget *teilnahme() const { return m_teilnahme; }
    QCheckBox *equality() const { return m_equality; }
    QComboBox *artWahl() const { return m_art; }
    QLineEdit *nachname() const { return m_herrNach; }
    QLineEdit *nachnamePartnerin() const { return m_dameNach; }
    QLineEdit *teamname() const { return m_team; }
    QLineEdit *kurzname() const { return m_kurzname; }
    QLineEdit *musikthema() const { return m_musik; }
    QLineEdit *trainer() const { return m_trainer; }
    QLabel *zulassungHinweis() const { return m_zulassungHinweis; }
    // WDSF-Lizenz zur gerade eingetragenen MIN (Partner oder Partnerin); nur Anzeige, nicht gespeichert.
    QLineEdit *wdsfId(bool partnerin) const { return partnerin ? m_dameWdsf : m_herrWdsf; }
    QLabel *wdsfMeldung() const { return m_wdsfMeldung; }
    bool wdsfLaeuft() const;
    void waehleStarter(int id); // hebt die Auswahl auf, wenn sie den Starter ausblendet
    int gewaehlterStarter() const { return m_starter; }
    int neuerStarter();
    // Startnummern an alle Gemeldeten nach den Einstellungen der Veranstaltung: Dialog mit
    // Vorschau bzw. ohne Dialog (Selbsttest). Vorher Sicherung; bei Fehlschlag bleibt alles.
    void oeffneNummernvergabe();
    bool vergebeNummern(QString *fehler = nullptr);
    QPushButton *nummernKnopf() const { return m_nummernKnopf; }
    QLabel *nummernHinweisText() const { return m_nummernHinweise; }
    // Ansicht „alle Starter“ bzw. „nach Turnieren“ (mit Turnier-Index).
    void zeigeAlle();
    void zeigeNachTurnieren(int turnier);
    bool nachTurnieren() const;
    StartlisteSeite *startliste() const { return m_startliste; }
    QComboBox *turnierWahl() const { return m_turnierWahl; }
    // Umschalten der Ansicht (verändert nichts; am Arbeitsplatz frei, 2026-12-21).
    QPushButton *knopfAlle() const { return m_knopfAlle; }
    QPushButton *knopfTurniere() const { return m_knopfTurniere; }
    // Auswahl über der Liste: Knopf je Art (-1 = alle, sonst StarterArt) und Disziplin.
    // Verändert nichts, daher am Arbeitsplatz mitsamt der Suche frei.
    QWidget *filterleiste() const { return m_filterleiste; }
    QPushButton *artKnopf(int art) const;
    QComboBox *disziplinWahl() const { return m_disziplin; }

private:
    void baueNachTurnieren();
    void baueListe(QSplitter *split);
    void baueFilter(QWidget *links);
    void baueDetail(QSplitter *split);
    QLineEdit *feld(const QString &platzhalter);
    QGridLayout *personZeile(QLineEdit *&vor, QLineEdit *&nach, QLineEdit *&dtv, QLineEdit *&wdsf);
    void baueFormular();
    void baueVerein();
    void baueTeilnahme(QVBoxLayout *rl);
    void verbinde();
    QString teilnahmeAbgelehnt(int turnier, const Starter &s, bool melden) const; // Grund oder leer
    bool darfHerausnehmen(const Turnier &t, int nummer);
    void fuelleTurnierWahl();
    void fuelleListe();
    void filtere();
    void filterGewaehlt(); // wie filtere(); die Angaben rechts folgen der sichtbaren Liste
    void waehleSichtbaren();
    void fuelleDisziplinen();
    void zaehleArten();
    void filterAufheben();
    int artFilter() const; // -1 = alle, sonst StarterArt
    void zeigeDetail();
    void pruefeWdsf(bool partnerin);
    void detailGeaendert();
    void teilnahmeGeaendert(QListWidgetItem *item);
    void nummerGeaendert();
    void loesche();
    void zeigeSperrknopf();
    Starter *starter() const;

    QLineEdit *m_suche;
    QWidget *m_filterleiste;
    QButtonGroup *m_artFilter; // Kennung = StarterArt + 1, 0 = alle
    QComboBox *m_disziplin;
    QPushButton *m_sperren;
    QTableWidget *m_liste;
    QLabel *m_zaehler;
    QWidget *m_detail;
    QComboBox *m_art;
    QLineEdit *m_herrVor, *m_herrNach, *m_herrDtv, *m_herrWdsf;
    QLineEdit *m_dameVor, *m_dameNach, *m_dameDtv, *m_dameWdsf;
    QLineEdit *m_team, *m_kurzname, *m_musik, *m_trainer, *m_verein, *m_ltv, *m_nation, *m_paarId, *m_wdsfKennung;
    // Equality-Paar (TSO 2027 Anhang 8): Kennzeichen, neutrale Beschriftung, Hinweise beim Melden.
    QCheckBox *m_equality;
    QLabel *m_beschriftungPartner, *m_beschriftungPartnerin, *m_zulassungHinweis, *m_esvHinweis;
    void zeigeZulassung(const Starter *s);
    QPushButton *m_buchLoeschen = nullptr; // Startbuchstand verwerfen (Partnerwechsel, TAF F.2.8.8)
    WdsfMinPruefer *m_wdsf;
    QLabel *m_wdsfMeldung;
    // Nur die Felder, die zur Art des Starters gehören (Paar, Einzel, Team).
    void zeigeFelder(const Starter &s);
    QFormLayout *m_formular;
    QGridLayout *m_zeilePartner, *m_zeilePartnerin;
    QLabel *m_beschriftungId;
    QSpinBox *m_nummer;
    QLabel *m_nummerHinweis;
    QListWidget *m_teilnahme;
    QPushButton *m_nummernKnopf;
    QLabel *m_nummernHinweise;
    void zeigeNummernHinweise(const QString &meldung = {});
    QString nummernvergabeGesperrt() const; // Grund oder leer
    QPushButton *m_knopfAlle, *m_knopfTurniere;
    QStackedWidget *m_ansichten;
    QComboBox *m_turnierWahl;
    StartlisteSeite *m_startliste;
    int m_starter = 0;
    bool m_fuellt = false;
};

} // namespace tz
