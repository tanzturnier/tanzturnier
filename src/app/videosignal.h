// Bildgeber: erzeugt die Einblendungen als Videosignal mit festem Bildtakt und
// Alphakanal und gibt sie an eine Senke (NDI, OMT, DeckLink). Eigener Programmfaden:
// Was im Turnierbüro geschieht, hält die Bewegung nicht an (ADR-25).
//
// Gezeichnet wird mit demselben Code wie im Ausgabefenster. Die Bilder kennen nur
// ganz deckend und ganz durchsichtig (schwarz); deshalb ist gleich, ob ein
// Empfänger vormultipliziertes Alpha erwartet oder nicht.
#pragma once

#include "videoausgabe.h"

#include <QImage>
#include <QList>
#include <QMutex>
#include <QString>
#include <QThread>
#include <QStringList>

#include <atomic>
#include <chrono>
#include <utility>
#include <functional>
#include <memory>

class QScreen;

namespace tz {

struct Videoformat {
    QString name;          // "2160p50"
    int breite = 1920;
    int hoehe = 1080;
    int zaehler = 50;      // Vollbilder je Sekunde = zaehler / nenner
    int nenner = 1;
    bool halbbilder = false; // zwei Zeitpunkte je Bild, oberes Halbbild zuerst
    double bilderJeSekunde() const { return static_cast<double>(zaehler) / nenner; }
    double dauerMs() const { return 1000.0 * nenner / zaehler; }
    bool operator==(const Videoformat &) const = default;
};
// 1080 und 2160 mit 25, 50, 59,94 und 60 Bildern, dazu 1080i50 und 1080i59,94.
const QList<Videoformat> &videoformate();
Videoformat videoformat(const QString &name); // unbekannt: 1080p50

// Wohin die Bilder gehen. Alle Funktionen außer stand() laufen im Faden des Bildgebers.
class Videosenke {
public:
    virtual ~Videosenke() = default;
    virtual bool oeffne(const Videoformat &f, QString *fehler);
    // Wartet, bis Bild `nr` gebraucht wird; liefert dessen Nummer. Größer als
    // `nr`, wenn dazwischen Bilder ausgefallen sind.
    virtual qint64 warte(qint64 nr);
    // `bild`: ARGB32_Premultiplied in der Größe des Formats; bleibt bis zum
    // übernächsten Aufruf unverändert.
    virtual bool sende(const QImage &bild, qint64 nr, QString *fehler) = 0;
    virtual void schliesse() {}
    // Auskunft für das Steuerfenster, z. B. „2 Empfänger“ oder „Haustakt gekoppelt“.
    virtual QString stand() const { return {}; }
    // Kommt der Weg mit einem vollflächigen Video mit? Sonst bleibt darauf das Hintergrundbild stehen.
    virtual bool kannVideo() const { return true; }
    // Zeigt der Bildmischer dieses Signal gerade in der Sendung (Rotlicht)? -1 = unbekannt.
    virtual int aufSendung() const { return -1; }

    // Größte Verspätung gegenüber dem Solltakt seit dem letzten Aufruf (nur Takt nach der Rechneruhr).
    double holeAbweichungMs() { return std::exchange(m_abweichungMs, 0.0); }

protected:
    double m_abweichungMs = 0;
    Videoformat m_format;
    std::chrono::steady_clock::time_point m_beginn;
};

class Videosignal : public QThread {
    Q_OBJECT
public:
    // `durchsichtig`: mit Alphakanal; sonst mit dem Hintergrund der Gestaltung.
    Videosignal(std::unique_ptr<Videosenke> senke, const Videoformat &f, bool durchsichtig, QObject *eltern = nullptr);
    ~Videosignal() override; // hält an und wartet

    void zeige(const Videoszene &s, const Videogestaltung &g);
    void setzeTestbild(bool an, const QString &text);
    void halteAn();

    struct Stand {
        qint64 bilder = 0;
        qint64 ausgefallen = 0;
        double zeichnenMs = 0;    // Mittel der gezeichneten Bilder
        double zeichnenMaxMs = 0;
        double abweichungMs = 0; // größte Abweichung vom Solltakt der letzten Sekunden
        QString senke;
        int aufSendung = -1;
    };
    Stand stand() const;
    const Videoformat &format() const { return m_format; }

signals:
    void begonnen();
    void gefallen(const QString &grund); // Senke lässt sich nicht öffnen oder ist ausgefallen

protected:
    void run() override;

private:
    struct Bildlauf;
    bool uebernimm(Bildlauf &l, qint64 ausgefallen, double jetzt);
    static bool neueUhrzeit(Bildlauf &l);
    void zeichne(Bildlauf &l, qint64 faellig, double jetzt);

    std::unique_ptr<Videosenke> m_senke;
    const Videoformat m_format;
    const bool m_durchsichtig;
    std::atomic_bool m_halt = false;

    mutable QMutex m_sperre;
    Videoszene m_szene;        // unter m_sperre: was als Nächstes gelten soll
    Videogestaltung m_gestaltung;
    bool m_neu = true;
    bool m_testbild = false;
    QString m_testtext;
    Stand m_stand;
};

// Zeichnet ein Bild auf mehreren Prozessorkernen; `bild` in ARGB32_Premultiplied
// oder RGB32. `male` bekommt die ganze Fläche und zeichnet nur, was in den Streifen fällt.
void zeichneInStreifen(QImage &bild, const std::function<void(QPainter &, const QRect &)> &male);

// Gibt es halbdurchsichtige Bildpunkte? Nur dann unterscheiden sich vormultipliziertes und einfaches Alpha.
bool hatTeilalpha(const QImage &bild);

// --- NDI (videondi.cpp) -------------------------------------------------------
// Die Laufzeit „NDI Runtime“ wird nicht mitgeliefert, sondern beim Start gesucht.
bool ndiVorhanden(QString *grund = nullptr);
std::unique_ptr<Videosenke> ndiSenke(const QString &name);

// --- OMT, Open Media Transport (videoomt.cpp) ------------------------------------
// Freies Gegenstück zu NDI. libomt und libvmx (MIT) liegen den Paketen bei und werden zur Laufzeit gesucht:
// neben dem Programm, im Datenordner unter „omt“ (nicht Linux), bei den Systembibliotheken.
bool omtVorhanden(QString *grund = nullptr);
// Empfängt zur Probe, was dieser Rechner auf dem ersten OMT-Port (6400) sendet.
class OmtRueckweg {
public:
    OmtRueckweg();
    ~OmtRueckweg();
    Q_DISABLE_COPY_MOVE(OmtRueckweg)
    bool hole(QRgb *mitte); // Bildmitte, wenn ein neues Bild da ist

private:
    void *m_empfaenger = nullptr;
};
// Ohne `durchsichtig` geht das Bild ohne Alphakanal hinaus, das spart Bandbreite.
std::unique_ptr<Videosenke> omtSenke(const QString &name, bool durchsichtig);

// --- DeckLink (videodecklink.cpp) ----------------------------------------------
struct Decklinkgeraet {
    QString name;
    bool keyFill = false; // kann Key und Fill getrennt ausgeben (externer Keyer)
};
// Karten mit Ausgang; leer ohne Treiber, dann sagt `grund`, warum.
QList<Decklinkgeraet> decklinkGeraete(QString *grund = nullptr);
// `keyFill`: Fill auf dem ersten, Key auf dem zweiten SDI-Ausgang.
std::unique_ptr<Videosenke> decklinkSenke(int geraet, bool keyFill);

// --- Key und Fill auf zwei Bildschirmausgängen (videosignal.cpp) -----------------
// Beide Fenster im Vollbild, aus demselben Bild, im selben Durchlauf gezeichnet.
// Zwei Bildschirmausgänge laufen trotzdem nicht bildgenau miteinander; dafür
// gibt es SDI. Nur in der Oberfläche aufrufen.
std::unique_ptr<Videosenke> schirmSenke(QScreen *fill, QScreen *key);
// Matte: Weiß, wo die Grafik deckt, sonst Schwarz.
QImage keybild(const QImage &bild);

// Prüft Bildgeber und, soweit vorhanden, NDI, OMT und DeckLink. Für `--video-signale`.
// `nur`: "bild", "takt", "video", "ndi", "omt", "browser" oder "sdi"; leer = alles.
QStringList pruefeVideosignale(int *fehler, const QString &nur = {});

} // namespace tz
