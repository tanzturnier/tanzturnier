// Kopplung Veranstaltung <-> Mehrplatz-Netzmodul (Stufe 2a: Finden und
// Verbinden, Arbeitsplatz nur lesend). Ohne Oberfläche, damit sie sich mit
// zwei Knoten im selben Prozess testen lässt (tst_netzbetrieb, Selbsttest).
//
// Abhängigkeiten (arc42 Abschnitt 5): src/netz kennt weder kern noch daten;
// diese Schicht in src/app verbindet beide. Konzept:
// docs/architektur/mehrplatz.md, Abschnitt 12 und „Stufe 2a“.
//
// Datenübertragung in 2a: Der Hauptrechner stellt nach jeder Änderung den
// VOLLSTÄNDIGEN Stand (nachJson, kompakt, qCompress) als Auftrag im Bereich
// „veranstaltung“ ein und verdichtet sein Protokoll sofort auf diesen Stand.
// Ein Arbeitsplatz übernimmt die jüngste Nutzlast (Änderung oder Basis eines
// Abzugs), verdichtet seine Kopie ebenso und meldet den Stand der Oberfläche.
// Nachholen nach Abbruch erledigt das Netzmodul über Position und Abzug.
//
// Stufe 2b Teil 1 (Arbeitsplätze bearbeiten): Übertragen wird je TEIL statt
// immer das Ganze. Teile sind der „Kopf“ (alles außer den Turnieren, dazu die
// Reihenfolge der Turnier-IDs) und jedes Turnier. Ein Teil ist genau der
// Ausschnitt aus nachJson() – neue Modellfelder gehen von selbst mit.
//   veranstaltung   vollständiger Stand (erste Verteilung, Basis beim Verdichten)
//   stand:kopf      Kopf, nur vom Hauptrechner
//   turnier:<id>    ein Turnier; unterliegt der Sperre (Netzmodul). Vom
//                   Sperrinhaber (Arbeitsplatz ODER Hauptrechner) mit
//                   erwartetem Bereichsstand = optimistische Version je Turnier.
// Der Hauptrechner wendet fremde Turnier-Aufträge an, speichert und verteilt
// nichts doppelt (der Auftrag IST die Verteilung). Je Turnier ist am
// Arbeitsplatz höchstens ein Auftrag unterwegs; Eingaben dazwischen werden
// zum jüngsten Stand zusammengefasst.
//
// Startgeld (2026-12-20): Buchungen gehören zum Kopf (Veranstaltung::
// zahlungen), sind aber am Arbeitsplatz erlaubt. Der Check-in-Arbeitsplatz
// stellt je Buchung einen Auftrag im Bereich „startgeld:<StarterId>“ (keine
// Turniersperre, ohne Versionsprüfung: Buchungen werden nur angehängt, die
// Kennung macht erneutes Senden unschädlich). Der Hauptrechner meldet sie per
// zahlungEmpfangen, bucht, speichert und verteilt den Kopf; erst damit
// erscheint die Buchung im Arbeitsstand des Arbeitsplatzes (der Kopf-Wächter
// bleibt unberührt). Ohne Verbindung wird nicht gebucht („warten auf Verbindung“).
//
// Check-in (2026-12-28): Der Check-in-Platz stellt Anwesenheit und Nachmeldung
// als Buchung (kern/checkin.h) im Bereich „checkin:s<StarterId>“ bzw.
// „checkin:w<WertungsrichterId>“, ohne Sperre und ohne Versionsprüfung. Der
// Hauptrechner prüft (pruefeAuftrag), bucht, speichert und verteilt. Hält ein
// anderer Rechner das Turnier, überschriebe dessen nächster Stand die Buchung.
// Deshalb sieht auch er sie im Protokoll, trägt sie in seinen Arbeitsstand ein
// (checkinEintragen) und nennt mit jedem Turnier-Auftrag die Kennungen der
// eingetragenen Buchungen („checkin“). Fehlt dort eine, trägt sie der
// Hauptrechner vor der Übernahme nach. So darf der Sperrinhaber eine
// Anwesenheit danach auch bewusst wieder ändern. Nachmeldungen in ein fremd
// gehaltenes Turnier werden abgelehnt: Sie vergeben eine Startnummer.
//
// Sperrbereiche (2026-12-21, Nutzervorgabe „netzwerkweites Locking“): Neben
// „turnier:<id>“ gibt es Sperren für Ausschnitte des Kopfs: „veranstaltung“
// (Kopffelder der Seite Veranstaltung), „flaechen“, „turniere“ (Turnierliste:
// Anlegen, Löschen, Reihenfolge). Jeder Rechner – auch der Hauptrechner –
// fordert die Sperre an, bevor er bearbeitet (bereichAnfordern). Der
// Arbeitsplatz stellt als Sperrinhaber einen Auftrag „kopf:<bereich>“ mit
// genau diesem Ausschnitt (kopfteil(), feste Feldliste) und erwartetem
// Bereichsstand; der Hauptrechner prüft die Sperre (Netzmodul), meldet den
// Ausschnitt per kopfteilEmpfangen, wendet ihn an (wendeKopfteilAn), speichert
// und verteilt „stand:kopf“ wie bisher. Zahlungen, Check-in, Starter und alle
// anderen Kopf-Felder bleiben dabei unberührt. Der Kopf-Wächter lässt
// Änderungen in gehaltenen Ausschnitten durch und verwirft den Rest. Löschen
// eines Turniers, das ein anderer Rechner hält, lehnt der Hauptrechner ab
// (Auftragsprüfung). Mehrere Halter je Rechner (Turnierfenster und Seite im
// Hauptfenster) werden gezählt; frei wird erst, wenn keiner mehr hält.
#pragma once

#include "kern/aufstellung.h"
#include "kern/checkin.h"
#include "kern/modell.h"
#include "netz/knoten.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <functional>
#include <memory>
#include <optional>

class QWebSocket;

namespace tz {

// Sperrbereiche des Kopfs (2026-12-21). Turniere: netz::turnierSperrbereich(id).
// Kein Sperrbereich, nur Bereich einer Datei der Prüfliste: Check-in-Buchungen (pruefliste.h).
inline const QString kPruefCheckin = QStringLiteral("checkin");
inline const QString kPruefStartgeld = QStringLiteral("startgeld"); // additiv 2026-12-31
inline const QString kSperreVeranstaltung = QStringLiteral("veranstaltung");
inline const QString kSperreFlaechen = QStringLiteral("flaechen");
inline const QString kSperreTurniere = QStringLiteral("turniere");
// Lesbarer Name eines Sperrbereichs („Stammdaten der Veranstaltung“, „Flächen“,
// „Turnierliste“, „Turnier ‹Name›“).
QString sperrbereichName(const Veranstaltung &v, const QString &bereich);
// Ausschnitt des Kopfs für einen Sperrbereich (feste Feldliste, nie ganze
// Listen wie Starter, Zahlungen oder Check-in). Für „turniere“: Reihenfolge der
// Turnier-IDs und die Turniere, deren ID nicht in `bekannt` steht (neu angelegt).
QJsonObject kopfteil(const Veranstaltung &v, const QString &bereich, const QSet<int> &bekannt = {});
// Wendet einen Ausschnitt auf das Modell an (Hauptrechner). Ändert nur die
// Felder des Bereichs. `gesperrt`: Turniere, die ein anderer Rechner hält –
// sie werden nicht angefasst (Flächen: Zuordnung bleibt) und dürfen nicht
// gelöscht werden. false mit Grund, dann bleibt das Modell unverändert.
bool wendeKopfteilAn(Veranstaltung &v, const QString &bereich, const QJsonObject &teil,
                     const QSet<int> &gesperrt = {}, QString *fehler = nullptr);

// Dauerhafte Einstellungen dieses Rechners für den Netzbetrieb. Ablage:
// `<datenOrdner>/netz.json` (Rechte 0600) neben der TLS-Identität
// (`netz-schluessel.pem`, `netz-zertifikat.pem`). datenOrdner ist der
// AppData-Ordner des Programms (QStandardPaths::AppDataLocation).
struct Netzeinstellungen {
    QString datenOrdner;
    QString rechnerKennung;      // UUID je Installation
    QString neueKennung;         // gezogen, weil ein zweiter Rechner dieselbe hat; gilt ab der nächsten Teilnahme
    QString rechnerName;         // Vorgabe: Name des Rechners im Netz
    quint16 ankuendigungsPort = netz::kAnkuendigungsPort;
    quint16 dienstPort = netz::kDienstPort;
    QHash<QString, QString> angeheftet;     // Hauptrechner-Kennung -> Fingerabdruck
    QHash<QString, quint64> amtszeiten;     // Veranstaltungskennung -> höchste Amtszeit (Hauptrechner)
    // Kopplungscode je Veranstaltung, nur am Hauptrechner (Klartext in der
    // 0600-Datei, Schutzklasse wie der private Schlüssel; Risiko siehe arc42 R3).
    QHash<QString, QString> kopplungscodes;
    // Zuletzt genutzte Kopplung (Arbeitsplatz): zur Vorauswahl, ohne Code.
    QString letzteVeranstaltung;
    QString letzteVeranstaltungName;
    QString letzteAdresse;
    quint16 letzterPort = 0;
    // Nutzervorgabe 2026-12-20: Eine gespeicherte, offene Veranstaltung wird
    // von selbst im Netz bereitgestellt, ohne Kopplungscode. Beides abschaltbar.
    bool vonSelbstBereitstellen = true;
    bool kopplungscodeVerlangen = false;
    // Hauptrechner: Rechner, die Turniere führen dürfen (Veranstaltung -> Rechnerkennungen), einmal
    // gefragt. Die Kennung gibt der Rechner selbst an: Schutz vor Versehen, nicht vor Angreifern.
    QHash<QString, QStringList> turnierRechner;
    // Hauptrechner: Turniersperren anderer Rechner (Veranstaltung -> {zeit, liste}). Nach einem Absturz
    // bleiben sie belegt; drüben wird vielleicht ohne Verbindung weitergewertet.
    QHash<QString, QJsonObject> turniersperren;

    static QString standardOrdner();
    // Lädt oder legt an (Rechnerkennung, Rechnername = Hostname).
    static Netzeinstellungen laden(const QString &ordner);
    bool speichern(QString *fehler = nullptr) const;
    // Programmschalter: --netz-datenordner PFAD, --netz-port-ankuendigung N,
    // --netz-port-dienst N, --netz-rechnername NAME (für zwei Instanzen auf
    // einem Rechner und Hallen mit belegten Ports).
    static Netzeinstellungen ausArgumenten(const QStringList &argumente);
};

// Ziel einer Verbindung (aus der Liste, von Hand/Sondierung oder QR-Text).
struct Netzziel {
    QString kennung;          // Veranstaltungskennung
    QString name;
    QString datum;
    QString adresse;
    quint16 port = 0;
    QString fingerabdruck;    // aus Ankündigung, Sondierung oder QR-Text
    QString hauptrechner;     // Rechnerkennung des Hauptrechners
    QString hauptrechnerName;
    quint64 stand = 0;
    QString programm;         // Version des Hauptrechners; leer: vor ADR-34 oder Top-Turnier-Bridge
    int protokoll = netz::kProtokollVersion;

    bool vereinbar() const { return protokoll == netz::kProtokollVersion; }
    // Unvereinbar, und welche Version hier fehlt, ist unbekannt: nur zeigen, nicht verbinden.
    bool nurAnzeige() const { return !vereinbar() && programm.isEmpty(); }
};

class Netzbetrieb final : public QObject {
    Q_OBJECT
public:
    enum class Modus { Aus, Hauptrechner, Arbeitsplatz };
    enum class Fehlerart {
        KopplungscodeFalsch,
        FingerabdruckGeaendert,   // angehefteter Fingerabdruck passt nicht mehr
        FingerabdruckPasstNicht,  // passt nicht zu Ankündigung/QR-Text
        NichtErreichbar,
        SchonInVeranstaltung,
        AndereVeranstaltung,
        AndererHauptrechner,      // unter der Adresse antwortet ein anderer Rechner; die Teilnahme läuft weiter
        Sonstiges,
    };
    Q_ENUM(Fehlerart)
    enum class Bereitstellung {
        Ok, NichtGespeichert, SchonInVeranstaltung, AndererHauptrechnerAktiv, DienstNichtGestartet, NichtGestartet
    };
    enum class Verbinden { Ok, SchonInVeranstaltung, CodeUngueltig, ZielUnvollstaendig, NichtGestartet };
    // Ergebnis von automatischBereitstellen().
    enum class Automatik { Bereitgestellt, Wartet, LaeuftSchon, NichtGespeichert, Abgeschaltet, Fehler };

    // Fester Wert für den Betrieb ohne Kopplungscode: aus der
    // Veranstaltungskennung abgeleitet, bildet jeder Arbeitsplatz selbst.
    // Schützt NICHT vor Mitlesen im selben Netz (arc42 R3/R21).
    static QString offenerCode(const QString &veranstaltung);

    explicit Netzbetrieb(Netzeinstellungen e, QObject *eltern = nullptr);
    ~Netzbetrieb() override;

    // --- vor starte() ------------------------------------------------------
    void setzeKanal(netz::AnkuendigungsKanal *kanal); // Tests: In-Speicher-Netz statt UDP
    void setzeDienstAdresse(const QHostAddress &a) { m_dienstAdresse = a; }
    void setzeZeiten(const netz::Zeiten &z) { m_zeiten = z; }
    void setzeNichtErreichbarNachMs(int ms) { m_nichtErreichbarMs = ms; }
    void setzeProtokolldatei(const QString &pfad);
    // Eigene Protokolle für den Fehlerbericht eines anderen Rechners, verschlossen.
    void setzeDiagnosequelle(std::function<QByteArray()> quelle) { m_diagnosequelle = std::move(quelle); }
    // Rückgabe = erwartete Antworten, sie kommen über diagnoseEmpfangen.
    int frageDiagnose(quint64 nr) { return m_knoten ? m_knoten->frageDiagnose(nr) : 0; }
    // Einstellungen nicht auf die Platte schreiben (Tests/Selbsttest).
    void setzeFluechtig(bool f) { m_fluechtig = f; }
    void setzeProgramm(const QString &version) // Tests: andere Programmversion
    {
        m_programm = version;
        if (m_knoten)
            m_knoten->setzeProgramm(version);
    }

    // Identität laden/erzeugen, Ankündigungskanal öffnen, Knoten anlegen.
    // Wird bei der ersten Netzfunktion gerufen (kein UDP ohne Netzbetrieb).
    bool starte(QString *fehler = nullptr);
    bool gestartet() const { return m_knoten != nullptr; }
    bool udpMulticast() const { return m_multicast; }
    // false: UDP-Port ließ sich nicht öffnen (belegt/gesperrt) – keine Suche.
    bool udpBereit() const { return m_udpBereit; }

    // --- Hauptrechner ------------------------------------------------------
    // `quelle` liefert den aktuellen Stand der offenen, gespeicherten
    // Veranstaltung (mit Kennung). Erzeugt/lädt den Kopplungscode.
    Bereitstellung bereitstellen(std::function<const Veranstaltung *()> quelle, bool trotzAktivem = false);
    QString kopplungscode() const { return m_code; }
    // Nur für Tests: zusätzliche Kennungen in der Bausteinliste des Hauptrechners
    // (Bausteinvergleich beim Koppeln, Regel-Engine Schritt 8).
    void setzeZusatzbausteineFuerTest(const QStringList &k) { m_zusatzbausteine = k; }
    // true: Bereitstellung verlangt den angezeigten Code (Einstellung).
    bool codeVerlangt() const { return m_codeVerlangt; }
    // Ohne Menüaufruf: wartet nach dem Start kurz auf Ankündigungen; ist ein
    // anderer Hauptrechner derselben Veranstaltung sichtbar -> LaeuftSchon
    // (siehe laeuftSchonBei()), sonst bereitstellen. Wechselt bei anderer
    // Kennung die Bereitstellung. Wiederholt rufen, solange Wartet.
    Automatik automatischBereitstellen(std::function<const Veranstaltung *()> quelle);
    Netzziel laeuftSchonBei() const { return m_laeuftSchon; }
    void setzeAutomatikWarteMs(int ms) { m_automatikWarteMs = ms; }
    // Einstellungen (dauerhaft). Code verlangen wirkt bei laufender
    // Bereitstellung sofort (Arbeitsplätze werden getrennt).
    void setzeVonSelbstBereitstellen(bool an);
    void setzeKopplungscodeVerlangen(bool an);
    QString kennung() const { return m_kennung; }
    // Beendet eine laufende Bereitstellung, erzeugt einen neuen Code und
    // stellt erneut bereit (alle Arbeitsplätze müssen ihn neu eingeben).
    Bereitstellung neuerKopplungscode();
    // Hauptrechner: Der Stand ist durch einen anderen ersetzt (Sicherung, Datei). Neu bereitgestellt vergleicht jeder
    // Arbeitsplatz, ob ihm schon Bestätigtes jetzt fehlt.
    void standErsetzt();
    // Hauptfenster meldet eine Änderung; der Stand geht entprellt hinaus.
    void standGeaendert();
    // Sofort senden (Tests/Selbsttest), liefert die neue Nummer oder 0.
    // Am Arbeitsplatz: Turnier-Aufträge der gehaltenen Turniere sofort stellen.
    quint64 standJetztSenden();
    // Ab so vielen Änderungen seit der letzten Basis verdichtet der
    // Hauptrechner (vollständiger Stand als neue Basis).
    void setzeVerdichtenAb(int n) { m_verdichtenAb = n; }
    QString verbindungstext() const;   // Inhalt des QR-Codes
    QStringList eigeneAdressen() const;
    QString eigenerFingerabdruck() const;

    // --- Arbeitsplatz ------------------------------------------------------
    QList<Netzziel> gefunden() const;
    // Liest die Klartext-Herausforderung des Hauptrechners unter Adresse/Port
    // (Kennung, Rechner, Fingerabdruck des Zertifikats). Ergebnis per Signal.
    void sondieren(const QString &adresse, quint16 port);
    static std::optional<Netzziel> ausVerbindungstext(const QString &text);
    // Warum sich die gefundene Veranstaltung hier nicht öffnen lässt und was hilft; leer, wenn die Versionen passen.
    static QString versionshinweis(const Netzziel &ziel);
    bool istAngeheftet(const QString &hauptrechner) const;
    QString angehefteter(const QString &hauptrechner) const;
    // „Alten Fingerabdruck verwerfen …“: bewusste Handlung von Hand.
    void fingerabdruckVerwerfen(const QString &hauptrechner);
    // Leerer Code = ohne Kopplungscode (offenerCode). Verlangt der
    // Hauptrechner einen Code, kommt fehler(KopplungscodeFalsch).
    Verbinden verbinden(const Netzziel &ziel, const QString &kopplungscode = {});
    const Netzziel &ziel() const { return m_ziel; }
    const std::optional<Veranstaltung> &empfangen() const { return m_empfangen; }
    // Arbeitsplatz: Arbeitsstand auf den des Hauptrechners zurücksetzen (geführte Turniere bleiben), nach einem offenen Dialog.
    void zeigeEmpfangenes();
    // Arbeitsplatz: Eingabe in ein Turnier, dessen Sperre inzwischen weg ist (Dialog war noch offen). Pfad der Sicherung oder leer.
    QString sichereVerspaetete(int turnierId);
    quint64 empfangenerStand() const { return m_angewandt.nummer; }
    // Was die letzte Übernahme geändert hat (für die Oberfläche): Kopf
    // (Stammdaten, Turnierliste) und/oder einzelne Turniere (IDs).
    bool letzteUebernahmeKopf() const { return m_letzteKopf; }
    QList<int> letzteUebernahmeTurniere() const { return m_letzteTurniere; }

    // --- Stufe 2b: Sperre je Turnier und Bearbeiten -------------------------
    // Arbeitsstand dieses Rechners (Hauptfenster). Am Hauptrechner ist das die
    // Quelle der Bereitstellung; am Arbeitsplatz die bearbeitete Kopie.
    void setzeArbeitsquelle(std::function<const Veranstaltung *()> quelle) { m_arbeit = std::move(quelle); }
    // Sperre für das Turnierfenster anfordern; Antwort über sperreErgebnis
    // (am Hauptrechner sofort). Ohne Teilnahme: sofort erteilt (Einzelplatz).
    // Halter „fenster“ (siehe bereichAnfordern).
    void sperreAnfordern(int turnierId);
    // Turnierfenster geschlossen: noch nicht übertragene Eingaben gehen zuerst
    // hinaus, dann wird freigegeben.
    void sperreFreigeben(int turnierId);
    // --- Sperrbereiche (2026-12-21) ------------------------------------------
    // Beliebiger Sperrbereich („turnier:<id>“, kSperreVeranstaltung,
    // kSperreFlaechen, kSperreTurniere). `halter` unterscheidet mehrere Stellen
    // desselben Rechners (Turnierfenster „fenster“, Seite im Hauptfenster
    // „seite“); frei wird der Bereich, wenn der letzte Halter freigibt.
    // Antwort über bereichErgebnis (am Hauptrechner und im Einzelplatz sofort).
    void bereichAnfordern(const QString &bereich, const QString &halter = QStringLiteral("seite"));
    void bereichFreigeben(const QString &bereich, const QString &halter = QStringLiteral("seite"));
    // Darf dieser Rechner den Bereich jetzt bearbeiten? Ohne Teilnahme immer.
    bool haeltBereich(const QString &bereich) const;
    // Name des Rechners, der den Bereich hält, wenn es ein anderer ist; sonst leer.
    QString bereichBei(const QString &bereich) const;
    // Nur am Hauptrechner, nach Rückfrage: hebt die Sperre auf (auch aktiv).
    bool bereichAufheben(const QString &bereich);
    // Kopf-Ausschnitt im Arbeitsstand bearbeitet: Arbeitsplatz -> entprellt
    // als „kopf:<bereich>“ senden; Hauptrechner -> Stand verteilen.
    void kopfBearbeitet(const QString &bereich);
    bool haeltSperre(int turnierId) const;
    // Turniere, deren eigener Stand gilt: gehalten oder geschlossen und noch nicht bestätigt.
    bool fuehrtTurniere() const;
    // Inhaber einer fremden Sperre (Name) oder leer.
    QString sperreBei(int turnierId) const;
    QList<netz::Sperre> sperren() const;
    // Nur am Hauptrechner, nach Rückfrage: hebt auch eine aktive Sperre auf.
    // Turniersperren verfallen nicht: Nur so (oder durch ihren Rechner) werden sie frei.
    bool sperreAufheben(int turnierId);
    // --- Wer darf Turniere führen? ------------------------------------------
    // Hauptrechner: vor der ersten Turniersperre eines Rechners fragen
    // (freigabeErbeten). Mit Kopplungscode entfällt die Frage: Wer ihn kennt, darf.
    void setzeFreigabePflicht(bool an) { m_freigabePflicht = an; }
    // „Ja“ gilt für die Veranstaltung, „Nein“ bis zum Ende der Bereitstellung.
    void entscheideFreigabe(const QString &rechner, bool erlaubt);
    void vertageFreigabe(const QString &rechner) { m_freigabeGefragt.remove(rechner); } // ohne Antwort: beim nächsten Versuch wieder fragen
    bool darfTurniereFuehren(const QString &rechner) const;
    // Verbundene Arbeitsplätze: Rechnerkennung -> Name.
    QMap<QString, QString> verbundeneRechner() const;
    // Arbeitsplatz: warum das Turnier hier gerade nicht zu bearbeiten ist, wenn es
    // kein anderer Rechner hält. Leer: kein besonderer Grund bekannt.
    QString hindernis(int turnierId) const;
    // Arbeitsplatz: Änderungen am Turnier, die der Hauptrechner noch nicht bestätigt hat.
    int offeneAenderungen(int turnierId) const { return m_aenderungen.value(turnierId); }
    // Arbeitsplatz, bevor Runden ersetzt werden: Verbunden geht der letzte Stand noch hinaus (der
    // Hauptrechner sichert), ohne Verbindung kommt er in die Prüfliste.
    bool sichereGehaltene(const QString &grund);
    // Arbeitsplatz: Verbindung wird gerade auf eine neue Adresse des Hauptrechners umgestellt.
    bool wechselt() const { return m_wechselt; }
    // Arbeitsplatz: Solange `f` true liefert, wird kein neuer Stand angewandt (ein Dialog
    // des Turnierfensters arbeitet noch mit dem alten).
    void setzeAufschub(std::function<bool()> f) { m_aufschub = std::move(f); }
    // Arbeitsplatz: Turnier im Arbeitsstand bearbeitet -> entprellt senden.
    void turnierBearbeitet(int turnierId);
    // Arbeitsplatz: An einem Team dieses Turniers wurden Aktive oder Startende geändert. Die Änderung steht am Starter und geht mit
    // dem nächsten Auftrag des Turniers hinaus. Vor turnierBearbeitet() aufrufen.
    void teamGeaendert(int turnierId, int starterId, const Teamaenderung &a);
    // Eingaben, die noch nicht vom Hauptrechner bestätigt sind (alle Turniere).
    int nichtUebertragen() const;
    // Hält dieser Rechner etwas zum Bearbeiten (offenes Turnierfenster, Seite)?
    bool haeltEtwas() const { return !m_halte.isEmpty() || !m_kopfHalte.isEmpty(); }
    // Arbeitsplatz: Programmversion des Hauptrechners, leer solange unbekannt.
    const QString &programmHauptrechner() const { return m_programmHR; }
    // Arbeitsplatz: Arbeitsstand mit dem zuletzt empfangenen Kopf; gehaltene
    // Turniere und gehaltene Kopf-Ausschnitte (2026-12-21) bleiben aus `arbeit`.
    std::optional<Veranstaltung> mitEmpfangenemKopf(const Veranstaltung &arbeit) const;
    // Oberfläche hat den empfangenen Stand übernommen (Grundlage des
    // Kopf-Vergleichs für den Stammdaten-Wächter).
    void arbeitsstandUebernommen();
    // --- Startgeld (2026-12-20) ----------------------------------------------
    // Arbeitsplatz: Buchung an den Hauptrechner stellen. false mit Grund, wenn
    // nicht angemeldet (warten auf Verbindung) oder nicht Arbeitsplatz.
    bool zahlungStellen(const Zahlung &z, QString *grund = nullptr);
    // Darf dieser Rechner jetzt buchen? Einzelplatz und Hauptrechner immer,
    // Arbeitsplatz nur angemeldet beim Hauptrechner und Ampel nicht rot: Ein eingefrorener oder unerreichbarer
    // Hauptrechner hält die Verbindung offen, antwortet aber nicht.
    bool kannBuchen() const;
    // Hauptrechner: Lässt sich gerade nicht speichern? Text oder leer. Arbeitsplätze erfahren es mit jeder Bestätigung.
    void setzeSpeicherpruefung(std::function<QString()> f) { m_speicherpruefung = std::move(f); }
    // Arbeitsplatz: gestellte, noch nicht bestätigte Buchungen.
    int zahlungenUnterwegs() const { return static_cast<int>(m_zahlungUnterwegs.size()); }
    // Hauptrechner/Einzelplatz: eigene Buchung ins Netzprotokoll schreiben.
    void zahlungVermerken(const Zahlung &z, const QString &ergebnis);
    // --- Check-in (2026-12-28) -----------------------------------------------
    // Arbeitsplatz: Buchung an den Hauptrechner stellen; Antwort über
    // checkinErgebnis. false mit Grund, wenn nichts gestellt wurde.
    bool checkinMoeglich() const { return kannBuchen(); }
    // Der Hauptrechner kennt Check-in-Buchungen nicht: Text, sonst leer.
    QString checkinVeraltet() const;
    int checkinsUnterwegs() const { return static_cast<int>(m_checkinUnterwegs.size()); }
    // Hauptrechner: Buchung, die hier selbst entsteht (Self-Service-Terminal), einordnen
    // wie die eines Arbeitsplatzes. Nur so übersteht sie den nächsten Stand eines Rechners,
    // der das Turnier gerade hält. Danach ins Modell buchen. false: nicht eingeordnet.
    bool checkinEinordnen(const Checkinbuchung &b);
    bool checkinStellen(const Checkinbuchung &b, QString *grund = nullptr);
    // Hauptrechner: Turniere mit einer Nachmeldung aus `b`, die gerade ein anderer Rechner führt (Text je Turnier).
    QStringList nachmeldungGesperrtBei(const Checkinbuchung &b) const;
    // Arbeitsplatz: Buchungen aus einer Datei der Prüfliste stellen. Sind alle bestätigt, wird die Datei abgelegt
    // (pruefeintragErledigt); sonst bleibt sie offen. `vollstaendig` = false: Ein Teil ließ sich nicht buchen, sie bleibt immer.
    bool checkinsNachtragen(const QString &pfad, const QList<Checkinbuchung> &buchungen, bool vollstaendig, QString *grund = nullptr);
    // Ebenso für Zahlungen aus der Prüfliste; doppelt zählt eine Zahlung nie (gleiche Kennung).
    bool zahlungenNachtragen(const QString &pfad, const QList<Zahlung> &zahlungen, bool vollstaendig, QString *grund = nullptr);
    // Zuletzt gemessene Größen (Bericht/Test): Bytes der letzten Nutzlast.
    qint64 letzteNutzlastBytes() const { return m_letzteNutzlastBytes; }
    // --- Prüfliste (2026-12-21, pruefliste.h) --------------------------------
    // Ordner der gesicherten, nicht übertragenen Eingaben dieses Rechners.
    QString nichtUebertragenOrdner() const;
    // Arbeitsplatz: Die gesicherte Eingabe `pfad` ist in den Arbeitsstand des
    // gehaltenen Bereichs übernommen und geht als normaler Auftrag hinaus. Die
    // Datei wird erst abgelegt („uebernommen/“), wenn der Hauptrechner bestätigt
    // hat und der Bereich frei ist; bei Ablehnung bleibt sie offen (keine
    // zweite Datei mit gleichem Inhalt). Antwort über pruefeintragErledigt.
    void pruefeintragGestellt(const QString &bereich, const QString &pfad);
    // Bereich, für den gerade eine Übernahme aus der Prüfliste läuft (oder leer).
    QString pruefeintragUnterwegs(const QString &pfad) const;
    // Vermerk der Prüfliste ins Netzprotokoll.
    void pruefvermerk(const QString &text);

    // --- beide -------------------------------------------------------------
    // Bereitstellung beenden bzw. Verbindung trennen (Teilnahme verlassen).
    void beenden(const QString &grund = {});
    Modus modus() const { return m_modus; }
    netz::Rolle rolle() const;
    netz::Ampelfarbe ampel() const;
    QString veranstaltungName() const;
    int arbeitsplatzAnzahl() const;
    QString hauptrechnerName() const;
    QString statusText() const;
    // Leer, wenn kein Konflikt. Auch: gleiche Kennung bei anderem Rechner mit
    // anderem Kopplungscode (zählt im Netzmodul nicht als Konflikt).
    QString konfliktText() const;
    // Weitere Hauptrechner derselben Veranstaltung, die Änderungen annehmen, ohne dass es im Netzmodul als Konflikt zählt
    // (anderer Kopplungscode, mehrplatz.md 15 Nr. 7). Ein abgelöster nimmt nichts an und gehört nicht dazu.
    QList<netz::HauptrechnerInfo> weitereHauptrechner() const;
    // Hauptrechner, die durch einen später bereitgestellten abgelöst wurden und noch im Netz sind (additiv 2026-12-31): Dort
    // kann ein anderer, neuerer Stand liegen, z. B. wenn hier eine alte Kopie geöffnet wurde.
    QList<netz::HauptrechnerInfo> abgeloesteHauptrechner() const;
    // Dieser Hauptrechner ist selbst abgelöst: Hier wird nichts mehr geändert.
    bool abgeloest() const;
    // Am Hauptrechner, der einen anderen abgelöst hat: was zu tun ist. Sonst leer.
    QString abloesungText() const;
    struct Rechnerzeile {
        QString name;
        QString rolle;
        QString zustand;
        QString stand;
        bool konflikt = false;
        QString programm;         // Version, leer: unbekannt (Stand vor ADR-34)
        bool andereVersion = false; // als der Hauptrechner
    };
    QList<Rechnerzeile> rechnerliste() const;
    netz::Knoten *knoten() const { return m_knoten.get(); }
    const Netzeinstellungen &einstellungen() const { return m_e; }

signals:
    void diagnoseEmpfangen(quint64 nr, const QString &name, const QByteArray &daten);
    void zustandGeaendert();
    void uebersichtGeaendert();
    void veranstaltungEmpfangen(const tz::Veranstaltung &v);
    void fehler(tz::Netzbetrieb::Fehlerart art, const QString &text);
    // Arbeitsplatz: Der Hauptrechner gibt diese Programmversion vor (ADR-34), bei jeder
    // Anmeldung, auch bei gleicher Version. `vereinbar` false: Die Verbindung kommt ohne sie
    // nicht zustande und wird beendet; das kann der ersten Meldung auch folgen, wenn dieser
    // Rechner die Daten der Veranstaltung nicht lesen kann. `schonVerbunden`: Dieser Rechner war in dieser
    // Teilnahme schon angemeldet, der Hauptrechner ist also zurückgekommen.
    void programmVorgabe(const QString &version, bool vereinbar, bool schonVerbunden);
    void bereitstellungBeendet(const QString &grund);
    void sondiert(const tz::Netzziel &ziel);
    void sondierungFehlgeschlagen(const QString &grund);
    void standGesendet(quint64 nummer);
    // Stufe 2b
    void sperreErgebnis(int turnierId, bool erteilt, const QString &inhaberName);
    void sperrenGeaendert();
    // Gehaltene Sperre ist weg (aufgehoben, verfallen, vergeben). `gesichert`:
    // Datei mit den nicht übertragenen Eingaben (leer, wenn keine offen waren).
    void sperreVerloren(int turnierId, const QString &grund, const QString &gesichert);
    // Turnier-Auftrag abgelehnt (veraltet/gesperrt). `gesichert` wie oben.
    void eingabeAbgelehnt(int turnierId, const QString &grund, const QString &gesichert);
    // Hauptrechner: Ein Rechner will zum ersten Mal ein Turnier führen -> fragen, dann entscheideFreigabe().
    void freigabeErbeten(const QString &rechner, const QString &name);
    // Arbeitsplatz: Am Hauptrechner wird das gerade gefragt; sperreErgebnis folgt.
    void freigabeWartet(int turnierId);
    // Arbeitsplatz: Stand vor einem Absturz oder Adresswechsel, noch nicht übertragen -> sofort
    // (direkt verbunden) in den Arbeitsstand übernehmen. Gesendet wird danach von selbst.
    void laufenderStand(const tz::Turnier &t, const QList<tz::Starter> &neueStarter);
    // Arbeitsplatz: was aus so einem Stand geworden ist; `gesichert`: Datei der Prüfliste oder leer.
    void laufendErledigt(int turnierId, const QString &gesichert);
    // Ebenso für Stammdaten, Flächen und Turnierliste: Was vor einem Absturz noch nicht bestätigt war und am Hauptrechner
    // fehlt, liegt jetzt in der Prüfliste.
    void kopfteileGesichert(const QStringList &bereiche);
    // Arbeitsplatz, einmal je Programmlauf nach dem ersten Verbinden: So viele Einträge der Prüfliste für diese Veranstaltung
    // sind noch offen, z. B. weil ihre Meldung beim Beenden niemand gesehen hat.
    void prueflisteOffen(int anzahl);
    // Arbeitsplatz: Der neu bereitgestellte Hauptrechner kennt diese hier bearbeiteten, schon bestätigten Turnierstände
    // nicht (ältere Fassung geöffnet). Sie liegen jetzt in der Prüfliste.
    void bestaetigtesFehlt(const QList<int> &turniere);
    // Ebenso für Turniere, die an einem anderen Rechner geführt wurden: Dieser Arbeitsplatz hatte schon einen neueren Stand
    // empfangen. Er liegt jetzt je Turnier in der Prüfliste.
    void aeltererStandEmpfangen(const QStringList &titel);
    // Ebenso für Stammdaten und Flächen (kSperreVeranstaltung, kSperreFlaechen), gleich wer sie geändert hatte.
    void aeltereKopfteileEmpfangen(const QStringList &bereiche);
    // Ebenso für bestätigte Check-ins dieses Rechners; `anzahl` Buchungen liegen in einer Datei der Prüfliste.
    void checkinsFehlen(int anzahl);
    // Ebenso für bestätigte Zahlungen und für am Arbeitsplatz angelegte Turniere (additiv 2026-12-31).
    void zahlungenFehlen(int anzahl);
    // Dasselbe für Zahlungen, die an einem anderen Rechner gebucht wurden und hier nur empfangen waren.
    void empfangeneZahlungenFehlen(int anzahl);
    void angelegteTurniereFehlen(const QStringList &titel);
    // Hauptrechner: Netzstand geändert -> Veranstaltung::netz ersetzen und mit der nächsten Speicherung ablegen.
    // Kommt vor starterEmpfangen/turnierEmpfangen des Stands, den er nennt.
    void netzstandGeaendert(const tz::Netzstand &n);
    // Hauptrechner: Eine Nachmeldung vom Arbeitsplatz trägt eine Nummer, die inzwischen anderweitig vergeben ist.
    void nummernkonflikt(int turnierId, const QString &text);
    // Hauptrechner: am Arbeitsplatz nachgemeldeter Starter, kommt vor seinem Turnier.
    void starterEmpfangen(const tz::Starter &s);
    // Änderung am Team in den Arbeitsstand eintragen (uebernimmTeamaenderung). Hauptrechner: vom Arbeitsplatz, kommt nach
    // seinem Turnier. Arbeitsplatz: aus einem Stand vor einem Absturz, nach laufenderStand.
    void teamEmpfangen(const tz::Starter &team, const tz::Teamaenderung &a);
    // Arbeitsplatz: Der Hauptrechner hat das Turnier angenommen, die Änderung am Team aber nicht (ganz) eingetragen.
    void teamAbgelehnt(int turnierId, const QString &teams, const QString &gesichert);
    // Hauptrechner: Turnier vom Arbeitsplatz übernommen -> Modell aktualisieren.
    void turnierEmpfangen(const tz::Turnier &t, const QString &vonRechner);
    // 2026-12-21. Antwort auf bereichAnfordern (alle Bereiche, auch Turniere).
    void bereichErgebnis(const QString &bereich, bool erteilt, const QString &inhaberName);
    // Gehaltener Bereich ist weg (aufgehoben, verfallen, vergeben, Eingabe
    // abgelehnt, Verbindung beendet). `gesichert` wie bei sperreVerloren.
    void bereichVerloren(const QString &bereich, const QString &grund, const QString &gesichert);
    // Hauptrechner: Kopf-Ausschnitt vom Sperrinhaber -> wendeKopfteilAn,
    // speichern, standGeaendert().
    // vonKennung: Rechnerkennung des Urhebers (Sperren vergleichen nach Kennung).
    void kopfteilEmpfangen(const QString &bereich, const QJsonObject &teil, const QString &vonRechner,
                           const QString &vonKennung);
    // Arbeitsplatz: Stammdaten wurden lokal geändert (in Teil 1 nicht erlaubt).
    void stammdatenVerworfen();
    // Nicht-übertragen-Zähler oder Sperrzustand geändert.
    void uebertragungGeaendert();
    // Hauptrechner: Änderung an einem fremd gesperrten Turnier nicht verteilt.
    void hinweis(const QString &text);
    // Startgeld. Hauptrechner: Buchung eines Arbeitsplatzes -> bucheZahlung,
    // speichern, standGeaendert(). Arbeitsplatz: Auftrag bestätigt/abgelehnt.
    void zahlungEmpfangen(const tz::Zahlung &z, const QString &vonRechner);
    void zahlungBestaetigt(const QString &kennung);
    // Gebucht, aber der Hauptrechner kann gerade nicht speichern; kommt nach zahlungBestaetigt.
    void zahlungUngesichert(const tz::Zahlung &z, const QString &grund);
    void zahlungAbgelehnt(const tz::Zahlung &z, const QString &grund);
    // Arbeitsplatz: Verbindung beendet, bevor der Hauptrechner bestätigt hat
    // (ob gebucht wurde, zeigt der Hauptrechner).
    void zahlungUnbestaetigt(const tz::Zahlung &z);
    // Check-in. Hauptrechner: Buchung eines Arbeitsplatzes -> bucheCheckin,
    // speichern, standGeaendert().
    void checkinEmpfangen(const tz::Checkinbuchung &b, const QString &vonRechner);
    // Arbeitsplatz, der das Turnier hält: Buchung in den Arbeitsstand eintragen
    // (trageCheckinEin). Gesendet wird danach von selbst.
    void checkinEintragen(int turnierId, const tz::Checkinbuchung &b);
    // Arbeitsplatz: gestellte Buchung bestätigt oder nicht (`grund`). Bestätigt mit `grund`: gebucht, aber der
    // Hauptrechner kann gerade nicht speichern.
    void checkinErgebnis(const QString &kennung, bool gebucht, const QString &grund);
    // Prüfliste: Übernahme abgeschlossen (übernommen = bestätigt und abgelegt;
    // sonst bleibt die Datei offen, `text` sagt warum).
    void pruefeintragErledigt(const QString &pfad, bool uebernommen, const QString &text);

private:
    void protokolliere(const QString &text);
    static QString nichtsBereitgestellt(const QString &adresse, quint16 port, const QString &grund);
    void pruefen();
    void anwenden();
    void sendeStand();
    void verbindungVerknuepfen();
    void einstellungenSichern();
    void melde(Fehlerart art, const QString &text);
    // Stufe 2b
    void verdichtenWennNoetig();
    void verteileTeile(const QJsonObject &doc, bool erzwingen);
    void apSenden();
    void fremdeAenderungAmHauptrechner(const netz::Aenderung &a);
    void apErledigt(quint64 auftragNr, quint64 nummer, const QString &ungesichert);
    bool fremdGeaendert(int turnierId) const;
    void apAbgelehnt(const netz::Auftrag &a, const QString &grund);
    void sperrenPruefen();
    void sperreAntwort(const QString &bereich, bool erteilt, const QString &name);
    void verliereTurnier(int turnierId, const QString &grund, const QString &sicherungsgrund);
    netz::HauptrechnerDienst::Freigabe pruefeFreigabe(const QString &rechner, const QString &name);
    void merkeTurniersperren();
    QJsonArray neueStarter(int turnierId, const QJsonObject &kopf, const QJsonObject &teil) const;
    QJsonArray starterImAuftrag(int turnierId, const QJsonObject &kopf, const QJsonObject &teil) const; // dazu geänderte Teams
    // Stand eines gehaltenen Turniers, solange er nicht bestätigt ist (`<datenOrdner>/laufend/`).
    QString laufendPfad(int turnierId) const;
    bool nurTeamGeaendert(int turnierId, const QJsonObject &teil, const QJsonArray &starter) const;
    bool schreibeLaufend(int turnierId, const QJsonObject &teil, const QJsonArray &starter, bool bestaetigt = false);
    // Dasselbe für die Kopf-Ausschnitte. Sie werden nie von selbst eingetragen, nur in die Prüfliste gelegt.
    QString kopfLaufendPfad(const QString &bereich) const;
    void schreibeKopfLaufend(const QString &bereich, const QByteArray &teil);
    void loescheKopfLaufend(const QString &bereich);
    void pruefeKopfLaufende();
    QString kopfLaufendInPruefliste(const QString &bereich, const QString &grund);
    void laufendeInPruefliste(const QString &grund);
    void meldeOffenePruefliste();
    void loescheLaufend(int turnierId);
    void nenneBasis(QJsonObject &o, int turnierId) const;
    bool schreibeStand(const QString &pfad, int turnierId, const QJsonObject &teil, const QJsonArray &starter, const QString &bestaetigtBei, quint64 auftrag = 0);
    // Letzter bestätigter Stand eines hier bearbeiteten, inzwischen geschlossenen Turniers (`<datenOrdner>/bestaetigt/`).
    QString bestaetigtPfad(int turnierId) const;
    void hebeBestaetigtAuf(int turnierId);
    void pruefeBestaetigte();
    void pruefeBestaetigtes(const QString &jetzt);
    // Empfangene Stände vormerken. Liefert nach einem Wechsel der Bereitstellung die Turniere, deren neuer Stand älter ist als
    // der zuletzt empfangene.
    struct Aelter {
        int turnier = 0;
        QJsonObject teil; // zuletzt empfangen
        QJsonArray starter;
        QStringList frueher; // Prüfsummen, die letzte ist die von `teil`
    };
    QList<Aelter> vergleicheVerlauf();
    void vergissVerlauf();
    void pruefeEigenenStand();
    QList<Aelter> merkeEmpfangene(const netz::Position &pos, const QList<int> &geaendert, bool voll);
    void sichereAeltere(const QList<Aelter> &l);
    // Ebenso für Stammdaten und Flächen, auf der Platte unter `<datenOrdner>/bestaetigt/…-kopf.json`.
    QString kopfverlaufPfad() const;
    void ladeKopfverlauf();
    void schreibeKopfverlauf();
    void merkeKopfteil(const QString &bereich, const QJsonObject &teil);
    void pruefeKopfverlauf(const QString &jetzt);
    void pruefeBestaetigteCheckins();
    void pruefeBestaetigteZahlungen();
    void pruefeBestaetigteTeams();
    void pruefeBestaetigteTurnierliste();
    QString merklistePfad(const QString &art) const;
    bool hierBestaetigt(const QJsonObject &gemerkt) const;
    bool schonEnthalten(const QJsonObject &gemerkt, const char *liste) const;
    void merke(const QString &art, const QJsonObject &eintrag);
    QList<QJsonObject> gemerkte(const QString &art) const;
    bool schreibeMerkliste(const QString &art, const QList<QJsonObject> &eintraege);
    QJsonArray starterFuerMerkliste(int starterId) const;
    QString checkinPfad() const;
    void merkeCheckin(const Checkinbuchung &b, quint64 auftragNr);
    bool zahlungBeantwortet(const QString &kennung, bool gebucht, const QString &grund); // true = gehörte zur Prüfliste
    void checkinBeantwortet(const QString &kennung, bool gebucht, const QString &grund);
    // Hatte der Hauptrechner diesen bestätigten Stand schon, als er bereitgestellt hat?
    bool hauptrechnerHatte(int turnierId, const QJsonObject &teil, quint64 auftrag) const; // auftrag 0: nicht bekannt
    void merkeNetzstand(int turnierId, const QString &rechner, const QString &summe);
    void vorErteilung(const QString &bereich, const QString &rechner);
    void merkeAmtszeiten();
    void fordereLaufende();
    void nimmLaufendAuf(int turnierId, bool erteilt);
    static QString bereitstellung(quint64 amtszeit, const QString &rechner);
    QString bereitstellungJetzt() const; // mit der verbunden ist
    quint64 amtszeitJetzt() const;       // des Hauptrechners, auch wenn dieser Rechner es selbst ist; 0 = keiner
    void beendeTeilnahme(const QString &grund, bool wechsel);
    QString sichereEingabe(int turnierId, const QByteArray &teilJson, const QString &grund, const QJsonArray &starterImAuftrag = {}, bool nurTeam = false);
    // 2026-12-21
    void turnierAnfordern(int turnierId);
    void turnierFreigeben(int turnierId);
    void kopfFreigeben(const QString &bereich);
    void kopfVerlieren(const QString &bereich, const QString &grund, const QString &gesichert);
    // auchUnterwegs: auch einen gesendeten, noch unbeantworteten Auftrag sichern
    // (nur beim Beenden; sonst kommt seine Antwort noch und entscheidet).
    QString sichereKopfteil(const QString &bereich, const QString &grund, bool auchUnterwegs = false);
    // Prüfliste: Datei schreiben (beide Arten) bzw. bei laufender Übernahme mit
    // gleichem Inhalt die offene Datei behalten.
    QString sichereDatei(const QString &bereich, const QString &dateiTeil, QJsonObject kopf, const QJsonObject &stand,
                         const QString &grund);
    // Stand eines Bereichs im Arbeitsstand (kompakt), wie ihn die Sicherung schreibt.
    QByteArray arbeitsstandVon(const QString &bereich) const;
    void pruefeintragFrei(const QString &bereich);
    QStringList gehalteneKopfbereiche() const;
    QString pruefeAuftrag(netz::Auftrag &a);
    void checkinsEintragen(int turnierId); // AP: noch nicht eingetragene Buchungen des gehaltenen Turniers
    // HR: Turniere der Nachmeldungen, die ein anderer Rechner gerade hält, als Sätze.
    std::optional<Veranstaltung> zusammenbauen(QString *fehler = nullptr) const;

    Netzeinstellungen m_e;
    netz::Systemuhr m_uhr;               // vor dem Knoten: er hält eine Referenz
    netz::Zeiten m_zeiten;
    QHostAddress m_dienstAdresse = QHostAddress::Any;
    QPointer<netz::AnkuendigungsKanal> m_kanal;
    bool m_kanalEigen = false;
    bool m_multicast = false;
    bool m_udpBereit = true;
    bool m_fluechtig = false;
    std::unique_ptr<netz::Knoten> m_knoten;
    QFile m_protokoll;
    std::function<QByteArray()> m_diagnosequelle;
    std::function<QString()> m_speicherpruefung;
    int m_andererGemeldet = 0;           // AP: so oft hat unter der Adresse ein fremder Rechner geantwortet
    QSet<QString> m_prueflisteGemeldet;  // Veranstaltungen, deren offene Einträge schon gemeldet sind

    Modus m_modus = Modus::Aus;
    QString m_code;
    QStringList m_zusatzbausteine; // nur Tests (setzeZusatzbausteineFuerTest)
    bool m_codeVerlangt = false;
    bool m_ohneCode = false;             // Arbeitsplatz: mit offenerCode verbunden
    QString m_programm = QCoreApplication::applicationVersion();
    QString m_programmHR;                // Arbeitsplatz
    bool m_schonVerbunden = false;       // Arbeitsplatz: vor der letzten Anmeldung schon einmal angemeldet
    QString m_apCode;                    // Arbeitsplatz: eingegebener Code (nur im Speicher)
    QString m_automatikKennung;
    QElapsedTimer m_automatikUhr;
    int m_automatikWarteMs = -1;         // -1: aus den Zeiten (Ankündigungstakt)
    Netzziel m_laeuftSchon;
    QString m_kennung;
    QString m_name;
    std::function<const Veranstaltung *()> m_quelle;
    QByteArray m_letzteNutzlast;
    bool m_ausstehend = false;
    QHash<QString, QString> m_apNamen;   // Rechnerkennung -> Name (Hauptrechner)

    Netzziel m_ziel;
    std::optional<Veranstaltung> m_empfangen;
    netz::Position m_angewandt;
    QPointer<netz::ArbeitsplatzVerbindung> m_verknuepft;
    QElapsedTimer m_seitVerbinden;
    bool m_nichtErreichbarGemeldet = false;
    int m_nichtErreichbarMs = 8000;
    bool m_warAngemeldet = false;

    QTimer m_sendeTakt;
    QElapsedTimer m_sendeWartet; // seit der ersten noch nicht gesendeten Änderung
    QTimer m_anwendeTakt;
    QTimer m_pruefTakt;
    QString m_uebersichtSignatur;
    QString m_zustandSignatur;
    QPointer<QWebSocket> m_sonde;

    // Stufe 2b
    std::function<const Veranstaltung *()> m_arbeit;
    int m_verdichtenAb = 64;
    qint64 m_letzteNutzlastBytes = 0;
    QHash<QString, QByteArray> m_verteilt;   // HR: Teil -> zuletzt verteilter Inhalt (kompaktes JSON)
    QSet<int> m_hinweisGegeben;              // HR: fremd gesperrt, schon gemeldet
    QJsonObject m_kopf;                      // AP: empfangener Kopf
    QMap<int, QJsonObject> m_teile;          // AP: empfangene Turniere
    // AP: je Turnier der zuletzt empfangene Stand und die Prüfsummen der früheren. Bleibt beim Trennen im Speicher: Zu einem
    // Ersatzrechner verbindet man sich von Hand neu.
    struct Empfangen {
        QJsonObject teil;
        QStringList verlauf; // ohne `teil`
    };
    QHash<int, Empfangen> m_verlauf;
    QJsonArray m_verlaufStarter, m_verlaufZahlungen;
    QList<QJsonObject> m_zahlungenVermisst; // nach einem Wechsel nicht mehr dabei, noch nicht in der Prüfliste
    QString m_verlaufVeranstaltung;
    QString m_verlaufBereitstellung;
    QMap<QString, Empfangen> m_kopfverlauf; // je Kopf-Ausschnitt
    QString m_kopfverlaufVeranstaltung, m_kopfverlaufBei;
    bool m_letzteKopf = false;
    QList<int> m_letzteTurniere;
    QJsonObject m_kopfBasis;                 // AP: Kopf des Arbeitsstands nach der Übernahme
    enum class Halt { Angefragt, Gehalten };
    QHash<int, Halt> m_halte;                // eigene Sperren (beide Modi)
    QSet<int> m_neuAngefragt;                // AP: nach Wiederverbinden erneut angefragt
    QSet<int> m_freigebenNach;               // AP: freigeben, sobald alles bestätigt
    QHash<int, quint64> m_unterwegs;         // AP: Turnier -> Auftragsnummer
    // AP: Bereichsstand, auf dem der Arbeitsstand eines gehaltenen Turniers beruht. Steht er beim Hauptrechner höher, kam von
    // dort etwas, das hier noch fehlt: Dann nichts stellen, bis anwenden() es berücksichtigt hat.
    QHash<int, quint64> m_grundlage;
    QSet<int> m_nachpruefen;                 // AP: kam, während ein Auftrag unterwegs war; nach dessen Antwort vergleichen
    bool m_wendetAn = false;
    QHash<int, QByteArray> m_gesendet;       // AP: zuletzt gestellter Teil je Turnier
    QSet<int> m_schmutzig;                   // AP: bearbeitet, noch nicht gestellt
    QTimer m_apTakt;
    QHash<int, int> m_aenderungen;           // AP: Änderungen seit der letzten Bestätigung
    QHash<int, int> m_gestellteAenderungen;  // AP: davon im Auftrag unterwegs
    QSet<int> m_verlustGesichert;            // AP: Sperre weg, Eingaben schon in der Prüfliste
    QHash<int, bool> m_freigabeWartet;       // AP: true = verneint, false = wird gefragt
    QSet<int> m_laufend;                     // AP: Stände auf der Platte, die auf ihre Sperre warten
    QHash<int, QByteArray> m_laufendStand;   // AP: zuletzt geschriebener Stand
    // AP: am Team geändert, Turnier -> Starter. Bleibt, bis der Hauptrechner bestätigt hat und sein Kopf danach hier ist;
    // bis dahin legt mitEmpfangenemKopf() die Änderung über den empfangenen Starter.
    struct Teamstand {
        Teamaenderung aenderung;
        int stand = 0, gestellt = 0; // Zahl der Änderungen, davon im letzten Auftrag
        quint64 bestaetigt = 0;      // Nummer beim Hauptrechner, 0 = offen
        Starter team;                // wie hier geändert; der Arbeitsstand kann inzwischen wieder den Hauptrechner zeigen
        quint64 amtszeit = 0, auftrag = 0; // womit bestätigt (Netzstand::teams)
    };
    // Bestätigte Änderungen, deren Kopf da ist: Was der Hauptrechner davon nicht eingetragen hat, kommt in die Prüfliste.
    bool schliesseTeamsAb(bool voll); // true = etwas davon fehlt dort
    QHash<int, QMap<int, Teamstand>> m_teams;
    bool m_kopfErneut = false; // Hauptrechner: den Kopf beim nächsten Verteilen auch unverändert senden
    QHash<QString, QByteArray> m_kopfLaufendStand; // AP: ebenso je Kopf-Ausschnitt, nur in dieser Teilnahme geschrieben
    QHash<int, QStringList> m_gestellt;      // AP: Prüfsummen der letzten Aufträge
    struct Bestaetigt {
        QJsonObject teil;
        QString bei; // bereitstellung()
        quint64 auftrag = 0; // Nummer des bestätigten Auftrags, 0 = nicht von hier
    };
    QHash<int, Bestaetigt> m_bestaetigt;     // AP: letzter bestätigter Stand der hier bearbeiteten Turniere
    QHash<int, QJsonObject> m_unterwegsTeil; // AP: Inhalt des Auftrags in m_unterwegs
    QString m_bestaetigtGeprueft;            // AP: Bereitstellung, gegen die `bestaetigt/` schon verglichen ist
    quint64 m_beginnNummer = 0;              // HR: Stand gleich nach dem Bereitstellen
    QJsonObject m_netzHuelle;                // HR: Netzstand bei der Bereitstellung, geht mit jedem Kopf hinaus
    QSet<int> m_doppelteNummer;              // HR: Turnierauftrag mit anderweitig vergebener Nummer angenommen
    bool m_wechselt = false;
    std::function<bool()> m_aufschub;
    QElapsedTimer m_sperrenMerkUhr;
    bool m_neuZeigen = false; // AP: empfangenen Stand auch ohne neue Änderung zeigen
    bool m_freigabePflicht = false;          // HR
    QHash<QString, QString> m_freigabeGefragt; // HR: Kennung -> Name, Antwort steht aus
    QSet<QString> m_freigabeVerneint;        // HR
    QHash<quint64, Zahlung> m_zahlungUnterwegs; // AP: Auftragsnummer -> Buchung
    QHash<quint64, Checkinbuchung> m_checkinUnterwegs; // AP: Auftragsnummer -> Buchung
    // HR: gebucht, aber noch nicht mit dem Turnier verteilt. AP: seit dem letzten
    // Stand des Turniers gesehen. Turnier-ID -> Buchungen in ihrer Reihenfolge.
    QHash<int, QList<Checkinbuchung>> m_checkinOffen;
    QHash<int, QStringList> m_checkinEingetragen; // AP: im Arbeitsstand des gehaltenen Turniers
    // Sperrbereiche des Kopfs (2026-12-21), beide Modi bzw. AP
    QHash<QString, QSet<QString>> m_halter;  // Sperrbereich -> Halter dieses Rechners
    QHash<QString, Halt> m_kopfHalte;        // eigene Kopf-Sperren
    QSet<QString> m_kopfNeuAngefragt;        // AP: nach Wiederverbinden erneut angefragt
    QSet<QString> m_kopfFreigebenNach;       // AP: freigeben, sobald bestätigt
    QHash<QString, quint64> m_kopfUnterwegs; // AP: Bereich -> Auftragsnummer
    QHash<QString, QByteArray> m_kopfVonAuftrag; // HR: zuletzt aus einem kopf:-Auftrag angewendeter Ausschnitt
    QHash<QString, QByteArray> m_kopfGesendet; // AP: zuletzt gestellter Ausschnitt
    QSet<QString> m_kopfSchmutzig;           // AP: bearbeitet, noch nicht gestellt
    QHash<QString, QString> m_pruefOffen;    // AP: Sperrbereich -> Datei der Prüfliste in Übernahme
    struct {
        QString pfad;
        QSet<QString> offen; // Kennungen ohne Antwort
        QStringList fehler;
        bool vollstaendig = true;
    } m_pruefCheckins, m_pruefZahlungen;     // AP: Check-ins bzw. Zahlungen aus der Prüfliste in Übernahme
    QHash<QString, QByteArray> m_pruefStand; // AP: Sperrbereich -> übernommener Stand (kompakt)
};

} // namespace tz
