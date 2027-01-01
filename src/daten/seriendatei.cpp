#include "daten/seriendatei.h"

#include "kern/qsatz.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <set>

namespace tz {
namespace {

const char *const kArt = "tanzturnier-serienwertung";
const char *const kStatus[] = {"platziert", "disqualifiziert", "nichtAngetreten"};

QString qs(const std::string &s) { return QString::fromStdString(s); }
std::string text(const QJsonObject &o, const char *k) { return o.value(QLatin1String(k)).toString().toStdString(); }

bool abgelehnt(QString *fehler, const QString &grund)
{
    if (fehler)
        *fehler = grund;
    return false;
}

QJsonArray liste(const std::vector<std::string> &l)
{
    QJsonArray a;
    for (const auto &x : l)
        a << qs(x);
    return a;
}

std::vector<std::string> texte(const QJsonValue &v)
{
    std::vector<std::string> l;
    for (const auto &x : v.toArray())
        l.push_back(x.toString().toStdString());
    return l;
}

} // namespace

QJsonObject serieNachJson(const Serienzusammenstellung &z)
{
    QJsonArray punkte, paare, turniere;
    for (int p : z.regeln.punkte)
        punkte << p;
    const QJsonObject regeln{{"startgruppen", liste(z.regeln.startgruppen)},
                             {"abschlussform", qs(z.regeln.abschlussform)},
                             {"qualifikationen", z.regeln.qualifikationen},
                             {"teiler", z.regeln.teiler},
                             {"faktorAbschluss", z.regeln.faktorAbschluss},
                             {"punkte", punkte},
                             {"punkteDanach", z.regeln.punkteDanach},
                             {"fundstellen", liste(z.regeln.fundstellen)}};
    for (const Serienpaar &p : z.paare)
        paare << QJsonObject{{"id", p.id}, {"name", qs(p.name)}, {"verein", qs(p.verein)}, {"starterId", qs(p.starterId)},
                             {"vonHand", p.vonHand}, {"ausserWertung", p.ausserWertung}};
    for (const Serienturnier &t : z.turniere) {
        QJsonArray teilnehmer;
        for (const Serienteilnehmer &x : t.teilnehmer)
            teilnehmer << QJsonObject{{"startnummer", x.startnummer}, {"name", qs(x.name)}, {"verein", qs(x.verein)},
                                      {"starterId", qs(x.starterId)}, {"paar", x.paarId}, {"vonHand", x.vonHand},
                                      {"status", kStatus[static_cast<int>(x.status)]}, {"platz", x.platz}};
        turniere << QJsonObject{{"titel", qs(t.titel)}, {"datum", qs(t.datum)}, {"ort", qs(t.ort)},
                                {"startgruppe", qs(t.startgruppe)}, {"turnierNummer", qs(t.turnierNummer)},
                                {"regelwerk", qs(t.regelwerk)}, {"datei", qs(t.datei)}, {"turnierId", t.turnierId},
                                {"abschluss", t.abschluss}, {"teilnehmer", teilnehmer}};
    }
    return {{"art", kArt}, {"format", kSerienFormat}, {"titel", qs(z.titel)}, {"startgruppe", qs(z.startgruppe)},
            {"regelwerk", qs(z.regelwerk)}, {"regeln", regeln}, {"qualifikationen", z.qualifikationen},
            {"paare", paare}, {"turniere", turniere}};
}

bool serieAusJson(const QJsonObject &o, Serienzusammenstellung &z, QString *fehler)
{
    if (text(o, "art") != kArt)
        return abgelehnt(fehler, QSATZ("Das ist keine gespeicherte Serienwertung."));
    if (o["format"].toInt() > kSerienFormat)
        return abgelehnt(fehler, QSATZ("Die Datei stammt aus einem neueren Programmstand."));
    const QString kaputt = QSATZ("Die Datei ist beschädigt.");
    Serienzusammenstellung n;
    n.titel = text(o, "titel");
    n.startgruppe = text(o, "startgruppe");
    n.regelwerk = text(o, "regelwerk");
    n.qualifikationen = o["qualifikationen"].toInt();
    const QJsonObject r = o["regeln"].toObject();
    n.regeln.startgruppen = texte(r["startgruppen"]);
    n.regeln.abschlussform = text(r, "abschlussform");
    n.regeln.qualifikationen = r["qualifikationen"].toInt();
    n.regeln.teiler = r["teiler"].toInt();
    n.regeln.faktorAbschluss = r["faktorAbschluss"].toInt();
    for (const auto &x : r["punkte"].toArray())
        n.regeln.punkte.push_back(x.toInt());
    n.regeln.punkteDanach = r["punkteDanach"].toInt();
    n.regeln.fundstellen = texte(r["fundstellen"]);
    n.regeln.vorhanden = !n.regeln.punkte.empty();
    std::set<int> ids;
    for (const auto &e : o["paare"].toArray()) {
        const QJsonObject x = e.toObject();
        Serienpaar p{x["id"].toInt(), text(x, "name"), text(x, "verein"), text(x, "starterId"), x["vonHand"].toBool(), x["ausserWertung"].toBool()};
        if (p.id <= 0 || !ids.insert(p.id).second)
            return abgelehnt(fehler, kaputt);
        n.paare.push_back(std::move(p));
    }
    int abschluesse = 0;
    for (const auto &e : o["turniere"].toArray()) {
        const QJsonObject x = e.toObject();
        Serienturnier t;
        t.titel = text(x, "titel");
        t.datum = text(x, "datum");
        t.ort = text(x, "ort");
        t.startgruppe = text(x, "startgruppe");
        t.turnierNummer = text(x, "turnierNummer");
        t.regelwerk = text(x, "regelwerk");
        t.datei = text(x, "datei");
        t.turnierId = x["turnierId"].toInt();
        t.abschluss = x["abschluss"].toBool();
        abschluesse += t.abschluss;
        std::set<int> hier;
        for (const auto &te : x["teilnehmer"].toArray()) {
            const QJsonObject y = te.toObject();
            Serienteilnehmer l;
            l.startnummer = y["startnummer"].toInt();
            l.name = text(y, "name");
            l.verein = text(y, "verein");
            l.starterId = text(y, "starterId");
            l.paarId = y["paar"].toInt();
            l.vonHand = y["vonHand"].toBool();
            l.platz = y["platz"].toInt();
            const std::string status = text(y, "status");
            int s = 0;
            while (s < 3 && status != kStatus[s])
                ++s;
            if (s == 3 || (static_cast<Serienstatus>(s) == Serienstatus::Platziert) != (l.platz > 0)
                || (l.paarId && (!ids.count(l.paarId) || !hier.insert(l.paarId).second)))
                return abgelehnt(fehler, kaputt);
            l.status = static_cast<Serienstatus>(s);
            t.teilnehmer.push_back(std::move(l));
        }
        n.turniere.push_back(std::move(t));
    }
    if (abschluesse > 1 || n.qualifikationen < 1 || (!n.turniere.empty() && (!n.regeln.vorhanden || n.regeln.teiler < 1 || n.regeln.faktorAbschluss < 1)))
        return abgelehnt(fehler, kaputt);
    z = std::move(n);
    return true;
}

bool speichereSerie(const Serienzusammenstellung &z, const QString &pfad, QString *fehler)
{
    QSaveFile d(pfad);
    if (!d.open(QIODevice::WriteOnly) || d.write(QJsonDocument(serieNachJson(z)).toJson()) < 0 || !d.commit())
        return abgelehnt(fehler, d.errorString());
    return true;
}

bool ladeSerie(const QString &pfad, Serienzusammenstellung &z, QString *fehler)
{
    QFile d(pfad);
    if (!d.open(QIODevice::ReadOnly))
        return abgelehnt(fehler, d.errorString());
    const auto doc = QJsonDocument::fromJson(d.readAll());
    return doc.isObject() ? serieAusJson(doc.object(), z, fehler) : abgelehnt(fehler, QSATZ("Das ist keine gespeicherte Serienwertung."));
}

} // namespace tz
