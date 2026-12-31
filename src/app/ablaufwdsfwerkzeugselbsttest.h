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

private:
    void menue(Hauptfenster &f, int turnier, const QString &text, const std::function<bool(QWidget *)> &bediene);
    Buehne &m_b;
    QTemporaryDir m_ordner;
};

} // namespace tz::ablauf
