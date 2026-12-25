#include "layoutdatei.h"
#include "kern/qsatz.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }
std::string s(const QJsonValue &v) { return v.toString().toStdString(); }

const char *const kArt[] = {"urkunde", "startnummer"};
const char *const kObjektArt[] = {"text", "bild", "linie", "rahmen"};
const char *const kFormat[] = {"A4", "A5", "eigen"};

template <std::size_t N>
int index(const char *const (&namen)[N], const QString &wert, int ersatz)
{
    for (std::size_t i = 0; i < N; ++i)
        if (wert == QLatin1String(namen[i]))
            return static_cast<int>(i);
    return ersatz;
}

QJsonObject objektNachJson(const LayoutObjekt &o)
{
    QJsonObject j{{"art", kObjektArt[static_cast<int>(o.art)]},
                  {"x", o.x},
                  {"y", o.y},
                  {"b", o.b},
                  {"h", o.h}};
    switch (o.art) {
    case LayoutObjektArt::Text:
        j["text"] = q(o.text);
        if (o.uebersetzbar)
            j["uebersetzbar"] = true;
        j["schrift"] = q(o.schrift);
        j["punkt"] = o.punkt;
        j["fett"] = o.fett;
        j["kursiv"] = o.kursiv;
        j["ausrichtung"] = o.ausrichtung;
        j["farbe"] = q(o.farbe);
        break;
    case LayoutObjektArt::Bild:
        j["bild"] = q(o.bild);
        break;
    case LayoutObjektArt::Linie:
    case LayoutObjektArt::Rahmen:
        j["farbe"] = q(o.farbe);
        j["strichMm"] = o.strichMm;
        break;
    }
    return j;
}

LayoutObjekt objektAusJson(const QJsonObject &j)
{
    LayoutObjekt o;
    o.art = static_cast<LayoutObjektArt>(index(kObjektArt, j["art"].toString(), 0));
    o.x = j["x"].toDouble();
    o.y = j["y"].toDouble();
    o.b = j["b"].toDouble(o.b);
    o.h = j["h"].toDouble(o.h);
    o.text = s(j["text"]);
    o.uebersetzbar = j["uebersetzbar"].toBool(false);
    if (j.contains("schrift"))
        o.schrift = s(j["schrift"]);
    o.punkt = j["punkt"].toDouble(o.punkt);
    o.fett = j["fett"].toBool();
    o.kursiv = j["kursiv"].toBool();
    o.ausrichtung = j["ausrichtung"].toInt(o.ausrichtung);
    if (j.contains("farbe"))
        o.farbe = s(j["farbe"]);
    o.strichMm = j["strichMm"].toDouble(0);
    o.bild = s(j["bild"]);
    return o;
}

QJsonObject bildNachJson(const LayoutBild &b)
{
    return QJsonObject{{"kennung", q(b.kennung)}, {"typ", q(b.typ)}, {"daten", q(b.daten)}};
}

LayoutBild bildAusJson(const QJsonObject &j) { return LayoutBild{s(j["kennung"]), s(j["typ"]), s(j["daten"])}; }

void setzeFehler(QString *fehler, const QString &text)
{
    if (fehler)
        *fehler = text;
}

} // namespace

QJsonObject layoutNachJson(const Layout &l)
{
    QJsonArray objekte;
    for (const LayoutObjekt &o : l.objekte)
        objekte.append(objektNachJson(o));
    QJsonObject j{{"kennung", q(l.kennung)},
                  {"name", q(l.name)},
                  {"art", kArt[static_cast<int>(l.art)]},
                  {"format", kFormat[static_cast<int>(l.format)]},
                  {"quer", l.quer},
                  {"objekte", objekte},
                  {"hintergrund", q(l.hintergrund)},
                  {"hintergrundDrucken", l.hintergrundDrucken}};
    if (l.format == Seitenformat::Eigen) {
        j["breiteMm"] = l.breiteMm;
        j["hoeheMm"] = l.hoeheMm;
    }
    return j;
}

Layout layoutAusJson(const QJsonObject &j)
{
    Layout l;
    l.kennung = s(j["kennung"]);
    l.name = s(j["name"]);
    l.art = static_cast<LayoutArt>(index(kArt, j["art"].toString(), 0));
    l.format = static_cast<Seitenformat>(index(kFormat, j["format"].toString(), 0));
    l.quer = j["quer"].toBool();
    l.breiteMm = j["breiteMm"].toDouble(l.breiteMm);
    l.hoeheMm = j["hoeheMm"].toDouble(l.hoeheMm);
    for (const QJsonValue &w : j["objekte"].toArray())
        l.objekte.push_back(objektAusJson(w.toObject()));
    l.hintergrund = s(j["hintergrund"]);
    l.hintergrundDrucken = j["hintergrundDrucken"].toBool(false);
    return l;
}

void layoutsInsJson(const Veranstaltung &v, QJsonObject &o)
{
    if (v.layouts.empty() && v.urkundenLayout.empty() && v.startnummernLayout.empty()
        && v.startnummernWerbebild.empty())
        return;
    QJsonArray layouts;
    for (const Layout &l : v.layouts)
        layouts.append(layoutNachJson(l));
    QJsonArray bilder;
    for (const LayoutBild &b : benutzteLayoutBilder(v.layouts, v.layoutBilder, v.startnummernWerbebild))
        bilder.append(bildNachJson(b));
    o["layouts"] = layouts;
    o["layoutBilder"] = bilder;
    QJsonObject wahl{{"urkunde", q(v.urkundenLayout)}, {"startnummer", q(v.startnummernLayout)}};
    if (!v.startnummernWerbebild.empty())
        wahl["werbebild"] = q(v.startnummernWerbebild);
    o["layoutWahl"] = wahl;
}

void layoutsAusJson(const QJsonObject &o, Veranstaltung &v)
{
    v.layouts.clear();
    v.layoutBilder.clear();
    for (const QJsonValue &w : o["layouts"].toArray())
        v.layouts.push_back(layoutAusJson(w.toObject()));
    for (const QJsonValue &w : o["layoutBilder"].toArray())
        v.layoutBilder.push_back(bildAusJson(w.toObject()));
    const QJsonObject wahl = o["layoutWahl"].toObject();
    v.urkundenLayout = s(wahl["urkunde"]);
    v.startnummernLayout = s(wahl["startnummer"]);
    v.startnummernWerbebild = s(wahl["werbebild"]);
    if (!findeLayoutBild(v.layoutBilder, v.startnummernWerbebild))
        v.startnummernWerbebild.clear();
    // Verweis auf ein fehlendes Layout: Vorgabe statt Fehler.
    if (!findeLayout(v.layouts, v.urkundenLayout))
        v.urkundenLayout.clear();
    if (!gueltigeStartnummernWahl(v.layouts, v.startnummernLayout))
        v.startnummernLayout.clear();
}

QJsonObject layoutVorlageNachJson(const Layout &l, const std::vector<LayoutBild> &bilder)
{
    QJsonArray b;
    for (const LayoutBild &x : benutzteLayoutBilder({l}, bilder))
        b.append(bildNachJson(x));
    return QJsonObject{{"art", "tanzturnier-layout"}, {"format", 1}, {"layout", layoutNachJson(l)}, {"bilder", b}};
}

bool layoutVorlageAusJson(const QJsonObject &o, Layout &l, std::vector<LayoutBild> &bilder, QString *fehler)
{
    if (o["art"].toString() != QLatin1String("tanzturnier-layout") || !o["layout"].isObject()) {
        setzeFehler(fehler, QSATZ("Die Datei ist keine Layout-Vorlage."));
        return false;
    }
    if (o["format"].toInt() < 1 || o["format"].toInt() > 1) {
        setzeFehler(fehler, QSATZ("Unbekannte Formatversion %1 der Layout-Vorlage").arg(o["format"].toInt()));
        return false;
    }
    l = layoutAusJson(o["layout"].toObject());
    bilder.clear();
    for (const QJsonValue &w : o["bilder"].toArray())
        bilder.push_back(bildAusJson(w.toObject()));
    return true;
}

bool speichereLayoutVorlage(const Layout &l, const std::vector<LayoutBild> &bilder, const QString &pfad, QString *fehler)
{
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly)) {
        setzeFehler(fehler, f.errorString());
        return false;
    }
    f.write(QJsonDocument(layoutVorlageNachJson(l, bilder)).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        setzeFehler(fehler, f.errorString());
        return false;
    }
    return true;
}

bool ladeLayoutVorlage(const QString &pfad, Layout &l, std::vector<LayoutBild> &bilder, QString *fehler)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        setzeFehler(fehler, f.errorString());
        return false;
    }
    QJsonParseError p;
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &p);
    if (p.error != QJsonParseError::NoError) {
        setzeFehler(fehler, p.errorString());
        return false;
    }
    return layoutVorlageAusJson(d.object(), l, bilder, fehler);
}

std::string neueLayoutKennung() { return QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(); }

std::string uebernimmLayout(Veranstaltung &v, Layout l, const std::vector<LayoutBild> &bilder)
{
    l.kennung = neueLayoutKennung();
    for (const LayoutBild &b : bilder)
        if (!findeLayoutBild(v.layoutBilder, b.kennung))
            v.layoutBilder.push_back(b);
    v.layouts.push_back(std::move(l));
    return v.layouts.back().kennung;
}

} // namespace tz
