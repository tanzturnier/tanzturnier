#include "daten/regelwerkdatei.h"

#include "kern/ablaufdefinition.h"
#include "kern/engine.h"
#include "kern/ajs.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <climits>
#include <cmath>
#include <optional>
#include <set>

namespace tz {

namespace {

// Ganze Zahl im Wertebereich von int? Vor jedem static_cast<int> zu prüfen:
// ein Wert außerhalb (1e10, 1e300, inf) wäre sonst undefiniertes Verhalten.
bool ganzeZahl(double d) { return std::isfinite(d) && d >= INT_MIN && d <= INT_MAX && d == std::trunc(d); }
bool ganzeZahl(const QJsonValue &v) { return v.isDouble() && ganzeZahl(v.toDouble()); }

// Feldbezogene Prüfung: jeder Zugriff nennt den Pfad, Fehler werden gesammelt.
class Pruefer
{
public:
    QStringList fehler;
    QStringList warnungen;
    // Schema 2 (Regel-Engine-Entwurf 4.5): unbekanntes Feld ist ein Fehler statt
    // einer Warnung. Schema 1 bleibt bei der Warnung.
    bool streng = false;

    void fehl(const QString &pfad, const QString &was) { fehler << QStringLiteral("Feld %1: %2").arg(pfad, was); }

    // Unbekanntes Feld: Warnung (Schema 1) bzw. Fehler (Schema 2).
    void unbekannt(const QString &pfad, const QString &warnung)
    {
        if (streng)
            fehl(pfad, QStringLiteral("unbekannt (in Schema 2 nicht zulässig)"));
        else
            warnungen << QStringLiteral("Feld %1: %2").arg(pfad, warnung);
    }

    // Unbekannte Felder melden (Warnung bzw. Fehler, siehe `streng`).
    void nurBekannte(const QJsonObject &o, const QString &pfad, std::initializer_list<const char *> bekannt)
    {
        for (auto it = o.begin(); it != o.end(); ++it) {
            bool ok = false;
            for (const char *b : bekannt)
                ok = ok || it.key() == QLatin1String(b);
            if (!ok)
                unbekannt(unter(pfad, it.key()), QStringLiteral("unbekannt, wird ignoriert"));
        }
    }

    static QString unter(const QString &pfad, const QString &k) { return pfad.isEmpty() ? k : pfad + u'.' + k; }

    bool da(const QJsonObject &o, const QString &pfad, const char *k)
    {
        if (o.contains(QLatin1String(k)))
            return true;
        fehl(unter(pfad, QLatin1String(k)), QStringLiteral("fehlt (Pflichtfeld)"));
        return false;
    }

    std::string text(const QJsonObject &o, const QString &pfad, const char *k, bool pflicht = true)
    {
        if (!o.contains(QLatin1String(k))) {
            if (pflicht)
                da(o, pfad, k);
            return {};
        }
        const QJsonValue v = o.value(QLatin1String(k));
        if (!v.isString()) {
            fehl(unter(pfad, QLatin1String(k)), QStringLiteral("Text erwartet"));
            return {};
        }
        return v.toString().toStdString();
    }

    int zahl(const QJsonObject &o, const QString &pfad, const char *k, int min, int vorgabe = 0, bool pflicht = true)
    {
        if (!o.contains(QLatin1String(k))) {
            if (pflicht)
                da(o, pfad, k);
            return vorgabe;
        }
        const QJsonValue v = o.value(QLatin1String(k));
        const double d = v.toDouble();
        if (!ganzeZahl(v)) {
            fehl(unter(pfad, QLatin1String(k)), QStringLiteral("ganze Zahl erwartet"));
            return vorgabe;
        }
        if (d < min) {
            fehl(unter(pfad, QLatin1String(k)), QStringLiteral("mindestens %1 erwartet, gefunden %2").arg(min).arg(d));
            return vorgabe;
        }
        return static_cast<int>(d);
    }

    bool janein(const QJsonObject &o, const QString &pfad, const char *k, bool vorgabe = false, bool pflicht = true)
    {
        if (!o.contains(QLatin1String(k))) {
            if (pflicht)
                da(o, pfad, k);
            return vorgabe;
        }
        const QJsonValue v = o.value(QLatin1String(k));
        if (!v.isBool()) {
            fehl(unter(pfad, QLatin1String(k)), QStringLiteral("true oder false erwartet"));
            return vorgabe;
        }
        return v.toBool();
    }

    QJsonObject objekt(const QJsonObject &o, const QString &pfad, const char *k, bool pflicht = true)
    {
        if (!o.contains(QLatin1String(k))) {
            if (pflicht)
                da(o, pfad, k);
            return {};
        }
        const QJsonValue v = o.value(QLatin1String(k));
        if (!v.isObject()) {
            fehl(unter(pfad, QLatin1String(k)), QStringLiteral("Objekt erwartet"));
            return {};
        }
        return v.toObject();
    }

    QJsonArray liste(const QJsonObject &o, const QString &pfad, const char *k, bool pflicht = true)
    {
        if (!o.contains(QLatin1String(k))) {
            if (pflicht)
                da(o, pfad, k);
            return {};
        }
        const QJsonValue v = o.value(QLatin1String(k));
        if (!v.isArray()) {
            fehl(unter(pfad, QLatin1String(k)), QStringLiteral("Liste erwartet"));
            return {};
        }
        return v.toArray();
    }

    std::vector<std::string> texte(const QJsonObject &o, const QString &pfad, const char *k, bool pflicht = true)
    {
        std::vector<std::string> l;
        const QJsonArray a = liste(o, pfad, k, pflicht);
        for (int i = 0; i < a.size(); ++i) {
            if (!a[i].isString())
                fehl(QStringLiteral("%1[%2]").arg(unter(pfad, QLatin1String(k))).arg(i), QStringLiteral("Text erwartet"));
            else
                l.push_back(a[i].toString().toStdString());
        }
        return l;
    }

    std::vector<int> zahlen(const QJsonObject &o, const QString &pfad, const char *k, bool pflicht = true)
    {
        std::vector<int> l;
        const QJsonArray a = liste(o, pfad, k, pflicht);
        for (int i = 0; i < a.size(); ++i) {
            const double d = a[i].toDouble();
            if (!ganzeZahl(a[i]))
                fehl(QStringLiteral("%1[%2]").arg(unter(pfad, QLatin1String(k))).arg(i), QStringLiteral("ganze Zahl erwartet"));
            else
                l.push_back(static_cast<int>(d));
        }
        return l;
    }

    std::string auswahl(const QJsonObject &o, const QString &pfad, const char *k, std::initializer_list<const char *> erlaubt,
                        const QString &art = QStringLiteral("Wert"))
    {
        const std::string s = text(o, pfad, k);
        if (!o.contains(QLatin1String(k)) || !o.value(QLatin1String(k)).isString())
            return s;
        QStringList l;
        for (const char *e : erlaubt) {
            if (s == e)
                return s;
            l << QString::fromLatin1(e);
        }
        fehl(unter(pfad, QLatin1String(k)),
             QStringLiteral("unbekannte%1 %2 „%3“ (erlaubt: %4)")
                 .arg(art == QStringLiteral("Verfahrenskennung") ? QStringLiteral("") : QStringLiteral("r"), art,
                      QString::fromStdString(s), l.join(QStringLiteral(", "))));
        return s;
    }
};

bool istDatumOderLeer(const std::string &s)
{
    static const QRegularExpression re(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));
    return s.empty() || re.match(QString::fromStdString(s)).hasMatch();
}

QString zeileSpalte(const QByteArray &json, int offset)
{
    int zeile = 1, spalte = 1;
    for (int i = 0; i < offset && i < json.size(); ++i) {
        if (json[i] == '\n') {
            ++zeile;
            spalte = 1;
        } else {
            ++spalte;
        }
    }
    return QStringLiteral("Zeile %1, Spalte %2").arg(zeile).arg(spalte);
}

// constexpr: konstant initialisiert, unabhängig von der Reihenfolge der
// statischen Initialisierung (MSVC initialisiert `const` hier ggf. dynamisch).
constexpr std::initializer_list<const char *> kZustaendige ={"turnierleiter", "veranstalter", "chairperson"};

// Wo das AJS mit Skating gilt und mit wie vielen Kriterien je Rundentyp.
void leseSkatingGeltung(Pruefer &p, const QJsonObject &g, const QString &G, AjsRegeln &a)
{
    p.nurBekannte(g, G, {"formen", "kriterien", "ermessen", "kommentar"});
    AjsGeltung x;
    x.formen = p.texte(g, G, "formen");
    x.kommentar = p.text(g, G, "kommentar", false);
    x.ermessen = p.janein(g, G, "ermessen", false, false);
    // Die Rundentypen sind die Schlüssel der Kriterien: Was hier fehlt, wird mit Kreuzen oder Plätzen gewertet.
    const QString T = G + QStringLiteral(".kriterien");
    const QJsonObject ko = p.objekt(g, G, "kriterien");
    for (auto it = ko.begin(); it != ko.end(); ++it) {
        const std::string typ = it.key().toStdString();
        const int n = it.value().toInt();
        if (typ != "viertelfinale" && typ != "halbfinale" && typ != "finale")
            p.fehl(Pruefer::unter(T, it.key()), QStringLiteral("unbekannter Rundentyp (erlaubt: viertelfinale, halbfinale, finale)"));
        else if (!ganzeZahl(it.value()) || (n != 1 && n != 2 && n != 4))
            p.fehl(Pruefer::unter(T, it.key()), QStringLiteral("1, 2 oder 4 erwartet"));
        else {
            x.runden.push_back(typ);
            x.kriterien.emplace_back(typ, n);
        }
    }
    // JSON sortiert nach Namen; überall sonst stehen die Runden in der Reihenfolge des Turniers.
    const auto spaet = [](const std::string &typ) { return typ == "viertelfinale" ? 0 : typ == "halbfinale" ? 1 : 2; };
    std::sort(x.runden.begin(), x.runden.end(), [&](const auto &l, const auto &r) { return spaet(l) < spaet(r); });
    std::sort(x.kriterien.begin(), x.kriterien.end(), [&](const auto &l, const auto &r) { return spaet(l.first) < spaet(r.first); });
    if (g.value(QLatin1String("kriterien")).isObject() && ko.isEmpty())
        p.fehl(T, QStringLiteral("mindestens ein Rundentyp erwartet"));
    a.geltung.push_back(std::move(x));
}

// AJS mit Skating („AJS 24“, docs/wdsf-ajs24.md): Toleranz, Fenster, Rundung und
// Gruppen gibt es dort nicht. Sie stehen deshalb auch nicht im Block; jedes dieser
// Felder wäre unbekannt und wird gemeldet.
void leseAjsMitSkating(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    p.nurBekannte(o, A, {"fassung", "verfahren", "quelle", "komponenten", "werte", "abzug", "fehlendeWertung",
                         "ungeradeWertungsrichter", "geltung", "startgruppen", "wettbewerbsarten", "finaleTanzfolge", "kommentar"});
    a.quelle = p.text(o, A, "quelle", false);
    a.gruppen = {"alle"};
    a.toleranzen.clear();
    a.wertungsrichter.clear();
    a.gruppenGleichGross = false;
    a.gleichstand = "skating";
    a.werteJeWrSolo = 4;
    const QJsonArray ka = p.liste(o, A, "komponenten");
    for (int i = 0; i < ka.size(); ++i) {
        const QString K = QStringLiteral("%1.komponenten[%2]").arg(A).arg(i);
        if (!ka[i].isObject()) {
            p.fehl(K, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject k = ka[i].toObject();
        p.nurBekannte(k, K, {"kuerzel", "name", "zusammen", "kommentar"});
        AjsKomponentenregel r;
        r.kuerzel = p.text(k, K, "kuerzel");
        r.name = p.text(k, K, "name", false);
        r.wert = i;
        r.zusammen = p.zahl(k, K, "zusammen", 0, 0);
        if (r.zusammen > 1)
            p.fehl(K + QStringLiteral(".zusammen"), QStringLiteral("0 oder 1 erwartet"));
        a.komponenten.push_back(std::move(r));
    }
    const auto zaehle = [&](int z) {
        return std::count_if(a.komponenten.begin(), a.komponenten.end(), [z](const AjsKomponentenregel &k) { return k.zusammen == z; });
    };
    if (o.value(QLatin1String("komponenten")).isArray() && (a.komponenten.size() != 4 || zaehle(0) == 0 || zaehle(1) == 0))
        p.fehl(A + QStringLiteral(".komponenten"), QStringLiteral("umgesetzt sind vier Komponenten, mit „zusammen“ auf 0 und 1 verteilt"));
    const QString W = A + QStringLiteral(".werte");
    const QJsonObject wo = p.objekt(o, A, "werte");
    p.nurBekannte(wo, W, {"min", "max", "schritt", "einheit", "kommentar"});
    a.wertMin = p.zahl(wo, W, "min", 0, 100);
    a.wertMax = p.zahl(wo, W, "max", 1, 1000);
    a.schritt = p.zahl(wo, W, "schritt", 1, 10);
    if (wo.contains(QLatin1String("einheit")))
        p.auswahl(wo, W, "einheit", {"hundertstel"});
    if (a.wertMax < a.wertMin)
        p.fehl(W + QStringLiteral(".max"), QStringLiteral("kleiner als min"));
    a.abzug = p.auswahl(o, A, "abzug", {"keiner"}, QStringLiteral("Verfahrenskennung"));
    a.fehlendeWertung = p.auswahl(o, A, "fehlendeWertung", {"ausgefallenMarkieren"}, QStringLiteral("Verfahrenskennung"));
    a.ungeradeWertungsrichter = p.janein(o, A, "ungeradeWertungsrichter", false, false);
    const QJsonArray ga = p.liste(o, A, "geltung");
    for (int i = 0; i < ga.size(); ++i) {
        const QString G = QStringLiteral("%1.geltung[%2]").arg(A).arg(i);
        if (!ga[i].isObject()) {
            p.fehl(G, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject g = ga[i].toObject();
        leseSkatingGeltung(p, g, G, a);
    }
    a.startgruppen = p.texte(o, A, "startgruppen");
    a.wettbewerbsarten = p.texte(o, A, "wettbewerbsarten", false);
    a.finaleTanzfolge = p.texte(o, A, "finaleTanzfolge");
    for (const auto &t : a.finaleTanzfolge)
        if (t != "gruppe" && t != "solo")
            p.fehl(A + QStringLiteral(".finaleTanzfolge"), QStringLiteral("nur „gruppe“ oder „solo“ erwartet"));
}

// Notensumme (WDSF Team Match, CR G.2): eine Note je Wertungsrichter und Auftritt, die Noten
// werden addiert. Toleranz, Gruppen, Gewichte und Rundung gibt es nicht; wie beim AJS mit
// Skating wären diese Felder unbekannt.
void leseNotensumme(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    p.nurBekannte(o, A, {"fassung", "verfahren", "quelle", "komponenten", "werte", "kommentar"});
    a.quelle = p.text(o, A, "quelle", false);
    a.gruppen = {"alle"};
    a.toleranzen.clear();
    a.wertungsrichter.clear();
    a.gruppenGleichGross = false;
    a.abzug = "keiner";
    a.werteJeWrSolo = 1;
    a.immerZweiWerte = true;
    const QJsonArray ka = p.liste(o, A, "komponenten");
    for (int i = 0; i < ka.size(); ++i) {
        const QString K = QStringLiteral("%1.komponenten[%2]").arg(A).arg(i);
        if (!ka[i].isObject()) {
            p.fehl(K, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject k = ka[i].toObject();
        p.nurBekannte(k, K, {"kuerzel", "name", "kommentar"});
        AjsKomponentenregel r;
        r.kuerzel = p.text(k, K, "kuerzel");
        r.name = p.text(k, K, "name", false);
        a.komponenten.push_back(std::move(r));
    }
    if (o.value(QLatin1String("komponenten")).isArray() && a.komponenten.size() != 1)
        p.fehl(A + QStringLiteral(".komponenten"), QStringLiteral("umgesetzt ist genau eine Note je Auftritt"));
    const QString W = A + QStringLiteral(".werte");
    const QJsonObject wo = p.objekt(o, A, "werte");
    p.nurBekannte(wo, W, {"min", "max", "schritt", "einheit", "kommentar"});
    a.wertMin = p.zahl(wo, W, "min", 0, 100);
    a.wertMax = p.zahl(wo, W, "max", 1, 300);
    a.schritt = p.zahl(wo, W, "schritt", 1, 50);
    if (wo.contains(QLatin1String("einheit")))
        p.auswahl(wo, W, "einheit", {"hundertstel"});
    if (a.wertMax < a.wertMin)
        p.fehl(W + QStringLiteral(".max"), QStringLiteral("kleiner als min"));
}

void leseStufen(Pruefer &p, const QJsonObject &k, const QString &K, AjsKomponentenregel &r)
{
    const QJsonArray sa = p.liste(k, K, "stufen");
    for (int j = 0; j < sa.size(); ++j) {
        const QJsonArray s = sa[j].toArray();
        if (s.size() != 2 || !s[0].isString() || s[0].toString().isEmpty() || !s[1].isDouble() || s[1].toInt() < 0 || s[1].toInt() != s[1].toDouble())
            p.fehl(QStringLiteral("%1.stufen[%2]").arg(K).arg(j), QStringLiteral("[Name, Hundertstel ab 0] erwartet"));
        else
            r.stufen.emplace_back(s[0].toString().toStdString(), s[1].toInt());
    }

}

void leseKlassenAbProzent(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    const QJsonArray ga = o.contains(QLatin1String("klassenAbProzent")) ? p.liste(o, A, "klassenAbProzent") : QJsonArray();
    for (int i = 0; i < ga.size(); ++i) {
        const QJsonArray x = ga[i].toArray();
        const int prozent = x.size() == 2 && x[1].isDouble() ? x[1].toInt(-1) : -1;
        if (x.size() != 2 || x[0].toString().isEmpty() || prozent < 0 || prozent > 100 || (!a.klassenAbProzent.empty() && prozent >= a.klassenAbProzent.back().second))
            p.fehl(QStringLiteral("%1.klassenAbProzent[%2]").arg(A).arg(i), QStringLiteral("[Klasse, Prozent] erwartet, beste Klasse zuerst"));
        else
            a.klassenAbProzent.emplace_back(x[0].toString().toStdString(), prozent);
    }
}

// Punkte und Buchstaben (TAF E.1.6) und Einstufung (TAF F.2.8.10): eine WR-Gruppe, Zahlen oder beschriftete Stufen.
void leseStufenwertung(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    const bool buchstaben = ajsBuchstaben(a);
    if (buchstaben)
        p.nurBekannte(o, A, {"fassung", "verfahren", "quelle", "komponenten", "werte", "buchstabenJeWr", "kommentar"});
    else
        p.nurBekannte(o, A, {"fassung", "verfahren", "quelle", "komponenten", "werte", "klassenAbProzent", "kommentar"});
    a.quelle = p.text(o, A, "quelle", false);
    a.gruppen = {"alle"};
    a.toleranzen.clear();
    a.wertungsrichter.clear();
    a.gruppenGleichGross = false;
    a.abzug = "keiner";
    a.immerZweiWerte = true;
    if (buchstaben && o.contains(QLatin1String("buchstabenJeWr")))
        a.buchstabenJeWr = p.zahl(o, A, "buchstabenJeWr", 1);
    const QJsonArray ka = p.liste(o, A, "komponenten");
    int mitStufen = 0;
    for (int i = 0; i < ka.size(); ++i) {
        const QString K = QStringLiteral("%1.komponenten[%2]").arg(A).arg(i);
        if (!ka[i].isObject()) {
            p.fehl(K, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject k = ka[i].toObject();
        p.nurBekannte(k, K, {"kuerzel", "name", "stufen", "hoechstens", "kommentar"});
        AjsKomponentenregel r;
        r.kuerzel = p.text(k, K, "kuerzel");
        r.name = p.text(k, K, "name", false);
        r.wert = i;
        if (k.contains(QLatin1String("stufen"))) {
            leseStufen(p, k, K, r);
            mitStufen += !r.stufen.empty();
        }
        r.hoechstens = p.zahl(k, K, "hoechstens", 1, 0, false);
        a.komponenten.push_back(std::move(r));
    }
    leseKlassenAbProzent(p, o, A, a);
    const bool mitPunkten = !buchstaben && !a.klassenAbProzent.empty();
    a.werteJeWrSolo = std::max(1, static_cast<int>(a.komponenten.size()));
    const bool passt = buchstaben ? mitStufen == 1 && a.komponenten.size() >= 2 && static_cast<int>(a.komponenten.size()) <= kAjsWerteHoechstens
                      : mitPunkten ? mitStufen == 0 && !a.komponenten.empty() && static_cast<int>(a.komponenten.size()) <= kAjsWerteHoechstens
                                  : mitStufen == 1 && a.komponenten.size() == 1;
    if (o.value(QLatin1String("komponenten")).isArray() && !passt)
        p.fehl(A + QStringLiteral(".komponenten"), buchstaben ? QStringLiteral("eine Komponente mit „stufen“ (die Buchstaben) und ein bis vier mit Punkten erwartet")
                                                              : QStringLiteral("genau eine Komponente mit „stufen“ (die Klassen) erwartet, mit „klassenAbProzent“ ein bis fünf mit Punkten"));
    if (!buchstaben && !mitPunkten)
        return;
    const QString W = A + QStringLiteral(".werte");
    const QJsonObject wo = p.objekt(o, A, "werte");
    p.nurBekannte(wo, W, {"min", "max", "schritt", "kommentar"});
    a.wertMin = p.zahl(wo, W, "min", 0, 100);
    a.wertMax = p.zahl(wo, W, "max", 1, 1000);
    a.schritt = p.zahl(wo, W, "schritt", 1, 100);
    if (a.wertMax < a.wertMin)
        p.fehl(W + QStringLiteral(".max"), QStringLiteral("kleiner als min"));
}

void leseAjsKomponente(Pruefer &p, const QJsonObject &k, const QString &K, bool vortrag, AjsRegeln &a)
{
    p.nurBekannte(k, K, {"kuerzel", "name", "gewicht", "gruppe", "wert", "kommentar"});
    AjsKomponentenregel r{p.text(k, K, "kuerzel"), p.text(k, K, "name", false), p.zahl(k, K, "gewicht", 1, 1000),
                          p.zahl(k, K, "gruppe", 0), p.zahl(k, K, "wert", 0)};
    if (r.gruppe >= static_cast<int>(a.gruppen.size()))
        p.fehl(K + QStringLiteral(".gruppe"), QStringLiteral("Gruppe %1 gibt es nicht").arg(r.gruppe));
    if (r.wert > (vortrag ? kAjsWerteHoechstens - 1 : 1))
        p.fehl(K + QStringLiteral(".wert"), vortrag ? QStringLiteral("0 bis %1 erwartet").arg(kAjsWerteHoechstens - 1) : QStringLiteral("0 oder 1 erwartet"));
    a.komponenten.push_back(std::move(r));
}

// Wertebereich, Toleranzen, Fenster und Rundung.
void leseAjsRechenweise(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    const QString W = A + QStringLiteral(".werte");
    const QJsonObject wo = p.objekt(o, A, "werte");
    p.nurBekannte(wo, W, {"min", "max", "schritt", "einheit", "kommentar"});
    a.wertMin = p.zahl(wo, W, "min", 0, 100);
    a.wertMax = p.zahl(wo, W, "max", 1, 1000);
    a.schritt = p.zahl(wo, W, "schritt", 1, 25);
    if (wo.contains(QLatin1String("einheit")))
        p.auswahl(wo, W, "einheit", {"hundertstel"});
    if (a.wertMax < a.wertMin)
        p.fehl(W + QStringLiteral(".max"), QStringLiteral("kleiner als min"));
    a.toleranzen = p.zahlen(o, A, "toleranzen");
    for (int t : a.toleranzen)
        if (t <= 0)
            p.fehl(A + QStringLiteral(".toleranzen"), QStringLiteral("nur positive Werte (Hundertstel)"));
    a.toleranzVorgabe = p.zahl(o, A, "toleranzVorgabe", 0, 0);
    if (a.toleranzVorgabe != 0 && std::find(a.toleranzen.begin(), a.toleranzen.end(), a.toleranzVorgabe) == a.toleranzen.end())
        p.fehl(A + QStringLiteral(".toleranzVorgabe"), QStringLiteral("0 oder eine der toleranzen erwartet"));
    const QString F = A + QStringLiteral(".fenster");
    const QJsonObject fo = p.objekt(o, A, "fenster");
    p.nurBekannte(fo, F, {"grenzenEinschliessen", "rueckfall", "kommentar"});
    a.grenzenEinschliessen = p.janein(fo, F, "grenzenEinschliessen");
    a.rueckfall = p.auswahl(fo, F, "rueckfall", {"mittelAlle"}, QStringLiteral("Verfahrenskennung"));
    const QString R = A + QStringLiteral(".rundung");
    const QJsonObject rd = p.objekt(o, A, "rundung");
    p.nurBekannte(rd, R, {"nachkommastellen", "art", "stelle", "kommentar"});
    a.nachkommastellen = p.zahl(rd, R, "nachkommastellen", 0, 3);
    if (rd.contains(QLatin1String("nachkommastellen")) && a.nachkommastellen != 3)
        p.fehl(R + QStringLiteral(".nachkommastellen"), QStringLiteral("nur 3 ist umgesetzt (Ergebnisse in Tausendsteln)"));
    a.rundung = p.auswahl(rd, R, "art", {"halbVonNullWeg"}, QStringLiteral("Verfahrenskennung"));
    p.auswahl(rd, R, "stelle", {"komponente"}, QStringLiteral("Verfahrenskennung"));
}

// Wie viele Werte ein Wertungsrichter abgibt; `vortrag`: bis fünf Werte je Vortrag.
void leseWerteJeWr(Pruefer &p, const QJsonObject &o, const QString &A, bool vortrag, AjsRegeln &a)
{
    const QString J = A + QStringLiteral(".werteJeWr");
    const QJsonObject jo = p.objekt(o, A, "werteJeWr");
    p.nurBekannte(jo, J, {"gruppe", "solo", "kommentar"});
    a.werteJeWrGruppe = p.zahl(jo, J, "gruppe", 1, 1);
    a.werteJeWrSolo = p.zahl(jo, J, "solo", 1, 2);
    if (vortrag) {
        if (a.werteJeWrGruppe != 1 || a.werteJeWrSolo > kAjsWerteHoechstens)
            p.fehl(J, QStringLiteral("umgesetzt sind gruppe 1 und solo 1 bis %1").arg(kAjsWerteHoechstens));
        // Jeder Wert des Bogens gehört zu mindestens einer Komponente, keine Komponente liest daneben.
        for (int w = 0; w < std::min(a.werteJeWrSolo, kAjsWerteHoechstens); ++w)
            if (std::none_of(a.komponenten.begin(), a.komponenten.end(), [w](const AjsKomponentenregel &k) { return k.wert == w; }))
                p.fehl(J + QStringLiteral(".solo"), QStringLiteral("für Wert %1 gibt es keine Komponente").arg(w));
        for (const AjsKomponentenregel &k : a.komponenten)
            if (k.wert >= a.werteJeWrSolo)
                p.fehl(J + QStringLiteral(".solo"), QStringLiteral("Komponente %1 hat keinen Wert").arg(QString::fromStdString(k.kuerzel)));
    } else if (a.werteJeWrGruppe != 1 || a.werteJeWrSolo != 2) {
        p.fehl(J, QStringLiteral("umgesetzt sind gruppe 1 und solo 2"));
    }
}

void leseGeltungstoleranz(Pruefer &p, const QJsonObject &g, const QString &G, const AjsRegeln &a, AjsGeltung &x)
{
    const QString T = G + QStringLiteral(".toleranz");
    const QJsonObject to = p.objekt(g, G, "toleranz");
    for (auto it = to.begin(); it != to.end(); ++it) {
        const std::string typ = it.key().toStdString();
        const double d = it.value().toDouble();
        if (std::find(x.runden.begin(), x.runden.end(), typ) == x.runden.end())
            p.fehl(Pruefer::unter(T, it.key()), QStringLiteral("Rundentyp steht nicht in runden"));
        else if (!ganzeZahl(it.value()))
            p.fehl(Pruefer::unter(T, it.key()), QStringLiteral("ganze Zahl erwartet (Hundertstel)"));
        else if (std::find(a.toleranzen.begin(), a.toleranzen.end(), static_cast<int>(d)) == a.toleranzen.end())
            p.fehl(Pruefer::unter(T, it.key()), QStringLiteral("eine der toleranzen erwartet"));
        else
            x.toleranz.emplace_back(typ, static_cast<int>(d));
    }
}

void leseAjsGeltung(Pruefer &p, const QJsonObject &g, const QString &G, AjsRegeln &a)
{
    p.nurBekannte(g, G, {"formen", "runden", "toleranz", "festlegung", "ermessen", "kommentar"});
    AjsGeltung x{p.texte(g, G, "formen"), p.texte(g, G, "runden"), p.text(g, G, "kommentar", false), {}, {}, false};
    for (const auto &r : x.runden)
        if (r != "viertelfinale" && r != "halbfinale" && r != "finale")
            p.fehl(G + QStringLiteral(".runden"), QStringLiteral("unbekannter Rundentyp „%1“ (erlaubt: viertelfinale, halbfinale, finale)")
                                                      .arg(QString::fromStdString(r)));
    // Optional (Chairperson's Handbook 4.2, 2026-12-20): Toleranz je Rundentyp,
    // Festlegung durch die Chairperson, AJS nach Ermessen.
    if (g.contains(QLatin1String("toleranz"))) {
        leseGeltungstoleranz(p, g, G, a, x);
    }
    if (g.contains(QLatin1String("festlegung")))
        x.festlegung = p.auswahl(g, G, "festlegung", {"chairperson"});
    if (x.festlegung == "chairperson" && !x.toleranz.empty())
        p.fehl(G + QStringLiteral(".toleranz"), QStringLiteral("bei festlegung „chairperson“ keine Vorgabe"));
    x.ermessen = p.janein(g, G, "ermessen", false, false);
    a.geltung.push_back(std::move(x));
}

void leseAjsVerfahren(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    a.verfahren = p.text(o, A, "verfahren");
    if (o.value(QLatin1String("verfahren")).isString() && !ajsVerfahrenUmgesetzt(a.verfahren)) {
        QStringList l;
        for (const auto &k : ajsVerfahrenListe())
            l << QString::fromStdString(k);
        p.fehl(A + QStringLiteral(".verfahren"),
               QStringLiteral("AJS-Verfahren „%1“ ist in diesem Programm nicht umgesetzt (bekannt: %2). Es wird nicht "
                              "mit einem anderen Verfahren gerechnet.")
                   .arg(QString::fromStdString(a.verfahren), l.join(QStringLiteral(", "))));
    }
}

// AJS-Block (eigenständig versioniert, kern/ajsregeln.h). Streng: unbekannte
// Verfahren, Rundungen, Rückfälle … werden abgelehnt, nie umgedeutet.
void leseAjs(Pruefer &p, const QJsonObject &o, const QString &A, AjsRegeln &a)
{
    AjsRegeln v;
    v.verfahren = o.value(QLatin1String("verfahren")).toString().toStdString();
    const bool skating = ajsMitSkating(v), noten = ajsNotensumme(v), stufen = ajsBuchstaben(v) || ajsEinstufung(v);
    if (!skating && !noten && !stufen)
        p.nurBekannte(o, A, {"fassung", "verfahren", "quelle", "komponenten", "gruppen", "werte", "toleranzen", "toleranzVorgabe",
                             "fenster", "rundung", "gleichstand", "abzug", "fehlendeWertung", "wertungsrichter",
                             "gruppenGleichGross", "werteJeWr", "geltung", "startgruppen", "wettbewerbsarten", "finaleTanzfolge", "immerZweiWerte", "kommentar"});
    a = AjsRegeln{};
    a.vorhanden = true;
    a.fassung = p.text(o, A, "fassung");
    if (o.value(QLatin1String("fassung")).isString() && a.fassung.empty())
        p.fehl(A + QStringLiteral(".fassung"), QStringLiteral("darf nicht leer sein"));
    leseAjsVerfahren(p, o, A, a);
    if (skating)
        return leseAjsMitSkating(p, o, A, a);
    if (noten)
        return leseNotensumme(p, o, A, a);
    if (stufen)
        return leseStufenwertung(p, o, A, a);
    const bool vortrag = o.value(QLatin1String("immerZweiWerte")).toBool(); // bis fünf Werte je Vortrag
    a.quelle = p.text(o, A, "quelle", false);
    a.gruppen = p.texte(o, A, "gruppen");
    if (o.value(QLatin1String("gruppen")).isArray() && a.gruppen.size() < 1)
        p.fehl(A + QStringLiteral(".gruppen"), QStringLiteral("mindestens eine Gruppe erwartet"));
    const QJsonArray ka = p.liste(o, A, "komponenten");
    for (int i = 0; i < ka.size(); ++i) {
        const QString K = QStringLiteral("%1.komponenten[%2]").arg(A).arg(i);
        if (!ka[i].isObject()) {
            p.fehl(K, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject k = ka[i].toObject();
        leseAjsKomponente(p, k, K, vortrag, a);
    }
    if (o.value(QLatin1String("komponenten")).isArray() && a.komponenten.empty())
        p.fehl(A + QStringLiteral(".komponenten"), QStringLiteral("mindestens eine Komponente erwartet"));
    leseAjsRechenweise(p, o, A, a);
    a.gleichstand = p.auswahl(o, A, "gleichstand", {"geteilt"}, QStringLiteral("Verfahrenskennung"));
    a.abzug = p.auswahl(o, A, "abzug", {"tanz", "keiner"}, QStringLiteral("Verfahrenskennung"));
    a.fehlendeWertung = p.auswahl(o, A, "fehlendeWertung", {"ausgefallenMarkieren"}, QStringLiteral("Verfahrenskennung"));
    a.wertungsrichter = p.zahlen(o, A, "wertungsrichter");
    a.gruppenGleichGross = p.janein(o, A, "gruppenGleichGross");
    leseWerteJeWr(p, o, A, vortrag, a);
    const QJsonArray ga = p.liste(o, A, "geltung");
    for (int i = 0; i < ga.size(); ++i) {
        const QString G = QStringLiteral("%1.geltung[%2]").arg(A).arg(i);
        if (!ga[i].isObject()) {
            p.fehl(G, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject g = ga[i].toObject();
        leseAjsGeltung(p, g, G, a);
    }
    a.startgruppen = p.texte(o, A, "startgruppen");
    a.wettbewerbsarten = p.texte(o, A, "wettbewerbsarten", false);
    a.immerZweiWerte = p.janein(o, A, "immerZweiWerte", false, false);
    a.finaleTanzfolge = p.texte(o, A, "finaleTanzfolge", !a.immerZweiWerte);
    for (const auto &t : a.finaleTanzfolge)
        if (t != "gruppe" && t != "solo")
            p.fehl(A + QStringLiteral(".finaleTanzfolge"), QStringLiteral("nur „gruppe“ oder „solo“ erwartet"));
}

// Finale mit Solotänzen unter Skating (WDSF „Revised Format“, seit 2026-12-26).
void leseSolofinale(Pruefer &p, const QJsonObject &o, const QString &F, Solofinalregeln &r)
{
    p.nurBekannte(o, F, {"formen", "startgruppen", "jahr", "taenze", "orte", "quelle", "kommentar"});
    r = {};
    if (o.contains(QLatin1String("jahr")))
        r.jahr = p.zahl(o, F, "jahr", 2000);
    r.vorhanden = true;
    r.formen = p.texte(o, F, "formen");
    r.startgruppen = p.texte(o, F, "startgruppen");
    const QJsonObject t = p.objekt(o, F, "taenze");
    for (auto it = t.begin(); it != t.end(); ++it)
        r.taenze.push_back({{}, it.key().toStdString(), p.texte(t, F + QStringLiteral(".taenze"), it.key().toUtf8().constData()), {}});
    if (r.taenze.empty())
        p.fehl(F + QStringLiteral(".taenze"), QStringLiteral("mindestens eine Turnierart erwartet"));
    // Grand Slams: je Ort eine eigene Tanzfolge, der zweite und der vierte Tanz sind solo.
    const QJsonArray ol = p.liste(o, F, "orte", false);
    for (int i = 0; i < ol.size(); ++i) {
        const QString O = QStringLiteral("%1.orte[%2]").arg(F).arg(i);
        if (!ol[i].isObject()) {
            p.fehl(O, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject j = ol[i].toObject();
        p.nurBekannte(j, O, {"ort", "formen", "folge", "duell", "kommentar"});
        Solofinalort x;
        x.ort = p.text(j, O, "ort");
        x.formen = p.texte(j, O, "formen");
        x.duell = p.janein(j, O, "duell", false, false);
        if (x.duell && j.contains(QLatin1String("folge")))
            p.fehl(O + QStringLiteral(".folge"), QStringLiteral("nicht zusammen mit „duell“"));
        const QJsonObject fo = x.duell ? QJsonObject() : p.objekt(j, O, "folge");
        for (auto it = fo.begin(); it != fo.end(); ++it) {
            Klassentaenze k{{}, it.key().toStdString(), p.texte(fo, O + QStringLiteral(".folge"), it.key().toUtf8().constData()), {}};
            if (k.ohne.size() != 5)
                p.fehl(O + QStringLiteral(".folge.") + it.key(), QStringLiteral("fünf Tänze erwartet"));
            x.folge.push_back(std::move(k));
        }
        r.orte.push_back(std::move(x));
    }
}

// Equality-Block (TSO 2027 Anhang 8, seit 2026-12-21). Schema 1 und 2 lesen
// ihn gleich; unbekannte Felder sind in Schema 1 eine Warnung, in Schema 2 ein
// Fehler (Pruefer::streng). Kürzel und Startgruppen prüft
// `pruefeEqualityVerweise`, sobald die Wettbewerbsarten gelesen sind.
constexpr std::initializer_list<const char *> kEqualityFundstellen = {
    "pilot", "turnierformen", "serien", "ausgeschlossen", "startgruppen", "naechstjuengere", "mindestalter", "aufstieg"};

void leseEquality(Pruefer &p, const QJsonObject &o, const QString &E, Equalityregeln &e)
{
    p.nurBekannte(o, E, {"gueltigAb", "gueltigBis", "turnierformen", "serien", "ausgeschlosseneFormen", "startgruppen",
                         "altersfolge", "naechstjuengereAb", "mindestalter", "aufstiegswertung", "fundstellen", "kommentar"});
    e = Equalityregeln{};
    e.vorhanden = true;
    e.gueltigAb = p.text(o, E, "gueltigAb");
    e.gueltigBis = p.text(o, E, "gueltigBis");
    for (const auto &[k, w] : {std::pair{"gueltigAb", e.gueltigAb}, std::pair{"gueltigBis", e.gueltigBis}})
        if (!istDatumOderLeer(w))
            p.fehl(E + u'.' + QLatin1String(k), QStringLiteral("Datum JJJJ-MM-TT oder leer erwartet"));
    if (!e.gueltigAb.empty() && !e.gueltigBis.empty() && e.gueltigBis < e.gueltigAb)
        p.fehl(E + QStringLiteral(".gueltigBis"), QStringLiteral("liegt vor gueltigAb"));
    e.turnierformen = p.texte(o, E, "turnierformen");
    e.serien = p.texte(o, E, "serien", false);
    e.ausgeschlosseneFormen = p.texte(o, E, "ausgeschlosseneFormen", false);
    e.startgruppen = p.texte(o, E, "startgruppen");
    if (o.value(QLatin1String("startgruppen")).isArray() && e.startgruppen.empty())
        p.fehl(E + QStringLiteral(".startgruppen"), QStringLiteral("darf nicht leer sein"));
    e.altersfolge = p.texte(o, E, "altersfolge", false);
    e.naechstjuengereAb = p.text(o, E, "naechstjuengereAb", false);
    if (!e.naechstjuengereAb.empty()
        && std::find(e.altersfolge.begin(), e.altersfolge.end(), e.naechstjuengereAb) == e.altersfolge.end())
        p.fehl(E + QStringLiteral(".naechstjuengereAb"), QStringLiteral("nicht in altersfolge"));
    e.mindestalter = p.zahl(o, E, "mindestalter", 0, 0, false);
    e.aufstiegswertung = p.janein(o, E, "aufstiegswertung");
    const QString FS = E + QStringLiteral(".fundstellen");
    const QJsonObject fso = p.objekt(o, E, "fundstellen");
    for (const char *k : kEqualityFundstellen)
        if (fso.contains(QLatin1String(k)))
            e.fundstellen.emplace_back(k, p.text(fso, FS, k));
    if (!fso.contains(QLatin1String("pilot")))
        p.fehl(FS + QStringLiteral(".pilot"), QStringLiteral("fehlt (Pflichtfeld)"));
    p.nurBekannte(fso, FS, kEqualityFundstellen);
}

// Kürzel und Startgruppen des Equality-Blocks müssen in einer Wettbewerbsart
// vorkommen (Tippfehler sonst stille Nicht-Prüfung).
void pruefeEqualityVerweise(Pruefer &p, const Regelwerk &r)
{
    const Equalityregeln &e = r.regeln.equality;
    if (!e.vorhanden)
        return;
    auto formBekannt = [&](const std::string &k) {
        for (const auto &w : r.wettbewerbsarten)
            if (w.turnierform(k))
                return true;
        return false;
    };
    auto gruppeBekannt = [&](const std::string &g) {
        for (const auto &w : r.wettbewerbsarten)
            if (std::find(w.startgruppen.begin(), w.startgruppen.end(), g) != w.startgruppen.end())
                return true;
        return false;
    };
    const QString E = QStringLiteral("regeln.equality");
    auto pruefe = [&](const char *feld, const std::vector<std::string> &l, auto bekannt, const QString &was) {
        for (std::size_t i = 0; i < l.size(); ++i)
            if (!bekannt(l[i]))
                p.fehl(QStringLiteral("%1.%2[%3]").arg(E, QLatin1String(feld)).arg(i),
                       QStringLiteral("%1 „%2“ in keiner Wettbewerbsart").arg(was, QString::fromStdString(l[i])));
    };
    pruefe("turnierformen", e.turnierformen, formBekannt, QStringLiteral("Turnierform"));
    pruefe("ausgeschlosseneFormen", e.ausgeschlosseneFormen, formBekannt, QStringLiteral("Turnierform"));
    pruefe("serien", e.serien, gruppeBekannt, QStringLiteral("Startgruppe"));
    pruefe("startgruppen", e.startgruppen, gruppeBekannt, QStringLiteral("Startgruppe"));
    pruefe("altersfolge", e.altersfolge, gruppeBekannt, QStringLiteral("Startgruppe"));
}

// Turnierserien (TSO F I 4.12, 4.13; seit 2027-01-02).
void leseTurnierserien(Pruefer &p, const QJsonObject &o, const QString &S, Serienregeln &s)
{
    p.nurBekannte(o, S, {"startgruppen", "abschlussform", "qualifikationen", "teiler", "faktorAbschluss", "punkte", "punkteDanach", "fundstellen", "kommentar"});
    s = Serienregeln{};
    s.vorhanden = true;
    s.startgruppen = p.texte(o, S, "startgruppen");
    if (o.value(QLatin1String("startgruppen")).isArray() && s.startgruppen.empty())
        p.fehl(S + QStringLiteral(".startgruppen"), QStringLiteral("darf nicht leer sein"));
    s.abschlussform = p.text(o, S, "abschlussform", false);
    s.qualifikationen = p.zahl(o, S, "qualifikationen", 1);
    s.teiler = p.zahl(o, S, "teiler", 1);
    s.faktorAbschluss = p.zahl(o, S, "faktorAbschluss", 1);
    const QJsonArray l = p.liste(o, S, "punkte");
    if (o.value(QLatin1String("punkte")).isArray() && l.isEmpty())
        p.fehl(S + QStringLiteral(".punkte"), QStringLiteral("darf nicht leer sein"));
    s.punkteDanach = p.zahl(o, S, "punkteDanach", 0);
    for (int i = 0; i < l.size(); ++i) {
        const int n = ganzeZahl(l[i]) ? l[i].toInt() : -1;
        if (n < s.punkteDanach || (i && n > s.punkte.back()))
            p.fehl(QStringLiteral("%1.punkte[%2]").arg(S).arg(i), QStringLiteral("ganze Zahl erwartet, nicht größer als davor und nicht kleiner als punkteDanach"));
        s.punkte.push_back(n);
    }
    s.fundstellen = p.texte(o, S, "fundstellen");
}

// Tippfehler in Startgruppe oder Kürzel ließen die Turniere der Serie sonst stillschweigend weg.
void pruefeTurnierserienVerweise(Pruefer &p, const Regelwerk &r)
{
    const Serienregeln &s = r.regeln.turnierserien;
    if (!s.vorhanden)
        return;
    for (std::size_t i = 0; i < s.startgruppen.size(); ++i)
        if (std::none_of(r.wettbewerbsarten.begin(), r.wettbewerbsarten.end(), [&](const auto &w) {
                return std::find(w.startgruppen.begin(), w.startgruppen.end(), s.startgruppen[i]) != w.startgruppen.end();
            }))
            p.fehl(QStringLiteral("regeln.turnierserien.startgruppen[%1]").arg(i),
                   QStringLiteral("Startgruppe „%1“ in keiner Wettbewerbsart").arg(QString::fromStdString(s.startgruppen[i])));
    if (!s.abschlussform.empty()
        && std::none_of(r.wettbewerbsarten.begin(), r.wettbewerbsarten.end(), [&](const auto &w) { return w.turnierform(s.abschlussform); }))
        p.fehl(QStringLiteral("regeln.turnierserien.abschlussform"),
               QStringLiteral("Turnierform „%1“ in keiner Wettbewerbsart").arg(QString::fromStdString(s.abschlussform)));
}

// Doppelstart-Block (TSO F I 5.3, Anhang 6; seit 2026-12-21). Wie Equality:
// beide Schemata, unbekannte Felder Schema 1 Warnung, Schema 2 Fehler;
// Startgruppen und Turnierformen prüft `pruefeDoppelstartVerweise`.
constexpr std::initializer_list<const char *> kDoppelstartFundstellen = {"doppelstart", "ausgeschlosseneKlassen",
                                                                         "nachmeldung"};

void leseStrittige(Pruefer &p, const QJsonObject &zo, const QString &Z, Doppelstartzeile &z)
{
    const QJsonArray st = p.liste(zo, Z, "strittig", false);
    for (int k = 0; k < st.size(); ++k) {
        const QString S = QStringLiteral("%1.strittig[%2]").arg(Z).arg(k);
        const QJsonObject so = st[k].toObject();
        p.nurBekannte(so, S, {"startgruppe", "hinweis"});
        const std::string g = p.text(so, S, "startgruppe");
        const std::string h = p.text(so, S, "hinweis");
        if (std::find(z.startberechtigt.begin(), z.startberechtigt.end(), g) == z.startberechtigt.end())
            p.fehl(S + QStringLiteral(".startgruppe"), QStringLiteral("nicht in startberechtigt"));
        if (h.empty())
            p.fehl(S + QStringLiteral(".hinweis"), QStringLiteral("darf nicht leer sein"));
        z.strittig.emplace_back(g, h);
    }
}

void leseDoppelstart(Pruefer &p, const QJsonObject &o, const QString &D, Doppelstartregeln &d)
{
    p.nurBekannte(o, D, {"ausgeschlosseneKlassen", "matrix", "klassenausnahmen", "meisterschaftsformen", "fundstellen",
                         "kommentar"});
    d = Doppelstartregeln{};
    d.vorhanden = true;
    d.ausgeschlosseneKlassen = p.texte(o, D, "ausgeschlosseneKlassen", false);
    d.meisterschaftsformen = p.texte(o, D, "meisterschaftsformen", false);
    const QJsonArray m = p.liste(o, D, "matrix");
    if (o.value(QLatin1String("matrix")).isArray() && m.isEmpty())
        p.fehl(D + QStringLiteral(".matrix"), QStringLiteral("darf nicht leer sein"));
    for (int i = 0; i < m.size(); ++i) {
        const QString Z = QStringLiteral("%1.matrix[%2]").arg(D).arg(i);
        if (!m[i].isObject()) {
            p.fehl(Z, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject zo = m[i].toObject();
        p.nurBekannte(zo, Z, {"einstufung", "startberechtigt", "fundstelle", "strittig", "kommentar"});
        Doppelstartzeile z;
        z.einstufung = p.text(zo, Z, "einstufung");
        z.startberechtigt = p.texte(zo, Z, "startberechtigt");
        if (zo.value(QLatin1String("startberechtigt")).isArray() && z.startberechtigt.empty())
            p.fehl(Z + QStringLiteral(".startberechtigt"), QStringLiteral("darf nicht leer sein"));
        z.fundstelle = p.text(zo, Z, "fundstelle");
        if (d.zeile(z.einstufung))
            p.fehl(Z + QStringLiteral(".einstufung"),
                   QStringLiteral("„%1“ doppelt").arg(QString::fromStdString(z.einstufung)));
        leseStrittige(p, zo, Z, z);
        d.matrix.push_back(std::move(z));
    }
    const QJsonArray ka = p.liste(o, D, "klassenausnahmen", false);
    for (int i = 0; i < ka.size(); ++i) {
        const QString K = QStringLiteral("%1.klassenausnahmen[%2]").arg(D).arg(i);
        const QJsonObject ko = ka[i].toObject();
        p.nurBekannte(ko, K, {"einstufungen", "klasse", "startgruppe", "startklasse", "fundstelle"});
        Doppelstartklassenausnahme x;
        x.einstufungen = p.texte(ko, K, "einstufungen");
        x.klasse = p.text(ko, K, "klasse");
        x.startgruppe = p.text(ko, K, "startgruppe");
        x.startklasse = p.text(ko, K, "startklasse");
        x.fundstelle = p.text(ko, K, "fundstelle");
        for (std::size_t j = 0; j < x.einstufungen.size(); ++j)
            if (!d.zeile(x.einstufungen[j]))
                p.fehl(QStringLiteral("%1.einstufungen[%2]").arg(K).arg(j), QStringLiteral("nicht in matrix"));
        d.klassenausnahmen.push_back(std::move(x));
    }
    const QString FS = D + QStringLiteral(".fundstellen");
    const QJsonObject fso = p.objekt(o, D, "fundstellen");
    for (const char *k : kDoppelstartFundstellen)
        if (fso.contains(QLatin1String(k)))
            d.fundstellen.emplace_back(k, p.text(fso, FS, k));
    if (!fso.contains(QLatin1String("doppelstart")))
        p.fehl(FS + QStringLiteral(".doppelstart"), QStringLiteral("fehlt (Pflichtfeld)"));
    p.nurBekannte(fso, FS, kDoppelstartFundstellen);
}

template <typename Pruefung>
bool inEinerArt(const Regelwerk &r, Pruefung pruefung)
{
    return std::any_of(r.wettbewerbsarten.begin(), r.wettbewerbsarten.end(), pruefung);
}

// Startgruppen, Klassen und Turnierformen des Doppelstart-Blocks müssen in einer
// Wettbewerbsart vorkommen.
void pruefeDoppelstartVerweise(Pruefer &p, const Regelwerk &r, const QString &wo = QStringLiteral("regeln"))
{
    const Doppelstartregeln &d = r.regeln.doppelstart;
    if (!d.vorhanden)
        return;
    const auto gruppeBekannt = [&](const std::string &g) {
        return inEinerArt(r, [&](const Wettbewerbsart &w) { return std::find(w.startgruppen.begin(), w.startgruppen.end(), g) != w.startgruppen.end(); });
    };
    const auto klasseBekannt = [&](const std::string &k) {
        return inEinerArt(r, [&](const Wettbewerbsart &w) { return std::find(w.startklassen.begin(), w.startklassen.end(), k) != w.startklassen.end(); });
    };
    const auto formBekannt = [&](const std::string &k) {
        return inEinerArt(r, [&](const Wettbewerbsart &w) { return w.turnierform(k) != nullptr; });
    };
    const QString D = wo + QStringLiteral(".doppelstart");
    auto meld = [&](const QString &pfad, const QString &was, const std::string &x) {
        p.fehl(pfad, QStringLiteral("%1 „%2“ in keiner Wettbewerbsart").arg(was, QString::fromStdString(x)));
    };
    for (std::size_t i = 0; i < d.matrix.size(); ++i) {
        const Doppelstartzeile &z = d.matrix[i];
        const QString Z = QStringLiteral("%1.matrix[%2]").arg(D).arg(i);
        if (!gruppeBekannt(z.einstufung))
            meld(Z + QStringLiteral(".einstufung"), QStringLiteral("Startgruppe"), z.einstufung);
        for (std::size_t k = 0; k < z.startberechtigt.size(); ++k)
            if (!gruppeBekannt(z.startberechtigt[k]))
                meld(QStringLiteral("%1.startberechtigt[%2]").arg(Z).arg(k), QStringLiteral("Startgruppe"),
                     z.startberechtigt[k]);
    }
    for (std::size_t i = 0; i < d.ausgeschlosseneKlassen.size(); ++i)
        if (!klasseBekannt(d.ausgeschlosseneKlassen[i]))
            meld(QStringLiteral("%1.ausgeschlosseneKlassen[%2]").arg(D).arg(i), QStringLiteral("Startklasse"),
                 d.ausgeschlosseneKlassen[i]);
    for (std::size_t i = 0; i < d.meisterschaftsformen.size(); ++i)
        if (!formBekannt(d.meisterschaftsformen[i]))
            meld(QStringLiteral("%1.meisterschaftsformen[%2]").arg(D).arg(i), QStringLiteral("Turnierform"),
                 d.meisterschaftsformen[i]);
    for (std::size_t i = 0; i < d.klassenausnahmen.size(); ++i) {
        const Doppelstartklassenausnahme &x = d.klassenausnahmen[i];
        const QString K = QStringLiteral("%1.klassenausnahmen[%2]").arg(D).arg(i);
        if (!gruppeBekannt(x.startgruppe))
            meld(K + QStringLiteral(".startgruppe"), QStringLiteral("Startgruppe"), x.startgruppe);
        for (const auto &[feld, k] : {std::pair{"klasse", x.klasse}, std::pair{"startklasse", x.startklasse}})
            if (!klasseBekannt(k))
                meld(K + u'.' + QLatin1String(feld), QStringLiteral("Startklasse"), k);
    }
}

// Block kombinierter Turniere (TSO F I 6.1/6.2, 7.1.10; seit 2026-12-21). Wie
// Doppelstart: beide Schemata, unbekannte Felder Schema 1 Warnung, Schema 2
// Fehler; Startgruppen und Klassen prüft `pruefeKombiniertVerweise`.
constexpr std::initializer_list<const char *> kKombiniertFundstellen = {
    "kombiniert", "antrag", "hoechstens", "startgruppen", "startklassen", "entscheidung", "genehmigung", "ergebnis"};

void leseAltersbereich(Pruefer &p, const QJsonObject &bo, const QString &B, Kombinationsregeln &k)
{
    p.nurBekannte(bo, B, {"name", "startgruppen", "gesamtergebnisGruppe", "fundstelle", "kommentar"});
    Kombinationsbereich b;
    b.name = p.text(bo, B, "name");
    b.startgruppen = p.texte(bo, B, "startgruppen");
    if (bo.value(QLatin1String("startgruppen")).isArray() && b.startgruppen.empty())
        p.fehl(B + QStringLiteral(".startgruppen"), QStringLiteral("darf nicht leer sein"));
    b.aeltereBehaeltGesamt = p.auswahl(bo, B, "gesamtergebnisGruppe", {"aeltere", "juengere"}) == "aeltere";
    b.fundstelle = p.text(bo, B, "fundstelle");
    for (std::size_t j = 0; j < b.startgruppen.size(); ++j) {
        if (k.bereich(b.startgruppen[j]))
            p.fehl(QStringLiteral("%1.startgruppen[%2]").arg(B).arg(j),
                   QStringLiteral("„%1“ schon in einem anderen Altersbereich").arg(QString::fromStdString(b.startgruppen[j])));
        else if (std::find(k.gruppenfolge.begin(), k.gruppenfolge.end(), b.startgruppen[j]) == k.gruppenfolge.end())
            p.fehl(QStringLiteral("%1.startgruppen[%2]").arg(B).arg(j), QStringLiteral("nicht in gruppenfolge"));
    }
    k.altersbereiche.push_back(std::move(b));
}

void leseKombiniert(Pruefer &p, const QJsonObject &o, const QString &K, Kombinationsregeln &k)
{
    p.nurBekannte(o, K, {"hoechstens", "gruppenfolge", "ueberEineGruppeMitAusnahme", "klassenpaare", "gesamtergebnisKlasse",
                         "altersbereiche", "genehmigungPflicht", "fundstellen", "kommentar"});
    k = Kombinationsregeln{};
    k.vorhanden = true;
    k.hoechstens = p.zahl(o, K, "hoechstens", 2);
    k.gruppenfolge = p.texte(o, K, "gruppenfolge");
    if (o.value(QLatin1String("gruppenfolge")).isArray() && k.gruppenfolge.size() < 2)
        p.fehl(K + QStringLiteral(".gruppenfolge"), QStringLiteral("mindestens zwei Startgruppen erwartet"));
    for (std::size_t i = 0; i < k.gruppenfolge.size(); ++i)
        if (std::find(k.gruppenfolge.begin(), k.gruppenfolge.begin() + static_cast<std::ptrdiff_t>(i), k.gruppenfolge[i])
            != k.gruppenfolge.begin() + static_cast<std::ptrdiff_t>(i))
            p.fehl(QStringLiteral("%1.gruppenfolge[%2]").arg(K).arg(i),
                   QStringLiteral("„%1“ doppelt").arg(QString::fromStdString(k.gruppenfolge[i])));
    k.ueberEineGruppeMitAusnahme = p.janein(o, K, "ueberEineGruppeMitAusnahme");
    const QJsonArray kp = p.liste(o, K, "klassenpaare");
    for (int i = 0; i < kp.size(); ++i) {
        const QString Z = QStringLiteral("%1.klassenpaare[%2]").arg(K).arg(i);
        const QJsonArray paar = kp[i].toArray();
        if (!kp[i].isArray() || paar.size() != 2 || !paar[0].isString() || !paar[1].isString()
            || paar[0].toString().isEmpty() || paar[1].toString().isEmpty() || paar[0] == paar[1]) {
            p.fehl(Z, QStringLiteral("Paar aus zwei verschiedenen Startklassen erwartet (niedrigere, höhere)"));
            continue;
        }
        k.klassenpaare.emplace_back(paar[0].toString().toStdString(), paar[1].toString().toStdString());
    }
    k.hoehereKlasseBehaeltGesamt =
        p.auswahl(o, K, "gesamtergebnisKlasse", {"hoehere", "niedrigere"}) != "niedrigere";
    const QJsonArray ab = p.liste(o, K, "altersbereiche");
    for (int i = 0; i < ab.size(); ++i) {
        const QString B = QStringLiteral("%1.altersbereiche[%2]").arg(K).arg(i);
        if (!ab[i].isObject()) {
            p.fehl(B, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject bo = ab[i].toObject();
        leseAltersbereich(p, bo, B, k);
    }
    k.genehmigungPflicht = p.janein(o, K, "genehmigungPflicht");
    const QString FS = K + QStringLiteral(".fundstellen");
    const QJsonObject fso = p.objekt(o, K, "fundstellen");
    for (const char *f : kKombiniertFundstellen)
        if (fso.contains(QLatin1String(f)))
            k.fundstellen.emplace_back(f, p.text(fso, FS, f));
    for (const char *pflicht : {"kombiniert", "ergebnis"})
        if (!fso.contains(QLatin1String(pflicht)))
            p.fehl(FS + u'.' + QLatin1String(pflicht), QStringLiteral("fehlt (Pflichtfeld)"));
    p.nurBekannte(fso, FS, kKombiniertFundstellen);
}

// Startgruppen und Klassen des Kombinationsblocks müssen in einer
// Wettbewerbsart vorkommen.
void pruefeKombiniertVerweise(Pruefer &p, const Regelwerk &r, const QString &wo = QStringLiteral("regeln"))
{
    const Kombinationsregeln &k = r.regeln.kombiniert;
    if (!k.vorhanden)
        return;
    auto gruppeBekannt = [&](const std::string &g) {
        for (const auto &w : r.wettbewerbsarten)
            if (std::find(w.startgruppen.begin(), w.startgruppen.end(), g) != w.startgruppen.end())
                return true;
        return false;
    };
    auto klasseBekannt = [&](const std::string &x) {
        for (const auto &w : r.wettbewerbsarten)
            if (std::find(w.startklassen.begin(), w.startklassen.end(), x) != w.startklassen.end())
                return true;
        return false;
    };
    const QString K = wo + QStringLiteral(".kombiniert");
    for (std::size_t i = 0; i < k.gruppenfolge.size(); ++i)
        if (!gruppeBekannt(k.gruppenfolge[i]))
            p.fehl(QStringLiteral("%1.gruppenfolge[%2]").arg(K).arg(i),
                   QStringLiteral("Startgruppe „%1“ in keiner Wettbewerbsart").arg(QString::fromStdString(k.gruppenfolge[i])));
    for (std::size_t i = 0; i < k.klassenpaare.size(); ++i)
        for (const auto &[j, x] : {std::pair{0, k.klassenpaare[i].first}, std::pair{1, k.klassenpaare[i].second}})
            if (!klasseBekannt(x))
                p.fehl(QStringLiteral("%1.klassenpaare[%2][%3]").arg(K).arg(i).arg(j),
                       QStringLiteral("Startklasse „%1“ in keiner Wettbewerbsart").arg(QString::fromStdString(x)));
}

// Block „errechnete Kombination“ (TSO F I 4.2.2, 6.8.3.2; seit 2026-12-27), beide Schemata.
void leseErrechneteKombination(Pruefer &p, const QJsonObject &o, const QString &K, Errechnungsregeln &k)
{
    p.nurBekannte(o, K, {"meisterschaften", "fundstellen", "kommentar"});
    k = Errechnungsregeln{};
    k.vorhanden = true;
    const QJsonArray l = p.liste(o, K, "meisterschaften");
    for (int i = 0; i < l.size(); ++i) {
        const QString M = QStringLiteral("%1.meisterschaften[%2]").arg(K).arg(i);
        if (!l[i].isObject()) {
            p.fehl(M, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject m = l[i].toObject();
        p.nurBekannte(m, M, {"turnierform", "startgruppe", "startklasse"});
        k.meisterschaften.push_back({p.text(m, M, "turnierform"), p.text(m, M, "startgruppe"),
                                     m.contains(QLatin1String("startklasse")) ? p.text(m, M, "startklasse") : std::string()});
    }
    const QString FS = K + QStringLiteral(".fundstellen");
    const QJsonObject fso = p.objekt(o, K, "fundstellen");
    for (const char *f : {"ergebnis", "meisterschaften"})
        k.fundstellen.emplace_back(f, p.text(fso, FS, f));
    p.nurBekannte(fso, FS, {"ergebnis", "meisterschaften"});
}

void pruefeErrechnetVerweise(Pruefer &p, const Regelwerk &r)
{
    const auto &l = r.regeln.errechneteKombination.meisterschaften;
    for (std::size_t i = 0; i < l.size(); ++i) {
        const ErrechneteMeisterschaft &m = l[i];
        const bool bekannt = std::any_of(r.wettbewerbsarten.begin(), r.wettbewerbsarten.end(), [&](const Wettbewerbsart &w) {
            return std::find(w.startgruppen.begin(), w.startgruppen.end(), m.startgruppe) != w.startgruppen.end()
                   && (m.startklasse.empty() || std::find(w.startklassen.begin(), w.startklassen.end(), m.startklasse) != w.startklassen.end())
                   && std::any_of(w.turnierformen.begin(), w.turnierformen.end(), [&](const auto &f) { return f.kuerzel == m.turnierform; });
        });
        if (!bekannt)
            p.fehl(QStringLiteral("regeln.errechneteKombination.meisterschaften[%1]").arg(i),
                   QStringLiteral("Turnierform, Startgruppe und Startklasse kommen in keiner Wettbewerbsart gemeinsam vor"));
    }
}

// Weitere Fassungen neben regeln.ajs.
void leseAjsWeitere(Pruefer &p, const QJsonObject &o, const QString &P, Regeldaten &d)
{
    const QString W = P + QStringLiteral(".ajsWeitere");
    const QJsonArray l = p.liste(o, P, "ajsWeitere");
    for (int i = 0; i < l.size(); ++i) {
        const QString X = QStringLiteral("%1[%2]").arg(W).arg(i);
        if (!l[i].isObject()) {
            p.fehl(X, QStringLiteral("Objekt erwartet"));
            continue;
        }
        AjsRegeln a;
        leseAjs(p, l[i].toObject(), X, a);
        const auto gleich = [&](const AjsRegeln &b) { return b.fassung == a.fassung; };
        if (!d.ajs.vorhanden)
            p.fehl(W, QStringLiteral("nur neben regeln.ajs"));
        else if (gleich(d.ajs) || std::any_of(d.ajsWeitere.begin(), d.ajsWeitere.end(), gleich))
            p.fehl(X + QStringLiteral(".fassung"), QStringLiteral("Fassung „%1“ kommt mehrfach vor").arg(QString::fromStdString(a.fassung)));
        d.ajsWeitere.push_back(std::move(a));
    }
}

void leseRundenzeile(Pruefer &p, const QJsonObject &z, const QString &Z, Rundenregeln &rr)
{
    p.nurBekannte(z, Z, {"von", "bis", "ersteRunde", "zweiteRunde", "annahme", "kommentar"});
    Rundenzeile r{p.zahl(z, Z, "von", 1), p.zahl(z, Z, "bis", 1), p.zahl(z, Z, "ersteRunde", 1), p.zahl(z, Z, "zweiteRunde", 0)};
    r.annahme = p.janein(z, Z, "annahme", false, false);
    if (r.bis < r.von)
        p.fehl(Z, QStringLiteral("bis (%1) kleiner als von (%2)").arg(r.bis).arg(r.von));
    if (r.ersteRunde >= r.von)
        p.fehl(Z + QStringLiteral(".ersteRunde"), QStringLiteral("muss kleiner als von sein"));
    if (r.zweiteRunde >= r.ersteRunde && r.zweiteRunde != 0)
        p.fehl(Z + QStringLiteral(".zweiteRunde"), QStringLiteral("muss kleiner als ersteRunde oder 0 sein"));
    rr.tabelle.push_back(r);
}

// Die nach Paarzahl sortierte Tabelle muss lückenlos sein.
void pruefeRundentabelle(Pruefer &p, const QString &R, const Rundenregeln &rr, const std::vector<Rundenzeile> &sortiert)
{
    if (!sortiert.empty() && sortiert.front().von != rr.endrundePaare + 1)
        p.fehl(R + QStringLiteral(".tabelle"), QStringLiteral("Lücke: die Tabelle muss bei %1 Paaren (endrundePaare + 1) beginnen, beginnt bei %2")
                                                     .arg(rr.endrundePaare + 1)
                                                     .arg(sortiert.front().von));
    for (std::size_t i = 1; i < sortiert.size(); ++i) {
        const Rundenzeile &a = sortiert[i - 1], &b = sortiert[i];
        if (b.von <= a.bis)
            p.fehl(R + QStringLiteral(".tabelle"), QStringLiteral("Überlappung: %1–%2 und %3–%4 Paare").arg(a.von).arg(a.bis).arg(b.von).arg(b.bis));
        else if (b.von != a.bis + 1)
            p.fehl(R + QStringLiteral(".tabelle"), QStringLiteral("Lücke zwischen %1 und %2 Paaren").arg(a.bis).arg(b.von));
    }
}

// Zielgrößen je Paarzahl (WDSF Competition Management); beide Listen gleich gebaut.
void leseZielgroessen(Pruefer &p, const QJsonObject &ro, const QString &R, const char *feld, bool mitSternen, int endrundePaare, std::vector<WdsfOpenRundenzeile> &ziel)
{
    if (!ro.contains(QLatin1String(feld)))
        return;
    const QJsonArray liste = p.liste(ro, R, feld);
    int erwartet = endrundePaare + 1;
    for (int i = 0; i < liste.size(); ++i) {
        const QString Z = QStringLiteral("%1.%2[%3]").arg(R, QLatin1String(feld)).arg(i);
        if (!liste[i].isObject()) {
            p.fehl(Z, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject z = liste[i].toObject();
        if (mitSternen)
            p.nurBekannte(z, Z, {"von", "bis", "zielgroessen", "sterne", "vorschlag"});
        else
            p.nurBekannte(z, Z, {"von", "bis", "zielgroessen", "vorschlag"});
        WdsfOpenRundenzeile r{p.zahl(z, Z, "von", 1), p.zahl(z, Z, "bis", 1), p.zahlen(z, Z, "zielgroessen"),
                              mitSternen ? p.zahl(z, Z, "sterne", 0) : 0, p.janein(z, Z, "vorschlag", false, false)};
        if (r.von != erwartet || r.bis < r.von || r.bis > 999) {
            p.fehl(Z, QStringLiteral("Lückenlose, aufsteigende Paarzahlbereiche erwartet"));
            continue;
        }
        if (r.zielgroessen.empty() || r.zielgroessen.front() >= r.von
            || r.zielgroessen.back() != endrundePaare
            || std::adjacent_find(r.zielgroessen.begin(), r.zielgroessen.end(), std::less_equal<int>()) != r.zielgroessen.end())
            p.fehl(Z, QStringLiteral("Zielgrößen müssen bis zur Finalgröße streng absteigen"));
        erwartet = r.bis + 1;
        ziel.push_back(std::move(r));
    }
}

void leseZwischenrundengrenzen(Pruefer &p, const QJsonObject &ro, const QString &R, Rundenregeln &rr)
{
    rr.zwischenrundenHoechstens.clear();
    const QJsonArray zl = p.liste(ro, R, "zwischenrundenHoechstens");
    for (int i = 0; i < zl.size(); ++i) {
        const QString Z = QStringLiteral("%1.zwischenrundenHoechstens[%2]").arg(R).arg(i);
        if (!zl[i].isObject()) {
            p.fehl(Z, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject z = zl[i].toObject();
        p.nurBekannte(z, Z, {"abPaare", "hoechstens"});
        Zwischenrundengrenze g{p.zahl(z, Z, "abPaare", 0), p.zahl(z, Z, "hoechstens", 0)};
        if (!rr.zwischenrundenHoechstens.empty() && g.abPaare <= rr.zwischenrundenHoechstens.back().abPaare)
            p.fehl(Z + QStringLiteral(".abPaare"), QStringLiteral("aufsteigend erwartet"));
        rr.zwischenrundenHoechstens.push_back(g);
    }
}

void leseRundenHoechstens(Pruefer &p, const QJsonObject &ro, const QString &R, Rundenregeln &rr)
{
    rr.rundenHoechstens.clear();
    const QJsonArray rl = p.liste(ro, R, "rundenHoechstens");
    for (int i = 0; i < rl.size(); ++i) {
        const QString Z = QStringLiteral("%1.rundenHoechstens[%2]").arg(R).arg(i);
        if (!rl[i].isObject()) {
            p.fehl(Z, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject z = rl[i].toObject();
        p.nurBekannte(z, Z, {"turnierart", "runden", "fundstelle", "kommentar"});
        rr.rundenHoechstens.push_back({p.text(z, Z, "turnierart"), p.zahl(z, Z, "runden", 3), p.text(z, Z, "fundstelle")});
    }
}

void leseHeatregel(Pruefer &p, const QJsonObject &z, const QString &Z, Rundenregeln &rr)
{
    p.nurBekannte(z, Z, {"wettbewerbsarten", "formen", "quadratmeterJePaar", "hoechstens", "hoechstensHalbfinale", "hoechstensAb48", "halbfinale", "halbfinaleEinHeatErlaubt", "einHeatAbQuadratmeter", "fundstelle", "kommentar"});
    Heatregel h;
    h.arten = p.texte(z, Z, "wettbewerbsarten", false);
    const bool paare = h.arten.empty(); // nur sie richten sich nach der Fläche
    h.formen = p.texte(z, Z, "formen", paare);
    h.quadratmeterJePaar = p.zahl(z, Z, "quadratmeterJePaar", 1, 0, paare);
    h.hoechstens = p.zahl(z, Z, "hoechstens", 1, 0, paare);
    h.hoechstensHalbfinale = p.zahl(z, Z, "hoechstensHalbfinale", 1, h.hoechstens, false);
    h.hoechstensAb48 = p.zahl(z, Z, "hoechstensAb48", 1, h.hoechstens, false);
    h.halbfinale = p.zahl(z, Z, "halbfinale", 1, 1);
    h.halbfinaleEinHeatErlaubt = p.janein(z, Z, "halbfinaleEinHeatErlaubt", false, false);
    h.einHeatAbQuadratmeter = p.zahl(z, Z, "einHeatAbQuadratmeter", 1, 0, false);
    h.fundstelle = p.text(z, Z, "fundstelle", false);
    for (const std::string &f : h.formen)
        if (paare && std::any_of(rr.heats.begin(), rr.heats.end(), [&](const Heatregel &x) { return x.arten.empty() && std::find(x.formen.begin(), x.formen.end(), f) != x.formen.end(); }))
            p.fehl(Z + QStringLiteral(".formen"), QStringLiteral("Turnierform „%1“ steht schon in einem anderen Eintrag").arg(QString::fromStdString(f)));
    rr.heats.push_back(std::move(h));
}

void leseTaenzeUndLosart(Pruefer &p, const QJsonObject &ro, const QString &R, Rundenregeln &rr)
{
    rr.vierTaenzeAbPaare = rr.alleTaenzeAb = 0;
    if (ro.contains(QLatin1String("vierTaenze"))) {
        const QString V = R + QStringLiteral(".vierTaenze");
        const QJsonObject vo = p.objekt(ro, R, "vierTaenze");
        p.nurBekannte(vo, V, {"abPaare", "alleTaenzeAb", "kommentar"});
        rr.vierTaenzeAbPaare = p.zahl(vo, V, "abPaare", 2);
        rr.alleTaenzeAb = p.zahl(vo, V, "alleTaenzeAb", 1);
        if (rr.alleTaenzeAb >= rr.vierTaenzeAbPaare)
            p.fehl(V + QStringLiteral(".alleTaenzeAb"), QStringLiteral("muss kleiner als abPaare sein"));
    }
    rr.alleTaenzeGleichAb = 0;
    rr.alleTaenzeGleichNicht.clear();
    if (ro.contains(QLatin1String("losart"))) {
        const QString L = R + QStringLiteral(".losart");
        const QJsonObject lo = p.objekt(ro, R, "losart");
        p.nurBekannte(lo, L, {"alleTaenzeGleichAb", "nichtFormen", "kommentar"});
        rr.alleTaenzeGleichAb = p.zahl(lo, L, "alleTaenzeGleichAb", 2);
        rr.alleTaenzeGleichNicht = p.texte(lo, L, "nichtFormen");
    }
}

void leseEndrundengleichstand(Pruefer &p, const QJsonObject &ro, const QString &R, Endrundengleichstand &g)
{
    const QString G = R + QStringLiteral(".gleichstand");
    const QJsonObject go = p.objekt(ro, R, "gleichstand");
    p.nurBekannte(go, G, {"erweiterungNachZwischenrunde", "erweiterungBeiVorrundeHoechstens", "zwischenrundeBeiVorrunde",
                          "groesstmoeglicheNachZwischenrunden", "auswahlVon", "auswahlBis", "auswahlFormen", "kommentar"});
    g.erweiterungNachZwischenrunde = p.janein(go, G, "erweiterungNachZwischenrunde", g.erweiterungNachZwischenrunde, false);
    g.erweiterungBeiVorrundeHoechstens = p.zahl(go, G, "erweiterungBeiVorrundeHoechstens", 0, g.erweiterungBeiVorrundeHoechstens, false);
    if (go.contains(QLatin1String("zwischenrundeBeiVorrunde")))
        g.zwischenrundeBeiVorrunde = p.zahlen(go, G, "zwischenrundeBeiVorrunde");
    g.groesstmoeglicheNachZwischenrunden = p.zahl(go, G, "groesstmoeglicheNachZwischenrunden", 0, g.groesstmoeglicheNachZwischenrunden, false);
    g.auswahlVon = p.zahl(go, G, "auswahlVon", 1, g.auswahlVon, false);
    g.auswahlBis = p.zahl(go, G, "auswahlBis", 1, g.auswahlBis, false);
    if (g.auswahlBis < g.auswahlVon)
        p.fehl(G + QStringLiteral(".auswahlBis"), QStringLiteral("kleiner als auswahlVon"));
    if (go.contains(QLatin1String("auswahlFormen")))
        g.auswahlFormen = p.texte(go, G, "auswahlFormen");
}

void leseRunden(Pruefer &p, const QJsonObject &o, const QString &P, Rundenregeln &rr)
{
    const QString R = P + QStringLiteral(".runden");
    const QJsonObject ro = p.objekt(o, P, "runden");
    p.nurBekannte(ro, R, {"tabelle", "wdsfOpen", "wdsfTabelle", "fortsetzung", "teiler", "mindestpaare", "endrundePaare", "endrundeHoechstens",
                          "generalLook", "zwischenrundenHoechstens", "rundenHoechstens", "gleichstand", "heats", "vierTaenze", "losart", "mindestpaareTurniertag", "kommentar"});
    rr.mindestpaare = p.zahl(ro, R, "mindestpaare", 1, 2);
    rr.mindestpaareTurniertag = p.zahl(ro, R, "mindestpaareTurniertag", 1, 2, false);
    rr.endrundePaare = p.zahl(ro, R, "endrundePaare", 1, 6);
    rr.endrundeHoechstens = p.zahl(ro, R, "endrundeHoechstens", 1, 8);
    if (rr.endrundeHoechstens < rr.endrundePaare)
        p.fehl(R + QStringLiteral(".endrundeHoechstens"), QStringLiteral("kleiner als endrundePaare"));
    rr.generalLook = p.janein(ro, R, "generalLook");
    rr.fortsetzung = p.auswahl(ro, R, "fortsetzung", {"halbieren", "teiler"}, QStringLiteral("Verfahrenskennung"));
    rr.teiler = p.zahlen(ro, R, "teiler");
    if (rr.fortsetzung == "teiler" && rr.teiler.empty())
        p.fehl(R + QStringLiteral(".teiler"), QStringLiteral("für fortsetzung „teiler“ nicht leer"));
    if (!std::is_sorted(rr.teiler.begin(), rr.teiler.end()))
        p.fehl(R + QStringLiteral(".teiler"), QStringLiteral("aufsteigend erwartet"));
    const QJsonArray tab = p.liste(ro, R, "tabelle");
    for (int i = 0; i < tab.size(); ++i) {
        const QString Z = QStringLiteral("%1.tabelle[%2]").arg(R).arg(i);
        if (!tab[i].isObject()) {
            p.fehl(Z, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject z = tab[i].toObject();
        leseRundenzeile(p, z, Z, rr);
    }
    std::sort(rr.tabelle.begin(), rr.tabelle.end(), [](const Rundenzeile &a, const Rundenzeile &b) { return a.von < b.von; });
    pruefeRundentabelle(p, R, rr, rr.tabelle);

    leseZielgroessen(p, ro, R, "wdsfOpen", false, rr.endrundePaare, rr.wdsfOpen);
    leseZielgroessen(p, ro, R, "wdsfTabelle", true, rr.endrundePaare, rr.wdsfTabelle);

    // Optional (seit 2026-12-19, vorher fest im Code): fehlt ein Feld, gilt die
    // Vorgabe aus kern/regelwerk.h, die dem bisherigen Verhalten entspricht.
    if (ro.contains(QLatin1String("zwischenrundenHoechstens"))) {
        leseZwischenrundengrenzen(p, ro, R, rr);
    }
    if (ro.contains(QLatin1String("rundenHoechstens"))) {
        leseRundenHoechstens(p, ro, R, rr);
    }
    // Heats, Zahl der Tänze und Losart der WDSF (Competition Management 2027); alle drei freiwillig.
    rr.heats.clear();
    if (ro.contains(QLatin1String("heats"))) {
        const QJsonArray hl = p.liste(ro, R, "heats");
        for (int i = 0; i < hl.size(); ++i) {
            const QString Z = QStringLiteral("%1.heats[%2]").arg(R).arg(i);
            if (!hl[i].isObject()) {
                p.fehl(Z, QStringLiteral("Objekt erwartet"));
                continue;
            }
            const QJsonObject z = hl[i].toObject();
            leseHeatregel(p, z, Z, rr);
        }
    }
    leseTaenzeUndLosart(p, ro, R, rr);
    if (ro.contains(QLatin1String("gleichstand"))) {
        leseEndrundengleichstand(p, ro, R, rr.gleichstand);
    }
}

void lesePausen(Pruefer &p, const QJsonObject &o, const QString &P, Regeldaten &d)
{
    const QString PA = P + QStringLiteral(".pausen");
    const QJsonObject po = p.objekt(o, P, "pausen");
    p.nurBekannte(po, PA, {"minuten", "nachGeneralLook", "pflicht", "pflichtFormen", "kommentar"});
    d.pausen.minuten = p.zahl(po, PA, "minuten", 0, 10);
    d.pausen.nachGeneralLook = p.zahl(po, PA, "nachGeneralLook", 0);
    d.pausen.pflicht = p.auswahl(po, PA, "pflicht", {"alle", "vergebene"});
    d.pausen.pflichtFormen = p.texte(po, PA, "pflichtFormen");
}

void leseSternchen(Pruefer &p, const QJsonObject &o, const QString &P, Sternchenregeln &r)
{
    const QString S = P + QStringLiteral(".sternchen");
    const QJsonObject so = p.objekt(o, P, "sternchen");
    p.nurBekannte(so, S, {"vorhanden", "mindestpaare", "formen", "kreuzformel", "tabelle", "kommentar"});
    r.vorhanden = p.janein(so, S, "vorhanden");
    r.mindestpaare = p.zahl(so, S, "mindestpaare", 0);
    r.formen = p.texte(so, S, "formen");
    r.kreuzformel = p.auswahl(so, S, "kreuzformel", {"abzug"}, QStringLiteral("Verfahrenskennung"));
    if (so.contains(QLatin1String("tabelle"))) { // optional (TSO 2027 F I 4.2.4.5)
        const QJsonArray st = p.liste(so, S, "tabelle");
        for (int i = 0; i < st.size(); ++i) {
            const QString Z = QStringLiteral("%1.tabelle[%2]").arg(S).arg(i);
            if (!st[i].isObject()) {
                p.fehl(Z, QStringLiteral("Objekt erwartet"));
                continue;
            }
            const QJsonObject z = st[i].toObject();
            p.nurBekannte(z, Z, {"von", "bis", "einStern", "zweiSterne"});
            Sternchenregeln::Zeile zeile{p.zahl(z, Z, "von", 1), p.zahl(z, Z, "bis", 1), p.zahl(z, Z, "einStern", 0),
                                         p.zahl(z, Z, "zweiSterne", 0)};
            if (zeile.bis < zeile.von)
                p.fehl(Z + QStringLiteral(".bis"), QStringLiteral("kleiner als von"));
            if (!r.tabelle.empty() && zeile.von <= r.tabelle.back().bis)
                p.fehl(Z + QStringLiteral(".von"), QStringLiteral("aufsteigend und ohne Überlappung erwartet"));
            r.tabelle.push_back(zeile);
        }
    }
}

void leseZustaendig(Pruefer &p, const QJsonObject &o, const QString &P, Regeldaten &d)
{
    const QString Zs = P + QStringLiteral(".zustaendig");
    const QJsonObject zo = p.objekt(o, P, "zustaendig");
    p.nurBekannte(zo, Zs, {"gleichstandPlatzEins", "ersatzVorBeginn", "ersatzNachBeginn", "schnittgrenze", "kommentar"});
    d.zustaendig.gleichstandPlatzEins = p.auswahl(zo, Zs, "gleichstandPlatzEins", kZustaendige);
    d.zustaendig.ersatzVorBeginn = p.auswahl(zo, Zs, "ersatzVorBeginn", kZustaendige);
    d.zustaendig.ersatzNachBeginn = p.auswahl(zo, Zs, "ersatzNachBeginn", kZustaendige);
    d.zustaendig.schnittgrenze = p.auswahl(zo, Zs, "schnittgrenze", kZustaendige);
}

void leseSchalter(Pruefer &p, const QJsonObject &o, const QString &P, Regelschalter &s)
{
    const QString Sc = P + QStringLiteral(".schalter");
    const QJsonObject sc = p.objekt(o, P, "schalter");
    p.nurBekannte(sc, Sc, {"geschlageneAusweisen", "eigeneAufstiegsberechnung", "aufstiegstabelle", "wrUnterzahlGenehmigung",
                           "schrittbegrenzung", "sonderstartVermerk", "redance", "liftVermerkDurchWr", "dqPlatzEndrunde", "nurGefuehrteArten", "einzelwertungenVeroeffentlichen",
                           "kommentar"});
    s.geschlageneAusweisen = p.janein(sc, Sc, "geschlageneAusweisen");
    s.eigeneAufstiegsberechnung = p.janein(sc, Sc, "eigeneAufstiegsberechnung");
    s.aufstiegstabelle = p.text(sc, Sc, "aufstiegstabelle");
    s.wrUnterzahlGenehmigung = p.janein(sc, Sc, "wrUnterzahlGenehmigung");
    s.schrittbegrenzung = p.janein(sc, Sc, "schrittbegrenzung");
    s.sonderstartVermerk = p.janein(sc, Sc, "sonderstartVermerk");
    s.redance = p.janein(sc, Sc, "redance");
    s.liftVermerkDurchWr = p.janein(sc, Sc, "liftVermerkDurchWr");
    s.nurGefuehrteArten = p.janein(sc, Sc, "nurGefuehrteArten", false, false);
    // "letzter": TSO (Platz der übrigen bleibt, Paar ohne Platz hinten, C 19.1);
    // "letzterDerRunde": WDSF (Paar erhält den letzten Platz der Runde, HB 1.2/1.11);
    // "aufruecken": WDSF-Lesart HB 1.4 (Paar ohne Platz, alle dahinter rücken auf);
    // "letzterBleibtLeer": TAF L.3.5 (wie „aufruecken“, der letzte Platz der Runde bleibt frei).
    s.dqPlatzEndrunde = p.auswahl(sc, Sc, "dqPlatzEndrunde", {"letzter", "letzterDerRunde", "aufruecken", "letzterBleibtLeer"});
    s.einzelwertungenVeroeffentlichen = p.janein(sc, Sc, "einzelwertungenVeroeffentlichen", true, false);
}

void leseRegeln(Pruefer &p, const QJsonObject &o, Regeldaten &d, const QString &P = QStringLiteral("regeln"))
{
    p.nurBekannte(o, P, {"runden", "pausen", "sternchen", "zustaendig", "schalter", "startnummern", "fristen", "verfahren",
                         "fundstellenPraefix", "fundstellen", "offen", "nichtUmgesetzt", "ajs", "ajsWeitere", "equality", "doppelstart", "turnierserien",
                         "kombiniert", "errechneteKombination", "solofinale", "kommentar"});
    if (o.contains(QLatin1String("solofinale")))
        leseSolofinale(p, p.objekt(o, P, "solofinale"), P + QStringLiteral(".solofinale"), d.solofinale);
    if (o.contains(QLatin1String("ajs")))
        leseAjs(p, p.objekt(o, P, "ajs"), P + QStringLiteral(".ajs"), d.ajs);
    d.ajsWeitere.clear();
    if (o.contains(QLatin1String("ajsWeitere"))) {
        leseAjsWeitere(p, o, P, d);
    }
    if (o.contains(QLatin1String("equality")))
        leseEquality(p, p.objekt(o, P, "equality"), P + QStringLiteral(".equality"), d.equality);
    if (o.contains(QLatin1String("doppelstart")))
        leseDoppelstart(p, p.objekt(o, P, "doppelstart"), P + QStringLiteral(".doppelstart"), d.doppelstart);
    if (o.contains(QLatin1String("turnierserien")))
        leseTurnierserien(p, p.objekt(o, P, "turnierserien"), P + QStringLiteral(".turnierserien"), d.turnierserien);
    if (o.contains(QLatin1String("kombiniert")))
        leseKombiniert(p, p.objekt(o, P, "kombiniert"), P + QStringLiteral(".kombiniert"), d.kombiniert);
    if (o.contains(QLatin1String("errechneteKombination")))
        leseErrechneteKombination(p, p.objekt(o, P, "errechneteKombination"), P + QStringLiteral(".errechneteKombination"),
                                  d.errechneteKombination);

    leseRunden(p, o, P, d.runden);
    lesePausen(p, o, P, d);
    leseSternchen(p, o, P, d.sternchen);
    leseZustaendig(p, o, P, d);
    leseSchalter(p, o, P, d.schalter);

    const QString N = P + QStringLiteral(".startnummern");
    const QJsonObject no = p.objekt(o, P, "startnummern");
    p.nurBekannte(no, N, {"von", "bis", "kommentar"});
    d.startnummerVon = p.zahl(no, N, "von", 0, 1);
    d.startnummerBis = p.zahl(no, N, "bis", 0, 999);
    if (d.startnummerBis < d.startnummerVon)
        p.fehl(N, QStringLiteral("bis kleiner als von"));

    const QString F = P + QStringLiteral(".fristen");
    const QJsonObject fo = p.objekt(o, P, "fristen");
    p.nurBekannte(fo, F, {"wertungszettelTage", "kommentar"});
    d.wertungszettelFristTage = p.zahl(fo, F, "wertungszettelTage", 0);

    const QString V = P + QStringLiteral(".verfahren");
    const QJsonObject vo = p.objekt(o, P, "verfahren");
    p.nurBekannte(vo, V, {"vorrunde", "zwischenrunde", "endrunde", "stichrunde"});
    for (const char *k : {"vorrunde", "zwischenrunde", "endrunde", "stichrunde"})
        d.verfahren.emplace_back(k, p.auswahl(vo, V, k, {"kreuze", "skating", "keine"}, QStringLiteral("Verfahrenskennung")));

    d.fundstellenPraefix = p.text(o, P, "fundstellenPraefix");
    const QString FS = P + QStringLiteral(".fundstellen");
    const QJsonObject fso = p.objekt(o, P, "fundstellen");
    std::set<QString> bekannt;
    for (Fundstelle f : alleFundstellen()) {
        const char *k = fundstellenSchluessel(f);
        bekannt.insert(QLatin1String(k));
        d.fundstellen.emplace_back(k, p.text(fso, FS, k, fundstellePflicht(f)));
    }
    for (auto it = fso.begin(); it != fso.end(); ++it)
        if (!bekannt.count(it.key()))
            p.unbekannt(FS + u'.' + it.key(), QStringLiteral("unbekannter Regel-Schlüssel, wird ignoriert"));
    d.offen = p.texte(o, P, "offen");
    d.nichtUmgesetzt = p.texte(o, P, "nichtUmgesetzt");
}

void leseArtablauf(Pruefer &p, const QJsonObject &j, const QString &W, Artablauf &a);

std::shared_ptr<const Startbuchregel> leseStartbuch(Pruefer &p, const QJsonObject &j, const QString &W, const Wettbewerbsart &w)
{
    auto r = std::make_shared<Startbuchregel>();
    const QString S = W + QStringLiteral(".startbuch");
    const QJsonObject o = p.objekt(j, W, "startbuch");
    p.nurBekannte(o, S, {"klassenfolge", "ohneStartgruppen", "punkte", "platzierungAbProzent", "aufstieg", "direktaufstieg", "kommentar"});
    const auto nur = [&](const std::vector<std::string> &l, const std::vector<std::string> &erlaubt, const QString &wo) {
        for (const auto &x : l)
            if (std::find(erlaubt.begin(), erlaubt.end(), x) == erlaubt.end())
                p.fehl(wo, QStringLiteral("„%1“ führt die Art nicht").arg(QString::fromStdString(x)));
    };
    std::vector<std::string> formen;
    for (const Turnierform &f : w.turnierformen)
        formen.push_back(f.kuerzel);
    r->klassenfolge = p.texte(o, S, "klassenfolge");
    nur(r->klassenfolge, w.startklassen, S + QStringLiteral(".klassenfolge"));
    r->ohneStartgruppen = p.texte(o, S, "ohneStartgruppen", false);
    nur(r->ohneStartgruppen, w.startgruppen, S + QStringLiteral(".ohneStartgruppen"));
    r->platzierungAbProzent = p.zahl(o, S, "platzierungAbProzent", 0, 100);
    const QJsonArray pl = p.liste(o, S, "punkte");
    for (int i = 0; i < pl.size(); ++i) {
        const QString P = QStringLiteral("%1.punkte[%2]").arg(S).arg(i);
        const QJsonObject x = pl[i].toObject();
        p.nurBekannte(x, P, {"formen", "jeGeschlagenes", "hoechstens", "mindestens", "kommentar"});
        Startbuchregel::Punkte y;
        y.formen = p.texte(x, P, "formen");
        nur(y.formen, formen, P + QStringLiteral(".formen"));
        y.jeGeschlagenes = p.zahl(x, P, "jeGeschlagenes", 0);
        y.hoechstens = p.zahl(x, P, "hoechstens", 0, 0, false);
        y.mindestens = p.zahlen(x, P, "mindestens", false);
        r->punkte.push_back(std::move(y));
    }
    const QJsonArray al = p.liste(o, S, "aufstieg");
    for (int i = 0; i < al.size(); ++i) {
        const QString A = QStringLiteral("%1.aufstieg[%2]").arg(S).arg(i);
        const QJsonObject x = al[i].toObject();
        p.nurBekannte(x, A, {"platzierungen", "punkte", "kommentar"});
        r->aufstieg.push_back({p.zahl(x, A, "platzierungen", 0, 0, false), p.zahl(x, A, "punkte", 1)});
    }
    if (o.contains(QLatin1String("direktaufstieg"))) {
        const QString D = S + QStringLiteral(".direktaufstieg");
        const QJsonObject x = p.objekt(o, S, "direktaufstieg");
        p.nurBekannte(x, D, {"formen", "bisPlatz", "kommentar"});
        r->direktaufstiegFormen = p.texte(x, D, "formen");
        nur(r->direktaufstiegFormen, formen, D + QStringLiteral(".formen"));
        r->direktaufstiegBisPlatz = p.zahl(x, D, "bisPlatz", 1);
    }
    return r;
}

// Jeder Eintrag aus `l` muss in `liste` stehen, dem Feld `name` der Wettbewerbsart.
void pruefeBekannt(Pruefer &p, const QString &pfad, const std::vector<std::string> &l, const std::vector<std::string> &liste, const QString &name)
{
    for (const std::string &x : l)
        if (std::find(liste.begin(), liste.end(), x) == liste.end())
            p.fehl(pfad, QStringLiteral("„%1“ nicht in %2").arg(QString::fromStdString(x), name));
}

void leseTurnierart(Pruefer &p, const QJsonObject &a, const QString &T, Wettbewerbsart &w)
{
    p.nurBekannte(a, T, {"name", "taenze", "tempo", "kommentar"});
    w.turnierarten.push_back({p.text(a, T, "name"), p.texte(a, T, "taenze"), {}});
    const QJsonArray tl = p.liste(a, T, "tempo", false);
    for (int m = 0; m < tl.size(); ++m) {
        const QString M = QStringLiteral("%1.tempo[%2]").arg(T).arg(m);
        const QJsonObject to = tl[m].toObject();
        p.nurBekannte(to, M, {"tanz", "von", "bis"});
        const Musiktempo tempo{p.text(to, M, "tanz"), p.zahl(to, M, "von", 1), p.zahl(to, M, "bis", 1)};
        const auto &taenze = w.turnierarten.back().taenze;
        if (std::find(taenze.begin(), taenze.end(), tempo.tanz) == taenze.end())
            p.fehl(M + QStringLiteral(".tanz"), QStringLiteral("nicht in taenze"));
        if (tempo.bis < tempo.von)
            p.fehl(M, QStringLiteral("bis kleiner als von"));
        w.turnierarten.back().tempo.push_back(tempo);
    }
}

void leseAndereForm(Pruefer &p, const QJsonObject &fo, const QString &T, const Wettbewerbsart &w, Turnierform &f)
{
    const QString K = T + QStringLiteral(".andereForm");
    const QJsonObject x = p.objekt(fo, T, "andereForm");
    p.nurBekannte(x, K, {"turnierform", "startklassen", "fundstelle", "kommentar"});
    f.andereForm = p.text(x, K, "turnierform");
    f.andereFormKlassen = p.texte(x, K, "startklassen");
    f.andereFormFundstelle = p.text(x, K, "fundstelle");
    pruefeBekannt(p, K + QStringLiteral(".startklassen"), f.andereFormKlassen, w.startklassen, QStringLiteral("startklassen"));
}

void leseWeitereStarter(Pruefer &p, const QJsonObject &fo, const QString &T, const Wettbewerbsart &w, Turnierform &f)
{
    const auto tanzBekannt = [&w](const std::string &art, const std::string &tanz) {
        const Turnierart *a = w.turnierart(art);
        return a && std::find(a->taenze.begin(), a->taenze.end(), tanz) != a->taenze.end();
    };
    const QJsonArray ws = p.liste(fo, T, "weitereStarter", false);
    for (int m = 0; m < ws.size(); ++m) {
        const QString K = QStringLiteral("%1.weitereStarter[%2]").arg(T).arg(m);
        const QJsonObject x = ws[m].toObject();
        p.nurBekannte(x, K, {"klasse", "turnierart", "tanz", "kommentar"});
        f.weitereStarter.push_back({p.text(x, K, "klasse"), p.text(x, K, "turnierart"), p.text(x, K, "tanz")});
        const WeitereStarter &n = f.weitereStarter.back();
        pruefeBekannt(p, K + QStringLiteral(".klasse"), {n.klasse}, w.startklassen, QStringLiteral("startklassen"));
        if (!tanzBekannt(n.turnierart, n.tanz))
            p.fehl(K + QStringLiteral(".tanz"), QStringLiteral("„%1“ nicht in der Turnierart „%2“")
                                                    .arg(QString::fromStdString(n.tanz), QString::fromStdString(n.turnierart)));
    }
}

void leseFormklassen(Pruefer &p, const QJsonObject &fo, const QString &T, const Wettbewerbsart &w, Turnierform &f)
{
    const QJsonArray fk = p.liste(fo, T, "klassen", false);
    for (int m = 0; m < fk.size(); ++m) {
        const QString K = QStringLiteral("%1.klassen[%2]").arg(T).arg(m);
        if (!fk[m].isObject()) {
            p.fehl(K, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject ko = fk[m].toObject();
        p.nurBekannte(ko, K, {"startgruppen", "klassen", "turnierarten", "kommentar"});
        Formklassen x{p.texte(ko, K, "startgruppen", false), p.texte(ko, K, "klassen"), p.texte(ko, K, "turnierarten", false)};
        for (const std::string &a : x.turnierarten)
            if (!w.turnierart(a))
                p.fehl(K + QStringLiteral(".turnierarten"), QStringLiteral("„%1“ nicht in turnierarten").arg(QString::fromStdString(a)));
        pruefeBekannt(p, K + QStringLiteral(".startgruppen"), x.startgruppen, w.startgruppen, QStringLiteral("startgruppen"));
        pruefeBekannt(p, K + QStringLiteral(".klassen"), x.klassen, w.startklassen, QStringLiteral("startklassen"));
        f.klassen.push_back(std::move(x));
    }
}

void leseTurnierform(Pruefer &p, const QJsonObject &fo, const QString &T, Wettbewerbsart &w)
{
    p.nurBekannte(fo, T, {"kuerzel", "name", "wertungsrichterMin", "wertungsrichterSoll", "wertungsrichterZulaessig",
                          "wertungsrichterGenehmigungMoeglich", "wertungsrichterAusland", "klassen", "praesidium", "praesidiumKlassen", "weitereStarter", "andereForm", "kommentar"});
    Turnierform f{p.text(fo, T, "kuerzel"), p.text(fo, T, "name"), p.zahl(fo, T, "wertungsrichterMin", 1, 3),
                  p.zahl(fo, T, "wertungsrichterSoll", 0, 0, false), {}, false, 0, {}};
    f.wertungsrichterAusland = p.zahl(fo, T, "wertungsrichterAusland", 1, 0, false);
    f.wertungsrichterZulaessig = p.zahlen(fo, T, "wertungsrichterZulaessig", false);
    f.wertungsrichterGenehmigungMoeglich = p.janein(fo, T, "wertungsrichterGenehmigungMoeglich", false, false);
    f.praesidium = p.janein(fo, T, "praesidium", false, false);
    f.praesidiumKlassen = p.texte(fo, T, "praesidiumKlassen", false);
    pruefeBekannt(p, T + QStringLiteral(".praesidiumKlassen"), f.praesidiumKlassen, w.startklassen, QStringLiteral("startklassen"));
    if (fo.contains(QLatin1String("andereForm"))) {
        leseAndereForm(p, fo, T, w, f);
    }
    leseWeitereStarter(p, fo, T, w, f);
    leseFormklassen(p, fo, T, w, f);
    w.turnierformen.push_back(std::move(f));
}

// Turnierformen und Klassen, für die ein Eintrag gilt; `kuerzel`: die Turnierformen der Art.
template <typename Ziel>
void leseUmfang(Pruefer &p, const QJsonObject &o, const QString &P, const Wettbewerbsart &w, const std::vector<std::string> &kuerzel, Ziel &ziel)
{
    ziel.turnierformen = p.texte(o, P, "turnierformen", false);
    ziel.startklassen = p.texte(o, P, "startklassen", false);
    pruefeBekannt(p, P + QStringLiteral(".turnierformen"), ziel.turnierformen, kuerzel, QStringLiteral("turnierformen"));
    pruefeBekannt(p, P + QStringLiteral(".startklassen"), ziel.startklassen, w.startklassen, QStringLiteral("startklassen"));
}

void leseStarterzahlen(Pruefer &p, const QJsonObject &j, const QString &W, const std::vector<std::string> &kuerzel, Wettbewerbsart &w)
{
    const QJsonArray sz = p.liste(j, W, "starterzahlen", false);
    for (int k = 0; k < sz.size(); ++k) {
        const QString T = QStringLiteral("%1.starterzahlen[%2]").arg(W).arg(k);
        const QJsonObject x = sz[k].toObject();
        p.nurBekannte(x, T, {"turnierformen", "startgruppen", "startklassen", "mindestens", "hoechstens", "fundstelle", "kommentar"});
        Starterzahl s;
        leseUmfang(p, x, T, w, kuerzel, s);
        s.startgruppen = p.texte(x, T, "startgruppen", false);
        pruefeBekannt(p, T + QStringLiteral(".startgruppen"), s.startgruppen, w.startgruppen, QStringLiteral("startgruppen"));
        s.mindestens = p.zahl(x, T, "mindestens", 1, 0, false);
        s.hoechstens = p.zahl(x, T, "hoechstens", 1, 0, s.mindestens == 0); // eins von beiden ist Pflicht
        s.fundstelle = p.text(x, T, "fundstelle");
        w.starterzahlen.push_back(std::move(s));
    }
}

void leseWertungsrichtereinsatz(Pruefer &p, const QJsonObject &j, const QString &W, const std::vector<std::string> &kuerzel, Wettbewerbsart &w)
{
    const QString T = W + QStringLiteral(".wertungsrichtereinsatz");
    const QJsonObject o = p.objekt(j, W, "wertungsrichtereinsatz");
    p.nurBekannte(o, T, {"neutral", "neutralFundstelle", "trainerFundstelle", "kommentar"});
    const QJsonArray nl = p.liste(o, T, "neutral", false);
    for (int k = 0; k < nl.size(); ++k) {
        const QString N = QStringLiteral("%1.neutral[%2]").arg(T).arg(k);
        const QJsonObject x = nl[k].toObject();
        p.nurBekannte(x, N, {"turnierformen", "startklassen", "kommentar"});
        Wertungsrichtereinsatz::Bereich b;
        leseUmfang(p, x, N, w, kuerzel, b);
        w.wertungsrichtereinsatz.neutral.push_back(std::move(b));
    }
    w.wertungsrichtereinsatz.neutralFundstelle = p.text(o, T, "neutralFundstelle", !nl.isEmpty());
    w.wertungsrichtereinsatz.trainerFundstelle = p.text(o, T, "trainerFundstelle", false);
}

void leseArtkombination(Pruefer &p, const QJsonObject &j, const QString &W, Wettbewerbsart &w)
{
    const QString T = W + QStringLiteral(".kombination");
    const QJsonObject o = p.objekt(j, W, "kombination");
    p.nurBekannte(o, T, {"startgruppenpaare", "startklassen", "klassenKombinierbar", "genehmigung", "fundstellen", "kommentar"});
    Artkombination &a = w.kombination;
    a.vorhanden = true;
    const QJsonArray gp = p.liste(o, T, "startgruppenpaare", false);
    for (int k = 0; k < gp.size(); ++k) {
        const QString N = QStringLiteral("%1.startgruppenpaare[%2]").arg(T).arg(k);
        const QJsonArray x = gp[k].toArray();
        if (x.size() != 2 || !x[0].isString() || !x[1].isString()) {
            p.fehl(N, QStringLiteral("Paar aus zwei Startgruppen erwartet"));
            continue;
        }
        a.gruppenpaare.emplace_back(x[0].toString().toStdString(), x[1].toString().toStdString());
        pruefeBekannt(p, N, {a.gruppenpaare.back().first, a.gruppenpaare.back().second}, w.startgruppen, QStringLiteral("startgruppen"));
    }
    a.startklassen = p.texte(o, T, "startklassen", false);
    pruefeBekannt(p, T + QStringLiteral(".startklassen"), a.startklassen, w.startklassen, QStringLiteral("startklassen"));
    a.klassen = p.janein(o, T, "klassenKombinierbar", false, false);
    a.genehmigung = p.text(o, T, "genehmigung");
    const QString F = T + QStringLiteral(".fundstellen");
    const QJsonObject fo = p.objekt(o, T, "fundstellen");
    p.nurBekannte(fo, F, {"kombiniert", "startgruppen", "startklassen", "geschlecht", "genehmigung", "entscheidung"});
    p.text(fo, F, "kombiniert"); // Pflicht: Rückfall der übrigen
    for (auto it = fo.begin(); it != fo.end(); ++it)
        a.fundstellen[it.key().toStdString()] = it.value().toString().toStdString();
}

// Tänze je Klasse und Klassen je Startgruppe.
void leseKlassenangaben(Pruefer &p, const QJsonObject &j, const QString &W, Wettbewerbsart &w)
{
    const QJsonArray tk = p.liste(j, W, "taenzeJeKlasse", false);
    for (int k = 0; k < tk.size(); ++k) {
        const QString T = QStringLiteral("%1.taenzeJeKlasse[%2]").arg(W).arg(k);
        const QJsonObject ko = tk[k].toObject();
        p.nurBekannte(ko, T, {"klasse", "startgruppe", "turnierart", "ohne", "anzahl", "kommentar"});
        w.taenzeJeKlasse.push_back({p.text(ko, T, "klasse"), p.text(ko, T, "turnierart"), p.texte(ko, T, "ohne"), p.text(ko, T, "startgruppe", false),
                                    p.zahl(ko, T, "anzahl", 1, 0, false)});
        const Klassentaenze &e = w.taenzeJeKlasse.back();
        if (const auto waehlbar = w.taenzeFuer(e.turnierart, e.klasse, e.startgruppe); e.anzahl > static_cast<int>(waehlbar.size()))
            p.fehl(T + QStringLiteral(".anzahl"), QStringLiteral("höchstens %1 erwartet (wählbare Tänze), gefunden %2").arg(waehlbar.size()).arg(e.anzahl));
    }
    const QJsonArray kg = p.liste(j, W, "startklassenJeGruppe", false);
    for (int k = 0; k < kg.size(); ++k) {
        const QString T = QStringLiteral("%1.startklassenJeGruppe[%2]").arg(W).arg(k);
        const QJsonObject go = kg[k].toObject();
        p.nurBekannte(go, T, {"startgruppe", "klassen", "turnierart", "kommentar"});
        w.startklassenJeGruppe.push_back({p.text(go, T, "startgruppe"), p.texte(go, T, "klassen"), p.text(go, T, "turnierart", false)});
        if (const std::string &a = w.startklassenJeGruppe.back().turnierart; !a.empty() && !w.turnierart(a))
            p.fehl(T + QStringLiteral(".turnierart"), QStringLiteral("„%1“ nicht in turnierarten").arg(QString::fromStdString(a)));
    }
}

Zusammenlegung leseZusammenlegung(Pruefer &p, const QJsonObject &x, const QString &T, const QString &feld, const std::vector<std::string> &liste, const Wettbewerbsart &w)
{
    p.nurBekannte(x, T, {"name", "aus", "fundstelle", "nichtBei", "nurBei", "kommentar"});
    Zusammenlegung n{p.text(x, T, "name"), p.texte(x, T, "aus"), p.text(x, T, "fundstelle", false),
                     p.texte(x, T, "nichtBei", false), p.texte(x, T, "nurBei", false)};
    if (x.value(QLatin1String("aus")).isArray() && n.aus.size() < 2)
        p.fehl(T + QStringLiteral(".aus"), QStringLiteral("mindestens zwei Einträge erwartet"));
    pruefeBekannt(p, T + QStringLiteral(".name"), {n.name}, liste, feld);
    pruefeBekannt(p, T + QStringLiteral(".aus"), n.aus, liste, feld);
    for (const auto &[wo, formen] : {std::pair{".nichtBei", &n.nichtBei}, std::pair{".nurBei", &n.nurBei}})
        for (const std::string &f : *formen)
            if (!w.turnierform(f))
                p.fehl(T + QLatin1String(wo),
                       QStringLiteral("Turnierform „%1“ nicht in turnierformen").arg(QString::fromStdString(f)));
    return n;
}

void leseZusammenlegungen(Pruefer &p, const QJsonObject &j, const QString &W, Wettbewerbsart &w)
{
    const QString Z = W + QStringLiteral(".zusammenlegungen");
    const QJsonObject zo = p.objekt(j, W, "zusammenlegungen");
    p.nurBekannte(zo, Z, {"startgruppen", "startklassen", "kommentar"});
    for (const auto &[feld, ziel, liste] : {std::tuple{"startgruppen", &w.gruppenZusammen, &w.startgruppen},
                                            std::tuple{"startklassen", &w.klassenZusammen, &w.startklassen}}) {
        const QJsonArray zl = p.liste(zo, Z, feld, false);
        for (int k = 0; k < zl.size(); ++k) {
            const QString T = QStringLiteral("%1.%2[%3]").arg(Z, QLatin1String(feld)).arg(k);
            if (!zl[k].isObject()) {
                p.fehl(T, QStringLiteral("Objekt erwartet"));
                continue;
            }
            const QJsonObject x = zl[k].toObject();
            ziel->push_back(leseZusammenlegung(p, x, T, QLatin1String(feld), *liste, w));
        }
    }
}

void leseFundstellenErsatz(Pruefer &p, const QJsonObject &j, const QString &W, Wettbewerbsart &w)
{
    const QJsonArray fe = p.liste(j, W, "fundstellenErsatz", false);
    for (int k = 0; k < fe.size(); ++k) {
        const QJsonArray x = fe[k].toArray();
        if (x.size() != 2 || !x[0].isString() || !x[1].isString() || x[0].toString().isEmpty() || x[1].toString().isEmpty())
            p.fehl(QStringLiteral("%1.fundstellenErsatz[%2]").arg(W).arg(k),
                   QStringLiteral("Paar aus zwei Fundstellen erwartet (Text des Programms, Fundstelle der Art)"));
        else
            w.fundstellenErsatz.emplace_back(x[0].toString().toStdString(), x[1].toString().toStdString());
    }
    std::stable_sort(w.fundstellenErsatz.begin(), w.fundstellenErsatz.end(),
                     [](const auto &a, const auto &b) { return a.first.size() > b.first.size(); });
}

void leseWettbewerbsart(Pruefer &p, const QJsonObject &j, const QString &W, Regelwerk &r, bool schema2)
{
    if (schema2)
        p.nurBekannte(j, W, {"name", "startgruppen", "startklassen", "turnierarten", "turnierformen", "taenzeJeKlasse",
                             "startklassenJeGruppe", "kommentar", "teilnehmer", "partner", "bezeichnungen", "ablauf", "ablaufJeForm", "ablaufJeStartgruppe",
                             "wertungsrichter", "trickbegrenzung", "esv", "status", "fundstellen", "regeln", "zusammenlegungen", "zusatzgruppen",
                             "fundstellenErsatz", "starterzahlen", "wertungsrichtereinsatz", "kombination", "startbuch"});
    else
        p.nurBekannte(j, W, {"name", "startgruppen", "startklassen", "turnierarten", "turnierformen", "taenzeJeKlasse",
                             "startklassenJeGruppe", "kommentar"});
    Wettbewerbsart w;
    w.name = p.text(j, W, "name");
    if (schema2) {
        Artablauf a;
        a.art = w.name;
        leseArtablauf(p, j, W, a);
        r.ablaeufe.arten.push_back(std::move(a));
    }
    w.startgruppen = p.texte(j, W, "startgruppen");
    w.startklassen = p.texte(j, W, "startklassen");
    const QJsonArray ta = p.liste(j, W, "turnierarten");
    for (int k = 0; k < ta.size(); ++k) {
        const QString T = QStringLiteral("%1.turnierarten[%2]").arg(W).arg(k);
        const QJsonObject a = ta[k].toObject();
        if (!ta[k].isObject()) {
            p.fehl(T, QStringLiteral("Objekt erwartet"));
            continue;
        }
        leseTurnierart(p, a, T, w);
    }
    const QJsonArray tf = p.liste(j, W, "turnierformen");
    for (int k = 0; k < tf.size(); ++k) {
        const QString T = QStringLiteral("%1.turnierformen[%2]").arg(W).arg(k);
        if (!tf[k].isObject()) {
            p.fehl(T, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject fo = tf[k].toObject();
        leseTurnierform(p, fo, T, w);
    }
    std::vector<std::string> kuerzel;
    for (const Turnierform &f : w.turnierformen)
        kuerzel.push_back(f.kuerzel);
    for (std::size_t k = 0; k < w.turnierformen.size(); ++k)
        if (const std::string &x = w.turnierformen[k].andereForm; !x.empty())
            pruefeBekannt(p, QStringLiteral("%1.turnierformen[%2].andereForm.turnierform").arg(W).arg(k), {x}, kuerzel, QStringLiteral("turnierformen"));
    leseStarterzahlen(p, j, W, kuerzel, w);
    if (j.contains(QLatin1String("wertungsrichtereinsatz"))) {
        leseWertungsrichtereinsatz(p, j, W, kuerzel, w);
    }
    if (j.contains(QLatin1String("kombination"))) {
        leseArtkombination(p, j, W, w);
    }
    leseKlassenangaben(p, j, W, w);
    if (j.contains(QLatin1String("zusammenlegungen"))) {
        leseZusammenlegungen(p, j, W, w);
    }
    if (j.contains(QLatin1String("startbuch")))
        w.startbuch = leseStartbuch(p, j, W, w);
    w.zusatzgruppen = p.texte(j, W, "zusatzgruppen", false);
    pruefeBekannt(p, W + QStringLiteral(".zusatzgruppen"), w.zusatzgruppen, w.startgruppen, QStringLiteral("startgruppen"));
    leseFundstellenErsatz(p, j, W, w);
    r.wettbewerbsarten.push_back(std::move(w));
}

// `ablauf`: nur Schema 2 – Angaben je Art (teilnehmer, ablauf, …) nach
// r.ablaeufe.arten; bei Schema 1 nullptr, Felder wie bisher.
void leseWettbewerbsarten(Pruefer &p, const QJsonArray &arten, Regelwerk &r, bool schema2 = false)
{
    for (int i = 0; i < arten.size(); ++i) {
        const QString W = QStringLiteral("wettbewerbsarten[%1]").arg(i);
        if (!arten[i].isObject()) {
            p.fehl(W, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject j = arten[i].toObject();
        leseWettbewerbsart(p, j, W, r, schema2);
    }
}


// --- Schema 2: Abläufe, Wertungsschemata, Beispielrechnungen ----------------
// (Regel-Engine-Entwurf 2.2–2.4, 3, 4.5; Schritt 4). Hier nur Form und Typen;
// Verweise, Bausteinkatalog, Graph und Status prüft kern/ablaufdefinition.

std::vector<std::string> fundstellenListe(Pruefer &p, const QJsonObject &o, const QString &pfad)
{
    return p.texte(o, pfad, "fundstellen", false);
}

// "status": "offen" | "umgesetzt" (Vorgabe umgesetzt).
bool statusOffen(Pruefer &p, const QJsonObject &o, const QString &pfad)
{
    if (!o.contains(QLatin1String("status")))
        return false;
    return p.auswahl(o, pfad, "status", {"offen", "umgesetzt"}) == "offen";
}

// Offener Wert: {"status": "offen", "kommentar": …} an Stelle eines Werts.
bool istOffenerWert(const QJsonValue &v)
{
    return v.isObject() && v.toObject().value(QLatin1String("status")).toString() == QLatin1String("offen");
}

bool leseOffenenWert(Pruefer &p, const QJsonValue &v, const QString &pfad, std::string *kommentar = nullptr)
{
    if (!istOffenerWert(v))
        return false;
    const QJsonObject o = v.toObject();
    p.nurBekannte(o, pfad, {"status", "kommentar", "fundstellen"});
    fundstellenListe(p, o, pfad);
    if (kommentar)
        *kommentar = p.text(o, pfad, "kommentar", false);
    return true;
}

void pruefeParameter(Pruefer &p, const Bausteinbeschreibung &b, const QString &name, const QJsonValue &v, const QString &pfad)
{
    const Parameterregel *r = nullptr;
    QStringList namen;
    for (const auto &x : b.parameter) {
        namen << QString::fromStdString(x.name);
        if (x.name == name.toStdString())
            r = &x;
    }
    if (!r) {
        p.fehl(pfad, QStringLiteral("unbekannter Parameter von %1 (bekannt: %2)")
                         .arg(QString::fromStdString(b.kennung), namen.isEmpty() ? QStringLiteral("keine") : namen.join(u','+QString(u' '))));
        return;
    }
    auto ganz = [](const QJsonValue &x) { return ganzeZahl(x); };
    auto erlaubt = [r](const QJsonValue &x) {
        return x.isString() && std::find(r->erlaubt.begin(), r->erlaubt.end(), x.toString().toStdString()) != r->erlaubt.end();
    };
    QStringList werte;
    for (const auto &e : r->erlaubt)
        werte << QString::fromStdString(e);
    switch (r->typ) {
    case Parametertyp::Zahl:
        if (!ganz(v) || v.toInt() < r->min || v.toInt() > r->max)
            p.fehl(pfad, QStringLiteral("ganze Zahl von %1 bis %2 erwartet").arg(r->min).arg(r->max));
        break;
    case Parametertyp::Text:
        if (!erlaubt(v))
            p.fehl(pfad, QStringLiteral("einer der Werte %1 erwartet").arg(werte.join(QStringLiteral(", "))));
        break;
    case Parametertyp::ZahlOderText:
        if (!erlaubt(v) && (!ganz(v) || v.toInt() < r->min || v.toInt() > r->max))
            p.fehl(pfad, QStringLiteral("ganze Zahl von %1 bis %2 oder %3 erwartet").arg(r->min).arg(r->max).arg(werte.join(QStringLiteral(", "))));
        break;
    case Parametertyp::Bruch: {
        const QJsonArray a = v.toArray();
        if (!v.isArray() || a.size() != 2 || !ganz(a[0]) || !ganz(a[1]) || a[0].toInt() <= 0 || a[0].toInt() > a[1].toInt())
            p.fehl(pfad, QStringLiteral("Bruch [zaehler, nenner] mit 0 < zaehler ≤ nenner erwartet"));
        break;
    }
    case Parametertyp::Liste:
        if (!v.isArray())
            p.fehl(pfad, QStringLiteral("Liste erwartet"));
        break;
    }
}

// Bausteinverweis: Text („kreuzsumme@1“) oder Objekt. Ein Objekt nur mit
// "status": "offen" ist ein offener Wert ohne Baustein.
std::optional<Bausteinbezug> leseBezug(Pruefer &p, const QJsonValue &v, const QString &pfad)
{
    Bausteinbezug b;
    if (v.isString()) {
        b.kennung = v.toString().toStdString();
        if (b.kennung.empty())
            p.fehl(pfad, QStringLiteral("Bausteinkennung darf nicht leer sein"));
        return b;
    }
    if (!v.isObject()) {
        p.fehl(pfad, QStringLiteral("Bausteinkennung (Text) oder Objekt mit „baustein“ erwartet"));
        return std::nullopt;
    }
    const QJsonObject o = v.toObject();
    p.nurBekannte(o, pfad, {"baustein", "parameter", "status", "kommentar", "durch", "einheit", "fundstellen"});
    b.offen = statusOffen(p, o, pfad);
    b.kennung = p.text(o, pfad, "baustein", !b.offen);
    if (o.value(QLatin1String("baustein")).isString() && b.kennung.empty())
        p.fehl(pfad + QStringLiteral(".baustein"), QStringLiteral("darf nicht leer sein"));
    b.durch = p.text(o, pfad, "durch", false);
    b.einheit = p.text(o, pfad, "einheit", false);
    b.kommentar = p.text(o, pfad, "kommentar", false);
    b.fundstellen = fundstellenListe(p, o, pfad);
    const QJsonObject par = p.objekt(o, pfad, "parameter", false);
    const QString PA = pfad + QStringLiteral(".parameter");
    const Bausteinbeschreibung *k = b.kennung.empty() ? nullptr : findeBaustein(b.kennung);
    for (auto it = par.begin(); it != par.end(); ++it) {
        const QString P = Pruefer::unter(PA, it.key());
        if (leseOffenenWert(p, it.value(), P))
            b.offeneParameter.push_back(it.key().toStdString());
        else if (k)
            pruefeParameter(p, *k, it.key(), it.value(), P);
        b.parameter.emplace_back(it.key().toStdString(), kompakterWert(it.value()).toStdString());
    }
    return b;
}

std::optional<Bausteinbezug> leseBezugFeld(Pruefer &p, const QJsonObject &o, const QString &pfad, const char *k, bool pflicht = false)
{
    if (!o.contains(QLatin1String(k))) {
        if (pflicht)
            p.da(o, pfad, k);
        return std::nullopt;
    }
    return leseBezug(p, o.value(QLatin1String(k)), Pruefer::unter(pfad, QLatin1String(k)));
}

void leseZahlbedingung(Pruefer &p, const QJsonObject &o, const QString &pfad, const char *k, Zahlbedingung &z)
{
    if (!o.contains(QLatin1String(k)))
        return;
    const QString Z = Pruefer::unter(pfad, QLatin1String(k));
    const QJsonObject b = p.objekt(o, pfad, k);
    p.nurBekannte(b, Z, {"ab", "bis", "gleich"});
    z.ab = p.zahl(b, Z, "ab", 0, -1, false);
    z.bis = p.zahl(b, Z, "bis", 0, -1, false);
    z.gleich = p.zahl(b, Z, "gleich", 0, -1, false);
    if (!z.gesetzt())
        p.fehl(Z, QStringLiteral("„ab“, „bis“ oder „gleich“ erwartet"));
    if (z.gleich >= 0 && (z.ab >= 0 || z.bis >= 0))
        p.fehl(Z, QStringLiteral("„gleich“ nicht zusammen mit „ab“/„bis“"));
    if (z.ab >= 0 && z.bis >= 0 && z.bis < z.ab)
        p.fehl(Z, QStringLiteral("bis kleiner als ab"));
}

void leseBedingung(Pruefer &p, const QJsonObject &u, const QString &U, Uebergang &x)
{
    const QString W = U + QStringLiteral(".wenn");
    const QJsonObject w = p.objekt(u, U, "wenn");
    p.nurBekannte(w, W, {"ausgang", "starter", "gewaehlt", "uebrige", "getanzt", "turnierform", "wertung"});
    if (u.value(QLatin1String("wenn")).isObject() && w.isEmpty())
        p.fehl(W, QStringLiteral("mindestens eine Bedingung erwartet (sonst {\"sonst\": true})"));
    x.wenn.ausgang = p.text(w, W, "ausgang", false);
    if (w.value(QLatin1String("ausgang")).isString() && x.wenn.ausgang.empty())
        p.fehl(W + QStringLiteral(".ausgang"), QStringLiteral("leerer Ausgang (Namen eines Ausgangs oder {\"sonst\": true} angeben)"));
    leseZahlbedingung(p, w, W, "starter", x.wenn.starter);
    leseZahlbedingung(p, w, W, "gewaehlt", x.wenn.gewaehlt);
    leseZahlbedingung(p, w, W, "uebrige", x.wenn.uebrige);
    if (w.contains(QLatin1String("getanzt"))) {
        const QString G = W + QStringLiteral(".getanzt");
        const QJsonObject g = p.objekt(w, W, "getanzt");
        p.nurBekannte(g, G, {"phase", "ab", "bis"});
        x.wenn.getanztPhase = p.text(g, G, "phase");
        x.wenn.getanzt.ab = p.zahl(g, G, "ab", 0, -1, false);
        x.wenn.getanzt.bis = p.zahl(g, G, "bis", 0, -1, false);
        if (!x.wenn.getanzt.gesetzt())
            p.fehl(G, QStringLiteral("„ab“ oder „bis“ erwartet"));
    }
    if (w.contains(QLatin1String("turnierform"))) {
        x.wenn.turnierformen = p.texte(w, W, "turnierform");
        if (x.wenn.turnierformen.empty())
            p.fehl(W + QStringLiteral(".turnierform"), QStringLiteral("mindestens ein Kürzel erwartet"));
    }
    if (w.contains(QLatin1String("wertung"))) {
        x.wenn.wertungen = p.texte(w, W, "wertung");
        if (x.wenn.wertungen.empty())
            p.fehl(W + QStringLiteral(".wertung"), QStringLiteral("mindestens eine Wertung erwartet"));
    }
}

Ziel leseZiel(Pruefer &p, const QJsonObject &zo, const QString &Z)
{
    p.nurBekannte(zo, Z, {"ziel", "feld", "durch", "optionen", "begruendungPflicht", "kommentar"});
    Ziel ziel;
    ziel.ziel = p.text(zo, Z, "ziel");
    if (ziel.ziel == kZielEntscheidung) {
        if (zo.contains(QLatin1String("feld")))
            p.fehl(Z + QStringLiteral(".feld"), QStringLiteral("nicht bei Ziel „entscheidung“"));
        ziel.durch = p.text(zo, Z, "durch", false);
        ziel.optionen = p.texte(zo, Z, "optionen", false);
        ziel.begruendungPflicht = p.janein(zo, Z, "begruendungPflicht", false, false);
    } else {
        ziel.feld = p.auswahl(zo, Z, "feld", {"alle", "gewaehlte", "uebrige"});
        for (const char *nur : {"durch", "optionen", "begruendungPflicht"})
            if (zo.contains(QLatin1String(nur)))
                p.fehl(Pruefer::unter(Z, QLatin1String(nur)), QStringLiteral("nur bei Ziel „entscheidung“"));
    }
    return ziel;
}

// Übergänge (Entwurf 2.3/2.4): [{wenn|sonst, ziele, uebrige}], erster Treffer gilt.
std::vector<Uebergang> leseUebergaenge(Pruefer &p, const QJsonObject &o, const QString &pfad, const char *k, bool pflicht)
{
    std::vector<Uebergang> l;
    const QJsonArray a = p.liste(o, pfad, k, pflicht);
    const QString L = Pruefer::unter(pfad, QLatin1String(k));
    for (int i = 0; i < a.size(); ++i) {
        const QString U = QStringLiteral("%1[%2]").arg(L).arg(i);
        if (!a[i].isObject()) {
            p.fehl(U, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject u = a[i].toObject();
        p.nurBekannte(u, U, {"wenn", "sonst", "ziele", "uebrige", "kommentar"});
        Uebergang x;
        x.kommentar = p.text(u, U, "kommentar", false);
        if (u.contains(QLatin1String("sonst"))) {
            x.wenn.sonst = p.janein(u, U, "sonst");
            if (u.value(QLatin1String("sonst")).isBool() && !x.wenn.sonst)
                p.fehl(U + QStringLiteral(".sonst"), QStringLiteral("nur true zulässig (sonst „wenn“ angeben)"));
            if (u.contains(QLatin1String("wenn")))
                p.fehl(U, QStringLiteral("„wenn“ und „sonst“ schließen sich aus"));
        } else {
            leseBedingung(p, u, U, x);
        }
        const QJsonArray zl = p.liste(u, U, "ziele");
        if (u.value(QLatin1String("ziele")).isArray() && zl.isEmpty())
            p.fehl(U + QStringLiteral(".ziele"), QStringLiteral("mindestens ein Ziel erwartet"));
        for (int z = 0; z < zl.size(); ++z) {
            const QString Z = QStringLiteral("%1.ziele[%2]").arg(U).arg(z);
            if (!zl[z].isObject()) {
                p.fehl(Z, QStringLiteral("Objekt erwartet"));
                continue;
            }
            const QJsonObject zo = zl[z].toObject();
            x.ziele.push_back(leseZiel(p, zo, Z));
        }
        x.uebrige = leseBezugFeld(p, u, U, "uebrige");
        l.push_back(std::move(x));
    }
    return l;
}

void leseKreuzanteil(Pruefer &p, const QJsonObject &v, const QString &K, Kreuzvorgabe &k)
{
    k.zaehler = p.zahl(v, K, "zaehler", 1);
    k.nenner = p.zahl(v, K, "nenner", 1);
    if (k.zaehler > k.nenner)
        p.fehl(K + QStringLiteral(".zaehler"), QStringLiteral("größer als nenner"));
    if (!v.contains(QLatin1String("rundung")))
        p.da(v, K, "rundung");
    else if (leseOffenenWert(p, v.value(QLatin1String("rundung")), K + QStringLiteral(".rundung")))
        k.rundungOffen = true;
    else
        k.rundung = p.auswahl(v, K, "rundung", {"ab", "auf", "kaufmaennisch"});
    k.hoechstens = p.zahl(v, K, "hoechstens", 1, 0, false);
}

void leseKreuzstufen(Pruefer &p, const QJsonObject &v, const QString &K, Kreuzvorgabe &k)
{
    const QJsonArray sa = p.liste(v, K, "stufen");
    for (int i = 0; i < sa.size(); ++i) {
        const QString S = QStringLiteral("%1.stufen[%2]").arg(K).arg(i);
        if (!sa[i].isObject()) {
            p.fehl(S, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject so = sa[i].toObject();
        p.nurBekannte(so, S, {"bis", "kreuze", "kommentar"});
        const bool letzte = i + 1 == sa.size();
        const int bis = letzte && !so.contains(QLatin1String("bis")) ? 0 : p.zahl(so, S, "bis", 2);
        const int kreuze = p.zahl(so, S, "kreuze", 1);
        if (bis > 0 && kreuze >= bis)
            p.fehl(S + QStringLiteral(".kreuze"), QStringLiteral("muss kleiner als bis sein"));
        if (bis > 0 && !k.stufen.empty() && bis <= k.stufen.back().first)
            p.fehl(S + QStringLiteral(".bis"), QStringLiteral("muss größer als in der Stufe davor sein"));
        k.stufen.emplace_back(bis, kreuze);
    }
    k.haelfteregel = p.janein(v, K, "haelfteregel", true, false);
}

void leseKreuzvorgabe(Pruefer &p, const QJsonObject &o, const QString &pfad, Kreuzvorgabe &k)
{
    if (!o.contains(QLatin1String("kreuzvorgabe")))
        return;
    const QString K = pfad + QStringLiteral(".kreuzvorgabe");
    const QJsonObject v = p.objekt(o, pfad, "kreuzvorgabe");
    p.nurBekannte(v, K, {"art", "zaehler", "nenner", "rundung", "hoechstens", "fest", "stufen", "haelfteregel", "jeForm", "status", "kommentar"});
    k.offen = statusOffen(p, v, K);
    k.art = k.offen && !v.contains(QLatin1String("art")) ? std::string() : p.auswahl(v, K, "art", {"tabelle", "anteil", "fest", "stufen"});
    if (k.art == "anteil") {
        leseKreuzanteil(p, v, K, k);
    } else {
        for (const char *nur : {"zaehler", "nenner", "rundung", "hoechstens"})
            if (v.contains(QLatin1String(nur)))
                p.fehl(Pruefer::unter(K, QLatin1String(nur)), QStringLiteral("nur bei art „anteil“"));
    }
    if (k.art == "fest")
        k.fest = p.zahl(v, K, "fest", 1);
    else if (v.contains(QLatin1String("fest")))
        p.fehl(K + QStringLiteral(".fest"), QStringLiteral("nur bei art „fest“"));
    if (k.art == "stufen") { // {"bis": 12, "kreuze": 6}, …; die letzte ohne „bis“
        leseKreuzstufen(p, v, K, k);
    } else {
        for (const char *nur : {"stufen", "haelfteregel"})
            if (v.contains(QLatin1String(nur)))
                p.fehl(Pruefer::unter(K, QLatin1String(nur)), QStringLiteral("nur bei art „stufen“"));
    }
    const QJsonObject jf = p.objekt(v, K, "jeForm", false);
    for (auto it = jf.begin(); it != jf.end(); ++it) {
        const double d = it.value().toDouble();
        if (!ganzeZahl(it.value()) || d < 1)
            p.fehl(Pruefer::unter(K + QStringLiteral(".jeForm"), it.key()), QStringLiteral("ganze Zahl ab 1 erwartet"));
        else
            k.jeForm.emplace_back(it.key().toStdString(), static_cast<int>(d));
    }
}

constexpr std::initializer_list<const char *> kBekanntgabe = {"geschlossen", "offen", "offenJeTanz", "wahl"};
constexpr std::initializer_list<const char *> kErfassung = {"kreuze", "plaetze", "punkte", "ziffern", "ajsWerte"};

void leseFinalaufteilung(Pruefer &p, const QJsonObject &o, const QString &P, Phase &x)
{
    const QString F = P + QStringLiteral(".finalaufteilung");
    const QJsonObject f = p.objekt(o, P, "finalaufteilung");
    p.nurBekannte(f, F, {"kleinesFinale", "grossesFinale", "grosses", "kommentar", "fundstellen"});
    x.finalaufteilung.kleinesFinale = p.text(f, F, "kleinesFinale");
    x.finalaufteilung.grossesFinale = p.text(f, F, "grossesFinale");
    for (const QJsonValue &w : p.liste(f, F, "grosses")) {
        const QJsonArray z = w.toArray();
        const int starter = z.size() == 2 ? z[0].toInt() : 0, grosses = z.size() == 2 ? z[1].toInt() : 0;
        if (grosses < 2 || grosses > starter - 2 || (!x.finalaufteilung.grosses.empty() && starter <= x.finalaufteilung.grosses.back().first))
            p.fehl(F + QStringLiteral(".grosses"), QStringLiteral("Paare [Starter, davon im Großen Finale] erwartet, aufsteigend, in jedem Finale mindestens zwei"));
        x.finalaufteilung.grosses.emplace_back(starter, grosses);
    }
    if (x.finalaufteilung.grosses.empty())
        p.fehl(F + QStringLiteral(".grosses"), QStringLiteral("mindestens ein Eintrag erwartet"));
}

void leseTanzfolgen(Pruefer &p, const QJsonObject &o, const QString &P, Phase &x)
{
    if (o.contains(QLatin1String("taenze"))) {
        x.taenzeImWechsel.push_back(p.texte(o, P, "taenze"));
        if (o.contains(QLatin1String("taenzeImWechsel")))
            p.fehl(P + QStringLiteral(".taenzeImWechsel"), QStringLiteral("nicht zusammen mit „taenze“"));
    } else if (o.contains(QLatin1String("taenzeImWechsel"))) {
        const QJsonArray wechsel = p.liste(o, P, "taenzeImWechsel");
        for (const QJsonValue &w : wechsel) {
            std::vector<std::string> folge;
            for (const QJsonValue &t : w.toArray())
                folge.push_back(t.toString().toStdString());
            x.taenzeImWechsel.push_back(std::move(folge));
        }
        if (x.taenzeImWechsel.size() < 2)
            p.fehl(P + QStringLiteral(".taenzeImWechsel"), QStringLiteral("mindestens zwei Tanzfolgen erwartet"));
        if (!x.wiederholbar)
            p.fehl(P + QStringLiteral(".taenzeImWechsel"), QStringLiteral("nur bei „wiederholbar“"));
    }
    for (const auto &folge : x.taenzeImWechsel)
        if (folge.empty() || std::any_of(folge.begin(), folge.end(), [&](const std::string &t) { return t.empty() || std::count(folge.begin(), folge.end(), t) > 1; }))
            p.fehl(P + (o.contains(QLatin1String("taenze")) ? QStringLiteral(".taenze") : QStringLiteral(".taenzeImWechsel")),
                   QStringLiteral("Liste verschiedener Tänze erwartet"));
}

void leseDurchgaenge(Pruefer &p, const QJsonObject &o, const QString &P, Phase &x)
{
    const QJsonArray dg = p.liste(o, P, "durchgaenge", false);
    for (int i = 0; i < dg.size(); ++i) {
        const QString D = QStringLiteral("%1.durchgaenge[%2]").arg(P).arg(i);
        if (!dg[i].isObject()) {
            p.fehl(D, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject d = dg[i].toObject();
        p.nurBekannte(d, D, {"name", "dauer", "starter", "kann", "taenze"});
        x.durchgaenge.push_back({p.text(d, D, "name"), p.zahl(d, D, "dauer", 10), p.zahl(d, D, "starter", 1, 0, false),
                                 p.janein(d, D, "kann", false, false), p.texte(d, D, "taenze", false)});
    }
}

void leseWeitereWertungen(Pruefer &p, const QJsonObject &o, const QString &P, Phase &x)
{
    const QJsonArray ww = p.liste(o, P, "weitereWertungen", false);
    for (int i = 0; i < ww.size(); ++i) {
        const QString V = QStringLiteral("%1.weitereWertungen[%2]").arg(P).arg(i);
        if (ww[i].isString()) {
            lasseWertungZu(x, ww[i].toString().toStdString());
        } else if (ww[i].isObject()) {
            const QJsonObject vo = ww[i].toObject();
            p.nurBekannte(vo, V, {"wertung", "auswahl", "kreuzvorgabe", "kommentar"});
            const std::optional<Bausteinbezug> auswahl = leseBezugFeld(p, vo, V, "auswahl");
            Kreuzvorgabe k;
            leseKreuzvorgabe(p, vo, V, k);
            if (!auswahl && vo.contains(QLatin1String("kreuzvorgabe")))
                p.fehl(V + QStringLiteral(".kreuzvorgabe"), QStringLiteral("nur zusammen mit „auswahl“"));
            lasseWertungZu(x, p.text(vo, V, "wertung"), auswahl, k);
        } else {
            p.fehl(V, QStringLiteral("Name einer Wertung oder Objekt erwartet"));
        }
    }
}

Phase lesePhase(Pruefer &p, const QJsonObject &o, const QString &P)
{
    p.nurBekannte(o, P, {"id", "name", "typ", "wertung", "weitereWertungen", "bekanntgabe", "wiederholbar", "hoechstens", "startfolge", "kreuzvorgabe",
                         "auswahl", "weiter", "hoffnungsrunde", "finalaufteilung", "taenze", "taenzeImWechsel", "tanzdauer", "durchgaenge", "plaetze", "ausgeschiedene", "mindestStarter", "hoechstensStarter", "status",
                         "kommentar", "fundstellen"});
    Phase x;
    x.id = p.text(o, P, "id");
    static const QRegularExpression kennung(QStringLiteral("^[a-z0-9][a-z0-9-]*$"));
    if (o.value(QLatin1String("id")).isString() && !kennung.match(QString::fromStdString(x.id)).hasMatch())
        p.fehl(P + QStringLiteral(".id"), QStringLiteral("Kennung aus Kleinbuchstaben, Ziffern und Bindestrich erwartet"));
    x.name = p.text(o, P, "name", false);
    const std::string typ = p.auswahl(o, P, "typ", {"sichtung", "auswahl", "platzierung"});
    x.typ = typ == "sichtung" ? Phasentyp::Sichtung : typ == "platzierung" ? Phasentyp::Platzierung : Phasentyp::Auswahl;
    x.wertung = p.text(o, P, "wertung", false);
    if (o.contains(QLatin1String("bekanntgabe")))
        x.bekanntgabe = p.auswahl(o, P, "bekanntgabe", kBekanntgabe);
    x.wiederholbar = p.janein(o, P, "wiederholbar", false, false);
    if (o.contains(QLatin1String("hoechstens"))) {
        if (o.value(QLatin1String("hoechstens")).isString()) {
            x.hoechstensAusRegeln = p.auswahl(o, P, "hoechstens", {"ausRegeln"}) == "ausRegeln";
        } else {
            x.hoechstens = p.zahl(o, P, "hoechstens", 1);
        }
    }
    x.startfolge = leseBezugFeld(p, o, P, "startfolge");
    leseKreuzvorgabe(p, o, P, x.kreuzvorgabe);
    x.auswahl = leseBezugFeld(p, o, P, "auswahl");
    x.weiter = leseUebergaenge(p, o, P, "weiter", false);
    x.hoffnungsrunde = p.text(o, P, "hoffnungsrunde", false);
    if (o.contains(QLatin1String("finalaufteilung"))) {
        leseFinalaufteilung(p, o, P, x);
    }
    leseTanzfolgen(p, o, P, x);
    if (o.contains(QLatin1String("tanzdauer"))) {
        const QString TD = P + QStringLiteral(".tanzdauer");
        const QJsonObject td = p.objekt(o, P, "tanzdauer");
        p.nurBekannte(td, TD, {"von", "bis"});
        x.tanzdauerVon = p.zahl(td, TD, "von", 0); // 0 = nur eine Höchstdauer
        x.tanzdauerBis = p.zahl(td, TD, "bis", 10);
        if (x.tanzdauerBis < x.tanzdauerVon)
            p.fehl(TD, QStringLiteral("bis kleiner als von"));
    }
    leseDurchgaenge(p, o, P, x);
    if (o.contains(QLatin1String("plaetze"))) {
        const QString PL = P + QStringLiteral(".plaetze");
        const QJsonObject pl = p.objekt(o, P, "plaetze");
        p.nurBekannte(pl, PL, {"ab", "anschliessendAn"});
        x.plaetzeAb = p.zahl(pl, PL, "ab", 1, 0, false);
        x.anschliessendAn = p.text(pl, PL, "anschliessendAn", false);
        if (pl.contains(QLatin1String("ab")) == pl.contains(QLatin1String("anschliessendAn")))
            p.fehl(PL, QStringLiteral("genau eines von „ab“ und „anschliessendAn“ erwartet"));
    }
    x.ausgeschiedene = leseBezugFeld(p, o, P, "ausgeschiedene");
    x.mindestStarter = p.zahl(o, P, "mindestStarter", 1, 0, false);
    x.hoechstensStarter = p.zahl(o, P, "hoechstensStarter", 1, 0, false);
    x.offen = statusOffen(p, o, P);
    x.kommentar = p.text(o, P, "kommentar", false);
    x.fundstellen = fundstellenListe(p, o, P);
    // Zuletzt: jede weitere Wertung übernimmt die übrigen Angaben der Phase.
    leseWeitereWertungen(p, o, P, x);
    return x;
}

void leseRundenschritt(Pruefer &p, const QJsonObject &fo, const QString &F, const Ablaufdefinition &a, std::vector<std::string> &folge, std::vector<int> &zielgroessen)
{
    p.nurBekannte(fo, F, {"phase", "starter"});
    const std::string ph = p.text(fo, F, "phase");
    const int zielgroesse = p.zahl(fo, F, "starter", 1, 0, false);
    if (fo.value(QLatin1String("phase")).isString() && !a.phase(ph))
        p.fehl(F + QStringLiteral(".phase"), QStringLiteral("Phase „%1“ gibt es im Ablauf nicht").arg(QString::fromStdString(ph)));
    folge.push_back(ph);
    zielgroessen.push_back(fo.contains(QLatin1String("starter")) ? zielgroesse : 0);
}

// Planungsbaustein rundentabelle@1: Parameter tabelle = [{von, bis, folge[{phase, starter}]}],
// lückenlos ab 1, "bis": 0 = unbegrenzt (nur letzte Zeile).
void leseRundentabelle(Pruefer &p, const QJsonObject &planung, const QString &A, Ablaufdefinition &a)
{
    const QString T = A + QStringLiteral(".planung.parameter.tabelle");
    const QJsonValue tv = planung.value(QLatin1String("parameter")).toObject().value(QLatin1String("tabelle"));
    if (!tv.isArray()) {
        if (!istOffenerWert(tv))
            p.fehl(T, QStringLiteral("fehlt (Pflichtparameter von rundentabelle@1)"));
        return;
    }
    const QJsonArray t = tv.toArray();
    if (t.isEmpty())
        p.fehl(T, QStringLiteral("mindestens eine Zeile erwartet"));
    int erwartet = 1;
    for (int i = 0; i < t.size(); ++i) {
        const QString Z = QStringLiteral("%1[%2]").arg(T).arg(i);
        if (!t[i].isObject()) {
            p.fehl(Z, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject z = t[i].toObject();
        p.nurBekannte(z, Z, {"von", "bis", "folge", "kommentar"});
        const int von = p.zahl(z, Z, "von", 1), bis = p.zahl(z, Z, "bis", 0);
        if (von != erwartet)
            p.fehl(Z + QStringLiteral(".von"), QStringLiteral("lückenlos aufsteigend erwartet (hier %1)").arg(erwartet));
        if (bis == 0 && i + 1 != t.size())
            p.fehl(Z + QStringLiteral(".bis"), QStringLiteral("0 (unbegrenzt) nur in der letzten Zeile"));
        else if (bis != 0 && bis < von)
            p.fehl(Z + QStringLiteral(".bis"), QStringLiteral("kleiner als von"));
        erwartet = bis + 1;
        std::vector<std::string> folge;
        std::vector<int> zielgroessen;
        const QJsonArray f = p.liste(z, Z, "folge");
        if (z.value(QLatin1String("folge")).isArray() && f.isEmpty())
            p.fehl(Z + QStringLiteral(".folge"), QStringLiteral("mindestens eine Phase erwartet"));
        for (int k = 0; k < f.size(); ++k) {
            const QString F = QStringLiteral("%1.folge[%2]").arg(Z).arg(k);
            const QJsonObject fo = f[k].toObject();
            if (!f[k].isObject()) {
                p.fehl(F, QStringLiteral("Objekt erwartet"));
                continue;
            }
            leseRundenschritt(p, fo, F, a, folge, zielgroessen);
        }
        a.planungsfolgen.push_back(std::move(folge));
        a.planungsbereiche.emplace_back(von, bis);
        a.planungsstarter.push_back(std::move(zielgroessen));
    }
}

void leseStichrundenregel(Pruefer &p, const QJsonObject &so, const QString &S, Ablaufdefinition &a)
{
    p.nurBekannte(so, S, {"zweck", "turnierform", "startgruppen", "plaetze", "wiederholen", "berechtigt", "baustein", "durch", "status", "kommentar", "fundstellen"});
    Stichrundenregel r;
    if (so.contains(QLatin1String("zweck")))
        r.zweck = p.auswahl(so, S, "zweck", {"platzEins", "meisterschaft", "qualifikation", "relegation", "siegerDisqualifiziert", "schnitt"});
    r.turnierformen = p.texte(so, S, "turnierform", false);
    r.startgruppen = p.texte(so, S, "startgruppen", false);
    if (so.contains(QLatin1String("plaetze"))) {
        const QString PL = S + QStringLiteral(".plaetze");
        const QJsonObject pl = p.objekt(so, S, "plaetze");
        p.nurBekannte(pl, PL, {"von", "bis"});
        r.platzVon = p.zahl(pl, PL, "von", 1);
        r.platzBis = p.zahl(pl, PL, "bis", 1);
    }
    if (r.zweck.empty() && !so.contains(QLatin1String("plaetze")))
        p.fehl(S, QStringLiteral("„zweck“ oder „plaetze“ erwartet"));
    r.wiederholen = so.contains(QLatin1String("wiederholen")) && p.janein(so, S, "wiederholen");
    if (r.wiederholen && r.zweck != "platzEins")
        p.fehl(S + QStringLiteral(".wiederholen"), QStringLiteral("nur beim Zweck „platzEins“"));
    const QJsonArray be = p.liste(so, S, "berechtigt", false);
    for (int k = 0; k < be.size(); ++k)
        if (be[k].isDouble() && be[k].toInt() >= 1)
            r.berechtigt.push_back(be[k].toInt());
        else
            p.fehl(S + QStringLiteral(".berechtigt[%1]").arg(k), QStringLiteral("Zahl ab 1 erwartet"));
    if (r.zweck == "relegation" && r.berechtigt.size() != 1)
        p.fehl(S + QStringLiteral(".berechtigt"), QStringLiteral("bei „relegation“ genau eine Zahl erwartet"));
    r.fundstellen = fundstellenListe(p, so, S);
    r.baustein.offen = statusOffen(p, so, S);
    r.baustein.kennung = p.text(so, S, "baustein", !r.baustein.offen);
    r.baustein.durch = p.text(so, S, "durch", false);
    r.kommentar = p.text(so, S, "kommentar", false);
    a.stichrunde.push_back(std::move(r));
}

void lesePlatzziffern(Pruefer &p, const QJsonObject &o, const QString &A, Ablaufdefinition &a)
{
    const QString PZ = A + QStringLiteral(".platzziffern");
    const QJsonObject pz = p.objekt(o, A, "platzziffern");
    p.nurBekannte(pz, PZ, {"turnierformen", "nichtAngetreten", "abbruch", "dq", "kommentar"});
    a.platzziffern.vorhanden = true;
    a.platzziffern.turnierformen = p.texte(pz, PZ, "turnierformen", false);
    if (pz.contains(QLatin1String("nichtAngetreten"))) {
        const QString N = PZ + QStringLiteral(".nichtAngetreten");
        const QJsonObject na = p.objekt(pz, PZ, "nichtAngetreten");
        p.nurBekannte(na, N, {"zuschlag", "kommentar"});
        a.platzziffern.nichtAngetretenZuschlag = p.zahl(na, N, "zuschlag", 0);
    }
    if (pz.contains(QLatin1String("abbruch")))
        a.platzziffern.abbruch = p.auswahl(pz, PZ, "abbruch", {"letzterDerRunde"});
    if (pz.contains(QLatin1String("dq")))
        a.platzziffern.dq = p.auswahl(pz, PZ, "dq", {"letzterDesTurniers", "letzterDerRunde"});
}

void leseRangliste(Pruefer &p, const QJsonObject &o, const QString &A, Ablaufdefinition &a)
{
    const QString R = A + QStringLiteral(".rangliste");
    const QJsonObject r = p.objekt(o, A, "rangliste");
    p.nurBekannte(r, R, {"turniere", "gleichstand", "vorrundenwertung", "nichtAngetretenAbstieg", "kommentar", "fundstellen"});
    Ranglistenregel &l = a.rangliste;
    l.vorhanden = true;
    const QJsonObject tu = p.objekt(r, R, "turniere");
    p.nurBekannte(tu, R + QStringLiteral(".turniere"), {"von", "bis"});
    l.turniereVon = p.zahl(tu, R + QStringLiteral(".turniere"), "von", 1);
    l.turniereBis = p.zahl(tu, R + QStringLiteral(".turniere"), "bis", 1);
    if (l.turniereBis < l.turniereVon)
        p.fehl(R + QStringLiteral(".turniere"), QStringLiteral("„bis“ liegt vor „von“"));
    l.gleichstand = p.auswahl(r, R, "gleichstand", {"skating"});
    l.vorrundenwertung = p.auswahl(r, R, "vorrundenwertung", {"kreuzvorgabe"});
    if (r.contains(QLatin1String("nichtAngetretenAbstieg"))) {
        const QString N = R + QStringLiteral(".nichtAngetretenAbstieg");
        const QJsonObject na = p.objekt(r, R, "nichtAngetretenAbstieg");
        p.nurBekannte(na, N, {"ab", "fundstelle"});
        l.abstiegAbNichtAntritten = p.zahl(na, N, "ab", 1);
        l.abstiegFundstelle = p.text(na, N, "fundstelle");
    }
    l.fundstellen = fundstellenListe(p, r, R);
    if (!a.platzziffern.vorhanden)
        p.fehl(R, QStringLiteral("eine Rangliste braucht „platzziffern“"));
}

Ablaufdefinition leseAblauf(Pruefer &p, const QJsonObject &o, const QString &A, const std::string &name)
{
    Ablaufdefinition a;
    a.name = name;
    static const std::set<QString> bekannt = {"fuehrung", "start", "planung", "wertungswahl", "phasen", "stichrunde", "platzziffern", "rangliste",
                                              "pflichtschritte", "pausen", "status", "kommentar", "fundstellen"};
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (bekannt.count(it.key()))
            continue;
        // Weitere Felder nur als offener Punkt (z. B. "begegnungen", Entwurf 3.3).
        std::string k;
        if (leseOffenenWert(p, it.value(), Pruefer::unter(A, it.key()), &k))
            a.offenePunkte.push_back({it.key().toStdString(), k});
        else
            p.unbekannt(Pruefer::unter(A, it.key()), QString());
    }
    a.offen = statusOffen(p, o, A);
    a.kommentar = p.text(o, A, "kommentar", false);
    a.fundstellen = fundstellenListe(p, o, A);
    if (o.contains(QLatin1String("fuehrung")))
        a.einzelfuehrung = p.auswahl(o, A, "fuehrung", {"einzel"}) == "einzel";
    a.planung = leseBezugFeld(p, o, A, "planung");
    a.wertungswahl = leseBezugFeld(p, o, A, "wertungswahl");
    a.start = leseUebergaenge(p, o, A, "start", false);
    const QJsonArray ph = p.liste(o, A, "phasen");
    if (o.value(QLatin1String("phasen")).isArray() && ph.isEmpty())
        p.fehl(A + QStringLiteral(".phasen"), QStringLiteral("mindestens eine Phase erwartet"));
    for (int i = 0; i < ph.size(); ++i) {
        const QString P = QStringLiteral("%1.phasen[%2]").arg(A).arg(i);
        if (!ph[i].isObject()) {
            p.fehl(P, QStringLiteral("Objekt erwartet"));
            continue;
        }
        a.phasen.push_back(lesePhase(p, ph[i].toObject(), P));
    }
    if (a.planung && a.planung->kennung == "rundentabelle@1")
        leseRundentabelle(p, o.value(QLatin1String("planung")).toObject(), A, a);
    const QJsonArray st = p.liste(o, A, "stichrunde", false);
    for (int i = 0; i < st.size(); ++i) {
        const QString S = QStringLiteral("%1.stichrunde[%2]").arg(A).arg(i);
        if (!st[i].isObject()) {
            p.fehl(S, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject so = st[i].toObject();
        leseStichrundenregel(p, so, S, a);
    }
    if (o.contains(QLatin1String("platzziffern"))) {
        lesePlatzziffern(p, o, A, a);
    }
    if (o.contains(QLatin1String("rangliste"))) {
        leseRangliste(p, o, A, a);
    }
    const QJsonArray ps = p.liste(o, A, "pflichtschritte", false);
    for (int i = 0; i < ps.size(); ++i) {
        const QString S = QStringLiteral("%1.pflichtschritte[%2]").arg(A).arg(i);
        const QJsonObject so = ps[i].toObject();
        if (!ps[i].isObject()) {
            p.fehl(S, QStringLiteral("Objekt erwartet"));
            continue;
        }
        p.nurBekannte(so, S, {"id", "vor", "fehlen", "kommentar"});
        a.pflichtschritte.push_back({p.text(so, S, "id"), p.text(so, S, "vor"),
                                     p.auswahl(so, S, "fehlen", {"disqualifikation", "hinweis"}), p.text(so, S, "kommentar", false)});
    }
    if (o.contains(QLatin1String("pausen"))) {
        const QString PA = A + QStringLiteral(".pausen");
        const QJsonObject pa = p.objekt(o, A, "pausen");
        p.nurBekannte(pa, PA, {"zwischenRundenMinuten", "nachStellprobeMinuten", "kommentar"});
        a.pauseMinuten = p.zahl(pa, PA, "zwischenRundenMinuten", 0, -1, false);
        a.pauseNachPflichtschritt = p.zahl(pa, PA, "nachStellprobeMinuten", 0, -1, false);
    }
    return a;
}

void leseErfassung(Pruefer &p, const QJsonObject &o, const QString &W, Wertungsschema &w)
{
    const QString E = W + QStringLiteral(".erfassung");
    const QJsonValue ev = o.value(QLatin1String("erfassung"));
    if (!o.contains(QLatin1String("erfassung"))) {
        p.da(o, W, "erfassung");
    } else if (leseOffenenWert(p, ev, E)) {
        w.erfassungOffen = true;
    } else if (ev.isString()) {
        w.erfassung = p.auswahl(o, W, "erfassung", kErfassung);
    } else if (ev.isObject()) {
        const QJsonObject eo = ev.toObject();
        p.nurBekannte(eo, E, {"art", "werteJeWr", "werteInHalben", "gleicheErlaubt", "kommentar"});
        w.erfassung = p.auswahl(eo, E, "art", kErfassung);
        w.werteJeWr = p.zahl(eo, E, "werteJeWr", 1, 1, false);
        w.werteInHalben = p.zahlen(eo, E, "werteInHalben", false);
        w.gleicheErlaubt = p.janein(eo, E, "gleicheErlaubt", false, false);
        if (!w.werteInHalben.empty() && w.erfassung != "ziffern")
            p.fehl(E + QStringLiteral(".werteInHalben"), QStringLiteral("nur bei art „ziffern“"));
    } else {
        p.fehl(E, QStringLiteral("Text, Objekt oder offener Wert erwartet"));
    }
}

void leseWrGruppen(Pruefer &p, const QJsonObject &o, const QString &W, Wertungsschema &w)
{
    const QString G = W + QStringLiteral(".wrGruppen");
    const QJsonObject go = p.objekt(o, W, "wrGruppen");
    p.nurBekannte(go, G, {"namen", "gebiete", "gleichGross", "losung", "status", "kommentar"});
    WrGruppen g;
    g.offen = statusOffen(p, go, G);
    g.namen = p.texte(go, G, "namen", !g.offen);
    const QJsonArray ga = p.liste(go, G, "gebiete", false);
    for (int i = 0; i < ga.size(); ++i) {
        std::vector<std::string> l;
        const QJsonArray x = ga[i].toArray();
        if (!ga[i].isArray())
            p.fehl(QStringLiteral("%1.gebiete[%2]").arg(G).arg(i), QStringLiteral("Liste erwartet"));
        for (int k = 0; k < x.size(); ++k) {
            if (!x[k].isString())
                p.fehl(QStringLiteral("%1.gebiete[%2][%3]").arg(G).arg(i).arg(k), QStringLiteral("Text erwartet"));
            else
                l.push_back(x[k].toString().toStdString());
        }
        g.gebiete.push_back(std::move(l));
    }
    g.gleichGross = p.janein(go, G, "gleichGross", false, false);
    if (go.contains(QLatin1String("losung")))
        g.losung = p.auswahl(go, G, "losung", {"jeRunde", "einmal"});
    w.wrGruppen = std::move(g);
}

void leseSchemaAjs(Pruefer &p, const QJsonObject &o, const QString &W, Wertungsschema &w)
{
    const QString J = W + QStringLiteral(".ajs");
    const QJsonObject jo = p.objekt(o, W, "ajs");
    w.ajs.vorhanden = true;
    if (jo.contains(QLatin1String("regeln"))) { // eigener, vollständiger Block (WDSF-Formation)
        p.nurBekannte(jo, J, {"regeln", "kommentar"});
        leseAjs(p, p.objekt(jo, J, "regeln"), J + QStringLiteral(".regeln"), w.ajs.regeln);
        if (!w.ajs.regeln.immerZweiWerte)
            p.fehl(J + QStringLiteral(".regeln.immerZweiWerte"), QStringLiteral("ein eigener Block ist nur mit „true“ umgesetzt"));
        return;
    }
    p.nurBekannte(jo, J, {"komponenten", "gruppen", "wertungsrichter", "toleranz", "rundung", "kommentar"});
    const QJsonArray ka = p.liste(jo, J, "komponenten");
    for (int i = 0; i < ka.size(); ++i) {
        const QString K = QStringLiteral("%1.komponenten[%2]").arg(J).arg(i);
        const QJsonObject k = ka[i].toObject();
        if (!ka[i].isObject()) {
            p.fehl(K, QStringLiteral("Objekt erwartet"));
            continue;
        }
        p.nurBekannte(k, K, {"kuerzel", "gewicht", "kommentar"});
        w.ajs.komponenten.push_back({p.text(k, K, "kuerzel"), p.zahl(k, K, "gewicht", 1, 1000)});
    }
    w.ajs.gruppen = p.texte(jo, J, "gruppen");
    w.ajs.wertungsrichter = p.zahlen(jo, J, "wertungsrichter");
    if (jo.contains(QLatin1String("toleranz"))) {
        if (leseOffenenWert(p, jo.value(QLatin1String("toleranz")), J + QStringLiteral(".toleranz")))
            w.ajs.toleranzOffen = true;
        else
            w.ajs.toleranz = p.zahl(jo, J, "toleranz", 1);
    }
    if (jo.contains(QLatin1String("rundung"))) {
        if (leseOffenenWert(p, jo.value(QLatin1String("rundung")), J + QStringLiteral(".rundung")))
            w.ajs.rundungOffen = true;
        else
            p.fehl(J + QStringLiteral(".rundung"), QStringLiteral("nur als offener Wert; umgesetzt ist die Rundung des AJS-Bausteins"));
    }
}

Wertungsschema leseWertung(Pruefer &p, const QJsonObject &o, const QString &W, const std::string &name)
{
    p.nurBekannte(o, W, {"erfassung", "einheit", "jeBegegnung", "auswertung", "aggregation", "rang", "bekanntgabe", "sonderfaelle",
                         "wrGruppen", "gebiete", "kriterien", "gleichstand", "ajs", "status", "kommentar", "fundstellen"});
    Wertungsschema w;
    w.name = name;
    w.offen = statusOffen(p, o, W);
    w.kommentar = p.text(o, W, "kommentar", false);
    w.fundstellen = fundstellenListe(p, o, W);
    leseErfassung(p, o, W, w);
    w.einheit = p.auswahl(o, W, "einheit", {"tanz", "vortrag"});
    w.jeBegegnung = p.janein(o, W, "jeBegegnung", false, false);
    w.auswertung = leseBezugFeld(p, o, W, "auswertung", true);
    if (o.contains(QLatin1String("aggregation"))) {
        const QString AG = W + QStringLiteral(".aggregation");
        const QJsonObject ag = p.objekt(o, W, "aggregation");
        p.nurBekannte(ag, AG, {"ueber", "art", "kommentar"});
        w.aggregationUeber = p.auswahl(ag, AG, "ueber", {"teilstarter"});
        w.aggregationArt = p.auswahl(ag, AG, "art", {"summe"});
    }
    if (o.contains(QLatin1String("rang")))
        w.rang = p.auswahl(o, W, "rang", {"hoeherBesser", "niedrigerBesser"});
    if (o.contains(QLatin1String("bekanntgabe")))
        w.bekanntgabe = p.auswahl(o, W, "bekanntgabe", kBekanntgabe);
    w.sonderfaelle = p.texte(o, W, "sonderfaelle", false);
    for (const auto &s : w.sonderfaelle)
        if (s != "lift" && s != "ausfall")
            p.fehl(W + QStringLiteral(".sonderfaelle"), QStringLiteral("unbekannter Sonderfall „%1“ (erlaubt: lift, ausfall)").arg(QString::fromStdString(s)));
    if (o.contains(QLatin1String("wrGruppen"))) {
        leseWrGruppen(p, o, W, w);
    }
    w.gebiete = p.texte(o, W, "gebiete", false);
    if (!w.gebiete.empty() && w.wrGruppen)
        p.fehl(W + QStringLiteral(".gebiete"), QStringLiteral("mit wrGruppen stehen die Gebiete je Gruppe dort"));
    const QJsonArray kr = p.liste(o, W, "kriterien", false);
    for (int i = 0; i < kr.size(); ++i) {
        const QString K = QStringLiteral("%1.kriterien[%2]").arg(W).arg(i);
        const QJsonObject k = kr[i].toObject();
        p.nurBekannte(k, K, {"name", "hoechstwert", "kommentar"});
        w.kriterien.push_back({p.text(k, K, "name"), p.zahl(k, K, "hoechstwert", 1)});
    }
    if (!w.kriterien.empty() && w.erfassung != "plaetze")
        p.fehl(W + QStringLiteral(".kriterien"), QStringLiteral("nur bei Erfassung „plaetze“"));
    const QJsonArray gl = p.liste(o, W, "gleichstand", false);
    for (int i = 0; i < gl.size(); ++i)
        if (auto b = leseBezug(p, gl[i], QStringLiteral("%1.gleichstand[%2]").arg(W).arg(i)))
            w.gleichstand.push_back(std::move(*b));
    if (o.contains(QLatin1String("ajs"))) {
        leseSchemaAjs(p, o, W, w);
    }
    return w;
}

// Verweise auf Ligen und Turnierformen müssen in derselben Art stehen.
void pruefeVerweise(Pruefer &p, const QJsonObject &j, const std::vector<std::string> &namen, const QString &pfad, const char *liste, const char *schluessel)
{
    const QJsonArray l = j.value(QLatin1String(liste)).toArray();
    for (const std::string &n : namen)
        if (std::none_of(l.begin(), l.end(), [&](const QJsonValue &x) {
                return (schluessel ? x.toObject().value(QLatin1String(schluessel)) : x).toString().toStdString() == n;
            }))
            p.fehl(pfad, QStringLiteral("„%1“ steht nicht unter %2 dieser Wettbewerbsart").arg(QString::fromStdString(n), QLatin1String(liste)));
}

void leseTeilnehmer(Pruefer &p, const QJsonObject &j, const QString &W, Artablauf &a)
{
    const QString T = W + QStringLiteral(".teilnehmer");
    const QJsonObject t = p.objekt(j, W, "teilnehmer");
    p.nurBekannte(t, T, {"art", "einheit", "startendMin", "startendMax", "ersatzMax", "staatsangehoerigkeit", "gleichgeschlechtlich", "nurEinTeam", "kommentar"});
    a.teilnehmer.art = p.auswahl(t, T, "art", {"paar", "einzel", "duo", "gruppe", "mannschaft"});
    if (t.contains(QLatin1String("einheit")))
        a.teilnehmer.einheit = p.auswahl(t, T, "einheit", {"paar", "person"});
    a.teilnehmer.startendMin = p.zahl(t, T, "startendMin", 1, 0, false);
    a.teilnehmer.startendMax = p.zahl(t, T, "startendMax", 1, 0, false);
    a.teilnehmer.nurEinTeam = p.text(t, T, "nurEinTeam", false);
    a.teilnehmer.ersatzMax = p.zahl(t, T, "ersatzMax", 0, 0, false);
    if (a.teilnehmer.startendMax > 0 && a.teilnehmer.startendMax < a.teilnehmer.startendMin)
        p.fehl(T + QStringLiteral(".startendMax"), QStringLiteral("kleiner als startendMin"));
    if (t.contains(QLatin1String("staatsangehoerigkeit"))) { // TSO 2027 G I 11.12, G II 61.12; WDSF F.1.2
        const QString S = T + QStringLiteral(".staatsangehoerigkeit");
        const QJsonObject o = p.objekt(t, T, "staatsangehoerigkeit");
        p.nurBekannte(o, S, {"nation", "mindestanteilProzent", "mindestanzahl", "startklassen", "turnierformen", "fundstelle", "kommentar"});
        Staatsangehoerigkeitsregel &r = a.teilnehmer.staatsangehoerigkeit;
        r.mindestanzahl = p.zahl(o, S, "mindestanzahl", 1, 0, false);
        const bool anteil = r.mindestanzahl == 0; // eins von beiden ist Pflicht
        r.nation = p.text(o, S, "nation", anteil);
        r.mindestanteilProzent = p.zahl(o, S, "mindestanteilProzent", 1, 0, anteil);
        if (r.mindestanteilProzent > 100)
            p.fehl(S + QStringLiteral(".mindestanteilProzent"), QStringLiteral("größer als 100"));
        r.startklassen = p.texte(o, S, "startklassen", anteil);
        r.turnierformen = p.texte(o, S, "turnierformen", false);
        r.fundstelle = p.text(o, S, "fundstelle");
        pruefeVerweise(p, j, r.startklassen, S + QStringLiteral(".startklassen"), "startklassen", nullptr);
        pruefeVerweise(p, j, r.turnierformen, S + QStringLiteral(".turnierformen"), "turnierformen", "kuerzel");
    }
    if (t.contains(QLatin1String("gleichgeschlechtlich"))) { // TSO 2027 G I 2.1
        const QString S = T + QStringLiteral(".gleichgeschlechtlich");
        const QJsonObject o = p.objekt(t, T, "gleichgeschlechtlich");
        p.nurBekannte(o, S, {"hoechstanteilProzent", "startklassen", "fundstelle", "kommentar"});
        Paarzusammensetzung &r = a.teilnehmer.gleichgeschlechtlich;
        r.hoechstanteilProzent = p.zahl(o, S, "hoechstanteilProzent", 0);
        r.startklassen = p.texte(o, S, "startklassen");
        r.fundstelle = p.text(o, S, "fundstelle");
        pruefeVerweise(p, j, r.startklassen, S + QStringLiteral(".startklassen"), "startklassen", nullptr);
    }
}

void leseArtablauf(Pruefer &p, const QJsonObject &j, const QString &W, Artablauf &a)
{
    leseTeilnehmer(p, j, W, a);
    if (j.contains(QLatin1String("trickbegrenzung"))) { // TSO G I 8.3, 8.3.1
        const QString S = W + QStringLiteral(".trickbegrenzung");
        const QJsonObject o = p.objekt(j, W, "trickbegrenzung");
        p.nurBekannte(o, S, {"startklassen", "fundstelle", "kommentar"});
        a.trickbegrenzung.startklassen = p.texte(o, S, "startklassen");
        a.trickbegrenzung.fundstelle = p.text(o, S, "fundstelle");
        pruefeVerweise(p, j, a.trickbegrenzung.startklassen, S + QStringLiteral(".startklassen"), "startklassen", nullptr);
    }
    if (j.contains(QLatin1String("bezeichnungen"))) {
        const QString B = W + QStringLiteral(".bezeichnungen");
        const QJsonObject b = p.objekt(j, W, "bezeichnungen");
        p.nurBekannte(b, B, {"starter", "starterMehrzahl", "starterEnglisch", "starterMehrzahlEnglisch", "kommentar"});
        a.bezeichnungStarter = p.text(b, B, "starter");
        a.bezeichnungStarterMehrzahl = p.text(b, B, "starterMehrzahl");
        a.bezeichnungStarterEnglisch = p.text(b, B, "starterEnglisch", false);
        a.bezeichnungStarterMehrzahlEnglisch = p.text(b, B, "starterMehrzahlEnglisch", false);
    }
    a.partner = p.text(j, W, "partner", false);
    a.ablauf = p.text(j, W, "ablauf", false);
    const QJsonObject jf = p.objekt(j, W, "ablaufJeForm", false);
    for (auto it = jf.begin(); it != jf.end(); ++it) {
        if (!it.value().isString())
            p.fehl(Pruefer::unter(W + QStringLiteral(".ablaufJeForm"), it.key()), QStringLiteral("Text erwartet"));
        else
            a.ablaufJeForm.emplace_back(it.key().toStdString(), it.value().toString().toStdString());
    }
    const QJsonArray jg = p.liste(j, W, "ablaufJeStartgruppe", false);
    for (int i = 0; i < jg.size(); ++i) {
        const QString G = W + QStringLiteral(".ablaufJeStartgruppe[%1]").arg(i);
        if (!jg[i].isObject()) {
            p.fehl(G, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject o = jg[i].toObject();
        p.nurBekannte(o, G, {"startgruppe", "turnierformen", "ablauf", "kommentar", "fundstellen"});
        Gruppenablauf g;
        g.startgruppe = p.text(o, G, "startgruppe");
        g.turnierformen = p.texte(o, G, "turnierformen");
        if (o.value(QLatin1String("turnierformen")).isArray() && g.turnierformen.empty())
            p.fehl(G + QStringLiteral(".turnierformen"), QStringLiteral("mindestens ein Kürzel erwartet"));
        g.ablauf = p.text(o, G, "ablauf");
        fundstellenListe(p, o, G);
        a.ablaufJeStartgruppe.push_back(std::move(g));
    }
    if (!j.contains(QLatin1String("ablauf")) && !j.contains(QLatin1String("ablaufJeForm")))
        p.fehl(W + QStringLiteral(".ablauf"), QStringLiteral("fehlt (Pflichtfeld in Schema 2: „ablauf“ oder „ablaufJeForm“)"));
    if (j.contains(QLatin1String("wertungsrichter"))) {
        const QString R = W + QStringLiteral(".wertungsrichter");
        const QJsonObject r = p.objekt(j, W, "wertungsrichter");
        p.nurBekannte(r, R, {"gerade", "kommentar"});
        a.wrGerade = p.janein(r, R, "gerade");
    }
    if (j.contains(QLatin1String("esv"))) {
        const QString E = W + QStringLiteral(".esv");
        const QJsonObject e = p.objekt(j, W, "esv");
        p.nurBekannte(e, E, {"wettbewerbsart", "wertungstyp", "stichrunde", "kommentar"});
        a.esv.wettbewerbsart = p.text(e, E, "wettbewerbsart");
        const QJsonObject wt = p.objekt(e, E, "wertungstyp", false);
        p.nurBekannte(wt, E + QStringLiteral(".wertungstyp"), {"sichtung", "auswahl", "platzierung"});
        for (auto it = wt.begin(); it != wt.end(); ++it)
            a.esv.wertungstyp.emplace_back(it.key().toStdString(), p.text(wt, E + QStringLiteral(".wertungstyp"), it.key().toLatin1().constData()));
        a.esv.stichrunde = p.text(e, E, "stichrunde", false);
    }
    a.offen = statusOffen(p, j, W);
    a.fundstellen = fundstellenListe(p, j, W);
}

Beispielrunde leseBeispielrunde(Pruefer &p, const QJsonObject &ro, const QString &R)
{
    p.nurBekannte(ro, R, {"phase", "wertung", "starter", "wertungen", "toleranz", "entscheidung", "kommentar"});
    Beispielrunde br;
    br.phase = p.text(ro, R, "phase");
    br.wertung = p.text(ro, R, "wertung", false);
    br.starter = p.zahlen(ro, R, "starter", false);
    br.toleranz = p.zahl(ro, R, "toleranz", 1, 0, false);
    br.entscheidung = p.text(ro, R, "entscheidung", false);
    br.kommentar = p.text(ro, R, "kommentar", false);
    const QJsonArray wl = p.liste(ro, R, "wertungen", false);
    for (int t = 0; t < wl.size(); ++t) {
        const QString T = QStringLiteral("%1.wertungen[%2]").arg(R).arg(t);
        std::vector<std::vector<int>> tanz;
        if (!wl[t].isArray()) {
            p.fehl(T, QStringLiteral("Liste (je Starter) erwartet"));
            continue;
        }
        const QJsonArray sl = wl[t].toArray();
        for (int s = 0; s < sl.size(); ++s) {
            const QString S = QStringLiteral("%1[%2]").arg(T).arg(s);
            std::vector<int> zeile;
            if (!sl[s].isArray()) {
                p.fehl(S, QStringLiteral("Liste (je Wertungsrichter) erwartet"));
                continue;
            }
            const QJsonArray zl = sl[s].toArray();
            for (int z = 0; z < zl.size(); ++z) {
                const double v = zl[z].toDouble();
                if (!ganzeZahl(zl[z]))
                    p.fehl(QStringLiteral("%1[%2]").arg(S).arg(z), QStringLiteral("ganze Zahl erwartet"));
                else
                    zeile.push_back(static_cast<int>(v));
            }
            tanz.push_back(std::move(zeile));
        }
        br.wertungen.push_back(std::move(tanz));
    }
    return br;
}

Beispielplatz leseBeispielplatz(Pruefer &p, const QJsonObject &xo, const QString &X)
{
    p.nurBekannte(xo, X, {"startnummer", "platz"});
    Beispielplatz x;
    x.startnummer = p.zahl(xo, X, "startnummer", 1);
    if (!xo.value(QLatin1String("platz")).isDouble())
        p.fehl(X + QStringLiteral(".platz"), xo.contains(QLatin1String("platz")) ? QStringLiteral("Zahl erwartet")
                                                                               : QStringLiteral("fehlt (Pflichtfeld)"));
    else
        x.platz = xo.value(QLatin1String("platz")).toDouble();
    return x;
}

void leseBeispiele(Pruefer &p, const QJsonObject &o, Ablaufdaten &d)
{
    const QJsonArray bl = p.liste(o, QString(), "beispiele", false);
    for (int i = 0; i < bl.size(); ++i) {
        const QString B = QStringLiteral("beispiele[%1]").arg(i);
        if (!bl[i].isObject()) {
            p.fehl(B, QStringLiteral("Objekt erwartet"));
            continue;
        }
        const QJsonObject bo = bl[i].toObject();
        p.nurBekannte(bo, B, {"name", "ablauf", "wettbewerbsart", "turnierform", "startgruppe", "starter", "wertungsrichter", "runden", "erwartet",
                              "kommentar"});
        Beispielrechnung b;
        b.name = p.text(bo, B, "name");
        if (bo.value(QLatin1String("name")).isString() && b.name.empty())
            p.fehl(B + QStringLiteral(".name"), QStringLiteral("darf nicht leer sein"));
        b.ablauf = p.text(bo, B, "ablauf");
        b.wettbewerbsart = p.text(bo, B, "wettbewerbsart", false);
        b.turnierform = p.text(bo, B, "turnierform", false);
        b.startgruppe = p.text(bo, B, "startgruppe", false);
        b.starter = p.zahlen(bo, B, "starter");
        b.wertungsrichter = p.zahl(bo, B, "wertungsrichter", 1);
        b.kommentar = p.text(bo, B, "kommentar", false);
        const QJsonArray rl = p.liste(bo, B, "runden");
        for (int k = 0; k < rl.size(); ++k) {
            const QString R = QStringLiteral("%1.runden[%2]").arg(B).arg(k);
            if (!rl[k].isObject()) {
                p.fehl(R, QStringLiteral("Objekt erwartet"));
                continue;
            }
            const QJsonObject ro = rl[k].toObject();
            b.runden.push_back(leseBeispielrunde(p, ro, R));
        }
        const QString E = B + QStringLiteral(".erwartet");
        const QJsonObject eo = p.objekt(bo, B, "erwartet");
        p.nurBekannte(eo, E, {"folge", "plaetze", "kommentar"});
        b.erwarteteFolge = p.texte(eo, E, "folge", false);
        const QJsonArray pl = p.liste(eo, E, "plaetze", false);
        for (int k = 0; k < pl.size(); ++k) {
            const QString X = QStringLiteral("%1.plaetze[%2]").arg(E).arg(k);
            if (!pl[k].isObject()) {
                p.fehl(X, QStringLiteral("Objekt erwartet"));
                continue;
            }
            const QJsonObject xo = pl[k].toObject();
            b.erwartetePlaetze.push_back(leseBeispielplatz(p, xo, X));
        }
        d.beispiele.push_back(std::move(b));
    }
}

void leseAblaufdaten(Pruefer &p, const QJsonObject &o, Ablaufdaten &d)
{
    const QJsonObject bs = p.objekt(o, QString(), "bausteine");
    p.nurBekannte(bs, QStringLiteral("bausteine"), {"erfordert", "kommentar"});
    d.erfordert = p.texte(bs, QStringLiteral("bausteine"), "erfordert");
    const QJsonObject wl = p.objekt(o, QString(), "wertungen");
    for (auto it = wl.begin(); it != wl.end(); ++it) {
        const QString W = Pruefer::unter(QStringLiteral("wertungen"), it.key());
        if (!it.value().isObject())
            p.fehl(W, QStringLiteral("Objekt erwartet"));
        else
            d.wertungen.push_back(leseWertung(p, it.value().toObject(), W, it.key().toStdString()));
    }
    const QJsonObject al = p.objekt(o, QString(), "ablaeufe");
    if (o.value(QLatin1String("ablaeufe")).isObject() && al.isEmpty())
        p.fehl(QStringLiteral("ablaeufe"), QStringLiteral("mindestens ein Ablauf erwartet"));
    static const QRegularExpression name(QStringLiteral("^[a-z0-9][a-z0-9-]*$"));
    for (auto it = al.begin(); it != al.end(); ++it) {
        const QString A = Pruefer::unter(QStringLiteral("ablaeufe"), it.key());
        if (!name.match(it.key()).hasMatch())
            p.fehl(A, QStringLiteral("Name aus Kleinbuchstaben, Ziffern und Bindestrich erwartet"));
        if (!it.value().isObject())
            p.fehl(A, QStringLiteral("Objekt erwartet"));
        else
            d.ablaeufe.push_back(leseAblauf(p, it.value().toObject(), A, it.key().toStdString()));
    }
    leseBeispiele(p, o, d);
}

} // namespace

QString kompakterWert(const QJsonValue &v)
{
    const QByteArray a = QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(a.mid(1, a.size() - 2));
}

bool leseAjsRegeln(const QJsonObject &o, AjsRegeln &a, QStringList *fehler, const QString &pfad, QStringList *warnungen)
{
    Pruefer p;
    AjsRegeln n;
    leseAjs(p, o, pfad, n);
    if (warnungen)
        *warnungen << p.warnungen;
    if (!p.fehler.isEmpty()) {
        if (fehler)
            *fehler << p.fehler;
        return false;
    }
    a = std::move(n);
    return true;
}

static QJsonObject ajsMitSkatingJson(const AjsRegeln &a);
static QJsonObject notensummeJson(const AjsRegeln &a);
static QJsonObject stufenwertungJson(const AjsRegeln &a);

QJsonObject ajsRegelnJson(const AjsRegeln &a)
{
    if (ajsMitSkating(a))
        return ajsMitSkatingJson(a);
    if (ajsNotensumme(a))
        return notensummeJson(a);
    if (ajsBuchstaben(a) || ajsEinstufung(a))
        return stufenwertungJson(a);
    auto texte = [](const std::vector<std::string> &l) {
        QJsonArray r;
        for (const auto &s : l)
            r.append(QString::fromStdString(s));
        return r;
    };
    auto zahlen = [](const std::vector<int> &l) {
        QJsonArray r;
        for (int x : l)
            r.append(x);
        return r;
    };
    QJsonArray komp;
    for (const auto &k : a.komponenten)
        komp.append(QJsonObject{{"kuerzel", QString::fromStdString(k.kuerzel)},
                                {"name", QString::fromStdString(k.name)},
                                {"gewicht", k.gewicht},
                                {"gruppe", k.gruppe},
                                {"wert", k.wert}});
    QJsonArray geltung;
    for (const auto &g : a.geltung) {
        QJsonObject x{{"formen", texte(g.formen)}, {"runden", texte(g.runden)}};
        if (!g.toleranz.empty()) {
            QJsonObject to;
            for (const auto &[typ, h] : g.toleranz)
                to[QString::fromStdString(typ)] = h;
            x["toleranz"] = to;
        }
        if (!g.festlegung.empty())
            x["festlegung"] = QString::fromStdString(g.festlegung);
        if (g.ermessen)
            x["ermessen"] = true;
        if (!g.kommentar.empty())
            x["kommentar"] = QString::fromStdString(g.kommentar);
        geltung.append(x);
    }
    QJsonObject o{{"fassung", QString::fromStdString(a.fassung)},
                  {"verfahren", QString::fromStdString(a.verfahren)},
                  {"komponenten", komp},
                  {"gruppen", texte(a.gruppen)},
                  {"werte", QJsonObject{{"min", a.wertMin}, {"max", a.wertMax}, {"schritt", a.schritt}}},
                  {"toleranzen", zahlen(a.toleranzen)},
                  {"toleranzVorgabe", a.toleranzVorgabe},
                  {"fenster", QJsonObject{{"grenzenEinschliessen", a.grenzenEinschliessen},
                                          {"rueckfall", QString::fromStdString(a.rueckfall)}}},
                  {"rundung", QJsonObject{{"nachkommastellen", a.nachkommastellen},
                                          {"art", QString::fromStdString(a.rundung)},
                                          {"stelle", QStringLiteral("komponente")}}},
                  {"gleichstand", QString::fromStdString(a.gleichstand)},
                  {"abzug", QString::fromStdString(a.abzug)},
                  {"fehlendeWertung", QString::fromStdString(a.fehlendeWertung)},
                  {"wertungsrichter", zahlen(a.wertungsrichter)},
                  {"gruppenGleichGross", a.gruppenGleichGross},
                  {"werteJeWr", QJsonObject{{"gruppe", a.werteJeWrGruppe}, {"solo", a.werteJeWrSolo}}},
                  {"geltung", geltung},
                  {"startgruppen", texte(a.startgruppen)},
                  {"finaleTanzfolge", texte(a.finaleTanzfolge)}};
    if (!a.quelle.empty())
        o["quelle"] = QString::fromStdString(a.quelle);
    if (!a.wettbewerbsarten.empty())
        o["wettbewerbsarten"] = texte(a.wettbewerbsarten);
    if (a.immerZweiWerte)
        o["immerZweiWerte"] = true;
    return o;
}

static QJsonObject notensummeJson(const AjsRegeln &a)
{
    QJsonArray komp;
    for (const auto &k : a.komponenten)
        komp.append(QJsonObject{{"kuerzel", QString::fromStdString(k.kuerzel)}, {"name", QString::fromStdString(k.name)}});
    QJsonObject o{{"fassung", QString::fromStdString(a.fassung)},
                  {"verfahren", QString::fromStdString(a.verfahren)},
                  {"komponenten", komp},
                  {"werte", QJsonObject{{"min", a.wertMin}, {"max", a.wertMax}, {"schritt", a.schritt}}}};
    if (!a.quelle.empty())
        o["quelle"] = QString::fromStdString(a.quelle);
    return o;
}

static QJsonObject stufenwertungJson(const AjsRegeln &a)
{
    QJsonArray komp;
    for (const auto &k : a.komponenten) {
        QJsonObject x{{"kuerzel", QString::fromStdString(k.kuerzel)}, {"name", QString::fromStdString(k.name)}};
        QJsonArray stufen;
        for (const auto &[name, wert] : k.stufen)
            stufen.append(QJsonArray{QString::fromStdString(name), wert});
        if (!stufen.isEmpty())
            x["stufen"] = stufen;
        if (k.hoechstens > 0)
            x["hoechstens"] = k.hoechstens;
        komp.append(x);
    }
    QJsonObject o{{"fassung", QString::fromStdString(a.fassung)}, {"verfahren", QString::fromStdString(a.verfahren)}, {"komponenten", komp}};
    QJsonArray klassen;
    for (const auto &[name, prozent] : a.klassenAbProzent)
        klassen.append(QJsonArray{QString::fromStdString(name), prozent});
    if (!klassen.isEmpty())
        o["klassenAbProzent"] = klassen;
    if (ajsBuchstaben(a) || !klassen.isEmpty()) {
        o["werte"] = QJsonObject{{"min", a.wertMin}, {"max", a.wertMax}, {"schritt", a.schritt}};
        if (a.buchstabenJeWr > 0)
            o["buchstabenJeWr"] = a.buchstabenJeWr;
    }
    if (!a.quelle.empty())
        o["quelle"] = QString::fromStdString(a.quelle);
    return o;
}

static QJsonObject ajsMitSkatingJson(const AjsRegeln &a)
{
    const auto texte = [](const std::vector<std::string> &l) {
        QJsonArray r;
        for (const auto &s : l)
            r.append(QString::fromStdString(s));
        return r;
    };
    QJsonArray komp, geltung;
    for (const auto &k : a.komponenten)
        komp.append(QJsonObject{{"kuerzel", QString::fromStdString(k.kuerzel)}, {"name", QString::fromStdString(k.name)}, {"zusammen", k.zusammen}});
    for (const auto &g : a.geltung) {
        QJsonObject kriterien;
        for (const auto &[typ, n] : g.kriterien)
            kriterien[QString::fromStdString(typ)] = n;
        QJsonObject x{{"formen", texte(g.formen)}, {"kriterien", kriterien}};
        if (g.ermessen)
            x["ermessen"] = true;
        if (!g.kommentar.empty())
            x["kommentar"] = QString::fromStdString(g.kommentar);
        geltung.append(x);
    }
    QJsonObject o{{"fassung", QString::fromStdString(a.fassung)},
                  {"verfahren", QString::fromStdString(a.verfahren)},
                  {"komponenten", komp},
                  {"werte", QJsonObject{{"min", a.wertMin}, {"max", a.wertMax}, {"schritt", a.schritt}}},
                  {"abzug", QString::fromStdString(a.abzug)},
                  {"fehlendeWertung", QString::fromStdString(a.fehlendeWertung)},
                  {"ungeradeWertungsrichter", a.ungeradeWertungsrichter},
                  {"geltung", geltung},
                  {"startgruppen", texte(a.startgruppen)},
                  {"finaleTanzfolge", texte(a.finaleTanzfolge)}};
    if (!a.quelle.empty())
        o["quelle"] = QString::fromStdString(a.quelle);
    if (!a.wettbewerbsarten.empty())
        o["wettbewerbsarten"] = texte(a.wettbewerbsarten);
    return o;
}

namespace {

// Regeln einer Wettbewerbsart: die der Fassung, darüber die Abweichungen der Art
// (Objekte feldweise, Listen und die Blöcke doppelstart/kombiniert im Ganzen,
// null entfernt einen freiwilligen Block).
QJsonObject ueberlagert(QJsonObject basis, const QJsonObject &neu, bool oben)
{
    for (auto it = neu.begin(); it != neu.end(); ++it) {
        const bool block = oben && (it.key() == QLatin1String("doppelstart") || it.key() == QLatin1String("kombiniert"));
        if (it.value().isNull())
            basis.remove(it.key());
        else if (it.value().isObject() && basis.value(it.key()).isObject() && !block)
            basis.insert(it.key(), ueberlagert(basis.value(it.key()).toObject(), it.value().toObject(), false));
        else
            basis.insert(it.key(), it.value());
    }
    return basis;
}

void leseArtregeln(Pruefer &p, const QJsonObject &regeln, const QJsonArray &arten, Regelwerk &n)
{
    for (int i = 0; i < arten.size() && static_cast<std::size_t>(i) < n.wettbewerbsarten.size(); ++i) {
        const QJsonObject j = arten[i].toObject();
        if (!j.contains(QLatin1String("regeln")))
            continue;
        const QString W = QStringLiteral("wettbewerbsarten[%1]").arg(i), R = W + QStringLiteral(".regeln");
        const QJsonObject eigen = p.objekt(j, W, "regeln");
        // Nur Blöcke, die der Kern über das Regelwerk des Turniers liest.
        p.nurBekannte(eigen, R, {"runden", "pausen", "sternchen", "fundstellen", "equality", "doppelstart", "kombiniert", "kommentar"});
        Regelwerk x;
        x.wettbewerbsarten = n.wettbewerbsarten;
        leseRegeln(p, ueberlagert(regeln, eigen, true), x.regeln, R);
        pruefeDoppelstartVerweise(p, x, R);
        pruefeKombiniertVerweise(p, x, R);
        n.wettbewerbsarten[static_cast<std::size_t>(i)].eigeneRegeln = std::make_shared<const Regeldaten>(std::move(x.regeln));
    }
}

} // namespace

QByteArray kanonischesJson(const QByteArray &json, QString *fehler)
{
    QJsonParseError pe;
    const QJsonDocument d = QJsonDocument::fromJson(json, &pe);
    if (d.isNull()) {
        if (fehler)
            *fehler = QStringLiteral("JSON-Fehler in %1: %2").arg(zeileSpalte(json, pe.offset), pe.errorString());
        return {};
    }
    return d.toJson(QJsonDocument::Compact); // QJsonObject hält Schlüssel sortiert
}

namespace {

// Reine Textfelder entfernen (Entscheidung 5): kommentar/hinweis auf jeder
// Ebene, offen/nichtUmgesetzt nur in regeln.
QJsonValue ohneTexte(const QJsonValue &v, bool inRegeln)
{
    if (v.isArray()) {
        QJsonArray a;
        for (const QJsonValue &x : v.toArray())
            a.append(ohneTexte(x, false));
        return a;
    }
    if (!v.isObject())
        return v;
    QJsonObject o;
    const QJsonObject e = v.toObject();
    for (auto it = e.begin(); it != e.end(); ++it) {
        const QString &k = it.key();
        if (k == QLatin1String("kommentar") || k == QLatin1String("hinweis")
            || (inRegeln && (k == QLatin1String("offen") || k == QLatin1String("nichtUmgesetzt"))))
            continue;
        o.insert(k, ohneTexte(it.value(), false));
    }
    return o;
}

} // namespace

QByteArray rechengrundlage(const QByteArray &kanonisch)
{
    const QJsonDocument d = QJsonDocument::fromJson(kanonisch);
    if (!d.isObject())
        return {};
    QJsonObject o = ohneTexte(d.object(), false).toObject();
    if (o.value(QLatin1String("regeln")).isObject())
        o.insert(QStringLiteral("regeln"), ohneTexte(d.object().value(QLatin1String("regeln")), true));
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QString pruefsumme(const QByteArray &kanonisch)
{
    return QString::fromLatin1(QCryptographicHash::hash(kanonisch, QCryptographicHash::Sha256).toHex());
}

static void leseKopfangaben(Pruefer &p, const QJsonObject &o, Regelwerk &n)
{
    n.verband = p.auswahl(o, QString(), "verband", {"DTV", "WDSF", "TAF"});
    n.fassung = p.text(o, QString(), "fassung");
    static const QRegularExpression kennung(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]*$"));
    if (o.value(QLatin1String("fassung")).isString() && !kennung.match(QString::fromStdString(n.fassung)).hasMatch())
        p.fehl(QStringLiteral("fassung"), QStringLiteral("Kennung aus Buchstaben, Ziffern, Punkt, Binde- oder Unterstrich erwartet"));
    n.anzeigename = p.text(o, QString(), "anzeigename");
    n.gueltigAb = p.text(o, QString(), "gueltigAb");
    n.gueltigBis = p.text(o, QString(), "gueltigBis");
    for (const auto &[k, w] : {std::pair{"gueltigAb", n.gueltigAb}, std::pair{"gueltigBis", n.gueltigBis}})
        if (!istDatumOderLeer(w))
            p.fehl(QLatin1String(k), QStringLiteral("Datum JJJJ-MM-TT oder leer erwartet"));
    if (!n.gueltigAb.empty() && !n.gueltigBis.empty() && n.gueltigBis < n.gueltigAb)
        p.fehl(QStringLiteral("gueltigBis"), QStringLiteral("liegt vor gueltigAb"));
    n.quelle = p.text(o, QString(), "quelle");
    n.basiertAuf = p.text(o, QString(), "basiertAuf");
    n.bezeichnung = p.text(o, QString(), "bezeichnung");
    n.stand = p.text(o, QString(), "stand");
    n.revision = p.zahl(o, QString(), "revision", 1, 1, false); // optional, Vorgabe 1 (Entscheidung 4)
}

static void pruefeAblaeufe(Pruefer &p, Regelwerk &n)
{
    // Abläufe prüfen (Graph, Bausteine, Verweise), erst wenn die Felder stimmen.
    // Schema 1: impliziter Ablauf „einzel“ (Entwurf 2.6), gleiche Prüfung.
    const bool schema2 = n.schema == 2;
    if (p.fehler.isEmpty()) {
        if (!schema2)
            n.ablaeufe = impliziteAblaufdaten(n);
        else
            ergaenzeImplizitenAblauf(n); // Arten mit „ablauf“: „implizit“
        for (const Ablaufmeldung &m : pruefeAblaufdaten(n))
            p.fehl(QString::fromStdString(m.pfad), QString::fromStdString(m.text));
    }
    // Beispielrechnungen startbarer Abläufe mit der Engine ausführen (Schritt 5,
    // kern/engine.h): weicht die Rechnung ab, ist die Datei fehlerhaft.
    if (p.fehler.isEmpty() && schema2) {
        n.bildeVarianten(); // Beispiele einer Art rechnen nach ihren eigenen Regeln
        for (const Ablaufmeldung &m : fuehreBeispieleAus(n))
            p.fehl(QString::fromStdString(m.pfad), QString::fromStdString(m.text));
    }
}

bool ladeRegelwerk(const QByteArray &json, Regelwerk &r, QString *fehler, QStringList *warnungen)
{
    QString f;
    const QByteArray kanon = kanonischesJson(json, &f);
    if (kanon.isEmpty()) {
        if (fehler)
            *fehler = f;
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(kanon);
    if (!doc.isObject()) {
        if (fehler)
            *fehler = QStringLiteral("Regeldatei: Objekt auf oberster Ebene erwartet");
        return false;
    }
    const QJsonObject o = doc.object();
    Pruefer p;
    Regelwerk n;
    n.schema = p.zahl(o, QString(), "schema", 1);
    // Schema 1 und 2 (Regel-Engine-Entwurf 4.1); ein älterer Programmstand lehnt 2 ab.
    if (o.contains(QLatin1String("schema")) && n.schema > kRegelwerkSchema)
        p.fehl(QStringLiteral("schema"),
               QStringLiteral("Version %1 wird nicht unterstützt (erwartet 1 bis %2)").arg(n.schema).arg(kRegelwerkSchema));
    const bool schema2 = n.schema == 2;
    p.streng = schema2;
    if (schema2)
        p.nurBekannte(o, QString(), {"schema", "verband", "fassung", "anzeigename", "gueltigAb", "gueltigBis", "quelle", "basiertAuf",
                                     "bezeichnung", "stand", "hinweis", "revision", "regeln", "wettbewerbsarten", "kommentar",
                                     "bausteine", "wertungen", "ablaeufe", "beispiele"});
    else
        p.nurBekannte(o, QString(), {"schema", "verband", "fassung", "anzeigename", "gueltigAb", "gueltigBis", "quelle", "basiertAuf",
                                     "bezeichnung", "stand", "hinweis", "revision", "regeln", "wettbewerbsarten", "kommentar"});
    leseKopfangaben(p, o, n);
    leseRegeln(p, p.objekt(o, QString(), "regeln"), n.regeln);
    const QJsonArray arten = p.liste(o, QString(), "wettbewerbsarten");
    if (o.value(QLatin1String("wettbewerbsarten")).isArray() && arten.isEmpty())
        p.fehl(QStringLiteral("wettbewerbsarten"), QStringLiteral("Regelwerk enthält keine Wettbewerbsarten"));
    leseWettbewerbsarten(p, arten, n, schema2);
    pruefeEqualityVerweise(p, n);
    pruefeTurnierserienVerweise(p, n);
    pruefeDoppelstartVerweise(p, n);
    pruefeKombiniertVerweise(p, n);
    pruefeErrechnetVerweise(p, n);
    if (schema2)
        leseArtregeln(p, p.objekt(o, QString(), "regeln"), arten, n);
    if (schema2)
        leseAblaufdaten(p, o, n.ablaeufe);
    pruefeAblaeufe(p, n);

    if (warnungen)
        *warnungen = p.warnungen;
    if (!p.fehler.isEmpty()) {
        if (fehler)
            *fehler = p.fehler.join(u'\n');
        return false;
    }
    n.inhalt = kanon.toStdString();
    n.pruefsumme = pruefsumme(kanon).toStdString();
    n.pruefsummeRechengrundlage = pruefsumme(rechengrundlage(kanon)).toStdString();
    r = std::move(n);
    return true;
}

QString benutzerRegelwerkOrdner()
{
    const QByteArray env = qgetenv("TANZTURNIER_REGELWERKE");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("regelwerke"));
}

namespace {

void sammleWarnungen(QStringList *ziel, const QString &datei, const QStringList &w)
{
    if (ziel)
        for (const QString &x : w)
            *ziel << QStringLiteral("%1: %2").arg(datei, x);
}

// Zuletzt beim Anmelden gesammelte Warnungen je Herkunft (regelwerkLaderWarnungen).
QStringList &warnungenMitgeliefert()
{
    static QStringList w;
    return w;
}
QStringList &warnungenEigen()
{
    static QStringList w;
    return w;
}

} // namespace

QStringList regelwerkLaderWarnungen()
{
    return warnungenMitgeliefert() + warnungenEigen();
}

int meldeMitgelieferteRegelwerkeAn(QStringList *meldungen, const QString &ordner, QStringList *warnungen)
{
    int n = 0;
    QStringList alle;
    const QDir d(ordner);
    for (const QString &name : d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
        if (name.contains(QStringLiteral("aufstieg")))
            continue; // Aufstiegstabelle hat ein eigenes Format
        QFile f(d.filePath(name));
        Regelwerk r;
        QString fehler;
        QStringList w;
        const bool ok = f.open(QIODevice::ReadOnly) && ladeRegelwerk(f.readAll(), r, &fehler, &w);
        sammleWarnungen(&alle, name, w);
        if (!ok) {
            if (meldungen)
                *meldungen << QStringLiteral("%1 abgelehnt:\n%2").arg(name, fehler);
            continue;
        }
        r.herkunft = Regelherkunft::Mitgeliefert;
        std::string e;
        if (registriereRegelwerk(std::move(r), &e))
            ++n;
        else if (meldungen)
            *meldungen << QStringLiteral("%1: %2").arg(name, QString::fromStdString(e));
    }
    if (meldungen)
        for (const std::string &w : pruefeFassungsfolge())
            *meldungen << QStringLiteral("Warnung: %1").arg(QString::fromStdString(w));
    warnungenMitgeliefert() = alle;
    if (warnungen)
        *warnungen << alle;
    return n;
}

int meldeEigeneRegelwerkeAn(QStringList *meldungen, QStringList *warnungen)
{
    const Regelkatalogaenderung aenderung; // Entfernen und Neueinlesen in einem
    entferneRegelwerke(Regelherkunft::Eigen);
    int n = 0;
    QStringList alle;
    const QDir d(benutzerRegelwerkOrdner());
    for (const QString &name : d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
        QFile f(d.filePath(name));
        Regelwerk r;
        QString fehler;
        QStringList w;
        const bool ok = f.open(QIODevice::ReadOnly) && ladeRegelwerk(f.readAll(), r, &fehler, &w);
        sammleWarnungen(&alle, name, w);
        if (!ok) {
            if (meldungen)
                *meldungen << QStringLiteral("%1 abgelehnt:\n%2").arg(name, fehler);
            continue;
        }
        r.herkunft = Regelherkunft::Eigen;
        std::string e;
        if (registriereRegelwerk(std::move(r), &e))
            ++n;
        else if (meldungen)
            *meldungen << QStringLiteral("%1: %2").arg(name, QString::fromStdString(e));
    }
    warnungenEigen() = alle;
    if (warnungen)
        *warnungen << alle;
    return n;
}

bool spieleRegelwerkEin(const QString &pfad, QString *fehler, QStringList *warnungen, Regelwerk *ergebnis)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        if (fehler)
            *fehler = QStringLiteral("Datei nicht lesbar: %1").arg(f.errorString());
        return false;
    }
    const QByteArray daten = f.readAll();
    Regelwerk r;
    if (!ladeRegelwerk(daten, r, fehler, warnungen))
        return false;
    Verband v;
    verbandAusKennung(r.verband, v);
    if (const Regelwerk *a = findeRegelwerk(v, r.fassung); a && a->herkunft == Regelherkunft::Mitgeliefert) {
        if (fehler)
            *fehler = QStringLiteral("Die Kennung „%1“ gehört zu einer mitgelieferten Fassung (%2) und darf nicht "
                                     "überdeckt werden. Bitte im Feld „fassung“ eine eigene Kennung wählen.")
                          .arg(QString::fromStdString(r.fassung), QString::fromStdString(a->anzeigename));
        return false;
    }
    if (!r.basiertAuf.empty() && !findeRegelwerk(v, r.basiertAuf) && warnungen)
        *warnungen << QStringLiteral("Feld basiertAuf: Basisfassung „%1“ ist nicht geladen").arg(QString::fromStdString(r.basiertAuf));
    const QDir d(benutzerRegelwerkOrdner());
    if (!QDir().mkpath(d.path())) {
        if (fehler)
            *fehler = QStringLiteral("Ordner %1 nicht anlegbar").arg(d.path());
        return false;
    }
    const QString ziel = d.filePath(QString::fromStdString(regelwerkDatei(v, r.fassung)));
    QSaveFile out(ziel);
    if (!out.open(QIODevice::WriteOnly) || out.write(daten) != daten.size() || !out.commit()) {
        if (fehler)
            *fehler = QStringLiteral("%1 nicht schreibbar: %2").arg(ziel, out.errorString());
        return false;
    }
    r.herkunft = Regelherkunft::Eigen;
    if (ergebnis)
        *ergebnis = r;
    std::string e;
    if (!registriereRegelwerk(std::move(r), &e)) {
        if (fehler)
            *fehler = QString::fromStdString(e);
        return false;
    }
    return true;
}

bool exportiereRegelwerk(const Regelwerk &r, const QString &pfad, QString *fehler)
{
    const QJsonDocument d = QJsonDocument::fromJson(QByteArray::fromStdString(r.inhalt));
    if (!d.isObject()) {
        if (fehler)
            *fehler = QStringLiteral("Regelwerk ohne Inhalt");
        return false;
    }
    QSaveFile out(pfad);
    const QByteArray daten = d.toJson(QJsonDocument::Indented);
    if (!out.open(QIODevice::WriteOnly) || out.write(daten) != daten.size() || !out.commit()) {
        if (fehler)
            *fehler = out.errorString();
        return false;
    }
    return true;
}

} // namespace tz
