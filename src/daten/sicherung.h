// Sicherungskopien der Veranstaltungsdatei (Risiko R13).
//
// Sicherungen liegen in einem Unterordner neben der Datei:
//   <ordner>/<name>.json  →  <ordner>/<name>.sicherungen/<JJJJMMTT-HHmmss-zzz>_<anlass>.json
// Jede Sicherung ist eine vollständige Veranstaltungsdatei im eigenen Format
// und lässt sich notfalls auch direkt öffnen.
//
// Ohne Widgets: Der Sicherungsdienst wird von der Oberfläche mit Änderungen
// und Ereignissen versorgt und meldet Erfolg/Fehler über Signale.
#pragma once

#include "kern/modell.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <map>
#include <vector>

class QTimer;

namespace tz {

enum class Sicherungsanlass {
    Zeit,               // zeitgesteuert, nur bei Änderungen
    VonHand,            // „Jetzt sichern“
    Auslosung,          // nach einer Rundenauslosung
    Wertungszettel,     // nach einem vollständig erfassten Wertungsrichterzettel
    Rundenende,         // am Ende einer Runde
    Turnierabschluss,   // bei Turnierabschluss
    VorImport,          // vor einem Import in die geöffnete Veranstaltung
    VorWiederherstellen,// Stand vor dem Wiederherstellen einer Sicherung
    VorFassungswechsel, // vor dem Wechsel der Regelwerksfassung
    VorRundenErsetzen,  // vor dem Ersetzen von Runden samt Wertungen (Runden neu anlegen)
    VorHerausnehmen,    // bevor ein Starter mit erfassten Runden aus Turnier oder Veranstaltung genommen wird
    VorUeberschreiben,  // fremder Stand der Datei, bevor dieses Fenster ihn überschreibt (dateisperre.h)
    Unbekannt,
};

QString anlassKennung(Sicherungsanlass a);           // für den Dateinamen, z. B. "rundenende"
Sicherungsanlass anlassAusKennung(const QString &k);
QString anlassText(Sicherungsanlass a);              // für die Oberfläche
// Sicherungen dieser Anlässe entfernt das Aufräumen nie.
bool anlassImmerBehalten(Sicherungsanlass a);
// So viele Tage bleibt jedes Rundenende, danach je Stunde das letzte.
inline constexpr int kRundenendenAlleTage = 2;

struct Sicherungseinstellungen {
    bool aktiv = true;
    int intervallMinuten = 10;   // 0 = keine zeitgesteuerte Sicherung
    bool beiAuslosung = true;
    bool beiWertungszettel = true;
    bool beiRundenende = true;
    bool beiTurnierabschluss = true;
    QString zweitesZiel;         // leer = keins; sonst vorhandener Ordner (z. B. USB-Stick)
    int obergrenze = 200;        // höchstens so viele ausdünnbare Sicherungen behalten

    // Programmweit (QSettings, Gruppe "sicherung").
    static Sicherungseinstellungen laden();
    void speichern() const;
};

// Ob für den Anlass laut Einstellungen gesichert wird. „Vor …“-Anlässe und
// „von Hand“ immer (sofern aktiv bzw. bei „von Hand“ auch ohne).
bool anlassAktiv(const Sicherungseinstellungen &e, Sicherungsanlass a);

struct Sicherungseintrag {
    QString pfad;
    QDateTime zeit;
    Sicherungsanlass anlass = Sicherungsanlass::Unbekannt;
    qint64 groesse = 0;
    bool geprueft = false; // Inhalt gelesen; vorher sagen `lesbar` und die Zahlen nichts
    bool lesbar = false;   // vollständig einlesbar
    QString fehler;        // wenn nicht lesbar
    QString titel;
    int turniere = 0;
    int runden = 0;
};

struct Sicherungsergebnis {
    bool ok = false;
    QString pfad;          // angelegte Sicherung
    QString fehler;        // Hauptziel
    QString zweitFehler;   // zweites Ziel (Sicherung im Hauptziel kann trotzdem ok sein)
    QString platzWarnung;  // Platte fast voll
    QStringList entfernt;  // beim Aufräumen gelöscht
};

// <ordner>/<name>.sicherungen
QString sicherungsordner(const QString &veranstaltungsPfad);
QString sicherungsordnerIn(const QString &zielOrdner, const QString &veranstaltungsPfad);

// Schreibt den Stand `v` als Sicherung (QSaveFile), liest sie zur Prüfung
// wieder ein, kopiert sie ins zweite Ziel und räumt auf.
Sicherungsergebnis legeSicherungAn(const Veranstaltung &v, const QString &veranstaltungsPfad,
                                   Sicherungsanlass anlass, const Sicherungseinstellungen &e,
                                   const QDateTime &zeit = QDateTime::currentDateTime());
// Wie oben, sichert aber den Stand der Datei auf dem Datenträger (für „vor …“,
// wenn die Änderung im Speicher schon geschehen ist).
Sicherungsergebnis sichereDateistand(const QString &veranstaltungsPfad, Sicherungsanlass anlass,
                                     const Sicherungseinstellungen &e,
                                     const QDateTime &zeit = QDateTime::currentDateTime());

// Alle Sicherungen der Datei, neueste zuerst, mit Kurzstand. Mit einer Zeit in der Zukunft stehen sie am Ende: Die Uhr ging vor
// und wurde zurückgestellt, wie alt sie wirklich sind, ist nicht bekannt.
QList<Sicherungseintrag> sicherungen(const QString &veranstaltungsPfad);
// Dasselbe ohne den Inhalt (`geprueft` = false): Bei einer großen Veranstaltung dauert das Lesen je Datei über 100 ms.
QList<Sicherungseintrag> sicherungsliste(const QString &veranstaltungsPfad);
Sicherungseintrag pruefeSicherung(const QString &pfad);
// Die erste davon, die sich lesen lässt; ohne eine: lesbar = false.
Sicherungseintrag letzteLesbareSicherung(const QString &veranstaltungsPfad);

// Aufräumregel: alle der letzten Stunde, danach je Stunde die neueste, älter als
// 24 Stunden je Tag die neueste. Danach höchstens `obergrenze` davon (die ältesten fallen).
// Rundenenden bleiben kRundenendenAlleTage Tage lang alle, danach je Stunde das letzte; die
// Obergrenze gilt für sie nicht. Anlässe mit anlassImmerBehalten bleiben immer. Damit
// fällt die neueste Sicherung nie.
// Gibt die gelöschten Pfade zurück. Löscht nur Dateien im Sicherungsnamensschema.
QStringList raeumeAuf(const QString &ordner, int obergrenze, const QDateTime &jetzt = QDateTime::currentDateTime());

// Was sich zwischen aktuellem Stand und Sicherung unterscheidet (Turniere,
// Runden, erfasste Zettel, Abschlüsse, Meldungen, Check-in, Startgeld), lesbar für die Rückfrage.
QStringList standUnterschiede(const Veranstaltung &aktuell, const Veranstaltung &sicherung);

// Stellt eine Sicherung wieder her: liest sie (beschädigt → Abbruch), legt
// vorher eine Sicherung des aktuellen Stands an (scheitert sie → Abbruch) und
// schreibt dann die Veranstaltungsdatei. Die Rückfrage stellt die Oberfläche.
bool stelleSicherungWiederHer(const QString &sicherungsPfad, const QString &veranstaltungsPfad,
                              const Veranstaltung &aktuell, const Sicherungseinstellungen &e,
                              Veranstaltung *wiederhergestellt, QString *vorSicherung, QString *fehler);

// Dasselbe für eine Veranstaltungsdatei, die sich nicht mehr lesen lässt: Sie kommt vorher unverändert in den
// Sicherungsordner (`aufgehoben`), geht das nicht, bleibt alles, wie es war.
bool ersetzeBeschaedigteDatei(const QString &sicherungsPfad, const QString &veranstaltungsPfad, QString *aufgehoben, QString *fehler);

// --- Ereigniserkennung -----------------------------------------------------
// Merkmale des Stands, aus deren Änderung die Ereignisse folgen. So muss der
// Ablauf selbst nichts von Sicherungen wissen.
struct Sicherungsmerkmale {
    struct RundeM {
        std::string los;   // Herkunft+Zeitpunkt+Startwert der Auslosung, leer = keine
        std::size_t zettel = 0;
        bool beendet = false;
    };
    std::map<int, std::vector<RundeM>> runden; // je Turnier-ID
    std::map<int, bool> abgeschlossen;
    std::string tso;
};
Sicherungsmerkmale sicherungsmerkmale(const Veranstaltung &v);
std::vector<Sicherungsanlass> erkenneAnlaesse(const Sicherungsmerkmale &vorher, const Sicherungsmerkmale &nachher);

// --- Dienst ----------------------------------------------------------------
class Sicherungsdienst : public QObject
{
    Q_OBJECT
public:
    explicit Sicherungsdienst(QObject *parent = nullptr);

    // Woher der aktuelle Stand und der Dateipfad kommen.
    void setzeQuelle(std::function<const Veranstaltung *()> stand, std::function<QString()> pfad);
    void setzeEinstellungen(const Sicherungseinstellungen &e); // speichert nicht in QSettings
    const Sicherungseinstellungen &einstellungen() const { return m_einst; }

    // Neue Veranstaltung geladen: Grundlage der Ereigniserkennung neu setzen.
    void neuerStand();
    // Nach jeder Änderung aufrufen: merkt „geändert“ und sichert bei erkannten Ereignissen, nach einem
    // Wertungsrichterzettel spätestens eine Sekunde danach (mehrere gemeinsam).
    void aenderung();
    // Ausdrückliches Ereignis (z. B. VorImport). Gibt das Ergebnis zurück.
    Sicherungsergebnis ereignis(Sicherungsanlass a);
    Sicherungsergebnis jetztSichern() { return ereignis(Sicherungsanlass::VonHand); }
    // Zeitgesteuert (vom Takt gerufen, für Tests auch direkt).
    void zeitpunktErreicht();

    bool geaendertSeitSicherung() const { return m_geaendert; }
    QDateTime letzteSicherung() const { return m_letzte; }
    QString letzterFehler() const { return m_fehler; }

signals:
    void gesichert(const tz::Sicherungsergebnis &ergebnis, tz::Sicherungsanlass anlass);
    // Nur wenn die Sicherung im Hauptziel scheiterte.
    void fehlgeschlagen(const QString &meldung, tz::Sicherungsanlass anlass);

private:
    Sicherungsergebnis fuehreAus(Sicherungsanlass a);
    void melde(const Sicherungsergebnis &r, Sicherungsanlass a);

    std::function<const Veranstaltung *()> m_stand;
    std::function<QString()> m_pfad;
    Sicherungseinstellungen m_einst;
    Sicherungsmerkmale m_merkmale;
    bool m_geaendert = false;
    QDateTime m_letzte;
    QString m_fehler;
    QTimer *m_takt = nullptr;
    QTimer *m_zettelTakt = nullptr;
};

} // namespace tz

Q_DECLARE_METATYPE(tz::Sicherungsanlass)
Q_DECLARE_METATYPE(tz::Sicherungsergebnis)
