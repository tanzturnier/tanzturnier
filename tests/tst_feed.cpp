// Ergebnisdaten (src/feed): ein Turnier von der Meldung bis zum Wiederöffnen, mit
// Korrektur, Disqualifikation, geteiltem Platz und Stichrunde. Nach jedem Schritt
// wird jedes Dokument gegen das mitgelieferte JSON-Schema geprüft, und die
// öffentlichen Dateien dürfen nichts verraten, auch nicht über die Version.
#include "feed/feedsender.h"
#include "feed/feedstand.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"
#include "testregelwerk.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QtTest>

using namespace tz;
using namespace Qt::StringLiterals;

namespace {

// So viel JSON-Schema, wie die Datei benutzt. Strenger als das Schema selbst:
// ein Feld, das dort nicht steht, ist ein Fehler, damit nichts ungewollt hinausgeht.
class Schema {
public:
    Schema()
    {
        QFile f(QStringLiteral(TZ_FEED_SCHEMA));
        if (f.open(QIODevice::ReadOnly))
            wurzel_ = QJsonDocument::fromJson(f.readAll()).object();
    }
    QString pruefe(const QJsonObject &dokument) const
    {
        if (wurzel_.isEmpty())
            return QStringLiteral("Schema nicht lesbar");
        const QString art = dokument.contains("documents")          ? QStringLiteral("index")
                            : dokument["status"] == u"withdrawn"_s ? QStringLiteral("withdrawn")
                                                                    : dokument["type"].toString();
        return pruefe(dokument, wurzel_["$defs"][art].toObject(), art);
    }

private:
    QString pruefe(const QJsonValue &w, const QJsonObject &s, const QString &wo) const
    {
        static const QSet<QString> bekannt{"$ref", "description", "type", "const", "enum", "pattern", "format", "minimum", "items", "required", "properties"};
        for (const QString &k : s.keys())
            if (!bekannt.contains(k))
                return wo + QStringLiteral(": Prüfer kennt ") + k + QStringLiteral(" nicht");
        if (const QString r = s["$ref"].toString(); !r.isEmpty())
            return pruefe(w, wurzel_["$defs"][r.section(u'/', -1)].toObject(), wo);
        if (s.contains("const") && w != s["const"])
            return wo + QStringLiteral(": anderer Wert");
        if (s.contains("enum") && !s["enum"].toArray().contains(w))
            return wo + QStringLiteral(": Wert nicht vorgesehen: ") + w.toString();
        const QString typ = s["type"].toString();
        const bool passt = typ.isEmpty() || (typ == u"string" && w.isString()) || (typ == u"boolean" && w.isBool()) || (typ == u"array" && w.isArray())
                           || (typ == u"object" && w.isObject()) || (typ == u"number" && w.isDouble())
                           || (typ == u"integer" && w.isDouble() && w.toDouble() == w.toInt());
        if (!passt)
            return wo + QStringLiteral(": kein ") + typ;
        if (s.contains("minimum") && w.toDouble() < s["minimum"].toDouble())
            return wo + QStringLiteral(": zu klein");
        if (s.contains("pattern") && !QRegularExpression(s["pattern"].toString()).match(w.toString()).hasMatch())
            return wo + QStringLiteral(": Muster verletzt");
        if (w.isArray())
            for (const auto &x : w.toArray())
                if (const QString e = pruefe(x, s["items"].toObject(), wo + QStringLiteral("[]")); !e.isEmpty())
                    return e;
        if (w.isObject()) {
            const QJsonObject o = w.toObject(), felder = s["properties"].toObject();
            for (const auto &x : s["required"].toArray())
                if (!o.contains(x.toString()))
                    return wo + QStringLiteral(": fehlt ") + x.toString();
            for (auto it = o.begin(); it != o.end(); ++it) {
                if (!felder.contains(it.key()))
                    return wo + QStringLiteral(": nicht im Schema: ") + it.key();
                if (const QString e = pruefe(it.value(), felder[it.key()].toObject(), wo + u'.' + it.key()); !e.isEmpty())
                    return e;
            }
        }
        return {};
    }
    QJsonObject wurzel_;
};

Veranstaltung veranstaltung(int paare)
{
    Veranstaltung v;
    v.kennung = "tst-feed";
    v.titel = "Winterpokal";
    v.regelwerk.tso = "2027";
    for (int i = 1; i <= 3; ++i)
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Geheimrichter " + std::to_string(i), {}, ""});
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.turnierart = "Standard";
    t.datum = "2027-03-13";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "DTV-GEHEIM", "WDSF-GEHEIM"};
        s.partnerin = {"Paula" + std::to_string(i), "Muster", "DTV-GEHEIM", ""};
        s.verein = {"TSC Beispiel", "TBW", "GER"};
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        t.meldungen.push_back(m);
    }
    v.turniere = {t};
    return v;
}

Runde runde(Rundenart art, const std::vector<int> &nummern, int weiter)
{
    Runde r;
    r.art = art;
    r.startnummern = nummern;
    r.zuQualifizieren = weiter;
    r.wertungen.assign(2, std::vector<std::vector<int>>(nummern.size(), std::vector<int>(3, 0)));
    r.auslosung.gruppen = {{nummern}};
    return r;
}

using Kreuze = std::vector<std::vector<int>>;
void werte(Runde &r, const Kreuze &walzer, const Kreuze &tango)
{
    r.wertungen = {walzer, tango};
    r.erfassteZettel = {1, 2, 3};
}

Rundenausfall ausfall(int nr, Ausfallart art, int abTanz = 0)
{
    Rundenausfall a;
    a.startnummer = nr;
    a.art = art;
    a.abTanz = abTanz;
    a.begruendung = "Geheimgrund";
    return a;
}

// Ein Empfänger: führt den Zähler fort, prüft jede Datei und merkt sich die letzte Fassung.
struct Empfaenger {
    explicit Empfaenger(FeedZugang z) { o.zugang = z; }
    FeedOptionen o;
    FeedStand stand = FeedStand::neu();
    std::map<QString, QByteArray> dateien;
    QByteArray index;
    QString fehler;

    // Namen der Dokumente, deren Datei sich geändert hat.
    QStringList hole(const Veranstaltung &v)
    {
        static const Schema schema;
        static int minute = 0;
        const QDateTime jetzt = QDateTime(QDate(2027, 3, 13), QTime(10, 0)).addSecs(60 * ++minute);
        // Über die Platte: Der Stand muss einen Neustart überstehen.
        stand = *FeedStand::lies(stand.alsJson());
        const FeedPlan p = stand.fuehreFort(v, o.zugang, feedDokumente(v, o), jetzt, true);
        QStringList neu, neuXml;
        for (const auto &[name, inhalt] : p.dateien) {
            if (name.endsWith(u".xml")) {
                if (const QString e = pruefeXml(inhalt); !e.isEmpty())
                    fehler += name + QStringLiteral(": ") + e + u'\n';
                if (dateien[name] != inhalt)
                    neuXml << name.chopped(4);
                continue;
            }
            if (const QString e = schema.pruefe(QJsonDocument::fromJson(inhalt).object()); !e.isEmpty())
                fehler += name + QStringLiteral(": ") + e + u'\n';
            for (const char *geheim : {"GEHEIM", "Geheim", "Verletz", "injur"})
                if (inhalt.contains(geheim))
                    fehler += name + QStringLiteral(" enthält ") + QLatin1String(geheim) + u'\n';
            if (dateien[name] != inhalt)
                neu << name.chopped(5);
        }
        if (const QString e = schema.pruefe(QJsonDocument::fromJson(p.index).object()); !e.isEmpty())
            fehler += e;
        // Die XML-Nachrichten ändern sich genau mit ihren Dokumenten, sonst verrieten sie etwas.
        QStringList soll = neu;
        soll.removeIf([&](const QString &n) { return !p.dateien.count(n + QStringLiteral(".xml")); });
        if (neuXml != soll)
            fehler += QStringLiteral("XML geändert: ") + neuXml.join(u' ') + QStringLiteral(" statt ") + soll.join(u' ') + u'\n';
        if (neu.isEmpty() != (index == p.index))
            fehler += QStringLiteral("index.json passt nicht zu den Dokumenten\n");
        dateien = p.dateien;
        index = p.index;
        return neu;
    }
    // Datenschutz und Regeln, die das amtliche Schema nicht prüft; mit TZ_ODF_XSD (Pfad zu odf2.xsd) auch
    // dieses. Es liegt wegen seiner Lizenz nicht bei.
    static QString pruefeXml(const QByteArray &xml)
    {
        for (const char *geheim : {"GEHEIM", "Geheim", "Verletz", "injur"})
            if (xml.contains(geheim))
                return QStringLiteral("enthält ") + QLatin1String(geheim);
        QXmlStreamReader x(xml);
        int stelle = 0;
        QStringList codes;
        while (!x.atEnd())
            if (x.readNext() == QXmlStreamReader::StartElement) {
                const auto a = x.attributes();
                if (x.name() == u"OdfBody" && !QRegularExpression(QStringLiteral("^[A-Z0-9.-]{34}$")).match(a.value(u"DocumentCode"_s)).hasMatch())
                    return QStringLiteral("DocumentCode ") + a.value(u"DocumentCode"_s).toString();
                if (x.name() == u"Result" && a.value(u"SortOrder"_s).toInt() != ++stelle)
                    return QStringLiteral("SortOrder nicht lückenlos");
                if (x.name() == u"Competitor" || x.name() == u"Athlete") {
                    if (codes.contains(a.value(u"Code"_s)))
                        return QStringLiteral("Code doppelt");
                    codes << a.value(u"Code"_s).toString();
                }
            }
        if (x.hasError())
            return x.errorString();
        const QString xsd = qEnvironmentVariable("TZ_ODF_XSD");
        if (xsd.isEmpty())
            return {};
        QProcess p;
        p.start(QStringLiteral("xmllint"), {QStringLiteral("--noout"), QStringLiteral("--schema"), xsd, QStringLiteral("-")});
        p.write(xml);
        p.closeWriteChannel();
        return p.waitForFinished() && p.exitCode() == 0 ? QString() : QString::fromUtf8(p.readAllStandardError().left(400));
    }
    QByteArray xml(const char *name) const
    {
        const auto it = dateien.find(QLatin1String(name) + QStringLiteral(".xml"));
        return it == dateien.end() ? QByteArray() : it->second;
    }
    QJsonObject dok(const char *name) const
    {
        const auto it = dateien.find(QLatin1String(name) + QStringLiteral(".json"));
        return it == dateien.end() ? QJsonObject() : QJsonDocument::fromJson(it->second).object();
    }
    // "official 3"
    QString kopf(const char *name) const { return dok(name)["status"].toString() + u' ' + QString::number(dok(name)["version"].toInt()); }
    // Je Zeile "11:3-4 DSQ q".
    QStringList zeilen(const char *name) const
    {
        QStringList l;
        for (const auto &w : dok(name)["results"].toArray()) {
            const QJsonObject z = w.toObject();
            QString s = QString::number(z["number"].toInt()) + u':';
            if (z.contains("rank"))
                s += QString::number(z["rank"].toInt()) + u'-' + QString::number(z["rankTo"].toInt());
            if (z.contains("irm"))
                s += u' ' + z["irm"].toString();
            if (z.contains("qualified"))
                s += z["qualified"].toBool() ? QStringLiteral(" q") : QStringLiteral(" -");
            if (z["redance"].toBool())
                s += QStringLiteral(" r");
            if (z["competing"].toBool())
                s += QStringLiteral(" c");
            l << s;
        }
        return l;
    }
};

const Kreuze kVorWalzer{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 0}, {0, 0, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
const Kreuze kVorTango{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};

} // namespace

class TstFeed : public QObject {
    Q_OBJECT
private slots:
    void turnierdurchlauf();
    void rundeZurueckgenommenUndTurnierGeloescht();
    void hoffnungsrunde();
    void ausfaelleOhneGrund();
    void ohneEinzelwertungen();
    void nurAusdruecklichAbgeschlossen();
    void vortragAllein();
    void gemeinsamGetanzt();
    void formationMitZweiFinals();
    void absoluteWertung();
    void absoluteWertungMitSkating();
    void xmlNachrichten();
    void xmlAbgeschaltet();
    void vorabOhneVerzeichnis();
    void zustandUndNeuanfang();
    void schreiben();
    void fremderOrdner();
    void schemaPruefung();
    void sichtungMitKlassen();
    void titelOhneTurnierform();
};

void TstFeed::turnierdurchlauf()
{
    Veranstaltung v = veranstaltung(8);
    Turnier &t = v.turniere[0];
    Empfaenger saal(FeedZugang::Oeffentlich), regie(FeedZugang::Regie);

    // Nur gemeldet
    QCOMPARE(saal.hole(v), QStringList{"t7.entries"});
    QCOMPARE(saal.kopf("t7.entries"), u"start_list 1"_s);
    QCOMPARE(saal.dok("t7.entries")["entries"].toArray().size(), 8);
    QVERIFY(saal.hole(v).isEmpty());
    // R2-DTV-1: Rangliste vor dem Start öffentlich ohne Startnummern, die Regie sieht sie.
    {
        Veranstaltung w = v;
        w.turniere[0].turnierform = "RLT";
        Empfaenger e(FeedZugang::Oeffentlich), r(FeedZugang::Regie);
        e.hole(w);
        r.hole(w);
        for (const auto &z : e.dok("t7.entries")["entries"].toArray())
            QCOMPARE(z.toObject()["number"].toInt(-1), 0);
        QVERIFY(r.dok("t7.entries")["entries"].toArray()[0].toObject()["number"].toInt() > 0);
    }

    // Vorrunde ausgelost
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    QCOMPARE(saal.hole(v), (QStringList{"t7.entries", "t7.r1.round", "t7.ranking"}));
    QCOMPARE(saal.kopf("t7.r1.round"), u"start_list 1"_s);
    QCOMPARE(saal.dok("t7.r1.round")["round"], (QJsonObject{{"name", "First round"}, {"kind", "recall"}, {"advance", 4}}));
    QCOMPARE(saal.dok("t7.r1.round")["heats"].toArray()[0].toArray()[0].toArray().size(), 8);

    // Erste Wertung: läuft. Danach steht die Fassung still, bis die Folgerunde da ist.
    t.runden[0].wertungen[0][0][0] = 1;
    QCOMPARE(saal.hole(v), QStringList{"t7.r1.round"});
    QCOMPARE(saal.kopf("t7.r1.round"), u"live 2"_s);
    regie.hole(v);
    QVERIFY(!regie.dok("t7.r1.round").contains("embargo")); // sieht noch dasselbe wie alle
    werte(t.runden[0], kVorWalzer, kVorTango);
    t.runden[0].ausfaelle = {ausfall(8, Ausfallart::Disqualifikation)};
    QVERIFY(saal.hole(v).isEmpty());
    QCOMPARE(regie.hole(v), QStringList{"t7.r1.round"});
    QCOMPARE(regie.kopf("t7.r1.round"), u"unofficial 2"_s);
    QVERIFY(regie.dok("t7.r1.round")["embargo"].toBool());
    QCOMPARE(regie.zeilen("t7.r1.round").last(), u"8: DSQ"_s);

    // Endrunde angelegt: Vorrunde frei. 6 und 7 haben kein Kreuz und teilen sich den Platz.
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    QCOMPARE(saal.hole(v), (QStringList{"t7.r1.round", "t7.r2.round", "t7.ranking"}));
    QCOMPARE(saal.kopf("t7.r1.round"), u"official 3"_s);
    QCOMPARE(saal.zeilen("t7.r1.round"), (QStringList{"1: q", "2: q", "3: q", "4: q", "5:5-5 -", "6:6-7 -", "7:6-7 -", "8: DSQ -"}));
    QCOMPARE(saal.zeilen("t7.ranking"), (QStringList{"1: c", "2: c", "3: c", "4: c", "5:5-5", "6:6-7", "7:6-7", "8: DSQ"}));
    // OP-1: Passt das angelegte Feld nicht zu den Wertungen, nennt der Feed niemanden als weiter.
    {
        Veranstaltung w = v;
        w.turniere[0].runden[0].schnitt = 4;
        w.turniere[0].runden[0].beendet = "2026-12-20T10:00:00";
        w.turniere[0].runden[1].startnummern = {1, 2, 3, 5};
        Empfaenger e(FeedZugang::Oeffentlich);
        e.hole(w);
        QVERIFY(!e.zeilen("t7.r1.round").join(u'|').contains(u" q"_s));
        // OP-1: Auch die nächste Runde nennt ihr Feld nicht.
        QVERIFY(e.dok("t7.r2.round").contains("results") && e.dok("t7.r2.round")["results"].toArray().isEmpty());
        // R4-MP-1: Die Rangliste nennt daraus keinen Platz.
        for (const QString &z : e.zeilen("t7.ranking"))
            QVERIFY2(!z.section(u':', 1).contains(QRegularExpression(u"[0-9]"_s)), qPrintable(z));
    }
    const QJsonObject vier = saal.dok("t7.r1.round")["results"].toArray()[3].toObject();
    QCOMPARE(vier["total"].toInt(), 5);
    QCOMPARE(vier["marks"].toArray(), (QJsonArray{QJsonArray{1, 1, 0}, QJsonArray{1, 1, 1}}));
    QCOMPARE(saal.dok("t7.r1.round")["judges"].toArray(), (QJsonArray{"A", "B", "C"}));
    QCOMPARE(vier["entry"].toObject()["members"].toArray()[0], (QJsonObject{{"given", "Paul4"}, {"family", "Probe"}}));

    // Korrektur der Vorrunde: Kreuz gehörte 7 statt 5.
    t.runden[0].wertungen[0][4][2] = 0;
    t.runden[0].wertungen[0][6][2] = 1;
    QCOMPARE(saal.hole(v), (QStringList{"t7.r1.round", "t7.ranking"}));
    QCOMPARE(saal.kopf("t7.r1.round"), u"official 4"_s);
    QCOMPARE(saal.zeilen("t7.ranking").mid(4), (QStringList{"7:5-5", "5:6-7", "6:6-7", "8: DSQ"}));

    // Endrunde läuft, dann fertig gewertet: 1 und 2 gleichauf, 4 disqualifiziert.
    t.runden[1].wertungen[0][0][0] = 1;
    QCOMPARE(saal.hole(v), QStringList{"t7.r2.round"});
    QCOMPARE(saal.kopf("t7.r2.round"), u"live 2"_s);
    regie.hole(v);
    werte(t.runden[1], {{1, 1, 2}, {2, 2, 1}, {3, 3, 3}, {4, 4, 4}}, {{2, 2, 1}, {1, 1, 2}, {3, 3, 3}, {4, 4, 4}});
    t.runden[1].ausfaelle = {ausfall(4, Ausfallart::Disqualifikation)};
    QVERIFY(saal.hole(v).isEmpty());
    QCOMPARE(regie.hole(v), (QStringList{"t7.r2.round", "t7.ranking"}));
    QCOMPARE(regie.zeilen("t7.ranking").mid(0, 4), (QStringList{"1:1-2", "2:1-2", "3:3-3", "4: DSQ"}));
    QVERIFY(regie.dok("t7.ranking")["embargo"].toBool() && regie.dok("t7.r2.round")["embargo"].toBool());

    // Stichrunde um Platz 1: öffentlich nicht zu erkennen, auch nicht nach der Wertung.
    const Stichrundenanlass a = stichrundeUmPlatzEins(t, tso("2027"));
    QVERIFY2(a.moeglich, a.grund.c_str());
    QVERIFY(legeStichrundeAn(t, a, "2027-03-13T18:00:00", "Veranstalter", tso("2027")));
    QVERIFY(saal.hole(v).isEmpty());
    regie.hole(v);
    QCOMPARE(regie.kopf("t7.s1.round"), u"start_list 1"_s);
    QVERIFY(regie.dok("t7.s1.round")["embargo"].toBool());
    QCOMPARE(regie.kopf("t7.ranking").section(u' ', 0, 0), u"live"_s); // Ergebnis wieder offen
    t.stichrunden[0].wertungen = {{{2, 2, 2}, {1, 1, 1}}, {{2, 2, 2}, {1, 1, 1}}};
    t.stichrunden[0].erfassteZettel = {1, 2, 3};
    QVERIFY(saal.hole(v).isEmpty());
    regie.hole(v);
    QCOMPARE(regie.zeilen("t7.ranking").mid(0, 3), (QStringList{"2:1-1", "1:2-2", "3:3-3"}));

    // Abschluss
    schliesseTurnierAb(t, "2027-03-13T18:30");
    QCOMPARE(saal.hole(v), (QStringList{"t7.r2.round", "t7.ranking", "t7.s1.round"}));
    QCOMPARE(saal.kopf("t7.r2.round"), u"official 3"_s);
    QCOMPARE(saal.zeilen("t7.ranking"), (QStringList{"2:1-1", "1:2-2", "3:3-3", "4: DSQ", "7:5-5", "5:6-7", "6:6-7", "8: DSQ"}));
    QCOMPARE(saal.zeilen("t7.s1.round"), (QStringList{"2:1-1", "1:2-2"}));
    QCOMPARE(saal.dok("t7.s1.round")["round"].toObject()["after"], u"t7.r2"_s);
    QCOMPARE(saal.dok("t7.r2.round")["results"].toArray()[0].toObject()["dancePlaces"].toArray().size(), 2);
    regie.hole(v);
    for (const auto &[name, inhalt] : regie.dateien)
        QVERIFY2(!inhalt.contains("embargo"), qPrintable(name));
    QCOMPARE(regie.dateien.size(), saal.dateien.size());

    // Wieder geöffnet: Das Ergebnis verschwindet, die Vorrunde bleibt.
    oeffneTurnierWieder(t, "2027-03-13T18:40", "Geheimgrund");
    QCOMPARE(saal.hole(v), (QStringList{"t7.r2.round", "t7.ranking", "t7.s1.round"}));
    QCOMPARE(saal.kopf("t7.r2.round"), u"live 4"_s);
    QCOMPARE(saal.zeilen("t7.r2.round"), (QStringList{"1:", "2:", "3:", "4:"}));
    QCOMPARE(saal.zeilen("t7.ranking").mid(0, 4), (QStringList{"1: c", "2: c", "3: c", "4: c"}));
    QCOMPARE(saal.kopf("t7.s1.round"), u"withdrawn 2"_s);
    QVERIFY(!saal.dok("t7.s1.round").contains("results"));

    QVERIFY2(saal.fehler.isEmpty(), qPrintable(saal.fehler));
    QVERIFY2(regie.fehler.isEmpty(), qPrintable(regie.fehler));
}

void TstFeed::rundeZurueckgenommenUndTurnierGeloescht()
{
    Veranstaltung v = veranstaltung(8);
    v.turniere.push_back(v.turniere[0]);
    v.turniere[1].id = 9;
    Turnier &t = v.turniere[0];
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    werte(t.runden[0], kVorWalzer, kVorTango);
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    Empfaenger e(FeedZugang::Oeffentlich);
    e.hole(v);
    t.runden.pop_back();
    QCOMPARE(e.hole(v), (QStringList{"t7.r1.round", "t7.r2.round", "t7.ranking"}));
    QCOMPARE(e.kopf("t7.r1.round"), u"live 2"_s);
    QCOMPARE(e.zeilen("t7.r1.round").first(), u"1:"_s);
    QCOMPARE(e.kopf("t7.r2.round"), u"withdrawn 2"_s);
    QVERIFY(e.hole(v).isEmpty()); // einmal genügt
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    e.hole(v);
    QCOMPARE(e.kopf("t7.r2.round"), u"start_list 3"_s);

    // Änderung an einem Turnier lässt das andere in Ruhe; ausgefallen heißt zurückgezogen.
    v.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
    QCOMPARE(e.hole(v), QStringList{"t9.entries"});
    QCOMPARE(e.kopf("t9.entries"), u"withdrawn 2"_s);
    v.turniere.erase(v.turniere.begin());
    e.hole(v);
    for (const auto &[name, inhalt] : e.dateien)
        if (name.endsWith(u".json"))
            QVERIFY2(inhalt.contains("\"withdrawn\""), qPrintable(name));
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

// Steht erst die Hoffnungsrunde, bleibt die Vorrunde zu: Sonst wären die Besten ausgeschieden.
void TstFeed::hoffnungsrunde()
{
    Veranstaltung v = veranstaltung(8);
    Turnier &t = v.turniere[0];
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    werte(t.runden[0], kVorWalzer, kVorTango);
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    Empfaenger e(FeedZugang::Oeffentlich);
    e.hole(v);
    t.runden.push_back(runde(Rundenart::Zwischenrunde, {5, 6, 7, 8}, 1));
    QCOMPARE(e.hole(v), QStringList{"t7.r2.round"});
    QCOMPARE(e.dok("t7.r2.round")["round"].toObject()["kind"], u"redance"_s);
    QCOMPARE(e.zeilen("t7.ranking").filter(u" c"_s).size(), 8);
    werte(t.runden[1], {{1, 1, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}}, {{1, 1, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}});
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4, 5}, 0));
    e.hole(v);
    QCOMPARE(e.kopf("t7.r1.round").section(u' ', 0, 0), u"official"_s);
    QCOMPARE(e.zeilen("t7.r1.round"), (QStringList{"1: q", "2: q", "3: q", "4: q", "5: - r", "6: - r", "7: - r", "8: - r"}));
    QCOMPARE(e.zeilen("t7.r2.round"), (QStringList{"5: q", "6:6-8 -", "7:6-8 -", "8:6-8 -"}));
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

void TstFeed::ausfaelleOhneGrund()
{
    Veranstaltung v = veranstaltung(8);
    Turnier &t = v.turniere[0];
    t.meldungen[7].anwesenheit = Anwesenheit::FehltEntschuldigt;
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7}, 4)};
    werte(t.runden[0], Kreuze(kVorWalzer.begin(), kVorWalzer.end() - 1), Kreuze(kVorTango.begin(), kVorTango.end() - 1));
    t.runden[0].ausfaelle = {ausfall(5, Ausfallart::Verletzung, 1), ausfall(6, Ausfallart::Aufgabe, 1), ausfall(7, Ausfallart::NichtAngetreten)};
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    Empfaenger e(FeedZugang::Oeffentlich);
    e.hole(v);
    QCOMPARE(e.dok("t7.entries")["entries"].toArray()[7].toObject()["irm"], u"DNS"_s);
    QCOMPARE(e.zeilen("t7.r1.round").mid(4), (QStringList{"5:5-5 DNF -", "6:6-6 DNF -", "7: DNS -"})); // 7 ist nie gestartet
    QCOMPARE(e.zeilen("t7.ranking").size(), 6);
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

void TstFeed::ohneEinzelwertungen()
{
    Veranstaltung v = veranstaltung(8);
    Turnier &t = v.turniere[0];
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    werte(t.runden[0], kVorWalzer, kVorTango);
    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    Empfaenger e(FeedZugang::Oeffentlich);
    e.hole(v);
    QVERIFY(e.dok("t7.r1.round").contains("judges"));
    e.o.einzelwertungen = false;
    QCOMPARE(e.hole(v), QStringList{"t7.r1.round"});
    QVERIFY(!e.dateien.at(u"t7.r1.round.json"_s).contains("marks") && !e.dok("t7.r1.round").contains("judges"));
    QCOMPARE(e.dok("t7.r1.round")["results"].toArray()[0].toObject()["total"].toInt(), 6);
    v.titel = "Test: Winterpokal";
    e.hole(v);
    for (const auto &[name, inhalt] : e.dateien)
        if (name.endsWith(u".json"))
            QVERIFY2(QJsonDocument::fromJson(inhalt)["test"].toBool(), qPrintable(name));
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

// Ohne geführten Ablauf gilt anderswo die letzte Wertung als Abschluss. Hier nicht.
void TstFeed::nurAusdruecklichAbgeschlossen()
{
    Veranstaltung v = veranstaltung(8);
    Turnier &t = v.turniere[0];
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 3), runde(Rundenart::Endrunde, {4, 5}, 0), runde(Rundenart::Endrunde, {1, 2, 3}, 0)};
    werte(t.runden[0], kVorWalzer, kVorTango);
    t.runden[1].plaetze.ab = 4;
    t.runden[2].wertungen[0][0][0] = t.runden[1].wertungen[0][0][0] = 1;
    QVERIFY(t.ablauf.zustand == Ablaufzustand::Unbestimmt);
    Empfaenger e(FeedZugang::Oeffentlich);
    e.hole(v);
    QCOMPARE(e.kopf("t7.r3.round"), u"live 1"_s);
    werte(t.runden[2], {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}});
    QVERIFY(e.hole(v).isEmpty());
    werte(t.runden[1], {{1, 1, 1}, {2, 2, 2}}, {{1, 1, 1}, {2, 2, 2}});
    QVERIFY(e.hole(v).isEmpty());
    schliesseTurnierAb(t, "2027-03-13T18:30");
    QCOMPARE(e.hole(v), (QStringList{"t7.r2.round", "t7.r3.round", "t7.ranking"}));
    QCOMPARE(e.zeilen("t7.ranking").mid(0, 5), (QStringList{"1:1-1", "2:2-2", "3:3-3", "4:4-4", "5:5-5"}));
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

// Solo mit Vortrag: tanzt allein wie eine Formation, wird aber gewertet wie ein Paar.
void TstFeed::vortragAllein()
{
    Veranstaltung v = veranstaltung(3);
    for (Starter &s : v.starter)
        s.art = StarterArt::Einzel;
    Turnier &t = v.turniere[0];
    t.turnierart = "JMC";
    t.runden = {runde(Rundenart::Endrunde, {1, 2, 3}, 0)};
    t.runden[0].einzelvortrag = true;
    werte(t.runden[0], {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}});
    schliesseTurnierAb(t, "2027-03-13T18:30");
    Empfaenger e(FeedZugang::Oeffentlich);
    QCOMPARE(e.hole(v), (QStringList{"t7.entries", "t7.r1.round", "t7.ranking"}));
    QCOMPARE(e.zeilen("t7.ranking"), (QStringList{"1:1-1", "2:2-2", "3:3-3"}));
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

// Prüfrunde 2026-12-31, AA-8: Ohne eigenen Titel heißt ein Turnier überall gleich, auch mit Zusatz der Wettbewerbsart; die Turnierform steht nicht im Namen.
void TstFeed::titelOhneTurnierform()
{
    Veranstaltung v = veranstaltung(3);
    Turnier &t = v.turniere[0];
    t.titel.clear();
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierform = "OT";
    Empfaenger e(FeedZugang::Oeffentlich);
    e.hole(v);
    QCOMPARE(e.dok("t7.entries")["competition"].toObject()["title"].toString(), QStringLiteral("Hgr. C Standard"));
    t.wettbewerbsart = "SoloStdLat";
    e.hole(v);
    QCOMPARE(e.dok("t7.entries")["competition"].toObject()["title"].toString(), QStringLiteral("Solo Hgr. C Standard"));
}

// Zwei Turniere, eine Fläche: gemeinsame Plätze, dazu der Platz im eigenen Turnier.
void TstFeed::gemeinsamGetanzt()
{
    Veranstaltung v = veranstaltung(3);
    v.turniere.push_back(v.turniere[0]);
    v.turniere[1].id = 9;
    v.turniere[1].titel.clear();
    v.turniere[1].startgruppe = "Hgr. II";
    v.turniere[1].startklasse = "C";
    v.turniere[0].meldungen.resize(1);
    v.turniere[1].meldungen.erase(v.turniere[1].meldungen.begin());
    const std::string f = kombiniere(v, 7, 9, "Verband", "2027-03-01");
    QVERIFY2(f.empty(), f.c_str());
    Turnier &t = v.turniere[0];
    t.runden = {runde(Rundenart::Endrunde, {1, 2, 3}, 0)};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    werte(t.runden[0], {{2, 2, 2}, {1, 1, 1}, {3, 3, 3}}, {{2, 2, 2}, {1, 1, 1}, {3, 3, 3}});
    Empfaenger e(FeedZugang::Oeffentlich);
    QCOMPARE(e.hole(v), (QStringList{"t7.entries", "t7.r1.round", "t7.ranking"}));
    QVERIFY(!e.dateien.at(u"t7.ranking.json"_s).contains("originRank"));
    QCOMPARE(e.dok("t7.entries")["competition"].toObject()["combinedWith"].toArray(),
             (QJsonArray{QJsonObject{{"code", "t9"}, {"title", "Hgr. II C Standard"}}}));
    schliesseTurnierAb(t, "2027-03-13T18:30");
    e.hole(v);
    QStringList l;
    for (const auto &w : e.dok("t7.ranking")["results"].toArray())
        l << QStringLiteral("%1 %2 %3 %4").arg(w.toObject()["number"].toInt()).arg(w.toObject()["rank"].toInt()).arg(w.toObject()["origin"].toString()).arg(w.toObject()["originRank"].toInt());
    QCOMPARE(l, (QStringList{"2 1 t9 1", "1 2 t7 1", "3 3 t9 2"}));
    QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
}

// Formation: nur die Startliste. Runde mit absoluter Wertung: kein Rundendokument.
// Acht Formationen: Vorrunde mit Mehrheit, dann Kleines und Großes Finale. Beide gelten
// zusammen als offen, auch wenn das Kleine schon gewertet ist.
void TstFeed::formationMitZweiFinals()
{
    Veranstaltung v = veranstaltung(8);
    for (Starter &s : v.starter) {
        s.art = StarterArt::Team;
        s.teamname = "Formation " + std::to_string(s.id);
        s.trainer = "Geheimtrainer";
    }
    v.wertungsrichter.clear();
    Turnier &t = v.turniere[0];
    t.wettbewerbsart = "Formation";
    t.turnierform = "LT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "Regionalliga";
    t.turnierart = "Latein";
    t.taenze = {"Vortrag"};
    t.wertungsrichterIds.clear();
    for (int i = 1; i <= 6; ++i) {
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Geheimrichter", {}, ""});
        t.wertungsrichterIds.push_back(i);
    }
    for (Meldung &m : t.meldungen)
        m.anwesenheit = Anwesenheit::Anwesend;
    const Regelwerk &rw = regelnDesTurniers(v, t);
    std::string f;
    QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
    loseStartfolge(t, 0, 7, "2027-03-13T10:00:00");
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    const auto kreuze = [&](const std::vector<int> &summen) {
        for (std::size_t s = 0; s < summen.size(); ++s)
            for (std::size_t w = 0; w < 6; ++w)
                t.runden[0].wertungen[0][s][w] = static_cast<int>(w) < summen[s];
    };
    const auto zettel = [&](int ri) { t.runden[static_cast<std::size_t>(ri)].erfassteZettel = t.wertungsrichterIds; };
    Empfaenger saal(FeedZugang::Oeffentlich), regie(FeedZugang::Regie);
    QCOMPARE(saal.hole(v), (QStringList{"t7.entries", "t7.r1.round", "t7.ranking"}));
    QCOMPARE(saal.dok("t7.r1.round")["dances"].toArray(), (QJsonArray{QJsonObject{{"name", "Performance"}}}));
    QCOMPARE(saal.dok("t7.r1.round")["heats"].toArray()[0].toArray().size(), 8); // Startfolge, je Auftritt eine
    QCOMPARE(saal.dok("t7.r1.round")["round"].toObject()["advance"].toInt(), 5);
    const QJsonObject eintrag = saal.dok("t7.entries")["entries"].toArray()[0].toObject()["entry"].toObject();
    QCOMPARE(eintrag["type"].toString(), u"team"_s);
    QVERIFY(!eintrag.contains("members"));

    kreuze({6, 6, 5, 4, 4, 3, 1, 1});
    zettel(0);
    saal.hole(v);
    QCOMPARE(saal.kopf("t7.r1.round"), u"live 2"_s);
    QVERIFY2(legeNaechsteRundeAn(t, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
    saal.hole(v);
    regie.hole(v);
    QCOMPARE(saal.zeilen("t7.r1.round"), (QStringList{"1: q", "2: q", "3: q", "4: q", "5: q", "6: -", "7: -", "8: -"}));
    const QJsonArray vor = saal.dok("t7.r1.round")["results"].toArray();
    QCOMPARE(vor[4].toObject()["next"].toString(), u"t7.r3"_s);
    QCOMPARE(vor[5].toObject()["next"].toString(), u"t7.r2"_s);
    QCOMPARE(saal.dok("t7.r2.round")["round"], (QJsonObject{{"name", "B final"}, {"kind", "final"}, {"scoring", "majority"}, {"places", QJsonArray{6, 8}}}));
    QCOMPARE(saal.dok("t7.r3.round")["round"], (QJsonObject{{"name", "A final"}, {"kind", "final"}, {"scoring", "majority"}, {"places", QJsonArray{1, 5}}}));

    // Kleines Finale gewertet: nur die Regie erfährt davon.
    t.runden[1].wertungen[0][0][0] = 2;
    saal.hole(v);
    QCOMPARE(saal.kopf("t7.r2.round"), u"live 2"_s);
    t.runden[1].wertungen = {{{2, 2, 2, 2, 1, 1}, {1, 1, 1, 1, 2, 2}, {3, 3, 3, 3, 3, 3}}};
    zettel(1);
    QVERIFY(saal.hole(v).isEmpty());
    QCOMPARE(regie.hole(v), QStringList{"t7.r2.round"});
    QCOMPARE(regie.dok("t7.r2.round")["status"].toString(), u"unofficial"_s);
    QCOMPARE(regie.dok("t7.r2.round")["results"].toArray()[0].toObject()["number"].toInt(), 7);

    t.runden[2].wertungen = {{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}, {4, 4, 4, 4, 4, 4}, {5, 5, 5, 5, 5, 5}}};
    zettel(2);
    QCOMPARE(saal.hole(v), QStringList{"t7.r3.round"}); // läuft
    QCOMPARE(saal.kopf("t7.r3.round"), u"live 2"_s);
    regie.hole(v);
    const QStringList ende{"1:1-1", "2:2-2", "3:3-3", "4:4-4", "5:5-5", "7:6-6", "6:7-7", "8:8-8"};
    QCOMPARE(regie.zeilen("t7.ranking"), ende);
    QVERIFY(!saal.zeilen("t7.ranking").contains(u"7:6-6"_s));
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    QCOMPARE(saal.hole(v), (QStringList{"t7.r2.round", "t7.r3.round", "t7.ranking"})); // die Vorrunde bleibt
    QCOMPARE(saal.zeilen("t7.ranking"), ende);
    QCOMPARE(saal.zeilen("t7.r2.round"), (QStringList{"7:6-6", "6:7-7", "8:8-8"}));
    QVERIFY2(saal.fehler.isEmpty() && regie.fehler.isEmpty(), qPrintable(saal.fehler + regie.fehler));
}

// Absolute Wertung: Punkte erst mit der Freigabe, nie die Noten der Wertungsrichter.
void TstFeed::absoluteWertung()
{
    Veranstaltung v = veranstaltung(4);
    Turnier &t = v.turniere[0];
    const auto ajs = [](Rundenart art, const std::vector<int> &nummern) {
        Runde r = runde(art, nummern, 0);
        r.verfahren = Wertungsverfahren::Ajs;
        r.wertungen.clear();
        for (const AjsRegeln &g : findeRegelwerk(Verband::WDSF, "2027")->regeln.ajsWeitere)
            if (g.fassung == "3.0")
                r.ajs.regeln = g;
        r.ajs.toleranz = 100;
        r.ajs.gruppen = {{1, 2, 3, 4}, {5, 6, 7, 8}};
        r.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8};
        r.ajs.tanzarten = {AjsTanzart::Solo, AjsTanzart::Gruppe};
        return r;
    };
    for (int i = 4; i <= 8; ++i)
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Geheimrichter", {}, ""});
    const auto noten = [](Runde &r, int nr, int wert) {
        for (int tanz = 0; tanz < 2; ++tanz)
            for (int wr = 1; wr <= 8; ++wr)
                setzeAjsWertung(r.ajs, tanz, nr, wr, wert, tanz == 0 ? wert : -1);
    };
    Empfaenger saal(FeedZugang::Oeffentlich), regie(FeedZugang::Regie);
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.runden = {ajs(Rundenart::Vorrunde, {1, 2, 3, 4})};
    saal.hole(v);
    regie.hole(v);
    QCOMPARE(saal.kopf("t7.r1.round"), u"start_list 1"_s);
    QCOMPARE(saal.dok("t7.r1.round")["round"], (QJsonObject{{"name", "First round"}, {"kind", "recall"}, {"scoring", "absolute"}}));
    QCOMPARE(saal.dok("t7.r1.round")["dances"].toArray()[0].toObject()["solo"].toBool(), true);
    QVERIFY(!saal.dok("t7.r1.round")["dances"].toArray()[1].toObject().contains("solo"));
    noten(t.runden[0], 1, 800);
    saal.hole(v);
    QCOMPARE(saal.kopf("t7.r1.round"), u"live 2"_s);
    noten(t.runden[0], 2, 925);
    noten(t.runden[0], 3, 700);
    noten(t.runden[0], 4, 650);
    const AjsAuswertung probe = werteAjsRunde(t, t.runden[0]);
    QVERIFY2(probe.auswertbar, probe.fehler.empty() ? "unvollständig" : probe.fehler.front().c_str());
    QVERIFY(saal.hole(v).isEmpty());
    QCOMPARE(regie.hole(v), QStringList{"t7.r1.round"});
    QCOMPARE(regie.zeilen("t7.r1.round"), (QStringList{"2:", "1:", "3:", "4:"}));

    const Runde vorher = t.runden[0];
    t.runden.push_back(ajs(Rundenart::Endrunde, {1, 2}));
    saal.hole(v);
    QCOMPARE(saal.zeilen("t7.r1.round"), (QStringList{"2: q", "1: q", "3:3-3 -", "4:4-4 -"}));
    const auto gesamt = [&](const Runde &r, std::size_t i) { return werteAjsRunde(t, r).paare[i].gesamt / 1000.0; };
    const QJsonObject zwei = saal.dok("t7.r1.round")["results"].toArray()[0].toObject();
    QCOMPARE(zwei["total"].toDouble(), gesamt(vorher, 1));
    QVERIFY(zwei["total"].toDouble() > 30 && !zwei.contains("dancePoints") && !zwei.contains("marks")); // Punkte, keine Tausendstel
    QVERIFY(!saal.dok("t7.r1.round").contains("judges"));

    // Finale: 1 gewinnt, 2 gibt nach dem ersten Tanz auf.
    Runde &fin = t.runden[1];
    noten(fin, 1, 900);
    noten(fin, 2, 800);
    fin.ausfaelle = {ausfall(2, Ausfallart::Verletzung, 1)};
    saal.hole(v);
    QCOMPARE(saal.kopf("t7.r2.round"), u"live 2"_s);
    QVERIFY(!saal.dok("t7.r2.round")["results"].toArray()[0].toObject().contains("total"));
    regie.hole(v);
    QCOMPARE(regie.zeilen("t7.ranking").mid(0, 2), (QStringList{"1:1-1", "2:2-2 DNF"}));
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    QCOMPARE(saal.hole(v), (QStringList{"t7.r2.round", "t7.ranking"}));
    const QJsonArray erg = saal.dok("t7.r2.round")["results"].toArray();
    QCOMPARE(erg[0].toObject()["total"].toDouble(), gesamt(t.runden[1], 0));
    QCOMPARE(erg[0].toObject()["dancePoints"].toArray().size(), 2);
    QCOMPARE(erg[1].toObject()["dancePoints"].toArray().size(), 1);
    // Vor der Runde zurückgezogen: keine Punkte statt null Punkte.
    t.runden[1].ausfaelle[0].abTanz = 0;
    saal.hole(v);
    const QJsonObject weg = saal.dok("t7.r2.round")["results"].toArray()[1].toObject();
    QVERIFY(weg["number"].toInt() == 2 && !weg.contains("total") && !weg.contains("dancePoints"));
    QVERIFY2(saal.fehler.isEmpty() && regie.fehler.isEmpty(), qPrintable(saal.fehler + regie.fehler));
}

// AJS 24: Kreuze in der Auswahlrunde, Plätze im Finale. Keine Punkte und nie die Werte der Wertungsrichter.
void TstFeed::absoluteWertungMitSkating()
{
    Veranstaltung v = veranstaltung(4);
    Turnier &t = v.turniere[0];
    const auto ajs = [](Rundenart art, const std::vector<int> &nummern, int weiter) {
        Runde r = runde(art, nummern, weiter);
        r.verfahren = Wertungsverfahren::Ajs;
        r.wertungen.clear();
        r.ajs.regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln.ajs;
        r.ajs.kriterien = 1;
        r.ajs.gruppen = {{1, 2, 3}};
        r.wertungsrichterIds = {1, 2, 3};
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
        return r;
    };
    const auto werte = [](Runde &r, int nr, int wert) {
        for (int tanz = 0; tanz < 2; ++tanz)
            for (int wr = 1; wr <= 3; ++wr)
                setzeAjsWerte(r.ajs, tanz, nr, wr, {wert});
    };
    FeedOptionen o; // auch mit eingeschalteten Einzelwertungen
    o.einzelwertungen = true;
    const auto dok = [&](const char *name) {
        for (const FeedDokument &d : feedDokumente(v, o))
            if (d.name() == QLatin1String(name))
                return d.inhalt;
        return QJsonObject();
    };
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.runden = {ajs(Rundenart::Vorrunde, {1, 2, 3, 4}, 2)};
    werte(t.runden[0], 1, 800);
    werte(t.runden[0], 2, 920);
    werte(t.runden[0], 3, 700);
    werte(t.runden[0], 4, 650);
    t.runden.push_back(ajs(Rundenart::Endrunde, {1, 2}, 0));
    const QJsonObject vor = dok("t7.r1.round");
    QCOMPARE(vor["round"], (QJsonObject{{"name", "First round"}, {"kind", "recall"}, {"advance", 2}}));
    const QJsonArray l = vor["results"].toArray();
    QCOMPARE(l[0].toObject()["total"].toInt(), 6); // 2 Tänze, 3 Wertungsrichter
    QCOMPARE(l[2].toObject()["total"].toInt(), 0);
    QVERIFY(!vor.contains("judges") && !l[0].toObject().contains("marks"));
    // Vor der Runde zurückgezogen: keine Summe statt null Kreuze.
    QVERIFY(l[3].toObject()["number"].toInt() == 4 && l[3].toObject().contains("total"));
    t.runden[0].ausfaelle = {ausfall(4, Ausfallart::NichtAngetreten)};
    const QJsonObject weg = dok("t7.r1.round")["results"].toArray()[3].toObject();
    QVERIFY(weg["number"].toInt() == 4 && !weg.contains("total"));
    t.runden[0].ausfaelle.clear();

    werte(t.runden[1], 1, 850);
    werte(t.runden[1], 2, 900);
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    // AA3-1: Das Programm legt auch bei absoluter Wertung Platzhalter aus Nullen an.
    t.runden[1].wertungen.assign(2, TanzWertungen(2, std::vector<int>(3, 0)));
    const QJsonObject fin = dok("t7.r2.round");
    QCOMPARE(fin["round"].toObject()["scoring"], QJsonValue("skating"));
    const QJsonObject erster = fin["results"].toArray()[0].toObject();
    QCOMPARE(erster["number"].toInt(), 2);
    QCOMPARE(erster["total"].toDouble(), 2.0);
    QCOMPARE(erster["dancePlaces"].toArray(), (QJsonArray{1, 1}));
    QVERIFY(!fin.contains("judges") && !erster.contains("marks") && !erster.contains("dancePoints"));
}

void TstFeed::xmlNachrichten()
{
    Veranstaltung v = veranstaltung(8);
    Turnier &t = v.turniere[0];
    Empfaenger saal(FeedZugang::Oeffentlich), regie(FeedZugang::Regie);
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    saal.hole(v);
    const auto kopf = [](const QByteArray &xml) {
        QXmlStreamReader x(xml);
        x.readNextStartElement();
        const auto a = x.attributes();
        return QStringList{a.value(u"DocumentCode"_s).toString(), a.value(u"DocumentType"_s).toString(), a.value(u"Version"_s).toString(),
                           a.value(u"ResultStatus"_s).toString(), a.value(u"FeedFlag"_s).toString(), a.value(u"CompetitionCode"_s).toString()}.join(u' ');
    };
    QCOMPARE(kopf(saal.xml("t7.r1.round")), u"STDOT7----------------RND1000100-- DT_RESULT 1 START_LIST P TSTFEED"_s);
    QCOMPARE(kopf(saal.xml("t7.ranking")), u"STDOT7---------------------------- DT_RANKING 1 PARTIAL P TSTFEED"_s);
    QVERIFY(!saal.xml("t7.ranking").contains("<Competition")); // noch kein Platz
    QVERIFY(saal.xml("t7.entries").isEmpty());

    werte(t.runden[0], kVorWalzer, kVorTango);
    regie.hole(v);
    QVERIFY(kopf(regie.xml("t7.r1.round")).contains(u"UNOFFICIAL"));
    saal.hole(v);
    QVERIFY(kopf(saal.xml("t7.r1.round")).contains(u" LIVE "));
    QVERIFY(!saal.xml("t7.r1.round").contains("JUDGE") && !saal.xml("t7.r1.round").contains("Result=\""));

    t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
    saal.hole(v);
    const QByteArray vor = saal.xml("t7.r1.round");
    QVERIFY2(vor.contains("<Result ResultType=\"RECALLS\" Result=\"5\" QualificationMark=\"Q\" SortOrder=\"4\" StartOrder=\"4\" StartSortOrder=\"4\">"), vor);
    QVERIFY(vor.contains("<ExtendedResult Type=\"ER\" Code=\"DANCE\" Pos=\"1\" Value=\"2\">") && vor.contains("<Extension Code=\"JUDGE\" Pos=\"C\" Value=\"0\"/>"));
    QVERIFY(vor.contains("Rank=\"6\" RankEqual=\"Y\"") && vor.contains("Rank=\"5\" ResultType"));
    QVERIFY(vor.contains("<Athlete Code=\"T7N4A2\" Order=\"2\">") && vor.contains("GivenName=\"Paula4\" FamilyName=\"Muster\""));
    QVERIFY(!vor.contains("<Note>"));
    QCOMPARE(saal.xml("t7.ranking").count("<Result "), 4); // wer noch tanzt, fehlt
    QVERIFY(kopf(saal.xml("t7.r2.round")).startsWith(u"STDOT7----------------FNL-000200--"));

    // Auch zwei Paare auf demselben Platz sind „gleich“: 7 bekommt ein Kreuz, 6 und 8 teilen sich Platz 7.
    Veranstaltung zwei = v;
    zwei.turniere[0].runden[0].wertungen[1][6][0] = 1;
    Empfaenger y(FeedZugang::Oeffentlich);
    y.hole(zwei);
    QCOMPARE(y.xml("t7.r1.round").count("Rank=\"7\" RankEqual=\"Y\""), 2);

    // Ohne Auslosung ist die Startfolge die der Startnummern, nicht die der Plätze.
    Veranstaltung ohne = v;
    ohne.turniere[0].runden[0].auslosung = {};
    std::swap(ohne.turniere[0].runden[0].wertungen[0][0], ohne.turniere[0].runden[0].wertungen[0][7]);
    std::swap(ohne.turniere[0].runden[0].wertungen[1][0], ohne.turniere[0].runden[0].wertungen[1][7]);
    Empfaenger x(FeedZugang::Oeffentlich);
    x.hole(ohne);
    QXmlStreamReader leser(x.xml("t7.r1.round"));
    int startfolge = 0;
    while (!leser.atEnd())
        if (leser.readNext() == QXmlStreamReader::StartElement) {
            if (leser.name() == u"Result")
                startfolge = leser.attributes().value(u"StartOrder"_s).toInt();
            else if (leser.name() == u"Competitor")
                QCOMPARE(leser.attributes().value(u"Bib"_s).toInt(), startfolge);
        }
    QCOMPARE(startfolge > 0, true);

    // Nach „official“ geändert: mit Hinweis.
    t.runden[0].wertungen[0][4][2] = 0;
    saal.hole(v);
    QVERIFY(saal.xml("t7.r1.round").contains("<Note>") && kopf(saal.xml("t7.r1.round")).contains(u" OFFICIAL "));
    // Zurückgenommen: derselbe Kopf, kein Inhalt.
    t.runden.pop_back();
    saal.hole(v);
    QCOMPARE(kopf(saal.xml("t7.r2.round")), u"STDOT7----------------FNL-000200-- DT_RESULT 2  P TSTFEED"_s);
    QVERIFY(!saal.xml("t7.r2.round").contains("<Competition"));

    v.titel = "TEST: Winterpokal";
    t.turnierart = "Kombination";
    saal.hole(v);
    v.turniere.push_back(v.turniere[0]);
    v.turniere[1].id = 8; // weder Standard noch Latein: keine Nachricht, sonst alles
    saal.fehler.clear();
    saal.hole(v);
    QVERIFY(saal.dateien.count(u"t8.ranking.json"_s) && !saal.dateien.count(u"t8.ranking.xml"_s));
    QVERIFY(kopf(saal.xml("t7.r1.round")).contains(u" T TSTFEED"));
    QVERIFY(!saal.xml("t7.r1.round").contains("<Competition")); // die alte Nachricht ist zurückgenommen
    QVERIFY2(regie.fehler.isEmpty(), qPrintable(regie.fehler));
}

// Beim Abschalten verschwinden die Nachrichten, sonst läse jemand einen alten Stand.
void TstFeed::xmlAbgeschaltet()
{
    Veranstaltung v = veranstaltung(4);
    v.turniere[0].runden = {runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0)};
    QTemporaryDir d;
    FeedStand s = FeedStand::neu();
    const auto schreib = [&](bool xml) {
        FeedPlan p = s.fuehreFort(v, FeedZugang::Oeffentlich, feedDokumente(v), QDateTime::currentDateTime(), xml);
        p.zielordner = d.path();
        p.aufraeumen = true;
        const FeedErgebnis e = schreibeFeed(p);
        return e.ok ? QDir(d.path()).entryList({u"*.xml"_s}, QDir::Files) : QStringList{e.fehler};
    };
    QCOMPARE(schreib(true), (QStringList{"t7.r1.round.xml", "t7.ranking.xml"}));
    QFile fremd(d.filePath(u"t9.ranking.xml"_s));
    QVERIFY(fremd.open(QIODevice::WriteOnly) && fremd.write("<OdfBody CompetitionCode=\"ANDERE\"/>") > 0);
    fremd.close();
    QCOMPARE(schreib(false), QStringList{"t9.ranking.xml"}); // fremde bleibt
    // Fremde Nachricht gleichen Namens: nicht überschreiben, auch neben eigenen Daten.
    QVERIFY(fremd.copy(d.filePath(u"t7.ranking.xml"_s)));
    QCOMPARE(schreib(true).size(), 1);
    QFile da(d.filePath(u"t7.ranking.xml"_s));
    QVERIFY(da.open(QIODevice::ReadOnly) && da.readAll().contains("ANDERE"));
    da.close();
    QVERIFY(da.remove());
    QVERIFY(QFile::remove(d.filePath(u"index.json"_s)));
    QCOMPARE(schreib(true).size(), 1);
    QVERIFY(!QFile::exists(d.filePath(u"t7.ranking.xml"_s)));
}

// Vorabdaten ohne index.json (Abbruch, von Hand gelöscht) dürfen nicht unter einen öffentlichen Ordner geraten.
void TstFeed::vorabOhneVerzeichnis()
{
    Veranstaltung v = veranstaltung(4);
    v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere[0].runden = {runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0)};
    werte(v.turniere[0].runden[0], {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}});
    QTemporaryDir d;
    const QString regie = d.filePath(u"regie"_s);
    FeedStand s = FeedStand::neu();
    FeedOptionen o;
    o.zugang = FeedZugang::Regie;
    FeedPlan p = s.fuehreFort(v, o.zugang, feedDokumente(v, o), QDateTime::currentDateTime(), true);
    p.zielordner = regie;
    p.aufraeumen = true;
    // Abbruch: Eine Datei lässt sich nicht schreiben. Der Zugang steht trotzdem schon fest.
    QVERIFY(QDir().mkpath(regie + u"/t7.r1.round.json"_s));
    QVERIFY(!schreibeFeed(p).ok);
    QVERIFY(!feedOrdnerBelegt(regie, u"tst-feed"_s, u"public"_s).isEmpty());
    QVERIFY(QDir(regie).rmdir(u"t7.r1.round.json"_s));
    QVERIFY(schreibeFeed(p).ok);
    QVERIFY(QFile::remove(regie + u"/index.json"_s));
    for (const QString &wo : {d.path(), regie, regie + u"/web"_s})
        QVERIFY2(!feedOrdnerBelegt(wo, u"tst-feed"_s, u"public"_s).isEmpty(), qPrintable(wo));
    for (const QString &name : QDir(regie).entryList({u"*.json"_s}, QDir::Files)) // nur XML übrig
        QVERIFY(QFile::remove(regie + u'/' + name));
    QVERIFY(!feedOrdnerBelegt(d.path(), u"tst-feed"_s, u"public"_s).isEmpty());
}

void TstFeed::zustandUndNeuanfang()
{
    const Veranstaltung v = veranstaltung(2);
    FeedStand s = FeedStand::neu();
    s.fuehreFort(v, FeedZugang::Oeffentlich, feedDokumente(v), QDateTime::currentDateTime());
    const auto wieder = FeedStand::lies(s.alsJson());
    QVERIFY(wieder && wieder->stream() == s.stream() && wieder->alsJson() == s.alsJson());
    QVERIFY(FeedStand::neu().stream() != s.stream());
    // Beschädigt: lieber neu anfangen als Versionen doppelt vergeben.
    QVERIFY(!FeedStand::lies({}));
    QVERIFY(!FeedStand::lies(s.alsJson().chopped(5)));
    QVERIFY(!FeedStand::lies(QByteArray(s.alsJson()).replace("\"version\":1", "\"version\":0")));
    QVERIFY(!FeedStand::lies(QByteArray(s.alsJson()).replace("t7", "../t7"))); // wird zum Dateinamen
}

void TstFeed::schreiben()
{
    Veranstaltung v = veranstaltung(2);
    QTemporaryDir d;
    const QString ordner = d.filePath(QStringLiteral("daten"));
    FeedStand s = FeedStand::neu();
    const auto schreib = [&](bool aufraeumen) {
        FeedPlan p = s.fuehreFort(v, FeedZugang::Oeffentlich, feedDokumente(v), QDateTime::currentDateTime());
        p.zielordner = ordner;
        p.aufraeumen = aufraeumen;
        return schreibeFeed(p);
    };
    const FeedErgebnis erg = schreib(true);
    QVERIFY2(erg.ok, qPrintable(erg.fehler));
    QCOMPARE(erg.dateien, (QStringList{"t7.entries.json", "index.json"}));
    // Der Index nennt die Prüfsumme der Datei, wie sie auf der Platte liegt.
    QFile f(ordner + QStringLiteral("/t7.entries.json")), i(ordner + QStringLiteral("/index.json"));
    QVERIFY(f.open(QIODevice::ReadOnly) && i.open(QIODevice::ReadOnly));
    const QJsonObject eintrag = QJsonDocument::fromJson(i.readAll())["documents"].toArray()[0].toObject();
    QCOMPARE(eintrag["sha256"].toString().toLatin1(), QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256).toHex());

    // Zähler verloren und Turnier weg: Die alte Datei darf nicht liegen bleiben, eine fremde schon.
    const auto lege = [&](const char *name, const char *inhalt) {
        QFile x(ordner + u'/' + QLatin1String(name));
        return x.open(QIODevice::WriteOnly) && x.write(inhalt) > 0;
    };
    QVERIFY(lege("t8.ranking.json", R"({"event":"tst-feed"})") && lege("t6.ranking.json", R"({"event":"andere"})") && lege("t5.txt", "x"));
    s = FeedStand::neu();
    v.turniere.clear();
    QVERIFY(schreib(true).ok);
    QCOMPARE(QDir(ordner).entryList(QDir::Files, QDir::Name), (QStringList{"index.json", "t5.txt", "t6.ranking.json"}));
}

void TstFeed::fremderOrdner()
{
    const Veranstaltung v = veranstaltung(2);
    QTemporaryDir d;
    QString ziel = d.path();
    const auto schreib = [&](FeedZugang z, const std::string &kennung, bool aufraeumen = false) {
        Veranstaltung x = v;
        x.kennung = kennung;
        FeedOptionen o;
        o.zugang = z;
        FeedPlan p = FeedStand::neu().fuehreFort(x, z, feedDokumente(x, o), QDateTime::currentDateTime());
        p.zielordner = ziel;
        p.aufraeumen = aufraeumen;
        return schreibeFeed(p);
    };
    QVERIFY(schreib(FeedZugang::Regie, "a").ok);
    QVERIFY(schreib(FeedZugang::Regie, "a").ok);
    QVERIFY(!schreib(FeedZugang::Oeffentlich, "a").ok); // Vorabdaten nie im öffentlichen Ordner
    QVERIFY(!schreib(FeedZugang::Regie, "b").ok);
    QFile f(d.filePath(QStringLiteral("index.json")));
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("{}") == 2);
    f.close();
    QVERIFY(!schreib(FeedZugang::Regie, "a").ok);
    // Ohne Verzeichnis: eigene Dateien werden ersetzt, fremde nicht.
    QVERIFY(f.remove());
    QVERIFY(!schreib(FeedZugang::Regie, "b").ok);
    QVERIFY(schreib(FeedZugang::Regie, "a").ok);

    // Nie ineinander, auch bei verschiedenen Veranstaltungen und über einen Verweis.
    ziel = d.filePath(QStringLiteral("web"));
    QVERIFY(!schreib(FeedZugang::Oeffentlich, "a").ok);
    QTemporaryDir e;
    ziel = e.filePath(QStringLiteral("web"));
    QVERIFY(schreib(FeedZugang::Oeffentlich, "a", true).ok);
    ziel = e.filePath(QStringLiteral("web/tief/regie"));
    QVERIFY(!schreib(FeedZugang::Regie, "b").ok && !QFile::exists(ziel + QStringLiteral("/index.json")));
    QVERIFY(QDir().mkpath(e.filePath(QStringLiteral("web/sub"))));
    ziel = e.filePath(QStringLiteral("verweis"));
    if (QFile::link(e.filePath(QStringLiteral("web/sub")), ziel) && QFileInfo(ziel).isDir())
        QVERIFY(!schreib(FeedZugang::Regie, "a").ok);
    ziel = e.filePath(QStringLiteral("neu/regie"));
    QVERIFY(schreib(FeedZugang::Regie, "a", true).ok);
    ziel = e.filePath(QStringLiteral("neu"));
    QVERIFY(!schreib(FeedZugang::Oeffentlich, "a", true).ok);

    // Ein Verweis statt der Datei: das Ziel bleibt unberührt.
    QTemporaryDir g;
    ziel = g.filePath(QStringLiteral("x"));
    QVERIFY(QDir().mkpath(ziel));
    QFile w(g.filePath(QStringLiteral("wichtig.txt")));
    QVERIFY(w.open(QIODevice::WriteOnly) && w.write("{\"event\":\"a\"}") > 0);
    w.close();
    const qint64 groesse = w.size();
    if (QFile::link(w.fileName(), ziel + QStringLiteral("/t7.entries.json")) && QFileInfo(ziel + QStringLiteral("/t7.entries.json")).isSymLink())
        QVERIFY(!schreib(FeedZugang::Oeffentlich, "a").ok && QFileInfo(w.fileName()).size() == groesse);
}

// TAF F.2.8.10: Eine Sichtung nennt Klassen, keine Plätze und nicht die internen Stufenwerte.
void TstFeed::sichtungMitKlassen()
{
    Veranstaltung v = veranstaltung(4);
    v.regelwerk.taf = "2027";
    Turnier &t = v.turniere[0];
    const Regelwerk *taf = findeRegelwerk(Verband::TAF, "2027");
    QVERIFY(taf);
    const Wettbewerbsart *w = taf->wettbewerbsart("Discofox Sichtung");
    QVERIFY(w);
    t.zulassung = t.verband = "TAF";
    t.wettbewerbsart = w->name;
    t.turnierart = w->turnierarten.front().name;
    t.turnierform = w->turnierformen.front().kuerzel;
    t.startgruppe = w->startgruppen.empty() ? "" : w->startgruppen.back();
    t.startklasse = w->startklassen.empty() ? "" : w->startklassen.back();
    t.taenze = w->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
    std::string f;
    QVERIFY2(legeErsteRundeAn(t, false, *taf, &f), f.c_str());
    fuelleRundeZufaellig(t, 0, 5);
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    t.ablauf.schritt = Ablaufschritt::Turnierende;
    t.ablauf.ende = "2027-03-13T12:00:00";
    t.runden[0].beendet = "2027-03-13T11:00:00";
    const auto klassen = sichtungsklassen(t);
    QCOMPARE(klassen.size(), std::size_t(4));
    int gesehen = 0;
    for (const FeedDokument &d : feedDokumente(v)) {
        if (d.art != u"round"_s && d.art != u"ranking"_s)
            continue;
        ++gesehen;
        for (const auto &x : d.inhalt["results"].toArray()) {
            const QJsonObject z = x.toObject();
            QCOMPARE(z["class"].toString().toStdString(), klassen.at(z["number"].toInt()));
            QVERIFY(!z.contains("total") && !z.contains("dancePoints") && !z.contains("rank"));
        }
    }
    QCOMPARE(gesehen, 2);
    const FeedPlan p = FeedStand::neu().fuehreFort(v, FeedZugang::Oeffentlich, feedDokumente(v), QDateTime::currentDateTime());
    const Schema s;
    for (const QString &name : {u"t7.r1.round.json"_s, u"t7.ranking.json"_s})
        QCOMPARE(s.pruefe(QJsonDocument::fromJson(p.dateien.at(name)).object()), QString());
}

// Der Prüfer selbst: lässt er Falsches durch, sind die Tests oben wertlos.
void TstFeed::schemaPruefung()
{
    const Veranstaltung v = veranstaltung(2);
    const FeedPlan p = FeedStand::neu().fuehreFort(v, FeedZugang::Oeffentlich, feedDokumente(v), QDateTime::currentDateTime());
    QJsonObject o = QJsonDocument::fromJson(p.dateien.at(u"t7.entries.json"_s)).object();
    const Schema s;
    QCOMPARE(s.pruefe(o), QString());
    QJsonObject x = QJsonDocument::fromJson(feedLebenszeichen({}, {p.veranstaltung, u"s"_s, p.zugang, true, {}})).object();
    QCOMPARE(x["type"].toString(), u"alive"_s);
    QCOMPARE(s.pruefe(x), QString());
    FeedZiel mitXml;
    mitXml.xml = true;
    QCOMPARE(Empfaenger::pruefeXml(feedLebenszeichen(mitXml, {p.veranstaltung, u"s"_s, p.zugang, true, {}})), QString());
    x = o;
    x["birthDate"] = "2000-01-01";
    QVERIFY(!s.pruefe(x).isEmpty());
    x = o;
    x["status"] = "final";
    QVERIFY(!s.pruefe(x).isEmpty());
    x = o;
    x.remove("version");
    QVERIFY(!s.pruefe(x).isEmpty());
    x = o;
    x["entries"] = QJsonArray{QJsonObject{{"number", "1"}}};
    QVERIFY(!s.pruefe(x).isEmpty());
}

QTEST_GUILESS_MAIN(TstFeed)
#include "tst_feed.moc"
