// Dialoge für die Ausgaben außerhalb des Drucks:
// - „Ergebnisse als Webseiten exportieren“ (src/html, exportiereHtml): Webseiten
//   und/oder Textdateien, eigenes Layout, Schalter für den automatischen
//   Export nach jeder Runde (liveexport.h), Hochladen per SFTP/FTPES
//   (src/upload, Reiter „Hochladen“ in exporthochladen.cpp);
// - „ESV-Ergebnisdatei speichern“ / „ESV-Ausfallmeldung speichern“ (src/esv).
//
// Der ESV-Dialog speichert die Datei ohne Lizenz. An die ESV senden darf nur,
// wer am Tag des Turniers eine Programmlizenz mit dem Modul DTV hat (ADR-26).
// Kennwörter gehen nur in den Geheimspeicher (upload/zugangsdaten.h), nie in
// die Einstellungen.
//
// Geöffnet werden die Dialoge über fuehreAus() (druckoptionen.h), damit der
// Selbsttest sie ohne exec() bedienen kann. Rückfragen und Dateiwahl lassen
// sich über exportErsatz() ersetzen.
#pragma once

#include "esv/esv.h"
#include "html/htmlexport.h"
#include "kern/modell.h"
#include "lizenz/lizenz.h"
#include "upload/upload.h"

#include <QDialog>
#include <QList>
#include <QString>
#include <QThreadPool>

#include <atomic>
#include <array>
#include <functional>
#include <memory>

class QHBoxLayout;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QGroupBox;
class QTextBrowser;

namespace tz {

class EsvClient;
struct EsvAntwort;
template <typename T>
struct EsvErgebnis;

// Antwort auf „Zum Senden fehlt eine Programmlizenz“.
enum class Lizenzwahl { Abbrechen, Eintragen, DateiSpeichern };

// Ersatz für Rückfragen, Dateiwahl und Lizenz (Selbsttest); leer = echte Dialoge.
struct ExportErsatz {
    std::function<bool(const QString &titel, const QString &text)> rueckfrage;
    // Vorschlag (Ordner bzw. Dateipfad) → gewählter Pfad, leer = abgebrochen.
    std::function<QString(const QString &vorschlag)> dateiwahl;
    std::function<Lizenzpruefung(const QDate &tag)> lizenz;
    std::function<Lizenzwahl(const QString &text)> lizenzwahl;
};
ExportErsatz &exportErsatz();

// Maßgeblicher Tag für die Lizenz: Tag des Turniers, sonst der Veranstaltung, sonst heute.
QDate lizenztag(const Veranstaltung &v, const Turnier &t);
// Programmlizenz an diesem Tag (im Selbsttest über exportErsatz().lizenz ersetzt).
Lizenzpruefung programmlizenzAm(const QDate &tag);
// Sperre vor jedem Senden an ESV und WDSF: Gilt am Turniertag eine Lizenz mit dem Modul?
// Sonst nennt ein Dialog den Mangel; darin lässt sie sich eintragen, mit `dateiSpeichern`
// auch die Datei ablegen. Falsch = nicht senden.
bool lizenzZumSenden(QWidget *eltern, const QDate &tag, Lizenzmodul modul, const std::function<void()> &dateiSpeichern = {});
// Sperre für alles, was an die ESV gesendet wird: In einer Testveranstaltung der Grund, sonst leer.
// Für die WDSF steht dieselbe Sperre in den Plänen (wdsf/wdsfupload.h, wdsf/wdsfoffizielle.h).
QString esvTestsperre(const Veranstaltung &v);
// Hat die Veranstaltung ein Turnier mit ESV-Nummer, dessen Ergebnis sich mangels
// Programmlizenz nicht senden lässt? Testveranstaltungen und Turniere mit schon
// gespeicherter ESV-Datei zählen nicht.
bool esvVersandlizenzFehlt(const Veranstaltung &v);
// Satz für die Dialoge, die von der ESV herunterladen; leer mit gültiger Lizenz.
QString esvHerunterladenHinweis();

class HtmlExportDialog : public QDialog {
    Q_OBJECT
public:
    // turnierIndex >= 0: Umfang „dieses Turnier“ vorgewählt.
    HtmlExportDialog(const Veranstaltung &v, int turnierIndex, QWidget *eltern = nullptr);
    // Bricht ein laufendes Hochladen bzw. eine Verbindungsprüfung ab und wartet kurz.
    ~HtmlExportDialog() override;

    HtmlExportOptionen optionen() const;
    QString zielordner() const;
    void setzeZielordner(const QString &pfad);
    // Führt den Export aus (mit Rückfrage bei fremdem, nicht leerem Ordner),
    // zeigt Fehler/Hinweise im Dialog und merkt die Einstellungen.
    // false: abgebrochen oder Fehler.
    bool exportiere();
    const HtmlExportErgebnis &ergebnis() const { return m_ergebnis; }

    QComboBox *umfangWahl() const { return m_umfang; }
    QComboBox *auswahl() const { return m_auswahl; }
    QTextBrowser *bericht() const { return m_bericht; }
    QCheckBox *formatHtml() const { return m_formatHtml; }
    QCheckBox *formatText() const { return m_formatText; }
    // „Nach jeder Runde automatisch exportieren“ (je Veranstaltung, dieser Rechner).
    QCheckBox *liveSchalter() const { return m_live; }
    // Tabelle „was erscheint wann“: Zeile wie in HtmlPhasen, Spalte 0 vor Start, 1 nach Start, 2 nach Ende;
    // nullptr = diesen Inhalt gibt es in dieser Phase nicht.
    QCheckBox *phasenSchalter(int zeile, int phase) const { return m_phasen[static_cast<std::size_t>(zeile)][static_cast<std::size_t>(phase)]; }
    QComboBox *endeWahl() const { return m_ende; }
    // „Nach dem Export hochladen“ (Reiter „Hochladen“).
    QGroupBox *hochladenSchalter() const { return m_hochladen; }
    // Läuft gerade ein Hochladen oder eine Verbindungsprüfung im Hintergrund?
    bool beschaeftigt() const { return m_beschaeftigt; }
    // Schließen während des Hochladens: erst nach Rückfrage.
    void reject() override;

    // Selbsttest: Klick auf „Abbrechen“ beim Hochladen ist angekommen.
    bool hochladenAbgebrochen() const { return m_abbruch; }

private:
    struct Aufbau;
    struct Hochladeaufbau;
    bool ordnerErlaubt(const QString &ordner);
    void nimmVomServer();
    void aktualisiereExportKnopf();
    void fuelleAuswahl();
    void ladeEinstellungen();
    void merkeEinstellungen() const;
    void merkeJeVeranstaltung() const;
    void zeigeLiveStand();
    void waehleOrdner();
    void setzePhasen(const HtmlPhasen &p, bool erstNachAbschluss);
    HtmlPhasen phasen() const;
    // Reiter „Hochladen“ (exporthochladen.cpp)
    QWidget *baueHochladen();
    void ladeHochladen(bool jeVeranstaltung, bool an, const UploadZugang &z);
    UploadZugang zugang() const;
    void aktualisiereHochladen();
    void zeigeHostschluessel();
    void merkeKennwort();
    void testeVerbindung();
    void holeUndBestaetigeHostschluessel(const QString &alter, std::function<void()> danach);
    void pruefeAnmeldung();
    void starteHochladen(const QString &ordner, bool ueberschreiben = false);
    void merkeHochladen(const UploadAbgleich &a, const QString &ziel);
    void meldeHochgeladen(const UploadAbgleich &a, const QString &ziel);
    bool fragtUeberschreiben(const QString &grund);
    void meldeHochladefehler(const UploadAbgleich &a, const QString &ziel, const QString &ordner, const QString &fpVorher);
    void setzeBeschaeftigt(bool an, const QString &text);
    // Arbeit im Hintergrund-Thread, Ergebnis zurück im Thread der Oberfläche.
    template <typename Arbeit, typename Danach> void imHintergrund(Arbeit arbeit, Danach danach);

    const Veranstaltung &m_v;
    int m_turnier;
    HtmlExportErgebnis m_ergebnis;
    QLineEdit *m_ordner, *m_titel, *m_untertitel, *m_farbe;
    QComboBox *m_umfang, *m_auswahl, *m_farbschema, *m_sprache;
    QCheckBox *m_nurGeaenderte, *m_wertungen, *m_gegenRegel, *m_vereine, *m_nichtDurchgefuehrt, *m_ausgefalleneWeg, *m_suchmaschinen, *m_paarlisten;
    QCheckBox *m_formatHtml, *m_formatText, *m_live;
    QLabel *m_liveStand;
    std::array<std::array<QCheckBox *, 3>, 5> m_phasen{};
    QComboBox *m_ende = nullptr;
    QGroupBox *m_vorlage;
    QLineEdit *m_vorlageOrdner, *m_vorlageCss;
    QPlainTextEdit *m_vorlageKopf, *m_vorlageFuss;
    QCheckBox *m_stilErsetzen;
    QTextBrowser *m_bericht;
    QPushButton *m_exportieren, *m_ordnerOeffnen, *m_browser;

    QGroupBox *m_hochladen = nullptr;
    QComboBox *m_protokoll = nullptr;
    QLineEdit *m_server = nullptr, *m_benutzer = nullptr, *m_kennwort = nullptr, *m_verzeichnis = nullptr,
              *m_schluessel = nullptr, *m_webadresse = nullptr, *m_unterverzeichnis = nullptr;
    QSpinBox *m_port = nullptr;
    QCheckBox *m_anhaengen = nullptr, *m_kennwortMerken = nullptr;
    QLabel *m_zielAnzeige = nullptr, *m_hostAnzeige = nullptr, *m_hochladenStand = nullptr;
    QWidget *m_schluesselZeile = nullptr;
    QWidget *m_erweitert = nullptr; // Port, Schlüsseldatei, Identität
    QPushButton *m_ansehen = nullptr, *m_linkKopieren = nullptr, *m_vomServer = nullptr;
    bool m_laedtHoch = false, m_entfernt = false; // Hochladen bzw. „Vom Server nehmen“ läuft
    QPushButton *m_testen = nullptr, *m_hostVergessen = nullptr, *m_abbrechen = nullptr;
    QThreadPool m_pool;              // ein Thread für Netzarbeit, nie im Thread der Oberfläche
    std::atomic<bool> m_abbruch{false};
    std::function<void()> m_abbrechenAktion; // bricht die laufende Netzarbeit ab
    bool m_beschaeftigt = false;
};

class EsvDialog : public QDialog {
    Q_OBJECT
public:
    enum class Art { Ergebnis, Ausfall };
    // Wo ein Fehler zu beheben ist (Knopf „… bearbeiten …“ im Dialog).
    enum class Korrektur { Keine, Wertungsrichter, Offizielle, Starter, Turnier };
    EsvDialog(const Veranstaltung &v, int turnierIndex, Art art, QWidget *eltern = nullptr);

    // Mit true zeigt der Dialog Knöpfe wie „Wertungsrichter bearbeiten …“; ein
    // Klick merkt das Ziel (korrektur()), sendet korrekturGewuenscht und schließt
    // den Dialog. Ohne (Vorgabe) steht dort, wo korrigiert wird.
    void setzeKorrekturMoeglich(bool an);
    Korrektur korrektur() const { return m_korrektur; }
    // Gruppen der Befundliste (Art des Befunds → betroffene Personen/Runden).
    int gruppenAnzahl() const { return static_cast<int>(m_gruppen.size()); }

    const QList<esv::Befund> &befunde() const { return m_befunde; }
    bool hatFehler() const;
    // „Trotzdem speichern“ (nur bei Fehlern sichtbar).
    void setzeTrotzdem(bool an);
    // Erzeugt die Datei und schreibt ihre Bytes unverändert. Leerer Pfad:
    // Dateiwahl (bzw. Ersatz). false: abgebrochen, gesperrt oder Schreibfehler.
    bool speichere(const QString &pfad = {});
    QString gespeichert() const { return m_gespeichert; }
    // Sendet dieselben Bytes an die ESV (Zugang unter Turnier → Zugangsdaten DTV/WDSF …),
    // nach einer Rückfrage. Ohne Programmlizenz für den Turniertag steht dort, was
    // fehlt, und es geht nichts hinaus. false: gesperrt, kein Zugang, abgelehnt oder schon
    // unterwegs; das Ergebnis steht später im Status (gesendet()).
    bool sende();
    bool sendet() const { return m_sendet; }
    bool gesendet() const { return m_gesendet; }
    // Die ESV hat in diesem Dialog etwas angenommen; bleibt auch nach einem weiteren, gescheiterten Versuch.
    bool angenommen() const { return m_angenommen; }
    QString statusText() const;
    QPushButton *sendeKnopf() const { return m_senden; }
    QString dateiname() const;

    QListWidget *befundListe() const { return m_liste; }
    // Warnung bei eigener/abgeleiteter Fassung (leer = mitgelieferte DTV-Fassung).
    QString regelwerkWarnung() const { return m_regelwerkWarnung; }

signals:
    void korrekturGewuenscht(tz::EsvDialog::Korrektur ziel);

private:
    QHBoxLayout *baueKorrekturzeile();
    struct Gruppe {
        esv::Schwere schwere = esv::Schwere::Hinweis;
        QString titel;          // Kopfzeile (bei einem Eintrag: der Befundtext)
        QString erlaeuterung;   // voller Befundtext der Art (Tooltip)
        QStringList eintraege;  // betroffene Personen/Runden; leer = Einzelbefund
        Korrektur ziel = Korrektur::Keine;
    };
    void pruefe();
    void aktualisiereKnopf();
    bool lizenzVorhanden(); // fragt sonst nach: eintragen, Datei speichern oder abbrechen
    static void betitele(Gruppe &g, const QString &schluessel);
    QList<Gruppe> gruppenDerSchwere(esv::Schwere s) const;
    void gruppiere();
    QString sendehindernis(const esv::Ergebnisdatei &d) const; // leer = Senden geht
    bool bestaetigeSenden(const esv::Ergebnisdatei &d);
    void zeigeAntwort(const EsvErgebnis<EsvAntwort> &e, qsizetype bytes);
    void zeigeGruppen();
    void klappe(QListWidgetItem *kopf);
    void korrigiere(Korrektur ziel);

    const Veranstaltung &m_v;
    int m_turnier;
    Art m_art;
    QList<Gruppe> m_gruppen;
    Korrektur m_korrektur = Korrektur::Keine;
    bool m_korrekturMoeglich = false;
    QList<QPushButton *> m_korrekturKnoepfe; // Index = Korrektur - 1
    QLabel *m_korrekturHinweis;
    QList<esv::Befund> m_befunde;
    QString m_gespeichert, m_regelwerkWarnung;
    EsvClient *m_client = nullptr; // erst beim Senden angelegt
    QPushButton *m_senden = nullptr;
    bool m_sendet = false, m_gesendet = false, m_angenommen = false;
    QListWidget *m_liste;
    QCheckBox *m_trotzdem;
    QPushButton *m_speichern;
    QLabel *m_status, *m_zaehlung;
};

// Öffnen (modal über fuehreAus()).
void zeigeHtmlExport(const Veranstaltung &v, int turnierIndex, QWidget *eltern);
// `korrigieren`: wird nach dem Schließen mit dem gewählten Ziel aufgerufen
// (z. B. Hauptfenster::zeigeSeite); leer = keine Korrekturknöpfe im Dialog.
// Rückgabe: true, wenn eine Datei gespeichert wurde.
bool zeigeEsvDatei(const Veranstaltung &v, int turnierIndex, EsvDialog::Art art, QWidget *eltern,
                   std::function<void(EsvDialog::Korrektur)> korrigieren = {}, bool *angenommen = nullptr);

} // namespace tz
