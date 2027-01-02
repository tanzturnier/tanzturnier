// Check-in und Startgeld am Hauptfenster: das Check-in-Fenster, sein Tag und die
// Buchungen aus Fenster, Arbeitsplätzen und Self-Service-Terminal.
#pragma once

#include "checkin.h"
#include "fensterzugang.h"

#include <QDate>
#include <QObject>
#include <QPointer>

#include <optional>

namespace tz {

class Checkinbetrieb final : public QObject {
public:
    struct Wege {
        std::function<QString()> nurAnsichtText;
        std::function<QString()> gefilterterTag; // Tagesfilter der Turnierliste, leer = alle Tage
        std::function<void()> startlisteNeu;
        std::function<void()> nachgetragen; // am Arbeitsplatz steht eine Buchung im eigenen Stand
    };
    Checkinbetrieb(const Fensterzugang &fenster, Wege wege);

    CheckinFenster *fenster() const { return m_dialog; }
    CheckinFenster *oeffne(int turnier, const QString &tag = {}); // tag: ISO, leer = alle Tage
    void oeffneHeute();
    CheckinFenster *bettEin(QWidget *eltern);
    void schliesse();
    void aktualisiere();
    void zieheTagNach();
    void setzeHeute(const QDate &tag) { m_heute = tag; }

    bool bucheStartgeld(const Zahlung &z, QString *fehler);
    bool buche(const Checkinbuchung &b, QString *fehler);
    void trageNach(int turnierId, const Checkinbuchung &b);

private:
    void baue(QWidget *eltern);
    QString tagHeute() const;
    QString bucheVomTerminal(const Checkinbuchung &b);

    Fensterzugang m_f;
    Wege m_wege;
    QPointer<CheckinFenster> m_dialog;
    std::optional<QString> m_tag; // zuletzt selbst eingestellt, nur eingebettet
    QDate m_heute;
};

} // namespace tz
