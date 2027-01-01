// Check-in über die ganze Veranstaltung: Arbeitsbereich (Tag oder ein
// Turnier), Schnellsuche mit einem Eingabefeld und Anwesenheit je Paar über
// alle seine Meldungen im Bereich. Ohne Oberfläche; die Fenster rufen nur das.
//
// Erweiterung 2026-12-20: Uhrzeit des Eincheckens (Paar und Wertungsrichter),
// Anwesenheit der Wertungsrichter je Tag, gedruckte Codes für den Handscanner.
// Die Uhrzeit kommt immer als Parameter `jetzt` (ISO 8601), nie von der Systemuhr.
#pragma once

#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// Arbeitsbereich: ein Turnier (turnier >= 0) oder ein Tag ("" = alle Tage).
struct Checkinbereich {
    std::string tag;
    int turnier = -1;
};

// Die Turniertage der Veranstaltung (aus Turnier::datum, aufsteigend, ohne leere).
std::vector<std::string> turniertage(const Veranstaltung &v);
// Turnier-Indizes im Bereich. Ein Turnier ohne Datum gehört zu jedem Tag und gilt beim Check-in wie eins von heute.
std::vector<int> turniereImBereich(const Veranstaltung &v, const Checkinbereich &b);
// Tag, auf den sich der Check-in am Tag `heute` einstellt; leer: alle Tage. An einem Turniertag dieser Tag, auch wenn
// noch niemand eingecheckt ist, sonst der laufende (stammdaten.h, aktuellerTag).
std::string checkinStarttag(const Veranstaltung &v, const std::string &heute);
// Darf der Check-in „anwesend“ vorschlagen? An mehrtägigen Veranstaltungen nur für heute oder für einen Tag bzw. ein
// Turnier, das jemand im Bereich gewählt hat (Vorabend). Ein vergangener Tag steht meist noch von gestern da: nein.
bool anwesendVorschlagen(const Veranstaltung &v, const Checkinbereich &b, const Turnier &t, const std::string &heute);

// Für Listen und Kopfzeilen: der Verein, ohne Verein die Nation (WDSF).
inline const std::string &vereinOderNation(const Verein &v) { return v.name.empty() ? v.nation : v.name; }

struct Checkintreffer {
    int starterId = 0;
    std::vector<int> startnummern; // im Bereich, aufsteigend, ohne Doppel
    // Treffer über einen gedruckten Code (Handscanner): genau dieser eine.
    bool perCode = false;
    int wertungsrichterId = 0;     // Code eines Wertungsrichters (starterId dann 0)
    std::string hinweis;           // z. B. „keine Meldung im gewählten Bereich“
    // Name nur ähnlich (ein Tippfehler). Gibt es nur, wenn nichts genau passt, dann für alle Treffer: nie von selbst öffnen.
    bool aehnlich = false;
};

// --- Codes für den Handscanner ----------------------------------------------
// Inhalt "TZ-S-<StarterId><Zusatz>" bzw. "TZ-W-<WertungsrichterId><Zusatz>", z. B.
// "TZ-S-17KRMTX": nur Großbuchstaben, Ziffern und Bindestrich (Code 128, Zeichensatz B).
// Der Zusatz (fünf Buchstaben, ohne Vokale, Y und Z) folgt aus dem Geheimnis der
// Veranstaltung (Checkineinstellung::codeSchluessel). Ohne ihn ließen sich fremde
// Codes am Self-Service-Terminal durch Hochzählen erraten. Fehlt das Geheimnis,
// entsteht der Code ohne Zusatz.
std::string checkincodeStarter(const Veranstaltung &v, int starterId);
std::string checkincodeWertungsrichter(const Veranstaltung &v, int wertungsrichterId);
struct Checkincode {
    char art = 0; // 'S' Starter, 'W' Wertungsrichter, 0 = kein Code
    int id = 0;
    std::string zusatz; // leer bei Codes aus Listen von vor dem 28.12.2026
};
// Erkennt einen Code tolerant: Klein-/Großschreibung egal, „Y“ statt „Z“ und
// „ß“ oder ein anderes Satzzeichen statt „-“ (Scanner mit anderer
// Tastaturbelegung als der Rechner), Leerzeichen am Rand egal.
// Prüft den Zusatz nicht, dafür pruefeCheckincode.
Checkincode leseCheckincode(const std::string &eingabe);
enum class Codepruefung {
    Gueltig,
    OhneZusatz, // alte Liste, oder die Veranstaltung hat noch kein Geheimnis: am Schalter in Ordnung
    Falsch,     // Zusatz passt nicht: erraten, vertippt oder von einer anderen Veranstaltung
};
Codepruefung pruefeCheckincode(const Veranstaltung &v, const Checkincode &c);

// Schnellsuche mit einem Feld:
// - nur Ziffern: Startnummer im Bereich, außerdem gleiche Verbands-ID / WDSF-ID / Paar-ID;
// - sonst Wörter in beliebiger Folge: Teil eines Nachnamens, des Teamnamens oder des Vereins, Anfang eines
//   Vornamens. Groß-/Kleinschreibung und Akzente egal, „Mueller“ findet „Müller“, „*“ als Platzhalter wird
//   ignoriert; enthält die Eingabe eine Kennung, die genau einer ID entspricht, zählt auch das. Wer nur mit
//   Vorname oder Verein passt, steht hinter den übrigen.
// Nur Starter mit mindestens einer (nicht abgemeldeten) Meldung im Bereich; sortiert
// nach kleinster Startnummer. Eine Nummer kann mehreren gehören (Paar und Solist, oder
// an verschiedenen Tagen); dann stehen alle in der Liste, Paare zuerst.
// Ein gedruckter Code (leseCheckincode) liefert genau seinen Starter bzw.
// Wertungsrichter, auch ohne Meldung/Einsatz im Bereich (dann mit `hinweis`);
// ein unbekannter Code oder ein falscher Zusatz liefert nichts (keine Namenssuche).
std::vector<Checkintreffer> sucheZumCheckin(const Veranstaltung &v, const Checkinbereich &b,
                                            const std::string &eingabe);
// Nach kleinster Startnummer, dann Starterart und ID.
void sortiereTreffer(const Veranstaltung &v, std::vector<Checkintreffer> &treffer);

// Eine Meldung des Paars im Bereich.
struct Checkinzeile {
    int turnier = 0;
    int startnummer = 0;
    Anwesenheit anwesenheit = Anwesenheit::Offen;
    Meldestatus status = Meldestatus::Regulaer;
    bool rundenAngelegt = false; // erste Runde steht schon: Änderung wirkt erst nach Rückfrage im Ablauf
    std::string eingechecktUm;   // ISO 8601, leer = unbekannt/nie
    bool abgeschlossen = false;  // Turnier abgeschlossen (aenderungGesperrt): nur noch anzeigen
};
std::vector<Checkinzeile> meldungenZumCheckin(const Veranstaltung &v, const Checkinbereich &b, int starterId);

// Setzt die Anwesenheit; Fehlertext, wenn nicht erlaubt (Turnier abgeschlossen, Einchecken eines
// als entschuldigt vermerkten Paars ohne die Einstellung), sonst leer.
// Beim Wechsel auf anwesend wird `jetzt` als Zeitpunkt des Eincheckens vermerkt
// (war das Paar schon anwesend, bleibt der alte Zeitpunkt); jeder andere
// Zustand löscht ihn.
std::string checkeEin(Veranstaltung &v, int turnier, int starterId, Anwesenheit a, const std::string &jetzt = {});
// "09:42" aus "2026-12-19T09:42:00"; leer, wenn keine Uhrzeit enthalten ist.
std::string uhrzeitAus(const std::string &iso);

// Warum für eine Nachmeldung zu spät ist (abgeschlossen, fällt aus, schon gewertet); kombiniert zählt das führende
// Turnier. Leer = geht noch.
std::string nachmeldungZuSpaet(const Veranstaltung &v, const Turnier &t);
// Turniere im Bereich, zu denen das Paar noch nicht (oder abgemeldet) gemeldet ist.
std::vector<int> nachmeldbareTurniere(const Veranstaltung &v, const Checkinbereich &b, int starterId);
// Was gegen die Nachmeldung zu Startgruppe oder Klasse spricht (R2-CH-2): nur Hinweise zum Rückfragen, nichts sperrt.
// Quelle ist das Startbuch, ohne Startbuch die bisherigen Meldungen derselben Turnierart.
std::vector<std::string> nachmeldeBedenken(const Veranstaltung &v, int turnier, int starterId, Sonderstart art = Sonderstart::Keine);
// Nachmeldung nach Veranstaltung::checkin: nicht erlaubt (Fehler), direkt
// einchecken (anwesend, Zeitpunkt `jetzt`) oder nur eintragen (offen). Liefert
// die Startnummer, 0 bei Fehler. Bei Turnieren aus der ESV gilt zusätzlich
// nachmeldungGesperrt (kern/stammdaten.h); `art` wird an der Meldung vermerkt.
int meldeNachImCheckin(Veranstaltung &v, int turnier, int starterId, std::string *fehler = nullptr,
                       const std::string &jetzt = {}, Sonderstart art = Sonderstart::Keine);

// Eine Nachmeldung am Check-in zurücknehmen (R2-CH-4): nur solange dafür nichts bezahlt und im Turnier noch keine Runde
// angelegt ist. Der Grund der Ablehnung; leer = möglich.
std::string nachmeldungRuecknahmeGesperrt(const Veranstaltung &v, int turnier, int starterId);
// Meldet ab und vermerkt es im Turnierbericht; Fehlertext oder leer.
std::string nimmNachmeldungZurueck(Veranstaltung &v, int turnier, int starterId, const std::string &jetzt);

// --- Buchung über das Netz (2026-12-28) ----------------------------------------
// Ein Check-in-Platz ändert nichts am Modell, er stellt eine Buchung. Sie nennt
// nur, was sich ändert, und passt deshalb auch in ein Turnier, das gerade ein
// anderer Rechner bearbeitet.
struct Checkinbuchung {
    struct Eintrag {
        int turnierId = 0;
        Anwesenheit vorher = Anwesenheit::Offen; // Stand, den der Absender sah
        Anwesenheit neu = Anwesenheit::Anwesend;
        bool nachmeldung = false;                // `neu` und `vorher` gelten dann nicht
        Sonderstart sonderstart = Sonderstart::Keine;
        bool ruecknahme = false;                 // Nachmeldung zurücknehmen; `neu` und `vorher` gelten dann nicht
        bool operator==(const Eintrag &) const = default;
    };
    std::string kennung;   // UUID
    std::string zeitpunkt; // ISO 8601
    // Entweder ein Starter mit Einträgen …
    int starterId = 0;
    std::vector<Eintrag> eintraege;
    std::vector<Startbuchstand> startbuch; // vorgelegte Startbücher (kern/startbuchpunkte.h), leer = nichts eingetragen
    std::vector<Startbuchstand> startbuchVorher; // dazu der Stand, den der Absender sah (leere Klasse = keiner); fehlt = ungeprüft
    // … oder ein Wertungsrichter an einem Tag.
    int wertungsrichterId = 0;
    std::string tag;
    WrAnwesenheit wrVorher = WrAnwesenheit::Offen;
    WrAnwesenheit wrNeu = WrAnwesenheit::Anwesend;
    bool operator==(const Checkinbuchung &) const = default;
};
// Bucht ganz oder gar nicht; Fehlertext oder leer. Hat inzwischen jemand anders
// etwas Drittes eingetragen, wird abgelehnt. Dieselbe Buchung zweimal schadet nicht.
std::string bucheCheckin(Veranstaltung &v, const Checkinbuchung &b);
// Trägt die Anwesenheit aus der Buchung in das einzelne Turnier ein (ohne
// Nachmeldungen). true, wenn sich etwas geändert hat.
bool trageCheckinEin(Turnier &t, const Checkinbuchung &b);

// --- Wertungsrichter ---------------------------------------------------------
// Anwesenheit gilt veranstaltungsweit je Turniertag.

// Tag des Bereichs: Tag des Turniers, der gewählte Tag oder – bei „alle Tage“ –
// der einzige Turniertag der Veranstaltung; sonst leer (Tag wählen lassen).
std::string checkintag(const Veranstaltung &v, const Checkinbereich &b);

struct WrCheckinzeile {
    int wertungsrichterId = 0;
    std::vector<int> turniere;   // Einsätze am Tag (Turnier-Indizes, aufsteigend)
    WrAnwesenheit zustand = WrAnwesenheit::Offen;
    std::string seit;            // ISO 8601, nur bei Anwesend
};
// Am Tag eingesetzte Wertungsrichter (Wertungsgericht des Turniers und
// abweichende Besetzungen einzelner Runden), sortiert nach Kennbuchstabe.
std::vector<WrCheckinzeile> wertungsrichterZumCheckin(const Veranstaltung &v, const std::string &tag);
WrAnwesenheit wrAnwesenheit(const Veranstaltung &v, int wertungsrichterId, const std::string &tag,
                            std::string *seit = nullptr);
// Setzt den Zustand für den Tag (anwesend mit Zeitpunkt `jetzt`, beim
// erneuten Einchecken bleibt der erste); Fehlertext oder leer.
std::string checkeWrEin(Veranstaltung &v, int wertungsrichterId, const std::string &tag, WrAnwesenheit z,
                        const std::string &jetzt = {});

struct WrZusammenfassung {
    int anwesend = 0;
    int abgemeldet = 0;
    int gesamt = 0; // eingesetzte Wertungsrichter des Tages oder des Turniers
};
// `turnier` >= 0: nur die Wertungsrichter dieses Turniers.
WrZusammenfassung wrZusammenfassung(const Veranstaltung &v, const std::string &tag, int turnier = -1);

// Schnellsuche im Wertungsrichter-Modus: Teil des Namens oder genau der
// Kennbuchstabe (Groß-/Kleinschreibung egal); leere Eingabe = alle des Tages.
std::vector<int> sucheWrZumCheckin(const Veranstaltung &v, const std::string &tag, const std::string &eingabe);

// Ist am Tag des Turniers mindestens ein Wertungsrichter an- oder abgemeldet?
// Turniere ohne Datum: true (es gibt nichts einzuchecken).
bool wrCheckinGenutzt(const Veranstaltung &v, const Turnier &t);

// Hinweis für die Turnierleitung: welche der `wertungsrichterIds` am
// Tag des Turniers nicht als anwesend vermerkt sind. Leer, wenn alle da sind
// oder der WR-Check-in am Tag nicht genutzt wird (wrCheckinGenutzt; das meldet
// nur startwarnungen in kern/ablauf.h, ruhig). Nur Hinweis, keine Sperre.
std::string wrAnwesenheitsHinweis(const Veranstaltung &v, const Turnier &t, const std::vector<int> &wertungsrichterIds);

} // namespace tz
