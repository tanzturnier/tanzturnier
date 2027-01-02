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

// Liste von Objekten: je Element nur gesichert / nur aktuell / geändert (mit
// den geänderten Feldern). `einzeln`: eine Zeile je Element, sonst eine
// zusammenfassende Zeile.
void vergleicheListe(const QString &was, const QJsonArray &aktuell, const QJsonArray &gesichert,
                     QList<Pruefunterschied> &aus, bool einzeln)
{
    QMap<QString, QJsonObject> a, g;
    QStringList reihe;
    for (int i = 0; i < aktuell.size(); ++i) {
        const QString k = elementSchluessel(aktuell.at(i), i);
        a.insert(k, aktuell.at(i).toObject());
        reihe << k;
    }
    for (int i = 0; i < gesichert.size(); ++i) {
        const QString k = elementSchluessel(gesichert.at(i), i);
        g.insert(k, gesichert.at(i).toObject());
        if (!reihe.contains(k))
            reihe << k;
    }
    int neu = 0, weg = 0, geaendert = 0;
    QStringList felder, beispiele;
    for (const QString &k : reihe) {
        const bool inA = a.contains(k), inG = g.contains(k);
        if (inA && inG && a.value(k) == g.value(k))
            continue;
        const QString name = elementName(inG ? g.value(k) : a.value(k), k);
        if (!inA) {
            ++neu;
            if (einzeln)
                aus.append({QStringLiteral("%1 %2").arg(was, name), {}, tr("vorhanden"), {}});
        } else if (!inG) {
            ++weg;
            if (einzeln)
                aus.append({QStringLiteral("%1 %2").arg(was, name), tr("vorhanden"), {}, {}});
        } else {
            ++geaendert;
            const QStringList f = geaenderteFelder(a.value(k), g.value(k));
            for (const QString &x : f)
                if (!felder.contains(x))
                    felder << x;
            if (beispiele.size() < 3)
                beispiele << name;
            if (einzeln)
                aus.append({QStringLiteral("%1 %2").arg(was, name), elementName(a.value(k), k),
                            elementName(g.value(k), k), tr("geändert: %1").arg(f.join(QStringLiteral(", ")))});
        }
    }
    if (!einzeln && (neu || weg || geaendert)) {
        QStringList t;
        if (neu)
            t << tr("%1 nur in der Sicherung").arg(neu);
        if (weg)
            t << tr("%1 nur im aktuellen Stand").arg(weg);
        if (geaendert)
            t << tr("%1 geändert (%2: %3)").arg(geaendert).arg(beispiele.join(QStringLiteral(", ")),
                                                              felder.join(QStringLiteral(", ")));
        aus.append({was, kurz(aktuell), kurz(gesichert), t.join(QStringLiteral("; "))});
    }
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

// Gegen den aktuellen Stand, ohne ihn zu kopieren: Die Prüfliste zeigt das bei jeder Änderung neu an.
Checkinabgleich gleicheCheckinsAb(const Veranstaltung &v, const GesicherteEingabe &e)
{
    Checkinabgleich r;
    const QList<Starter> gesichert = starterAus(e.starter);
    const auto gehtNicht = [&](const QString &was, const QString &soll, const QString &grund) {
        r.zeilen.append({was, {}, soll, grund});
        r.nachtrag.hindernisse << tr("%1: %2").arg(was, grund);
    };
    const auto dazu = [&](Checkinbuchung b) {
        b.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        r.nachtrag.buchungen.append(b);
    };
    for (const QJsonValue &w : e.stand.value(QStringLiteral("buchungen")).toArray()) {
        Checkinbuchung b;
        if (!checkinbuchungAusJson(w.toObject(), b)) {
            gehtNicht(tr("Check-in"), {}, tr("nicht lesbar"));
            continue;
        }
        if (b.wertungsrichterId > 0) {
            const Wertungsrichter *wr = findeWertungsrichter(v, b.wertungsrichterId);
            const QString was = tr("Wertungsrichter %1").arg(wr ? QString::fromStdString(wr->kennung) : QString::number(b.wertungsrichterId));
            const WrAnwesenheit ist = wrAnwesenheit(v, b.wertungsrichterId, b.tag);
            if (!wr) {
                gehtNicht(was, anwesenheitText(b.wrNeu), tr("gibt es hier nicht"));
            } else if (ist != b.wrNeu) {
                r.zeilen.append({was, anwesenheitText(ist), anwesenheitText(b.wrNeu), {}});
                b.wrVorher = ist;
                dazu(b);
            }
            continue;
        }
        const Starter *s = findeStarter(v, b.starterId);
        const auto g = std::find_if(gesichert.begin(), gesichert.end(), [&](const Starter &x) { return x.id == b.starterId; });
        const QString name = g != gesichert.end() ? QString::fromStdString(anzeigename(*g))
                             : s                  ? QString::fromStdString(anzeigename(*s))
                                                  : QStringLiteral("#%1").arg(b.starterId);
        if (!s) {
            gehtNicht(name, tr("vorhanden"), tr("gibt es hier nicht"));
            continue;
        }
        if (g != gesichert.end() && andererStarter(*s, *g)) {
            gehtNicht(name, tr("vorhanden"), tr("dieser Eintrag ist hier „%1“").arg(QString::fromStdString(anzeigename(*s))));
            continue;
        }
        // Je Turnier eine Buchung: Scheitert eine, gehen die anderen trotzdem.
        Checkinbuchung einzeln = b;
        std::erase_if(einzeln.startbuch, [&](const Startbuchstand &x) { return startbuchUnveraendert(*s, x, x); });
        einzeln.startbuchVorher.clear();
        for (const Startbuchstand &x : einzeln.startbuch) {
            Startbuchstand ist;
            for (const Startbuchstand &y : s->startbuch)
                if (y.turnierart == x.turnierart && y.startgruppe == x.startgruppe)
                    ist = y;
            r.zeilen.append({tr("%1 · Startbuch %2").arg(name, QString::fromStdString(x.turnierart)),
                             ist.startklasse.empty() ? QString() : tr("%1 Punkte, %2 Platzierungen").arg(ist.punkte).arg(ist.platzierungen),
                             x.startklasse.empty() ? QString() : tr("%1 Punkte, %2 Platzierungen").arg(x.punkte).arg(x.platzierungen), {}});
            einzeln.startbuchVorher.push_back(ist);
        }
        for (const Checkinbuchung::Eintrag &x : b.eintraege) {
            const Turnier *t = findeTurnier(v, x.turnierId);
            const QString was = tr("%1 · %2").arg(name, t ? turnierTitel(*t) : tr("Turnier %1").arg(x.turnierId));
            const QString soll = x.ruecknahme ? tr("Nachmeldung zurückgenommen") : x.nachmeldung ? tr("nachgemeldet") : anwesenheitText(x.neu);
            if (!t) {
                gehtNicht(was, soll, tr("das Turnier gibt es hier nicht"));
                continue;
            }
            const Meldung *m = meldungVon(*t, b.starterId);
            if (!m || x.nachmeldung || x.ruecknahme) // kombiniert: steht im führenden Turnier
                m = meldungZu(v, *t, b.starterId);
            const bool gemeldet = m && m->status != Meldestatus::Abgemeldet;
            const bool erfuellt = x.ruecknahme ? !gemeldet : gemeldet && (x.nachmeldung || m->anwesenheit == x.neu);
            if (erfuellt && einzeln.startbuch.empty())
                continue;
            if (!erfuellt)
                r.zeilen.append({was, gemeldet ? anwesenheitText(m->anwesenheit) : QString(), soll, {}});
            einzeln.eintraege = {x};
            if (gemeldet && !x.ruecknahme)
                einzeln.eintraege.front().vorher = m->anwesenheit;
            dazu(einzeln);
            einzeln.startbuch.clear(); // nur einmal
            einzeln.startbuchVorher.clear();
        }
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
        const auto g = std::find_if(gesichert.begin(), gesichert.end(), [&](const Starter &x) { return x.id == z.starterId; });
        const QString name = g != gesichert.end() ? QString::fromStdString(anzeigename(*g))
                             : s                  ? QString::fromStdString(anzeigename(*s))
                                                  : QStringLiteral("#%1").arg(z.starterId);
        const QString betrag = QString::fromStdString(betragText(z.betrag));
        bool neu = false;
        QString grund;
        if (s && g != gesichert.end() && andererStarter(*s, *g))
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

QList<Pruefunterschied> vergleicheMitStand(const Veranstaltung &v, const GesicherteEingabe &e)
{
    QList<Pruefunterschied> aus;
    if (!e.lesbar())
        return aus;
    if (const auto id = netz::turnierAusBereich(e.bereich)) {
        const Turnier *t = findeTurnier(v, *id);
        if (!t) {
            aus.append({tr("Turnier"), {}, elementName(e.stand), tr("gibt es nicht mehr – nicht übernehmbar")});
            return aus;
        }
        if (!e.nurTeam)
            vergleicheObjekte(turnierNachJson(*t), e.stand, aus, false);
        for (const Teameingabe &x : teamsAus(e.starter)) {
            Veranstaltung danach = v;
            const auto offen = uebernimmTeamaenderung(danach, x.team, ohneVergleich(x.aenderung));
            const Starter *hier = findeStarter(v, x.team.id), *dann = findeStarter(danach, x.team.id);
            const QString alt = hier ? aktiveText(*hier) : QString(), neu = aktiveText(dann ? *dann : x.team);
            if (alt != neu || !offen.empty()) {
                QStringList l;
                for (const std::string &o : offen)
                    l << QString::fromStdString(o);
                aus.append({tr("%1 · Aktive (* aufgestellt)").arg(QString::fromStdString(anzeigename(x.team))), alt, neu,
                            l.isEmpty() ? QString() : tr("nicht möglich: %1").arg(l.join(QStringLiteral("; ")))});
            }
        }
        return aus;
    }
    if (e.bereich == kPruefCheckin)
        return gleicheCheckinsAb(v, e).zeilen;
    if (e.bereich == kPruefStartgeld)
        return offeneZahlungen(v, e).zeilen;
    const QJsonObject jetzt = kopfteil(v, e.bereich);
    if (e.bereich == kSperreTurniere) {
        // Reihenfolge als Namen; neue Turniere der Sicherung einzeln.
        const QJsonObject neu = e.stand.value(QStringLiteral("neu")).toObject();
        auto namen = [&](const QJsonArray &ids) {
            QStringList l;
            for (const QJsonValue &w : ids) {
                const Turnier *t = findeTurnier(v, w.toInt());
                l << (t ? QString::fromStdString(t->titel) : elementName(neu.value(QString::number(w.toInt())).toObject()));
            }
            return l.join(QStringLiteral(" · "));
        };
        const QJsonArray idsJetzt = jetzt.value(QStringLiteral("turnierIds")).toArray();
        const QJsonArray idsGes = e.stand.value(QStringLiteral("turnierIds")).toArray();
        QSet<int> gesichert;
        for (const QJsonValue &w : idsGes)
            gesichert.insert(w.toInt());
        if (idsJetzt != idsGes)
            aus.append({tr("Reihenfolge"), namen(idsJetzt), namen(idsGes), {}});
        for (const QJsonValue &w : idsGes) {
            const int id = w.toInt();
            const QJsonObject t = neu.value(QString::number(id)).toObject();
            const Turnier *da = findeTurnier(v, id);
            if (!da)
                aus.append({tr("Turnier %1").arg(elementName(t)), {}, tr("vorhanden"), tr("wird angelegt")});
            else if (!t.isEmpty() && t.value(QStringLiteral("titel")).toString() != QString::fromStdString(da->titel))
                aus.append({tr("Turnier %1").arg(id), QString::fromStdString(da->titel), elementName(t),
                            tr("gibt es schon – bleibt wie aktuell")});
        }
        for (const QJsonValue &w : idsJetzt)
            if (!gesichert.contains(w.toInt()))
                if (const Turnier *t = findeTurnier(v, w.toInt()))
                    aus.append({tr("Turnier %1").arg(QString::fromStdString(t->titel)), tr("vorhanden"), {},
                                tr("bleibt (aus einer Sicherung wird nichts gelöscht)")});
        return aus;
    }
    vergleicheObjekte(jetzt, e.stand, aus, true);
    return aus;
}

QStringList prueflisteVerlust(const Veranstaltung &v, const GesicherteEingabe &e)
{
    const auto id = netz::turnierAusBereich(e.bereich);
    const Turnier *hier = id && e.lesbar() && !e.nurTeam ? findeTurnier(v, *id) : nullptr;
    const auto dort = hier ? gesichertesTurnier(e.stand) : std::nullopt;
    if (!dort)
        return {};
    using Zettel = std::tuple<std::string, int, int>; // Tanz, Wertungsrichter, Startnummer (nur Kreuzsummen und absolute Wertung)
    const auto zettel = [](const Turnier &t, const Runde &r) {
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
    };
    QStringList l;
    for (std::size_t i = 0; i < hier->runden.size(); ++i) {
        const QString name = QString::fromStdString(rundenName(*hier, static_cast<int>(i)));
        if (i >= dort->runden.size()) {
            l << tr("die ganze Runde „%1“").arg(name);
            continue;
        }
        const std::set<Zettel> da = zettel(*dort, dort->runden[i]), jetzt = zettel(*hier, hier->runden[i]);
        if (!std::ranges::includes(da, jetzt))
            l << tr("Wertungen in „%1“").arg(name);
    }
    if (hier->stichrunden.size() > dort->stichrunden.size())
        l << tr("Stichrunden");
    return l;
}

bool wendeGesicherteEingabeAn(Veranstaltung &v, const GesicherteEingabe &e, const QSet<int> &gesperrt, QString *fehler)
{
    auto fehlschlag = [fehler](const QString &t) {
        if (fehler)
            *fehler = t;
        return false;
    };
    if (const QString h = prueflisteHindernis(v, e); !h.isEmpty())
        return fehlschlag(h);
    if (const auto id = netz::turnierAusBereich(e.bereich)) {
        if (gesperrt.contains(*id))
            return fehlschlag(tr("Das Turnier wird gerade an einem anderen Rechner bearbeitet."));
        if (e.nurTeam) { // das Turnier bleibt, wie es inzwischen ist
            for (const Teameingabe &x : teamsAus(e.starter))
                uebernimmTeamaenderung(v, x.team, ohneVergleich(x.aenderung));
            return true;
        }
        QString f;
        const auto t = gesichertesTurnier(e.stand, &f);
        if (!t)
            return fehlschlag(f.isEmpty() ? tr("Der gesicherte Turnierstand ist nicht lesbar.") : f);
        for (const Starter &s : starterAus(e.starter))
            if (!findeStarter(v, s.id))
                v.starter.push_back(s);
        Turnier neu = *t;
        const auto i = std::ranges::find(v.turniere, *id, &Turnier::id);
        if (i != v.turniere.end() && i->ablauf.esvErstellt && neu.ablauf.esvErstellt) { // abgegeben ist womöglich ein anderer Stand
            Veranstaltung danach = v;
            const int index = static_cast<int>(i - v.turniere.begin());
            danach.turniere[static_cast<std::size_t>(index)] = neu;
            neu.ablauf.esvErstellt = esv::erzeugeErgebnis(v, index).daten == esv::erzeugeErgebnis(danach, index).daten;
        }
        esv::ersetzeTurnier(v, neu);
        for (const Teameingabe &x : teamsAus(e.starter))
            uebernimmTeamaenderung(v, x.team, ohneVergleich(x.aenderung)); // was nicht geht, nennt der Vergleich
        return true;
    }
    if (e.bereich == kPruefCheckin) // einzeln buchen, siehe offeneCheckins
        return fehlschlag(tr("Check-ins werden einzeln gebucht."));
    if (e.bereich == kPruefStartgeld) // ebenso, siehe offeneZahlungen
        return fehlschlag(tr("Zahlungen werden einzeln gebucht."));
    QJsonObject teil = e.stand;
    if (e.bereich == kSperreTurniere) {
        // Keine Löschungen aus einer Sicherung: „bekannt“ ist genau die
        // gesicherte Liste, also bleiben alle Turniere, die dort fehlen.
        teil.insert(QStringLiteral("bekannt"), teil.value(QStringLiteral("turnierIds")).toArray());
    }
    Veranstaltung probe = v;
    QString f;
    if (!wendeKopfteilAn(probe, e.bereich, teil, gesperrt, &f))
        return fehlschlag(f);
    v = std::move(probe);
    return true;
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
