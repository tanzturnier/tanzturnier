// Digitale Wertung (Machbarkeitsnachweis): Wertungsrichter werten auf ihrem
// eigenen Gerät („Digi“) im Browser, der Turnierrechner nimmt die Bögen an.
//
// Der Dienst hält den gesamten Digi-Zustand selbst (PINs, Freigaben,
// Sitzungen, Entwürfe, abgesendete Bögen), weil die Oberfläche dem Server die
// Veranstaltung bei jeder Änderung neu übergibt. Alles ist über Turnier-ID,
// Rundenindex, Wertungsrichter-ID und Startnummern verschlüsselt, nicht über
// Listenpositionen; jede Freigabe merkt sich ihren Fingerabdruck (Startnummern,
// Tänze, Wertungsrichter) und schreibt nur, solange die Runde noch dazu passt.
//
// Dauerhaft: Ist eine Veranstaltungsdatei gesetzt (`setzeAblage`), liegt der
// Zustand zusätzlich in `<name>.digi` daneben (atomar, entprellt, höchstens
// ~250 ms nach einer Änderung, Absenden/Freigabe/Sperre/Entsperren sofort) und
// jedes Ereignis im nur anhängenden, verketteten `<name>.digiprotokoll`
// (siehe digiprotokoll.h, ADR „Digi-Zustand in Begleitdateien“).
//
// Schnittstelle der Geräte: /api/digi/v1/… (siehe docs/digitale-wertung.md).
// Keine Widgets; die Webserver-Klasse leitet HTTP-Anfragen hierher weiter.
#pragma once

#include "daten/wdsfpruefsumme.h"
#include "summenschutz.h"
#include "kern/digivergleich.h"
#include "kern/modell.h"
#include "server/digiprotokoll.h"

#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

class QTimer;

namespace tz {

// Version der Geräteschnittstelle (Pfad /api/digi/v<N>/ und Feld "version").
constexpr int kDigiSchnittstelle = 1;

// Freigegebene Runde mit Fingerabdruck.
struct DigiFreigabe {
    QString id; // vom Server vergeben, neu bei jeder neuen Freigabe, übersteht Neustarts
    int turnierId = 0;
    int rundenIndex = 0;
    std::vector<int> startnummern;
    std::vector<std::string> taenze;
    std::vector<int> wertungsrichterIds;
    bool passt = true; // false: Runde wurde am Turnierrechner geändert
    // --- Absolute Wertung (AJS, additiv 2026-12-20) ---
    // AJS-Runden werden je Tanz freigegeben: eine Freigabe je Tanz mit dessen
    // Index; -1 = ganze Runde (Kreuz- und Platzrunden wie bisher).
    int tanz = -1;
    // Fingerabdruck der AJS-Festlegung (Verfahren, Fassung, Raster, Gruppen,
    // Tanzarten, Komponenten); leer bei Kreuz- und Platzrunden.
    std::string ajsAbdruck;
    // --- Regel-Engine Schritt 6 (2026-12-21, additiv) ---
    // Schnappschuss der Bausteine der Runde bei der Freigabe (schnappschussText,
    // kern/phasenstand.h). Ändert er sich danach, passt die Freigabe nicht mehr
    // (heute setzt ihn nur der Lader bei Altdateien; später die Engine). Leer = nicht geprüft (Runde ohne Schnappschuss oder
    // Freigabe aus einem älteren Stand der Digi-Ablage). Nur am Turnierrechner;
    // die Geräte sehen ihn nicht (kDigiSchnittstelle unverändert).
    std::string bausteinAbdruck;
};

// Wertungsbogen eines Wertungsrichters für eine Freigabe.
// werte[tanz][starter] in der Reihenfolge von DigiFreigabe::startnummern:
// Kreuzrunde 1/0, Endrunde Platz 1..n (0 = offen).
struct DigiBogen {
    QString freigabeId;
    int turnierId = 0;
    int rundenIndex = 0;
    int wertungsrichterId = 0;
    std::vector<int> startnummern;
    std::vector<std::string> taenze;
    std::vector<std::vector<int>> werte;
    int revision = 0;
    bool abgesendet = false;
    bool warnungBestaetigt = false; // Kreuzzahl abweichend, ausdrücklich bestätigt
    qint64 zeitpunkt = 0;           // ms seit Epoche, letzte Änderung
    QString geraet;                 // Gerätekennung der letzten Änderung
    bool korrektur = false;         // nach Entsperren geöffnet, nächste Abgabe ist eine Korrektur
    // --- additiv 2026-12-20 ---
    // AJS: Bogen eines Tanzes (Index), werte[0][starter] = erster Wert in
    // Hundertsteln, werte2[0][starter] = zweiter Wert im Solotanz; -1 = offen.
    // AJS 24: werte2 trägt die weiteren Werte, je Zeile einer (keine bis drei Zeilen).
    // -1 = ganze Runde (Kreuz/Platz).
    int tanz = -1;
    std::vector<std::vector<int>> werte2;
    QString pruefsumme;             // "sha256:…" des zuletzt abgesendeten Bogens (Vergleich: kurzePruefsumme)
    bool uebernommen = false;       // laut Oberfläche ins Veranstaltungsmodell übernommen
    int verworfen = 0;              // Zähler „Entwurf am Turnierrechner verworfen“
    std::string ajsAbdruck;         // AJS-Festlegung, unter der die Werte erfasst wurden
    // --- WDSF-Gerätevorgaben (additiv 2026-12-25, docs/anforderungen-wdsf.md Abschnitt 7) ---
    // Vom Wertungsrichter bestätigt und damit fest. Kreuze/Plätze: je Tanz der
    // Stand der Runde bei der Bestätigung (festStand), 0 = offen; ändert sich der
    // Stand (Ausfall, andere Kreuzzahl), ist der Tanz wieder offen. AJS: je
    // Startnummer 1/0, damit eine geänderte Heat-Einteilung nichts verschiebt.
    std::vector<int> fest;
    // Unterschrift am Gerät: je Strich x0,y0,x1,y1 … im Feld 1000 × 300; leer = keine.
    std::vector<std::vector<int>> unterschrift;
    // Punkte je Wertungsgebiet (additiv 2026-12-26, kern/punktzettel.h): [Gebiet][Starter],
    // -1 = offen; `gebiete` nennt die Zeilen. Leer = Runde ohne Gebiete oder Gerät ohne Punkteingabe.
    std::vector<std::string> gebiete;
    std::vector<std::vector<int>> punkte;
    // „L“ je Tanz (additiv 2026-12-28, TSO F I 6.7.2): Startnummern aufsteigend. In der Endrunde haben diese
    // Paare keinen Platz (0), in Vor- und Zwischenrunden ändert L die Kreuze nicht. Leer = kein Lift.
    std::vector<std::vector<int>> lifts;
    int wdsfPruefsumme = -1;        // 0..9999 beim Absenden, -1 = keine (AJS: erst mit dem letzten Tanz)
};

// Stand einer freigegebenen Runde für „alle Bögen da“ und die Weiterleitung
// zur Auswertung (DigiDienst::rundenstand).
struct DigiRundenstand {
    bool freigegeben = false;  // Runde (bei AJS: jeder Tanz) freigegeben und passend
    int eingeteilt = 0;        // erwartete Bögen (AJS: Wertungsrichter × Tänze)
    int da = 0;                // davon abgesendet und übernommen
    bool alleDa = false;
    QStringList befunde;       // Plausibilitätsbefunde (Kreuzzahl, bestätigte Abweichung, offene Korrektur)
};

// Kurze, gut lesbare Prüfsumme zum Vergleichen zwischen Gerät und
// Turnierrechner: vier Gruppen zu je vier Zeichen aus den ersten 10 Byte der
// SHA-256-Prüfsumme ("sha256:<hex>"), Alphabet ohne 0/O, 1/I/L, 5/S, 8/B
// ("K7MQ-3RXT-9WAE-4PZC"). Leer bei leerer oder ungültiger Eingabe.
QString kurzePruefsumme(const QString &pruefsumme);

// Musikdauer eines AJS-Tanzes in Sekunden (WDSF Chairpersons’ Handbook 3.0, 4.2).
int ajsMusikdauer(const Runde &r, int tanz);

// Fingerabdruck der AJS-Festlegung einer Runde (leer, wenn keine AJS-Runde).
std::string digiAjsAbdruck(const Runde &r);
// Steht der abgesendete AJS-Bogen unverändert in der Runde (Korrektur nur
// am unveränderten Original)?
bool ajsBogenStehtImModell(const Runde &r, const DigiBogen &b);
// Entfernt die AJS-Werte eines Wertungsrichters für einen Tanz (-1 = alle
// Tänze) aus der Runde (Korrektur über den Turnierrechner).
void entferneAjsDigiWerte(Runde &r, int wertungsrichterId, int tanz);

// Trägt einen abgesendeten Bogen in die Veranstaltung ein (Wertungen der
// Spalte des Wertungsrichters, `erfassteZettel` ohne Doppel). Prüft vorher,
// dass Startnummern, Tänze und Wertungsrichter der Runde noch zum Bogen
// passen; sonst bleibt die Veranstaltung unverändert und `fehler` sagt warum.
// Mehrfaches Eintragen ändert nichts weiter (idempotent).
// Zur Korrektur geöffneter Bogen: seine Werte wieder heraus, mit Vermerk (nach dem Rundenende auch je geändertem Wert).
void nimmBogenHeraus(Veranstaltung &v, int turnierId, int rundenIndex, int wertungsrichterId, int tanz, const std::string &zeit,
                     const std::string &begruendung, const std::string &wer);
bool trageBogenEin(Veranstaltung &v, const DigiBogen &b, std::string *fehler = nullptr);

// Kommt die Anfrage vom Turnierrechner selbst (Loopback, auch als
// IPv4-abgebildete IPv6-Adresse)? Nur dann gibt es PINs und Verwaltung.
bool istLokaleAdresse(const QHostAddress &a);

// Adressen, unter denen Geräte den Server im lokalen Netz erreichen
// ("http://192.168.1.20:8080/digi"), bevorzugte zuerst: private IPv4-Netze
// vor anderen, ohne Loopback und Link-local.
QStringList digiAdressen(quint16 port);

// Zufällige Kennung aus dem Systemzufall, ohne leicht verwechselbare Zeichen
// (für Tokens und Sitzungen; auch vom Zugang der Turnierleitung genutzt).
QString zufallsKennung(int zeichen);

class DigiDienst : public QObject {
    Q_OBJECT
public:
    // Ergebnis einer Geräteanfrage: HTTP-Status und JSON-Inhalt.
    struct Antwort {
        int status = 200;
        QJsonObject inhalt;
    };
    using Uhr = std::function<qint64()>; // ms seit Epoche

    explicit DigiDienst(QObject *eltern = nullptr);
    ~DigiDienst() override;

    // --- Einbindung ---------------------------------------------------------
    // Verwirft den Zustand (vorher noch ausstehend auf Platte schreiben) und
    // löst die Begleitdateien.
    void zuruecksetzen();
    // Bei eingebundener Oberfläche vor der Quittung gegen die aktuellen Daten prüfen.
    std::function<QString(const DigiFreigabe &, int)> pruefeAbgabe;
    std::function<bool(const DigiBogen &)> darfEntsperren;
    // Neue Fassung der Veranstaltung: PINs neuer Wertungsrichter werden
    // erzeugt, Fingerabdrücke geprüft, abgesendete Bögen erneut eingetragen.
    void setzeVeranstaltung(const Veranstaltung &v);

    // --- Dauerhafte Ablage (R4) und Protokoll (R17) -------------------------
    // Pfad der Veranstaltungsdatei; leer = nur im Speicher. Gibt es
    // `<name>.digi` schon, wird der Zustand daraus geladen (Neustart,
    // Veranstaltungswechsel); sonst wird der aktuelle Zustand dort angelegt
    // (erstes Speichern, „Speichern unter“ nimmt Zustand und Protokoll mit).
    // `mitnehmen` (nach dem Speichern): nie laden, sondern den Zustand im
    // Speicher an den Pfad schreiben; vorhandene Begleitdateien dort werden
    // in `*.ersetzt-<zeit>` umbenannt.
    void setzeAblage(const QString &veranstaltungsPfad, bool mitnehmen = false);
    QString ablagePfad() const { return m_ablagePfad; }
    QString protokollPfad() const { return m_protokoll.pfad(); }
    static QString begleitdatei(const QString &veranstaltungsPfad, const QString &endung);
    // Sofort schreiben (sonst entprellt); liefert false bei Schreibfehler und
    // versucht es dann von selbst weiter.
    bool speichereAblage();
    // Fingerabdruck des Rechners (Webserver::starteApp). Die Digi-App meldet sich
    // bei jedem Rechner mit einer anderen Kennung: Kommt die Ablage von einem
    // anderen Rechner (Ersatzrechner), gelten dessen App-Bindungen hier nicht.
    void setzeRechnerkennung(const QString &k);
    // Letzter Fehler beim Lesen/Schreiben der Begleitdateien (leer: keiner).
    QString ablageFehler() const;
    const QList<QJsonObject> &protokoll() const { return m_protokoll.eintraege(); }
    DigiProtokollPruefung pruefeProtokoll() const;
    // Wer am Turnierrechner arbeitet (Anmeldename), für Änderungen ohne eigene Angabe.
    void setzeBediener(const QString &name) { m_bediener = name; }
    // Vergleicht die übernommenen Bögen mit den gültigen Wertungen in `v` und hält neue Unterschiede im Protokoll fest
    // (Eintrag `handaenderung`). Läuft bei jedem setzeVeranstaltung mit; vorher eigens aufrufen, wenn die Änderung
    // von einem anderen Rechner kommt. `beimLaden`: erst beim Öffnen bemerkt.
    // `begruendung`: warum geändert wurde, etwa auf Anordnung der Chairperson.
    void pruefeHandaenderungen(const Veranstaltung &v, const QString &wer, bool beimLaden = false, const QString &begruendung = {});
    // Alle Abgaben, Korrekturen und Änderungen eines Turniers für den Abgleich (kern/digivergleich.h).
    DigiVergleichsdaten vergleichsdaten(int turnierId) const;
    // Von der Oberfläche nach `bogenAbgesendet`: Bogen ins Modell übernommen?
    // `tanz`: AJS-Tanz des Bogens, -1 = ganze Runde.
    void meldeUebernahme(int turnierId, int rundenIndex, int wertungsrichterId, bool uebernommen, int tanz = -1);
    // Nach dem Laden: abgesendete Bögen, die (laut `pruefeAbgabe`) noch nicht im
    // Modell stehen, erneut als `bogenAbgesendet` melden (Absturz zwischen
    // Quittung und Speichern der Veranstaltungsdatei).
    int meldeAbgesendeteNach();
    const Veranstaltung &veranstaltung() const { return m_veranstaltung; }
    // Trägt alle abgesendeten, noch passenden Bögen in `v` ein (für die
    // Oberfläche nach `bogenAbgesendet`). Liefert, ob sich etwas geändert hat.
    bool wendeAn(Veranstaltung &v) const;

    void setzeUhr(Uhr uhr) { m_uhr = std::move(uhr); }
    // Ohne Kontakt länger als `ms` gilt ein Gerät als getrennt (Vorgabe 10 s).
    void setzeVerbindungsfrist(qint64 ms) { m_frist = ms; }
    // Prüft, ob Geräte die Frist überschritten haben, und meldet Änderungen
    // (läuft sonst sekündlich über einen Zeitgeber).
    void pruefeVerbindungen();

    // --- Turnierrechner -----------------------------------------------------
    // Gibt die Runde frei; liefert die Freigabe-ID oder leer mit `fehler`.
    // Ist sie schon passend freigegeben, bleibt die bisherige ID.
    // AJS-Runden: gibt den nächsten noch nicht freigegebenen Tanz frei
    // (gibTanzFrei); ist jeder Tanz freigegeben, bleibt es beim letzten.
    QString gibFrei(int turnierId, int rundenIndex, QString *fehler = nullptr);
    // Gibt einen Tanz einer AJS-Runde frei (eigene Freigabe je Tanz).
    QString gibTanzFrei(int turnierId, int rundenIndex, int tanz, QString *fehler = nullptr);
    // Warum sich die Runde (AJS: der Tanz) nicht freigeben lässt, leer = nichts im Weg.
    QString freigabeHindernis(int turnierId, int rundenIndex, int tanz) const;
    // Schließt die Runde (bei AJS alle Tänze). Steht sie noch bei „Wertungen erfassen“ und sind die
    // PINs frei, öffnet sie sich mit dem nächsten setzeVeranstaltung wieder.
    void sperre(int turnierId, int rundenIndex);
    // Hebt die Sperre nach dem Absenden auf (Korrektur am Gerät). Die
    // Begründung ist Pflicht (leer: abgelehnt); `wer` nennt die Person am
    // Turnierrechner. Beides steht im Protokoll. `tanz`: AJS-Tanz, -1 = ganze Runde.
    bool entsperreBogen(int turnierId, int rundenIndex, int wertungsrichterId, const QString &begruendung,
                        const QString &wer, int tanz = -1);
    QList<DigiFreigabe> freigaben() const;
    const DigiBogen *bogen(int turnierId, int rundenIndex, int wertungsrichterId, int tanz = -1) const;
    // Stand der Runde für „Alle Bögen da“ (Kreuz/Platz: Bögen der eingeteilten
    // Wertungsrichter; AJS: je Tanz und Wertungsrichter einer Gruppe, ohne
    // ausgefallene) samt Plausibilitätsbefunden.
    DigiRundenstand rundenstand(int turnierId, int rundenIndex) const;
    // Protokolliert, dass alle Bögen da sind und ob der Ablauf von selbst zur
    // Auswertung gewechselt ist (sonst warum nicht).
    void meldeAlleBoegenDa(int turnierId, int rundenIndex, bool weitergeleitet, const QString &grund);

    // --- Countdown der Musik (AJS) ------------------------------------------
    // Läuft auf allen Geräten des Tanzes gleich, die letzten 15 s rot. Nur
    // Anzeige: Gewertet und bestätigt werden kann immer. Nicht gespeichert.
    bool starteUhr(int turnierId, int rundenIndex, int tanz, int sekunden);
    void stoppeUhr(int turnierId, int rundenIndex, int tanz);
    // Rest in ms (kann kurz unter 0 liegen); leer, wenn keine Uhr läuft.
    std::optional<qint64> uhrRest(int turnierId, int rundenIndex, int tanz) const;

    // --- Einzelnes Gerät (Turnierrechner, alles mit `wer` im Protokoll) -----
    // Sitzung beenden: das Gerät muss sich neu anmelden, Entwürfe bleiben.
    bool beendeSitzung(int wertungsrichterId, const QString &wer);
    // Neue PIN und neues Einmal-Token nur für diesen Wertungsrichter; seine
    // Sitzungen enden. Eine Gerätebindung bleibt bestehen.
    bool erneuerePin(int wertungsrichterId, const QString &wer);
    // Verwirft den noch nicht abgesendeten Entwurf (Begründung Pflicht). Das
    // Gerät übernimmt den leeren Stand beim nächsten Abgleich.
    bool verwirfEntwurf(int turnierId, int rundenIndex, int wertungsrichterId, const QString &begruendung,
                        const QString &wer, int tanz = -1);
    // Bindet den Wertungsrichter an das Gerät seiner aktuellen Sitzung: ein
    // anderes Gerät kann mit derselben PIN nicht mehr übernehmen.
    bool bindeGeraet(int wertungsrichterId, const QString &name, const QString &wer, QString *fehler = nullptr);
    bool loeseBindung(int wertungsrichterId, const QString &wer);
    // Kurzer Name eines gebundenen Geräts ("Tablet 3"), leer = ohne Namen.
    bool setzeGeraetename(int wertungsrichterId, const QString &name, const QString &wer);
    bool gebunden(int wertungsrichterId) const { return m_bindungen.contains(wertungsrichterId); }
    QString geraetename(int wertungsrichterId) const { return m_bindungen.value(wertungsrichterId).name; }
    // Verwaltungsseite: {aktion, wertungsrichterId, turnierId, runde, tanz,
    // name, wer, begruendung} mit aktion = sitzung_beenden | neue_pin |
    // entwurf_verwerfen | binden | loesen | geraetename | tanz_freigeben |
    // pins_freigeben | pins_zuruecknehmen |
    // uhr_starten (sekunden) | uhr_stoppen.
    Antwort verwaltungsAktion(const QJsonObject &anfrage);

    // --- PIN-Freigabe je Turnier (Digi-App) ---------------------------------
    // Freigegebene Turniere zeigt die App auf ihrer Startseite; erst dann nimmt
    // sie eine PIN an. Die Anmeldung im Browser hängt nicht daran, das Werten schon:
    // Solange die PINs frei sind, öffnet sich die Runde, die im Ablauf bei „Wertungen
    // erfassen“ steht, von selbst (AJS: der erste Tanz, die weiteren mit gibTanzFrei).
    // Zurückgenommen schließen sich die Runden des Turniers, Bögen bleiben erhalten.
    bool setzePinFreigabe(int turnierId, bool frei, const QString &wer);
    bool pinsFrei(int turnierId) const { return m_pinTurniere.contains(turnierId); }
    // [{id, name, flaeche}] ohne abgeschlossene und ausgefallene Turniere.
    QJsonArray offeneTurniere() const;
    // --- Digi-App (docs/digitale-wertung.md, „Suche und Verbindung“) --------
    // `geraet` ist die vom Rechner abgeleitete Kennung (digiKennung in
    // digiverbindungen.h), nicht das Geheimnis der App: Sie steht im Protokoll
    // und im Gerätestatus. `digi` ist die Kurzform auf der Startseite („K7M4“).
    // Gehört die PIN zu einem Turnier mit freigegebenen PINs? Dann gibt es einen
    // Schein, mit dem sich genau dieses Gerät anmelden kann. Zählt Fehlversuche
    // getrennt von der Anmeldung: Die App fragt alle Rechner im Netz.
    QJsonObject fragePin(const QString &pin, const QString &geraet, const QHostAddress &von);
    // Schein für den fest zugeordneten Wertungsrichter, ohne PIN.
    QJsonObject werteOhnePin(const QString &geraet);
    // Hat der Wertungsrichter hier gerade etwas zu werten? Ja, wenn die PINs
    // eines seiner Turniere frei sind und dort entweder noch keine Runde
    // freigegeben oder eine seiner freigegebenen Runden nicht fertig ist.
    bool bereit(int wertungsrichterId) const;
    // Alle Bögen des Wertungsrichters abgesendet? AJS: für jeden Tanz der Runde.
    bool rundeFertig(int turnierId, int rundenIndex, int wertungsrichterId) const;
    // {turniere, wr, bereit, name, freigaben} für die Startseite dieses Geräts.
    QJsonObject digiStand(const QString &geraet) const;
    // Das Gerät ist auf der Startseite: seine Sitzungen enden.
    void digiZurueck(const QString &geraet);

    struct Digi {
        QString digi;
        QString name;      // „Tablet 3“, leer = ohne
        bool fest = false; // fest an diesen Rechner gebunden
    };
    // Hier gebundene oder benannte Geräte (Gerätekennung → Digi), in der Ablage.
    const QHash<QString, Digi> &digis() const { return m_digis; }
    bool digiFest(const QString &geraet) const { return m_digis.value(geraet).fest; }
    int digiWertungsrichter(const QString &geraet) const; // 0 = keiner
    void bindeDigi(const QString &geraet, const QString &digi, const QString &wer);
    // Ordnet das Gerät fest einem Wertungsrichter zu (und bindet es an diesen Rechner).
    bool ordneDigiZu(const QString &geraet, const QString &digi, int wertungsrichterId, const QString &wer);
    // Hebt Bindung und Zuordnung auf. `grund` steht im Protokoll.
    bool loeseDigi(const QString &geraet, const QString &grund);
    void benenneDigi(const QString &geraet, const QString &digi, const QString &name, const QString &wer);

    // Neue PINs für alle Wertungsrichter; bestehende Sitzungen enden.
    void erzeugePins();
    QString pin(int wertungsrichterId) const;
    // Einmal-Token für den QR-Code des Wertungsrichters; nach Benutzung
    // entsteht automatisch ein neues.
    QString anmeldeToken(int wertungsrichterId);
    // [{id, kennung, name, pin}] nach Kennung, für die WR-PIN-Liste.
    // "de"/"en": Sprache der Geräte bis zur Anmeldung (grundsprache, kern/stammdaten.h).
    QString spracheVorAnmeldung() const;
    QJsonArray pinListe() const;
    // Gerätestatus für den Turnierrechner (auch per WebSocket verteilt).
    QJsonObject status() const;
    // Kreuz- und Endrunden aller Turniere mit Freigabestand (Verwaltungsseite).
    QJsonArray rundenUebersicht() const;

    // --- Geräte (vom Webserver aufgerufen) ----------------------------------
    Antwort anmelden(const QJsonObject &anfrage, const QHostAddress &von);
    Antwort abmelden(const QString &sitzung);
    Antwort auftrag(const QString &sitzung, int akku, int laedt);
    // Die eine Runde (Freigabe-ID), die das Gerät dieses Wertungsrichters zeigt; leer = keine.
    // Auf dem Gerät gibt es keine Auswahl. Eine begonnene Runde bleibt bis zum Absenden,
    // danach folgt eine zur Korrektur geöffnete, dann die am längsten freigegebene offene.
    // Hat der Turnierrechner die Wertung schon vom Papier, wird die Runde übergangen.
    // Ist alles abgesendet, bleibt es bei der zuletzt freigegebenen (Quittung).
    QString vorgabe(int wertungsrichterId) const;
    // Der Wertungsrichter sieht ein Paar auf der Fläche, das auf seinem Bogen fehlt
    // (WDSF-Zertifizierung 7.21): {startnummer}. Aufgenommen wird es am Turnierrechner (paarFehlt).
    Antwort meldePaar(const QString &sitzung, const QString &freigabeId, const QJsonObject &anfrage);
    // Öffnet den QR-Film eines Digis ohne Netz (digifilm.h): {film} als Base64url. Gebucht wird hier nichts; das
    // Ersatzgerät übernimmt die Bögen und sendet sie wie eigene.
    Antwort oeffneFilmVon(const QString &sitzung, const QJsonObject &anfrage);
    Antwort speichereEntwurf(const QString &sitzung, const QString &freigabeId, const QJsonObject &anfrage);
    Antwort sendeAb(const QString &sitzung, const QString &freigabeId, const QJsonObject &anfrage);

signals:
    void statusGeaendert();
    // `tanz`: AJS-Tanz des Bogens, -1 = ganze Runde (Empfänger mit drei
    // Parametern bleiben gültig).
    void entwurfGeaendert(int turnierId, int rundenIndex, int wertungsrichterId, int tanz);
    void bogenEntsperrt(int turnierId, int rundenIndex, int wertungsrichterId, int tanz, const QString &begruendung, const QString &wer);
    void bogenAbgesendet(int turnierId, int rundenIndex, int wertungsrichterId, int tanz);
    void paarFehlt(int turnierId, int rundenIndex, int wertungsrichterId, int startnummer);
    void protokollErweitert();
    // Neue Freigabe an die Wertungsrichter (Startsignal für den Zeitplan). `tanz`:
    // freigegebener AJS-Tanz, -1 = ganze Runde.
    void rundeFreigegeben(int turnierId, int rundenIndex, int tanz);

private:
    struct Sitzung {
        QString token;
        int wertungsrichterId = 0;
        QString geraet;
        QString adresse;
        qint64 letzterKontakt = 0;
        int akku = -1;  // Prozent, -1 = unbekannt
        int laedt = -1; // 1/0, -1 = unbekannt
        bool verbunden = true;
    };
    using Schluessel = std::tuple<int, int, int, int>; // Turnier, Runde, WR, AJS-Tanz (-1 = ganze Runde)
    // Gültige Werte, soweit sie seit der Abgabe schon einmal geändert und festgehalten wurden: (Tanz, Startnummer).
    using Handstand = std::map<std::pair<int, int>, DigiWert>;
    void leseHandstand();
    void trenneErsetzteRunden(const Veranstaltung &v);
    struct Bindung {
        QString geraet;
        QString name;
    };
    struct Schein {
        int wertungsrichterId = 0;
        QString geraet;
        qint64 bis = 0;
    };
    // Turniere mit freigegebenen PINs, die noch nicht abgeschlossen oder
    // ausgefallen sind; `wertungsrichterId` 0 = alle.
    std::vector<const Turnier *> pinfreieTurniere(int wertungsrichterId = 0) const;
    QJsonObject stelleScheinAus(int wertungsrichterId, const QString &geraet);
    QString digiText(const QString &geraet) const;

    qint64 jetzt() const { return m_uhr ? m_uhr() : 0; }
    // AJS (digidienst.cpp)
    struct AjsVorgabe {
        int gruppe = -1;
        bool solo = false;
        int werte = 1;             // Werte je Paar (1 Gruppentanz, 2 Solotanz; AJS 24: 1 bis 4)
        bool skating = false;      // AJS 24: Kreuze oder Plätze statt Punktsumme
        QStringList komponenten;   // je Wert die Komponenten ("TQ + PS" bzw. "TQ", "PS")
    };
    bool istAjs(const DigiFreigabe &f) const { return f.tanz >= 0; }
    AjsVorgabe ajsVorgabe(const DigiFreigabe &f, int wertungsrichterId) const;
    const Runde *runde(const DigiFreigabe &f) const;
    bool leseAjsWerte(const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                      std::vector<int> *w1, std::vector<std::vector<int>> *weitere, QString *fehler) const;
    Antwort sendeAbAjs(Sitzung &s, const DigiFreigabe &f, const QJsonObject &anfrage, bool nurEntwurf);
    // Kennzahl des Tanzes für DigiBogen::fest: ändert sich mit Vorgabe und Ausfällen.
    int festStand(const DigiFreigabe &f, int tanz) const;
    bool leseUnterschrift(const QJsonObject &anfrage, std::vector<std::vector<int>> *ziel) const;
    int wdsfPruefsummeDerRunde(const DigiFreigabe &f, int wertungsrichterId) const;
    // AJS 24: im Finale doppelte Werte, sonst ein Gleichstand an der Grenze; je Stelle ein Satz.
    QStringList unklareAjsWerte(const DigiFreigabe &f, int wertungsrichterId, const std::vector<int> &w1, const std::vector<std::vector<int>> &weitere) const;
    int fehlendeAjsWerte(const DigiFreigabe &f, const DigiBogen &b) const;
    QString pruefsummeVon(const DigiBogen &b, QJsonObject *bogenJson) const;
    QString geraetText(int wertungsrichterId, const QString &geraet) const;
    void beendeSitzungenVon(int wertungsrichterId);
    QString zufallsToken(int bytes) const;
    void ergaenzePins();
    Sitzung *sitzung(const QString &token, Antwort *fehler);
    const DigiFreigabe *freigabe(const QString &id) const;
    void oeffneLaufendeRunden();
    bool passtNoch(const DigiFreigabe &f) const;
    QJsonObject rundeFuerGeraet(const DigiFreigabe &f, int wertungsrichterId) const;
    QJsonObject wrJson(int wertungsrichterId) const;
    // Werte aus der Anfrage lesen und auf Form/Wertebereich prüfen.
    // Gebiete, die der Wertungsrichter bepunktet (nur bei einem Vortrag je Runde), und die Punkte der Anfrage.
    std::vector<std::string> gebiete(const DigiFreigabe &f, int wertungsrichterId) const;
    bool lesePunkte(const DigiFreigabe &f, const QJsonObject &anfrage, const std::vector<std::string> &gebiete,
                    std::vector<std::vector<int>> *punkte) const;
    // Abweichungen zwischen Punktsummen und Kreuzen/Plätzen des Bogens, Sätze.
    QStringList punktBefunde(const DigiFreigabe &f, const std::vector<std::string> &gebiete,
                             const std::vector<std::vector<int>> &punkte, const std::vector<int> &werte) const;
    bool leseWerte(const DigiFreigabe &f, const QJsonObject &anfrage, std::vector<std::vector<int>> *werte,
                   QString *fehler) const;
    int fertigeTaenze(const DigiFreigabe &f, const std::vector<std::vector<int>> &werte, const std::vector<std::vector<int>> &lifts) const;
    bool liftErlaubt(const DigiFreigabe &f) const;
    bool leseLifts(const DigiFreigabe &f, const QJsonObject &anfrage, std::vector<std::vector<int>> *lifts) const;
    bool istEndrunde(const DigiFreigabe &f) const;
    int kreuzvorgabe(const DigiFreigabe &f) const;
    // WDSF-Turnier (Zertifizierung 7.18): nur genau die Vorgabe gilt, solange noch so viele Paare tanzen.
    bool meldetPaare(const DigiFreigabe &f) const; // fehlende Paare melden: WDSF-Turniere
    bool kreuzzahlFest(const DigiFreigabe &f) const;
    // Ablage und Protokoll (digiablage.cpp)
    void geaendert(bool sofort = false);
    // Vor der Quittung einer Abgabe: Der Bogen muss auf der Platte liegen. Gelingt
    // das nicht, bleibt er als Entwurf stehen (`vorher`: Stand vor der Abgabe) und
    // das Gerät bekommt 503, damit es die Abgabe wiederholt.
    bool sichereAbgabe(DigiBogen &b, const DigiBogen &vorher);
    void pruefeDigiHerkunft();
    QJsonObject zustandAlsJson() const;
    bool ladeZustand(const QJsonObject &o, QStringList *verworfen);
    void protokolliere(const QString &art, const QString &text, QJsonObject daten);
    QString wrText(int wertungsrichterId) const;
    QString rundenText(int turnierId, int rundenIndex) const;
    QJsonObject rundenDaten(int turnierId, int rundenIndex, const QString &freigabeId) const;

    Veranstaltung m_veranstaltung;
    QList<DigiFreigabe> m_freigaben;
    std::map<Schluessel, DigiBogen> m_boegen;
    std::map<Schluessel, Handstand> m_handstand;
    QString m_bediener;
    QHash<int, QString> m_pins;   // WR-ID → PIN
    // Abgeleitete Schlüssel der Prüfsummen (summenschutz.h), damit nicht jedes Speichern neu ableitet.
    mutable QHash<int, Summenschluessel> m_summenschluessel;
    QHash<int, QString> m_tokens; // WR-ID → Einmal-Token
    QHash<QString, Sitzung> m_sitzungen;
    QHash<QString, int> m_verdraengt; // ehemalige Sitzung → WR-ID
    QHash<QString, int> m_beendet;    // vom Turnierrechner beendete Sitzung → WR-ID
    QHash<int, Bindung> m_bindungen;  // WR-ID → gebundenes Gerät
    // Falsche PINs einer Adresse in den letzten 60 s. Eine gültige löscht sie nicht: Sonst probierte jemand mit eigener PIN
    // unbegrenzt fremde durch. Dafür darf eine Adresse, hinter der mehrere Wertungsrichter sitzen, je Person einen mehr.
    struct Pinbremse {
        QList<qint64> fehler;
        QHash<int, qint64> gueltig; // WR-ID → letzte gültige PIN von dieser Adresse
        qint64 gesperrtBis = 0;
        int fehlversuch(qint64 nun, int grenze); // Fehler im Zeitraum; sperrt ab der Grenze
    };
    QHash<QString, Pinbremse> m_fehlversuche; // Adresse → Bremse der Anmeldung
    struct Countdown {
        qint64 ende = 0;
        qint64 dauer = 0;
    };
    std::map<std::tuple<int, int, int>, Countdown> m_countdowns; // Turnier, Runde, Tanz
    QHash<QString, Pinbremse> m_pinFragen;                 // ebenso für fragePin
    QHash<QString, Schein> m_scheine;                      // nur im Speicher
    QHash<QString, Digi> m_digis;
    QSet<int> m_pinTurniere;                               // Turniere mit freigegebenen PINs
    Uhr m_uhr;
    qint64 m_frist = 10000;
    QTimer *m_takt = nullptr;
    QTimer *m_ablageTakt = nullptr;
    QString m_ablagePfad;
    QString m_ablageFehler;
    bool m_schreibfehler = false; // letzter Schreibversuch der Ablage gescheitert
    QString m_rechner;            // Fingerabdruck dieses Rechners, leer = unbekannt
    QString m_digisVon;           // Rechner, für den m_digis gilt (aus der Ablage)
    QString m_protokollBefund; // beim Laden festgestellte Kettenverletzung, bleibt stehen
    DigiProtokoll m_protokoll;
};

} // namespace tz
