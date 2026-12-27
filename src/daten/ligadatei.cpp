#include "daten/ligadatei.h"

#include "kern/qsatz.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <set>

namespace tz {
namespace {

const char *const kArt = "tanzturnier-ligatabelle";
const char *const kStatus[] = {"offen", "ertanzt", "abbruch", "disqualifiziert", "nichtAngetreten"};
const char *const kWertung[] = {"keine", "finale", "kreuze", "letzterPlatz"};

QString qs(const std::string &s) { return QString::fromStdString(s); }
std::string text(const QJsonObject &o, const char *k) { return o.value(QLatin1String(k)).toString().toStdString(); }

template <std::size_t N>
int stelle(const char *const (&l)[N], const std::string &s)
{
    for (std::size_t i = 0; i < N; ++i)
        if (s == l[i])
            return static_cast<int>(i);
    return -1;
}

bool abgelehnt(QString *fehler, const QString &grund)
{
    if (fehler)
        *fehler = grund;
    return false;
}

} // namespace

QJsonObject ligaNachJson(const Ligazusammenstellung &z)
{
    QJsonArray fundstellen;
    for (const auto &x : z.regeln.fundstellen)
        fundstellen << qs(x);
    const QJsonObject regeln{{"turniereVon", z.regeln.turniereVon},
                             {"turniereBis", z.regeln.turniereBis},
                             {"nichtAngetretenZuschlag", z.regeln.nichtAngetretenZuschlag},
                             {"abstiegAbNichtAntritten", z.regeln.abstiegAbNichtAntritten},
                             {"abstiegFundstelle", qs(z.regeln.abstiegFundstelle)},
                             {"fundstellen", fundstellen},
                             {"regelwerk", qs(z.regeln.regelwerk)}};
    QJsonArray formationen, turniere;
    for (const Ligaformation &f : z.formationen)
        formationen << QJsonObject{{"id", f.id}, {"name", qs(f.name)}, {"verein", qs(f.verein)}, {"teamId", qs(f.teamId)},
                                   {"vonHand", f.vonHand}, {"ausserWertung", f.ausserWertung}};
    for (const Ligaturnier &t : z.turniere) {
        QJsonArray teilnehmer;
        for (const Ligateilnehmer &x : t.teilnehmer) {
            QJsonArray w;
            for (int p : x.wertungen)
                w << p;
            teilnehmer << QJsonObject{{"startnummer", x.startnummer}, {"name", qs(x.name)}, {"verein", qs(x.verein)},
                                      {"teamId", qs(x.teamId)}, {"formation", x.formationId}, {"vonHand", x.vonHand},
                                      {"status", kStatus[static_cast<int>(x.status)]}, {"platzzifferZehntel", x.zehntel},
                                      {"wertung", kWertung[static_cast<int>(x.wertung)]}, {"wertungen", w},
                                      {"platzierungsrunde", x.platzierungsrunde}};
        }
        turniere << QJsonObject{{"titel", qs(t.titel)}, {"datum", qs(t.datum)}, {"ort", qs(t.ort)},
                                {"startgruppe", qs(t.startgruppe)}, {"liga", qs(t.liga)}, {"turnierNummer", qs(t.turnierNummer)},
                                {"regelwerk", qs(t.regelwerk)}, {"datei", qs(t.datei)}, {"turnierId", t.turnierId},
                                {"gestartet", t.gestartet}, {"teilnehmer", teilnehmer}};
    }
    return {{"art", kArt}, {"format", kLigaFormat}, {"titel", qs(z.titel)}, {"regeln", regeln},
            {"formationen", formationen}, {"turniere", turniere}};
}

bool ligaAusJson(const QJsonObject &o, Ligazusammenstellung &z, QString *fehler)
{
    if (text(o, "art") != kArt)
        return abgelehnt(fehler, QSATZ("Das ist keine gespeicherte Ligatabelle."));
    if (o["format"].toInt() > kLigaFormat)
        return abgelehnt(fehler, QSATZ("Die Datei stammt aus einem neueren Programmstand."));
    Ligazusammenstellung n;
    n.titel = text(o, "titel");
    const QJsonObject r = o["regeln"].toObject();
    n.regeln.turniereVon = r["turniereVon"].toInt();
    n.regeln.turniereBis = r["turniereBis"].toInt();
    n.regeln.nichtAngetretenZuschlag = r["nichtAngetretenZuschlag"].toInt();
    n.regeln.abstiegAbNichtAntritten = r["abstiegAbNichtAntritten"].toInt();
    n.regeln.abstiegFundstelle = text(r, "abstiegFundstelle");
    for (const auto &x : r["fundstellen"].toArray())
        n.regeln.fundstellen.push_back(x.toString().toStdString());
    n.regeln.regelwerk = text(r, "regelwerk");
    std::set<int> ids;
    const QString kaputt = QSATZ("Die Datei ist beschädigt.");
    for (const auto &e : o["formationen"].toArray()) {
        const QJsonObject x = e.toObject();
        Ligaformation f{x["id"].toInt(), text(x, "name"), text(x, "verein"), text(x, "teamId"), x["vonHand"].toBool(),
                        x["ausserWertung"].toBool()};
        if (f.id <= 0 || !ids.insert(f.id).second)
            return abgelehnt(fehler, kaputt);
        n.formationen.push_back(std::move(f));
    }
    for (const auto &e : o["turniere"].toArray()) {
        const QJsonObject x = e.toObject();
        Ligaturnier t;
        t.titel = text(x, "titel");
        t.datum = text(x, "datum");
        t.ort = text(x, "ort");
        t.startgruppe = text(x, "startgruppe");
        t.liga = text(x, "liga");
        t.turnierNummer = text(x, "turnierNummer");
        t.regelwerk = text(x, "regelwerk");
        t.datei = text(x, "datei");
        t.turnierId = x["turnierId"].toInt();
        t.gestartet = x["gestartet"].toInt();
        std::set<int> hier;
        for (const auto &te : x["teilnehmer"].toArray()) {
            const QJsonObject y = te.toObject();
            Ligateilnehmer l;
            l.startnummer = y["startnummer"].toInt();
            l.name = text(y, "name");
            l.verein = text(y, "verein");
            l.teamId = text(y, "teamId");
            l.formationId = y["formation"].toInt();
            l.vonHand = y["vonHand"].toBool();
            const int status = stelle(kStatus, text(y, "status")), wertung = stelle(kWertung, text(y, "wertung"));
            l.zehntel = y["platzzifferZehntel"].toInt();
            if (status < 0 || wertung < 0 || l.zehntel < 0 || l.zehntel % 5
                || (l.formationId && (!ids.count(l.formationId) || !hier.insert(l.formationId).second)))
                return abgelehnt(fehler, kaputt);
            l.status = static_cast<Ligastatus>(status);
            l.wertung = static_cast<Ligawertung>(wertung);
            for (const auto &p : y["wertungen"].toArray()) {
                if (p.toInt() < 1)
                    return abgelehnt(fehler, kaputt);
                l.wertungen.push_back(p.toInt());
            }
            l.platzierungsrunde = y["platzierungsrunde"].toBool();
            t.teilnehmer.push_back(std::move(l));
        }
        n.turniere.push_back(std::move(t));
    }
    z = std::move(n);
    return true;
}

bool speichereLiga(const Ligazusammenstellung &z, const QString &pfad, QString *fehler)
{
    QSaveFile d(pfad);
    if (!d.open(QIODevice::WriteOnly) || d.write(QJsonDocument(ligaNachJson(z)).toJson()) < 0 || !d.commit())
        return abgelehnt(fehler, d.errorString());
    return true;
}

bool ladeLiga(const QString &pfad, Ligazusammenstellung &z, QString *fehler)
{
    QFile d(pfad);
    if (!d.open(QIODevice::ReadOnly))
        return abgelehnt(fehler, d.errorString());
    QJsonParseError e;
    const auto doc = QJsonDocument::fromJson(d.readAll(), &e);
    return doc.isObject() ? ligaAusJson(doc.object(), z, fehler) : abgelehnt(fehler, QSATZ("Das ist keine gespeicherte Ligatabelle."));
}

} // namespace tz
