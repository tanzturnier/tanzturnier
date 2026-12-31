// Werkzeug für ganze Turnierabläufe (ablaufwerkzeugselbsttest.h): die WDSF als Gegenstelle.
//
//     WdsfGegenstelle wdsf(b);
//     wdsf.wettbewerb(1000, {{"type", "OPEN"}});        // im Kalender der WDSF
//     wdsf.offizieller(1000, "A"); wdsf.offizieller(1000, "");  // Wertungsrichter, Chairperson
//     wdsf.paar(1000, 101);
//     const QString pfad = wdsf.lade(f);
//     …
//     wdsf.melde(f, 0);                                  // danach liest Buehne::lies() auch Quelle::Meldung
#pragma once

#include "ablaufwerkzeugselbsttest.h"
#include "wdsf/wdsfattrappe.h"

namespace tz::ablauf {

// Die WDSF als Nachbau auf diesem Rechner (wdsf/wdsfattrappe.h); nie die echte. Zugang eingerichtet, solange das Objekt lebt.
class WdsfGegenstelle {
public:
    explicit WdsfGegenstelle(Buehne &b);
    ~WdsfGegenstelle();
    // --- Bestand der WDSF ---
    void wettbewerb(int id, const QJsonObject &angaben);              // Felder des Wettbewerbs, z. B. type, discipline, age
    void paar(int wettbewerb, int startnummer);                       // Kennung teilnehmer(wettbewerb, startnummer)
    void offizieller(int wettbewerb, const QString &buchstabe);       // leer: die Chairperson; gleicher Buchstabe, gleiche Person
    static int teilnehmer(int wettbewerb, int startnummer) { return wettbewerb * 1000 + startnummer; }
    // --- Bedienen ---
    QString lade(Hauptfenster &f);   // „Aus WDSF-Datenbank …“ auf der Startseite; Pfad der geöffneten Datei
    // „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“, ohne Ergebnisse
    void uebernimm(Hauptfenster &f, int turnier, bool offizielle, bool startliste);
    // „WDSF: Offizielle hochladen …“: wer im Turnier wertet und bei der WDSF noch fehlt
    void meldeOffizielle(Hauptfenster &f, int turnier);
    // „WDSF: Ergebnisse hochladen …“; der Bestand des Wettbewerbs steht dann in Buehne::meldung.
    void melde(Hauptfenster &f, int turnier);
    // Status des Wettbewerbs, z. B. „Closed“. Das Programm hat dafür noch keinen Knopf: über seinen Client.
    // Liefert die Nummer der Meldung, mit der die WDSF ablehnt; 0 = angenommen.
    int setzeStatus(int wettbewerb, const QString &status);
    WdsfAttrappe api{"nur-im-speicher"};

    // Eintrag der Menüleiste (Anfang des Textes ohne „&“) für das Turnier auslösen; `bediene` wie Buehne::imDialog.
    void menue(Hauptfenster &f, int turnier, const QString &text, const std::function<bool(QWidget *)> &bediene);

private:
    Buehne &m_b;
    QTemporaryDir m_ordner;
};

// --- Absolute Wertung (AJS 24) -------------------------------------------------------------------
// Ein Tanz auf einem Zettel: Startnummer → Werte je Kriterium, in Hundertsteln wie bei den Digis.
using AjsTanz = QMap<int, QList<int>>;
// Aus der Reihenfolge der Paare, je Kriterium eine („201 202 203“): der Beste 9,5, jeder weitere 0,2 weniger.
AjsTanz ajsTanz(const QStringList &jeKriterium);
// Gerät: der freigegebene Tanz. abgelehnt: Anfang der Meldung, wenn der Bogen so nicht abzusenden ist.
// Liefert die Heats, die das Gerät zu diesem Tanz zeigt: „201 203 | 202 204“.
QString digiAjs(Buehne &b, const QString &wr, const AjsTanz &werte, const QString &abgelehnt = {});
void naechsterTanz(Buehne &b); // „Tanz freigeben“ in der Ansicht „Digis“; der erste Tanz öffnet sich von selbst
void rueckzugAjs(Buehne &b, int nr, const QString &abTanz); // im Dialog der absoluten Wertung, „Rückzug / Disqualifikation …“
// Papier: alle Tänze im Dialog „Wertungen erfassen …“, Feld für Feld getippt.
void papierAjs(Buehne &b, const QMap<QString, QList<AjsTanz>> &jeRichter);

// --- Englischer Druck ----------------------------------------------------------------------------------
// Jede Liste des Turniers und seiner Runden, die sich deutsch drucken lässt, auch englisch: gleicher Aufbau, gleiche Zahlen,
// keine deutschen Titel, Rundennamen oder Vermerke. `stellen`: „Liste|Runde|Text“, der dort stehen muss.
// `bekannt`: offener Befund, Anfang des Textes, der noch deutsch ist; ist er weg, schlägt die Prüfung fehl.
void pruefeEnglisch(Buehne &b, const QString &was, const QStringList &stellen, const QStringList &bekannt = {});

} // namespace tz::ablauf
