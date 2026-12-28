// Daten der WDSF-API v2, so wie die lesenden Aufrufe sie liefern und die
// schreibenden sie brauchen (docs/schnittstelle-wdsf.md, Abschnitt 7). Reine
// Ablage ohne Logik.
//
// Bezeichner der API (Altersgruppe, Disziplin, Division, Land, Status) bleiben
// Text in der Schreibweise der WDSF: Die Listen wachsen ohne Ankündigung, eine
// feste Aufzählung würde Unbekanntes verschlucken. Kennungen: MIN und
// Wettbewerbsnummer sind Zahlen (0 = keine), die Paarkennung ist Text
// („rls-123“ oder „wdsf-123“).
#pragma once

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

namespace tz {

struct WdsfLand {
    QString name; // englischer Name, z. B. „Germany“; so steht das Land auch in allen anderen Antworten
    QString iso2;
    bool mitgliedsverband = false;
};

struct WdsfAltersgruppe {
    QString name; // z. B. „ADULT“
    int vonAlter = 0, bisAlter = 0;
    QDate geborenAb, geborenBis;
    QStringList darfStartenIn; // Namen weiterer Altersgruppen
    QStringList divisionen;
    bool fuerPerson = false, fuerPaar = false, fuerTeam = false, fuerWettbewerb = false;
};

// Darf ein Paar (zwei MIN) oder eine Person in einem Wettbewerb starten?
struct WdsfStartpruefung {
    int wettbewerb = 0;
    bool erlaubt = false;
    QString grund; // englischer Text der WDSF, leer wenn erlaubt
};

struct WdsfWettbewerb {
    int id = 0;
    QString name; // füllt die Liste (ganzer Titel) und der Einzelabruf
    QString disziplin, tanzform, altersgruppe, division, status;
    QString land, ort; // Land als englischer Name („Germany“), nicht als Kürzel
    QString art;       // z. B. „WORLD OPEN NS“, „OPEN“; Liste „competitionType“, Einzelabruf „type“
    QDate datum;
    double koeffizient = 0;
    QDateTime geaendert; // UTC
    int veranstaltung = 0, gruppe = 0; // nur im Einzelabruf (eventId, groupId)
};

// Eine Veranstaltung der WDSF: alle Wettbewerbe an einem Ort über ein oder
// mehrere Tage („event group“). Die Wettbewerbe selbst holt
// WdsfClient::wettbewerbe mit dem Filter `gruppe`.
struct WdsfGruppe {
    int id = 0;
    QString ort, land;
    QDate von, bis;
    QList<int> wettbewerbe; // nur im Einzelabruf
};

enum class WdsfTeilnehmerart { Paar, Team, Einzel };

struct WdsfAthlet {
    int min = 0;
    QString vorname, nachname, land;
    int geburtsjahr = 0; // 0 = unbekannt
    QString email;       // nur mit Auswerter-Token
};

struct WdsfTrainer {
    int min = 0;
    QString vorname, nachname, disziplin;
    bool gesperrt = false; // wertet bei derselben Veranstaltung
};

// Eine Wertung eines Wertungsrichters für einen Tanz. Je nach `art` sind nur
// manche Felder belegt: „mark“ → gesetzt, „final“ → platz, alles andere →
// komponenten (z. B. tq, mm, ps, cp, reduction bei „onScaleSkating“).
struct WdsfWertung {
    QString art;
    int wertungsrichter = 0; // Kennung des Offiziellen im Wettbewerb, nicht die MIN
    bool gesetzt = false;
    int platz = 0;
    QMap<QString, double> komponenten;
};

struct WdsfTanz {
    QString name;
    bool gruppentanz = false;
    QList<WdsfWertung> wertungen;
};

struct WdsfRunde {
    QString name; // 1, R, 2 bis 9, F
    double maxAbweichung = 0;
    int weiter = 0;       // recalls, 0 = nicht angegeben
    int kreuzeVerlangt = 0; // marksRequested, 0 = nicht angegeben
    QList<WdsfTanz> taenze;
};

struct WdsfTeammitglied {
    int min = 0;
    QString name, staatsangehoerigkeit, altersgruppe, geschlecht, status;
    QDate gueltigBis;
};

struct WdsfTeilnehmer {
    WdsfTeilnehmerart art = WdsfTeilnehmerart::Paar;
    int id = 0;
    int startnummer = 0;
    QString name, land;
    QString status;            // Registered, Present, Noshow, Excused, Disqualified, Withdrawn
    QString trainer;           // No, Yes, Blocked
    QString nationaleReferenz; // nur Paare
    QString teamart;           // nur Teams
    // Nur im Einzelabruf:
    QString paarId, auftrittsname;
    int wettbewerb = 0;
    double basispunkte = 0;
    int platz = 0; // 0 = noch keiner
    QList<WdsfAthlet> athleten;
    QList<WdsfTeammitglied> mitglieder; // nur Teams, aus dem Abruf des Teams (Geschlecht, Staatsangehörigkeit)
    QList<WdsfTrainer> trainerliste;
    QList<WdsfRunde> runden;
};

struct WdsfOffizieller {
    int id = 0; // Kennung im Wettbewerb; Schlüssel der Wertungen
    QString name, land;
    // Nur im Einzelabruf. In der Liste steht die Aufgabe im Namen.
    QString aufgabe; // Adjudicator, Chairman, Scrutiny, Invigilator, HeadJudge, DJ
    QString kennung; // Buchstabe des Wertungsrichters
    int min = 0;
    int wettbewerb = 0;
};

struct WdsfLizenz {
    QString art, status, division;
    QString grad; // nur Trainerlizenzen
    QStringList disziplinen;
    QDate gueltigBis, ranglisteGesperrtBis, meisterschaftGesperrtBis;
};

struct WdsfPerson {
    int min = 0;
    QString vorname, nachname, rufname;
    QString name; // Listen liefern nur den ganzen Namen
    QString geschlecht, land, staatsangehoerigkeit, altersgruppe;
    int geburtsjahr = 0;
    QString nationaleReferenz;
    QList<WdsfLizenz> lizenzen; // Einzelabruf ganz, Export nur Art und Division
    // Nur in der Liste:
    QString partner, aktivesPaar, altersgruppePaar;
    // Nur im Einzelabruf und nur mit Auswerter-Token:
    QStringList emails;
};

struct WdsfPaar {
    QString id; // „rls-…“ oder „wdsf-…“
    QString name, land, altersgruppe, division, status, nationaleReferenz;
    // Einzelabruf und Export:
    int minHerr = 0, minDame = 0;
    // Nur im Einzelabruf:
    QDate endetAm, ranglisteGesperrtBis, meisterschaftGesperrtBis;
    QString eigenerNameHerr, eigenerNameDame;
    // Nur im Export:
    QString vornameHerr, nachnameHerr, staatHerr;
    QString vornameDame, nachnameDame, staatDame;
};

struct WdsfTeam {
    int id = 0;
    QString name, land;
    // Nur im Einzelabruf:
    QString status, art, artHipHop, groesse, division, altersgruppe;
    QDate endetAm;
    QList<WdsfTeammitglied> mitglieder;
};

// Zeile einer Weltrangliste. Paare: paarId und beide MIN; Einzel: min;
// Teams: team.
struct WdsfRanglistenplatz {
    WdsfTeilnehmerart art = WdsfTeilnehmerart::Paar;
    int platz = 0, punkte = 0;
    QString name, land;
    QString paarId;
    int minHerr = 0, minDame = 0;
    int min = 0;
    QString team;
};

// --- Schreiben ----------------------------------------------------------------

// Neue Meldung eines Teilnehmers (POST participant). Je nach `art` gilt
// `paarId` („rls-…“, „wdsf-…“), `team` oder `min`.
struct WdsfNeuerTeilnehmer {
    WdsfTeilnehmerart art = WdsfTeilnehmerart::Paar;
    int wettbewerb = 0;
    QString paarId;
    int team = 0;
    int min = 0;
    int startnummer = 0; // 0 = noch keine
    QString status;      // leer: die WDSF nimmt „Present“ an
};

// Änderung eines gemeldeten Teilnehmers (PUT participant/{id}). Was nicht
// belegt ist, wird nicht gesendet und bleibt bei der WDSF, wie es ist.
struct WdsfTeilnehmeraenderung {
    WdsfTeilnehmerart art = WdsfTeilnehmerart::Paar;
    int id = 0;
    // Geht immer mit: Die WDSF weist die Änderung ab (Meldung 1003), wenn der
    // Teilnehmer zu einem anderen Wettbewerb gehört.
    int wettbewerb = 0;
    int startnummer = 0;      // 0 = nicht senden
    QString status;           // leer = nicht senden; alles außer „Present“ löscht bei der WDSF Platz und Wertungen
    std::optional<int> platz; // 0 löscht den Platz
    // Ersetzt alle Wertungen des Teilnehmers: immer alle Runden mit allen Tänzen.
    std::optional<QList<WdsfRunde>> runden;
};

// Neuer Offizieller (POST official).
struct WdsfNeuerOffizieller {
    int wettbewerb = 0;
    int min = 0;
    QString aufgabe; // Adjudicator, Chairperson, Scrutiny, …
    QString kennung; // Buchstabe, höchstens zwei Zeichen; leer = keiner
};

} // namespace tz
