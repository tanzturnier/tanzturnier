// Zugriff auf die WDSF-API v2 (https://api.wdsf.org/api/2,
// docs/schnittstelle-wdsf.md Abschnitt 7).
//
// Lesen und Schreiben sind getrennt: Die lesenden Aufrufe senden nur GET. Die
// schreibenden (Abschnitt „Schreiben“ unten) antworten mit einem eigenen Fehler
// und senden nichts, solange der Aufrufer das Schreiben nicht ausdrücklich
// erlaubt hat (setzeSchreibenErlaubt); Voreinstellung aus. Ein anderes Token
// oder eine andere Adresse schaltet es wieder ab.
//
// Ablauf: Jeder Aufruf kehrt sofort zurück, die Antwort kommt später im
// Thread der Oberfläche (Qt Network). Es läuft immer nur eine Anfrage; die
// übrigen warten in der Reihenfolge der Aufrufe. Zwischen den Anfragen hält
// die Klasse die Abstände ein, die die WDSF je Token verlangt (Exporte einer
// je Minute, Listen ein bis drei je Sekunde). Antwortet die API trotzdem mit
// 429, wird nach der genannten Wartezeit wiederholt. Listen mit Seiten werden
// vollständig geholt.
//
// Schutz des Tokens: nur https (http nur auf diesem Rechner, für Tests),
// Weiterleitungen werden nicht befolgt, das Token steht nie in einer Meldung.
#pragma once

#include "wdsfjson.h"
#include "wdsftypen.h"

#include <QDate>
#include <QElapsedTimer>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace tz {

struct WdsfFehler {
    enum class Art {
        Keiner,
        KeinToken,       // nichts eingetragen, es wurde nichts gesendet
        SchreibenGesperrt, // Schreiben ist nicht erlaubt (Schalter aus), es wurde nichts gesendet
        Eingabe,         // Angaben unvollständig, es wurde nichts gesendet
        Netz,            // nicht erreichbar, Zeitüberschreitung
        Zertifikat,
        Token,           // 401
        Verboten,        // 403: das Token darf das nicht
        NichtGefunden,   // 404
        Abgewiesen,      // 400, 409 und andere 4xx: Meldung der WDSF in `nummer`
        ZuVieleAnfragen, // 429, auch nach Warten
        Server,          // 5xx
        Antwort,         // 2xx, aber nicht lesbar
    };
    Art art = Art::Keiner;
    int http = 0;
    int nummer = 0; // messageId der WDSF, 0 = keine
    QString text;   // ein Satz für die Oberfläche
    explicit operator bool() const { return art != Art::Keiner; }
};

template <typename T>
struct WdsfErgebnis {
    WdsfFehler fehler;
    T wert{};
    bool ok() const { return !fehler; }
};
template <typename T>
using WdsfRueckruf = std::function<void(const WdsfErgebnis<T> &)>;

// Leere Felder filtern nicht. Bezeichner in der Schreibweise der WDSF.
struct WdsfWettbewerbFilter {
    QDate von, bis;
    QDateTime geaendertSeit;
    QStringList status; // z. B. Registering, RegistrationClosed, InProgress
    QString division;   // General oder Professional
    QString altersgruppe, ort;
    int gruppe = 0;
    std::optional<bool> weltrangliste;
};
struct WdsfPersonenFilter {
    QString name;
    bool phonetisch = false; // ähnlich klingende Namen
    QString min;             // eine oder mehrere, durch Komma getrennt
    QString nameOderMin;
    QString altersgruppe, division;
    QString art;    // Lizenzarten durch Komma, z. B. Adjudicator, Athlete
    QString status; // Lizenzstatus; ohne Angabe nur aktive
    QString land;
};
struct WdsfPaarFilter {
    QString name;
    bool phonetisch = false;
    QString min; // durch Komma getrennt, oder „a+b“ für genau dieses Paar
    QString nameOderMin;
    QString altersgruppe, division, status;
    QString land; // mehrere durch „|“
};
struct WdsfRanglistenFilter {
    QString altersgruppe, disziplin, division; // alle drei Pflicht
    QString tanzform;
    QDate datum;         // ungültig = aktueller Stand
    int hoechstens = 0;  // 0 = alle
    QString geschlecht;  // Male, Female; nur Einzelranglisten
};

// Adresse der API aus einer Eingabe; ungültig mit Grund. Leer = die der WDSF.
QUrl wdsfBasis(const QString &eingabe = QString(), QString *grund = nullptr);

class WdsfClient : public QObject {
    Q_OBJECT
public:
    explicit WdsfClient(QObject *eltern = nullptr);
    ~WdsfClient() override;

    // Neues Token oder andere Adresse: Wartendes und Laufendes verfällt ohne Rückruf.
    void setzeToken(const QString &token);
    QUrl basis() const { return m_basis; }
    bool setzeBasis(const QUrl &basis); // false: Adresse nicht zulässig, bleibt wie sie war
    bool hatToken() const { return !m_token.isEmpty(); }
    // Verwirft alles Wartende und Laufende; deren Rückrufe kommen nicht mehr.
    void abbrechen();
    // Antworten auf Abrufe im Wortlaut in diesen Ordner legen (wdsfaufzeichnung.h); leer = nicht aufzeichnen (Vorgabe).
    void setzeAufzeichnung(const QString &ordner) { m_aufzeichnung = ordner; }
    int wartend() const { return static_cast<int>(m_schlange.size()) + (m_laufend ? 1 : 0); }

    // Nimmt die WDSF das Token an? Antwort als Satz.
    void pruefeVerbindung(std::function<void(bool ok, const QString &text)> antwort);

    // Stammlisten; ändern sich selten, die Antwort gilt eine Stunde und wird so lange nicht neu geholt.
    void laender(WdsfRueckruf<QList<WdsfLand>> antwort);
    void altersgruppen(WdsfRueckruf<QList<WdsfAltersgruppe>> antwort);
    // Eine MIN (Einzel) oder zwei (Paar) gegen einen oder mehrere Wettbewerbe.
    void startpruefung(const QList<int> &min, const QList<int> &wettbewerbe, WdsfRueckruf<QList<WdsfStartpruefung>> antwort);

    // Veranstaltungen der WDSF. Der Ort muss genau stimmen („Cluj Napoca“);
    // ohne Ort alle im Zeitraum. Eine ganze Veranstaltung laden: `gruppe`,
    // dann `wettbewerbe` mit dem Filter `gruppe`, je Wettbewerb
    // `offizielleGanz` und `teilnehmerliste`.
    void gruppen(const QString &ort, const QDate &von, const QDate &bis, WdsfRueckruf<QList<WdsfGruppe>> antwort);
    void gruppe(int id, WdsfRueckruf<WdsfGruppe> antwort);

    void wettbewerbe(const WdsfWettbewerbFilter &filter, WdsfRueckruf<QList<WdsfWettbewerb>> antwort);
    void wettbewerb(int id, WdsfRueckruf<WdsfWettbewerb> antwort);

    // Startliste eines Wettbewerbs (ohne Athleten und Wertungen) und ein Teilnehmer ganz.
    void teilnehmerliste(int wettbewerb, WdsfRueckruf<QList<WdsfTeilnehmer>> antwort);
    void teilnehmer(int id, WdsfRueckruf<WdsfTeilnehmer> antwort);

    // Offizielle eines Wettbewerbs. Die Liste nennt nur Kennung, Name und Land;
    // `offizielleGanz` holt dazu jeden einzeln (Aufgabe, Buchstabe, MIN).
    void offizielle(int wettbewerb, WdsfRueckruf<QList<WdsfOffizieller>> antwort);
    void offizielleGanz(int wettbewerb, WdsfRueckruf<QList<WdsfOffizieller>> antwort);
    void offizieller(int id, WdsfRueckruf<WdsfOffizieller> antwort);

    void personen(const WdsfPersonenFilter &filter, WdsfRueckruf<QList<WdsfPerson>> antwort);
    void person(int min, WdsfRueckruf<WdsfPerson> antwort); // mit Lizenzen
    // Alle Personen mit aktiver Lizenz („DB herunterladen“). Höchstens einmal je Minute.
    void personenExport(const WdsfPersonenFilter &filter, WdsfRueckruf<QList<WdsfPerson>> antwort);

    void paare(const WdsfPaarFilter &filter, WdsfRueckruf<QList<WdsfPaar>> antwort);
    void paar(const QString &id, WdsfRueckruf<WdsfPaar> antwort);
    // Alle aktiven Paare mit beiden Partnern. Höchstens einmal je Minute.
    void paareExport(WdsfRueckruf<QList<WdsfPaar>> antwort);

    void teams(const QString &name, const QString &division, WdsfRueckruf<QList<WdsfTeam>> antwort);
    void team(int id, WdsfRueckruf<WdsfTeam> antwort);

    void rangliste(const WdsfRanglistenFilter &filter, WdsfRueckruf<QList<WdsfRanglistenplatz>> antwort);

    // --- Schreiben ------------------------------------------------------------
    // Ohne Erlaubnis antwortet jeder dieser Aufrufe mit SchreibenGesperrt und
    // sendet nichts. Wer die Erlaubnis zurücknimmt, stoppt auch die wartenden
    // Aufträge; ein schon laufender geht zu Ende. Untereinander behalten
    // schreibende Aufrufe ihre Reihenfolge, Abrufe können sie überholen.
    //
    // Fachliche Ablehnungen (409) kommen als `Abgewiesen` mit der messageId der
    // WDSF in `nummer`. Bei `Netz` ist offen, ob die Daten angekommen sind; das
    // Ändern lässt sich gefahrlos wiederholen, das Melden nicht.
    void setzeSchreibenErlaubt(bool erlaubt);
    bool schreibenErlaubt() const { return m_schreibenErlaubt; }
    // Meldet einen Teilnehmer; Antwort ist seine Kennung im Wettbewerb.
    void sendeTeilnehmer(const WdsfNeuerTeilnehmer &t, WdsfRueckruf<int> antwort);
    // Ändert Startnummer, Status, Platz und Wertungen eines gemeldeten Teilnehmers.
    void aendereTeilnehmer(const WdsfTeilnehmeraenderung &t, WdsfRueckruf<WdsfStatus> antwort);
    // Meldet einen Offiziellen; Antwort ist seine Kennung im Wettbewerb.
    void meldeOffiziellen(const WdsfNeuerOffizieller &o, WdsfRueckruf<int> antwort);
    // Status in der Schreibweise der WDSF, z. B. InProgress. „Closed“ und
    // „Canceled“ sind bei der WDSF endgültig.
    void setzeWettbewerbStatus(int wettbewerb, const QString &status, WdsfRueckruf<WdsfStatus> antwort);

    // Tests: Abstände in ms (Export, Liste ohne Filter, Liste mit Filter, Einzelabruf und Schreiben)
    // und längste Wartezeit, die bei 429 hingenommen wird.
    void setzeAbstaende(int exportMs, int listeMs, int gefiltertMs, int einzelMs, int warteHoechstensMs);

signals:
    void wartendGeaendert(); // für eine Fortschrittsanzeige

private:
    enum class Klasse { Export, Liste, Gefiltert, Einzel, Schreiben };
    enum class Methode { Get, Post, Put };
    struct Roh {
        WdsfFehler fehler;
        QByteArray inhalt, medientyp;
    };
    using Fertig = std::function<void(const Roh &)>;
    using Parameter = QList<std::pair<QString, QString>>;
    struct Auftrag {
        QUrl url;
        Klasse klasse;
        QString bremse; // was gemeinsam gebremst wird
        Fertig fertig;
        int versuche = 0;
        Methode methode = Methode::Get;
        QByteArray typ, inhalt; // nur schreibend
    };

    void hole(const QString &pfad, const Parameter &parameter, Klasse klasse, Fertig fertig);
    // Schreibender Auftrag; prüft zuerst die Erlaubnis. `eingabeOk` = false: Fehler Eingabe.
    void sende(Methode methode, const QString &pfad, const QByteArray &typ, const QByteArray &inhalt, bool eingabeOk, Fertig fertig);
    void antworteSpaeter(Fertig fertig, const WdsfFehler &fehler);
    static Fertig angelegt(WdsfRueckruf<int> antwort);
    static Fertig geaendert(WdsfRueckruf<WdsfStatus> antwort);
    void weiter();
    void beantworte(QNetworkReply *a, Auftrag auftrag);
    void zeichneAuf(QNetworkReply *a, const Auftrag &auftrag, QByteArray inhalt) const;
    static std::pair<WdsfFehler::Art, QString> ohneAntwort(QNetworkReply::NetworkError grund, bool schreibend);
    WdsfFehler fehlerAus(QNetworkReply *a, const QByteArray &inhalt, bool schreibend) const;
    // Eine Antwort lesen; `lies(inhalt, medientyp, &ok)` liefert den Wert.
    template <typename T, typename L>
    Fertig lesend(WdsfRueckruf<T> antwort, L lies);
    // Liste über alle Seiten (wdsfclient.cpp, „Seiten“).
    template <typename T>
    struct Seitenlauf {
        QString pfad;
        Parameter parameter;
        bool grossgeschrieben = false;
        WdsfRueckruf<QList<T>> antwort;
        std::function<QList<T>(const QByteArray &, const QByteArray &, bool *)> lies;
        QList<T> alle;
        QByteArray vorige;
        qsizetype laengste = 0;
        int geholt = 0, doppelt = 0;
    };
    template <typename T, typename L>
    void seiten(const QString &pfad, const Parameter &parameter, bool grossgeschrieben, WdsfRueckruf<QList<T>> antwort, L lies);
    template <typename T>
    void holeSeite(std::shared_ptr<Seitenlauf<T>> lauf, int seite);
    template <typename T>
    void nimmSeite(std::shared_ptr<Seitenlauf<T>> lauf, int seite, const Roh &r);
    void gemerkt(const QString &pfad, Fertig fertig);

    QNetworkAccessManager m_netz;
    QUrl m_basis;
    QString m_token, m_aufzeichnung;
    std::deque<Auftrag> m_schlange;
    QPointer<QNetworkReply> m_laufend;
    QTimer m_wecker;
    QElapsedTimer m_uhr;
    QHash<QString, qint64> m_fruehestens; // je Bremse, in ms von m_uhr
    int m_abstand[5] = {61000, 1100, 350, 60, 60};
    bool m_schreibenErlaubt = false;
    int m_warteHoechstens = 90000;
    struct Merker {
        qint64 um = -1;
        QByteArray inhalt;
    };
    QHash<QString, Merker> m_gemerkt; // Länder, Altersgruppen
};

} // namespace tz
