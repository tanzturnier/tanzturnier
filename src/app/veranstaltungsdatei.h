// Datei der geöffneten Veranstaltung: Pfad, Sperre gegen andere Rechner, zuletzt gelesener
// oder geschriebener Stand, entprelltes Speichern und alles, was dabei zu melden ist.
#pragma once

#include "daten/dateisperre.h"
#include "fensterzugang.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>

#include <functional>
#include <memory>

class QLabel;
class QMessageBox;
class QTimer;

namespace tz {

class Veranstaltungsdatei final : public QObject {
    Q_OBJECT
public:
    explicit Veranstaltungsdatei(const Fensterzugang &fenster);

    const QString &pfad() const { return m_pfad; } // leer = noch nie gespeichert
    bool geaendert() const { return m_geaendert; }
    void setzeGeaendert(bool an) { m_geaendert = an; }
    QLabel *anzeige() const { return m_anzeige; } // für die Statuszeile
    void zeigeHinweis(const QString &text);

    void vermerkeAenderung(); // speichert kurz danach
    bool taktLaeuft() const;
    void automatischSpeichern();
    bool speichereJetzt(QString *fehler = nullptr); // nur mit Pfad
    bool speichern();                               // Menü „Speichern“, mit Meldung
    QString speicherfehler() const;                 // letzter Versuch gescheitert: warum; sonst leer
    // Ein anderer hat die Datei geändert: seinen Stand als Sicherung ablegen und überschreiben.
    bool ueberschreibeFremdes(QString *fehler = nullptr);
    QString hindernis();       // warum die Datei gerade nicht ersetzt werden darf, sonst leer

    bool istOffen(const QString &pfad) const;
    // Sperrt die Datei gegen andere Rechner, auf Wunsch trotz fremder Sperre.
    bool sperre(const QString &pfad, std::unique_ptr<Dateisperre> &neue, QString *fehler);
    void setzeSperrfrage(std::function<bool(const QString &, const QString &)> f) { m_sperrfrage = std::move(f); } // Selbsttest
    void uebernimm(const QString &pfad, std::unique_ptr<Dateisperre> neue, const Dateistand &stand); // geöffnet; ohne Sperre: dieselbe Datei
    void zeigeGeoeffnet(bool geaendert);
    // „Speichern unter“: Sperre fürs Ziel, auch wenn es die offene Datei ist; danach umziehen.
    bool sperreZiel(const QString &pfad, std::unique_ptr<Dateisperre> &neue, QString *fehler);
    void zieheUm(const QString &pfad, std::unique_ptr<Dateisperre> neue);
    void liesStandNeu(); // Sicherung wiederhergestellt: Datei ist schon geschrieben

    bool darfSchliessen();
    bool schliesse(); // speichert und löst die Datei vom Fenster
    void verwirf();   // löst sie, ohne zu speichern

signals:
    void standGewechselt(); // Pfad oder „geändert“
    void speichernUnterGewuenscht();

private:
    void loese(); // Pfad samt Sperre und Stand vergessen
    bool frageVerwerfen();
    void zeigeNichtGespeichert(const QString &meldung);
    void meldeFremdeAenderung(const QString &meldung);
    void meldeSpeicherfehler(const QString &meldung);

    Fensterzugang m_f;
    QLabel *m_anzeige;
    QTimer *m_takt;
    QElapsedTimer m_offenSeit; // erste noch nicht gespeicherte Änderung
    QString m_pfad;
    std::unique_ptr<Dateisperre> m_sperre; // solange die Datei geöffnet ist
    Dateistand m_dateistand;               // zuletzt gelesen oder geschrieben
    std::function<bool(const QString &, const QString &)> m_sperrfrage;
    QPointer<QMessageBox> m_fremdBox;
    bool m_fremdGemeldet = false;
    bool m_fehlerGemeldet = false;
    bool m_geaendert = false;
};

} // namespace tz
