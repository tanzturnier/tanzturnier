// Beispielveranstaltungen für die HeatDraw-Tests; alle Namen und Nummern erfunden.
#pragma once

#include "heatdraw/heatdrawdokumente.h"
#include "heatdraw/heatdrawschema.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/zeitplan.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace tz::beispiel {

inline const HeatdrawUmfeld kUmfeld{QStringLiteral("2027-03-13T10:10:00"), QStringLiteral("Europe/Berlin")};

inline Veranstaltung veranstaltung(int paare)
{
    Veranstaltung v;
    v.kennung = "tst-heatdraw";
    v.titel = "Winterpokal";
    v.datumVon = "2027-03-13";
    v.datumBis = "2027-03-14";
    v.turnierstaette.name = "Stadthalle";
    v.turnierstaette.anschrift = "Geheimweg 1";
    v.turnierstaette.ort = "Musterstadt";
    v.ausrichter.name = "TSC Beispiel";
    v.regelwerk.tso = "2027";
    v.flaechen.resize(1);
    v.flaechen[0].id = 1;
    v.flaechen[0].kuerzel = "A";
    v.flaechen[0].halle = "Großer Saal";
    for (int i = 1; i <= 3; ++i)
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Geheimrichter " + std::to_string(i), {}, ""});
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.turnierart = "Standard";
    t.datum = "2027-03-13";
    t.flaecheId = 1;
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = 100 + i; // nicht gleich der Startnummer
        s.partner = {"Paul" + std::to_string(i), "Probe", "DE10000" + std::to_string(i), "1000" + std::to_string(i)};
        s.partnerin = {"Paula" + std::to_string(i), "Muster", "DE20000" + std::to_string(i), ""};
        s.verein = {"TSC Beispiel", "TBW", "GER"};
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = i;
        t.meldungen.push_back(m);
    }
    v.turniere = {t};
    return v;
}

// Gericht mit Nummern, Leitung und Protokoll. Richter 2 hat keine Nummer, Funktionär 2 ist zugleich Richter 1.
inline void mitOffiziellen(Veranstaltung &v)
{
    v.heatdraw.offizielle = true;
    v.wertungsrichter[0].verbandsId = "DE90001";
    v.wertungsrichter[0].wdsfId = "90001";
    v.wertungsrichter[2].verbandsId = "DE90003";
    const auto funktionaer = [&](int id, const char *dtv) {
        Funktionaer f;
        f.id = id;
        f.name = "Geheimleitung";
        f.verbandsId = dtv;
        v.funktionaere.push_back(f);
    };
    funktionaer(1, "DE90011");
    funktionaer(2, "DE90001");
    funktionaer(3, "");
    v.turniere[0].rollen.turnierleiterId = 1;
    v.turniere[0].rollen.beisitzerIds = {3};
    v.turniere[0].rollen.protokollIds = {2};
}

inline Runde runde(Rundenart art, const std::vector<int> &nummern, int weiter)
{
    Runde r;
    r.art = art;
    r.startnummern = nummern;
    r.zuQualifizieren = weiter;
    r.wertungen.assign(2, std::vector<std::vector<int>>(nummern.size(), std::vector<int>(3, 0)));
    r.auslosung.gruppen = {{nummern}};
    return r;
}

using Kreuze = std::vector<std::vector<int>>;
inline void werte(Runde &r, const Kreuze &walzer, const Kreuze &tango)
{
    r.wertungen = {walzer, tango};
    r.erfassteZettel = {1, 2, 3};
}

inline Rundenausfall ausfall(int nr, Ausfallart art, int abTanz = 0)
{
    Rundenausfall a;
    a.startnummer = nr;
    a.art = art;
    a.abTanz = abTanz;
    a.begruendung = "Geheimgrund";
    return a;
}

// Vorrunde mit vier Siegern (1 bis 4); 5 und 6 teilen sich den Platz, 7 und 8 auch.
inline const Kreuze kVorrunde{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}};
// Endrunde zu viert, ohne Gleichstand: 1 vor 2 vor 3 vor 4.
inline const Kreuze kEndrunde{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}};

inline const QJsonObject *inhalt(const HeatdrawSatz &s, const QString &pfad)
{
    for (const HeatdrawDokument &d : s.dokumente)
        if (d.pfad == pfad)
            return &d.inhalt;
    return nullptr;
}

inline QStringList pfade(const HeatdrawSatz &s)
{
    QStringList l;
    for (const HeatdrawDokument &d : s.dokumente)
        l << d.pfad;
    return l;
}

// Alle Dokumente gegen das Schema; mit TZ_HEATDRAW_OPENAPI (components/schemas der Vorlage als JSON) auch gegen diese.
// Und nichts, was niemanden angeht.
inline QString fehler(const HeatdrawSatz &satz)
{
    static const QList<HeatdrawSchema> schemata = [] {
        QList<HeatdrawSchema> l{HeatdrawSchema()};
        QFile f(qEnvironmentVariable("TZ_HEATDRAW_OPENAPI"));
        if (f.open(QIODevice::ReadOnly))
            l << HeatdrawSchema(QJsonDocument::fromJson(f.readAll()).object());
        return l;
    }();
    static const char *const namen[] = {"Event", "Competition", "Round", "Result", "Schedule"};
    QString e;
    for (const HeatdrawDokument &d : satz.dokumente) {
        QJsonObject o = d.inhalt;
        o["version"] = 1;
        for (const HeatdrawSchema &s : schemata)
            if (const QString x = s.pruefe(o, QLatin1String(namen[static_cast<int>(d.art)])); !x.isEmpty())
                e += d.pfad + QStringLiteral(": ") + x + u'\n';
        const QByteArray json = QJsonDocument(o).toJson();
        for (const char *geheim : {"Geheim", "geburt", "birth", "Verletz", "null"})
            if (json.contains(geheim))
                e += d.pfad + QStringLiteral(" enthält ") + QLatin1String(geheim) + u'\n';
    }
    return e;
}

} // namespace tz::beispiel
