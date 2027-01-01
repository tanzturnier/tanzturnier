#include "antwortsprache.h"

#include "kern/begriffe.h"
#include "texte/kernsaetze.h"

#include <QJsonArray>
#include <QSet>

namespace tz {

namespace {

// Freie Titel aus Startgruppe, Klasse und Turnierart („Hauptgruppe C Standard“).
const QSet<QString> kBezeichnungen = {"startgruppe", "startklasse", "turnierart", "turnier"};
// Texte des Programms (kern/satz.h, QSATZ).
const QSet<QString> kSaetze = {"zustand",    "anwesenheit",  "stand",      "grund",     "hinweis", "hinweise",  "aufstieg",
                               "skating",    "runde",        "rundenname", "rundenName", "tanz",   "taenze",    "naechste",
                               "grundlage",  "tanzfolge",    "warnung",      "aufgabe",      "text",       "was",       "ueberschrift", "untertitel"};
const QSet<QString> kZahlen = {"punkte", "tanzpunkte", "tanzplaetze", "summe", "kreuze"};

QJsonValue uebersetze(const QJsonValue &wert, const QString &feld, const QString &darueber);

QJsonObject objekt(QJsonObject o, const QString &darueber)
{
    // Titelbild des Saalmonitors: Name und Ort der Veranstaltung.
    if (o["art"].toString() == QLatin1String("titel"))
        return o;
    for (const QString &feld : o.keys()) {
        const QJsonValue alt = o[feld];
        if (alt.isString() && (feld == QLatin1String("zustand") || feld == QLatin1String("anwesenheit")))
            o[feld + QStringLiteral("De")] = alt;
        // „titel“ meint oben die Veranstaltung, außer im Kopf eines Turniers.
        if (feld == QLatin1String("titel") && alt.isString()) {
            if (!darueber.isEmpty() || o.contains(QStringLiteral("reiter")))
                o[feld] = uebersetze(alt, QStringLiteral("turnier"), {});
            continue;
        }
        o[feld] = uebersetze(alt, feld, darueber);
    }
    return o;
}

QJsonValue uebersetze(const QJsonValue &wert, const QString &feld, const QString &darueber)
{
    if (wert.isObject())
        return objekt(wert.toObject(), feld);
    if (wert.isArray()) {
        QJsonArray a;
        for (const QJsonValue &x : wert.toArray())
            a.append(uebersetze(x, feld, darueber));
        return a;
    }
    if (!wert.isString())
        return wert;
    QString s = wert.toString();
    if (kBezeichnungen.contains(feld))
        return QString::fromStdString(englischeBezeichnung(s.toStdString()));
    if (kZahlen.contains(feld))
        return s.replace(u',', u'.');
    if (feld == QLatin1String("platz") || feld == QLatin1String("platzText")) // „1.–2.“ → „1–2“, „1,5“ → „1.5“
        return s.remove(u'.').replace(u',', u'.');
    // „name“ ist sonst eine Person oder eine Fläche.
    const bool name = feld == QLatin1String("name") && (darueber == QLatin1String("runden") || darueber == QLatin1String("gruppen"));
    return name || kSaetze.contains(feld) ? uebersetzeKernsatz(s) : s;
}

} // namespace

QJsonObject englischeAntwort(const QJsonObject &deutsch) { return objekt(deutsch, {}); }

} // namespace tz
