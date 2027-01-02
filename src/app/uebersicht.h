// Seite „Übersicht“: Vorbereitung (Umfang, was fehlt noch) oder Turniertag
// (Fortschritt, laufende und nächste Turniere). Zahlen: kern/uebersicht.h.
#pragma once

#include "seiten.h"

#include "kern/uebersicht.h"

#include <QDateTime>

#include <functional>

class QScrollArea;
class QTimer;

namespace tz {

class Kopfband;

// Kalendertag, zu dem eine Uhrzeit im Turnierbetrieb gehört: Bis 5 Uhr früh
// zählt der Vorabend, sonst verschwände um Mitternacht das letzte Turnier.
inline QDate turnierdatum(const QDateTime &zeit = QDateTime::currentDateTime()) { return zeit.date().addDays(zeit.time().hour() < 5 ? -1 : 0); }

class UebersichtSeite : public Seite {
    Q_OBJECT
public:
    explicit UebersichtSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    // Modell geändert: gesammelt neu zeichnen, nur wenn sichtbar.
    void nachziehen();
    // Filter der Seitenleiste gilt auch hier.
    void setzeFilter(const Uebersichtsfilter &f, const QString &text);
    // Feste Uhrzeit für Bilder und Selbsttest; ungültig = Systemuhr.
    void setzeJetzt(const QDateTime &jetzt) { m_jetzt = jetzt; }
    // Arbeitsplatz: meldet, ob der Hauptrechner erreichbar ist; ohne Verbindung
    // nennt die Seite den Zeitpunkt des letzten Stands. Leer = kein Arbeitsplatz.
    void setzeVerbunden(std::function<bool()> verbunden);
    bool zeigtTurniertag() const { return m_turniertag; }

signals:
    void seiteGewuenscht(int art);        // Seitenart
    void turnierGewuenscht(int turnier);
    void wertungsrichterGewuenscht(int turnier); // Zuteilung dieses Turniers
    void checkinGewuenscht(const QString &tag);
    void startgeldGewuenscht();
    void pruefungGewuenscht(); // „Veranstaltung prüfen“
    void minuteVergangen();

private:
    void baue();
    struct Teile; // Vorbereitung und Turniertag
    QString kopfzeile(const Uebersichtsfilter &filter, const std::string &aktuell) const;
    void zeigeBand(const Uebersicht &u, const QString &zeit);
    QWidget *fortschrittszahl(const Uebersicht &u) const;
    QWidget *verspaetungszahl(const Uebersicht &u) const;
    QString flaechenName(int id) const;
    // Klick mit Turnier-ID: Der Index kann sich bis zum Klick verschieben.
    std::function<void()> beiKlick(int turnier, void (UebersichtSeite::*signal)(int));
    void merkeVerbindung();
    QDateTime jetzt() const { return m_jetzt.isValid() ? m_jetzt : QDateTime::currentDateTime(); }

    Kopfband *m_band = nullptr;
    QWidget *m_bandinhalt = nullptr;
    QScrollArea *m_rollen = nullptr;
    QTimer *m_takt = nullptr;
    Uebersichtsfilter m_filter;
    QString m_filterText;
    QDateTime m_jetzt;
    bool m_turniertag = false;
    std::function<bool()> m_verbunden;
    QDateTime m_letzteVerbindung;
    std::string m_tag;   // gezeigter Tag (Turniertag)
    int m_reste = 0;     // nicht abgeschlossene Turniere früherer Tage
};

} // namespace tz
