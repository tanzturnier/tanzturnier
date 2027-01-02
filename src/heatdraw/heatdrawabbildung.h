// Innenleben von heatdrawdokumente.h, geteilt von Turnieren (heatdrawdokumente.cpp) und Zeitplan
// (heatdrawzeitplan.cpp).
#pragma once

#include "feed/feed.h"
#include "heatdrawcodes.h"
#include "heatdrawdokumente.h"
#include "heatdrawoffizielle.h"
#include "kern/programm.h"
#include "kern/zeitplan.h"

#include <QSet>
#include <QTimeZone>

#include <map>
#include <optional>

namespace tz {

class HeatdrawAbbildung {
public:
    // `v`: öffentliche Fassung (kern/paarsperre.h); beide müssen länger leben als dieses Objekt.
    HeatdrawAbbildung(const Veranstaltung &v, const HeatdrawUmfeld &u, const std::vector<FeedDokument> &feed);

    std::vector<HeatdrawDokument> dokumente();

private:
    using Nummern = std::map<int, const Meldung *>; // Startnummer -> Meldung, nur Paare eines Turniers

    const FeedDokument *feed(const QString &name) const;
    QString flaeche(int id) const;              // leer: gibt es nicht
    QString zeit(const std::string &iso) const; // mit Abstand zu UTC, leer: keine

    HeatdrawDokument veranstaltung() const;
    void turnier(const Turnier &getanzt, const Turnier &eigenes);
    HeatdrawDokument startliste(const Turnier &getanzt, const Turnier &eigenes, const QString &titel) const;
    void runde(const Turnier &getanzt, const Turnier &eigenes, int ri, const Nummern &nummern, const QString &titel);
    void stichrunde(const Turnier &getanzt, const Turnier &eigenes, int index, const Nummern &nummern, const QString &titel);
    void ergebnis(const Turnier &getanzt, const Turnier &eigenes, const Nummern &nummern, const QString &titel);
    void lege(const Turnier &eigenes, const QString &rundenId, const QString &titel, const QJsonObject &inhalt);
    QJsonArray gruppen(const QJsonObject &feedrunde, const std::vector<HeatdrawTanz> &taenze, const Nummern &nummern, const QString &flaeche) const;
    std::optional<QJsonObject> laufend(const Turnier &t, int ri, const std::vector<HeatdrawTanz> &taenze) const;

    // Zeitplan
    struct Rundenbezug {
        bool eigene = true; // false: Die Runde steht fest, das Turnier hat darin keinen Starter
        QString runde;      // Kennung des Rundendokuments, sonst …
        QString code;       // … der voraussichtliche Code
        std::vector<HeatdrawTanz> taenze;
        int index = -1; // in Turnier::runden
    };
    Rundenbezug bezug(const Turnier &getanzt, const Turnier &eigenes, const std::string &kennung) const;
    std::optional<HeatdrawDokument> zeitplan() const;
    QJsonObject eintrag(const Programmpunkt &x, const Zeitplanposition &p, bool vorbei, bool prognose) const;
    void turnierpunkt(QJsonArray &l, const QJsonObject &vorlage, const Turnier &t, const Zeitplanposition &p) const;
    void tag(QJsonArray &l, const std::string &tag) const;

    const Veranstaltung &m_v;
    QString m_jetzt;
    QTimeZone m_zone;
    Zeitplanrechnung m_plan;
    HeatdrawOffizielle m_offizielle;
    std::map<QString, const FeedDokument *> m_feed;
    std::map<int, std::map<int, QString>> m_codes; // getanztes Turnier -> Rundenindex -> Code
    QSet<QString> m_runden;                        // gelegte Rundendokumente, „t7/r1“
    std::vector<HeatdrawDokument> m_l;
};

QString heatdrawTurnierId(int id); // „t7“

} // namespace tz
