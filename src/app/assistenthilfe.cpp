#include "assistenthilfe.h"

#include <QFile>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

struct Datei {
    const char *name;
    QStringList titel; // leer = alle Abschnitte
};

const QList<Datei> &kAbschnitte()
{
    static const QList<Datei> d = {
        {"hilfe-turniertag", {}},
        {"eingabemasken", {"Eingabearten", "Tasten", "Prüfungen und Anzeige", "Umstellen während der Runde"}},
        {"digitale-wertung", {"Im Turnierfenster"}},
        {"digi-app", {"Ablauf für Wertungsrichter", "Trainingsmodus", "Digis verwalten (Turnierrechner)"}},
        {"zeitplan", {"Regelprüfung", "Optimieren", "Prognose und Verspätung", "Verschieben mit der Maus", "Vorrat",
                      "Prüfungen beim Ziehen", "Bedienung"}},
        {"personalplanung", {"Bedienung", "Lizenzen", "Zeiten", "Weitere Regeln"}},
        {"veranstaltung-pruefen", {"Bedienung", "Fehler und Hinweise", "Nicht geprüft"}},
        {"drucklisten", {"Inhalt", "Wertungsrichterzettel"}},
        {"tablet-turnierleitung", {"Koppeln", "Bedienung", "Inhalte"}},
        {"saalmonitor", {"Arten", "Schutz vor vorzeitiger Veröffentlichung"}},
        {"videoausgabe", {"Bedienung", "Inhalt", "Ausgabeweg", "SDI mit DeckLink oder UltraStudio", "NDI", "OMT", "Browserquelle für OBS und vMix", "Zweiter Rechner als Reserve", "Key-Farbe und Schärfe", "Automatik ohne Bediener", "Vorlagen", "Flaggen",
                          "Fernsteuerung mit dem Stream Deck", "Bedienseite im Browser", "Schutz vor vorzeitiger Veröffentlichung"}},
        {"testmodus", {"Testmodus", "Demo-Veranstaltung mitten im Turniertag"}},
        {"diagnose", {"Was die Leute vor Ort tun"}},
        {"assistent", {"KI-Assistent", "Was der Assistent sieht und darf", "Einrichten", "Mit ChatGPT verbinden", "Turniere aus der Ausschreibung anlegen", "Eine Vorlage bestellen", "Fragen zur Bedienung stellen", "Wenn etwas nicht geht"}},
    };
    return d;
}

QString gefaltet(QString s)
{
    s = s.toLower();
    return s.replace(QChar(u'ä'), QLatin1String("ae")).replace(QChar(u'ö'), QLatin1String("oe")).replace(QChar(u'ü'), QLatin1String("ue")).replace(QChar(u'ß'), QLatin1String("ss"));
}

// Wortstämme: Endungen weg, damit „Runden“ auch „Runde“ findet; Fragewörter weg.
QStringList stichwoerter(const QString &s)
{
    static const QSet<QString> egal = {
        QStringLiteral("warum"), QStringLiteral("wieso"), QStringLiteral("wie"), QStringLiteral("was"), QStringLiteral("wo"), QStringLiteral("wann"), QStringLiteral("wer"), QStringLiteral("kann"),
        QStringLiteral("ich"), QStringLiteral("man"), QStringLiteral("der"), QStringLiteral("die"), QStringLiteral("das"), QStringLiteral("den"), QStringLiteral("dem"), QStringLiteral("des"),
        QStringLiteral("ein"), QStringLiteral("eine"), QStringLiteral("einen"), QStringLiteral("einem"), QStringLiteral("einer"), QStringLiteral("und"), QStringLiteral("oder"), QStringLiteral("nicht"),
        QStringLiteral("ist"), QStringLiteral("sind"), QStringLiteral("geht"), QStringLiteral("mit"), QStringLiteral("von"), QStringLiteral("zu"), QStringLiteral("zum"), QStringLiteral("zur"),
        QStringLiteral("im"), QStringLiteral("in"), QStringLiteral("am"), QStringLiteral("an"), QStringLiteral("auf"), QStringLiteral("fuer"), QStringLiteral("bei"), QStringLiteral("mein"),
        QStringLiteral("meine"), QStringLiteral("mir"), QStringLiteral("es"), QStringLiteral("sich"), QStringLiteral("laesst"), QStringLiteral("muss"), QStringLiteral("aus"), QStringLiteral("nach"),
        QStringLiteral("tanzturnier"), QStringLiteral("programm")};
    static const QRegularExpression trenner(QStringLiteral("[^\\p{L}\\p{N}]+"));
    QStringList l;
    for (QString w : gefaltet(s).split(trenner, Qt::SkipEmptyParts)) {
        if (w.size() < 2 || egal.contains(w))
            continue;
        for (const char *ende : {"en", "er", "es", "em", "e", "n", "s"})
            if (w.size() - qsizetype(qstrlen(ende)) >= 4 && w.endsWith(QLatin1String(ende))) {
                w.chop(qsizetype(qstrlen(ende)));
                break;
            }
        if (!l.contains(w) && l.size() < 12)
            l << w;
    }
    return l;
}

struct Bestand {
    QList<Hilfeabschnitt> liste;
    QStringList fehlend;
};

// Zerlegt eine Anleitung in ihre freigegebenen Abschnitte.
void lies(const Datei &d, Bestand &x)
{
    static const QRegularExpression kopf(QStringLiteral("^#{1,6} (.+)$"));
    const QString name = QLatin1String(d.name);
    QFile f(QStringLiteral(":/hilfe/%1.md").arg(name));
    if (!f.open(QIODevice::ReadOnly)) {
        x.fehlend << name;
        return;
    }
    QStringList offen = d.titel;
    QString anleitung;
    Hilfeabschnitt a;
    bool nimm = false, code = false;
    int nr = 0;
    const auto fertig = [&] {
        a.text = a.text.trimmed();
        if (nimm && !a.text.isEmpty())
            x.liste << a;
    };
    for (const QString &zeile : QString::fromUtf8(f.readAll()).split(u'\n')) {
        if (zeile.startsWith(QLatin1String("```")))
            code = !code;
        // Jede Überschrift beginnt einen eigenen Abschnitt, damit kein technischer Unterabschnitt mitkommt.
        if (const auto m = kopf.match(zeile); !code && m.hasMatch()) {
            fertig();
            const QString titel = m.captured(1).trimmed();
            if (anleitung.isEmpty())
                anleitung = titel;
            nimm = d.titel.isEmpty() || offen.removeOne(titel);
            a = {QStringLiteral("%1#%2").arg(name).arg(++nr), anleitung, titel, {}};
            continue;
        }
        a.text += zeile + u'\n';
    }
    fertig();
    for (const QString &t : std::as_const(offen))
        x.fehlend << name + QStringLiteral(": ") + t;
}

const Bestand &bestand()
{
    static const Bestand b = [] {
        Bestand x;
        for (const Datei &d : kAbschnitte())
            lies(d, x);
        return x;
    }();
    return b;
}

} // namespace

const QList<Hilfeabschnitt> &hilfeabschnitte() { return bestand().liste; }
QStringList fehlendeHilfeabschnitte() { return bestand().fehlend; }

const Hilfeabschnitt *hilfeabschnitt(const QString &kennung)
{
    for (const Hilfeabschnitt &a : hilfeabschnitte())
        if (a.kennung == kennung)
            return &a;
    return nullptr;
}

namespace {

// Seltene Wörter zählen mehr: „Runde“ steht fast überall, „Kopplungscode“ kaum.
QList<double> gewichte(const QStringList &w, const QList<QString> &texte, const QList<QString> &titel)
{
    QList<double> gewicht;
    for (const QString &x : w) {
        qsizetype in = 0;
        for (qsizetype i = 0; i < texte.size(); ++i)
            in += texte[i].contains(x) || titel[i].contains(x);
        gewicht << (in ? std::log(1.0 + double(texte.size()) / double(in)) : 0.0);
    }
    return gewicht;
}

QJsonObject fundstelle(const Hilfeabschnitt &a, qsizetype stelle)
{
    // Die Stelle stammt aus dem gefalteten Text und liegt durch die Umlaute etwas zu weit hinten.
    const qsizetype ab = std::max<qsizetype>(0, std::min(stelle, a.text.size()) - 90);
    QString s = a.text.mid(ab, 240).simplified();
    return {{"abschnitt", a.kennung}, {"anleitung", a.anleitung}, {"titel", a.titel}, {"ausschnitt", (ab ? QStringLiteral("… ") : QString()) + s + QStringLiteral(" …")}};
}

} // namespace

QJsonArray sucheHilfe(const QString &worte)
{
    const QStringList w = stichwoerter(worte);
    struct Treffer {
        double wert;
        const Hilfeabschnitt *a;
        qsizetype stelle;
    };
    QList<Treffer> t;
    QList<QString> texte, titel;
    for (const Hilfeabschnitt &a : hilfeabschnitte()) {
        texte << gefaltet(a.text);
        titel << gefaltet(a.anleitung + u' ' + a.titel);
    }
    const QList<double> gewicht = gewichte(w, texte, titel);
    for (qsizetype i = 0; i < texte.size(); ++i) {
        double wert = 0;
        qsizetype stelle = -1;
        double bestes = 0;
        for (qsizetype k = 0; k < w.size(); ++k) {
            const qsizetype n = texte[i].count(w[k]);
            if (n && gewicht[k] > bestes) {
                bestes = gewicht[k];
                stelle = texte[i].indexOf(w[k]);
            }
            const double laenge = 0.5 + double(texte[i].size()) / 3000.0;
            wert += gewicht[k] * ((n ? 1.0 + double(n) / (double(n) + 2.0 * laenge) : 0.0) + (titel[i].contains(w[k]) ? 1.5 : 0.0));
        }
        if (hilfeabschnitte()[i].kennung.startsWith(QLatin1String("hilfe-turniertag")))
            wert *= 1.4; // für Anwender geschrieben, die übrigen Dateien nur zum Teil
        if (wert > 0)
            t << Treffer{wert, &hilfeabschnitte()[i], std::max<qsizetype>(0, stelle)};
    }
    std::stable_sort(t.begin(), t.end(), [](const Treffer &a, const Treffer &b) { return a.wert > b.wert; });
    QJsonArray l;
    for (const Treffer &x : t.mid(0, 6))
        l.append(fundstelle(*x.a, x.stelle));
    return l;
}

} // namespace tz
