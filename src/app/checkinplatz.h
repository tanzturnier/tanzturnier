// Check-in-Platz (2026-12-28): das Programm, reduziert auf den Check-in einer
// Veranstaltung im Netz (`tanzturnier --checkin`, Verknüpfung „Tanzturnier
// Check-in“, Menü „Netzwerk“). Kein eigenes Programm: Dieser Rechner ist ein
// gewöhnlicher Arbeitsplatz, das Hauptfenster bleibt verborgen und liefert
// Netz, Druck und Updates. Eine Veranstaltung auf diesem Rechner öffnet er nie.
//
// Ablauf: im Netz suchen, bei genau einer Veranstaltung von selbst verbinden,
// sonst wählen lassen. Reißt die Verbindung ab, bleibt die Liste sichtbar, und
// der Check-in wartet (checkin.h, setzeVerbunden).
#pragma once

#include <QElapsedTimer>
#include <QPointer>
#include <QWidget>

class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

namespace tz {

class CheckinFenster;
class Hauptfenster;

class CheckinPlatz : public QWidget {
    Q_OBJECT
public:
    // So lange muss eine einzelne Veranstaltung allein zu sehen sein, bevor sich
    // der Platz von selbst verbindet: Eine zweite könnte sich noch melden.
    static constexpr int kAlleinMs = 3000;

    explicit CheckinPlatz(Hauptfenster &haupt);
    ~CheckinPlatz() override;
    // Aus dem laufenden Programm: verbirgt das Hauptfenster, bis der Platz geschlossen wird.
    static CheckinPlatz *uebernehme(Hauptfenster &haupt);

    // Trennen und wieder wählen lassen; verbindet sich danach nicht von selbst.
    void waehleNeu();
    void pruefe(); // Takt: Suche, Verbindung und Anzeige

    CheckinFenster *checkin() const { return m_checkin; }
    QListWidget *liste() const { return m_liste; }
    QPushButton *verbindenKnopf() const { return m_verbinden; }
    QLabel *hinweis() const { return m_hinweis; }
    QLabel *stand() const { return m_stand; }

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    void zeigeZustand(bool teilnahme, bool verbunden);
    void verbindeVonSelbst();
    void fuelleListe();
    void verbindeGewaehlt();
    void verlasseVeranstaltung();
    bool darfTrennen(bool beenden); // fragt nach, solange ein Check-in unterwegs ist

    Hauptfenster &m_haupt;
    QPointer<CheckinFenster> m_checkin;
    QStackedWidget *m_stapel;
    QWidget *m_seiteCheckin;
    QVBoxLayout *m_platz;
    QLabel *m_name;
    QLabel *m_punkt;
    QLabel *m_stand;
    QPushButton *m_andere;
    QListWidget *m_liste;
    QLabel *m_hinweis;
    QPushButton *m_verbinden;
    QPushButton *m_adresse;
    QElapsedTimer m_verbindetSeit;
    QElapsedTimer m_alleinSeit;
    QString m_allein;       // Schlüssel der einzigen gefundenen Veranstaltung
    bool m_vonSelbst = true;
    bool m_zurueck = false; // beim Schließen das Hauptfenster wieder zeigen
};

} // namespace tz
