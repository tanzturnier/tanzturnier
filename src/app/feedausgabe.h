// Ergebnisdaten (src/feed) laufend in einen Ordner schreiben, ein Objekt je
// Zugang (öffentlich, Regie). Auslöser, Ruhezeit, Arbeits-Thread und Umgang mit
// Kopien wie beim TV-Grafik-Export (tvliveexport.h).
//
// Ordner und Schalter stehen je Veranstaltung auf diesem Rechner (QSettings).
// Der Zähler der Versionen liegt daneben als Datei im Datenordner des Programms
// und wird immer gespeichert, bevor die Dateien hinausgehen.
#pragma once

#include "feed/feedstand.h"

#include <QObject>
#include <QThreadPool>
#include <QTimer>

#include <map>
#include <optional>

namespace tz {

struct FeedEinstellung {
    bool an = false;
    QString ordner;
    bool einzelwertungen = true; // gilt für beide Zugänge
    bool xml = false;            // dazu XML-Nachrichten, gilt für beide Zugänge
};
FeedEinstellung ladeFeedEinstellung(const Veranstaltung &v, FeedZugang z);
// `datei`: geöffnete Veranstaltungsdatei, für die der Ordner gilt.
void speichereFeedEinstellung(const Veranstaltung &v, FeedZugang z, const FeedEinstellung &e, const QString &datei);

class FeedAusgabe : public QObject {
    Q_OBJECT
public:
    // `v` muss länger leben als dieses Objekt.
    FeedAusgabe(const Veranstaltung &v, FeedZugang zugang, QObject *eltern = nullptr);
    ~FeedAusgabe() override; // wartet auf einen angefangenen Schreibvorgang

    void setzeDatei(const QString &pfad) { m_datei = pfad; }
    // Kopie, deren Original noch da ist: schreibt nicht, bis der Ordner für sie neu gesetzt ist.
    bool andereDatei() const;

    bool ausloesen(); // sofort; false: aus oder Kopie
    void aenderung(); // nach kurzer Ruhe
    void vonVorn() { m_ziel.clear(); } // beim nächsten Mal alles schreiben, der Ordner kann geleert sein
    void schliesseAb(int ms = 5000);
    bool untaetig() const { return !m_laeuft && !m_nochmal && !m_takt.isActive(); }

    QDateTime zuletzt() const { return m_zuletzt; } // letzter gelungener Schreibvorgang
    QString fehler() const { return m_fehler; }     // leer = keiner
    void setzeRuhe(int ms) { m_takt.setInterval(ms); }                  // Tests
    void setzeZaehlerOrdner(const QString &o) { m_zaehlerOrdner = o; } // Tests

signals:
    void meldung(const QString &text, bool fehler);
    void geschrieben(const QStringList &dateien);
    void standGeaendert();

private:
    QString zaehlerDatei() const;
    bool sichereZaehler(QString *fehler);
    void fertig(int lauf, const std::map<QString, QByteArray> &stand, const FeedErgebnis &erg);
    QString name() const;

    const Veranstaltung &m_v;
    const FeedZugang m_zugang;
    QThreadPool m_pool; // ein Thread
    QTimer m_takt, m_neuversuch;
    int m_lauf = 0;
    QString m_datei, m_zaehlerOrdner;
    QString m_ziel;                        // Kennung und Ordner, für die m_stand gilt
    std::map<QString, QByteArray> m_stand; // zuletzt vollständig geschriebene Dateien, mit Index
    std::string m_zaehlerFuer;             // Kennung, zu der m_zaehler gehört
    std::optional<FeedStand> m_zaehler;
    QByteArray m_zaehlerGesichert;
    QDateTime m_zuletzt;
    QString m_fehler;
    bool m_laeuft = false, m_nochmal = false;
};

} // namespace tz
