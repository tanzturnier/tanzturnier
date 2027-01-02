// Ergebnisse eines Turniers an die WDSF: baut aus dem Modell, was gesendet
// würde (reine Funktion, sendet nichts), und schickt einen solchen Plan auf
// ausdrücklichen Aufruf Teilnehmer für Teilnehmer ab
// (docs/schnittstelle-wdsf.md Abschnitt 7, „Ergebnisse hochladen“).
//
// Gegenrichtung zu uebernimmWdsfErgebnisse (wdsfergebnisse.cpp); die Abbildung
// der Runden und Wertungen ist dieselbe.
#pragma once

#include "kern/modell.h"
#include "wdsfclient.h"

#include <QObject>

namespace tz {

struct WdsfUploadplan {
    int wettbewerb = 0;
    // Je gemeldetem Teilnehmer eine Änderung mit Startnummer, Status, Platz und
    // allen vollständig gewerteten Runden. Leer, solange es Hindernisse gibt.
    QList<WdsfTeilnehmeraenderung> teilnehmer;
    QStringList schritte;    // eine lesbare Zeile je Eintrag in `teilnehmer`
    QStringList runden;      // Namen der Runden bei der WDSF, z. B. 1, 2, F
    QStringList hindernisse; // damit wird nichts gesendet
    QStringList hinweise;    // vor dem Senden zu lesen
    bool moeglich() const { return hindernisse.isEmpty() && !teilnehmer.isEmpty(); }
};

// Name des Tanzes bei der WDSF („Slowfox“ → „SLOW FOXTROT“); der eine Vortrag
// einer Formation heißt dort wie die Disziplin. Leer = unbekannt.
QString wdsfTanzname(const Turnier &t, const std::string &tanz);

// Was würde gesendet? Gesendet werden nur Runden, die im Programm vollständig
// gewertet sind; ein Paar bekommt seinen Platz, sobald es ausgeschieden ist.
WdsfUploadplan planeWdsfUpload(const Veranstaltung &v, const Turnier &t);

// Eine Startnummer des Plans, die bei der WDSF ein anderer Teilnehmer trägt.
struct WdsfNummernkonflikt {
    int teilnehmer = 0; // Kennung bei der WDSF
    int startnummer = 0;
    QString text;       // eine Zeile für die Oberfläche
};

struct WdsfNummernpruefung {
    QList<int> reihenfolge; // Stellen im Plan, so geordnet, dass jede Nummer beim Senden frei ist
    QList<WdsfNummernkonflikt> konflikte;
    QList<WdsfTeilnehmer> nurBeiDerWdsf; // dort noch gemeldet, anwesend oder mit Platz, im Plan aber nicht genannt
};

// Vergleicht die Startnummern des Plans mit denen bei der WDSF, die eine vergebene Nummer ablehnt (1014). Sind Nummern nur
// verschoben, hilft die Reihenfolge; bei getauschten Nummern und solchen fremder Teilnehmer bleibt der Konflikt.
// Zwischennummern setzt das Programm nicht: Wie die WDSF darauf reagiert, ist ungeklärt.
WdsfNummernpruefung pruefeStartnummern(const WdsfUploadplan &plan, const QList<WdsfTeilnehmer> &beiDerWdsf);
// Der Plan ohne die Teilnehmer mit Konflikt.
WdsfUploadplan ohneKonflikte(const WdsfUploadplan &plan, const QList<WdsfNummernkonflikt> &konflikte);

// Betrifft der Fehler nur den einen Eintrag? Sonst (Token, Netz, Wettbewerb abgeschlossen)
// träfe er jeden weiteren, und der Lauf endet.
bool wdsfFehlerNurEintrag(const WdsfFehler &f);

// Ergebnis eines Laufs.
struct WdsfUploadergebnis {
    int gesendet = 0;       // von der WDSF angenommen
    int offen = 0;          // nicht mehr versucht, weil der Lauf vorher endete
    QStringList fehler;     // eine Zeile je abgelehntem Teilnehmer
    QString abbruch;        // Grund, wenn der Lauf vorzeitig endete
    QList<WdsfNummernkonflikt> nummernkonflikte; // nicht leer: Es wurde nichts gesendet
    // Dort noch gemeldet, anwesend oder mit Platz, aber nicht in dieser Meldung: Die WDSF schließt den Wettbewerb so nicht ab.
    QList<WdsfTeilnehmer> nurBeiDerWdsf;
    bool nummerVergeben = false; // die WDSF hat eine Startnummer als vergeben abgelehnt (1014)
    bool ganz() const { return fehler.isEmpty() && offen == 0; }
};

// Schickt einen Plan ab, einen Teilnehmer nach dem anderen. Der Client muss das
// Schreiben erlaubt bekommen haben; diese Klasse schaltet es nicht selbst ein.
// Lehnt die WDSF einen Teilnehmer ab, geht es mit dem nächsten weiter. Betrifft
// der Fehler alle (Token, Netz, Wettbewerb abgeschlossen), endet der Lauf.
// Vor dem ersten Teilnehmer holt sie die Startliste der WDSF; gibt es Konflikte
// bei den Startnummern, wird nichts gesendet.
class WdsfHochlader : public QObject {
    Q_OBJECT
public:
    explicit WdsfHochlader(WdsfClient &client, QObject *eltern = nullptr);

    void starte(const WdsfUploadplan &plan); // sendet nichts, wenn der Plan nicht möglich ist
    void abbrechen(); // nach der laufenden Anfrage ist Schluss, dann kommt `fertig`
    bool laeuft() const { return m_laeuft; }

signals:
    void fortschritt(int erledigt, int gesamt);
    void fertig(const tz::WdsfUploadergebnis &ergebnis);

private:
    void ordne(const WdsfNummernpruefung &pruefung);
    void naechster();
    void beende(const QString &abbruch);

    WdsfClient &m_client;
    WdsfUploadplan m_plan;
    WdsfUploadergebnis m_ergebnis;
    qsizetype m_stelle = 0;
    int m_serverfehler = 0; // hintereinander
    bool m_laeuft = false, m_stopp = false;
};

} // namespace tz
