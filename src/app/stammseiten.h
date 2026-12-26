// Seiten der zentralen Listen einer Veranstaltung: Wertungsrichter,
// Turnierleitung/Offizielle und Starter. Die Turniere verweisen über IDs auf
// diese Einträge (Zuteilung, Rollen, Meldungen).
#pragma once

#include <QHash>
#include <QPair>

#include "seiten.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QGridLayout;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QSpinBox;
class QStackedWidget;

namespace tz {

class EsvIdPruefer;

class WertungsrichterSeite : public Seite {
    Q_OBJECT
public:
    explicit WertungsrichterSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    QTableWidget *tabelle() const { return m_tabelle; }
    // Neuer Eintrag mit nächster Kennung; liefert die ID.
    int fuegeHinzu();

private:
    void zelleGeaendert(QTableWidgetItem *item);
    void zeigeNationssprache(int zeile);
    void entferne();
    void pruefeEsv(int personId);
    void zeigeEsvStand(int zeile);
    QTableWidget *m_tabelle;
    QLabel *m_zaehler;
    QLabel *m_esvMeldung;
    EsvIdPruefer *m_esv;
    bool m_fuellt = false;

public:
    QLabel *esvMeldung() const { return m_esvMeldung; } // Selbsttest
    bool esvLaeuft() const;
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
    bool m_fuellt = false;

public:
    QLabel *esvMeldung() const { return m_esvMeldung; } // Selbsttest
    bool esvLaeuft() const;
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
    QLineEdit *musikthema() const { return m_musik; }
    QLineEdit *trainer() const { return m_trainer; }
    QLabel *zulassungHinweis() const { return m_zulassungHinweis; }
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
    void detailGeaendert();
    void teilnahmeGeaendert(QListWidgetItem *item);
    void nummerGeaendert();
    void loesche();
    Starter *starter() const;

    QLineEdit *m_suche;
    QWidget *m_filterleiste;
    QButtonGroup *m_artFilter; // Kennung = StarterArt + 1, 0 = alle
    QComboBox *m_disziplin;
    QTableWidget *m_liste;
    QLabel *m_zaehler;
    QWidget *m_detail;
    QComboBox *m_art;
    QLineEdit *m_herrVor, *m_herrNach, *m_herrDtv, *m_herrWdsf;
    QLineEdit *m_dameVor, *m_dameNach, *m_dameDtv, *m_dameWdsf;
    QLineEdit *m_team, *m_musik, *m_trainer, *m_verein, *m_ltv, *m_nation, *m_paarId;
    // Equality-Paar (TSO 2027 Anhang 8): Kennzeichen, neutrale Beschriftung, Hinweise beim Melden.
    QCheckBox *m_equality;
    QLabel *m_beschriftungPartner, *m_beschriftungPartnerin, *m_zulassungHinweis, *m_esvHinweis;
    void zeigeZulassung(const Starter *s);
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
