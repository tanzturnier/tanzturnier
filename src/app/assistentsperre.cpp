#include "assistentsperre.h"

#include "daten/speicher.h"
#include "kern/stammdaten.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>

namespace tz {

namespace {

// `neu` beginnt mit allem aus `alt` in derselben Folge.
bool nurAngehaengt(const QJsonArray &alt, const QJsonArray &neu)
{
    if (neu.size() < alt.size())
        return false;
    for (qsizetype i = 0; i < alt.size(); ++i)
        if (alt.at(i) != neu.at(i))
            return false;
    return true;
}

} // namespace

QString gesperrteAenderung(const Veranstaltung &vorher, const Veranstaltung &nachher, Assistentbereich b, const std::string &ruecknahme)
{
    const QJsonObject alt = nachJson(vorher), neu = nachJson(nachher);
    const QString vorlagen = QStringLiteral("videovorlagen"), wahl = QStringLiteral("videovorlage"), protokoll = QStringLiteral("assistentProtokoll");
    QStringList felder = alt.keys() + neu.keys();
    felder.removeDuplicates();
    for (const QString &f : std::as_const(felder)) {
        if (alt.value(f) == neu.value(f))
            continue;
        if (f == protokoll && nurAngehaengt(alt.value(f).toArray(), neu.value(f).toArray()))
            continue;
        if (b == Assistentbereich::Video && f == vorlagen) {
            QJsonArray a = alt.value(f).toArray();
            if (!ruecknahme.empty())
                for (qsizetype i = a.size() - 1; i >= 0; --i)
                    if (a.at(i).toObject().value(QStringLiteral("kennung")).toString().toStdString() == ruecknahme)
                        a.removeAt(i);
            if (ruecknahme.empty() ? nurAngehaengt(a, neu.value(f).toArray()) : a == neu.value(f).toArray())
                continue;
        }
        // Mit der ersten Vorlage erscheint auch die Wahl im JSON, leer: „nichts gewählt“ wie zuvor.
        if (b == Assistentbereich::Video && f == wahl && alt.value(f).toString() == neu.value(f).toString())
            continue;
        return f;
    }
    return {};
}

namespace {

// Ein neues Turnier unterscheidet sich vom leeren nur in dem, was in einer Ausschreibung steht.
QString gesperrtImTurnier(const QJsonObject &t)
{
    static const QStringList frei = {QStringLiteral("id"), QStringLiteral("titel"), QStringLiteral("wettbewerbsart"), QStringLiteral("turnierform"), QStringLiteral("startgruppe"), QStringLiteral("startklasse"),
                                     QStringLiteral("turnierart"), QStringLiteral("taenze"), QStringLiteral("datum"), QStringLiteral("uhrzeit"), QStringLiteral("zulassung"), QStringLiteral("flaeche"),
                                     QStringLiteral("erwartetePaare")};
    const QJsonObject leer = turnierNachJson(Turnier{});
    QStringList felder = leer.keys() + t.keys();
    felder.removeDuplicates();
    for (const QString &f : std::as_const(felder)) {
        if (frei.contains(f) || (t.value(f) == leer.value(f) && f != QLatin1String("ablauf")))
            continue;
        if (f == QLatin1String("ablauf")) { // genau der Vermerk, nicht weniger
            QJsonObject a = t.value(f).toObject();
            const QJsonArray v = a["vermerke"].toArray();
            a["vermerke"] = QJsonArray();
            if (a == leer.value(f).toObject() && v.size() == 1 && v.at(0)["art"].toString() == QLatin1String("Assistent"))
                continue;
        }
        return f;
    }
    return {};
}

bool gesperrtePosition(const QJsonObject &p, const Veranstaltung &v)
{
    static const QStringList frei = {QStringLiteral("id"), QStringLiteral("art"), QStringLiteral("turnier"), QStringLiteral("runde"), QStringLiteral("titel"), QStringLiteral("dauer"),
                                     QStringLiteral("nichtVor"), QStringLiteral("startetVonSelbst"), QStringLiteral("endetVonSelbst")};
    for (auto it = p.constBegin(); it != p.constEnd(); ++it)
        if (!frei.contains(it.key()))
            return true;
    const int id = p["turnier"].toInt();
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
    return id && (t == v.turniere.end() || !t->runden.empty() || turnierstand(*t).zustand != Turnierzustand::NichtBegonnen);
}

QJsonArray ohne(const QJsonArray &a, const QList<int> &ids)
{
    QJsonArray b;
    for (const QJsonValue &x : a)
        if (!ids.contains(x["id"].toInt()))
            b.append(x);
    return b;
}

// Die Angaben des Plans außerhalb der Tage. Der erste Plan bringt die Vorgaben mit ins JSON, unverändert.
bool gleicheVorgaben(const QJsonObject &alt, const QJsonObject &neu)
{
    if (!alt.isEmpty() && !neu.isEmpty())
        return alt == neu;
    const QJsonObject &da = alt.isEmpty() ? neu : alt;
    Veranstaltung x;
    x.zeitplan.tage.push_back({"2000-01-01", 0, {}, {}});
    QJsonObject vorgabe = nachJson(x)["zeitplan"].toObject();
    vorgabe.remove(QStringLiteral("tage"));
    return da.isEmpty() || da == vorgabe;
}

QString gesperrtBeiRuecknahme(const QJsonArray &a, const QJsonArray &b, const Veranstaltung &vorher, const Vorbereitungszugang &ruecknahme)
{
    const QString positionen = QStringLiteral("positionen");
    qsizetype j = 0;
    for (const QJsonValue &x : a) {
        QJsonObject t = x.toObject();
        const QJsonArray p = t[positionen].toArray();
        const QJsonArray rest = ohne(p, ruecknahme.positionen);
        for (const QJsonValue &y : p)
            if (!rest.contains(y) && gesperrtePosition(y.toObject(), vorher))
                return QStringLiteral("zeitplan.positionen");
        if (rest.isEmpty() && !p.isEmpty()) { // Der Tag ging mit oder steht wieder leer da, wie vor dem Übernehmen.
            j += j < b.size() && b.at(j)["tag"] == t["tag"] && b.at(j)["flaeche"] == t["flaeche"] && b.at(j)[positionen].toArray().isEmpty();
            continue;
        }
        t[positionen] = rest;
        if (j >= b.size() || b.at(j++) != QJsonValue(t))
            return QStringLiteral("zeitplan.tage");
    }
    return j == b.size() ? QString() : QStringLiteral("zeitplan.tage");
}

QString gesperrtImPlan(QJsonObject alt, QJsonObject neu, const Veranstaltung &vorher, const Veranstaltung &nachher, const Vorbereitungszugang *ruecknahme)
{
    const QString tage = QStringLiteral("tage"), positionen = QStringLiteral("positionen");
    const QJsonArray a = alt.take(tage).toArray(), b = neu.take(tage).toArray();
    if (!gleicheVorgaben(alt, neu))
        return QStringLiteral("zeitplan");
    if (ruecknahme)
        return gesperrtBeiRuecknahme(a, b, vorher, *ruecknahme);
    qsizetype j = 0;
    for (const QJsonValue &x : a) {
        const QJsonObject t = x.toObject();
        const QJsonArray p = t[positionen].toArray();
        if (j >= b.size())
            return QStringLiteral("zeitplan.tage");
        const QJsonObject n = b.at(j++).toObject();
        const QJsonArray q = n[positionen].toArray();
        if (n["tag"] != t["tag"] || n["flaeche"] != t["flaeche"] || (n["beginn"] != t["beginn"] && !(p.isEmpty() && t["beginn"].toString().isEmpty())) || !nurAngehaengt(p, q))
            return QStringLiteral("zeitplan.tage");
        for (qsizetype i = p.size(); i < q.size(); ++i)
            if (gesperrtePosition(q.at(i).toObject(), nachher))
                return QStringLiteral("zeitplan.positionen");
    }
    for (; j < b.size(); ++j)
        for (const QJsonValue &p : b.at(j)[positionen].toArray())
            if (gesperrtePosition(p.toObject(), nachher))
                return QStringLiteral("zeitplan.positionen");
    return {};
}

// Flächen oder Turniere: Übernehmen hängt nur an, Zurücknehmen entfernt nur Eigenes.
QString gesperrtInListe(const QString &f, const QJsonArray &a, const QJsonArray &b, const Vorbereitungszugang *ruecknahme)
{
    const bool turniere = f == QLatin1String("turniere");
    if (ruecknahme) {
        // Was verschwindet, muss selbst aus einem Vorschlag stammen: Die Vorschlagsdatei kann verändert sein.
        if (turniere)
            for (const QJsonValue &y : a)
                if (ruecknahme->turniere.contains(y["id"].toInt()))
                    if (const QString x = gesperrtImTurnier(y.toObject()); !x.isEmpty())
                        return QStringLiteral("turniere.") + x;
        return ohne(a, turniere ? ruecknahme->turniere : ruecknahme->flaechen) == b ? QString() : f;
    }
    if (!nurAngehaengt(a, b))
        return f;
    if (turniere)
        for (qsizetype i = a.size(); i < b.size(); ++i)
            if (const QString x = gesperrtImTurnier(b.at(i).toObject()); !x.isEmpty())
                return QStringLiteral("turniere.") + x;
    return {};
}

} // namespace

QString gesperrteVorbereitung(const Veranstaltung &vorher, const Veranstaltung &nachher, const Vorbereitungszugang *ruecknahme)
{
    const QJsonObject alt = nachJson(vorher), neu = nachJson(nachher);
    QStringList felder = alt.keys() + neu.keys();
    felder.removeDuplicates();
    for (const QString &f : std::as_const(felder)) {
        if (alt.value(f) == neu.value(f))
            continue;
        const QJsonArray a = alt.value(f).toArray(), b = neu.value(f).toArray();
        if (f == QLatin1String("assistentProtokoll") && nurAngehaengt(a, b))
            continue;
        if (f == QLatin1String("flaechen") || f == QLatin1String("turniere")) {
            if (const QString x = gesperrtInListe(f, a, b, ruecknahme); !x.isEmpty())
                return x;
            continue;
        }
        if (f == QLatin1String("zeitplan")) {
            if (const QString x = gesperrtImPlan(alt.value(f).toObject(), neu.value(f).toObject(), vorher, nachher, ruecknahme); !x.isEmpty())
                return x;
            continue;
        }
        return f;
    }
    return {};
}

} // namespace tz
