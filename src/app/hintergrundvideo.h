// Hintergrundvideo (ADR-39): spielt eine Datei ohne Ton in Endlosschleife ab und
// hält das neueste Bild bereit. Es ersetzt das vollflächige Hintergrundbild einer
// Vorlage (mitHintergrundvideo() in videovorlage.h).
//
// Zwei Teile, weil Fenster und Bildgeber in verschiedenen Programmfäden zeichnen:
// Videoquelle hält nur das Bild und reist mit der Gestaltung überallhin;
// Hintergrundvideo gehört dem Steuerfenster und spielt ab.
//
// Zum Abspielen dient Qt Multimedia: FFmpeg unter Linux und Windows, AVFoundation
// unter macOS. Ohne dieses Modul gebaut, meldet vorhanden() false.
#pragma once

#include <QImage>
#include <QMutex>
#include <QObject>
#include <QString>

#include <atomic>
#include <memory>

namespace tz {

// Neuestes Bild; alle Funktionen aus jedem Programmfaden.
class Videoquelle {
public:
    void lege(const QImage &bild); // Format_RGB32; leer = kein Bild, es gilt wieder das der Vorlage
    // Nummer des neuesten Bilds, 0 = noch keins. Legt es, falls gewünscht, in `bild`.
    quint64 nummer() const { return m_nummer; }
    quint64 hole(QImage *bild) const;

private:
    mutable QMutex m_sperre;
    QImage m_bild;
    std::atomic<quint64> m_nummer = 0;
};

class Hintergrundvideo : public QObject {
    Q_OBJECT
public:
    explicit Hintergrundvideo(const QString &pfad, QObject *eltern = nullptr);
    ~Hintergrundvideo() override;

    static bool vorhanden();
    const QString &pfad() const { return m_pfad; }
    const std::shared_ptr<Videoquelle> &quelle() const { return m_quelle; }
    // Warum nichts läuft; leer = in Ordnung oder noch beim Laden.
    const QString &fehler() const { return m_fehler; }

signals:
    void gefallen();

private:
    void falle(const QString &grund);

    const QString m_pfad;
    const std::shared_ptr<Videoquelle> m_quelle = std::make_shared<Videoquelle>();
    QString m_fehler;
};

} // namespace tz
