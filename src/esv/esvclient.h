// Zugriff auf die ESV-Schnittstelle „Turnierprogramme“ des DTV, lesend und
// schreibend, in beiden Fassungen (docs/schnittstelle-esv.md Abschnitt 9):
//
//   esv::Version::V1_6_2 – Doku 1.6.2, gültig. Level 1: ohne eigene Medientypen,
//                           Endergebnis über den Kopf X-DTV-Pruefsumme,
//                           Funktionäre ohne Jahr.
//   esv::Version::V2_0_0 – Doku 2.0.0-wip, nicht final. Level 2: Medientypen
//                           application/vnd.tanzsport.esv.v1.<name>.l2+json in
//                           Accept bzw. Content-Type, Funktionäre mit Jahr.
//
// Die Pfade (/api/v1/…) sind in beiden Fassungen dieselben. Einen Host nennt
// die Doku nicht: Die Adresse muss eingetragen werden (esvBasis).
//
// Anmeldung: HTTP Basic mit den Zugangsdaten des Vereinsportals, dazu der
// Kennschlüssel des Programms im Kopf User-Agent („Name/Version; Token=…“) und,
// für die neueren Aufrufe, im Kopf X-Token.
//
// Ablauf: Jeder Aufruf kehrt sofort zurück, die Antwort kommt später im
// Thread der Oberfläche (Qt Network). Es läuft immer nur eine Anfrage; die
// übrigen warten in der Reihenfolge der Aufrufe. Nichts wird von selbst
// wiederholt: Ein Upload, dessen Antwort ausbleibt, kann angekommen sein.
//
// Schutz der Zugangsdaten: nur https (http nur auf diesem Rechner, für Tests),
// Weiterleitungen werden nicht befolgt, Kennwort und Kennschlüssel stehen nie
// in einer Meldung.
//
// Nicht gegen die ESV erprobt: Es gab beim Bau keinen Kennschlüssel. Geprüft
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
        Antwort,              // 2xx, aber nicht lesbar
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
// „aufstiegstabellen“, „ergebnis“, „turnierausfall“, „wrzettel“): bei 1.6.2
// application/json, bei 2.0.0 der Level-2-Typ.
QByteArray esvMedientyp(esv::Version version, const QByteArray &name);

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

    // Neue Zugangsdaten, Adresse oder Fassung: Wartendes und Laufendes verfällt ohne Rückruf.
    void setzeZugang(const EsvZugang &zugang);
    bool setzeBasis(const QUrl &basis); // false: Adresse nicht zulässig, bleibt wie sie war
    void setzeVersion(esv::Version version);
    // Name und Version des Programms für den Kopf User-Agent (Vorgabe „Tanzturnier“ ohne Version).
    void setzeProgramm(const QString &name, const QString &version);
    // Kennung im Kopf User-Agent wörtlich vorgeben („Name/Version“); leer = wieder aus setzeProgramm.
    void setzeKennung(const QString &kennung);
    esv::Version version() const { return m_version; }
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
    // Gesamtstartliste einer Wettbewerbsart (z. B. „Einzel“), ohne Meldungen; bei 1.6.2 ohne Namen.
    void startlisteWettbewerbsart(const QString &wettbewerbsart, EsvRueckruf<EsvStartliste> antwort);
    // Ranglisten (z. B. „Hgr-Std“); ohne gültigen Stichtag der letzte Stand.
    void ranglisten(const QStringList &ids, const QDate &stichtag, EsvRueckruf<QList<EsvRangliste>> antwort);
    // Lizenzträger. `jahr` gibt es erst ab 2.0.0 (0 = aktuelles Jahr); bei 1.6.2 wird es nicht gesendet.
    // Die Gesamtliste muss nach sieben Tagen gelöscht werden (Vorgabe der ESV).
    void funktionaer(const QString &personenId, int jahr, EsvRueckruf<EsvLizenztraeger> antwort);
    void funktionaere(int jahr, EsvRueckruf<QList<EsvLizenztraeger>> antwort);
    void aufstiegstabellen(const QString &wettbewerbsart, int jahr, EsvRueckruf<QList<EsvAufstiegstabellen>> antwort);

    // --- schreibend ---------------------------------------------------------
    // Die Rümpfe erzeugt esv.h (erzeugeErgebnis, erzeugeAusfallmeldung); sie
    // müssen zur eingestellten Fassung passen. Gesendet werden genau diese Bytes.
    // `pruefsumme`: nur 1.6.2 und nur beim Endergebnis (Ergebnisdatei::pruefsumme);
    // bei 2.0.0 wird sie nicht gesendet.
    void sendeErgebnis(int turnierId, const QByteArray &daten, const QString &pruefsumme, EsvRueckruf<EsvAntwort> antwort);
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
    };
    using Fertig = std::function<void(const Roh &)>;
    struct Auftrag {
        QString pfad;
        QString abfrage; // nach dem „?“, schon kodiert
        bool schreiben = false;
        QByteArray annehmen;                               // Kopf Accept
        QByteArray inhaltstyp, rumpf;                      // nur schreiben
        QList<std::pair<QByteArray, QByteArray>> koepfe;   // weitere Köpfe
        Fertig fertig;
    };

    void stelle(Auftrag auftrag);
    void hole(const QString &pfad, const QByteArray &name, Fertig fertig);
    void sende(const QString &pfad, const QByteArray &inhaltstyp, const QByteArray &rumpf,
               QList<std::pair<QByteArray, QByteArray>> koepfe, EsvRueckruf<EsvAntwort> antwort);
    void weiter();
    void beantworte(QNetworkReply *a, Auftrag auftrag);
    EsvFehler fehlerAus(QNetworkReply *a, const QByteArray &inhalt, bool schreiben) const;
    template <typename T, typename L>
    Fertig lesend(EsvRueckruf<T> antwort, L lies);

    QNetworkAccessManager m_netz;
    QUrl m_basis;
    EsvZugang m_zugang;
    esv::Version m_version = esv::Version::V2_0_0;
    QString m_programm = QStringLiteral("Tanzturnier"), m_programmversion, m_kennung;
    std::deque<Auftrag> m_schlange;
    QPointer<QNetworkReply> m_laufend;
    int m_frist = 60000; // Startlisten großer Veranstaltungen brauchen Zeit
    QElapsedTimer m_still;
    qint64 m_empfangen = 0;
};

} // namespace tz
