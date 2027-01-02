// Gemeinsame Festlegungen des Mehrplatzbetriebs: Protokollversion, Zeiten,
// Rollen, das UDP-Ankündigungsformat, Kopplungscode und der Schutz der
// WebSocket-Rahmen (HMAC-SHA256, Zähler gegen Wiedereinspielen).
// Konzept: docs/architektur/mehrplatz.md
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

#include <optional>

namespace tz::netz {

// 2 (Stufe 2b): Nutzlasten je Turnier, Indizes im Abzug, Sperrverfall.
// Rechner mit Version 1 (Stufe 2a) sehen und verbinden sich nicht.
// 3 (2026-12-21, Regel-Engine Schritt 6): Turnierteile tragen Phase und
// Schnappschuss je Runde (Veranstaltungsdatei Format 3). Ein Stand mit
// Version 2 liest einen Turnierteil im eigenen Format 2, überginge diese
// Felder und schickte das Turnier ohne sie zurück; deshalb sehen und
// verbinden sich Version 2 und 3 nicht (Regel-Engine-Entwurf R7).
// 4 (2026-12-29): Turnierteile tragen `verband` (TAF) und `direktWeiter`
// (Hoffnungsrunde). Ein Stand mit Version 3 überginge beide: Ein TAF-Turnier
// wäre dort eines des DTV, ließe sich an die ESV senden und käme so zurück.
// 5 (2026-12-30): Starter tragen `gesperrt`, Ausfälle `sperre`, Runden `duell`
// (Veranstaltungsdatei Format 6). Ein Stand mit Version 4 überginge sie,
// zeigte ein gesperrtes Paar öffentlich und schickte das Turnier ohne sie zurück.
// 6 (2026-12-31): Turnierteile tragen `nachmeldungOffen`, `digitalAbgegeben` und
// `esvRanglistenId`, der Netzstand die an Arbeitsplätzen angelegten Turniere.
// Ein Stand mit Version 5 überginge sie und schickte das Turnier ohne sie zurück.
// 7 (2026-12-31): Turnierteile tragen `dqPlatzFrei`. Ein Stand mit Version 6 überginge es, und
// dieselben Turniere hätten je nach Rechner verschiedene Plätze.
// 8 (2026-12-31): Stichrunden tragen `ausfaelle` (Veranstaltungsdatei Format 8). Ein Stand mit Version 7 überginge sie,
// hielte die gemeinsamen letzten Plätze für Eingabefehler und schickte das Turnier ohne sie zurück.
// 9 (2027-01-01): keine neuen Felder, aber Startgeld und Plätze gemeinsam getanzter Turniere rechnet dieser Stand anders
// (Startgeld des eigenen Turniers, freier Platz eines Disqualifizierten in der Teilliste). Ein Rechner mit Version 8
// zeigte und druckte daneben andere Beträge und Plätze.
// 10 (2027-01-01): Runden tragen `zielzahl` und `kreuzeAusRunden` (Veranstaltungsdatei Format 9, Diamond Cup). Ein Stand mit
// Version 9 überginge sie, ließe andere Paare weiter und schickte das Turnier ohne sie zurück.
// 11 (2027-01-01): `abmeldungAusEsv`, `esvAngenommen`, `wdsfHochgeladen`; am Check-in zurückgenommene Nachmeldungen und
// Teilerstattungen. Ein Stand mit Version 10 schickte das Turnier ohne die Felder zurück und lehnte diese Buchungen ab.
// 12 (2027-01-01): `esvWettbewerbsart` am Turnier (Kennung der ESV bei Solo und Duo Standard/Latein). Ein Stand mit
// Version 11 schickte das Turnier ohne sie zurück, danach fände die Nachmeldung die Starter der ESV nicht.
// 13 (2027-01-01): `netz.teams`, und die Felder aus 11 und 12 stehen in der Veranstaltungsdatei mit Format 10. Ein Stand mit
// Version 12 liest nur bis Format 9 und könnte den Kopf einer solchen Veranstaltung nicht anzeigen.
// Jedes neue Feld eines Turniers oder Starters braucht hier eine neue Nummer
// (tst_dateiformat, netzfelderJeProtokoll).
constexpr int kProtokollVersion = 13;
// Vorgabe-Port der UDP-Ankündigung und Multicast-Gruppe (organisationslokal,
// RFC 2365). Beide sind einstellbar; Tests nehmen eigene Ports.
constexpr quint16 kAnkuendigungsPort = 47800;
inline constexpr const char *kMulticastGruppe = "239.255.42.99";
// Höchste Größe einer Ankündigung (passt sicher in ein Ethernet-Paket).
constexpr int kAnkuendigungMaxBytes = 1200;

// Alle Zeiten in Millisekunden. Vorgaben laut Konzept, für Tests verkürzbar.
struct Zeiten {
    qint64 ankuendigungMs = 2000;          // Hauptrechner kündigt sich an
    qint64 hauptrechnerVerlorenMs = 7000;  // > 3 Ankündigungen verpasst
    qint64 herzschlagMs = 1000;            // Arbeitsplatz -> Hauptrechner
    qint64 gelbAbMs = 2500;                // letzte Antwort älter -> gelb
    qint64 rotAbMs = 6000;                 // letzte Antwort älter -> rot
    qint64 sperreHaengendAbMs = 5000;      // kein Herzschlag des Inhabers
    // Stufe 2b: hängende Sperre verfällt nach dieser Frist (0 = nie, Stufe 1).
    qint64 sperreVerfaelltAbMs = 0;
    qint64 wiederverbindenMs = 1000;       // neuer Versuch nach Abbruch
};

enum class Rolle {
    Getrennt,      // kein lebender Hauptrechner der Veranstaltung bekannt
    Arbeitsplatz,  // folgt einem Hauptrechner
    Hauptrechner,  // von Hand ernannt, nimmt Änderungen an
    Konflikt,      // mehrere Hauptrechner; niemand nimmt Änderungen an
};
QString rolleText(Rolle r);

QByteArray hmac(const QByteArray &schluessel, const QByteArray &daten);
bool gleichKonstant(const QByteArray &a, const QByteArray &b);

// Ankündigung eines Hauptrechners im Netz (UDP, Multicast und Broadcast).
// Arbeitsplätze kündigen sich nicht an.
struct Ankuendigung {
    int protokoll = kProtokollVersion;
    QString veranstaltung;      // stabile Veranstaltungskennung (UUID)
    QString veranstaltungName;  // nur Anzeige in der Auswahlliste
    QString veranstaltungDatum; // ISO-Datum, nur Anzeige
    QString rechner;            // stabile Rechnerkennung (UUID)
    QString rechnerName;
    bool nimmtAn = true;        // false im Konflikt
    quint64 amtszeit = 0;       // Zähler der Ernennungen je Veranstaltung
    // WebSocket-Port des Hauptrechners. 0 = Abschied: Er hat die Bereitstellung beendet
    // (ältere Stände verwerfen das und warten wie bisher, bis er verstummt).
    quint16 port = 0;
    QString fingerabdruck;      // SHA-256 des TLS-Zertifikats (hex); leer ohne TLS
    quint64 stand = 0;          // letzte vergebene Änderungsnummer
    // HMAC-SHA256 mit dem Kopplungsschlüssel K der Veranstaltung über alle
    // übrigen Felder. Nur Rechner mit dem Kopplungscode können ihn bilden und
    // prüfen; ohne gültigen MAC zählt eine Ankündigung nicht für die Rollen
    // (nur Anzeige in der Auswahlliste).
    QByteArray mac;
    // Programmversion des Hauptrechners (ADR-34), nur zur Anzeige und deshalb nicht im
    // MAC: Ältere Stände kennen das Feld nicht und hielten die Ankündigung sonst für
    // unecht. Maßgeblich ist, was der Hauptrechner in der Verbindung mitteilt.
    QString programm;
    // Zufallswert je Lauf, ebenfalls nicht im MAC: Dieselbe Rechnerkennung mit anderem
    // Wert verrät ein kopiertes Rechnerabbild (R2-NP-03).
    QString lauf;

    QByteArray kodieren() const;
    bool abschied() const { return port == 0; }
    // Kanonische Form ohne MAC (Grundlage des MAC).
    QByteArray kanonisch() const;
    void signieren(const QByteArray &schluessel) { mac = hmac(schluessel, kanonisch()); }
    bool echt(const QByteArray &schluessel) const;
    // Liefert nichts bei fremdem Format, Übergröße oder fehlenden Pflichtfeldern.
    // Eine andere Protokollversion zählt allein für die Auswahlliste, nie für die Rollen: Die Liste
    // sagt, warum sich die Veranstaltung nicht öffnen lässt. Mit Programmversion kann der Rechner sie holen.
    static std::optional<Ankuendigung> dekodieren(const QByteArray &daten);
};

// Kopplungscode: 12 Zeichen aus einem Alphabet ohne verwechselbare Zeichen
// (etwa 60 Bit), angezeigt in Dreiergruppen „ABC-DEF-GHJ-KMN".
QString kopplungscodeErzeugen();
// Entfernt Bindestriche/Leerzeichen, Großbuchstaben.
QString kopplungscodeNormalisieren(const QString &code);
// Schlüssel aus Kopplungscode und Veranstaltungskennung (PBKDF2-SHA256).
// Gleicher Code bei anderer Veranstaltung ergibt einen anderen Schlüssel.
QByteArray kopplungsschluessel(const QString &code, const QString &veranstaltung);
QByteArray zufall(int bytes);

// Schützt WebSocket-Rahmen einer Sitzung gegen Verfälschen und
// Wiedereinspielen (nicht gegen Mitlesen; siehe Konzept, Sicherheit).
// Rahmen: "<hmac-hex>.<json>" mit fortlaufendem Zähler "z" im JSON.
class Rahmenschutz {
public:
    Rahmenschutz() = default;
    explicit Rahmenschutz(QByteArray sitzungsschluessel)
        : m_schluessel(std::move(sitzungsschluessel)) {}
    bool aktiv() const { return !m_schluessel.isEmpty(); }
    QString verpacken(QJsonObject nachricht);
    std::optional<QJsonObject> entpacken(const QString &rahmen);

private:
    QByteArray m_schluessel;
    qint64 m_ausZaehler = 0;
    qint64 m_einZaehler = 0;
};

} // namespace tz::netz
