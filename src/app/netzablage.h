// Dateien, in denen ein Arbeitsplatz Nichtbestätigtes und Bestätigtes einer Veranstaltung merkt: Pfade, Lesen und Schreiben,
// ohne eigenen Zustand. Was wann geschrieben und gelöscht wird, entscheidet der Netzbetrieb.
//   <datenOrdner>/laufend/<kürzel>-<turnier>.json       noch nicht bestätigter Stand eines gehaltenen Turniers
//   <datenOrdner>/laufend/<kürzel>-kopf-<bereich>.json  ebenso je Kopf-Ausschnitt
//   <datenOrdner>/bestaetigt/<kürzel>-<turnier>.json    letzter bestätigter Stand eines geschlossenen Turniers
//   <datenOrdner>/bestaetigt/<kürzel>-kopf.json         Verlauf der Stammdaten und Flächen
//   <datenOrdner>/bestaetigt/<kürzel>-<art>.jsonl       Merklisten, eine Zeile je Eintrag
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

namespace tz {

// Schreibt ganz oder gar nicht, nur für den Eigentümer lesbar (enthält Starterdaten).
bool schreibeGeschuetzt(const QString &pfad, const QByteArray &inhalt, QString *fehler = nullptr);
// Leer, wenn die Datei fehlt oder kein Objekt enthält.
QJsonObject liesObjekt(const QString &pfad);

// Merkliste des Bestätigten, eine Zeile je Eintrag. Anhängen genügt: So kostet ein Eintrag auch nach Hunderten nichts, und
// eine beim Absturz halb geschriebene Zeile stört die übrigen nicht.
class Merkliste {
public:
    explicit Merkliste(QString pfad) : m_pfad(std::move(pfad)) {}
    const QString &pfad() const { return m_pfad; }
    bool haengeAn(const QJsonObject &eintrag, QString *fehler = nullptr) const;
    // Einträge der letzten sieben Tage (Feld „zeit“); nullopt, wenn sie sich nicht öffnen lässt.
    std::optional<QList<QJsonObject>> lies() const;
    bool schreibe(const QList<QJsonObject> &eintraege, QString *fehler = nullptr) const;

private:
    QString m_pfad;
};

class Netzablage {
public:
    Netzablage(QString datenOrdner, const QString &veranstaltung);
    QString laufend(int turnierId) const;
    QString kopfLaufend(const QString &bereich) const;
    QString bestaetigt(int turnierId) const;
    QString kopfverlauf() const;
    Merkliste merkliste(const QString &art) const;
    struct Datei {
        QString pfad;
        int turnier = 0;
        QString bereich; // Kopf-Ausschnitt, dann ist `turnier` 0
    };
    // Dateien dieser Veranstaltung, auch wenn ihr Inhalt nicht lesbar ist.
    QList<Datei> laufende() const;
    QList<Datei> bestaetigte() const;
    // Entfernt, was älter als sieben Tage ist, auch das anderer Veranstaltungen.
    void raeumeBestaetigteAuf() const;
    void raeumeMerklistenAuf() const;

private:
    static constexpr const char *kLaufend = "laufend";
    static constexpr const char *kBestaetigt = "bestaetigt";
    QString pfad(const char *ordner, const QString &rest) const;
    QList<Datei> dateien(const char *ordner) const;
    void raeumeAuf(const QString &muster) const;

    QString m_ordner;
    QString m_kuerzel;
};

} // namespace tz
