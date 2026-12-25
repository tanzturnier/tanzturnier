#include "wdsfjson.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeZone>

#include <cmath>
#include <utility>

namespace tz {

namespace {

using O = QJsonObject;

QString text(const QJsonValue &w)
{
    // Namen kommen aus fremder Hand in Listen und Ausdrucke: keine Steuerzeichen, keine Zeilenumbrüche.
    return w.isString() ? w.toString().simplified() : w.isDouble() ? QString::number(w.toDouble(), 'g', 15) : QString();
}
double kommazahl(const QJsonValue &w)
{
    const double d = w.isString() ? w.toString().toDouble() : w.toDouble();
    return std::isfinite(d) ? d : 0;
}
QStringList texte(const QJsonValue &w)
{
    QStringList l;
    for (const auto &e : w.toArray())
        if (const QString t = text(e); !t.isEmpty())
            l << t;
    return l;
}
QDateTime zeit(const QJsonValue &w)
{
    QDateTime d = QDateTime::fromString(w.toString(), Qt::ISODateWithMs);
    if (d.isValid() && d.timeSpec() == Qt::LocalTime)
        d.setTimeZone(QTimeZone::UTC); // die API schreibt GMT ohne Kennzeichen
    return d;
}

QJsonDocument dokument(const QByteArray &json, bool liste, bool *ok)
{
    const QJsonDocument d = QJsonDocument::fromJson(json);
    if (ok)
        *ok = liste ? d.isArray() : d.isObject();
    return d;
}
template <typename T, typename F>
QList<T> liste(const QByteArray &json, bool *ok, F lies)
{
    QList<T> l;
    const QJsonArray a = dokument(json, true, ok).array();
    l.reserve(a.size());
    for (const auto &e : a)
        if (e.isObject())
            l << lies(e.toObject());
    return l;
}

WdsfTeilnehmerart artAus(const QByteArray &medientyp)
{
    return medientyp.contains(".team") ? WdsfTeilnehmerart::Team
           : medientyp.contains(".single") ? WdsfTeilnehmerart::Einzel
                                           : WdsfTeilnehmerart::Paar;
}

WdsfWettbewerb wettbewerb(const O &o)
{
    WdsfWettbewerb w;
    w.id = wdsfZahl(o["id"]);
    w.name = text(o["name"]);
    w.disziplin = text(o["discipline"]);
    w.tanzform = text(o["danceform"]);
    w.altersgruppe = text(o["age"]);
    w.division = text(o["division"]);
    w.status = text(o["status"]);
    w.land = text(o["country"]);
    w.ort = text(o["location"]);
    w.art = text(o.contains(QLatin1String("competitionType")) ? o["competitionType"] : o["type"]);
    w.datum = wdsfDatum(o["date"]);
    w.koeffizient = kommazahl(o["coefficient"]);
    w.geaendert = zeit(o["lastmodifiedDate"]);
    w.veranstaltung = wdsfZahl(o["eventId"]);
    w.gruppe = wdsfZahl(o["groupId"]);
    return w;
}

WdsfGruppe gruppe(const O &o)
{
    WdsfGruppe g;
    g.id = wdsfZahl(o["id"]);
    g.ort = text(o["location"]);
    g.land = text(o["country"]);
    g.von = wdsfDatum(o["startDate"]);
    g.bis = wdsfDatum(o["endDate"]);
    for (const auto &e : o["competitions"].toArray())
        if (const int id = wdsfZahl(e.toObject()["id"]); id > 0)
            g.wettbewerbe << id;
    return g;
}

WdsfWertung wertung(const O &o)
{
    WdsfWertung w;
    w.art = text(o["kind"]);
    w.wertungsrichter = wdsfZahl(o["adjudicator"]);
    w.gesetzt = o["set"].toBool();
    if (w.art == QLatin1String("final"))
        w.platz = wdsfZahl(o["rank"]);
    else
        for (auto it = o.begin(); it != o.end(); ++it)
            if (it.key() != QLatin1String("adjudicator") && (it->isDouble() || (it->isString() && it.key() != QLatin1String("kind")))) {
                bool zahl = it->isDouble();
                const double d = zahl ? it->toDouble() : it->toString().toDouble(&zahl);
                if (zahl && std::isfinite(d))
                    w.komponenten.insert(it.key(), d);
            }
    return w;
}

WdsfTeilnehmer teilnehmer(const O &o, WdsfTeilnehmerart art)
{
    WdsfTeilnehmer t;
    t.art = art;
    t.id = wdsfZahl(o["id"]);
    t.startnummer = wdsfZahl(o["number"]);
    t.name = text(o["name"]);
    t.land = text(o["country"]);
    t.status = text(o["status"]);
    t.trainer = text(o["coach"]);
    t.nationaleReferenz = text(o["nationalreference"]);
    t.teamart = text(o["kind"]);
    t.paarId = text(o["coupleId"]);
    t.auftrittsname = text(o["performanceName"]);
    // Team im Einzelabruf: Name unter „team“, Kennung unter „teamId“ (Echtlauf 2026-12-24).
    if (t.name.isEmpty())
        t.name = text(o["team"]);
    // Solo: keine Paar-ID; erkannt wird die Person an ihrer MIN in „athletes“.
    if (t.paarId.isEmpty() && wdsfZahl(o["teamId"]) > 0)
        t.paarId = QString::number(wdsfZahl(o["teamId"]));
    t.wettbewerb = wdsfZahl(o["competitionId"]);
    t.basispunkte = kommazahl(o["basepoints"]);
    t.platz = wdsfZahl(o["rank"]);
    for (const auto &e : o["athletes"].toArray()) {
        const O a = e.toObject();
        t.athleten << WdsfAthlet{wdsfZahl(a["min"]), text(a["name"]), text(a["surname"]), text(a["country"]),
                                 wdsfZahl(a["yearOfBirth"]), text(a["email"])};
    }
    for (const auto &e : o["coaches"].toArray()) {
        const O c = e.toObject();
        t.trainerliste << WdsfTrainer{wdsfZahl(c["min"]), text(c["name"]), text(c["surname"]), text(c["discipline"]),
                                      c["blocked"].toBool()};
    }
    for (const auto &e : o["rounds"].toArray()) {
        const O r = e.toObject();
        WdsfRunde runde;
        runde.name = text(r["name"]);
        runde.maxAbweichung = kommazahl(r["maxDeviation"]);
        runde.weiter = wdsfZahl(r["recalls"]);
        runde.kreuzeVerlangt = wdsfZahl(r["marksRequested"]);
        for (const auto &f : r["dances"].toArray()) {
            const O d = f.toObject();
            WdsfTanz tanz;
            tanz.name = text(d["name"]);
            tanz.gruppentanz = d["isGroupDance"].toBool();
            for (const auto &s : d["scores"].toArray())
                tanz.wertungen << wertung(s.toObject());
            runde.taenze << tanz;
        }
        t.runden << runde;
    }
    return t;
}

WdsfOffizieller offizieller(const O &o)
{
    WdsfOffizieller f;
    f.id = wdsfZahl(o["id"]);
    f.name = text(o["name"]);
    f.land = text(o["country"]);
    f.aufgabe = text(o["task"]);
    f.kennung = text(o["letter"]);
    f.min = wdsfZahl(o["min"]);
    f.wettbewerb = wdsfZahl(o["competitionId"]);
    return f;
}

WdsfPerson person(const O &o)
{
    WdsfPerson p;
    p.min = wdsfZahl(o["id"]);
    p.vorname = text(o["name"]);
    p.nachname = text(o["surname"]);
    p.rufname = text(o["nickname"]);
    // Die Liste kennt keinen Nachnamen: Dort steht in „name“ der ganze Name.
    if (!o.contains(QLatin1String("surname")))
        p.name = std::exchange(p.vorname, QString());
    else
        p.name = QStringList{p.vorname, p.nachname}.join(QLatin1Char(' ')).simplified();
    p.geschlecht = text(o["sex"]);
    p.land = text(o["country"]);
    p.staatsangehoerigkeit = text(o["nationality"]);
    p.altersgruppe = text(o["ageGroup"]);
    p.geburtsjahr = wdsfZahl(o["yearOfBirth"]);
    p.nationaleReferenz = text(o["nationalReference"]);
    for (const auto &e : o["licenses"].toArray()) {
        const O l = e.toObject();
        p.lizenzen << WdsfLizenz{text(l["type"]), text(l["status"]), text(l["division"]), text(l["grade"]),
                                 texte(l["disciplines"]), wdsfDatum(l["expiresOn"]), wdsfDatum(l["wrlBLockedUntil"]),
                                 wdsfDatum(l["cupOrChampionshipBlockedUntil"])};
    }
    p.partner = text(o["activePartner"]);
    p.aktivesPaar = text(o["activeCoupleId"]);
    p.altersgruppePaar = text(o["activeCoupleAgeGroup"]);
    p.emails = texte(o["emails"]);
    return p;
}

WdsfPaar paar(const O &o)
{
    WdsfPaar p;
    p.id = text(o["id"]);
    p.name = text(o.contains(QLatin1String("displayName")) ? o["displayName"] : o["name"]);
    p.land = text(o["country"]);
    // Drei Schreibweisen desselben Felds: Liste „ageGroup“, Einzelabruf „age“, Export „agegroup“.
    for (const char *f : {"ageGroup", "age", "agegroup"})
        if (p.altersgruppe.isEmpty())
            p.altersgruppe = text(o[QLatin1String(f)]);
    p.division = text(o["division"]);
    p.status = text(o["status"]);
    p.nationaleReferenz = text(o["nationalReference"]);
    p.minHerr = wdsfZahl(o.contains(QLatin1String("manMin")) ? o["manMin"] : o["man"]);
    p.minDame = wdsfZahl(o.contains(QLatin1String("womanMin")) ? o["womanMin"] : o["woman"]);
    p.endetAm = wdsfDatum(o["retireOn"]);
    p.ranglisteGesperrtBis = wdsfDatum(o["wrlBLockedUntil"]);
    p.meisterschaftGesperrtBis = wdsfDatum(o["cupOrChampionshipBlockedUntil"]);
    p.eigenerNameHerr = text(o["customManName"]);
    p.eigenerNameDame = text(o["customWomanName"]);
    p.vornameHerr = text(o["manName"]);
    p.nachnameHerr = text(o["manSurname"]);
    p.staatHerr = text(o["manNationality"]);
    p.vornameDame = text(o["womanName"]);
    p.nachnameDame = text(o["womanSurname"]);
    p.staatDame = text(o["womanNationality"]);
    return p;
}

WdsfTeam team(const O &o)
{
    WdsfTeam t;
    t.id = wdsfZahl(o["id"]);
    t.name = text(o["name"]);
    t.land = text(o["country"]);
    t.status = text(o["status"]);
    t.art = text(o["kind"]);
    t.artHipHop = text(o["kindHipHop"]);
    t.groesse = text(o["size"]);
    t.division = text(o["division"]);
    t.altersgruppe = text(o["age"]);
    t.endetAm = wdsfDatum(o["retireOn"]);
    for (const auto &e : o["members"].toArray()) {
        const O m = e.toObject();
        t.mitglieder << WdsfTeammitglied{wdsfZahl(m["id"]), text(m["name"]), text(m["nationality"]), text(m["ageGroup"]),
                                         text(m["gender"]), text(m["status"]), wdsfDatum(m["expiresOn"])};
    }
    return t;
}

} // namespace

int wdsfZahl(const QJsonValue &w)
{
    const double d = w.isString() ? w.toString().toDouble() : w.toDouble();
    return std::isfinite(d) && std::abs(d) < 2e9 ? static_cast<int>(d) : 0;
}

QDate wdsfDatum(const QJsonValue &w)
{
    return QDate::fromString(w.toString().left(10), Qt::ISODate);
}

WdsfStatus liesWdsfStatus(const QByteArray &json)
{
    const O o = QJsonDocument::fromJson(json).object();
    return {wdsfZahl(o["code"]), wdsfZahl(o["messageId"]), text(o["message"]).left(300), wdsfZahl(o["id"])};
}

QList<WdsfLand> liesWdsfLaender(const QByteArray &json, bool *ok)
{
    return liste<WdsfLand>(json, ok, [](const O &o) {
        return WdsfLand{text(o["name"]), text(o["iso2Code"]), o["isActiveNMB"].toBool()};
    });
}

QList<WdsfAltersgruppe> liesWdsfAltersgruppen(const QByteArray &json, bool *ok)
{
    return liste<WdsfAltersgruppe>(json, ok, [](const O &o) {
        return WdsfAltersgruppe{text(o["name"]), wdsfZahl(o["fromAge"]), wdsfZahl(o["toAge"]), wdsfDatum(o["minBirthdate"]),
                                wdsfDatum(o["maxBirthdate"]), texte(o["allowedToDanceIn"]), texte(o["divisions"]),
                                o["isPerson"].toBool(), o["isCouple"].toBool(), o["isTeam"].toBool(),
                                o["isCompetition"].toBool()};
    });
}

QList<WdsfStartpruefung> liesWdsfStartpruefungen(const QByteArray &json, bool *ok)
{
    return liste<WdsfStartpruefung>(json, ok, [](const O &o) {
        return WdsfStartpruefung{wdsfZahl(o["competitionId"]), o["permitted"].toBool(), text(o["reason"])};
    });
}

QList<WdsfGruppe> liesWdsfGruppen(const QByteArray &json, bool *ok)
{
    return liste<WdsfGruppe>(json, ok, gruppe);
}
WdsfGruppe liesWdsfGruppe(const QByteArray &json, bool *ok)
{
    return gruppe(dokument(json, false, ok).object());
}

QList<WdsfWettbewerb> liesWdsfWettbewerbe(const QByteArray &json, bool *ok)
{
    return liste<WdsfWettbewerb>(json, ok, wettbewerb);
}
WdsfWettbewerb liesWdsfWettbewerb(const QByteArray &json, bool *ok)
{
    return wettbewerb(dokument(json, false, ok).object());
}

QList<WdsfTeilnehmer> liesWdsfTeilnehmerliste(const QByteArray &json, const QByteArray &medientyp, bool *ok)
{
    const WdsfTeilnehmerart art = artAus(medientyp);
    return liste<WdsfTeilnehmer>(json, ok, [art](const O &o) { return teilnehmer(o, art); });
}
WdsfTeilnehmer liesWdsfTeilnehmer(const QByteArray &json, const QByteArray &medientyp, bool *ok)
{
    return teilnehmer(dokument(json, false, ok).object(), artAus(medientyp));
}

QList<WdsfOffizieller> liesWdsfOffizielle(const QByteArray &json, bool *ok)
{
    return liste<WdsfOffizieller>(json, ok, offizieller);
}
WdsfOffizieller liesWdsfOffiziellen(const QByteArray &json, bool *ok)
{
    return offizieller(dokument(json, false, ok).object());
}

QList<WdsfPerson> liesWdsfPersonen(const QByteArray &json, bool *ok)
{
    return liste<WdsfPerson>(json, ok, person);
}
WdsfPerson liesWdsfPerson(const QByteArray &json, bool *ok)
{
    return person(dokument(json, false, ok).object());
}

QList<WdsfPaar> liesWdsfPaare(const QByteArray &json, bool *ok)
{
    return liste<WdsfPaar>(json, ok, paar);
}
WdsfPaar liesWdsfPaar(const QByteArray &json, bool *ok)
{
    return paar(dokument(json, false, ok).object());
}

QList<WdsfTeam> liesWdsfTeams(const QByteArray &json, bool *ok)
{
    return liste<WdsfTeam>(json, ok, team);
}
WdsfTeam liesWdsfTeam(const QByteArray &json, bool *ok)
{
    return team(dokument(json, false, ok).object());
}

QList<WdsfRanglistenplatz> liesWdsfRangliste(const QByteArray &json, const QByteArray &medientyp, bool *ok)
{
    const WdsfTeilnehmerart art = artAus(medientyp);
    return liste<WdsfRanglistenplatz>(json, ok, [art](const O &o) {
        WdsfRanglistenplatz p;
        p.art = art;
        p.platz = wdsfZahl(o["rank"]);
        p.punkte = wdsfZahl(o["points"]);
        p.name = text(o["name"]);
        p.land = text(o["country"]);
        if (art == WdsfTeilnehmerart::Paar) {
            p.paarId = text(o["coupleId"]);
            p.minHerr = wdsfZahl(o["manMin"]);
            p.minDame = wdsfZahl(o["womanMin"]);
        } else if (art == WdsfTeilnehmerart::Einzel) {
            p.min = wdsfZahl(o["id"]);
        } else {
            p.team = text(o["id"]);
        }
        return p;
    });
}

// --- Schreiben ----------------------------------------------------------------

namespace {

// Von Hand zusammengesetzt, weil QJsonObject die Felder nach dem Alphabet
// ordnet; „kind“ stünde dann hinter „adjudicator“.
QByteArray zeichenkette(const QString &s)
{
    const QByteArray a = QJsonDocument(QJsonArray{s}).toJson(QJsonDocument::Compact);
    return a.mid(1, a.size() - 2);
}
QByteArray zahl(double d) { return QByteArray::number(d, 'g', 12); }

class Objekt {
public:
    void feld(const char *name, const QByteArray &wert)
    {
        m_text += (m_text.isEmpty() ? "\"" : ",\"") + QByteArray(name) + "\":" + wert;
    }
    QByteArray fertig() const { return '{' + m_text + '}'; }

private:
    QByteArray m_text;
};
template <typename T, typename F>
QByteArray feldliste(const QList<T> &l, F schreibe)
{
    QByteArrayList t;
    for (const T &e : l)
        t << schreibe(e);
    return '[' + t.join(',') + ']';
}

QByteArray wertungstext(const WdsfWertung &w)
{
    Objekt o;
    o.feld("kind", zeichenkette(w.art));
    o.feld("adjudicator", QByteArray::number(w.wertungsrichter));
    if (w.art == QLatin1String("final"))
        o.feld("rank", QByteArray::number(w.platz));
    else if (w.art == QLatin1String("mark") || w.gesetzt)
        o.feld("set", w.gesetzt ? "true" : "false");
    for (auto it = w.komponenten.cbegin(); it != w.komponenten.cend(); ++it)
        o.feld(it.key().toLatin1().constData(), zahl(it.value()));
    return o.fertig();
}
QByteArray rundentext(const WdsfRunde &r)
{
    Objekt o;
    o.feld("name", zeichenkette(r.name));
    if (r.maxAbweichung > 0)
        o.feld("maxDeviation", zahl(r.maxAbweichung));
    if (r.weiter > 0)
        o.feld("recalls", QByteArray::number(r.weiter));
    if (r.kreuzeVerlangt > 0)
        o.feld("marksRequested", QByteArray::number(r.kreuzeVerlangt));
    o.feld("dances", feldliste(r.taenze, [](const WdsfTanz &t) {
               Objekt d;
               d.feld("name", zeichenkette(t.name));
               d.feld("isGroupDance", t.gruppentanz ? "true" : "false");
               d.feld("scores", feldliste(t.wertungen, wertungstext));
               return d.fertig();
           }));
    return o.fertig();
}

} // namespace

QByteArray wdsfTeilnehmertyp(WdsfTeilnehmerart art)
{
    return QByteArray("application/vnd.worlddancesport.participant.")
           + (art == WdsfTeilnehmerart::Team ? "team" : art == WdsfTeilnehmerart::Einzel ? "single" : "couple") + "+json";
}

QByteArray schreibeWdsfTeilnehmer(const WdsfNeuerTeilnehmer &t)
{
    Objekt o;
    o.feld("competitionId", QByteArray::number(t.wettbewerb));
    if (t.art == WdsfTeilnehmerart::Team)
        o.feld("teamId", QByteArray::number(t.team));
    else if (t.art == WdsfTeilnehmerart::Einzel)
        o.feld("personId", QByteArray::number(t.min));
    else
        o.feld("coupleId", zeichenkette(t.paarId));
    if (t.startnummer > 0)
        o.feld("number", QByteArray::number(t.startnummer));
    if (!t.status.isEmpty())
        o.feld("status", zeichenkette(t.status));
    return o.fertig();
}

QByteArray schreibeWdsfTeilnehmer(const WdsfTeilnehmeraenderung &t)
{
    Objekt o;
    o.feld("competitionId", QByteArray::number(t.wettbewerb));
    if (t.startnummer > 0)
        o.feld("number", QByteArray::number(t.startnummer));
    if (!t.status.isEmpty())
        o.feld("status", zeichenkette(t.status));
    if (t.platz) // die WDSF führt den Platz als Text
        o.feld("rank", zeichenkette(QString::number(*t.platz)));
    if (t.runden)
        o.feld("rounds", feldliste(*t.runden, rundentext));
    return o.fertig();
}

QByteArray schreibeWdsfOffiziellen(const WdsfNeuerOffizieller &p)
{
    Objekt o;
    o.feld("competitionId", QByteArray::number(p.wettbewerb));
    o.feld("min", QByteArray::number(p.min));
    o.feld("task", zeichenkette(p.aufgabe));
    if (!p.kennung.isEmpty())
        o.feld("letter", zeichenkette(p.kennung));
    return o.fertig();
}

QByteArray schreibeWdsfWettbewerbStatus(const QString &status)
{
    Objekt o;
    o.feld("status", zeichenkette(status));
    return o.fertig();
}

} // namespace tz
