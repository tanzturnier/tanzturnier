// Ablegen und Verschieben im Zeitplan, ohne Oberfläche: Was geht, was nicht, und was es nach sich
// zieht. Gerechnet wird auf einer Kopie der Veranstaltung, übernommen wird auf der Seite „Zeitplan“.
#pragma once

#include "zeitplantexte.h"

#include <QByteArray>
#include <QStringList>

#include <map>
#include <set>

namespace tz {

// Stelle im Plan des gezeigten Tags: vor `vorId`, 0 = ans Ende der Fläche.
struct Planstelle {
    int flaecheId = 0;
    int vorId = 0;
};

// Turniere, deren Saalmonitor mit in einen anderen Saal umziehen kann (R4-GV-2).
struct Saalwechsel {
    std::map<int, int> umzug; // neue Fläche je Turnier-ID
    QStringList namen;
    std::set<int> ziele;
    QString gesperrt; // Meldung zu einem Turnier, das gerade anderswo bearbeitet wird
};

QList<int> idsAusNutzlast(const QByteArray &nutzlast); // "p:3,4" → {3, 4}, sonst leer
QByteArray nutzlastAus(const QList<int> &ids);

// Nimmt Positionen und Tage aus dem Plan, deren Turnier oder Fläche es nicht mehr gibt.
void entferneVerwaistes(Veranstaltung &v);

// Plant das Turnier vor der Stelle ein und liefert die neuen Blöcke; ohne Wert bleibt der Plan, wie er war.
std::optional<QList<int>> planeTurnierVor(Veranstaltung &v, int turnierId, const std::string &tag, Planstelle wo);
// Alle Turniere mit Datum, die nicht abgeschlossen sind, nach Tag und Uhrzeit auf ihren Flächen; Zahl der eingeplanten.
int planeAlleTurniereEin(Veranstaltung &v);
// Ersetzt die Position mit derselben ID. false = gibt es nicht mehr.
bool ersetzePosition(Zeitplan &z, const Zeitplanposition &neu);

class Zeitplanablage {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    explicit Zeitplanablage(const Zeitplantexte &texte) : m_t(texte) {}

    // Veranstaltung nach dem Ablegen; ohne Wert steht der Grund in `grund`. Nutzlast siehe kZeitplanMime (zeitachse.h).
    std::optional<Veranstaltung> probe(const QByteArray &nutzlast, Planstelle wo, bool ganzesTurnier, QString *grund) const;
    QString hindernis(const QByteArray &nutzlast, Planstelle wo) const; // leer = Ablegen möglich
    // Wechselt eine Runde Fläche oder Tag, ohne dass ihr ganzes Turnier gewählt ist? Turnier-ID oder 0.
    int teilweiseGewaehlt(const QList<int> &ids, int flaecheId) const;

    // `bearbeitetVon`: Rechner, der das Turnier gerade bearbeitet, sonst leer.
    Saalwechsel saalwechsel(const Zeitplan &neu, const std::function<QString(int turnierId)> &bearbeitetVon) const;

    // Nächste Stelle in der Richtung (-1, 1), an der die Auswahl als Ganzes stehen kann, und ihre Nutzlast.
    struct Schritt {
        QByteArray nutzlast;
        Planstelle wo;
    };
    std::optional<Schritt> verschoben(const QList<int> &auswahl, int richtung) const;
    // Auf die Fläche daneben, zur gleichen Uhrzeit.
    std::optional<Schritt> aufNachbarflaeche(const QList<int> &auswahl, int richtung) const;
    // Hinter den zuletzt gewählten Block, sonst ans Ende der ersten Fläche.
    Planstelle hinter(const QList<int> &auswahl) const;

private:
    QString verschiebe(Veranstaltung &v, QList<int> ids, Planstelle wo, bool ganzesTurnier) const;
    QString planeEin(Veranstaltung &v, int turnierId, Planstelle wo) const;
    QString fuegeEin(Veranstaltung &v, const QList<QByteArray> &teile, Planstelle wo) const;
    QString dahinterFest() const;
    std::string tag() const { return m_t.tag().toStdString(); }

    const Zeitplantexte m_t;
};

} // namespace tz
