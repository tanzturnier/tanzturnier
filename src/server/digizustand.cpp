#include "digizustand.h"
#include "digihilfen.h"

#include "kern/qsatz.h"

#include <QFile>

#include <algorithm>
#include <map>

namespace tz::digi {

static std::vector<int> zahlenAus(const QJsonValue &v)
{
    std::vector<int> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(x.toInt());
    return r;
}

static std::vector<std::vector<int>> tabelleAus(const QJsonValue &v)
{
    std::vector<std::vector<int>> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(zahlenAus(x));
    return r;
}

static std::vector<std::string> texteAus(const QJsonValue &v)
{
    std::vector<std::string> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(x.toString().toStdString());
    return r;
}

QJsonObject freigabeAlsJson(const DigiFreigabe &f)
{
    QJsonObject o{{"id", f.id},
                  {"turnierId", f.turnierId},
                  {"runde", f.rundenIndex},
                  {"startnummern", alsJson(f.startnummern)},
                  {"taenze", alsJson(f.taenze)},
                  {"wertungsrichter", alsJson(f.wertungsrichterIds)},
                  {"passt", f.passt},
                  {"tanz", f.tanz},
                  {"ajsAbdruck", q(f.ajsAbdruck)}};
    if (!f.bausteinAbdruck.empty()) // additiv (Regel-Engine Schritt 6); fehlt = nicht geprüft
        o["bausteinAbdruck"] = q(f.bausteinAbdruck);
    return o;
}

DigiFreigabe freigabeAus(const QJsonValue &v)
{
    DigiFreigabe f;
    f.id = v["id"].toString();
    f.turnierId = v["turnierId"].toInt();
    f.rundenIndex = v["runde"].toInt();
    f.startnummern = zahlenAus(v["startnummern"]);
    f.taenze = texteAus(v["taenze"]);
    f.wertungsrichterIds = zahlenAus(v["wertungsrichter"]);
    f.passt = v["passt"].toBool(true);
    f.tanz = v["tanz"].toInt(-1);
    f.ajsAbdruck = v["ajsAbdruck"].toString().toStdString();
    f.bausteinAbdruck = v["bausteinAbdruck"].toString().toStdString();
    return f;
}

QJsonObject bogenAlsJson(const DigiBogen &b)
{
    QJsonObject o{{"freigabe", b.freigabeId},
                  {"turnierId", b.turnierId},
                  {"runde", b.rundenIndex},
                  {"wr", b.wertungsrichterId},
                  {"startnummern", alsJson(b.startnummern)},
                  {"taenze", alsJson(b.taenze)},
                  {"werte", alsJson(b.werte)},
                  {"revision", b.revision},
                  {"abgesendet", b.abgesendet},
                  {"warnungBestaetigt", b.warnungBestaetigt},
                  {"zeit", double(b.zeitpunkt)},
                  {"geraet", b.geraet},
                  {"korrektur", b.korrektur},
                  {"tanz", b.tanz},
                  {"werte2", alsJson(b.werte2)},
                  {"pruefsumme", b.pruefsumme},
                  {"uebernommen", b.uebernommen},
                  {"verworfen", b.verworfen},
                  {"fest", alsJson(b.fest)},
                  {"unterschrift", alsJson(b.unterschrift)},
                  {"ajsAbdruck", q(b.ajsAbdruck)}};
    if (!b.punkte.empty()) { // additiv 2026-12-26: Punkte je Wertungsgebiet
        o["gebiete"] = alsJson(b.gebiete);
        o["punkte"] = alsJson(b.punkte);
    }
    if (!b.lifts.empty()) // additiv 2026-12-28: „L“ je Tanz
        o["lifts"] = alsJson(b.lifts);
    return o;
}

bool leseBogen(const QJsonValue &v, DigiBogen *b)
{
    b->freigabeId = v["freigabe"].toString();
    b->turnierId = v["turnierId"].toInt();
    b->rundenIndex = v["runde"].toInt();
    b->wertungsrichterId = v["wr"].toInt();
    b->startnummern = zahlenAus(v["startnummern"]);
    b->taenze = texteAus(v["taenze"]);
    b->werte = tabelleAus(v["werte"]);
    b->revision = v["revision"].toInt();
    b->abgesendet = v["abgesendet"].toBool();
    b->warnungBestaetigt = v["warnungBestaetigt"].toBool();
    b->zeitpunkt = v["zeit"].toInteger();
    b->geraet = v["geraet"].toString();
    b->korrektur = v["korrektur"].toBool();
    b->tanz = v["tanz"].toInt(-1); // AJS-Tanz (additiv 2026-12-20), -1 = ganze Runde
    b->werte2 = tabelleAus(v["werte2"]);
    b->pruefsumme = v["pruefsumme"].toString();
    b->uebernommen = v["uebernommen"].toBool();
    b->verworfen = v["verworfen"].toInt();
    b->ajsAbdruck = v["ajsAbdruck"].toString().toStdString();
    b->fest = zahlenAus(v["fest"]); // additiv 2026-12-25
    b->unterschrift = tabelleAus(v["unterschrift"]);
    b->wdsfPruefsumme = v["wdsf"].toInt(-1); // Klartext nur in Dateien vor 2026-12-26, sonst aus "summen"
    b->gebiete = texteAus(v["gebiete"]);
    b->punkte = tabelleAus(v["punkte"]);
    b->lifts = tabelleAus(v["lifts"]);

    const auto jeStarter = [&](const std::vector<int> &z) { return z.size() == b->startnummern.size(); };
    if (b->punkte.size() != b->gebiete.size() || !std::all_of(b->punkte.begin(), b->punkte.end(), jeStarter)) {
        b->gebiete.clear();
        b->punkte.clear();
    }
    if (b->lifts.size() > b->taenze.size())
        b->lifts.clear();
    if (b->fest.size() != (b->tanz >= 0 ? b->startnummern.size() : b->taenze.size()))
        b->fest.clear();
    return b->werte.size() == (b->tanz >= 0 ? 1 : b->taenze.size()) && std::all_of(b->werte.begin(), b->werte.end(), jeStarter);
}

QJsonArray verschluesselteSummen(const DigiStand &s, const QHash<int, QString> &pins, QHash<int, Summenschluessel> &schluessel)
{
    std::map<int, QJsonArray> summenJeWr;
    for (const auto &[k, b] : s.boegen)
        if (b.wdsfPruefsumme >= 0)
            summenJeWr[b.wertungsrichterId].append(QJsonArray{b.turnierId, b.rundenIndex, b.tanz, b.wdsfPruefsumme});
    QJsonArray summen;
    for (const auto &[wr, liste] : summenJeWr) {
        const QString pin = pins.value(wr);
        if (pin.isEmpty())
            continue;
        Summenschluessel &k = schluessel[wr];
        if (k.pin != pin)
            k = summenschluessel(pin);
        if (const QJsonObject block = verschluessleSummen(k, wr, liste); !block.isEmpty())
            summen.append(block);
    }
    return summen;
}

std::vector<int> leseSummen(const QJsonArray &summen, const QHash<int, QString> &pins, DigiStand &s, QHash<int, Summenschluessel> &schluessel)
{
    std::vector<int> verworfen;
    for (const QJsonValue &v : summen) {
        const int wr = v["wr"].toInt();
        const Summenschluessel k = summenschluessel(pins.value(wr), salzVon(v.toObject()));
        const auto liste = entschluessleSummen(k, v.toObject());
        if (!liste) {
            verworfen.push_back(wr);
            continue;
        }
        schluessel.insert(wr, k);
        for (const QJsonValue &x : *liste)
            if (const auto it = s.boegen.find({x[0].toInt(), x[1].toInt(), wr, x[2].toInt()}); it != s.boegen.end())
                it->second.wdsfPruefsumme = x[3].toInt(-1);
    }
    return verworfen;
}

DigiProtokollPruefung pruefeProtokolldatei(const QString &pfad, const QJsonObject &anker)
{
    DigiProtokollPruefung pruefung;
    pruefung.text = QSATZ("keine Protokolldatei");
    if (QFile p(pfad); p.open(QIODevice::ReadOnly)) {
        QByteArray inhalt = p.readAll();
        if (!inhalt.isEmpty() && !inhalt.endsWith('\n'))
            inhalt.truncate(inhalt.lastIndexOf('\n') + 1);
        return pruefeDigiProtokoll(inhalt, anker.isEmpty() ? -1 : anker["nr"].toInteger(), anker["hash"].toString());
    }
    if (!anker.isEmpty() && anker["nr"].toInteger() > 0) {
        pruefung.ok = false;
        pruefung.text = QSATZ("Protokolldatei fehlt, der Digi-Zustand kennt %1 Einträge.").arg(anker["nr"].toInteger());
    }
    return pruefung;
}

} // namespace tz::digi
