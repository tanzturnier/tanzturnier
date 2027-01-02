#include "pruefliste.h"

#include "daten/speicher.h"
#include "esv/esv.h"
#include "kern/kombiniert.h"
#include "kern/rundenablauf.h"
#include "kern/startbuchpunkte.h"
#include "kern/startgeld.h"
#include "kern/stammdaten.h"
#include "netz/knoten.h"
#include "netzbetrieb.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>
#include <set>
#include <tuple>

namespace tz {

namespace {

QString tr(const char *s, const char *c = nullptr, int n = -1)
{
    return QCoreApplication::translate("tz", s, c, n);
}

const QString kAblageUebernommen = QStringLiteral("uebernommen");
const QString kAblageVerworfen = QStringLiteral("verworfen");

// Kurzer, lesbarer Wert für die Vergleichstabelle.
QString kurz(const QJsonValue &w)
{
    switch (w.type()) {
    case QJsonValue::Undefined:
    case QJsonValue::Null:
        return {};
    case QJsonValue::Bool:
        return w.toBool() ? tr("ja") : tr("nein");
    case QJsonValue::Double: {
        const double d = w.toDouble();
        return d == static_cast<double>(static_cast<qint64>(d)) ? QString::number(static_cast<qint64>(d))
                                                                 : QString::number(d);
    }
    case QJsonValue::String:
        return w.toString().isEmpty() ? tr("(leer)") : w.toString();
    case QJsonValue::Array: {
        const auto n = w.toArray().size();
        return n == 1 ? tr("1 Eintrag") : tr("%1 Einträge").arg(n);
    }
    case QJsonValue::Object: {
        QStringList teile;
        const QJsonObject o = w.toObject();
        for (auto it = o.constBegin(); it != o.constEnd(); ++it)
            if (it->isString() && !it->toString().isEmpty())
                teile << it->toString();
        QString t = teile.join(QStringLiteral(", "));
        if (t.size() > 80)
            t = t.left(77) + QStringLiteral("…");
        return t.isEmpty() ? tr("(Angaben)") : t;
    }
    }
    return {};
}

QString feldName(const QString &f)
{
    static const QHash<QString, const char *> namen{
        {QStringLiteral("titel"), QT_TRANSLATE_NOOP("tz", "Titel")},
        {QStringLiteral("datumVon"), QT_TRANSLATE_NOOP("tz", "Datum von")},
        {QStringLiteral("datumBis"), QT_TRANSLATE_NOOP("tz", "Datum bis")},
        {QStringLiteral("turnierstaette"), QT_TRANSLATE_NOOP("tz", "Turnierstätte")},
        {QStringLiteral("veranstalter"), QT_TRANSLATE_NOOP("tz", "Veranstalter")},
        {QStringLiteral("ausrichter"), QT_TRANSLATE_NOOP("tz", "Ausrichter")},
        {QStringLiteral("startnummernModus"), QT_TRANSLATE_NOOP("tz", "Startnummern")},
        {QStringLiteral("startnummernWdsfZuerst"), QT_TRANSLATE_NOOP("tz", "Dreistellige Startnummern für WDSF")},
        {QStringLiteral("startnummernUebrigeAb"), QT_TRANSLATE_NOOP("tz", "Übrige Startnummern ab")},
        {QStringLiteral("startnummernDreistellig"), QT_TRANSLATE_NOOP("tz", "Startnummern möglichst ab 100")},
        {QStringLiteral("aufstiegBerechnen"), QT_TRANSLATE_NOOP("tz", "Aufstieg berechnen")},
        {QStringLiteral("regelwerk"), QT_TRANSLATE_NOOP("tz", "Regelwerk")},
        {QStringLiteral("flaechen"), QT_TRANSLATE_NOOP("tz", "Fläche")},
        {QStringLiteral("meldungen"), QT_TRANSLATE_NOOP("tz", "Meldungen")},
        {QStringLiteral("runden"), QT_TRANSLATE_NOOP("tz", "Runden")},
        {QStringLiteral("wertungsrichter"), QT_TRANSLATE_NOOP("tz", "Wertungsrichter")},
        {QStringLiteral("taenze"), QT_TRANSLATE_NOOP("tz", "Tänze")},
        {QStringLiteral("flaeche"), QT_TRANSLATE_NOOP("tz", "Fläche")},
        {QStringLiteral("zustand"), QT_TRANSLATE_NOOP("tz", "Zustand")},
        {QStringLiteral("vermerke"), QT_TRANSLATE_NOOP("tz", "Vermerke")},
        {QStringLiteral("startklasse"), QT_TRANSLATE_NOOP("tz", "Startklasse")},
        {QStringLiteral("startgruppe"), QT_TRANSLATE_NOOP("tz", "Startgruppe")},
        {QStringLiteral("turnierart"), QT_TRANSLATE_NOOP("tz", "Turnierart")},
        {QStringLiteral("datum"), QT_TRANSLATE_NOOP("tz", "Datum")},
        {QStringLiteral("uhrzeit"), QT_TRANSLATE_NOOP("tz", "Uhrzeit")},
        {QStringLiteral("startnummer"), QT_TRANSLATE_NOOP("tz", "Startnummer")},
        {QStringLiteral("anwesenheit"), QT_TRANSLATE_NOOP("tz", "Anwesenheit")},
        {QStringLiteral("status"), QT_TRANSLATE_NOOP("tz", "Status")},
        {QStringLiteral("wertungen"), QT_TRANSLATE_NOOP("tz", "Wertungen")},
        {QStringLiteral("ablauf"), QT_TRANSLATE_NOOP("tz", "Ablauf")},
        {QStringLiteral("protokoll"), QT_TRANSLATE_NOOP("tz", "Protokoll")},
    };
    const auto it = namen.constFind(f);
    return it == namen.constEnd() ? f : tr(it.value());
}

QString elementName(const QJsonObject &o)
{
    for (const char *k : {"titel", "name", "kuerzel"})
        if (const QString s = o.value(QLatin1String(k)).toString(); !s.isEmpty())
            return s;
    return QStringLiteral("#%1").arg(o.value(QStringLiteral("id")).toInt());
}

// Schlüssel eines Listenelements: „id“, sonst „starter“ (Meldungen), sonst
// „startnummer“, sonst die Stelle in der Liste.
QString elementSchluessel(const QJsonValue &w, int stelle)
{
    const QJsonObject o = w.toObject();
    for (const char *k : {"id", "starter", "startnummer"})
        if (o.contains(QLatin1String(k)))
            return QStringLiteral("%1=%2").arg(QLatin1String(k)).arg(o.value(QLatin1String(k)).toInt());
    return QStringLiteral("#%1").arg(stelle);
}

QString elementName(const QJsonObject &o, const QString &schluessel)
{
    for (const char *k : {"titel", "name", "kuerzel"})
        if (const QString s = o.value(QLatin1String(k)).toString(); !s.isEmpty())
            return s;
    if (o.contains(QStringLiteral("startnummer")) && o.value(QStringLiteral("startnummer")).toInt() > 0)
        return tr("Nr. %1").arg(o.value(QStringLiteral("startnummer")).toInt());
    return schluessel.section(QLatin1Char('='), -1);
}

// Namen der Felder, in denen sich zwei Objekte unterscheiden.
QStringList geaenderteFelder(const QJsonObject &a, const QJsonObject &g)
{
    QStringList f;
    QStringList k = a.keys();
    for (const QString &x : g.keys())
        if (!k.contains(x))
            k << x;
    for (const QString &x : k)
        if (a.value(x) != g.value(x) && !f.contains(feldName(x)))
            f << feldName(x);
    return f;
}

bool nurObjekte(const QJsonArray &a)
{
    return std::all_of(a.begin(), a.end(), [](const QJsonValue &w) { return w.isObject(); });
}

// Elemente nach Schlüssel; `reihe` sammelt die Schlüssel in der Reihenfolge der Liste. `nurNeue`: ohne die, die dort schon stehen.
QMap<QString, QJsonObject> nachSchluessel(const QJsonArray &liste, QStringList &reihe, bool nurNeue)
{
    QMap<QString, QJsonObject> l;
    for (int i = 0; i < liste.size(); ++i) {
        const QString k = elementSchluessel(liste.at(i), i);
        l.insert(k, liste.at(i).toObject());
        if (!nurNeue || !reihe.contains(k))
            reihe << k;
    }
    return l;
}

// Was sich in einer Liste unterscheidet, gezählt für die zusammenfassende Zeile.
struct Listenzaehlung {
    int neu = 0, weg = 0, geaendert = 0;
    QStringList felder, beispiele;
};

// Ein Element, das auf einer Seite fehlt oder anders ist (fehlt = leeres Objekt); zählt es und liefert seine Zeile.
Pruefunterschied vergleicheElement(const QString &was, const QString &schluessel, const QJsonObject *a, const QJsonObject *g, Listenzaehlung &z)
{
    const QString name = elementName(g ? *g : *a, schluessel), titel = QStringLiteral("%1 %2").arg(was, name);
    if (!a) {
        ++z.neu;
        return {titel, {}, tr("vorhanden"), {}};
    }
    if (!g) {
        ++z.weg;
        return {titel, tr("vorhanden"), {}, {}};
    }
    ++z.geaendert;
    const QStringList f = geaenderteFelder(*a, *g);
    for (const QString &x : f)
        if (!z.felder.contains(x))
            z.felder << x;
    if (z.beispiele.size() < 3)
        z.beispiele << name;
    return {titel, elementName(*a, schluessel), elementName(*g, schluessel), tr("geändert: %1").arg(f.join(QStringLiteral(", ")))};
}

QString zusammenfassung(const Listenzaehlung &z)
{
    QStringList t;
    if (z.neu)
        t << tr("%1 nur in der Sicherung").arg(z.neu);
    if (z.weg)
        t << tr("%1 nur im aktuellen Stand").arg(z.weg);
    if (z.geaendert)
        t << tr("%1 geändert (%2: %3)").arg(z.geaendert).arg(z.beispiele.join(QStringLiteral(", ")), z.felder.join(QStringLiteral(", ")));
    return t.join(QStringLiteral("; "));
}

// Liste von Objekten: je Element nur gesichert / nur aktuell / geändert (mit
// den geänderten Feldern). `einzeln`: eine Zeile je Element, sonst eine
// zusammenfassende Zeile.
void vergleicheListe(const QString &was, const QJsonArray &aktuell, const QJsonArray &gesichert,
                     QList<Pruefunterschied> &aus, bool einzeln)
{
    QStringList reihe;
    const QMap<QString, QJsonObject> a = nachSchluessel(aktuell, reihe, false), g = nachSchluessel(gesichert, reihe, true);
    Listenzaehlung z;
    for (const QString &k : reihe) {
        const auto x = a.constFind(k), y = g.constFind(k);
        if (x != a.constEnd() && y != g.constEnd() && *x == *y)
            continue;
        const Pruefunterschied u = vergleicheElement(was, k, x != a.constEnd() ? &*x : nullptr, y != g.constEnd() ? &*y : nullptr, z);
        if (einzeln)
            aus.append(u);
    }
    if (const QString t = zusammenfassung(z); !einzeln && !t.isEmpty())
        aus.append({was, kurz(aktuell), kurz(gesichert), t});
}

void vergleicheObjekte(const QJsonObject &aktuell, const QJsonObject &gesichert, QList<Pruefunterschied> &aus,
                       bool einzeln)
{
    QStringList schluessel = aktuell.keys();
    for (const QString &k : gesichert.keys())
        if (!schluessel.contains(k))
            schluessel << k;
    for (const QString &k : schluessel) {
        const QJsonValue a = aktuell.value(k), g = gesichert.value(k);
        if (a == g || k == QLatin1String("id"))
            continue;
        if (a.isArray() && g.isArray() && nurObjekte(a.toArray()) && nurObjekte(g.toArray()))
            vergleicheListe(feldName(k), a.toArray(), g.toArray(), aus, einzeln);
        else if (a.isObject() && g.isObject())
            aus.append({feldName(k), kurz(a), kurz(g),
                        tr("geändert: %1").arg(geaenderteFelder(a.toObject(), g.toObject()).join(QStringLiteral(", ")))});
        else
            aus.append({feldName(k), kurz(a), kurz(g), {}});
    }
}

const Turnier *findeTurnier(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

constexpr const char *kTeamaenderung = "aktivenAenderung";

QString aktiveText(const Starter &s) // „*“ = aufgestellt
{
    QStringList l;
    for (const Aktiver *a : sortierteAktive(s))
        l << QString::fromStdString(aktiverText(*a)) + (a->startet ? QStringLiteral("*") : QString());
    return l.join(QStringLiteral("; "));
}

std::optional<Turnier> gesichertesTurnier(const QJsonObject &stand, QString *fehler = nullptr)
{
    Veranstaltung x;
    const QJsonObject doc{{QStringLiteral("format"), kFormatVersion}, {QStringLiteral("turniere"), QJsonArray{stand}}};
    if (!ausJson(doc, x, fehler) || x.turniere.size() != 1)
        return std::nullopt;
    return x.turniere.front();
}

QString anwesenheitText(Anwesenheit a)
{
    switch (a) {
    case Anwesenheit::Offen: return tr("offen");
    case Anwesenheit::Anwesend: return tr("anwesend");
    case Anwesenheit::FehltEntschuldigt: return tr("fehlt entschuldigt");
    case Anwesenheit::FehltUnentschuldigt: return tr("fehlt unentschuldigt");
    }
    return {};
}

QString anwesenheitText(WrAnwesenheit a)
{
    switch (a) {
    case WrAnwesenheit::Offen: return tr("offen");
    case WrAnwesenheit::Anwesend: return tr("anwesend");
    case WrAnwesenheit::Abgemeldet: return tr("abgemeldet");
    }
    return {};
}

QString turnierTitel(const Turnier &t) { return QString::fromStdString(t.titel.empty() ? std::to_string(t.id) : t.titel); }

// Nach einer älteren Sicherung kann hier ein anderes Paar dieselbe ID bekommen haben.
bool andererStarter(const Starter &hier, const Starter &gesichert)
{
    const auto selbe = [](const Person &a, const Person &b) { return !(a.vorname + a.nachname).empty() && a.vorname == b.vorname && a.nachname == b.nachname; };
    return anzeigename(hier) != anzeigename(gesichert) && !selbe(hier.partner, gesichert.partner) && !selbe(hier.partnerin, gesichert.partnerin)
           && (gesichert.teamname.empty() || gesichert.teamname != hier.teamname);
}

struct Checkinabgleich {
    QList<Pruefunterschied> zeilen;
    Checkinnachtrag nachtrag;
};

void gehtNicht(Checkinabgleich &r, const QString &was, const QString &soll, const QString &grund)
{
    r.zeilen.append({was, {}, soll, grund});
    r.nachtrag.hindernisse << tr("%1: %2").arg(was, grund);
}

void traegNach(Checkinabgleich &r, Checkinbuchung b)
{
    b.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    r.nachtrag.buchungen.append(b);
}

// Name wie gesichert, sonst wie hier, sonst die Kennung.
QString gesicherterName(const Starter *gesichert, const Starter *hier, int id)
{
    const Starter *s = gesichert ? gesichert : hier;
    return s ? QString::fromStdString(anzeigename(*s)) : QStringLiteral("#%1").arg(id);
}

const Starter *findeGesicherten(const QList<Starter> &l, int id)
{
    const auto i = std::find_if(l.begin(), l.end(), [id](const Starter &x) { return x.id == id; });
    return i == l.end() ? nullptr : &*i;
}

void gleicheWertungsrichterAb(Checkinabgleich &r, const Veranstaltung &v, Checkinbuchung b)
{
    const Wertungsrichter *wr = findeWertungsrichter(v, b.wertungsrichterId);
    const QString was = tr("Wertungsrichter %1").arg(wr ? QString::fromStdString(wr->kennung) : QString::number(b.wertungsrichterId));
    const WrAnwesenheit ist = wrAnwesenheit(v, b.wertungsrichterId, b.tag);
    if (!wr) {
        gehtNicht(r, was, anwesenheitText(b.wrNeu), tr("gibt es hier nicht"));
    } else if (ist != b.wrNeu) {
        r.zeilen.append({was, anwesenheitText(ist), anwesenheitText(b.wrNeu), {}});
        b.wrVorher = ist;
        traegNach(r, b);
    }
}

QString startbuchText(const Startbuchstand &x)
{
    return x.startklasse.empty() ? QString() : tr("%1 Punkte, %2 Platzierungen").arg(x.punkte).arg(x.platzierungen);
}

// Lässt in der Buchung nur, was im Startbuch hier noch anders steht, und setzt den hiesigen Stand als Ausgangspunkt.
void gleicheStartbuchAb(Checkinabgleich &r, const Starter &s, const QString &name, Checkinbuchung &b)
{
    std::erase_if(b.startbuch, [&](const Startbuchstand &x) { return startbuchUnveraendert(s, x, x); });
    b.startbuchVorher.clear();
    for (const Startbuchstand &x : b.startbuch) {
        Startbuchstand ist;
        for (const Startbuchstand &y : s.startbuch)
            if (y.turnierart == x.turnierart && y.startgruppe == x.startgruppe)
                ist = y;
        r.zeilen.append({tr("%1 · Startbuch %2").arg(name, QString::fromStdString(x.turnierart)), startbuchText(ist), startbuchText(x), {}});
        b.startbuchVorher.push_back(ist);
    }
}

// Ein Turnier der Buchung. `b` trägt das Startbuch, bis es mit der ersten nachgetragenen Buchung mitgeht.
void gleicheEintragAb(Checkinabgleich &r, const Veranstaltung &v, const QString &name, const Checkinbuchung::Eintrag &x, Checkinbuchung &b)
{
    const Turnier *t = findeTurnier(v, x.turnierId);
    const QString was = tr("%1 · %2").arg(name, t ? turnierTitel(*t) : tr("Turnier %1").arg(x.turnierId));
    const QString soll = x.ruecknahme ? tr("Nachmeldung zurückgenommen") : x.nachmeldung ? tr("nachgemeldet") : anwesenheitText(x.neu);
    if (!t) {
        gehtNicht(r, was, soll, tr("das Turnier gibt es hier nicht"));
        return;
    }
    const Meldung *m = meldungVon(*t, b.starterId);
    if (!m || x.nachmeldung || x.ruecknahme) // kombiniert: steht im führenden Turnier
        m = meldungZu(v, *t, b.starterId);
    const bool gemeldet = m && m->status != Meldestatus::Abgemeldet;
    const bool erfuellt = x.ruecknahme ? !gemeldet : gemeldet && (x.nachmeldung || m->anwesenheit == x.neu);
    if (erfuellt && b.startbuch.empty())
        return;
    if (!erfuellt)
        r.zeilen.append({was, gemeldet ? anwesenheitText(m->anwesenheit) : QString(), soll, {}});
    b.eintraege = {x};
    if (gemeldet && !x.ruecknahme)
        b.eintraege.front().vorher = m->anwesenheit;
    traegNach(r, b);
    b.startbuch.clear(); // nur einmal
    b.startbuchVorher.clear();
}

void gleicheStarterAb(Checkinabgleich &r, const Veranstaltung &v, const QList<Starter> &gesichert, const Checkinbuchung &b)
{
    const Starter *s = findeStarter(v, b.starterId), *g = findeGesicherten(gesichert, b.starterId);
    const QString name = gesicherterName(g, s, b.starterId);
    if (!s) {
        gehtNicht(r, name, tr("vorhanden"), tr("gibt es hier nicht"));
        return;
    }
    if (g && andererStarter(*s, *g)) {
        gehtNicht(r, name, tr("vorhanden"), tr("dieser Eintrag ist hier „%1“").arg(QString::fromStdString(anzeigename(*s))));
        return;
    }
    // Je Turnier eine Buchung: Scheitert eine, gehen die anderen trotzdem.
    Checkinbuchung einzeln = b;
    gleicheStartbuchAb(r, *s, name, einzeln);
    for (const Checkinbuchung::Eintrag &x : b.eintraege)
        gleicheEintragAb(r, v, name, x, einzeln);
}

// Gegen den aktuellen Stand, ohne ihn zu kopieren: Die Prüfliste zeigt das bei jeder Änderung neu an.
Checkinabgleich gleicheCheckinsAb(const Veranstaltung &v, const GesicherteEingabe &e)
{
    Checkinabgleich r;
    const QList<Starter> gesichert = starterAus(e.starter);
    for (const QJsonValue &w : e.stand.value(QStringLiteral("buchungen")).toArray()) {
        Checkinbuchung b;
        if (!checkinbuchungAusJson(w.toObject(), b))
            gehtNicht(r, tr("Check-in"), {}, tr("nicht lesbar"));
        else if (b.wertungsrichterId > 0)
            gleicheWertungsrichterAb(r, v, b);
        else
            gleicheStarterAb(r, v, gesichert, b);
    }
    return r;
}

} // namespace

QString nichtUebertragenOrdner(const QString &datenOrdner)
{
    return QDir(datenOrdner).filePath(QStringLiteral("nicht-uebertragen"));
}

QList<Starter> starterAus(const QJsonArray &l)
{
    Veranstaltung v;
    if (l.isEmpty() || !ausJson({{QStringLiteral("format"), kFormatVersion}, {QStringLiteral("starter"), l}}, v))
        return {};
    return QList<Starter>(v.starter.begin(), v.starter.end());
}

QJsonObject mitTeamaenderung(QJsonObject starter, const Teamaenderung &a)
{
    QJsonArray aktive;
    for (const Aktivenwechsel &w : a.aktive) {
        QJsonArray frueher;
        for (const std::string &f : w.frueher)
            frueher.append(QString::fromStdString(f));
        aktive.append(QJsonObject{{QStringLiteral("frueher"), frueher}, {QStringLiteral("jetzt"), QString::fromStdString(w.jetzt)}, {QStringLiteral("neu"), w.neu}});
    }
    QJsonObject o{{QStringLiteral("aktive"), aktive}, {QStringLiteral("startende"), a.startende}};
    QJsonArray vorher;
    for (const auto &l : a.vorher) {
        QJsonArray auswahl;
        for (const std::string &x : l)
            auswahl.append(QString::fromStdString(x));
        vorher.append(auswahl);
    }
    if (!vorher.isEmpty())
        o.insert(QStringLiteral("vorher"), vorher);
    starter.insert(QLatin1String(kTeamaenderung), o);
    return starter;
}

QList<Teameingabe> teamsAus(const QJsonArray &starter)
{
    QList<Teameingabe> l;
    for (const QJsonValue &s : starter) {
        const QJsonObject o = s.toObject().value(QLatin1String(kTeamaenderung)).toObject();
        const QList<Starter> team = o.isEmpty() ? QList<Starter>() : starterAus({s});
        if (team.isEmpty())
            continue;
        Teamaenderung a;
        a.startende = o.value(QStringLiteral("startende")).toBool();
        for (const QJsonValue &auswahl : o.value(QStringLiteral("vorher")).toArray()) {
            a.vorher.emplace_back();
            for (const QJsonValue &x : auswahl.toArray())
                a.vorher.back().push_back(x.toString().toStdString());
        }
        for (const QJsonValue &w : o.value(QStringLiteral("aktive")).toArray()) {
            Aktivenwechsel x;
            for (const QJsonValue &f : w.toObject().value(QStringLiteral("frueher")).toArray())
                x.frueher.push_back(f.toString().toStdString());
            x.jetzt = w.toObject().value(QStringLiteral("jetzt")).toString().toStdString();
            x.neu = w.toObject().value(QStringLiteral("neu")).toBool();
            a.aktive.push_back(x);
        }
        l.append({team.front(), a});
    }
    return l;
}

GesicherteEingabe leseGesicherteEingabe(const QString &pfad)
{
    GesicherteEingabe e;
    e.pfad = pfad;
    e.zeit = QFileInfo(pfad).lastModified();
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        e.fehler = tr("Datei nicht lesbar: %1").arg(f.errorString());
        return e;
    }
    QJsonParseError pf{};
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &pf);
    if (pf.error != QJsonParseError::NoError || !d.isObject()) {
        e.fehler = tr("Kein gültiges JSON: %1").arg(pf.errorString());
        return e;
    }
    const QJsonObject o = d.object();
    e.veranstaltung = o.value(QStringLiteral("veranstaltung")).toString();
    e.veranstaltungName = o.value(QStringLiteral("veranstaltungName")).toString();
    e.grund = o.value(QStringLiteral("grund")).toString();
    e.rechner = o.value(QStringLiteral("rechner")).toString();
    e.hauptrechner = o.value(QStringLiteral("hauptrechner")).toString();
    if (const QDateTime z = QDateTime::fromString(o.value(QStringLiteral("zeit")).toString(), Qt::ISODate); z.isValid())
        e.zeit = z;
    e.stand = o.value(QStringLiteral("stand")).toObject();
    e.starter = o.value(QStringLiteral("starter")).toArray();
    e.nurTeam = o.value(QStringLiteral("nurTeam")).toBool();
    e.bereich = o.value(QStringLiteral("bereich")).toString();
    if (e.bereich.isEmpty() && o.value(QStringLiteral("turnier")).toInt() > 0) // Format vor 2026-12-21
        e.bereich = netz::turnierSperrbereich(o.value(QStringLiteral("turnier")).toInt());
    if (e.bereich.isEmpty())
        e.fehler = tr("Bereich fehlt in der Datei.");
    else if (e.bereich != kSperreVeranstaltung && e.bereich != kSperreFlaechen && e.bereich != kSperreTurniere
             && e.bereich != kPruefCheckin && e.bereich != kPruefStartgeld && !netz::turnierAusBereich(e.bereich))
        e.fehler = tr("Unbekannter Bereich „%1“.").arg(e.bereich);
    else if (e.stand.isEmpty())
        e.fehler = tr("Die Datei enthält keinen gesicherten Stand.");
    return e;
}

QList<GesicherteEingabe> gesicherteEingaben(const QString &datenOrdner)
{
    QList<GesicherteEingabe> l;
    const QDir d(nichtUebertragenOrdner(datenOrdner));
    for (const QFileInfo &fi : d.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
        l.append(leseGesicherteEingabe(fi.absoluteFilePath()));
    std::stable_sort(l.begin(), l.end(),
                     [](const GesicherteEingabe &a, const GesicherteEingabe &b) { return a.zeit < b.zeit; });
    return l;
}

QString prueflisteHindernis(const Veranstaltung &v, const GesicherteEingabe &e)
{
    if (!e.lesbar())
        return e.fehler;
    if (e.veranstaltung.isEmpty() || e.veranstaltung != QString::fromStdString(v.kennung))
        return tr("Die Eingabe gehört zu einer anderen Veranstaltung („%1“).")
            .arg(e.veranstaltungName.isEmpty() ? e.veranstaltung : e.veranstaltungName);
    if (const auto id = netz::turnierAusBereich(e.bereich)) {
        if (!findeTurnier(v, *id))
            return tr("Das Turnier gibt es in der Veranstaltung nicht mehr.");
        const auto t = gesichertesTurnier(e.stand);
        if (!t || t->id != *id)
            return tr("Der gesicherte Turnierstand ist nicht lesbar.");
        // Nach einer älteren Sicherung kann hier ein anderes Paar dieselbe ID bekommen haben: Es erbte sonst fremde Wertungen.
        for (const Starter &s : starterAus(e.starter)) {
            const Starter *hier = findeStarter(v, s.id);
            if (!hier || !meldungVon(*t, s.id) || !andererStarter(*hier, s))
                continue;
            return tr("Die Eingabe gehört zu „%1“; dieser Eintrag ist hier inzwischen „%2“. Ist es derselbe Starter, bitte zuerst den Namen "
                      "angleichen, sonst die Wertung von Hand übertragen.")
                .arg(QString::fromStdString(anzeigename(s)), QString::fromStdString(anzeigename(*hier)));
        }
    }
    return {};
}

Checkinnachtrag offeneCheckins(const Veranstaltung &v, const GesicherteEingabe &e)
{
    return e.lesbar() && e.bereich == kPruefCheckin ? gleicheCheckinsAb(v, e).nachtrag : Checkinnachtrag();
}

Zahlungsnachtrag offeneZahlungen(const Veranstaltung &v, const GesicherteEingabe &e)
{
    Zahlungsnachtrag n;
    if (!e.lesbar() || e.bereich != kPruefStartgeld)
        return n;
    const QList<Starter> gesichert = starterAus(e.starter);
    Veranstaltung probe = v; // eine Rücknahme braucht ihre Zahlung, die vielleicht auch erst nachgetragen wird
    for (const QJsonValue &w : e.stand.value(QStringLiteral("zahlungen")).toArray()) {
        Zahlung z;
        if (!zahlungAusJson(w.toObject(), z)) {
            n.hindernisse << tr("%1: %2").arg(tr("Startgeld"), tr("nicht lesbar"));
            continue;
        }
        const Starter *s = findeStarter(v, z.starterId);
        const Starter *g = findeGesicherten(gesichert, z.starterId);
        const QString name = gesicherterName(g, s, z.starterId);
        const QString betrag = QString::fromStdString(betragText(z.betrag));
        bool neu = false;
        QString grund;
        if (s && g && andererStarter(*s, *g))
            grund = tr("dieser Eintrag ist hier „%1“").arg(QString::fromStdString(anzeigename(*s)));
        else
            grund = s ? QString::fromStdString(bucheZahlung(probe, z, &neu)) : tr("gibt es hier nicht");
        if (!grund.isEmpty()) {
            n.zeilen.append({tr("%1 · Startgeld").arg(name), {}, betrag, tr("nicht möglich: %1").arg(grund)});
            n.hindernisse << tr("%1: %2").arg(name, grund);
        } else if (neu) {
            n.zeilen.append({tr("%1 · Startgeld").arg(name), {}, betrag, {}});
            n.zahlungen.append(z);
        }
    }
    return n;
}

// In der Prüfliste hat jemand beide Auswahlen der Startenden vor sich: Die gesicherte gilt, wenn sie übernommen wird.
static Teamaenderung ohneVergleich(Teamaenderung a)
{
    a.vorher.clear();
    return a;
}

// Aufstellung: was die gesicherte Änderung hier bewirken würde.
static QList<Pruefunterschied> vergleicheTeams(const Veranstaltung &v, const GesicherteEingabe &e)
{
    QList<Pruefunterschied> aus;
    for (const Teameingabe &x : teamsAus(e.starter)) {
        Veranstaltung danach = v;
        const auto offen = uebernimmTeamaenderung(danach, x.team, ohneVergleich(x.aenderung));
        const Starter *hier = findeStarter(v, x.team.id), *dann = findeStarter(danach, x.team.id);
        const QString alt = hier ? aktiveText(*hier) : QString(), neu = aktiveText(dann ? *dann : x.team);
        if (alt == neu && offen.empty())
            continue;
        QStringList l;
        for (const std::string &o : offen)
            l << QString::fromStdString(o);
        aus.append({tr("%1 · Aktive (* aufgestellt)").arg(QString::fromStdString(anzeigename(x.team))), alt, neu,
                    l.isEmpty() ? QString() : tr("nicht möglich: %1").arg(l.join(QStringLiteral("; ")))});
    }
    return aus;
}

static QList<Pruefunterschied> vergleicheTurnier(const Veranstaltung &v, int id, const GesicherteEingabe &e)
{
    const Turnier *t = findeTurnier(v, id);
    if (!t)
        return {{tr("Turnier"), {}, elementName(e.stand), tr("gibt es nicht mehr – nicht übernehmbar")}};
    QList<Pruefunterschied> aus;
    if (!e.nurTeam)
        vergleicheObjekte(turnierNachJson(*t), e.stand, aus, false);
    return aus + vergleicheTeams(v, e);
}

// Reihenfolge als Namen; neue Turniere der Sicherung einzeln.
static QList<Pruefunterschied> vergleicheTurnierliste(const Veranstaltung &v, const QJsonArray &idsJetzt, const QJsonObject &stand)
{
    QList<Pruefunterschied> aus;
    const QJsonObject neu = stand.value(QStringLiteral("neu")).toObject();
    const QJsonArray idsGes = stand.value(QStringLiteral("turnierIds")).toArray();
    const auto namen = [&](const QJsonArray &ids) {
        QStringList l;
        for (const QJsonValue &w : ids) {
            const Turnier *t = findeTurnier(v, w.toInt());
            l << (t ? QString::fromStdString(t->titel) : elementName(neu.value(QString::number(w.toInt())).toObject()));
        }
        return l.join(QStringLiteral(" · "));
    };
    if (idsJetzt != idsGes)
        aus.append({tr("Reihenfolge"), namen(idsJetzt), namen(idsGes), {}});
    QSet<int> gesichert;
    for (const QJsonValue &w : idsGes) {
        const int id = w.toInt();
        gesichert.insert(id);
        const QJsonObject t = neu.value(QString::number(id)).toObject();
        const Turnier *da = findeTurnier(v, id);
        if (!da)
            aus.append({tr("Turnier %1").arg(elementName(t)), {}, tr("vorhanden"), tr("wird angelegt")});
        else if (!t.isEmpty() && t.value(QStringLiteral("titel")).toString() != QString::fromStdString(da->titel))
            aus.append({tr("Turnier %1").arg(id), QString::fromStdString(da->titel), elementName(t),
                        tr("gibt es schon – bleibt wie aktuell")});
    }
    for (const QJsonValue &w : idsJetzt)
        if (const Turnier *t = gesichert.contains(w.toInt()) ? nullptr : findeTurnier(v, w.toInt()))
            aus.append({tr("Turnier %1").arg(QString::fromStdString(t->titel)), tr("vorhanden"), {},
                        tr("bleibt (aus einer Sicherung wird nichts gelöscht)")});
    return aus;
}

QList<Pruefunterschied> vergleicheMitStand(const Veranstaltung &v, const GesicherteEingabe &e)
{
    if (!e.lesbar())
        return {};
    if (const auto id = netz::turnierAusBereich(e.bereich))
        return vergleicheTurnier(v, *id, e);
    if (e.bereich == kPruefCheckin)
        return gleicheCheckinsAb(v, e).zeilen;
    if (e.bereich == kPruefStartgeld)
        return offeneZahlungen(v, e).zeilen;
    const QJsonObject jetzt = kopfteil(v, e.bereich);
    if (e.bereich == kSperreTurniere)
        return vergleicheTurnierliste(v, jetzt.value(QStringLiteral("turnierIds")).toArray(), e.stand);
    QList<Pruefunterschied> aus;
    vergleicheObjekte(jetzt, e.stand, aus, true);
    return aus;
}

using Zettel = std::tuple<std::string, int, int>; // Tanz, Wertungsrichter, Startnummer (nur Kreuzsummen und absolute Wertung)

// Alles, was in einer Runde eingegeben ist.
static std::set<Zettel> eingegebeneZettel(const Turnier &t, const Runde &r)
{
    std::set<Zettel> s;
    const std::vector<std::string> taenze = effektiveTaenze(t, r);
    const std::vector<int> richter = effektiveWertungsrichter(t, r);
    for (const AjsEintrag &a : r.ajs.wertungen)
        s.emplace(a.tanz >= 0 && a.tanz < std::ssize(taenze) ? taenze[static_cast<std::size_t>(a.tanz)] : std::string(), a.wertungsrichterId, a.startnummer);
    for (std::size_t i = 0; i < r.kreuzsummen.size() && i < r.startnummern.size(); ++i)
        if (r.kreuzsummen[i] >= 0)
            s.emplace(std::string(), 0, r.startnummern[i]);
    for (std::size_t d = 0; d < r.wertungen.size() && d < taenze.size(); ++d)
        for (const std::vector<int> &zeile : r.wertungen[d])
            for (std::size_t k = 0; k < zeile.size() && k < richter.size(); ++k)
                if (zeile[k] != 0)
                    s.emplace(taenze[d], richter[k], 0);
    return s;
}

QStringList prueflisteVerlust(const Veranstaltung &v, const GesicherteEingabe &e)
{
    const auto id = netz::turnierAusBereich(e.bereich);
    const Turnier *hier = id && e.lesbar() && !e.nurTeam ? findeTurnier(v, *id) : nullptr;
    const auto dort = hier ? gesichertesTurnier(e.stand) : std::nullopt;
    if (!dort)
        return {};
    QStringList l;
    for (std::size_t i = 0; i < hier->runden.size(); ++i) {
        const QString name = QString::fromStdString(rundenName(*hier, static_cast<int>(i)));
        if (i >= dort->runden.size()) {
            l << tr("die ganze Runde „%1“").arg(name);
            continue;
        }
        const std::set<Zettel> da = eingegebeneZettel(*dort, dort->runden[i]), jetzt = eingegebeneZettel(*hier, hier->runden[i]);
        if (!std::ranges::includes(da, jetzt))
            l << tr("Wertungen in „%1“").arg(name);
    }
    if (hier->stichrunden.size() > dort->stichrunden.size())
        l << tr("Stichrunden");
    return l;
}

// Der ganze gesicherte Turnierstand, samt Startern, die hier noch fehlen. Liefert den Grund, wenn es nicht geht.
static std::optional<QString> ersetzeDurchGesichertes(Veranstaltung &v, int id, const GesicherteEingabe &e)
{
    QString f;
    const auto t = gesichertesTurnier(e.stand, &f);
    if (!t)
        return f.isEmpty() ? tr("Der gesicherte Turnierstand ist nicht lesbar.") : f;
    for (const Starter &s : starterAus(e.starter))
        if (!findeStarter(v, s.id))
            v.starter.push_back(s);
    Turnier neu = *t;
    const auto i = std::ranges::find(v.turniere, id, &Turnier::id);
    if (i != v.turniere.end() && i->ablauf.esvErstellt && neu.ablauf.esvErstellt) { // abgegeben ist womöglich ein anderer Stand
        Veranstaltung danach = v;
        const int index = static_cast<int>(i - v.turniere.begin());
        danach.turniere[static_cast<std::size_t>(index)] = neu;
        neu.ablauf.esvErstellt = esv::erzeugeErgebnis(v, index).daten == esv::erzeugeErgebnis(danach, index).daten;
    }
    esv::ersetzeTurnier(v, neu);
    return std::nullopt;
}

static std::optional<QString> wendeTurnierAn(Veranstaltung &v, int id, const GesicherteEingabe &e, const QSet<int> &gesperrt)
{
    if (gesperrt.contains(id))
        return tr("Das Turnier wird gerade an einem anderen Rechner bearbeitet.");
    if (!e.nurTeam) // sonst bleibt das Turnier, wie es inzwischen ist
        if (const auto f = ersetzeDurchGesichertes(v, id, e))
            return f;
    for (const Teameingabe &x : teamsAus(e.starter))
        uebernimmTeamaenderung(v, x.team, ohneVergleich(x.aenderung)); // was nicht geht, nennt der Vergleich
    return std::nullopt;
}

static std::optional<QString> wendeKopfAn(Veranstaltung &v, const GesicherteEingabe &e, const QSet<int> &gesperrt)
{
    QJsonObject teil = e.stand;
    if (e.bereich == kSperreTurniere) {
        // Keine Löschungen aus einer Sicherung: „bekannt“ ist genau die
        // gesicherte Liste, also bleiben alle Turniere, die dort fehlen.
        teil.insert(QStringLiteral("bekannt"), teil.value(QStringLiteral("turnierIds")).toArray());
    }
    Veranstaltung probe = v;
    if (QString f; !wendeKopfteilAn(probe, e.bereich, teil, gesperrt, &f))
        return f;
    v = std::move(probe);
    return std::nullopt;
}

bool wendeGesicherteEingabeAn(Veranstaltung &v, const GesicherteEingabe &e, const QSet<int> &gesperrt, QString *fehler)
{
    const auto fehlschlag = [fehler](const QString &t) {
        if (fehler)
            *fehler = t;
        return false;
    };
    if (const QString h = prueflisteHindernis(v, e); !h.isEmpty())
        return fehlschlag(h);
    if (e.bereich == kPruefCheckin) // einzeln buchen, siehe offeneCheckins
        return fehlschlag(tr("Check-ins werden einzeln gebucht."));
    if (e.bereich == kPruefStartgeld) // ebenso, siehe offeneZahlungen
        return fehlschlag(tr("Zahlungen werden einzeln gebucht."));
    const auto id = netz::turnierAusBereich(e.bereich);
    const std::optional<QString> f = id ? wendeTurnierAn(v, *id, e, gesperrt) : wendeKopfAn(v, e, gesperrt);
    return !f || fehlschlag(*f);
}

bool legeGesicherteEingabeAb(const QString &pfad, Pruefablage art, const QString &rechner, const QString &vermerk,
                             QString *ziel, QString *fehler)
{
    auto fehlschlag = [fehler](const QString &t) {
        if (fehler)
            *fehler = t;
        return false;
    };
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        return fehlschlag(tr("Datei nicht lesbar: %1").arg(f.errorString()));
    const QByteArray roh = f.readAll();
    f.close();
    QJsonObject o = QJsonDocument::fromJson(roh).object();
    if (o.isEmpty()) // unlesbar: Inhalt unverändert mitnehmen
        o.insert(QStringLiteral("unlesbarerInhalt"), QString::fromUtf8(roh));
    o.insert(QStringLiteral("erledigt"),
             QJsonObject{{QStringLiteral("aktion"),
                          art == Pruefablage::Uebernommen ? QStringLiteral("übernommen") : QStringLiteral("verworfen")},
                         {QStringLiteral("zeit"), QDateTime::currentDateTime().toString(Qt::ISODate)},
                         {QStringLiteral("rechner"), rechner},
                         {QStringLiteral("vermerk"), vermerk}});
    const QFileInfo fi(pfad);
    const QString ordner = fi.dir().filePath(art == Pruefablage::Uebernommen ? kAblageUebernommen : kAblageVerworfen);
    if (!QDir().mkpath(ordner))
        return fehlschlag(tr("Ordner %1 nicht anlegbar.").arg(QDir::toNativeSeparators(ordner)));
    QString zielPfad = QDir(ordner).filePath(fi.fileName());
    for (int n = 2; QFileInfo::exists(zielPfad); ++n) // nie überschreiben
        zielPfad = QDir(ordner).filePath(QStringLiteral("%1-%2.%3").arg(fi.completeBaseName()).arg(n).arg(fi.suffix()));
    QSaveFile s(zielPfad);
    if (!s.open(QIODevice::WriteOnly))
        return fehlschlag(s.errorString());
    nurFuerBesitzer(s);
    s.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!s.commit())
        return fehlschlag(s.errorString());
    if (!QFile::remove(pfad)) {
        QFile::remove(zielPfad); // lieber weiter offen als doppelt erledigt
        return fehlschlag(tr("Datei %1 nicht entfernbar.").arg(QDir::toNativeSeparators(pfad)));
    }
    if (ziel)
        *ziel = zielPfad;
    return true;
}

} // namespace tz
