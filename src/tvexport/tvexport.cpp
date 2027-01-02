#include "tvexport/tvexport.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/paarsperre.h"
#include "kern/solofinale.h"
#include "kern/freigabe.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>

#include <algorithm>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

// Ein CSV-Feld nach RFC 4180 maskieren: in Anführungszeichen, wenn es Komma,
// Anführungszeichen oder Zeilenumbruch enthält; enthaltene Anführungszeichen
// verdoppeln.
QString feld(const QString &roh)
{
    if (roh.contains(u',') || roh.contains(u'"') || roh.contains(u'\n') || roh.contains(u'\r')) {
        QString s = roh;
        s.replace(u'"', QStringLiteral("\"\""));
        return u'"' + s + u'"';
    }
    return roh;
}

QString zeile(const QStringList &felder)
{
    QStringList m;
    m.reserve(felder.size());
    for (const QString &f : felder)
        m << feld(f);
    return m.join(u',') + u'\n';
}

// score als %1.2f (Format der Sendergrafik). Negativ/offen = leeres Feld.
QString score(double wert, bool vorhanden)
{
    return vorhanden ? QString::number(wert, 'f', 2) : QString();
}

QString name(const Veranstaltung &v, const Turnier &t, int nr)
{
    const Starter *s = starterMitNummer(v, t, nr);
    return s ? q(anzeigename(*s)) : QString();
}

QString land(const Veranstaltung &v, const Turnier &t, int nr, bool an)
{
    if (!an)
        return {};
    const Starter *s = starterMitNummer(v, t, nr);
    return s ? landName(q(s->verein.nation)) : QString();
}

QString rangText(const Platzbereich &p)
{
    return p.ohnePlatz() ? QString() : QString::number(p.von);
}

// Kreuzsumme, bei absoluter Wertung Punkte (der Rangschlüssel hält Tausendstel).
double scoreWert(const Turnier &t, const Ergebniszeile &z)
{
    const bool ajs = z.letzteRunde >= 0 && z.letzteRunde < static_cast<int>(t.runden.size())
                     && istAjsRunde(t.runden[static_cast<std::size_t>(z.letzteRunde)])
                     && !ajsMitSkating(t.runden[static_cast<std::size_t>(z.letzteRunde)].ajs.regeln); // AJS 24 zählt Kreuze
    return ajs ? z.kreuze / 1000.0 : static_cast<double>(z.kreuze);
}

// Erste Runde, deren Wertungen nach einer Korrektur nicht mehr zum nächsten Feld passen; -1 = keine.
int gepruefteRunde(const Veranstaltung &v, const Turnier &t)
{
    for (int ri = 0; ri + 1 < static_cast<int>(t.runden.size()); ++ri)
        if (!folgefeldWarnung(t, ri, regelnDesTurniers(v, t)).empty())
            return ri;
    return -1;
}

// Dateiinhalt für data.csv/results.csv aus Ergebniszeilen bauen. `mitQual`
// erzeugt zusätzlich die Spalte qual (results.csv).
QByteArray standDatei(const Veranstaltung &v, const Turnier &t,
                      const std::vector<Ergebniszeile> &zeilen, const TvExportOptionen &o,
                      bool mitQual)
{
    // Sichtung (TAF F.2.8.10): in „rank“ die Klasse, nie Punkte; vor dem Abschluss nichts von beidem.
    const bool sichtung = istSichtung(t);
    const std::map<int, std::string> klassen = sichtung && freigabestand(t).ergebnisFertig && gepruefteRunde(v, t) < 0 ? sichtungsklassen(t) : std::map<int, std::string>();
    QString s = mitQual ? QStringLiteral("start number,rank,name,country,score,qual,disqualified\n")
                        : QStringLiteral("start number,rank,name,country,score,disqualified\n"); // R2-AG-5: eigenes Feld
    for (const Ergebniszeile &z : zeilen) {
        const auto klasse = klassen.find(z.startnummer);
        const bool platziert = sichtung ? klasse != klassen.end() : z.status == Ergebnisstatus::Platziert && !z.platz.ohnePlatz();
        QStringList f;
        f << QString::number(z.startnummer)
          << (!sichtung ? rangText(z.platz) : platziert ? q(klasse->second) : QString())
          << name(v, t, z.startnummer)
          << land(v, t, z.startnummer, o.land)
          << score(scoreWert(t, z), z.kreuze >= 0 && !sichtung);
        if (mitQual)
            f << (platziert ? QStringLiteral("1") : QStringLiteral("0"));
        f << (z.status == Ergebnisstatus::Disqualifiziert ? QStringLiteral("D") : QString());
        s += zeile(f);
    }
    return s.toUtf8();
}

// Endergebnis-Datei (final/results.csv): Reihenfolge und Summe aus dem Skating
// der Endrunde `r`. score = Platzsumme des Skatings.
QByteArray endrundenDatei(const Veranstaltung &v, const Turnier &t, const Runde &r,
                          const Endrundenauswertung &e, const Gesamtergebnis &g,
                          const TvExportOptionen &o)
{
    QString s = QStringLiteral("start number,rank,name,country,score,qual,disqualified\n"); // R2-AG-5
    for (const Ergebniszeile &z : g.zeilen) {
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
        if (it == r.startnummern.end())
            continue;
        const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
        const bool summeDa = i < e.ergebnis.plaetze.size();
        const bool platziert = z.status == Ergebnisstatus::Platziert && !z.platz.ohnePlatz();
        QStringList f;
        f << QString::number(z.startnummer)
          << rangText(z.platz)
          << name(v, t, z.startnummer)
          << land(v, t, z.startnummer, o.land)
          << score(summeDa ? static_cast<double>(e.ergebnis.plaetze[i].summe) : 0.0, summeDa)
          << (platziert ? QStringLiteral("1") : QStringLiteral("0"));
        f << (z.status == Ergebnisstatus::Disqualifiziert ? QStringLiteral("D") : QString());
        s += zeile(f);
    }
    return s.toUtf8();
}

QByteArray starterDatei(const Veranstaltung &v, const Turnier &t, const TvExportOptionen &o)
{
    QString s = QStringLiteral("start number,name,country\n");
    const bool verdeckt = startnummernVerdeckt(v, t);
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet)
            continue;
        QStringList f;
        f << (verdeckt ? QString() : QString::number(m.startnummer)) // R2-DTV-1
          << name(v, t, m.startnummer)
          << land(v, t, m.startnummer, o.land);
        s += zeile(f);
    }
    return s.toUtf8();
}

// XML-Variante (Couples/Heats) der Sendergrafik (data.xml).
QByteArray xmlDatei(const Veranstaltung &v, const Turnier &t)
{
    auto esc = [](const QString &x) {
        QString s = x;
        s.replace(u'&', QStringLiteral("&amp;")).replace(u'<', QStringLiteral("&lt;")).replace(u'"', QStringLiteral("&quot;"));
        return s;
    };
    QString s = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Data>\n<Couples>\n");
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet)
            continue;
        s += QStringLiteral("<Couple Name=\"%1\" Number=\"%2\"/>\n")
                 .arg(esc(name(v, t, m.startnummer)),
                      startnummernVerdeckt(v, t) ? QString() : QString::number(m.startnummer)); // R2-DTV-1
    }
    s += QStringLiteral("</Couples>\n<Heats>\n");
    // Heats der zuletzt getanzten Runde je Tanz aus der Auslosung.
    if (!t.runden.empty()) {
        const int geprueft = gepruefteRunde(v, t); // R4-MP-1: das Feld danach bleibt zurück
        const Runde &r = geprueft >= 0 ? t.runden[static_cast<std::size_t>(geprueft)] : t.runden.back();
        const auto &taenze = effektiveTaenze(t, r);
        const auto &g = r.auslosung.gruppen;
        for (std::size_t d = 0; d < g.size(); ++d) {
            const QString tanz = d < taenze.size() ? q(taenze[d]) : QString();
            for (const auto &gruppe : g[d]) {
                QStringList nrn;
                for (int nr : gruppe)
                    nrn << QString::number(nr);
                s += QStringLiteral("<Heat Dance=\"%1\" Couples=\"%2\"/>\n").arg(esc(tanz), nrn.join(u' '));
            }
            if (istSolotanz(t, r, static_cast<int>(d))) { // „Revised Format“: danach alle gemeinsam
                QStringList alle;
                for (int nr : r.startnummern)
                    alle << QString::number(nr);
                s += QStringLiteral("<Heat Dance=\"%1\" Couples=\"%2\"/>\n").arg(esc(tanz), alle.join(u' '));
            }
        }
    }
    s += QStringLiteral("</Heats>\n</Data>\n");
    return s.toUtf8();
}

// Dateien zur zuletzt getanzten Runde; nach dem Endergebnis auch die der Endrunde.
// `geprueft`: erste Runde, deren Wertungen nicht mehr zum nächsten Feld passen, -1 = keine.
void planeLetzteRunde(const Veranstaltung &v, const Turnier &t, int geprueft, bool ergebnisFertig, const Gesamtergebnis &g,
                      const TvExportOptionen &o, TvExportPlan &plan, const QString &basis)
{
    const Runde &letzte = geprueft >= 0 ? t.runden[static_cast<std::size_t>(geprueft)] : t.runden.back(); // das Feld danach bleibt zurück
    std::vector<Ergebniszeile> aktuell;
    for (const Ergebniszeile &z : g.zeilen)
        if (std::find(letzte.startnummern.begin(), letzte.startnummern.end(), z.startnummer) != letzte.startnummern.end())
            aktuell.push_back(z);
    plan.dateien[basis + QStringLiteral("current/data.csv")] = standDatei(v, t, aktuell, o, false);

    if (ergebnisFertig && istSichtung(t))
        plan.dateien[basis + QStringLiteral("final/results.csv")] = standDatei(v, t, aktuell, o, true);
    else if (ergebnisFertig)
        if (const Endrundenauswertung e = werteEndrundeImTurnier(t, letzte); e.auswertbar)
            plan.dateien[basis + QStringLiteral("final/results.csv")] = endrundenDatei(v, t, letzte, e, g, o);
}

void planeTurnier(const Veranstaltung &v, const Turnier &eigenes, const TvExportOptionen &o,
                  TvExportPlan &plan)
{
    const QString basis = QStringLiteral("turnier-%1/").arg(eigenes.id);
    // Gemeinsam getanzt: Mit dem Endergebnis bekommt jedes Turnier seine Paare und Plätze (TSO F I 7.1.10). Bis dahin
    // steht der gemeinsame Stand beim führenden, das andere hat noch nichts.
    const Turnierendstand ende = endstandDesTurniers(v, eigenes);
    const bool endstand = freigabestand(*ende.getanzt).ergebnisFertig && gepruefteRunde(v, *ende.getanzt) < 0;
    const Turnier &t = endstand ? *ende.getanzt : eigenes;
    Freigabestand stand = freigabestand(t);
    // R4-MP-1 (OP-1): Passt ein Feld nicht mehr, gilt seine Vorrunde wie auf den Seiten und im Feed wieder als offen.
    const int geprueft = gepruefteRunde(v, t);
    if (geprueft >= 0) {
        stand.ergebnisFertig = false;
        if (stand.laufend < 0 || geprueft < stand.laufend)
            stand.laufend = geprueft;
    }
    Gesamtergebnis g = ende.kombiniert && endstand ? ende.ergebnis : freigegebenerStand(t, stand, regelnDesTurniers(v, t));
    if (stand.ergebnisFertig)
        g = nachKlassen(t, std::move(g));

    // overall: alle Zeilen; current: nur Paare der zuletzt getanzten Runde.
    plan.dateien[basis + QStringLiteral("overall/data.csv")] = standDatei(v, t, g.zeilen, o, false);

    if (!t.runden.empty())
        planeLetzteRunde(v, t, geprueft, stand.ergebnisFertig, g, o, plan, basis);

    plan.dateien[basis + QStringLiteral("starters.csv")] = starterDatei(v, eigenes, o);
    if (o.xml)
        plan.dateien[basis + QStringLiteral("data.xml")] = xmlDatei(v, eigenes);

    // Nach „Zurück“ oder „Turnier wieder öffnen“ darf der alte Stand nicht liegen bleiben.
    for (const char *name : {"final/results.csv", "current/data.csv", "data.xml"})
        if (const QString datei = basis + QLatin1String(name); !plan.dateien.contains(datei))
            plan.veraltet << datei;
}

} // namespace

TvExportPlan planeTvExport(const Veranstaltung &alle, const QString &zielordner,
                           const TvExportOptionen &optionen)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    TvExportPlan plan;
    plan.zielordner = zielordner;
    if (zielordner.isEmpty()) {
        plan.fehler << QStringLiteral("Kein Zielordner angegeben.");
        return plan;
    }
    for (const Turnier &t : v.turniere) {
        if (optionen.turnierId != 0 && t.id != optionen.turnierId)
            continue;
        planeTurnier(v, t, optionen, plan);
    }
    return plan;
}

TvExportErgebnis schreibeTvExport(const TvExportPlan &plan)
{
    TvExportErgebnis erg;
    erg.fehler = plan.fehler;
    if (!plan.fehler.isEmpty())
        return erg;
    QDir basis(plan.zielordner);
    if (!basis.exists() && !QDir().mkpath(plan.zielordner)) {
        erg.fehler << QStringLiteral("Zielordner lässt sich nicht anlegen: %1").arg(plan.zielordner);
        return erg;
    }
    for (const QString &name : plan.veraltet) { // zuerst: ein überholtes Ergebnis soll am schnellsten weg
        const QString pfad = basis.filePath(name);
        if (QFile::exists(pfad) && !QFile::remove(pfad))
            erg.fehler << QStringLiteral("Veraltete Datei lässt sich nicht löschen: %1").arg(pfad);
    }
    for (const auto &[name, inhalt] : plan.dateien) {
        const QString pfad = basis.filePath(name);
        if (const QString ordner = QFileInfo(pfad).absolutePath(); !QDir().mkpath(ordner)) {
            erg.fehler << QStringLiteral("Ordner lässt sich nicht anlegen: %1").arg(ordner);
            continue;
        }
        QSaveFile datei(pfad);
        if (!datei.open(QIODevice::WriteOnly) || datei.write(inhalt) != inhalt.size() || !datei.commit()) {
            erg.fehler << QStringLiteral("Datei lässt sich nicht schreiben: %1").arg(pfad);
            continue;
        }
        erg.dateien << name;
    }
    erg.ok = erg.fehler.isEmpty();
    return erg;
}

TvExportErgebnis exportiereTv(const Veranstaltung &v, const QString &zielordner,
                              const TvExportOptionen &optionen)
{
    return schreibeTvExport(planeTvExport(v, zielordner, optionen));
}

QString landName(const QString &nation)
{
    if (nation.isEmpty())
        return {};
    // WDSF-/IOC-Codes der im Tanzsport häufigen Nationen → englischer Name.
    // Unbekannt: der Code selbst (nachzuprüfen gegen die Länderliste der Sendergrafik).
    static const std::map<QString, QString> namen = {
        {QStringLiteral("GER"), QStringLiteral("Germany")},
        {QStringLiteral("AUT"), QStringLiteral("Austria")},
        {QStringLiteral("SUI"), QStringLiteral("Switzerland")},
        {QStringLiteral("LIE"), QStringLiteral("Liechtenstein")},
        {QStringLiteral("ITA"), QStringLiteral("Italy")},
        {QStringLiteral("FRA"), QStringLiteral("France")},
        {QStringLiteral("GBR"), QStringLiteral("Great Britain")},
        {QStringLiteral("NED"), QStringLiteral("Netherlands")},
        {QStringLiteral("BEL"), QStringLiteral("Belgium")},
        {QStringLiteral("DEN"), QStringLiteral("Denmark")},
        {QStringLiteral("POL"), QStringLiteral("Poland")},
        {QStringLiteral("CZE"), QStringLiteral("Czech Republic")},
        {QStringLiteral("SVK"), QStringLiteral("Slovakia")},
        {QStringLiteral("RUS"), QStringLiteral("Russia")},
        {QStringLiteral("UKR"), QStringLiteral("Ukraine")},
        {QStringLiteral("USA"), QStringLiteral("USA")},
        {QStringLiteral("CAN"), QStringLiteral("Canada")},
        {QStringLiteral("ESP"), QStringLiteral("Spain")},
        {QStringLiteral("SLO"), QStringLiteral("Slovenia")},
        {QStringLiteral("CRO"), QStringLiteral("Croatia")},
        {QStringLiteral("HUN"), QStringLiteral("Hungary")},
        {QStringLiteral("FIN"), QStringLiteral("Finland")},
        {QStringLiteral("SWE"), QStringLiteral("Sweden")},
        {QStringLiteral("NOR"), QStringLiteral("Norway")},
    };
    const auto it = namen.find(nation);
    return it != namen.end() ? it->second : nation;
}

} // namespace tz
