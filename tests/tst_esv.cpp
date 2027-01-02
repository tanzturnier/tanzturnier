// Tests für die ESV-Ergebnisdatei (src/esv). Das Turnier ist ERFUNDEN
// (Namen, IDs, Vereine). Geprüft wird gegen die offiziellen JSON-Schemata und
// Beispielfragmente aus tests/daten/esv (Quelle: README dort).
#include "testregelwerk.h"

#include "esv/esv.h"
#include "esv/zuordnung.h"
#include "druck/druck.h"
#include "kern/auswertung.h"
#include "kern/stichrunde.h"
#include "kern/ajs.h"
#include "kern/ablauf.h"
#include "kern/eingabemaske.h"
#include "kern/stammdaten.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QtTest>

#include <cmath>
#include <functional>

using namespace tz;

namespace {

QJsonValue lade(const QString &datei)
{
    QFile f(QStringLiteral(TZ_ESV_DATEN "/") + datei);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray b = f.readAll();
    // Fragmente können ein bloßes Array sein.
    QJsonParseError e;
    const QJsonDocument d = QJsonDocument::fromJson(b, &e);
    if (d.isArray())
        return d.array();
    return d.object();
}

// --- Kleiner Prüfer für den benötigten Teil von JSON-Schema draft-06 --------
// Unterstützt: $ref (#/… und common.json#/… → immer common.json), type (auch
// Listen; integer = ganzzahlige Zahl), enum, properties, required,
// additionalProperties:false, items (ein Schema), minItems, maxItems,
// minLength, maxLength, pattern, anyOf, oneOf.
// Geschwister von $ref werden ZUSÄTZLICH geprüft (strenger als draft-06, das
// sie ignoriert; im ESV-Schema stehen dort nur verträgliche `type`-Angaben).
class Schemapruefer
{
public:
    explicit Schemapruefer(QJsonObject common) : common_(std::move(common)) {}

    QStringList pruefe(const QJsonValue &wert, const QJsonObject &schema)
    {
        QStringList f;
        pruefe(wert, schema, QStringLiteral("$"), f);
        return f;
    }

    QJsonObject definition(const QString &name) const
    {
        return common_.value(QStringLiteral("definitions")).toObject().value(name).toObject();
    }

private:
    static bool typPasst(const QJsonValue &w, const QString &typ)
    {
        if (typ == QLatin1String("null"))
            return w.isNull();
        if (typ == QLatin1String("boolean"))
            return w.isBool();
        if (typ == QLatin1String("object"))
            return w.isObject();
        if (typ == QLatin1String("array"))
            return w.isArray();
        if (typ == QLatin1String("string"))
            return w.isString();
        if (typ == QLatin1String("number"))
            return w.isDouble();
        if (typ == QLatin1String("integer"))
            return w.isDouble() && std::floor(w.toDouble()) == w.toDouble();
        return false;
    }

    static bool gleich(const QJsonValue &a, const QJsonValue &b)
    {
        if (a.isDouble() && b.isDouble())
            return a.toDouble() == b.toDouble();
        return a == b;
    }

    void pruefe(const QJsonValue &w, const QJsonObject &s, const QString &pfad, QStringList &f)
    {
        if (s.contains(QStringLiteral("$ref"))) {
            QString ref = s.value(QStringLiteral("$ref")).toString();
            ref = ref.mid(ref.indexOf(QLatin1Char('#')) + 1); // "/definitions/x"
            const QString name = ref.section(QLatin1Char('/'), 2);
            const QJsonObject ziel = definition(name);
            if (ziel.isEmpty())
                f << pfad + QStringLiteral(": $ref nicht gefunden: ") + name;
            else
                pruefe(w, ziel, pfad, f);
        }
        if (s.contains(QStringLiteral("type"))) {
            const QJsonValue t = s.value(QStringLiteral("type"));
            bool ok = false;
            if (t.isString())
                ok = typPasst(w, t.toString());
            else
                for (const QJsonValue &x : t.toArray())
                    ok = ok || typPasst(w, x.toString());
            if (!ok) {
                f << pfad + QStringLiteral(": Typ passt nicht (") + QString::fromUtf8(QJsonDocument(QJsonObject{{"t", t}}).toJson(QJsonDocument::Compact)) + QLatin1Char(')');
                return;
            }
        }
        if (s.contains(QStringLiteral("enum"))) {
            bool ok = false;
            for (const QJsonValue &x : s.value(QStringLiteral("enum")).toArray())
                ok = ok || gleich(w, x);
            if (!ok)
                f << pfad + QStringLiteral(": Wert nicht im Enum");
        }
        if (s.contains(QStringLiteral("anyOf")) || s.contains(QStringLiteral("oneOf"))) {
            const bool one = s.contains(QStringLiteral("oneOf"));
            int treffer = 0;
            for (const QJsonValue &alt : s.value(one ? QStringLiteral("oneOf") : QStringLiteral("anyOf")).toArray()) {
                QStringList g;
                pruefe(w, alt.toObject(), pfad, g);
                treffer += g.isEmpty();
            }
            if (treffer == 0 || (one && treffer != 1))
                f << pfad + (one ? QStringLiteral(": oneOf verletzt") : QStringLiteral(": anyOf verletzt"));
        }
        if (w.isObject()) {
            const QJsonObject o = w.toObject();
            const QJsonObject props = s.value(QStringLiteral("properties")).toObject();
            for (const QJsonValue &r : s.value(QStringLiteral("required")).toArray())
                if (!o.contains(r.toString()))
                    f << pfad + QStringLiteral(": Pflichtfeld fehlt: ") + r.toString();
            const bool zusatzVerboten = s.value(QStringLiteral("additionalProperties")) == QJsonValue(false);
            for (auto it = o.begin(); it != o.end(); ++it) {
                if (props.contains(it.key()))
                    pruefe(it.value(), props.value(it.key()).toObject(), pfad + QLatin1Char('.') + it.key(), f);
                else if (zusatzVerboten)
                    f << pfad + QStringLiteral(": unbekanntes Feld ") + it.key();
            }
        }
        if (w.isArray()) {
            const QJsonArray a = w.toArray();
            if (s.contains(QStringLiteral("minItems")) && a.size() < s.value(QStringLiteral("minItems")).toInt())
                f << pfad + QStringLiteral(": zu wenige Elemente");
            if (s.contains(QStringLiteral("maxItems")) && a.size() > s.value(QStringLiteral("maxItems")).toInt())
                f << pfad + QStringLiteral(": zu viele Elemente");
            if (s.value(QStringLiteral("items")).isObject())
                for (qsizetype i = 0; i < a.size(); ++i)
                    pruefe(a.at(i), s.value(QStringLiteral("items")).toObject(),
                           pfad + QStringLiteral("[%1]").arg(i), f);
        }
        if (w.isString()) {
            const QString x = w.toString();
            if (s.contains(QStringLiteral("minLength")) && x.size() < s.value(QStringLiteral("minLength")).toInt())
                f << pfad + QStringLiteral(": zu kurz");
            if (s.contains(QStringLiteral("maxLength")) && x.size() > s.value(QStringLiteral("maxLength")).toInt())
                f << pfad + QStringLiteral(": zu lang");
            if (s.contains(QStringLiteral("pattern"))
                && !QRegularExpression(s.value(QStringLiteral("pattern")).toString()).match(x).hasMatch())
                f << pfad + QStringLiteral(": Muster passt nicht: ") + x;
        }
    }

    QJsonObject common_;
};

// --- Erfundenes Turnier --------------------------------------------------------

Verein verein()
{
    return {"TSC Beispielstadt", "TBW", "GER"};
}

using Matrix = std::vector<std::vector<std::vector<int>>>;

// Kreuze: Starter mit Index < `mitKreuz` bekommen von jedem WR in jedem Tanz ein Kreuz.
Matrix kreuze(int taenze, int starter, int wr, int mitKreuz)
{
    Matrix m(taenze, std::vector<std::vector<int>>(starter, std::vector<int>(wr, 0)));
    for (auto &t : m)
        for (int s = 0; s < mitKreuz; ++s)
            t[s].assign(wr, 1);
    return m;
}

// VR (9 Paare, Nr. 10 fehlt entschuldigt) → ZwR (7, Nr. 7 disqualifiziert)
// → ER (6, Nr. 5 und 6 nach Regel 11 geteilt auf 5.–6.). Ohne `dq` scheidet
// Nr. 7 in der Zwischenrunde regulär (ohne Kreuz) aus.
Veranstaltung testturnier(bool dq = true)
{
    Veranstaltung v;
    v.titel = "Erfundener Tanzabend";
    v.datumVon = v.datumBis = "2026-12-19";
    const char *wrNamen[] = {"Erika Wertmann", "Bodo Kreuzer", "Clara Platzinger"};
    for (int i = 0; i < 3; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), wrNamen[i], verein(),
                                     "DE10000" + std::to_string(i + 1)});
    v.funktionaere.push_back({1, "Turnierleiter", "Tim Leitner", verein(), "DE1100001"});
    v.funktionaere.push_back({2, "Beisitzer", "Bea Sitzer", verein(), "DE1100002"});
    for (int i = 1; i <= 10; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "DE20" + std::to_string(1000 + i), ""};
        s.partnerin = {"Paula" + std::to_string(i), "Probe", "DE21" + std::to_string(1000 + i), ""};
        s.verein = verein();
        s.paarId = std::to_string(9000 + i);
        v.starter.push_back(s);
    }

    Turnier t;
    t.id = 1;
    t.titel = "Hgr. C Standard";
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.turnierNummer = "424242";
    t.wertungsrichterIds = {1, 2, 3};
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    for (int i = 1; i <= 10; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = i == 10 ? Anwesenheit::FehltEntschuldigt : Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }

    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    vr.zuQualifizieren = 7;
    vr.wertungen = kreuze(2, 9, 3, 7);
    vr.erfassteZettel = {1, 2, 3};
    t.runden.push_back(vr);

    Runde zr;
    zr.art = Rundenart::Zwischenrunde;
    zr.startnummern = {1, 2, 3, 4, 5, 6, 7};
    zr.zuQualifizieren = 6;
    zr.wertungen = kreuze(2, 7, 3, 6);
    zr.erfassteZettel = {1, 2, 3};
    if (dq)
        zr.ausfaelle.push_back({7, 0, Ausfallart::Disqualifikation, false, "erfundener Testfall"});
    t.runden.push_back(zr);

    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3, 4, 5, 6};
    er.wertungen = {
        {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 6, 5}, {6, 5, 6}},
        {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {6, 5, 6}, {5, 6, 5}},
    };
    t.runden.push_back(er);

    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    t.ablauf.beginn = "2026-12-19T14:00:00";
    t.ablauf.ende = "2026-12-19T17:30";
    t.ablauf.zuschauer = 80;
    v.turniere.push_back(t);
    return v;
}

QStringList fehlertexte(const QList<esv::Befund> &b)
{
    QStringList x;
    for (const auto &e : b)
        if (e.schwere == esv::Schwere::Fehler)
            x << e.text;
    return x;
}

QJsonObject starterMitNr(const QJsonObject &doc, int nr)
{
    for (const QJsonValue &s : doc.value(QStringLiteral("starter")).toArray())
        if (s.toObject().value(QStringLiteral("startNr")).toInt() == nr)
            return s.toObject();
    return {};
}

} // namespace

class TstEsv : public QObject
{
    Q_OBJECT

    Schemapruefer pruefer() const { return Schemapruefer(lade(QStringLiteral("schema/common.json")).toObject()); }

private slots:
    void initTestCase()
    {
        QVERIFY2(!lade(QStringLiteral("schema/common.json")).toObject().isEmpty(), "Schema nicht gefunden");
    }

    // Der eigene Prüfer erkennt die offiziellen gültigen Beispiele als gültig …
    void prueferAkzeptiertOffizielleBeispiele_data()
    {
        QTest::addColumn<QString>("datei");
        QTest::addColumn<QString>("definition");
        QTest::newRow("er") << "beispiele/er.json" << "starter-wertung-er";
        QTest::newRow("vr-einzelkreuze") << "beispiele/vr-einzelkreuze.json" << "starter-wertung-vr";
        QTest::newRow("vr-summen") << "beispiele/vr-summen.json" << "starter-wertung-vr";
        QTest::newRow("stichrunde") << "beispiele/stichrunde.json" << "starter-stichrundenwertung";
        QTest::newRow("endrundentabelle") << "beispiele/common-ergebnis-endrundentabelle-valid.json:ergebnis-endrundentabelle"
                                          << "ergebnis-endrundentabelle";
        QTest::newRow("skatingtabelle") << "beispiele/common-ergebnis-skatingtabelle-valid.json:ergebnis-skatingtabelle"
                                        << "ergebnis-skatingtabelle";
        QTest::newRow("stichrundenwertung") << "beispiele/common-stichrundenwertung-valid-full.json:starter-stichrundenwertung"
                                            << "starter-stichrundenwertung";
    }
    void prueferAkzeptiertOffizielleBeispiele()
    {
        QFETCH(QString, datei);
        QFETCH(QString, definition);
        const QString pfad = datei.section(QLatin1Char(':'), 0, 0);
        const QString schluessel = datei.section(QLatin1Char(':'), 1);
        QJsonValue w = lade(pfad);
        if (!schluessel.isEmpty())
            w = w.toObject().value(schluessel);
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(w, p.definition(definition));
        QVERIFY2(f.isEmpty(), qPrintable(f.join(QLatin1Char('\n'))));
    }

    // … und lehnt Ungültiges ab.
    void prueferLehntUngueltigesAb()
    {
        Schemapruefer p = pruefer();
        QJsonObject person{{"id", QJsonValue::Null}, {"vorname", "A"}, {"nachname", "B"}};
        QVERIFY(!p.pruefe(person, p.definition(QStringLiteral("ergebnis-person"))).isEmpty()); // wdsfMin fehlt
        person.insert(QStringLiteral("wdsfMin"), QJsonValue::Null);
        QVERIFY(p.pruefe(person, p.definition(QStringLiteral("ergebnis-person"))).isEmpty());
        person.insert(QStringLiteral("extra"), 1);
        QVERIFY(!p.pruefe(person, p.definition(QStringLiteral("ergebnis-person"))).isEmpty());
        QVERIFY(!p.pruefe(QJsonValue("X"), p.definition(QStringLiteral("rundentyp"))).isEmpty());
        QVERIFY(p.pruefe(QJsonValue(2), p.definition(QStringLiteral("rundentyp"))).isEmpty());
        QVERIFY(!p.pruefe(QJsonValue("2"), p.definition(QStringLiteral("rundentyp"))).isEmpty());
    }

    // Bausteine erzeugen exakt die offiziellen Fragmente.
    void bausteineWieOffizielleBeispiele()
    {
        using esv::WrKreuze;
        const QJsonArray ek = esv::kreuzwertung(
            {WrKreuze{{1, 0, 0}, 1}, WrKreuze{{1, 1, 0}, 2}, WrKreuze{{1, 1, 1}, 3}}, 6);
        QCOMPARE(QJsonValue(ek), lade(QStringLiteral("beispiele/vr-einzelkreuze.json")));

        const std::vector<std::optional<double>> leer(3);
        const QJsonArray ks = esv::kreuzwertung({WrKreuze{leer, 1}, WrKreuze{leer, 2}, WrKreuze{leer, 3}}, 6);
        QCOMPARE(QJsonValue(ks), lade(QStringLiteral("beispiele/vr-summen.json")));

        const QJsonArray er = esv::platzwertung({std::vector<int>{1, 1, 1}, std::vector<int>{2, 2, 2},
                                                 std::vector<int>{3, 3, 3}},
                                                {1, 2, 3});
        QCOMPARE(QJsonValue(er), lade(QStringLiteral("beispiele/er.json")));
    }

    void endrundentabelleWieAuswertung()
    {
        const auto v = testturnier();
        const Runde &er = v.turniere[0].runden[2];
        std::vector<std::vector<double>> plaetze;
        const QJsonArray tab = esv::endrundentabelle(er.wertungen, &plaetze);
        QCOMPARE(plaetze.size(), size_t(2));
        for (size_t d = 0; d < 2; ++d)
            QCOMPARE(plaetze[d], werteTanz(er.wertungen[d]));
        // LW, Starter 1: Platz 1 in Spalte 1, danach null.
        const QJsonArray z0 = tab[0].toArray()[0].toArray();
        QCOMPARE(z0[0].toObject().value("anzahl").toInt(), 3);
        QVERIFY(z0[1].isNull());
        Schemapruefer p = pruefer();
        QVERIFY(p.pruefe(tab, p.definition(QStringLiteral("ergebnis-endrundentabelle"))).isEmpty());
    }

    void vollstaendigesTurnierGegenSchema()
    {
        esv::Optionen o;
        o.endergebnis = true;
        const auto d = esv::erzeugeErgebnis(testturnier(false), 0, o);
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join(QLatin1Char('\n'))));
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), qPrintable(f.join(QLatin1Char('\n'))));
        QCOMPARE(d.turnierId, std::optional<int>(424242));
        QCOMPARE(d.daten, d.dokument.toJson(QJsonDocument::Compact));
        QCOMPARE(d.dokument.object().value("endergebnis").toBool(), true);
        QCOMPARE(d.mediaType, QStringLiteral("application/vnd.tanzsport.esv.v1.ergebnis.l2+json"));
    }

    // Prüfrunde 2026-12-31, DTV-5: `sterne` war immer null, dazu der Hinweis, das Programm erfasse keine Sterne.
    void sterneDerGesetztenPaare()
    {
        Veranstaltung v = testturnier(false);
        std::vector<Meldung> &m = v.turniere[0].meldungen;
        m[0].gesetztFuerRunde = 3;
        m[1].gesetztFuerRunde = 2;
        esv::Optionen o;
        o.endergebnis = true;
        const auto d = esv::erzeugeErgebnis(v, 0, o);
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), qPrintable(f.join(QLatin1Char('\n'))));
        std::map<int, QJsonValue> sterne;
        for (const QJsonValue &s : d.dokument.object().value("starter").toArray())
            sterne[s.toObject().value("startNr").toInt()] = s.toObject().value("sterne");
        QCOMPARE(sterne.at(m[0].startnummer), QJsonValue(2));
        QCOMPARE(sterne.at(m[1].startnummer), QJsonValue(1));
        QVERIFY(sterne.at(m[2].startnummer).isNull());
        QVERIFY(!fehlertexte(d.befunde).join(u' ').contains(QStringLiteral("Sterne")));
        for (const auto &b : d.befunde)
            QVERIFY2(!b.text.contains(QStringLiteral("Sterne")), qPrintable(b.text));
    }

    // TSO 2027: vd 1/2/3 (F I 10.2, C 19) und meldungsTyp 3/4 (F I 6.6, C 16.3.4).
    void tso2027VdUndMeldungstyp()
    {
        Veranstaltung v = testturnier();
        Turnier &t = v.turniere.at(0);
        t.runden.front().schrittvermerke.push_back({1, false}); // Verwarnung
        t.runden.at(1).schrittvermerke.push_back({7, true});   // zusätzlich DQ wegen Schrittbegrenzung
        for (Meldung &m : t.meldungen) {
            if (m.startnummer == 2)
                m.sonderstart = Sonderstart::MittanzenderSieger;
            if (m.startnummer == 3)
                m.sonderstart = Sonderstart::Aufsteiger;
        }
        esv::Optionen o;
        o.endergebnis = true;
        const QJsonObject doc = esv::erzeugeErgebnis(v, 0, o).dokument.object();
        auto vd = [&](int nr) { return starterMitNr(doc, nr).value("ergebnis").toObject().value("vd").toInt(); };
        auto typ = [&](int nr) { return starterMitNr(doc, nr).value("meldungsTyp").toInt(); };
        QCOMPARE(vd(1), 1);
        QCOMPARE(vd(7), 2);
        QCOMPARE(vd(5), 0);
        {
            // Trickbegrenzung (G I 8.3.1): gewöhnliche Disqualifikation, die Verwarnung kennt die ESV nicht
            Veranstaltung w = testturnier();
            Turnier &u = w.turniere.at(0);
            u.runden.front().trickvermerke.push_back({1, false});
            u.runden.back().trickvermerke.push_back({2, true});
            const QJsonObject d = esv::erzeugeErgebnis(w, 0, o).dokument.object();
            QCOMPARE(starterMitNr(d, 1).value("ergebnis").toObject().value("vd").toInt(), 0);
            QCOMPARE(starterMitNr(d, 2).value("ergebnis").toObject().value("vd").toInt(), 3);
            QVERIFY(d.value("vorkommnisse").toString().contains(QStringLiteral("Nr. 2 disqualifiziert wegen Trickbegrenzung.")));
            QVERIFY(!d.value("vorkommnisse").toString().contains(QStringLiteral("Nr. 1 ")));
        }
        QCOMPARE(typ(2), 3);
        QCOMPARE(typ(3), 4);
        QCOMPARE(typ(4), 1);
    }

    // Fläche nie betreten, also nicht angetreten: Status 2, kein Platz, keine Zeile in den Tabellen.
    void direkteEndrundeOhneAngetretene()
    {
        Veranstaltung v = testturnier(false);
        Turnier &t = v.turniere.at(0);
        t.runden = {t.runden.back()};
        std::erase_if(t.meldungen, [](const Meldung &m) { return m.startnummer > 6; });
        for (auto &tanz : t.runden[0].wertungen) // Nr. 6 fehlt: fünf Plätze
            for (std::size_t i = 0; i < 6; ++i)
                for (int &w : tanz[i])
                    w = i == 5 ? 0 : static_cast<int>(i) + 1;
        t.runden[0].ausfaelle = {{6, 0, Ausfallart::NichtAngetreten, true, "Verletzung beim Einsprechen"}};
        esv::Optionen o;
        o.endergebnis = true;
        const QJsonObject doc = esv::erzeugeErgebnis(v, 0, o).dokument.object();
        const QJsonObject s6 = starterMitNr(doc, 6);
        QCOMPARE(s6.value("status").toInt(), 2);
        QVERIFY(s6.value("ergebnis").isNull());
        QCOMPARE(starterMitNr(doc, 5).value("ergebnis").toObject().value("platzGesamtVon").toInt(), 5);
        QCOMPARE(doc.value("endrundentabellen").toArray().size(), 1);
        for (const QJsonValue &tanz : doc.value("endrundentabellen").toArray()[0].toArray())
            QCOMPARE(tanz.toArray().size(), 5);
    }

    void inhaltDesErgebnisses()
    {
        esv::Optionen o;
        o.endergebnis = true;
        const auto d = esv::erzeugeErgebnis(testturnier(), 0, o);
        const QJsonObject doc = d.dokument.object();

        QCOMPARE(doc.value("taenze").toArray(), (QJsonArray{"LW", "TG"}));
        const QJsonArray ablauf = doc.value("ablauf").toArray();
        QCOMPARE(ablauf.size(), 3);
        QCOMPARE(ablauf[0].toObject().value("runde"), QJsonValue(1)); // Zahl, nicht "1"
        QCOMPARE(ablauf[1].toObject().value("runde"), QJsonValue(2));
        QCOMPARE(ablauf[2].toObject().value("runde"), QJsonValue("F"));
        QCOMPARE(ablauf[0].toObject().value("typ").toString(), QStringLiteral("K"));
        QCOMPARE(ablauf[2].toObject().value("typ").toString(), QStringLiteral("P"));
        QCOMPARE(ablauf[0].toObject().value("kreuzvorgabe").toObject().value("von").toInt(), 7);
        QCOMPARE(doc.value("beginn").toString(), QStringLiteral("2026-12-19T14:00:00"));
        QCOMPARE(doc.value("ende").toString(), QStringLiteral("2026-12-19T17:30:00"));

        // Reihenfolge: Gesamtergebnis, dann die Abwesenden.
        const QJsonArray starter = doc.value("starter").toArray();
        QCOMPARE(starter.size(), 10);
        QCOMPARE(starter[0].toObject().value("startNr").toInt(), 1);
        QCOMPARE(starter[9].toObject().value("startNr").toInt(), 10);

        // Sieger: drei Runden Wertung, Endrunde mit laufender Platzziffer-Summe.
        const QJsonObject s1 = starterMitNr(doc, 1);
        QCOMPARE(s1.value("id").toInt(), 9001);
        QCOMPARE(s1.value("ergebnis").toObject().value("platzGesamtVon").toInt(), 1);
        const QJsonArray w1 = s1.value("wertung").toArray();
        QCOMPARE(w1.size(), 3);
        QCOMPARE(w1[2].toArray()[1].toArray(), (QJsonArray{1, 1, 1, 1, 2}));
        QCOMPARE(w1[0].toArray().last().toInt(), 6); // 3 WR × 2 Tänze
        QCOMPARE(w1[0].toArray()[0].toArray(), (QJsonArray{1, 1, 2}));

        // Geteilter Platz 5.–6.
        for (int nr : {5, 6}) {
            const QJsonObject e = starterMitNr(doc, nr).value("ergebnis").toObject();
            QCOMPARE(e.value("platzGesamtVon").toInt(), 5);
            QCOMPARE(e.value("platzGesamtBis").toInt(), 6);
            QCOMPARE(e.value("vd").toInt(), 0);
        }
        // Disqualifiziert in der Zwischenrunde: vd = 3, Wertung für 2 Runden,
        // Tänze ab dem Ausfall null.
        const QJsonObject s7 = starterMitNr(doc, 7);
        QCOMPARE(s7.value("ergebnis").toObject().value("vd").toInt(), 3);
        const QJsonArray w7 = s7.value("wertung").toArray();
        QCOMPARE(w7.size(), 2);
        QVERIFY(w7[1].toArray()[0].toArray()[0].isNull());
        QVERIFY(std::any_of(d.befunde.begin(), d.befunde.end(),
                            [](const esv::Befund &b) { return b.text.contains("disqualifiziert"); }));
        // In der Vorrunde ausgeschieden: nur eine Runde, kein Kreuz.
        const QJsonObject s8 = starterMitNr(doc, 8);
        QCOMPARE(s8.value("wertung").toArray().size(), 1);
        QCOMPARE(s8.value("wertung").toArray()[0].toArray().last().toInt(), 0);
        // C 19.1: Platz 7 der disqualifizierten Nr. 7 bleibt frei, dahinter rückt niemand auf.
        QCOMPARE(s8.value("ergebnis").toObject().value("platzGesamtVon").toInt(), 8);
        QCOMPARE(s8.value("ergebnis").toObject().value("platzGesamtBis").toInt(), 9);
        // Entschuldigt gefehlt: Status 2, ohne Ergebnis und Wertung.
        const QJsonObject s10 = starterMitNr(doc, 10);
        QCOMPARE(s10.value("status").toInt(), 2);
        QVERIFY(s10.value("ergebnis").isNull());
        QVERIFY(s10.value("wertung").isNull());

        // Level 2: Startgruppe/-klasse aus dem Turnier.
        QCOMPARE(s1.value("startgruppe").toString(), QStringLiteral("Hgr"));
        QCOMPARE(s1.value("startklasse").toString(), QStringLiteral("C"));
        QCOMPARE(doc.value("wr").toArray()[0].toObject().value("kuerzel").toString(), QStringLiteral("A"));
        QCOMPARE(doc.value("wr").toArray()[0].toObject().value("nachname").toString(), QStringLiteral("Wertmann"));

        // Tabellen: eine Endrunde, Skating nach Regel 10 und 11 (Gleichstand 5/6).
        QCOMPARE(doc.value("endrundentabellen").toArray().size(), 1);
        const QJsonArray sk = doc.value("skatingtabellen").toArray();
        QCOMPARE(sk.size(), 1);
        const QJsonObject skt = sk[0].toObject();
        QVERIFY(skt.value("regel11").isArray());
        // Zeile Nr. 5 (Position 5 im Starter-Array): Regel 10, Spalte 5 → 1 Tanz, Summe 5.
        const QJsonArray r10z = skt.value("regel10").toArray()[4].toArray();
        QCOMPARE(r10z[0].toArray()[4].toObject().value("anzahl").toInt(), 1);
        QCOMPARE(r10z[0].toArray()[4].toObject().value("summe").toInt(), 5);
        QVERIFY(r10z[1].isNull()); // geteilt → kein Platz aus Regel 10
        const QJsonArray r11z = skt.value("regel11").toArray()[4].toArray();
        QCOMPARE(r11z[0].toArray()[5].toObject().value("anzahl").toInt(), 6);
    }

    // Ein Tanz fiel in der Vorrunde weg (WDSF Rules E.8.1.1): Seine Stelle bleibt, mit null; die Tänze des Turniers ändern sich nicht.
    void weggelassenerTanz()
    {
        Veranstaltung v = testturnier(false);
        Runde &r = v.turniere[0].runden[0];
        r.taenze = {"Tango"};
        r.wertungen.resize(1);
        const auto d = esv::erzeugeErgebnis(v, 0, {});
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join(QLatin1Char('\n'))));
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), qPrintable(f.join(QLatin1Char('\n'))));
        QCOMPARE(d.dokument.object().value("taenze").toArray().size(), 2);
        const QJsonArray w = starterMitNr(d.dokument.object(), 1).value("wertung").toArray();
        QCOMPARE(w[0].toArray()[0].toArray(), (QJsonArray{QJsonValue::Null, 1, 1})); // Wertungsrichter A: –, Kreuz, Summe
        QCOMPARE(w[0].toArray().last().toInt(), 3);
        QCOMPARE(w[1].toArray()[0].toArray(), (QJsonArray{1, 1, 2}));
    }

    void vorTurnierendeOhneTabellen()
    {
        esv::Optionen o;
        o.endergebnis = false;
        const auto d = esv::erzeugeErgebnis(testturnier(), 0, o);
        QVERIFY(d.dokument.object().value("endrundentabellen").isNull());
        QCOMPARE(d.dokument.object().value("skatingtabellen").toArray().size(), 0);
        Schemapruefer p = pruefer();
        QVERIFY(p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2"))).isEmpty());
    }

    void hinweiseBeiFehlendenIds()
    {
        auto v = testturnier();
        v.starter[0].paarId.clear();
        v.starter[1].partnerin.dtvId.clear();
        v.wertungsrichter[0].verbandsId.clear();
        v.funktionaere[0].verbandsId.clear();
        v.turniere[0].turnierNummer.clear();
        v.starter[2].verein.nation.clear();
        const QStringList f = fehlertexte(esv::pruefeErgebnis(v, 0, {true}));
        auto hat = [&](const QString &teil) {
            return std::any_of(f.begin(), f.end(), [&](const QString &x) { return x.contains(teil); });
        };
        QVERIFY2(hat("Startnummer 1") && hat("Starter-ID"), qPrintable(f.join('\n')));
        QVERIFY(hat("DTV-ID von Paula2"));
        QVERIFY(hat("Wertungsrichter „Erika Wertmann“: DTV-ID fehlt"));
        QVERIFY(hat("Turnierleiter „Tim Leitner“: DTV-ID fehlt"));
        QVERIFY(hat("ESV-Turnier-ID fehlt"));
        QVERIFY(hat("Startnummer 3") && hat("Staat"));

        // Jede Lücke, die das Schema verletzt, ist ein Fehler-Befund: hier der Staat.
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        Schemapruefer p = pruefer();
        QVERIFY(!p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2"))).isEmpty());
        QVERIFY(!d.fehlerfrei());
    }

    // Turnierleiter und Beisitzer in einer Person (TSO D 4.4): Die Ergebnisdatei nennt sie in beiden Listen und bleibt gültig.
    void leitungInEinerPerson()
    {
        auto v = testturnier(false);
        v.turniere[0].rollen.beisitzerIds = {v.turniere[0].rollen.turnierleiterId};
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join(u'\n')));
        Schemapruefer p = pruefer();
        const QStringList s = p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(s.isEmpty(), qPrintable(s.join(u'\n')));
        const QJsonArray tl = d.dokument.object().value("tl").toArray(), bs = d.dokument.object().value("bs").toArray();
        QCOMPARE(tl.size(), 1);
        QCOMPARE(bs.size(), 1);
        QCOMPARE(bs[0].toObject().value("id").toString(), tl[0].toObject().value("id").toString());
        QCOMPARE(bs[0].toObject().value("kuerzel").toString(), QStringLiteral("BS")); // die Rolle unterscheidet das Kürzel
    }

    // Diamond Cup: vier Runden 1, 2, 3, F; jede mit ihren eigenen Kreuzen und ihrer Kreuzvorgabe, die Plätze nach der Summe.
    void diamondCup_data()
    {
        QTest::addColumn<QString>("form");
        QTest::newRow("Qualifikation") << "SQ";
        QTest::newRow("aus der ESV") << "EL";
    }
    void diamondCup()
    {
        QFETCH(QString, form);
        const Regelwerk &regeln = tso("2027");
        Veranstaltung v = testturnier(false);
        v.datumVon = v.datumBis = "2027-03-06";
        v.wertungsrichter.push_back({4, "D", "Dora Zettel", verein(), "DE100004"});
        v.wertungsrichter.push_back({5, "E", "Emil Runde", verein(), "DE100005"});
        for (int i = 11; i <= 16; ++i) {
            Starter s = v.starter.front();
            s.id = i;
            s.partner.dtvId = "DE20" + std::to_string(1000 + i);
            s.partnerin.dtvId = "DE21" + std::to_string(1000 + i);
            s.paarId = std::to_string(9000 + i);
            v.starter.push_back(s);
        }
        Turnier &t = v.turniere[0];
        t.turnierform = form.toStdString();
        t.startgruppe = "Senioren Diamond";
        t.startklasse = "A/S";
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        t.meldungen.clear();
        t.runden.clear();
        for (int i = 1; i <= 16; ++i) {
            Meldung m;
            m.starterId = m.startnummer = i;
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
        }
        // `summe` je Startnummer als Kreuze über alle Tänze
        const auto werte = [&](const std::function<int(int)> &summe) {
            Runde &r = t.runden.back();
            for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
                int rest = summe(r.startnummern[s]);
                for (auto &tanz : r.wertungen)
                    for (int &w : tanz[s])
                        w = r.art == Rundenart::Endrunde ? r.startnummern[s] : rest-- > 0;
            }
            r.erfassteZettel = t.wertungsrichterIds;
        };
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, regeln, &f), f.c_str());
        werte([](int nr) { return nr == 16 ? 0 : 20 - nr; });                // 16: 0
        QVERIFY2(legeNaechsteRundeAn(t, 0, 16, Rundenart::Zwischenrunde, regeln, &f), f.c_str());
        werte([](int nr) { return nr == 15 ? 0 : nr == 16 ? 3 : 20 - nr; }); // 15: 5 + 0, 16: 0 + 3
        QVERIFY2(legeNaechsteRundeAn(t, 1, 14, Rundenart::Zwischenrunde, regeln, &f), f.c_str());
        werte([](int nr) { return 20 - nr; });
        QVERIFY2(legeNaechsteRundeAn(t, 2, 6, Rundenart::Endrunde, regeln, &f), f.c_str());
        werte([](int) { return 0; });

        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join(u'\n')));
        const QJsonObject o = d.dokument.object();
        Schemapruefer p = pruefer();
        const QStringList fehler = p.pruefe(o, p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join(u'\n')));
        const QByteArray j = d.dokument.toJson(QJsonDocument::Compact);
        QVERIFY(!j.contains("\"1A\"") && !j.contains("\"1B\""));
        // Die Plätze der Meldung sind die des Kerns: 15 (5 + 0) vor 16 (0 + 3), obwohl 16 zuletzt mehr Kreuze hatte.
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
        QCOMPARE(g.zeilen.size(), std::size_t(16));
        std::map<int, int> platz;
        for (const QJsonValue &s : o["starter"].toArray())
            platz[s["startNr"].toInt()] = s["ergebnis"]["platzGesamtVon"].toInt();
        for (const Ergebniszeile &z : g.zeilen)
            QCOMPARE(platz[z.startnummer], z.platz.von);
        QCOMPARE(platz[15], 15);
        QCOMPARE(platz[16], 16);
    }

    void fehlendeLeitungUndUnbekannterTanz()
    {
        auto v = testturnier();
        v.turniere[0].rollen = {};
        v.turniere[0].taenze[1] = "Discofox";
        v.turniere[0].ablauf.beginn.clear();
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        const QStringList f = fehlertexte(d.befunde);
        QVERIFY(f.join('\n').contains("Turnierleiter fehlt"));
        QVERIFY(f.join('\n').contains("Beisitzer fehlt"));
        QVERIFY(f.join('\n').contains("Discofox"));
        QVERIFY(f.join('\n').contains("Beginnzeit"));
        Schemapruefer p = pruefer();
        QVERIFY(!p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2"))).isEmpty());
    }

    // Disqualifikation: Platz nicht dokumentiert → Fehler-Befund, Datei sonst schemagültig.
    void disqualifikationIstFehler()
    {
        const auto d = esv::erzeugeErgebnis(testturnier(true), 0, {true});
        const QStringList f = fehlertexte(d.befunde);
        QCOMPARE(f.size(), 1);
        QVERIFY(f.first().contains("Startnummer 7") && f.first().contains("disqualifiziert"));
        Schemapruefer p = pruefer();
        const QStringList s = p.pruefe(d.dokument.object(), p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(s.isEmpty(), qPrintable(s.join('\n')));
        // Vor Turnierende nur Hinweis.
        QVERIFY(esv::erzeugeErgebnis(testturnier(true), 0, {false}).fehlerfrei());
    }

    // Wertungsrichter fällt nach der Vorrunde aus, ein Ersatz wertet ab der Zwischenrunde: Die Werte stehen unter dem
    // Richtigen, wer eine Runde nicht gewertet hat, steht dort mit null.
    void wertungsrichterwechsel()
    {
        Veranstaltung v = testturnier(false);
        Turnier &t = v.turniere[0];
        Wertungsrichter neu = v.wertungsrichter[1];
        neu.id = 9;
        neu.kennung = "X";
        neu.verbandsId = "77777";
        v.wertungsrichter.push_back(neu);
        t.runden[0].wertungsrichterIds = {1, 2, 3};
        t.wertungsrichterIds = {1, 9, 3};
        t.runden[2].wertungen[0][0] = {1, 2, 3}; // Tanz 1, Nr. 1
        t.runden[2].wertungen[0][1] = {2, 1, 2};
        t.runden[2].wertungen[0][2] = {3, 3, 1};
        t.ablauf.vermerke.push_back({"2026-12-19T15:00:00", "Wertungsgericht", "Ersatz X für B"});
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join(QLatin1Char('\n'))));
        const QStringList s = pruefer().pruefe(d.dokument.object(), pruefer().definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(s.isEmpty(), qPrintable(s.join('\n')));
        const QJsonObject doc = d.dokument.object();
        QCOMPARE(doc.value("wr").toArray().size(), 4); // 1, 9, 3 und der Ausgefallene
        const QJsonArray w = starterMitNr(doc, 1).value("wertung").toArray();
        QCOMPARE(w[0].toArray()[1].toArray()[0], QJsonValue(QJsonValue::Null)); // X hat die Vorrunde nicht gewertet
        QCOMPARE(w[0].toArray()[3].toArray()[0], QJsonValue(1));
        const QJsonArray lw = w[2].toArray()[0].toArray();
        QCOMPARE(lw[0], QJsonValue(1));
        QCOMPARE(lw[1], QJsonValue(2));
        QCOMPARE(lw[2], QJsonValue(3));
        QCOMPARE(lw[3], QJsonValue(QJsonValue::Null)); // B war in der Endrunde nicht mehr dabei
        QVERIFY(doc.value("vorkommnisse").toString().contains("Ersatz X für B"));
    }

    // Alle Entscheidungen und Vorkommnisse des Turnierberichts gehen in die ESV (TSO C 16.3.2, C 16.5.1), Bedienvermerke nicht.
    void vorkommnisseWieImTurnierbericht()
    {
        auto v = testturnier();
        Turnier &t = v.turniere[0];
        t.ablauf.vorkommnisse = "Musik fiel aus (erfunden)";
        const std::string lang = "Vorrunde: 7 Paare weiter in Endrunde – " + std::string(600, 'x') + " (Ende)";
        const std::vector<std::pair<const char *, std::string>> amtlich = {
            {"Schnitt", lang},
            {"Entscheidung", "Nach Vorrunde (7 weiter): Endrunde gewählt. Begründung: Gleichstand (erfunden)"},
            {"Korrektur", "Turnier zur Korrektur wieder geöffnet: Zahlendreher (erfunden)"},
            {"Ausfall", "Vorrunde: Ausfall von Nr. 8 zurückgenommen."},
            {"Nachrücken", "Nr. 6 ist zur Endrunde doch nicht nachgerückt."},
            {"Nachmeldung", "Nr. 9 nachgemeldet."},
            {"Turnierleitung", "Beisitzer gewechselt: Bea A → Bea B. Begründung: krank (erfunden)"},
            {"Kontrollkommission", "Nr. 4: Verwarnung wegen Schrittbegrenzung (TSO F I 10)"},
            {"Stichrunde", "Stichrunde um Platz 1 entfernt."},
            {"Wertungsgericht", "Ersatz X für B"},
            {"Abschluss", "Turnier trotz 1 offenem Punkt abgeschlossen (Unterschrift). Begründung: Sturm (erfunden)"}};
        const std::vector<std::pair<const char *, std::string>> intern = {
            {"Testmodus", "Vorrunde: offene Wertungen zufällig ausgefüllt."},
            {"Regelstand", "Regelstand übernommen"},
            {"Assistent", "Vom KI-Assistenten vorgeschlagen"},
            {"Sternchenpaare", "Sterne vergeben"},
            {"Aufstellung", "Aufstellung geändert"},
            {"Abschluss", "Turnier abgeschlossen."}};
        t.ablauf.vermerke.clear();
        for (const auto &l : {amtlich, intern})
            for (const auto &[art, text] : l)
                t.ablauf.vermerke.push_back({"2026-12-19T15:00:00", art, text});
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        const QStringList s = pruefer().pruefe(d.dokument.object(), pruefer().definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(s.isEmpty(), qPrintable(s.join('\n')));
        const QStringList zeilen = d.dokument.object().value("vorkommnisse").toString().split(u'\n');
        QVERIFY(zeilen.contains(QStringLiteral("Musik fiel aus (erfunden)")));
        for (const auto &[art, text] : amtlich)
            QVERIFY2(zeilen.count(QString::fromStdString(text)) == 1, art);
        for (const auto &[art, text] : intern)
            QVERIFY2(!zeilen.contains(QString::fromStdString(text)), art);
    }

    // Skatingtabelle reproduziert das offizielle Beispiel
    // common-ergebnis-skatingtabelle-valid.json (3 Paare, 5 WR, 4 Tänze;
    // Wertungen dazu selbst konstruiert).
    void skatingtabelleWieOffiziellesBeispiel()
    {
        std::vector<TanzWertungen> w;
        for (int d = 0; d < 4; ++d) {
            const int zweierFuerPaar1 = d < 2 ? 3 : 1;
            TanzWertungen t(3, std::vector<int>(5));
            for (int r = 0; r < 5; ++r) {
                t[0][r] = 1;
                t[1][r] = r < zweierFuerPaar1 ? 2 : 3;
                t[2][r] = r < zweierFuerPaar1 ? 3 : 2;
            }
            w.push_back(t);
        }
        const Endergebnis e = werteEndrunde(w);
        QCOMPARE(e.plaetze[1].regel, 11);
        const QJsonObject tab = esv::skatingtabelle(e.tanzplaetze, w, e.plaetze);
        const QJsonObject soll = lade(QStringLiteral("beispiele/common-ergebnis-skatingtabelle-valid.json"))
                                     .toObject().value("ergebnis-skatingtabelle").toObject();
        for (const char *regel : {"regel10", "regel11"})
            for (int s = 0; s < 3; ++s)
                QCOMPARE(tab.value(regel).toArray()[s], soll.value(regel).toArray()[s]);
    }

    // R2-TQ-8: Eine Entscheidung allein nach Regel 10 braucht die Skatingtabelle.
    void skatingtabelleNurRegel10()
    {
        Veranstaltung v = testturnier(false);
        v.turniere[0].runden[2].wertungen = {
            {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}},
            {{4, 4, 4}, {3, 3, 3}, {1, 1, 1}, {2, 2, 2}, {5, 5, 5}, {6, 6, 6}},
        };
        esv::Optionen o;
        o.endergebnis = true;
        const QJsonObject doc = esv::erzeugeErgebnis(v, 0, o).dokument.object();
        const QJsonArray sk = doc.value("skatingtabellen").toArray();
        QCOMPARE(sk.size(), 1);
        QVERIFY(sk[0].toObject().value("regel10").isArray());
    }

    // R2-ESV-4: Kein ESV-Schlüssel für die Startgruppe (kombiniertes Feld) – das steht im Hinweis.
    void startgruppeOhneSchluesselGemeldet()
    {
        Veranstaltung v = testturnier(false);
        v.turniere[0].startgruppe = "Jug./Hgr.";
        const auto d = esv::erzeugeErgebnis(v, 0, {});
        QVERIFY(starterMitNr(d.dokument.object(), 1).value("startgruppe").isNull());
        QVERIFY(std::any_of(d.befunde.begin(), d.befunde.end(), [](const esv::Befund &b) {
            return b.text.contains(QStringLiteral("Startgruppe")) && b.text.contains(QStringLiteral("Jug./Hgr."));
        }));
    }

    // R2-ESV-5: Mitten in der Runde ist ein noch fehlender Zettel null, nicht „kein Kreuz“.
    void fehlenderZettelIstNull()
    {
        Veranstaltung v = testturnier(false);
        Turnier &t = v.turniere[0];
        t.runden.resize(1);
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        Runde &r = t.runden[0];
        r.erfassteZettel = {1, 2};
        for (auto &tanz : r.wertungen)
            for (auto &paar : tanz)
                paar[2] = 0;
        const auto d = esv::erzeugeErgebnis(v, 0, {});
        const QJsonArray runde = starterMitNr(d.dokument.object(), 1).value("wertung").toArray()[0].toArray();
        QCOMPARE(runde[0].toArray(), (QJsonArray{1, 1, 2}));
        QCOMPARE(runde[2].toArray(), (QJsonArray{QJsonValue::Null, QJsonValue::Null, QJsonValue::Null}));
    }

    // R3-WR-1, R3-WR-2: Solo und Synchro Duo der WDSF in Standard/Latein gehen wie beim DTV an die ESV.
    void wdsfSoloUndDuoStdLat_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("schluessel");
        QTest::newRow("Solo w") << "SoloWeiblich" << "Solo";
        QTest::newRow("Solo m") << "SoloMaennlich" << "Solo";
        QTest::newRow("Duo w") << "Synchro Duo weiblich" << "Duo";
        QTest::newRow("Duo m") << "Synchro Duo männlich" << "Duo";
    }

    void wdsfSoloUndDuoStdLat()
    {
        QFETCH(QString, art);
        QFETCH(QString, schluessel);
        Veranstaltung v = testturnier(false);
        v.turniere[0].wettbewerbsart = art.toStdString();
        v.turniere[0].turnierart = "Latein";
        v.turniere[0].turnierform = "WDSF Open";
        v.turniere[0].taenze = {"Samba", "Rumba"};
        esv::Optionen o;
        o.endergebnis = true;
        const auto d = esv::erzeugeErgebnis(v, 0, o);
        const QString fehler = fehlertexte(d.befunde).join(u'\n');
        QVERIFY2(!fehler.contains(QStringLiteral("ESV-Schlüssel")), qPrintable(fehler));
        const QJsonObject doc = d.dokument.object();
        QCOMPARE(doc.value("ablauf").toArray()[2].toObject().value("typ").toString(), QStringLiteral("P"));
        const QJsonObject s = starterMitNr(doc, 1);
        QVERIFY(s.value("wettbewerbsart").isNull());
        QCOMPARE(s.value("startgruppe").toString(), QStringLiteral("Hgr"));
        QVERIFY(std::any_of(d.befunde.begin(), d.befunde.end(), [&](const esv::Befund &b) {
            return b.text.contains(QStringLiteral("angenommen")) && b.text.contains(schluessel);
        }));
    }

    // Rückmeldung aus der Praxis, 2027-01-01: Bei einem Turnier aus der ESV ist die Kennung vorgegeben. Nichts ist mehr
    // „angenommen“, Wertungstyp K/P, je Starter keine Wettbewerbsart.
    void soloAusDerEsv_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("kennung");
        QTest::addColumn<QString>("form");
        QTest::newRow("DTV m") << "SoloStdLat" << "SoloMaennlich" << "OT";
        QTest::newRow("DTV Duo") << "Synchro Duo" << "Duo" << "OT";
        QTest::newRow("frueher geladen") << "SoloMaennlich" << "" << "OT";
        QTest::newRow("mit WDSF") << "SoloWeiblich" << "SoloWeiblich" << "WDSF Open";
    }

    void soloAusDerEsv()
    {
        QFETCH(QString, art);
        QFETCH(QString, kennung);
        QFETCH(QString, form);
        Veranstaltung v = testturnier(false);
        v.turniere[0].ausEsv = true;
        v.turniere[0].wettbewerbsart = art.toStdString();
        v.turniere[0].esvWettbewerbsart = kennung.toStdString();
        v.turniere[0].turnierart = "Latein";
        v.turniere[0].turnierform = form.toStdString();
        v.turniere[0].taenze = {"Samba", "Rumba"};
        esv::Optionen o;
        o.endergebnis = true;
        const auto d = esv::erzeugeErgebnis(v, 0, o);
        const QJsonObject doc = d.dokument.object();
        QCOMPARE(doc.value("ablauf").toArray()[0].toObject().value("typ").toString(), QStringLiteral("K"));
        QCOMPARE(doc.value("ablauf").toArray()[2].toObject().value("typ").toString(), QStringLiteral("P"));
        QVERIFY(starterMitNr(doc, 1).value("wettbewerbsart").isNull());
        for (const esv::Befund &b : d.befunde)
            QVERIFY2(!b.text.contains(QStringLiteral("angenommen")), qPrintable(b.text));
    }

    // Entscheidung 2027-01-01 (Rückmeldung aus der Praxis): Kommt ein Turnier aus der ESV, gehen die Ergebnisse auch mit
    // WDSF-Angaben an beide Verbände; nur von der WDSF: nicht an die ESV. TSO-Fundstellen nur beim DTV.
    void ergebnisseAnBeide_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<bool>("ausEsv");
        QTest::addColumn<bool>("anEsv");
        QTest::addColumn<bool>("tso");
        QTest::newRow("DTV") << "OT" << true << true << true;
        QTest::newRow("DTV von Hand") << "OT" << false << true << true;
        QTest::newRow("aus der ESV mit WDSF") << "WDSF Open" << true << true << false;
        QTest::newRow("nur WDSF") << "WDSF Open" << false << false << false;
    }

    void ergebnisseAnBeide()
    {
        QFETCH(QString, form);
        QFETCH(bool, ausEsv);
        QFETCH(bool, anEsv);
        QFETCH(bool, tso);
        Veranstaltung v = testturnier(false);
        Turnier partner = v.turniere[0];
        partner.id = v.turniere[0].id + 1;
        partner.titel = "Partnerturnier";
        v.turniere.push_back(partner);
        for (Turnier &t : v.turniere) {
            t.turnierform = form.toStdString();
            t.ausEsv = ausEsv;
        }
        v.turniere[0].kombination.mitTurnierIds = {partner.id};
        Turnier &t = v.turniere[0];
        const auto punkt = [&](const char *teil) {
            for (const std::string &p : offenePunkteImTurnier(v, t, {}))
                if (const QString q = QString::fromStdString(p); q.contains(QString::fromUtf8(teil)))
                    return q;
            return QString();
        };
        const char *eigen = "ESV-Ergebnisdatei nicht erstellt", *anderes = "ESV-Ergebnisdatei für", *wdsf = "zur WDSF";
        t.ablauf.wdsfHochgeladen = "veraltet";
        QCOMPARE(meldetAnEsv(t), anEsv);
        QCOMPARE(!punkt(eigen).isEmpty(), anEsv);
        QCOMPARE(!punkt(anderes).isEmpty(), anEsv);
        if (anEsv) {
            QCOMPARE(punkt(eigen).contains(QStringLiteral("TSO")), tso);
            QCOMPARE(punkt(anderes).contains(QStringLiteral("TSO")), tso);
        }
        QVERIFY(!punkt(wdsf).isEmpty());
        t.ablauf.esvErstellt = true; // ESV erledigt: WDSF bleibt offen
        QVERIFY(punkt(eigen).isEmpty() && !punkt(wdsf).isEmpty());
        t.ablauf.esvErstellt = false;
        t.ablauf.wdsfHochgeladen = ergebnisAbdruck(t); // WDSF erledigt: ESV bleibt offen
        QCOMPARE(!punkt(eigen).isEmpty(), anEsv);
        QVERIFY(punkt(wdsf).isEmpty());
        t.ablauf.papierhaft = true;
        QVERIFY(punkt(eigen).isEmpty() && punkt(anderes).isEmpty());
    }

    // Gegenstück: Solo männlich/weiblich des DTV (JMC und Latein) behält seinen eigenen Schlüssel.
    void jmcSoloBleibt()
    {
        Veranstaltung v = testturnier(false);
        v.turniere[0].wettbewerbsart = "SoloWeiblich";
        for (const char *art : {"JMC", "Latein"}) {
            v.turniere[0].turnierart = art;
            const auto d = esv::erzeugeErgebnis(v, 0, {});
            QCOMPARE(starterMitNr(d.dokument.object(), 1).value("wettbewerbsart").toString(), QStringLiteral("SoloWeiblich"));
        }
    }

    // R4-ESV-3: Vom Summenzettel geht die Summe jedes Wertungsrichters mit, wie im Beispiel vr-summen.json.
    void summenzettelMitSummeJeWertungsrichter()
    {
        Veranstaltung v = testturnier(false);
        Turnier &t = v.turniere[0];
        Runde &vr = t.runden[0];
        vr.wertungen.clear();
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.maske = Eingabemaske::Summenzettel;
        for (std::size_t s = 0; s < vr.startnummern.size(); ++s)
            for (const int wr : {1, 2, 3})
                setzeZettelsumme(t, vr, wr, vr.startnummern[s], s < 7 ? (wr == 3 && s == 6 ? 1 : 2) : 0);
        rechneZettelsummen(t, vr);
        const auto d = esv::erzeugeErgebnis(v, 0, {});
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join('\n')));
        const auto wertung = [&](int nr) { return starterMitNr(d.dokument.object(), nr).value("wertung").toArray().at(0).toArray(); };
        const auto nurSumme = [](int x) { return QJsonArray{QJsonValue(), QJsonValue(), x}; };
        QCOMPARE(wertung(7), (QJsonArray{nurSumme(2), nurSumme(2), nurSumme(1), 5}));
        QCOMPARE(wertung(8), (QJsonArray{nurSumme(0), nurSumme(0), nurSumme(0), 0}));
        for (const auto &b : d.befunde)
            QVERIFY2(!b.text.contains(QStringLiteral("nur Kreuzsummen je Paar")), qPrintable(b.text));
        // Wertungsrichter 3 fiel mitten in der Runde aus (streicheAusLaufenderRunde): Sein Zettel bleibt für die Rücknahme
        // gespeichert, geht aber nicht hinaus. Sonst widersprächen die Summen der Gesamtsumme.
        {
            Veranstaltung w = v;
            Runde &r = w.turniere[0].runden[0];
            r.wertungsrichterIds = {1, 2};
            rechneZettelsummen(w.turniere[0], r);
            QCOMPARE(zettelsumme(r, 3, 7), 1);
            const auto nach = esv::erzeugeErgebnis(w, 0, {});
            QCOMPARE(starterMitNr(nach.dokument.object(), 7).value("wertung").toArray().at(0).toArray(),
                     (QJsonArray{nurSumme(2), nurSumme(2), QJsonArray{QJsonValue(), QJsonValue(), QJsonValue()}, 4}));
        }
        // Nur die Summe je Paar: je Wertungsrichter bleibt es offen, und der Hinweis sagt es.
        vr.maske = Eingabemaske::Zettel;
        vr.zettelsummen.clear();
        const auto ohne = esv::erzeugeErgebnis(v, 0, {});
        QCOMPARE(starterMitNr(ohne.dokument.object(), 7).value("wertung").toArray().at(0).toArray().at(0).toArray().at(2), QJsonValue());
        QVERIFY(std::any_of(ohne.befunde.begin(), ohne.befunde.end(), [](const esv::Befund &b) { return b.text.contains(QStringLiteral("nur Kreuzsummen je Paar")); }));
    }

    // R4-GV-1: Ein anwesendes Paar, das in der Runde fehlt, geht als „fehlt entschuldigt“ hinaus; die Prüfung vor dem Senden nennt es.
    void anwesendOhneRundeStehtInDerPruefung()
    {
        Veranstaltung v = testturnier(false);
        v.turniere[0].meldungen[9].anwesenheit = Anwesenheit::Anwesend; // Nr. 10 steht in keiner Runde
        const auto befunde = esv::pruefeErgebnis(v, 0);
        QVERIFY(std::any_of(befunde.begin(), befunde.end(), [](const esv::Befund &b) {
            return b.schwere == esv::Schwere::Hinweis && b.text.contains(QStringLiteral("10")) && b.text.contains(QStringLiteral("stand aber in keiner Runde"));
        }));
        QCOMPARE(starterMitNr(esv::erzeugeErgebnis(v, 0, {}).dokument.object(), 10).value("status").toInt(), 2);
    }

    // R2-ESV-3: Die Sendesperre vor der Hoffnungsrunde gilt auch für das Partnerturnier einer Kombination.
    void sendesperreBeimPartnerturnier()
    {
        Veranstaltung v = testturnier(false);
        Turnier partner;
        partner.id = 2;
        Runde vr, zr;
        vr.art = zr.art = Rundenart::Vorrunde;
        vr.startnummern = {1, 2, 3, 4, 5, 6};
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.kreuzsummen = {9, 9, 8, 2, 1, 1};
        zr.startnummern = {4, 5, 6};
        v.turniere[0].runden = {vr, zr};
        v.turniere[0].kombination.mitTurnierIds = {2};
        v.turniere.push_back(partner);
        QVERIFY(!esv::uploadSperre(v.turniere[0], false).isEmpty());
        QVERIFY(!esv::uploadSperre(v, 1, false).isEmpty());
    }

    void ausfallmeldung()
    {
        auto v = testturnier();
        Turnier &t = v.turniere[0];
        t.runden.clear();
        t.ablauf.zustand = Ablaufzustand::Ausgefallen;
        t.ablauf.vorkommnisse = "Halle gesperrt (erfunden)";
        const auto d = esv::erzeugeAusfallmeldung(v, 0);
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join('\n')));
        QCOMPARE(d.dokument.object().keys(), QStringList{"vorkommnisse"});
        QCOMPARE(d.dokument.object().value("vorkommnisse").toString(), QStringLiteral("Halle gesperrt (erfunden)"));
        QCOMPARE(d.mediaType, QStringLiteral("application/vnd.tanzsport.esv.v1.turnierausfall.l2+json"));
        // Der beim Ausfall eingetragene Grund gehört dazu.
        t.ablauf.vorkommnisse.clear();
        t.ablauf.zustand = Ablaufzustand::NichtBegonnen;
        lasseTurnierAusfallen(t, "2026-12-19T12:00:00", "zu wenig Paare (erfunden)");
        QCOMPARE(esv::erzeugeAusfallmeldung(v, 0).dokument.object().value("vorkommnisse").toString(),
                 QStringLiteral("Turnier fällt aus: zu wenig Paare (erfunden)"));
        QCOMPARE(d.turnierId, std::optional<int>(424242));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(!esv::erzeugeAusfallmeldung(v, 0).fehlerfrei());
    }

    // Formation Standard/Latein (docs/schnittstelle-esv.md 8.12): Vorrunde mit 6 Teams, dann Kleines Finale (Nr. 5, 6) und
    // Großes Finale (Nr. 1 bis 4). Die Nummern 1 und 2 stehen nach der Majorität gleich; `untere` lässt die untere Gruppe entscheiden.
    static Veranstaltung formation(const std::string &art, const std::string &turnierart, bool untere)
    {
        Veranstaltung v = testturnier();
        v.wertungsrichter.push_back({v.wertungsrichter[0]});
        v.wertungsrichter.back().id = 4;
        v.wertungsrichter.back().kennung = "D";
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = art;
        t.turnierart = turnierart;
        t.startklasse = "Regionalliga";
        t.taenze = {"Vortrag"};
        t.wertungsrichterIds = {1, 2, 3, 4};
        std::erase_if(t.meldungen, [](const Meldung &m) { return m.startnummer > 6; });
        t.runden.clear();
        auto runde = [&](Rundenart ra, std::vector<int> nummern, std::vector<std::vector<int>> w, const std::string &name, int ab) {
            Runde r;
            r.art = ra;
            r.startnummern = nummern;
            r.wertungen = {w};
            r.erfassteZettel = t.wertungsrichterIds;
            r.bezeichnung = name;
            r.plaetze.ab = ab;
            r.einzelvortrag = true;
            std::reverse(nummern.begin(), nummern.end());
            r.auslosung.gruppen.resize(1);
            for (int nr : nummern)
                r.auslosung.gruppen[0].push_back({nr});
            r.wrGruppen.resize(2);
            r.wrGruppen[0].name = "obere";
            r.wrGruppen[0].wertungsrichterIds = {1, 2};
            r.wrGruppen[1].name = "untere";
            r.wrGruppen[1].wertungsrichterIds = {3, 4};
            if (untere)
                r.gleichstandGruppe = "untere";
            t.runden.push_back(r);
        };
        runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6}, {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}}, "", 0);
        t.runden[0].zuQualifizieren = 4;
        runde(Rundenart::Endrunde, {5, 6}, {{2, 2, 2, 1}, {1, 1, 1, 2}}, "Kleines Finale", 5);
        runde(Rundenart::Endrunde, {1, 2, 3, 4}, {{2, 2, 1, 1}, {1, 1, 2, 2}, {3, 3, 3, 3}, {4, 4, 4, 4}}, "Großes Finale", 1);
        return v;
    }

    void formationMitZweiFinals_data()
    {
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("turnierart");
        QTest::addColumn<QString>("schluessel");
        QTest::addColumn<QString>("tanz");
        QTest::addColumn<QString>("typ"); // erster Buchstabe
        QTest::newRow("Standard") << "Formation" << "Standard" << "FormationStdLat" << "STD" << "F";
        QTest::newRow("Latein") << "Formation" << "Latein" << "FormationStdLat" << "LAT" << "F";
        QTest::newRow("JMC") << "FormationJMC" << "JMC" << "FormationJMC" << "JMC" << "J";
        QTest::newRow("Jazz") << "SmallGroup" << "Jazz" << "SmallGroup" << "JAZZ" << "J";
    }
    void formationMitZweiFinals()
    {
        QFETCH(QString, art);
        QFETCH(QString, turnierart);
        QFETCH(QString, schluessel);
        QFETCH(QString, tanz);
        QFETCH(QString, typ);
        QCOMPARE(esv::wettbewerbsart(art.toStdString(), turnierart.toStdString()), schluessel);
        const Veranstaltung v = formation(art.toStdString(), turnierart.toStdString(), true);
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY2(d.fehlerfrei(), fehlertexte(d.befunde).join(QLatin1Char('\n')).toUtf8());
        const QJsonObject doc = d.dokument.object();
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(doc, p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), f.join(QLatin1Char('\n')).toUtf8());
        QCOMPARE(doc["taenze"].toArray(), QJsonArray{tanz});
        const QJsonArray ablauf = doc["ablauf"].toArray();
        QCOMPARE(ablauf.size(), 3);
        QCOMPARE(ablauf[0]["runde"].toInt(), 1);
        QCOMPARE(ablauf[1]["runde"].toString(), QStringLiteral("FB"));
        QCOMPARE(ablauf[2]["runde"].toString(), QStringLiteral("FA"));
        QCOMPARE(ablauf[0]["typ"].toString(), typ + QLatin1Char('K'));
        QCOMPARE(ablauf[1]["typ"].toString(), typ + QLatin1Char('P'));
        QCOMPARE(ablauf[2]["typ"].toString(), typ + QLatin1Char('P'));
        QCOMPARE(std::any_of(d.befunde.begin(), d.befunde.end(), [](const auto &b) { return b.text.contains(QStringLiteral("A- und B-Finale")); }),
                 typ == QLatin1String("J"));
        QCOMPARE(ablauf[1]["startreihenfolge"].toArray(), (QJsonArray{6, 5}));
        QCOMPARE(ablauf[2]["startreihenfolge"].toArray(), (QJsonArray{4, 3, 2, 1}));
        QVERIFY(doc["stichrunden"].isNull() && doc["stichrundentabellen"].isNull());
        // Die unteren Wertungsrichter setzen Nr. 1 vor Nr. 2.
        QCOMPARE(starterMitNr(doc, 1)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 1);
        QCOMPARE(starterMitNr(doc, 2)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 2);
        QCOMPARE(starterMitNr(doc, 6)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 5);
        QCOMPARE(starterMitNr(doc, 5)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 6);
        // Nicht getanzte Runden null, nach dem Ausscheiden nichts mehr. Platz im Tanz, Summe.
        QCOMPARE(starterMitNr(doc, 1)["wertung"].toArray().size(), 3);
        QVERIFY(starterMitNr(doc, 1)["wertung"][1].isNull());
        QCOMPARE(starterMitNr(doc, 1)["wertung"][2].toArray(), (QJsonArray{QJsonArray{2, 2, 1, 1, 1, 1}}));
        QCOMPARE(starterMitNr(doc, 5)["wertung"].toArray().size(), 2);
        QCOMPARE(doc["endrundentabellen"].toArray().size(), 2);
        QCOMPARE(doc["endrundentabellen"][0][0].toArray().size(), 2); // Kleines Finale zuerst, wie im Ablauf
        QCOMPARE(doc["endrundentabellen"][1][0].toArray().size(), 4);
        QVERIFY(doc["skatingtabellen"].toArray().isEmpty()); // nur bei Typ P
    }

    // Prüfrunde 2, SK-2: Ausfall in der Stichrunde einer Formation. ESV, Gesamtergebnis und Siegerehrung nennen dieselben Plätze.
    void formationStichrundeMitAusfall_data()
    {
        QTest::addColumn<QList<int>>("aus");
        QTest::addColumn<QStringList>("plaetze"); // Nr. 1, 2, 3
        QTest::newRow("einer") << QList<int>{2} << QStringList{"1", "3", "2"};
        QTest::newRow("zwei") << QList<int>{1, 2} << QStringList{"2-3", "2-3", "1"};
    }
    void formationStichrundeMitAusfall()
    {
        QFETCH(QList<int>, aus);
        QFETCH(QStringList, plaetze);
        Veranstaltung v = formation("Formation", "Latein", false);
        Turnier &t = v.turniere[0];
        for (int id : {5, 6}) {
            v.wertungsrichter.push_back({v.wertungsrichter[0]});
            v.wertungsrichter.back().id = id;
            v.wertungsrichter.back().kennung = id == 5 ? "E" : "F";
        }
        t.wertungsrichterIds = {1, 2, 3, 4, 5, 6};
        t.runden[0].wertungen = {std::vector<std::vector<int>>(6, std::vector<int>(6, 1))};
        t.runden[0].wertungen[0][4] = t.runden[0].wertungen[0][5] = std::vector<int>(6, 0);
        t.runden[1].wertungen = {{{2, 2, 2, 1, 2, 2}, {1, 1, 1, 2, 1, 1}}};
        t.runden[2].wertungen = {{{1, 2, 3, 1, 2, 3}, {2, 3, 1, 2, 3, 1}, {3, 1, 2, 3, 1, 2}, {4, 4, 4, 4, 4, 4}}}; // Nr. 1 bis 3 gleich
        for (Runde &r : t.runden) {
            r.erfassteZettel = t.wertungsrichterIds;
            r.wrGruppen[0].wertungsrichterIds = {1, 2, 3};
            r.wrGruppen[1].wertungsrichterIds = {4, 5, 6};
        }
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.nachRunde = 2;
        s.startnummern = {1, 2, 3};
        s.platzVon = 1;
        s.platzBis = 3;
        s.taenze = t.taenze;
        s.wertungsrichterIds = t.wertungsrichterIds;
        s.wertungen = {{std::vector<int>(6, 1), std::vector<int>(6, 2), std::vector<int>(6, 3)}};
        for (int nr : aus)
            s.ausfaelle.push_back({nr, 0, Ausfallart::NichtAngetreten, false, {}, {}});
        for (std::size_t w = 0; w < 6; ++w)
            setzeAusgefalleneAnsEnde(s.wertungen[0], w, ausgefallenImTanz(s, 0));
        t.stichrunden.push_back(s);

        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY2(d.fehlerfrei(), fehlertexte(d.befunde).join(QLatin1Char('\n')).toUtf8());
        const QJsonObject doc = d.dokument.object();
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(doc, p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), f.join(QLatin1Char('\n')).toUtf8());
        const auto text = [](int von, int bis) { return von == bis ? QString::number(von) : QStringLiteral("%1-%2").arg(von).arg(bis); };
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        const Dokument ehrung = erzeuge(v, {Liste::Siegerehrungsliste, 0});
        QVERIFY2(ehrung.fehler.isEmpty(), qPrintable(ehrung.fehler));
        QCOMPARE(ehrung.abschnitte.size(), 1);
        for (int nr = 1; nr <= 3; ++nr) {
            const QString soll = plaetze[nr - 1];
            const QJsonObject x = starterMitNr(doc, nr)["ergebnis"].toObject();
            QCOMPARE(text(x["platzGesamtVon"].toInt(), x["platzGesamtBis"].toInt()), soll);
            const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [nr](const Ergebniszeile &e) { return e.startnummer == nr; });
            QVERIFY(z != g.zeilen.end());
            QCOMPARE(text(z->platz.von, z->platz.bis), soll);
            QString geehrt;
            for (const Zeile &e : ehrung.abschnitte[0].zeilen)
                if (e.zellen.value(1) == QString::number(nr))
                    geehrt = e.zellen[0];
            QCOMPARE(geehrt.remove('.').replace(QChar(0x2013), QLatin1Char('-')), soll);
            // Wer ausfiel, hat in der Stichrunde von allen sechs die 3.
            const QJsonArray w = starterMitNr(doc, nr)["stichrundenwertung"].toObject()["wertung"][0].toArray();
            QCOMPARE(std::all_of(w.begin(), w.begin() + 6, [](const QJsonValue &y) { return y.toInt() == 3; }), aus.contains(nr));
        }
        QCOMPARE(starterMitNr(doc, 4)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 4);
    }

    void formationMitStichrunde()
    {
        Veranstaltung v = formation("Formation", "Latein", false);
        Turnier &t = v.turniere[0];
        QCOMPARE(starterMitNr(esv::erzeugeErgebnis(v, 0, {true}).dokument.object(), 2)["ergebnis"].toObject()["platzGesamtBis"].toInt(), 2);
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.nachRunde = 2;
        s.startnummern = {1, 2};
        s.platzVon = 1;
        s.platzBis = 2;
        s.taenze = t.taenze;
        s.wertungsrichterIds = t.wertungsrichterIds;
        s.wertungen = {{{2, 2, 2, 1}, {0, 0, 0, 0}}};
        t.stichrunden.push_back(s);
        QVERIFY(fehlertexte(esv::pruefeErgebnis(v, 0, {true})).join(QLatin1Char(' ')).contains(QStringLiteral("Stichrunde nicht übertragen")));

        t.stichrunden[0].wertungen[0][1] = {1, 1, 1, 2};
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY2(d.fehlerfrei(), fehlertexte(d.befunde).join(QLatin1Char('\n')).toUtf8());
        const QJsonObject doc = d.dokument.object();
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(doc, p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), f.join(QLatin1Char('\n')).toUtf8());
        QCOMPARE(doc["stichrunden"].toArray(),
                 (QJsonArray{QJsonObject{{"runde", "PSR"}, {"typ", "FP"}, {"platz", 1}, {"startreihenfolge", QJsonValue()}, {"kreuzvorgabe", QJsonValue()}}}));
        QCOMPARE(doc["stichrundentabellen"].toArray().size(), 1);
        QCOMPARE(doc["stichrundentabellen"][0][0].toArray().size(), 2);
        QCOMPARE(doc["ablauf"].toArray().size(), 3); // Stichrunden stehen nicht im Ablauf
        QCOMPARE(starterMitNr(doc, 2)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 1);
        QCOMPARE(starterMitNr(doc, 1)["ergebnis"].toObject()["platzGesamtVon"].toInt(), 2);
        QCOMPARE(starterMitNr(doc, 1)["stichrundenwertung"].toObject(),
                 (QJsonObject{{"stichrunde", 0}, {"wertung", QJsonArray{QJsonArray{2, 2, 2, 1, 2, 2}}}}));
        QVERIFY(starterMitNr(doc, 3)["stichrundenwertung"].isNull());
        QCOMPARE(starterMitNr(doc, 1)["wertung"].toArray().size(), 3);
    }

    // Was bei der Formation nicht geht, wird abgewiesen statt falsch übertragen.
    void formationNichtAbbildbar()
    {
        QVERIFY(esv::wettbewerbsart("Formation", "JMC").isEmpty());
        QVERIFY(esv::wettbewerbsart("Solo-Formation", "Latein").isEmpty()); // kein Schlüssel bei der ESV
        QVERIFY(esv::tanzKuerzel("Vortrag", "Kombination").isEmpty());
        // Im Einzel bleibt eine zweite Endrunde ein Fehler.
        Veranstaltung v = testturnier();
        v.turniere[0].runden.push_back(v.turniere[0].runden.back());
        QVERIFY(fehlertexte(esv::pruefeErgebnis(v, 0, {true})).join(QLatin1Char(' ')).contains(QStringLiteral("nicht die letzte Runde")));
    }

    // Absolute Wertung: Typ JS, je Starter die Punktsumme der Runde; keine Sperre, kein Fehler.
    void absoluteWertung()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = testturnier();
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds = {1, 2};
        for (const std::size_t i : {std::size_t(1), std::size_t(2)}) {
            Runde &r = t.runden[i];
            r.verfahren = Wertungsverfahren::Ajs;
            r.wertungen.clear();
            r.ausfaelle.clear();
            r.ajs.regeln = wdsf->regeln.ajs;
            r.ajs.regeln.wertungsrichter.clear(); // hier genügen zwei
            r.ajs.toleranz = 100;
            r.ajs.gruppen = {{1}, {2}};
            r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
            for (int tanz = 0; tanz < 2; ++tanz)
                for (int nr : r.startnummern)
                    for (int wr : {1, 2})
                        setzeAjsWertung(r.ajs, tanz, nr, wr, 925 - 25 * nr);
        }
        setzeAjsAbzug(t.runden[2].ajs, 1, 1, 126); // damit Nachkommastellen übrig bleiben
        QVERIFY(esv::uploadSperre(t, true).isEmpty());
        const auto d = esv::erzeugeErgebnis(v, 0, {true});
        const QJsonObject doc = d.dokument.object();
        QVERIFY2(d.fehlerfrei(), qPrintable(fehlertexte(d.befunde).join(QLatin1Char('\n'))));
        Schemapruefer p = pruefer();
        const QStringList f = p.pruefe(doc, p.definition(QStringLiteral("ergebnis-l2")));
        QVERIFY2(f.isEmpty(), qPrintable(f.join(QLatin1Char('\n'))));
        QCOMPARE(doc["ablauf"][0]["typ"].toString(), QStringLiteral("K")); // gemischt mit Kreuzen
        for (const int i : {1, 2}) {
            QCOMPARE(doc["ablauf"][i]["typ"].toString(), QStringLiteral("JS"));
            QVERIFY(!doc["ablauf"][i]["kreuzvorgabe"].isObject());
            for (const int nr : {1, 2}) {
                const AjsAuswertung e = werteAjsRunde(t, t.runden[static_cast<std::size_t>(i)]);
                QVERIFY(e.auswertbar && e.paare[static_cast<std::size_t>(nr - 1)].gesamt > 0);
                QCOMPARE(starterMitNr(doc, nr)["wertung"][i].toDouble(), e.paare[static_cast<std::size_t>(nr - 1)].gesamt / 1000.0);
            }
        }
        QCOMPARE(doc["endrundentabellen"].toArray(), QJsonArray());
        QCOMPARE(doc["skatingtabellen"].toArray(), QJsonArray());
        QVERIFY(std::any_of(d.befunde.begin(), d.befunde.end(), [](const auto &b) { return b.text.contains(QStringLiteral("Punktsumme")); }));
        // Unvollständig: null statt einer falschen Summe; in der Endrunde eines Endergebnisses ein Fehler wie sonst auch.
        t.runden[2].ajs.wertungen.pop_back();
        const auto offen = esv::erzeugeErgebnis(v, 0, {true});
        QVERIFY(starterMitNr(offen.dokument.object(), 1)["wertung"][2].isNull() && !offen.fehlerfrei());
    }

    void ungueltigerTurnierindex()
    {
        const auto d = esv::erzeugeErgebnis(testturnier(), 5);
        QVERIFY(!d.fehlerfrei());
        QVERIFY(d.daten.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstEsv)
#include "tst_esv.moc"
