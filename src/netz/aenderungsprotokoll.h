// Änderungsprotokoll einer Veranstaltung: fortlaufend nummerierte, vom
// Hauptrechner geordnete Änderungen mit Urheber. Dieselbe Klasse dient auf
// dem Hauptrechner (anordnen) und auf jedem Arbeitsplatz als vollständige
// Kopie (uebernehmen) – deshalb kann jeder Rechner Hauptrechner werden.
//
// Position = (Nummer, Amtszeit, ordnender Rechner der Änderung). Nach einem Hauptrechnerwechsel
// kann dieselbe Nummer in zwei Verläufen verschiedenes bedeuten; die Amtszeit
// unterscheidet sie. Nutzlasten sind undurchsichtig (Datenmodell-unabhängig).
#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>
#include <utility>

namespace tz::netz {

// Auftrag eines Rechners an den Hauptrechner. (urheber, auftragNr) ist
// eindeutig; erneutes Senden nach Abbruch trägt nichts doppelt ein.
struct Auftrag {
    QString urheber;            // Rechnerkennung
    QString urheberName;        // Anzeige
    quint64 auftragNr = 0;      // fortlaufend je Urheber, ab 1
    QString bereich;            // z. B. "turnier:12", "starter:40", "veranstaltung"
    // Optimistische Versionsprüfung je Bereich: Nummer der letzten Änderung
    // dieses Bereichs, die der Urheber kannte; -1 = ohne Prüfung.
    qint64 erwarteterBereichsstand = -1;
    QByteArray nutzlast;

    QJsonObject alsJson() const;
    static std::optional<Auftrag> ausJson(const QJsonObject &o);
};

struct Aenderung {
    quint64 nummer = 0;
    quint64 amtszeit = 0;       // Amtszeit des Hauptrechners, der geordnet hat
    QString ordner;             // Rechnerkennung des ordnenden Hauptrechners
    QString urheber;
    QString urheberName;
    quint64 auftragNr = 0;
    QString bereich;
    qint64 zeitMs = 0;          // Wanduhr des Hauptrechners, nur Anzeige
    QByteArray nutzlast;

    QJsonObject alsJson() const;
    static std::optional<Aenderung> ausJson(const QJsonObject &o);
};

// Zwei getrennt ernannte Hauptrechner können dieselbe Amtszeit haben
// (Konflikt); der ordnende Rechner unterscheidet dann die Verläufe.
struct Position {
    quint64 nummer = 0;
    quint64 amtszeit = 0;
    QString ordner;
    bool operator==(const Position &) const = default;
};

enum class Anordnung {
    Angenommen,
    Doppelt,          // schon früher angenommen; Ergebnis = alte Nummer
    VersionVeraltet,  // Bereich wurde inzwischen geändert
    Gesperrt,         // Turnier exklusiv bei einem anderen Rechner
    NimmtNichtAn,     // kein Hauptrechner oder im Konflikt
    Ungueltig,
};
QString anordnungText(Anordnung a);

struct AnordnungsErgebnis {
    Anordnung art = Anordnung::Ungueltig;
    quint64 nummer = 0;
    QString grund;
};

// Auftragsnummern eines Urhebers, die unter seiner höchsten liegen und nie angenommen wurden: Bereiche (von, bis).
using Nummernluecken = QList<std::pair<quint64, quint64>>;

// Vollständiger Abzug für neue oder zurückkehrende Rechner: optionale
// verdichtete Basis (undurchsichtig) plus alle Änderungen danach.
struct Abzug {
    QString veranstaltung;
    Position basis;
    QByteArray basisNutzlast;
    // Stufe 2b: Indizes der verdichteten Änderungen (Bereich -> Nummer der
    // letzten Änderung, Urheber -> höchste Auftragsnummer). Damit bleiben
    // Versionsprüfung und Doppelterkennung über das Verdichten hinweg gültig.
    QHash<QString, quint64> basisBereiche;
    QHash<QString, quint64> basisAuftraege;
    // Nur geschrieben, wenn es Lücken gibt (additiv; ältere Stände überlesen das Feld).
    QHash<QString, Nummernluecken> basisLuecken;
    QList<Aenderung> aenderungen;

    QJsonObject alsJson() const;
    static std::optional<Abzug> ausJson(const QJsonObject &o);
};

class Aenderungsprotokoll {
public:
    explicit Aenderungsprotokoll(QString veranstaltung);

    const QString &veranstaltung() const { return m_veranstaltung; }
    Position position() const;
    const QList<Aenderung> &aenderungen() const { return m_aenderungen; }
    // Nummer der letzten Änderung des Bereichs (0 = nie geändert).
    quint64 bereichsstand(const QString &bereich) const { return m_bereichsstand.value(bereich); }
    // Höchste bekannte auftragNr dieses Urhebers (für den Neustart des Zählers).
    quint64 hoechsterAuftrag(const QString &urheber) const;
    // Nummer, unter der ein Auftrag schon angenommen wurde (Doppelterkennung).
    std::optional<quint64> nummerVon(const QString &urheber, quint64 auftragNr) const;

    // Hauptrechner: ordnet einen Auftrag ein (Sperrprüfung macht der Aufrufer).
    AnordnungsErgebnis anordnen(const Auftrag &a, quint64 amtszeit, qint64 zeitMs,
                                const QString &ordner = {});

    enum class Uebernahme { Uebernommen, SchonVorhanden, Luecke, Abweichung, FremdeVeranstaltung };
    // Arbeitsplatz: übernimmt die nächste Änderung des Hauptrechners.
    Uebernahme uebernehmen(const Aenderung &a);

    // Gehört diese Position zum eigenen Verlauf? (Sonst: Abzug nötig.)
    bool passt(const Position &p) const;
    // Änderungen mit Nummer > ab (nur sinnvoll, wenn passt()).
    QList<Aenderung> ab(quint64 ab) const;

    Abzug abzug() const;
    // Ersetzt den eigenen Stand durch den Abzug. Liefert die eigenen
    // Änderungen, die im Abzug nicht vorkommen (Übernahmeliste; nichts geht
    // still verloren).
    QList<Aenderung> uebernehmeAbzug(const Abzug &abzug);
    // Verdichten: Basis setzen und ältere Änderungen verwerfen (Stufe 2,
    // wenn das Datenmodell einen Schnappschuss liefern kann). Bereichsstände
    // und höchste Auftragsnummern der verdichteten Änderungen bleiben
    // erhalten (Stufe 2b); ein Auftrag mit auftragNr <= der verdichteten
    // höchsten Nummer seines Urhebers gilt als doppelt, außer er liegt in einer
    // Lücke: Dann war er zurückgestellt oder abgelehnt, und spätere kamen vorher an.
    void setzeBasis(const Position &basis, const QByteArray &nutzlast);

private:
    void indizieren(const Aenderung &a);
    void neuIndizieren();
    static QString identitaet(const QString &urheber, quint64 nr);

    QString m_veranstaltung;
    Position m_basis;
    QByteArray m_basisNutzlast;
    QHash<QString, quint64> m_basisBereiche;  // Indizes der verdichteten Änderungen
    QHash<QString, quint64> m_basisAuftraege;
    QHash<QString, Nummernluecken> m_basisLuecken;
    QList<Aenderung> m_aenderungen;
    QHash<QString, quint64> m_bereichsstand;
    QHash<QString, quint64> m_nachIdentitaet;  // urheber|nr -> nummer
    QHash<QString, quint64> m_hoechsterAuftrag; // urheber -> nr
};

// "turnier:12" -> 12; sonst nichts. Turnierbereiche unterliegen der Sperre.
std::optional<int> turnierAusBereich(const QString &bereich);

} // namespace tz::netz
