#include "feed/odf.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <map>
#include <set>

namespace tz {

namespace {

constexpr const char *kQuelle = "TANZTURNIER";

QString competitionCode(const QString &veranstaltung)
{
    QString s = veranstaltung.toUpper();
    s.remove(QRegularExpression(QStringLiteral("[^A-Z0-9]")));
    return s.isEmpty() ? QStringLiteral("LOCAL") : s.left(15);
}

QString turnier(const QString &kennung) { return kennung.section(u'.', 0, 0).toUpper(); } // "T7"

// Kopfstatus; leer = zurückgezogen, dann ohne Inhalt.
QString status(const FeedDokument &d)
{
    const bool rang = d.art == QLatin1String("ranking");
    if (d.status == QLatin1String("live"))
        return rang ? QStringLiteral("PARTIAL") : QStringLiteral("LIVE");
    if (d.status == QLatin1String("unofficial"))
        return rang ? QStringLiteral("PROVISIONAL") : QStringLiteral("UNOFFICIAL");
    return d.status == QLatin1String("withdrawn") ? QString() : d.status.toUpper();
}

QString zahl(const QJsonValue &w) { return QString::number(w.toDouble(), 'g', 12); }

void attribut(QXmlStreamWriter &x, const char *name, const QString &wert)
{
    if (!wert.isEmpty())
        x.writeAttribute(QLatin1String(name), wert);
}

// Gemeinsamer Schluss jedes Nachrichtenkopfs.
void schreibeHerkunft(QXmlStreamWriter &x, const OdfKopf &k)
{
    x.writeAttribute(QStringLiteral("FeedFlag"), k.test ? QStringLiteral("T") : QStringLiteral("P"));
    x.writeAttribute(QStringLiteral("Date"), k.erstellt.toString(QStringLiteral("yyyy-MM-dd")));
    x.writeAttribute(QStringLiteral("Time"), k.erstellt.toString(QStringLiteral("HHmmsszzz")));
    x.writeAttribute(QStringLiteral("LogicalDate"), k.erstellt.addSecs(-3 * 3600).toString(QStringLiteral("yyyy-MM-dd"))); // der Tag endet um 3 Uhr
    x.writeAttribute(QStringLiteral("Source"), QLatin1String(kQuelle));
}

void angabe(QXmlStreamWriter &x, const char *element, const char *code, const QString &pos, const QString &wert)
{
    x.writeStartElement(QLatin1String(element));
    if (qstrcmp(element, "Extension") != 0)
        x.writeAttribute(QStringLiteral("Type"), qstrcmp(element, "ExtendedInfo") == 0 ? QStringLiteral("UI") : QStringLiteral("DI"));
    x.writeAttribute(QStringLiteral("Code"), QLatin1String(code));
    attribut(x, "Pos", pos);
    x.writeAttribute(QStringLiteral("Value"), wert);
    x.writeEndElement();
}

QString nummern(const QJsonArray &a)
{
    QStringList l;
    for (const auto &w : a)
        l << QString::number(w.toInt());
    return l.join(u' ');
}

void schreibeInfos(QXmlStreamWriter &x, const FeedDokument &d)
{
    const QJsonObject wettbewerb = d.inhalt["competition"].toObject(), runde = d.inhalt["round"].toObject();
    x.writeStartElement(QStringLiteral("ExtendedInfos"));
    const auto info = [&](const char *code, const QString &wert, const QString &pos = {}) {
        if (!wert.isEmpty())
            angabe(x, "ExtendedInfo", code, pos, wert);
    };
    info("KIND", runde["kind"].toString().toUpper());
    info("SCORING", runde["scoring"].toString().toUpper());
    if (runde["advance"].toInt() > 0)
        info("ADVANCE", QString::number(runde["advance"].toInt()));
    if (const QJsonArray p = runde["places"].toArray(); p.size() == 2) {
        info("PLACES", QString::number(p[0].toInt()), QStringLiteral("1"));
        info("PLACES", QString::number(p[1].toInt()), QStringLiteral("2"));
    }
    const QJsonArray taenze = d.inhalt["dances"].toArray(), gruppen = d.inhalt["heats"].toArray();
    for (int i = 0; i < taenze.size(); ++i) {
        const QJsonObject t = taenze[i].toObject();
        x.writeStartElement(QStringLiteral("ExtendedInfo"));
        x.writeAttribute(QStringLiteral("Type"), QStringLiteral("UI"));
        x.writeAttribute(QStringLiteral("Code"), QStringLiteral("DANCE"));
        x.writeAttribute(QStringLiteral("Pos"), QString::number(i + 1));
        x.writeAttribute(QStringLiteral("Value"), t["name"].toString());
        if (t["solo"].toBool())
            angabe(x, "Extension", "SOLO", {}, QStringLiteral("Y"));
        const QJsonArray g = gruppen.at(gruppen.size() == 1 ? 0 : i).toArray(); // eine Einteilung kann für alle Tänze gelten
        for (int h = 0; h < g.size(); ++h)
            angabe(x, "Extension", "HEAT", QString::number(h + 1), nummern(g[h].toArray()));
        x.writeEndElement();
    }
    x.writeStartElement(QStringLiteral("SportDescription"));
    x.writeAttribute(QStringLiteral("DisciplineName"), wettbewerb["category"].toString());
    x.writeAttribute(QStringLiteral("EventName"), wettbewerb["title"].toString());
    attribut(x, "SubEventName", runde["name"].toString());
    x.writeAttribute(QStringLiteral("Gender"), QStringLiteral("O"));
    x.writeEndElement();
    x.writeEndElement();
}

void schreibeStarter(QXmlStreamWriter &x, const FeedDokument &d, const QJsonObject &zeile)
{
    const QJsonObject e = zeile["entry"].toObject();
    const QJsonArray personen = e["members"].toArray();
    // Eigene Codes aus Turnier und Startnummer: Verbandsnummern gehen nicht hinaus.
    const QString code = turnier(d.kennung) + u'N' + QString::number(zeile["number"].toInt());
    const QString nation = e["nation"].toString();
    x.writeStartElement(QStringLiteral("Competitor"));
    x.writeAttribute(QStringLiteral("Code"), code);
    x.writeAttribute(QStringLiteral("Type"), e["type"] == QLatin1String("solo") ? QStringLiteral("A") : QStringLiteral("T"));
    x.writeAttribute(QStringLiteral("Bib"), QString::number(zeile["number"].toInt()));
    attribut(x, "Organisation", nation);
    x.writeStartElement(QStringLiteral("Description"));
    x.writeAttribute(QStringLiteral("TeamName"), e["name"].toString());
    if (const QString verein = e["club"].toString(); !verein.isEmpty())
        angabe(x, "ExtendedDescription", "CLUB", {}, verein);
    x.writeEndElement();
    if (!personen.isEmpty()) {
        x.writeStartElement(QStringLiteral("Composition"));
        for (int i = 0; i < personen.size(); ++i) {
            const QJsonObject p = personen[i].toObject();
            const bool nurVorname = !p.contains("family");
            x.writeStartElement(QStringLiteral("Athlete"));
            x.writeAttribute(QStringLiteral("Code"), code + u'A' + QString::number(i + 1));
            x.writeAttribute(QStringLiteral("Order"), QString::number(i + 1));
            x.writeStartElement(QStringLiteral("Description"));
            if (!nurVorname)
                attribut(x, "GivenName", p["given"].toString());
            x.writeAttribute(QStringLiteral("FamilyName"), p[nurVorname ? "given" : "family"].toString());
            x.writeAttribute(QStringLiteral("Gender"), QStringLiteral("X")); // Pflichtfeld, X = ohne Angabe
            x.writeAttribute(QStringLiteral("Organisation"), nation.isEmpty() ? QStringLiteral("XXX") : nation);
            x.writeEndElement();
            x.writeEndElement();
        }
        x.writeEndElement();
    }
    x.writeEndElement();
}

// Je Tanz ein ExtendedResult, darin die Wertungen mit dem Buchstaben des Wertungsrichters.
void schreibeTaenze(QXmlStreamWriter &x, const QJsonObject &zeile, const QJsonArray &richter)
{
    const QJsonArray wertungen = zeile["marks"].toArray();
    QJsonArray werte = zeile[zeile.contains("dancePoints") ? "dancePoints" : "dancePlaces"].toArray();
    if (werte.isEmpty())
        for (const auto &tanz : wertungen) { // Kreuze je Tanz
            int summe = 0;
            for (const auto &w : tanz.toArray())
                summe += w.toInt();
            werte.append(summe);
        }
    if (werte.isEmpty())
        return;
    x.writeStartElement(QStringLiteral("ExtendedResults"));
    for (int i = 0; i < werte.size(); ++i) {
        x.writeStartElement(QStringLiteral("ExtendedResult"));
        x.writeAttribute(QStringLiteral("Type"), QStringLiteral("ER"));
        x.writeAttribute(QStringLiteral("Code"), QStringLiteral("DANCE"));
        x.writeAttribute(QStringLiteral("Pos"), QString::number(i + 1));
        x.writeAttribute(QStringLiteral("Value"), zahl(werte[i]));
        const QJsonArray w = wertungen.at(i).toArray();
        for (int k = 0; k < w.size(); ++k)
            angabe(x, "Extension", "JUDGE", richter.at(k).toString(), zahl(w[k]));
        x.writeEndElement();
    }
    x.writeEndElement();
}

// Startnummer -> Stelle in der Startfolge, nach der Einteilung des ersten Tanzes.
std::map<int, int> startfolge(const FeedDokument &d, const QJsonArray &zeilen)
{
    std::map<int, int> start;
    for (const auto &gruppe : d.inhalt["heats"].toArray().at(0).toArray())
        for (const auto &nr : gruppe.toArray())
            start.emplace(nr.toInt(), static_cast<int>(start.size()) + 1);
    // Wer dort fehlt (nicht ausgelost, zurückgezogen), kommt nach Startnummer dahinter, nie nach dem Ergebnis.
    std::set<int> alle;
    for (const auto &w : zeilen)
        alle.insert(w.toObject()["number"].toInt());
    for (int nr : alle)
        start.emplace(nr, static_cast<int>(start.size()) + 1);
    return start;
}

// Ergebnis oder Ausfall (IRM); `art`: Wertung der Runde, leer in einer Auswahlrunde.
void schreibeWert(QXmlStreamWriter &x, const QJsonObject &z, const QString &art)
{
    if (z.contains("irm")) {
        x.writeAttribute(QStringLiteral("ResultType"), QStringLiteral("IRM"));
        x.writeAttribute(QStringLiteral("IRM"), z["irm"].toString());
    } else if (z.contains("total")) {
        x.writeAttribute(QStringLiteral("ResultType"), art.isEmpty() ? QStringLiteral("RECALLS") : art == QLatin1String("absolute") ? QStringLiteral("POINTS") : QStringLiteral("PLACES"));
        x.writeAttribute(QStringLiteral("Result"), zahl(z["total"]));
    }
}

void schreibeErgebnisse(QXmlStreamWriter &x, const FeedDokument &d, const QJsonArray &zeilen)
{
    std::map<int, int> jeRang, start = startfolge(d, zeilen);
    for (const auto &w : zeilen)
        ++jeRang[w.toObject()["rank"].toInt()];
    const QString art = d.inhalt["round"].toObject()["scoring"].toString();
    int stelle = 0;
    for (const auto &w : zeilen) {
        const QJsonObject z = w.toObject();
        const int nr = z["number"].toInt(), rang = z["rank"].toInt();
        x.writeStartElement(QStringLiteral("Result"));
        if (rang > 0) {
            x.writeAttribute(QStringLiteral("Rank"), QString::number(rang));
            if (jeRang[rang] > 1)
                x.writeAttribute(QStringLiteral("RankEqual"), QStringLiteral("Y"));
        }
        schreibeWert(x, z, art);
        if (z["qualified"].toBool())
            x.writeAttribute(QStringLiteral("QualificationMark"), QStringLiteral("Q"));
        else if (z["redance"].toBool())
            x.writeAttribute(QStringLiteral("QualificationMark"), QStringLiteral("R"));
        else if (z.contains("next"))
            x.writeAttribute(QStringLiteral("QualificationMark"), QStringLiteral("B"));
        x.writeAttribute(QStringLiteral("SortOrder"), QString::number(++stelle));
        if (d.art == QLatin1String("round")) {
            x.writeAttribute(QStringLiteral("StartOrder"), QString::number(start[nr]));
            x.writeAttribute(QStringLiteral("StartSortOrder"), QString::number(start[nr]));
        }
        schreibeTaenze(x, z, d.inhalt["judges"].toArray());
        schreibeStarter(x, d, z);
        x.writeEndElement();
    }
}

} // namespace

QString odfCode(const FeedDokument &d)
{
    const QString kategorie = d.inhalt["competition"].toObject()["category"].toString();
    const QString disziplin = kategorie == QLatin1String("Standard") ? QStringLiteral("STD") : kategorie == QLatin1String("Latin") ? QStringLiteral("LAT") : QString();
    if (disziplin.isEmpty() || (d.art != QLatin1String("round") && d.art != QLatin1String("ranking")))
        return {};
    // Disziplin (3), Geschlecht offen (1), Wettbewerb (18), Phase (4), Einheit (8). „T7“ macht ihn eindeutig.
    const auto fuell = [](const QString &s, int n) { return s.left(n).leftJustified(n, u'-'); };
    QString code = disziplin + u'O' + fuell(turnier(d.kennung), 18);
    if (d.art == QLatin1String("round")) {
        const QString teil = d.kennung.section(u'.', 1);
        const int nr = teil.mid(1).toInt();
        const QString art = d.inhalt["round"].toObject()["kind"].toString();
        // Nach der Stelle, nicht nach dem Namen: „Semi-final“ steht erst fest, wenn das Finale folgt.
        const QString phase = teil.startsWith(u's')                ? QStringLiteral("TIE")
                              : art == QLatin1String("final") ? QStringLiteral("FNL")
                                                              : (nr < 10 ? QStringLiteral("RND%1") : QStringLiteral("RN%1")).arg(nr);
        code += fuell(phase, 4) + QStringLiteral("%1").arg(nr, 4, 10, QLatin1Char('0')) + QStringLiteral("00--");
    }
    return fuell(code, 34);
}

QByteArray odfNachricht(const FeedDokument &d, const QString &code, const OdfKopf &k)
{
    QByteArray aus;
    QXmlStreamWriter x(&aus);
    x.setAutoFormatting(true);
    x.setAutoFormattingIndent(1);
    x.writeStartDocument();
    x.writeStartElement(QStringLiteral("OdfBody"));
    x.writeAttribute(QStringLiteral("CompetitionCode"), competitionCode(k.veranstaltung));
    x.writeAttribute(QStringLiteral("DocumentCode"), code);
    x.writeAttribute(QStringLiteral("DocumentType"), d.art == QLatin1String("ranking") ? QStringLiteral("DT_RANKING") : QStringLiteral("DT_RESULT"));
    x.writeAttribute(QStringLiteral("Version"), QString::number(k.version));
    attribut(x, "ResultStatus", status(d));
    schreibeHerkunft(x, k);
    // Der Gesamtstand nennt nur, wer einen Platz oder Ausfall hat.
    QJsonArray zeilen;
    for (const auto &w : d.inhalt["results"].toArray())
        if (!w.toObject()["competing"].toBool())
            zeilen.append(w);
    if (!zeilen.isEmpty()) { // sonst gilt die Nachricht als zurückgenommen
        x.writeStartElement(QStringLiteral("Competition"));
        x.writeAttribute(QStringLiteral("Gen"), QStringLiteral("OWG2026-GEN-4.6"));
        x.writeAttribute(QStringLiteral("Sport"), QStringLiteral("TANZTURNIER-1"));
        x.writeAttribute(QStringLiteral("Codes"), QStringLiteral("TANZTURNIER-1"));
        schreibeInfos(x, d);
        schreibeErgebnisse(x, d, zeilen);
        x.writeEndElement();
        if (k.berichtigt)
            x.writeTextElement(QStringLiteral("Note"), QStringLiteral("Changed after an official version had been sent."));
    }
    x.writeEndElement();
    x.writeEndDocument();
    return aus;
}

QByteArray odfLebenszeichen(const OdfKopf &k)
{
    QByteArray aus;
    QXmlStreamWriter x(&aus);
    x.writeStartDocument();
    x.writeStartElement(QStringLiteral("OdfBody"));
    x.writeAttribute(QStringLiteral("CompetitionCode"), competitionCode(k.veranstaltung));
    x.writeAttribute(QStringLiteral("DocumentCode"), QStringLiteral("GEN").leftJustified(34, u'-'));
    x.writeAttribute(QStringLiteral("DocumentType"), QStringLiteral("DT_KA"));
    // Steigt im Lauf des logischen Tages, auch über einen Neustart: Sekunden seit 3 Uhr.
    x.writeAttribute(QStringLiteral("Version"), QString::number(1 + k.erstellt.addSecs(-3 * 3600).time().msecsSinceStartOfDay() / 1000));
    schreibeHerkunft(x, k);
    x.writeEndElement();
    x.writeEndDocument();
    return aus;
}

bool istOdfNachrichtVon(const QByteArray &xml, const QString &veranstaltung)
{
    QXmlStreamReader x(xml);
    return x.readNextStartElement() && x.name() == QLatin1String("OdfBody") && x.attributes().value(QLatin1String("Source")) == QLatin1String(kQuelle)
           && x.attributes().value(QLatin1String("CompetitionCode")) == competitionCode(veranstaltung);
}

} // namespace tz
