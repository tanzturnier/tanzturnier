// Eine Zeile im Steuerfenster für einen Signalweg mit Transparenz: NDI, OMT, SDI
// (DeckLink und UltraStudio) oder Key und Fill auf zwei Bildschirmen. Jede Zeile
// startet und endet für sich. Fällt ein laufender Weg aus (UltraStudio
// abgezogen), versucht sie es weiter, bis der Bediener beendet.
#pragma once

#include "videosignal.h"

#include <QWidget>

#include <memory>

class QComboBox;
class QLabel;
class QLayout;
class QLineEdit;
class QPushButton;
class QSettings;
class QTimer;

namespace tz {

class VideoSignalzeile : public QWidget {
    Q_OBJECT
public:
    enum class Art { Ndi, Omt, Sdi, Schirme, Browser };
    explicit VideoSignalzeile(Art art, QWidget *eltern = nullptr);
    ~VideoSignalzeile() override;

    // Eingeschaltet, auch während einer Unterbrechung.
    bool aktiv() const { return m_soll; }
    void zeige(const Videoszene &s, const Videogestaltung &g);
    void setzeTestbild(bool an);
    void beende();
    // Wie der Knopf „Starten“; false mit Grund, wenn der Weg nicht bereit ist.
    bool schalteEin(QString *grund);
    Art art() const { return m_art; }
    // Geht das Bild mit Alphakanal hinaus? Sonst liegt es auf dem Hintergrund der Gestaltung.
    bool mitAlpha() const;
    // Meldet der Bildmischer, dass er dieses Signal gerade sendet?
    bool rotlicht() const { return m_signal && m_signal->stand().aufSendung == 1; }
    // Geräte und Bildschirme neu suchen (nur, solange der Weg aus ist).
    void sucheGeraete();
    // Störung für das Hinweisfeld; leer, wenn alles läuft.
    const QString &stoerung() const { return m_stoerung; }
    static QString titel(Art a);

signals:
    // Vor dem Einschalten; das Steuerfenster leert dann nötigenfalls die Sendung.
    void beginnt();
    // Bediener will beenden; das Steuerfenster fragt nach und ruft beende().
    void endeGewuenscht();
    void geaendert();

private:
    void baueQuelle(QLayout *l);
    void baueFormat(QLayout *l);
    void fuelle(const QSettings &s, QComboBox *box, const char *was, QString &grund);
    void starte();
    bool oeffne();
    void gefallen(const QString &grund);
    void zeigeStand();
    void bedienbar();
    QString testtext() const;
    bool imNetz() const; // Browserquelle: auch von anderen Rechnern
    void kopiereAdresse();

    const Art m_art;
    QLineEdit *m_name = nullptr;
    QComboBox *m_geraet = nullptr;
    QComboBox *m_zweiter = nullptr; // Schirme: Key
    QComboBox *m_reichweite = nullptr; // Browser: dieser Rechner oder Netz
    QComboBox *m_format = nullptr;
    QComboBox *m_inhalt = nullptr;
    QPushButton *m_knopf = nullptr;
    QLabel *m_text = nullptr;
    QTimer *m_takt = nullptr;
    std::unique_ptr<Videosignal> m_signal;
    Videoszene m_szene;
    Videogestaltung m_gestaltung;
    bool m_testbild = false;
    bool m_soll = false;
    bool m_lief = false; // seit dem Einschalten schon einmal gelaufen
    int m_warten = 0;    // Sekunden bis zum nächsten Versuch
    QString m_stoerung;
};

// Bildschirm wiederfinden, auch wenn er zwischendurch weg war.
QString schirmKennung(const QScreen *s);
QScreen *schirmMitKennung(const QString &kennung);
// „Bildschirm 2 (DELL …, 3840×2160, 50 Hz)“ in echten Bildpunkten.
QString schirmText(const QScreen *s, int nummer);

} // namespace tz
