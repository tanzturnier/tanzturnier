// Zeitplan eines Tages für die Anzeige, ohne Oberfläche: Namen, angezeigte Zeiten und Verspätung.
// Grundlage von Tabelle, Zeitachse, Vorrat und Hinweisen der Seite „Zeitplan“ (zeitplanseite.h).
#pragma once

#include "kern/modell.h"
#include "kern/zeitplan.h"

#include <QCoreApplication>
#include <QDate>
#include <QList>
#include <QString>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace tz {

// Anzeigenamen, die die Oberfläche bildet (anzeigeTitel, paarName).
struct Plannamen {
    std::function<QString(const Turnier &, int index)> turnier;
    std::function<QString(const Starter &)> paar;
};

// Ein Eintrag der Liste „Hinweise“ oder, ohne Text, ein Kennzeichen an einem Block.
struct Planhinweis {
    enum Art { Vorschlag, Weich, Hart };
    QString text;
    int positionId = 0;
    QString knopf;                                  // leer: nichts zu tun
    std::function<bool(Veranstaltung &)> vorschlag; // Handlung zum Knopf
    int art = Vorschlag;
};

QString planuhr(const std::string &iso); // "2026-12-19T09:30:00" → "09:30"
// Sekunden ab Mitternacht des Tages; über Mitternacht hinaus größer als 24 h.
int sekundenAmTag(const std::string &iso, const QDate &tag);
QString minutenText(int sekunden); // aufgerundet
inline bool istRundenblock(const Zeitplanposition &p) { return p.art == Positionsart::Runde || p.art == Positionsart::Tanz; }

// Tage der Veranstaltung, der Turniere und des Plans, aufsteigend
QList<QDate> plantage(const Veranstaltung &v);

template <typename V>
auto *findeTurnierMitId(V &v, int id)
{
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    return it == v.turniere.end() ? nullptr : &*it;
}

// Verweist auf die Veranstaltung, die Rechnung und die Prognose: nur für einen Durchgang bilden, nicht aufheben.
class Zeitplantexte {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    Zeitplantexte(const Veranstaltung &v, const Zeitplanrechnung &rechnung, const Zeitplanprognose *prognose, QString tag, Plannamen namen);

    const Veranstaltung &veranstaltung() const { return m_v; }
    const Zeitplanrechnung &rechnung() const { return m_rechnung; }
    const Zeitplanprognose *prognose() const { return m_prognose; }
    const QString &tag() const { return m_tag; } // ISO 8601, leer = keiner
    const Plannamen &namen() const { return m_namen; }

    QList<int> flaechen() const;                      // Spalten des Tages
    const Zeitplantag *plan(int flaecheId) const;     // nullptr: an dem Tag nichts auf der Fläche
    const Prognosezeit *lauf(int positionId) const { return m_prognose ? m_prognose->zeit(positionId) : nullptr; }
    // Angezeigte Zeiten: Prognose bzw. Ist-Zeiten, sonst der Plan.
    std::pair<std::string, std::string> zeiten(int positionId) const;

    QString flaechenName(int id) const;
    QString turnierName(int id) const;
    QString positionsName(const Zeitplanposition &p, const Planzeit *z) const; // ohne Turnier
    QString nennung(int positionId) const;                                     // mit Turnier
    QString verstossText(const Planverstoss &x) const;

    const Flaechenverspaetung *verspaetung(int flaecheId) const; // nullptr = unbekannt
    QString verspaetungText(int flaecheId) const;                // "12 min hinter dem Plan", leer = unbekannt
    bool istVerspaetet(int flaecheId) const;

private:
    QString rundeMitArtikel(int turnierId, const std::string &runde, bool dativ) const;

    const Veranstaltung &m_v;
    const Zeitplanrechnung &m_rechnung;
    const Zeitplanprognose *m_prognose;
    QString m_tag;
    Plannamen m_namen;
};

} // namespace tz
