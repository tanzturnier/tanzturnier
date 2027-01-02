// Zugriff auf die ESV-Schnittstelle „Turnierprogramme“ des DTV, lesend und
// schreibend (docs/schnittstelle-esv.md Abschnitt 9), Fassung 2.0 (Doku
// 2.0.0-wip, Level 2): Medientypen application/vnd.tanzsport.esv.v1.<name>.l2+json
// in Accept bzw. Content-Type. Die Pfade heißen trotzdem /api/v1/…
//
// Einen Host nennt die Doku nicht: Die Adresse muss eingetragen werden (esvBasis).
//
// Anmeldung: HTTP Basic mit den Zugangsdaten des Vereinsportals, dazu der
// Kennschlüssel des Programms im Kopf User-Agent („Name/Version; Token=…“) und,
// für die neueren Aufrufe, im Kopf X-Token.
//
// Ablauf: Jeder Aufruf kehrt sofort zurück, die Antwort kommt später im
// Thread der Oberfläche (Qt Network). Es läuft immer nur eine Anfrage; die
// übrigen warten in der Reihenfolge der Aufrufe. Nichts wird von selbst
// wiederholt: Ein Upload, dessen Antwort ausbleibt, kann angekommen sein.
// Einzige Ausnahme, nur lesend: Lehnt die ESV Lizenzträger MIT Jahr mit 400 ab,
// folgt genau ein Versuch ohne Jahr (docs/schnittstelle-esv.md 9.3).
//
// Schutz der Zugangsdaten: nur https (http nur auf diesem Rechner, für Tests),
// Weiterleitungen werden nicht befolgt, Kennwort und Kennschlüssel stehen nie
// in einer Meldung.
//
// Noch nicht gegen die ESV erprobt. Geprüft
// ist alles gegen den Nachbau (esvattrappe), der nur die Doku abbildet.
#pragma once

#include "esv.h"
#include "esvtypen.h"

#include <QDate>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <deque>
#include <functional>

namespace tz {

struct EsvZugang {
    QString benutzer, kennwort; // Vereinsportal
    QString token;              // Kennschlüssel des Programms
    bool vollstaendig() const { return !benutzer.isEmpty() && !kennwort.isEmpty() && !token.isEmpty(); }
};

struct EsvFehler {
    enum class Art {
        Keiner,
        KeinZugang,           // Adresse oder Zugangsdaten fehlen, es wurde nichts gesendet
        Netz,                 // nicht erreichbar, Zeitüberschreitung
        Zertifikat,
        Anmeldung,            // 401, 403: Login nicht korrekt
        Ungueltig,            // 400: Datenkonstrukt ungültig
        NichtGefunden,        // 404
        Konflikt,             // 409: Aufstellung passt nicht zur vorliegenden Startkarte
        ZuFrueh,              // 405: Ergebnis erst ab Turnierbeginn
        Medientyp,            // 406
        ProgrammVeraltet,     // 415
        Token,                // 601: Kennschlüssel abgelehnt
        Geschlossen,          // 602: bereits hochgeladen, Datensatz geschlossen
        NachFrist,            // 603: nach der Frist, zählt zur nächsten Woche
        Unvollstaendig,       // 604: Ergebnis unvollständig, Einzelheiten in `detail`
        NichtStartberechtigt, // 605
        Empfang,              // 606: Datenempfang unvollständig
        Sandbox,              // 610: Turnier-ID des Arbeitssystems in der Sandbox
        Abgewiesen,           // andere 4xx und 6xx
        Server,               // 5xx
        Antwort,              // 2xx, aber nicht lesbar; nach dem Senden ist offen, ob die Daten ankamen
    };
    Art art = Art::Keiner;
    int code = 0;   // HTTP-Code, bei Schreibzugriffen ersatzweise der Code aus der Antwort
    QString text;   // ein Satz für die Oberfläche
    QString detail; // Feld `detail` der ESV, falls geliefert
    explicit operator bool() const { return art != Art::Keiner; }
};

template <typename T>
struct EsvErgebnis {
    EsvFehler fehler;
    T wert{};
    int jahr = 0;       // nur Lizenzträger: Jahr, für das die Antwort gilt; kann vom gefragten abweichen
    QString ablehnung;  // nur Lizenzträger: warum die ESV das gefragte Jahr nicht annahm; leer = nicht abgelehnt
    bool ok() const { return !fehler; }
};
template <typename T>
using EsvRueckruf = std::function<void(const EsvErgebnis<T> &)>;

// Adresse des Arbeitssystems der ESV, vom Anwender genannt (2026-12-24). Ohne
// Anmeldung antwortet dort /api/v1/veranstaltungen mit 403 und dem
// Antwortobjekt der Doku. Nur Vorschlag im Zugangsdialog: Gesendet wird erst
// an eine Adresse, die dort bestätigt wurde.
inline const QString kEsvArbeitssystem = QStringLiteral("https://ev.tanzsport-portal.de");
// Testsystem (QA) der ESV, Auskunft der ESV vom 2026-12-26; von hier nicht erprobt.
inline const QString kEsvTestsystem = QStringLiteral("https://ev-qa.tanzsport-portal.de");
// Bis 2026-12-26 hinterlegt: Rechner hinter dem Lastverteiler, von außen nicht nutzbar.
inline const QString kEsvTestsystemAlt = QStringLiteral("https://dtv-esv-qa.azurewebsites.net");

// Adresse der ESV aus einer Eingabe, bis vor „/api/v1“ (ein angehängtes
// „/api/v1“ wird abgeschnitten). Ungültig mit Grund; auch die leere Eingabe
// ist ungültig, weil die Doku keinen Host nennt.
QUrl esvBasis(const QString &eingabe, QString *grund = nullptr);

// Medientyp eines Endpunkts („veranstaltungsliste“, „veranstaltung“,
// „startliste“, „ranglisten“, „funktionaer“, „funktionaere“,
// „aufstiegstabellen“, „ergebnis“, „turnierausfall“, „wrzettel“) in Level 2.
QByteArray esvMedientyp(const QByteArray &name);

// Wert des Kopfs User-Agent: „Name/Version; Token=Kennschlüssel“.
QByteArray esvUserAgent(const QString &programm, const QString &programmversion, const QString &token);
// Dasselbe mit frei eingetragener Kennung („Name/Version“, so wie der DTV sie
// zum Kennschlüssel erwartet). Ein mitgetipptes „; Token=…“ wird abgeschnitten,
// der Kennschlüssel kommt immer aus `token`. Leere Kennung: „Tanzturnier/0“.
QByteArray esvUserAgentAus(const QString &kennung, const QString &token);

class EsvClient : public QObject {
    Q_OBJECT
public:
    explicit EsvClient(QObject *eltern = nullptr);
    ~EsvClient() override;

    // Neue Zugangsdaten oder Adresse: Wartendes und Laufendes verfällt ohne Rückruf.
    void setzeZugang(const EsvZugang &zugang);
    bool setzeBasis(const QUrl &basis); // false: Adresse nicht zulässig, bleibt wie sie war
    // Name und Version des Programms für den Kopf User-Agent (Vorgabe „Tanzturnier“ ohne Version).
    void setzeProgramm(const QString &name, const QString &version);
    // Kennung im Kopf User-Agent wörtlich vorgeben („Name/Version“); leer = wieder aus setzeProgramm.
    void setzeKennung(const QString &kennung);
    // Antworten auf Abrufe im Wortlaut in diesen Ordner legen (esvaufzeichnung.h); leer = nicht aufzeichnen (Vorgabe).
    void setzeAufzeichnung(const QString &ordner) { m_aufzeichnung = ordner; }
    bool bereit() const { return m_basis.isValid() && m_zugang.vollstaendig(); }
    // Verwirft alles Wartende und Laufende; deren Rückrufe kommen nicht mehr.
    void abbrechen();
    int wartend() const { return static_cast<int>(m_schlange.size()) + (m_laufend ? 1 : 0); }

    // Für die Anzeige beim Warten. Abgebrochen wird eine Anfrage, wenn `frist` ms lang kein Byte kommt.
    int frist() const { return m_frist; }
    void setzeFrist(int ms) { m_frist = ms; } // für Tests; gilt ab der nächsten Anfrage
    qint64 stille() const { return m_laufend ? m_still.elapsed() : 0; } // ms seit dem Start oder dem letzten Byte
    qint64 empfangen() const { return m_laufend ? m_empfangen : 0; }    // Bytes der laufenden Antwort

    // Nimmt die ESV Zugangsdaten und Kennschlüssel an? Antwort als Satz.
    void pruefeVerbindung(std::function<void(bool ok, const QString &text)> antwort);

    // --- lesend -------------------------------------------------------------
    // Veranstaltungen, auf die der Zugang Zugriff hat (Verein: die nächsten zwei Monate).
    void veranstaltungen(EsvRueckruf<QList<EsvVeranstaltungKurz>> antwort);
    // Eine Veranstaltung mit Turnieren, Flächen, Wertungsrichtern und Funktionären.
    void veranstaltung(int id, EsvRueckruf<EsvVeranstaltung> antwort);
    // Startliste einer Veranstaltung, mit Namen und Meldungen.
    void startliste(int veranstaltung, EsvRueckruf<EsvStartliste> antwort);
    // Startaufstellung eines Teams (docs/schnittstelle-esv.md 9.5c). `gelesen`: Kürzel der Runde; leer = nur ansehen.
    // Achtung: Mit `gelesen` legt sich das Team bei der ESV unwiderruflich auf die Personen dieser Version fest.
    // `zeitpunkt`: der Stand von damals, ungültig = jetzt. Bei 404 und 409 steht der Wortlaut der ESV im Fehlertext.
    void startaufstellung(int turnierId, int mannschaftId, int startkarte, const QString &gelesen, const QDateTime &zeitpunkt,
                          EsvRueckruf<EsvStartaufstellung> antwort);
    // Gesamtstartliste einer Wettbewerbsart (z. B. „Einzel“), ohne Meldungen.
    void startlisteWettbewerbsart(const QString &wettbewerbsart, EsvRueckruf<EsvStartliste> antwort);
    // Ranglisten (z. B. „Hgr-Std“); ohne gültigen Stichtag der letzte Stand.
    void ranglisten(const QStringList &ids, const QDate &stichtag, EsvRueckruf<QList<EsvRangliste>> antwort);
    // Lizenzträger. `jahr` 0 = aktuelles Jahr. Nimmt die ESV das Jahr nicht an (400), wird einmal ohne Jahr gefragt:
    // Dann gilt die Antwort für das laufende Jahr. Maßgeblich ist immer `EsvErgebnis::jahr`, nie das gefragte.
    // Die Gesamtliste muss nach sieben Tagen gelöscht werden (Vorgabe der ESV).
    void funktionaer(const QString &personenId, int jahr, EsvRueckruf<EsvLizenztraeger> antwort);
    void funktionaere(int jahr, EsvRueckruf<QList<EsvLizenztraeger>> antwort);
    void aufstiegstabellen(const QString &wettbewerbsart, int jahr, EsvRueckruf<QList<EsvAufstiegstabellen>> antwort);

    // --- schreibend ---------------------------------------------------------
    // Die Rümpfe erzeugt esv.h (erzeugeErgebnis, erzeugeAusfallmeldung).
    // Gesendet werden genau diese Bytes.
    void sendeErgebnis(int turnierId, const QByteArray &daten, EsvRueckruf<EsvAntwort> antwort);
    void sendeAusfall(int turnierId, const QByteArray &daten, EsvRueckruf<EsvAntwort> antwort);
    // Eingescannte Wertungsrichterzettel, beliebig viele PDF in einem Aufruf.
    void sendeWrZettelPdf(int turnierId, const QList<EsvPdf> &dateien, EsvRueckruf<EsvAntwort> antwort);
    // Digitale Wertungsrichterzettel einer Runde; `runde` ist der Schlüssel aus dem Ablauf (1 … 9, R, F …).
    void sendeWrZettelDigital(int turnierId, const QString &runde, const QByteArray &daten, EsvRueckruf<EsvAntwort> antwort);

signals:
    void wartendGeaendert(); // für eine Fortschrittsanzeige

private:
    struct Roh {
        EsvFehler fehler;
        QByteArray inhalt;
        QString ablehnung; // Text der 400, nach der ohne Jahr gefragt wurde
    };
    using Fertig = std::function<void(const Roh &)>;
    struct Auftrag {
        QString pfad;
        QString abfrage; // nach dem „?“, schon kodiert
        bool schreiben = false;
        QByteArray annehmen;                               // Kopf Accept
        QByteArray inhaltstyp, rumpf;                      // nur schreiben
        Fertig fertig;
        QString ohneJahr;  // Pfad für den zweiten Versuch nach 400; leer = keiner
        EsvFehler abgelehnt; // die 400 des ersten Versuchs
    };

    void stelle(Auftrag auftrag);
    void hole(const QString &pfad, const QByteArray &name, Fertig fertig);
    void holeLizenzen(const QString &pfad, int jahr, const QByteArray &name, Fertig fertig);
    template <typename T>
    static EsvRueckruf<T> mitJahr(int jahr, EsvRueckruf<T> antwort);
    QString ohneZugangsdaten(const QString &text) const;
    void verdecke(EsvAntwort &a) const; // Wiederholt die ESV Zugangsdaten, stehen sie in keiner Meldung
    void sende(const QString &pfad, const QByteArray &inhaltstyp, const QByteArray &rumpf, EsvRueckruf<EsvAntwort> antwort);
    void weiter();
    void beantworte(QNetworkReply *a, Auftrag auftrag);
    void zeichneAuf(QNetworkReply *a, const Auftrag &auftrag, QByteArray inhalt) const;
    static EsvFehler ohneAntwort(QNetworkReply::NetworkError grund, bool schreiben);
    QString textUngueltig(const EsvAntwort &antwort, const QByteArray &inhalt, bool schreiben) const;
    static QString textAnmeldung(const QString &wortlaut);
    EsvFehler fehlerAus(QNetworkReply *a, const QByteArray &inhalt, bool schreiben) const;
    template <typename T, typename L>
    Fertig lesend(EsvRueckruf<T> antwort, L lies);

    QNetworkAccessManager m_netz;
    QUrl m_basis;
    EsvZugang m_zugang;
    QString m_programm = QStringLiteral("Tanzturnier"), m_programmversion, m_kennung, m_aufzeichnung;
    std::deque<Auftrag> m_schlange;
    QPointer<QNetworkReply> m_laufend;
    int m_frist = 60000; // Startlisten großer Veranstaltungen brauchen Zeit
    QElapsedTimer m_still;
    qint64 m_empfangen = 0;
};

// Hinweis, wenn die ESV statt für `gefragt` nur für `geliefert` geantwortet hat; leer, wenn beide gleich sind.
// `ablehnung`: EsvErgebnis::ablehnung, falls noch bekannt.
QString esvJahrhinweis(int gefragt, int geliefert, const QString &ablehnung = {});

} // namespace tz
