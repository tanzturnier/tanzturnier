// Anzeige der Videoausgabe über die Grafikkarte (ADR-24). Gezeichnet wird immer
// vom Prozessor in ein QImage; hier geht das fertige Bild unverändert, Bildpunkt
// für Bildpunkt, an die Grafikkarte und wird im Takt des Bildschirms gezeigt.
// QRhi nimmt Metal (macOS), Direct3D 11 (Windows), sonst OpenGL.
//
// Umgebungsvariable TANZTURNIER_VIDEO_GPU, nur zum Prüfen:
//   software – auch Treiber zulassen, die alles auf dem Prozessor rechnen
//   aus      – so tun, als gäbe es keine Grafikkarte
#pragma once

#include <QImage>
#include <QString>
#include <QWindow>

#include <functional>
#include <memory>

namespace tz {

struct Gpukern; // QRhi und Pipeline, siehe videogpu.cpp

// Kindfenster, das die ganze Fläche der VideoAusgabe bedeckt.
class VideoGpuflaeche : public QWindow {
    Q_OBJECT
public:
    // Füllt das Bild (Format_RGB32, Größe in echten Bildpunkten) vollständig.
    using Maler = std::function<void(QImage &)>;

    // nullptr, wenn sich die Grafikkarte nicht nutzen lässt; `grund` sagt, warum.
    static VideoGpuflaeche *erzeuge(Maler maler, QObject *tastenziel, QString *grund);
    ~VideoGpuflaeche() override;

    // Zum nächsten Bildwechsel neu zeichnen.
    void fordereBild();
    // Wurde schon ein Bild gezeigt?
    bool zeigtBild() const { return m_gezeigt; }
    // Alle 250 ms rufen. `sichtbar`: das Ausgabefenster ist auf dem Schirm. Zeigt
    // auch ein stehendes Bild jede Sekunde neu, sonst fiele ein verlorener
    // Treiber erst bei der nächsten Einblendung auf.
    void pruefe(bool sichtbar);
    QString name() const; // Schnittstelle und Gerät
    // Nur für Proben: das nächste Bild scheitert wie bei verlorenem Gerät.
    void simuliereAusfall() { m_simuliert = true; }

signals:
    void bildGezeigt();
    void ausgefallen(const QString &grund); // höchstens einmal; danach zeigt die Fläche nichts mehr

protected:
    bool event(QEvent *e) override;
    void exposeEvent(QExposeEvent *e) override;

private:
    VideoGpuflaeche(std::unique_ptr<Gpukern> kern, Maler maler, QObject *tastenziel);
    void zeige();
    void versucheNochmal();
    void falleAus(const QString &grund);

    std::unique_ptr<Gpukern> m_kern;
    Maler m_maler;
    QObject *m_tastenziel;
    QImage m_bild;
    bool m_neu = true;       // m_bild ist veraltet
    bool m_wartet = false;   // Bild angefordert, noch nicht gezeigt
    bool m_gezeigt = false;
    bool m_ausgefallen = false;
    bool m_simuliert = false;
    int m_warteTakte = 0;    // pruefe()-Aufrufe ohne das angeforderte Bild
    int m_stehTakte = 0;     // pruefe()-Aufrufe seit dem letzten Bild
    int m_fehlversuche = 0;
};

// Derselbe Weg ohne Fenster: Bild an die Grafikkarte geben und zurücklesen.
// Für die Proben; nimmt auch Software-Treiber.
class VideoGpuprobe {
public:
    VideoGpuprobe();
    ~VideoGpuprobe();
    bool bereit() const;
    QString grund() const { return m_grund; } // wenn nicht bereit
    QString name() const;
    QImage zeige(const QImage &bild); // leer bei Fehler

private:
    QString m_grund; // vor m_kern: dessen Erzeugung schreibt hinein
    std::unique_ptr<Gpukern> m_kern;
};

} // namespace tz
