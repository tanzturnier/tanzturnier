// Werkzeug für ganze Turnierabläufe im Selbsttest (docs/bauen.md, „Ganze Turnierabläufe“).
//
// Ein Ablauf ist eine eigene Datei ablauf…selbsttest.cpp. Sie enthält nur Daten (Feld, Zettel, von Hand gerechnete
// Sollwerte) und Schritte. Das Werkzeug hier bedient die Fenster und den Webserver, liest nach jedem Schritt alle
// Ausgaben und vergleicht sie mit dem Sollwert und untereinander:
//
//     Buehne b(f, pruefe, "dtv-einzel");
//     b.oeffne(pfad, 0);                                  // Veranstaltungsdatei, Turnier 0
//     b.weiter("Turnier beginnen");                       // „Weiter“ im geführten Ablauf
//     b.papier("D", kreuze({"101-108 110", …}));          // Zettel in der Erfassungsmaske, je Tanz ein Text
//     b.digi("A", kreuze({…}));                           // derselbe Zettel über HTTP, wie ihn das Gerät schickt
//     b.vergleiche({.name = "Vorrunde ausgewertet", .runde = 0, .soll = {{Feld::Summen, "101=25 102=24"}, …},
//                   .zeigt = zeigt(Stand::Ausgewertet), .geheim = {Feld::Summen, Feld::Weiter}});
//
// Vergleichen: Jede Ausgabe wird in dieselbe Form gebracht (Bild: je Sachverhalt ein Text, Nummern aufsteigend). Gelesen
// wird, was fertig dasteht (Text im Fenster und im Ausdruck, HTML, JSON), nie die Rechenfunktion dahinter.
//   - `soll`: was richtig ist. Steht ein Sachverhalt nicht darin (die Auslosung ist zufällig), gilt die erste Ausgabe,
//     die ihn nennt, als Maßstab für alle übrigen.
//   - `zeigt`: was eine Ausgabe jetzt nennen muss; für die üblichen Zeitpunkte gibt es zeigt(Stand). Was eine Ausgabe
//     darüber hinaus nennt, wird auch verglichen.
//   - `geheim`: was die öffentlichen Ausgaben (Saalmonitor, Webseite, Feed) noch nicht nennen dürfen.
//   - `oeffentlich`: abweichender Sollwert für diese drei, solange sie nur einen Teil nennen dürfen.
//   - `ausnahmen`: bekannte Abweichung einer Ausgabe, einzeln und mit Grund. Ist sie weg, schlägt der Schritt fehl.
//
// Fehlersuche: TANZTURNIER_ABLAUF_AUSGABEN=1 schreibt zu jedem Schritt, was jede Ausgabe sagt.
#pragma once

#include "druck/druck.h"
#include "esv/esvattrappe.h"
#include "kern/modell.h"
#include "server/digidienst.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTemporaryDir>

#include <functional>
#include <set>

class QDialog;
class QTableWidget;

namespace tz {
class AblaufSeite;
class Hauptfenster;
class TurnierFenster;
} // namespace tz

namespace tz::ablauf {

using Pruefer = std::function<void(bool, const QString &)>;

// Ein Sachverhalt der Runde. Schreibweise: Nummern „101 103“, Werte „101=25 103=24“, Auslosung „LW: 101 103 | 102; TG: …“.
enum class Feld {
    Starter,         // wer in der Runde steht; im Ganzen: wer gemeldet ist
    Anzahl,          // so viele; der Sollwert folgt aus `Starter`
    Heats,           // Gruppen je Tanz
    Richter,         // Kennungen des Gerichts dieser Runde, „A B C“
    Summen,          // Kreuze, in der Endrunde die Platzsummen
    Weiter,          // wer in die nächste Runde kommt
    AnzahlWeiter,    // so viele; der Sollwert folgt aus `Weiter`
    Raus,            // wer hier ausscheidet, auch Disqualifizierte; folgt ein Kleines Finale: wer dort tanzt
    Ausgefallen,     // wer in der Runde nicht (zu Ende) getanzt hat; im Ganzen: wer nicht am Start war
    Disqualifiziert,
    Plaetze,         // „110=13 101=10-11“; nach einer Kreuzrunde nur die der Ausgeschiedenen
};
enum class Quelle {
    Ablauf,     // Turnierfenster, geführter Ablauf im jetzigen Schritt
    Runden,     // Turnierfenster, Reiter der Runde mit Auslosung und Auswertung
    Ergebnis,   // Turnierfenster, Reiter „Ergebnis“
    Druck,      // Listen des Turniers als Text der Druckseiten
    Tablet,     // Tablet der Turnierleitung
    Digi,       // Wertungsgerät
    Monitor,    // Saalmonitor
    Webseite,   // geschriebene HTML-Seiten
    Feed,       // Ergebnisdaten, öffentlicher Zugang
    Bericht,    // Turnierbericht
    Meldung,    // zuletzt an den Verband gesendete Datei
};
using Bild = QMap<Feld, QString>;
struct Ausgabe {
    Quelle quelle;
    QString name; // welche Liste, Seite oder Tabelle
    Bild bild;
};

struct Ausnahme {
    Quelle quelle;
    Feld feld;
    QString zeigt;  // was dort steht
    QString grund;
};
struct Erwartung {
    QString name;
    int runde = 0; // Index der Runde; kGesamt: Startliste bzw. Endstand des Turniers
    Bild soll = {};
    QMap<Quelle, QList<Feld>> zeigt = {};
    QList<Feld> geheim = {};
    Bild oeffentlich = {};
    QList<Ausnahme> ausnahmen = {};
};
// Was jede Ausgabe zu einem Zeitpunkt nennen muss. Der Saalmonitor zeigt nur die laufende Runde: für ältere ohneMonitor().
enum class Stand {
    Meldungen,        // im Ganzen, Check-in offen
    Ausgelost,        // Auslosung steht, Wertung noch nicht begonnen
    Gewertet,         // Wertung läuft, mindestens ein Digi angemeldet
    Ausgewertet,      // Kreuzrunde ausgewertet, Schnitt noch nicht entschieden
    Entschieden,      // nächste Runde angelegt
    Endrunde,         // Endrunde ausgewertet, noch nicht öffentlich
    EndrundeFertig,   // Turnier abgeschlossen: die Endrunde
    Endstand,         // Turnier abgeschlossen: im Ganzen
};
QMap<Quelle, QList<Feld>> zeigt(Stand s);
QMap<Quelle, QList<Feld>> ohneMonitor(QMap<Quelle, QList<Feld>> z);
inline constexpr int kGesamt = -1;

// Je Tanz: Startnummer → 1 (Kreuz) bzw. Platz.
using Zettel = QList<QMap<int, int>>;
QList<int> nummern(const QString &text);                              // „101-104 110“
Zettel kreuze(const QStringList &jeTanz);                             // je Tanz die Paare mit Kreuz
Zettel kreuzeOhne(const QString &feld, const QStringList &jeTanz);    // je Tanz die Paare ohne Kreuz
Zettel plaetze(const QString &feld, const QStringList &jeTanz);       // je Tanz die Plätze in der Folge des Feldes, „213-“

class Buehne : public QObject {
public:
    Buehne(Hauptfenster &f, Pruefer pruefe, const QString &name);
    ~Buehne() override;

    // --- Bedienen -------------------------------------------------------------
    // Datei öffnen, Turnierfenster zeigen, Webseite bei jeder Änderung schreiben, Tablet koppeln.
    void oeffne(const QString &pfad, int turnier);
    // Speichern, Fenster und Datei schließen, neu öffnen; danach muss jede Ausgabe zu jeder Runde dasselbe sagen. Digis bleiben angemeldet, das Tablet wird neu gekoppelt.
    void oeffneNeu();
    bool weiter(const QString &was, const QStringList &erwarteteFragen = {}); // genau diese Rückfragen (Titel), jede mit Ja
    // Klickt, bis kein Dialog mehr offen ist. `bediene` bekommt jeden Dialog und liefert false, wenn er ihn nicht kennt.
    void imDialog(const std::function<void()> &ausloesen, const std::function<bool(QWidget *)> &bediene);
    bool klick(QWidget *in, const QString &text); // sichtbarer, freier Knopf oder Menüeintrag, dessen Text so beginnt
    void anwesend(int nr, bool da);
    void nachmeldung(const QString &partner, const QString &partnerin, const QString &verein, const QString &nummer = {}); // nummer: in der Liste der ESV
    // Dialog „Ausfall / Disqualifikation …“. abTanz ab 0, -1 = nach der Runde. art: Text der Auswahl, z. B. „Verletzung“.
    void ausfall(int nr, int abTanz, const QString &art, const QString &grund);
    void wechsleWertungsrichter(const QString &alt, const QString &neu, const QString &grund, const QString &entschieden);
    void papier(const QString &wr, const Zettel &z);
    void digi(const QString &wr, const Zettel &z);
    QString digiSitzung(const QString &wr); // meldet das Digi an, wenn es das noch nicht ist
    // Stichrunde um Platz 1 ansetzen und erfassen: je Wertungsrichter (Kennung in Folge des Gerichts) ein Zettel.
    void stichrunde(const QList<Zettel> &jeRichter);
    // Offene Punkte am Turnierende über ihre Zeilenknöpfe: Ergebnisliste und Turnierbericht erstellen, Zettel eingesandt.
    void unterlagen();

    // --- Lesen und Vergleichen --------------------------------------------------
    virtual QList<Ausgabe> lies(int runde); // alles, was gerade dasteht; andere Wertung, eigene Leser: ablaufformationselbsttest.h
    QStringList liesAlles();        // zu allen Runden und im Ganzen, je Aussage eine Zeile
    void vergleiche(const Erwartung &e);
    QJsonObject http(const char *methode, const QString &pfad, const QJsonObject &rumpf = {}, const QString &sitzung = {}, int *status = nullptr);
    QJsonArray digiAuftrag(const QString &wr); // was das angemeldete Gerät gerade zu werten hat, je Runde ein Eintrag
    Dokument druck(Liste liste, int runde) const; // was der Druck und die Vorschau setzen, vor dem PDF
    void warte(int ms = 0) const;
    bool warteBis(const std::function<bool()> &fertig, int ms = 10000) const;

    const Turnier &t() const;
    const Veranstaltung &veranstaltung() const;
    int wrId(const QString &kennung) const;
    AblaufSeite *a() const;
    TurnierFenster *fenster() const { return m_tf; }
    void pruefe(bool ok, const QString &was) const { m_pruefe(ok, m_name + QStringLiteral(": ") + was); }

    // Quelle::Meldung: die zuletzt an die ESV gesendete Datei bzw. {"wdsf": Teilnehmer, "offizielle": …}, wie sie nach dem Hochladen bei der WDSF stehen
    QByteArray meldung;
    QStringList fragen;    // Titel der Rückfragen seit dem letzten Schritt
    QStringList meldungen; // Texte der Meldungen seit dem letzten Schritt

protected:
    void richteEin(int turnier);
    void oeffneDatei(const QString &pfad);
    void koppleTablet();
    void warteAufAusgaben() const;
    bool istEndrunde(int runde) const;
    std::set<int> anderesFinale(int runde) const;
    QList<QList<int>> einzeln(const QList<QList<int>> &gruppen, int runde) const;
    QString tanzkurz(const QString &text, int runde) const;
    QList<Ausgabe> liesFenster(int runde);
    QList<Ausgabe> liesDruck(int runde) const;
    Ausgabe liesBericht(int runde) const;
    QList<Ausgabe> liesTablet(int runde);
    QList<Ausgabe> liesDigis(int runde);
    Ausgabe liesMonitor(int runde);
    QList<Ausgabe> liesWebseite(int runde) const;
    QList<Ausgabe> liesFeed(int runde) const;
    Ausgabe liesEsv(int runde) const;
    Ausgabe liesWdsf(int runde) const;
    Hauptfenster &m_f;
    Pruefer m_pruefe;
    QString m_name;
    TurnierFenster *m_tf = nullptr;
    int m_turnier = 0;
    QTemporaryDir m_web;
    QNetworkAccessManager m_netz;
    QString m_tablet;                // Sitzung
    QMap<QString, QString> m_digis;  // Kennung → Sitzung
    int m_revision = 0;
    bool m_zeige = false;
    std::function<bool(QDialog &)> m_dialogErsatz; // der des vollen Selbsttests, hier außer Kraft
};

// Die ESV als Nachbau auf diesem Rechner (esv/esvattrappe.h); nie die echte. Zugang eingerichtet, solange das Objekt lebt.
class EsvGegenstelle {
public:
    explicit EsvGegenstelle(Buehne &b);
    ~EsvGegenstelle();
    // aus EsvAttrappe::vorlage…(), geändert. nachmelder: Starter der ESV ohne Meldung, gleiche Form wie die Startliste.
    void setze(const QJsonObject &veranstaltung, const QJsonObject &startliste, const QJsonObject &nachmelder);
    QString lade(Hauptfenster &f);   // „Aus der ESV …“ auf der Startseite; Pfad der geöffneten Datei
    // „ESV-Ergebnis …“ → „An die ESV senden“; die Bytes stehen dann in Buehne::meldung. Meldet die Prüfung Fehler, müssen es
    // genau diese sein (Anfang des Textes); gesendet wird dann mit „Trotz Fehlern …“.
    void melde(Hauptfenster &f, int turnier, const QStringList &erwarteteFehler = {});
    // Bausteine der Vorlage
    static QJsonObject paar(int id, int startnummer, int turnier, const QString &klasse);
    static QJsonObject lizenztraeger(int nr, const QStringList &lizenzen);
    EsvAttrappe api{"verein", "ganz-geheim", "nur-im-speicher"};

private:
    Buehne &m_b;
    QTemporaryDir m_ordner;
};

} // namespace tz::ablauf
