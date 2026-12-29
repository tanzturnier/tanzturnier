// Offizielle eines Turniers an die WDSF: vergleicht das Turnier mit dem, was die
// WDSF zum Wettbewerb schon führt (reine Funktion, sendet nichts), und meldet auf
// ausdrücklichen Aufruf die fehlenden, einen nach dem anderen
// (docs/schnittstelle-wdsf.md Abschnitt 7, „Offizielle hochladen“).
//
// Gegenrichtung zum Offiziellen-Teil von uebernimmWdsfWettbewerb. Es wird nur
// ergänzt: Einträge der WDSF werden weder geändert noch gelöscht.
#pragma once

#include "kern/modell.h"
#include "wdsfclient.h"

#include <QObject>

namespace tz {

struct WdsfOffiziellenplan {
    struct Schritt {
        WdsfNeuerOffizieller eintrag;
        int wertungsrichterId = 0, funktionaerId = 0; // eins von beiden
        QString zeile; // lesbar, z. B. „A Anna Acht (Adjudicator, MIN 10090001)“
    };
    int wettbewerb = 0;
    QList<Schritt> schritte;   // fehlen bei der WDSF
    QStringList vorhanden;     // stehen dort schon
    QStringList nichtGesendet; // Person und Grund, z. B. ohne MIN
    QStringList hindernisse;   // damit wird nichts gesendet
    QStringList hinweise;
    // Kennungen derer, die bei der WDSF schon stehen; für uebernimmWdsfKennungen.
    std::vector<WdsfOffizielleneintrag> kennungen;
    bool moeglich() const { return hindernisse.isEmpty() && !schritte.isEmpty(); }
};

// `w` und `gemeldet` sind der eben abgerufene Stand der WDSF (WdsfClient::wettbewerb,
// offizielleGanz). Gemeldet werden Wertungsgericht samt Ersatz (Adjudicator mit
// Buchstabe), Chairperson, Protokoll (Scrutiny) und Musik (DJ). `heute`: Bei geheimer
// Nominierung zeigt die WDSF die Offiziellen erst einen Tag vorher.
WdsfOffiziellenplan planeWdsfOffizielle(const Veranstaltung &v, const Turnier &t, const WdsfWettbewerb &w,
                                        const QList<WdsfOffizieller> &gemeldet, const QDate &heute);

// Hält die Kennungen am Turnier fest; das Hochladen der Ergebnisse braucht sie.
// Die eines anderen Wettbewerbs verfallen, wie bei uebernimmWdsfWettbewerb.
void uebernimmWdsfKennungen(Turnier &t, int wettbewerb, const std::vector<WdsfOffizielleneintrag> &kennungen);

// Ergebnis eines Laufs.
struct WdsfOffiziellenergebnis {
    int gesendet = 0;   // von der WDSF angenommen
    int offen = 0;      // nicht mehr versucht
    QStringList fehler; // eine Zeile je abgelehntem Eintrag
    QString abbruch;    // Grund, wenn der Lauf vorzeitig endete
    std::vector<WdsfOffizielleneintrag> kennungen; // der angenommenen
    bool ganz() const { return fehler.isEmpty() && offen == 0; }
};

// Meldet die Schritte eines Plans. Der Client muss das Schreiben erlaubt bekommen
// haben. Melden lässt sich nicht gefahrlos wiederholen: Vor einem neuen Lauf gehört
// der Stand der WDSF neu abgerufen und neu geplant.
class WdsfOffiziellenmelder : public QObject {
    Q_OBJECT
public:
    explicit WdsfOffiziellenmelder(WdsfClient &client, QObject *eltern = nullptr);

    void starte(const WdsfOffiziellenplan &plan); // sendet nichts, wenn der Plan nicht möglich ist
    void abbrechen(); // nach der laufenden Anfrage ist Schluss, dann kommt `fertig`
    bool laeuft() const { return m_laeuft; }

signals:
    void fortschritt(int erledigt, int gesamt);
    void fertig(const tz::WdsfOffiziellenergebnis &ergebnis);

private:
    void naechster();
    void beende(const QString &abbruch);

    WdsfClient &m_client;
    WdsfOffiziellenplan m_plan;
    WdsfOffiziellenergebnis m_ergebnis;
    qsizetype m_stelle = 0;
    bool m_laeuft = false, m_stopp = false;
};

} // namespace tz
