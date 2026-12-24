// Seite „Übersicht“: Vorbereitung (Umfang, was fehlt noch) oder Turniertag
// (Fortschritt, laufende und nächste Turniere). Zahlen: kern/uebersicht.h.
#pragma once

#include "seiten.h"

#include "kern/uebersicht.h"

#include <QDateTime>

class QScrollArea;
class QTimer;

namespace tz {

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
    bool zeigtTurniertag() const { return m_turniertag; }

signals:
    void seiteGewuenscht(int art);        // Seitenart
    void turnierGewuenscht(int turnier);

private:
    void baue();
    QWidget *baueVorbereitung(const Uebersicht &u);
    QWidget *baueTurniertag(const Uebersicht &u);
    QString flaechenName(int id) const;
    QDateTime jetzt() const { return m_jetzt.isValid() ? m_jetzt : QDateTime::currentDateTime(); }

    QLabel *m_kopf = nullptr;
    QLabel *m_unterzeile = nullptr;
    QScrollArea *m_rollen = nullptr;
    QTimer *m_takt = nullptr;
    Uebersichtsfilter m_filter;
    QString m_filterText;
    QDateTime m_jetzt;
    bool m_turniertag = false;
};

} // namespace tz
