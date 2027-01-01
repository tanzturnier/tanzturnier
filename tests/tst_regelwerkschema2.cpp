// Regel-Engine Schritt 4 (Entwurf 5.2): Lader Schema 2.
//
// - Schema-1-Dateien: gleiche Prüfsumme (tst_regelpruefsummen), dieselben
//   Regelwerk-Werte wie mit dem Lader vor Schritt 4 (Referenz unter
//   tests/daten/regelwerke/schema1-werte, damals erzeugt, nicht neu erzeugen)
//   Ausnahme 2026-12-21 (Paket 1, Equality): dtv-tso-2027.json.txt neu erzeugt, diff
//   belegt nur revision/pruefsumme/rechengrundlage/inhaltLaenge und die neuen equality-Zeilen.
//   und der implizite Ablauf „einzel“.
// - Die vier Beispiele des Entwurfs 3.1–3.4 als gültige Schema-2-Dateien
//   (tests/daten/regelwerke/schema2/*.json); Formation, Mannschaft und
//   ShowDance laden, sind aber wegen „status“: „offen“ nicht startbar.
// - Gezielt fehlerhafte Varianten je Prüfregel (fehlerfaelle.json): Ablehnung
//   mit Feldpfad, kein stiller Rückfall.
#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "regelwerkwerte.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QtTest>

#include <functional>
#include <set>

using namespace tz;

namespace {

const QString kSchema2 = QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2");

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("nicht lesbar: %s", qPrintable(pfad));
    return f.readAll();
}

bool lade(const QByteArray &json, Regelwerk &r, QString *fehler = nullptr, QStringList *warnungen = nullptr)
{
    return ladeRegelwerk(json, r, fehler, warnungen);
}

// Setzt, entfernt oder ergänzt einen Wert entlang `pfad` (Schlüssel/Indizes).
QJsonValue aendere(const QJsonValue &v, const QJsonArray &pfad, int i, const QJsonObject &op)
{
    if (i == pfad.size()) {
        if (op.contains(QLatin1String("anhaengen"))) {
            QJsonArray a = v.toArray();
            QJsonValue neu = op.value(QLatin1String("anhaengen"));
            a.append(neu.isNull() ? a.first() : neu);
            return a;
        }
        return op.value(QLatin1String("wert"));
    }
    const bool letzter = i + 1 == pfad.size();
    const bool entfernen = letzter && op.value(QLatin1String("entfernen")).toBool();
    if (pfad[i].isString()) {
        QJsonObject o = v.toObject();
        const QString k = pfad[i].toString();
        if (entfernen)
            o.remove(k);
        else
            o.insert(k, aendere(o.value(k), pfad, i + 1, op));
        return o;
    }
    QJsonArray a = v.toArray();
    const int k = pfad[i].toInt();
    if (k < 0 || k >= a.size())
        qFatal("Pfadindex %d außerhalb", k);
    if (entfernen)
        a.removeAt(k);
    else
        a[k] = aendere(a[k], pfad, i + 1, op);
    return a;
}

// dtv-tso-2027 und wdsf-2027 stehen seit Revision 3 (Formation) in Schema 2.
// Revision 2 bleibt hier eingefroren und prüft weiter, wie Schema 1 gelesen wird;
// ebenso Revision 1 der TSO 2026 (vor der E-Klasse mit einem Tanz).
const QString kDtvSchema1 = QStringLiteral(TZ_TESTDATEN "/regelwerke/schema1/dtv-tso-2027.json");
QString inSchema1(const QDir &d, const QString &name)
{
    const QString alt = QStringLiteral(TZ_TESTDATEN "/regelwerke/schema1/") + name;
    return QFile::exists(alt) ? alt : d.filePath(name);
}

} // namespace

class TstRegelwerkSchema2 : public QObject
{
    Q_OBJECT

private slots:
    // Schema-1-Dateien: gleiche Prüfsumme (tst_regelpruefsummen) und dieselben
    // Regelwerk-Werte wie mit dem Lader vor Schritt 4 (Referenz von damals).
    void schema1WerteUnveraendert()
    {
        const QDir d(QStringLiteral(TZ_REGELWERK_ORDNER));
        const QDir ref(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema1-werte"));
        const bool neu = qEnvironmentVariableIsSet("TANZTURNIER_SCHEMA1_WERTE_NEU");
        QStringList dateien = d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        dateien.removeIf([](const QString &n) { return n.contains(QLatin1String("aufstieg")) || n.startsWith(QLatin1String("taf-")); }); // TAF: nie Schema 1
        QVERIFY(dateien.size() >= 5);
        for (const QString &name : dateien) {
            Regelwerk r;
            QString fehler;
            QStringList warnungen;
            QVERIFY2(lade(lies(inSchema1(d, name)), r, &fehler, &warnungen), qPrintable(name + u'\n' + fehler));
            QVERIFY2(warnungen.isEmpty(), qPrintable(warnungen.join(u'\n')));
            const QByteArray ist = regelwerkWerteText(r).toUtf8();
            const QString refPfad = ref.filePath(name + QStringLiteral(".txt"));
            if (neu) {
                QDir().mkpath(ref.path());
                QFile o(refPfad);
                QVERIFY(o.open(QIODevice::WriteOnly));
                o.write(ist);
                continue;
            }
            // ohne \r: Checkout mit CRLF
            QCOMPARE(QString::fromUtf8(ist), QString::fromUtf8(lies(refPfad)).remove(u'\r'));
        }
    }

    // Schema 1 → impliziter Ablauf „einzel“ aus gekapselten Bausteinen (Entwurf 2.6).
    void schema1ImpliziterAblauf()
    {
        const QDir d(QStringLiteral(TZ_REGELWERK_ORDNER));
        QStringList dateien = d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        dateien.removeIf([](const QString &n) { return n.contains(QLatin1String("aufstieg")) || n.startsWith(QLatin1String("taf-")); }); // TAF: nie Schema 1
        for (const QString &name : dateien) {
            Regelwerk r;
            QString fehler;
            QVERIFY2(lade(lies(inSchema1(d, name)), r, &fehler), qPrintable(fehler));
            const Ablaufdaten &a = r.ablaeufe;
            QVERIFY(a.implizit);
            QCOMPARE(a.ablaeufe.size(), std::size_t(1));
            const Ablaufdefinition &e = a.ablaeufe.front();
            QCOMPARE(e.name, std::string("einzel"));
            QVERIFY2(e.startbar, qPrintable(name));
            QVERIFY(e.planung);
            QCOMPARE(e.planung->kennung,
                     std::string(r.regeln.runden.wdsfOpen.empty() ? "einzel-tso-runden@1" : "wdsf-open-runden@1"));
            QCOMPARE(e.wertungswahl.has_value(), r.regeln.ajs.vorhanden);
            QVERIFY(a.wertung("kreuze") && a.wertung("plaetze-skating"));
            QCOMPARE(a.wertung("kreuze")->auswertung->kennung, std::string("kreuzsumme@1"));
            QCOMPARE(a.wertung("plaetze-skating")->auswertung->kennung, std::string("skating@1"));
            if (r.regeln.ajs.vorhanden)
                QCOMPARE(a.wertung("ajs")->auswertung->kennung, r.regeln.ajs.verfahren);
            QCOMPARE(e.stichrunde.empty(), r.regeln.verfahrenFuer("stichrunde") == "keine");
            const Phase *zr = e.phase("zwischenrunde");
            QVERIFY(zr && zr->wiederholbar && zr->hoechstensAusRegeln);
            QCOMPARE(e.phase("endrunde")->typ, Phasentyp::Platzierung);
            // Keine Phase „sichtung“ (Review-Fund 4): der Kern legt keinen General
            // Look als erste Runde an; Altdaten führt der Altdatenzweig der Engine.
            QVERIFY(!e.phase("sichtung"));
            QCOMPARE(e.start.size(), std::size_t(2));
            QCOMPARE(a.arten.size(), r.wettbewerbsarten.size());
            for (const Artablauf &art : a.arten) {
                QCOMPARE(art.ablauf, std::string("einzel"));
                QVERIFY(art.startbar);
            }
        }
    }

    // Die vier Beispiele aus Entwurf 3.1–3.4 laden ohne Fehler und Warnung.
    void beispieleDesEntwurfsGueltig_data()
    {
        QTest::addColumn<QString>("datei");
        QTest::addColumn<bool>("startbar");
        QTest::newRow("3.1 Einzel") << QStringLiteral("einzel-dtv.json") << true;
        QTest::newRow("3.2 Formation") << QStringLiteral("formation-dtv.json") << false;
        QTest::newRow("3.3 Mannschaft") << QStringLiteral("mannschaft-dtv.json") << false;
        QTest::newRow("3.4 ShowDance") << QStringLiteral("showdance-wdsf.json") << false;
    }
    void beispieleDesEntwurfsGueltig()
    {
        QFETCH(QString, datei);
        QFETCH(bool, startbar);
        Regelwerk r;
        QString fehler;
        QStringList warnungen;
        QVERIFY2(lade(lies(kSchema2 + u'/' + datei), r, &fehler, &warnungen), qPrintable(fehler));
        QVERIFY2(warnungen.isEmpty(), qPrintable(warnungen.join(u'\n')));
        QCOMPARE(r.schema, 2);
        QVERIFY(!r.ablaeufe.implizit);
        QVERIFY(!r.pruefsumme.empty());
        QCOMPARE(r.ablaeufe.arten.size(), r.wettbewerbsarten.size());
        for (const Ablaufdefinition &a : r.ablaeufe.ablaeufe) {
            QCOMPARE(a.startbar, startbar);
            QCOMPARE(a.sperrgruende.empty(), startbar);
        }
        for (const Artablauf &art : r.ablaeufe.arten)
            QCOMPARE(art.startbar, startbar);
    }

    // Inhalte der gültigen Dateien kommen vollständig in den Datenstrukturen an.
    void inhalteGelesen()
    {
        Regelwerk e;
        QVERIFY(lade(lies(kSchema2 + QStringLiteral("/einzel-dtv.json")), e));
        const Ablaufdefinition *a = e.ablaeufe.ablaufdefinition("einzel");
        QVERIFY(a);
        QCOMPARE(a->phasen.size(), std::size_t(3)); // ohne General Look (Review-Fund 4)
        QCOMPARE(a->start.size(), std::size_t(2));
        const Phase *vr = a->phase("vorrunde");
        QCOMPARE(vr->auswahl->kennung, std::string("einzel-tso-schnitt@1"));
        QCOMPARE(vr->weiter.size(), std::size_t(3));
        QCOMPARE(vr->weiter[0].wenn.ausgang, std::string("zwischenrunde"));
        QCOMPARE(vr->weiter[2].ziele[0].ziel, std::string(kZielEntscheidung));
        QCOMPARE(vr->weiter[2].ziele[0].durch, std::string("schnittgrenze"));
        QVERIFY(vr->weiter[2].ziele[0].begruendungPflicht);
        QCOMPARE(a->stichrunde.size(), std::size_t(2));
        QCOMPARE(e.ablaeufe.beispiele.size(), std::size_t(1));
        QCOMPARE(e.ablaeufe.beispiele[0].runden[0].wertungen[0].size(), std::size_t(8));
        QCOMPARE(e.ablaeufe.arten[0].teilnehmer.art, std::string("paar"));
        QCOMPARE(e.ablaeufe.arten[0].bezeichnungStarterMehrzahl, std::string("Paare"));

        Regelwerk f;
        QVERIFY(lade(lies(kSchema2 + QStringLiteral("/formation-dtv.json")), f));
        const Ablaufdefinition *fl = f.ablaeufe.ablaufdefinition("formation-liga");
        const Phase *fv = fl->phase("vorrunde");
        QCOMPARE(fv->kreuzvorgabe.art, std::string("anteil"));
        QVERIFY(fv->kreuzvorgabe.rundungOffen);
        QCOMPARE(fv->kreuzvorgabe.jeForm.size(), std::size_t(1));
        QCOMPARE(fv->weiter[1].wenn.gewaehlt.bis, 7);
        QCOMPARE(fv->weiter[1].wenn.uebrige.ab, 1);
        QCOMPARE(fl->phase("kleines-finale")->anschliessendAn, std::string("grosses-finale"));
        QCOMPARE(f.ablaeufe.wertung("formation-platz")->wrGruppen->namen.size(), std::size_t(2));
        QVERIFY(f.ablaeufe.wertung("formation-auswahl")->erfassungOffen);
        QCOMPARE(f.ablaeufe.arten[0].ablaufFuer("DM"), std::string("formation-liga"));
        QVERIFY(f.ablaeufe.arten[0].wrGerade);
        // Gesperrt mit Grund: Art offen, nicht umgesetzte Bausteine, offene Werte.
        QVERIFY(std::any_of(fl->sperrgruende.begin(), fl->sperrgruende.end(),
                            [](const std::string &s) { return s.find("formation-platz.gleichstand[0]: status offen") != std::string::npos; }));
        QVERIFY(std::any_of(fl->sperrgruende.begin(), fl->sperrgruende.end(),
                            [](const std::string &s) { return s.find("kreuzvorgabe.rundung: status offen") != std::string::npos; }));

        Regelwerk m;
        QVERIFY(lade(lies(kSchema2 + QStringLiteral("/mannschaft-dtv.json")), m));
        const Ablaufdefinition *mk = m.ablaeufe.ablaufdefinition("mannschaftskampf");
        QCOMPARE(mk->offenePunkte.size(), std::size_t(1));
        QCOMPARE(mk->offenePunkte[0].feld, std::string("begegnungen"));
        QCOMPARE(mk->phase("vorrunde")->weiter[0].ziele[0].optionen.size(), std::size_t(2));
        QCOMPARE(m.ablaeufe.wertung("ziffern")->werteInHalben.size(), std::size_t(5));
        QCOMPARE(m.ablaeufe.wertung("ziffern")->aggregationUeber, std::string("teilstarter"));

        Regelwerk s;
        QVERIFY(lade(lies(kSchema2 + QStringLiteral("/showdance-wdsf.json")), s));
        const Ablaufdefinition *sd = s.ablaeufe.ablaufdefinition("showdance");
        QCOMPARE(sd->planungsfolgen.size(), std::size_t(4));
        QCOMPARE(sd->planungsfolgen[3], (std::vector<std::string>{"runde1", "halbfinale", "finale"}));
        QCOMPARE(sd->pflichtschritte.size(), std::size_t(1));
        QCOMPARE(sd->pauseNachPflichtschritt, 180);
        const Wertungsschema *w = s.ablaeufe.wertung("showdance-ajs");
        QCOMPARE(w->werteJeWr, 4);
        QCOMPARE(w->ajs.komponenten.size(), std::size_t(4));
        QVERIFY(w->ajs.toleranzOffen && w->ajs.rundungOffen);
        QVERIFY(w->auswertung && w->auswertung->kennung.empty() && w->auswertung->offen);
        const Phase *r1 = sd->phase("runde1");
        QCOMPARE(r1->auswahl->offeneParameter, std::vector<std::string>{"gleichstand"});
    }

    // Schema 2 liest regeln und die Felder der Wettbewerbsarten genauso wie
    // Schema 1: einzel-dtv.json trägt regeln und Art aus dtv-tso-2027.json.
    void schema2LiestRegelnWieSchema1()
    {
        Regelwerk alt, neu;
        QVERIFY(lade(lies(kDtvSchema1), alt));
        QVERIFY(lade(lies(kSchema2 + QStringLiteral("/einzel-dtv.json")), neu));
        auto ohneKopf = [](const Regelwerk &r) {
            QStringList z = regelwerkWerteText(r).split(u'\n');
            z.removeIf([](const QString &x) {
                for (const char *k : {"schema=", "fassung=", "anzeigename=", "gueltigAb=", "gueltigBis=", "quelle=", "basiertAuf=",
                                      "bezeichnung=", "stand=", "pruefsumme=", "rechengrundlage=", "inhaltLaenge="})
                    if (x.startsWith(QLatin1String(k)))
                        return true;
                return false;
            });
            return z.join(u'\n');
        };
        QCOMPARE(ohneKopf(neu), ohneKopf(alt));
    }

    // Revision 3 der TSO 2027 bringt nur die Formation dazu, Revision 4 nur JMC:
    // Für Einzel stehen dieselben Werte darin wie in Revision 2. Einzige Ausnahme ist
    // die Klasse E mit einem Tanz (Revision 6; TSO 2026 Revision 2), dazu ab Revision 7
    // regeln.errechneteKombination (eigener Test unten) und die Zwischenrunden ab 80 Paaren.
    void dtvEinzelUnveraendert_data()
    {
        QTest::addColumn<QString>("datei");
        QTest::newRow("2026") << QStringLiteral("dtv-tso-2026.json");
        QTest::newRow("2027") << QStringLiteral("dtv-tso-2027.json");
    }
    void dtvEinzelUnveraendert()
    {
        QFETCH(QString, datei);
        Regelwerk alt, neu;
        QVERIFY(lade(lies(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema1/") + datei), alt));
        QVERIFY(lade(lies(QStringLiteral(TZ_REGELWERK_ORDNER "/") + datei), neu));
        QStringList klasseE;
        bool einzel = false; // Solo und Synchro Duo haben eigene Einträge (tst_solosynchro)
        for (const QString &z : regelwerkWerteText(neu).split(u'\n')) {
            if (!z.startsWith(u' '))
                einzel = z.startsWith(QLatin1String("art Einzel"));
            if (einzel && z.startsWith(QLatin1String("  klassentaenze E ")))
                klasseE << z.trimmed();
        }
        QCOMPARE(klasseE, (QStringList{QStringLiteral("klassentaenze E Standard ohne=[] anzahl=1"),
                                       QStringLiteral("klassentaenze E Latein ohne=[] anzahl=1")}));
        const bool neu2027 = datei == QLatin1String("dtv-tso-2027.json");
        auto ohneFormation = [neu2027](const Regelwerk &r) {
            QStringList z = regelwerkWerteText(r).split(u'\n');
            bool formation = false; // eingerückte Zeilen gehören zur Art darüber
            z.removeIf([&formation, neu2027](const QString &x) {
                if (!x.startsWith(u' '))
                    formation = x.startsWith(QLatin1String("art "))
                                && QRegularExpression(QStringLiteral("Formation|SmallGroup|Solo|Duo")).match(x).hasMatch();
                if (formation || x.startsWith(QLatin1String("  klassentaenze E ")))
                    return true;
                // Revision 11 (2026-12-29): Startgruppen, Klassen und Formen nach F I 2.1 und 4.x (tst_einzelzulassung).
                if (neu2027)
                    for (const char *k : {"art Einzel ", "  gruppenklassen ", "  form IET ", "  form SQ ", "  form SA ", "offen ", "nichtUmgesetzt ",
                                          "runden.zwischenrundenHoechstens ", "runden.tabelle 193-", "runden.tabelle 242-", "runden.tabelle 97-", "doppelstart.matrix Senioren I ", "pausen "})
                        if (x.startsWith(QLatin1String(k)))
                            return true;
                if (x.startsWith(u' ') && x.contains(QLatin1String("BSW")) && x.trimmed().startsWith(QLatin1String("form BSW")))
                    return true; // Breitensportwettbewerb, seit 2026 Revision 3 und 2027 Revision 8
                for (const char *k : {"schema=", "bezeichnung=", "stand=", "quelle=", "pruefsumme=", "rechengrundlage=", "inhaltLaenge=", "revision=",
                                      "errechneteKombination"})
                    if (x.startsWith(QLatin1String(k)))
                        return true;
                return false;
            });
            return z.join(u'\n').remove(QStringLiteral("|BSW")); // Klasse des Breitensports
        };
        const QStringList n = ohneFormation(neu).split(u'\n'), a = ohneFormation(alt).split(u'\n');
        for (qsizetype i = 0; i < std::min(n.size(), a.size()); ++i)
        {
            QString soll = a[i];
            if (neu2027) // Revision 11: höchstens sieben (6.5.4.4), Einladung mit int. Beteiligung (6.5.4.5), Aufstieg nur in der ESV (E 8.3.1)
                soll.replace(QLatin1String("endrundeHoechstens=8"), QLatin1String("endrundeHoechstens=7"))
                    .replace(QLatin1String("formen=[IT|EL]"), QLatin1String("formen=[IT|EL|IET]"))
                    .replace(QLatin1String("schalter ja ja "), QLatin1String("schalter ja nein "));
            QVERIFY2(n[i] == soll, qPrintable(n[i] + QStringLiteral("\n  statt ") + soll));
        }
        QCOMPARE(n.size(), a.size());
    }

    // Prüfsumme über die kanonische Form, wie bei Schema 1; Schema-2-Felder
    // gehören zur Rechengrundlage, Kommentare nicht.
    void pruefsummeSchema2()
    {
        const QByteArray roh = lies(kSchema2 + QStringLiteral("/einzel-dtv.json"));
        Regelwerk a, b;
        QVERIFY(lade(roh, a));
        QJsonObject o = QJsonDocument::fromJson(roh).object();
        QJsonObject ab = o["ablaeufe"].toObject(), e = ab["einzel"].toObject();
        e["kommentar"] = QStringLiteral("nur Text");
        ab["einzel"] = e;
        o["ablaeufe"] = ab;
        QVERIFY(lade(QJsonDocument(o).toJson(QJsonDocument::Indented), b));
        QVERIFY(a.pruefsumme != b.pruefsumme);
        QCOMPARE(a.pruefsummeRechengrundlage, b.pruefsummeRechengrundlage);
    }

    // Schema-2-Felder in einer Schema-1-Datei: wie bisher nur Warnung, kein
    // Lesen (Schema 1 bleibt unverändert).
    void schema2FelderInSchema1NurWarnung()
    {
        QJsonObject o = QJsonDocument::fromJson(lies(kDtvSchema1)).object();
        o["ablaeufe"] = QJsonObject{{"x", 1}};
        Regelwerk r;
        QString f;
        QStringList w;
        QVERIFY2(lade(QJsonDocument(o).toJson(), r, &f, &w), qPrintable(f));
        QVERIFY(w.join(u'\n').contains(QStringLiteral("Feld ablaeufe: unbekannt, wird ignoriert")));
        QVERIFY(r.ablaeufe.implizit);
    }

    // Equality-Block (regeln.equality, Paket 1): Schema 1 und 2 lesen ihn gleich;
    // ein unbekanntes Feld darin ist in Schema 1 eine Warnung, in Schema 2 ein
    // Fehler. Unbekannte Kürzel/Startgruppen und fehlende Pflichtfelder lehnen ab.
    void equalityBlockSchema1Und2()
    {
        auto equality = [](QJsonObject o, const char *feld, const QJsonValue &wert, bool entfernen = false) {
            QJsonObject r = o["regeln"].toObject();
            QJsonObject e = r["equality"].toObject();
            if (entfernen)
                e.remove(QLatin1String(feld));
            else
                e[QLatin1String(feld)] = wert;
            r["equality"] = e;
            o["regeln"] = r;
            return QJsonDocument(o).toJson();
        };
        const QJsonObject s1 = QJsonDocument::fromJson(lies(kDtvSchema1)).object();
        const QJsonObject s2 = QJsonDocument::fromJson(lies(kSchema2 + QStringLiteral("/einzel-dtv.json"))).object();
        for (const QJsonObject *o : {&s1, &s2}) {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(QJsonDocument(*o).toJson(), r, &f), qPrintable(f));
            QVERIFY(r.regeln.equality.vorhanden);
            QCOMPARE(r.regeln.equality.serien, (std::vector<std::string>{"Senioren Gold", "Senioren Diamond"}));
            QCOMPARE(r.regeln.equality.naechstjuengereAb, std::string("Hauptgruppe II"));
        }
        // Unbekanntes Feld: Schema 1 Warnung, Schema 2 Fehler mit Feldpfad.
        {
            Regelwerk r;
            QString f;
            QStringList w;
            QVERIFY2(lade(equality(s1, "zusatz", 1), r, &f, &w), qPrintable(f));
            QVERIFY2(w.join(u'\n').contains(QStringLiteral("Feld regeln.equality.zusatz: unbekannt, wird ignoriert")),
                     qPrintable(w.join(u'\n')));
            QVERIFY(r.regeln.equality.vorhanden);
        }
        {
            Regelwerk r;
            QString f;
            QVERIFY(!lade(equality(s2, "zusatz", 1), r, &f));
            QVERIFY2(f.contains(QStringLiteral("Feld regeln.equality.zusatz: unbekannt (in Schema 2 nicht zulässig)")),
                     qPrintable(f));
        }
        // Fehler in beiden Schemata.
        struct Fall {
            const char *feld;
            QJsonValue wert;
            bool entfernen;
            const char *erwartet;
        };
        const Fall faelle[] = {
            {"turnierformen", QJsonArray{"OT", "XX"}, false, "Feld regeln.equality.turnierformen[1]: Turnierform „XX“ in keiner Wettbewerbsart"},
            {"startgruppen", QJsonArray{"Hauptgruppe", "Senioren VI"}, false,
             "Feld regeln.equality.startgruppen[1]: Startgruppe „Senioren VI“ in keiner Wettbewerbsart"},
            {"gueltigBis", "31.12.2027", false, "Feld regeln.equality.gueltigBis: Datum JJJJ-MM-TT oder leer erwartet"},
            {"naechstjuengereAb", "Jugend", false, "Feld regeln.equality.naechstjuengereAb: nicht in altersfolge"},
            {"aufstiegswertung", QJsonValue(), true, "Feld regeln.equality.aufstiegswertung: fehlt (Pflichtfeld)"},
            {"fundstellen", QJsonObject{{"turnierformen", "F I 5.2.2.1"}}, false, "Feld regeln.equality.fundstellen.pilot: fehlt"},
        };
        for (const Fall &x : faelle)
            for (const QJsonObject *o : {&s1, &s2}) {
                Regelwerk r;
                QString f;
                QVERIFY2(!lade(equality(*o, x.feld, x.wert, x.entfernen), r, &f), x.feld);
                QVERIFY2(f.contains(QString::fromUtf8(x.erwartet)), qPrintable(f));
            }
    }

    // Doppelstart-Block (regeln.doppelstart, Paket 1): wie Equality.
    void doppelstartBlockSchema1Und2()
    {
        auto aendere = [](QJsonObject o, const std::function<void(QJsonObject &)> &f) {
            QJsonObject r = o["regeln"].toObject();
            QJsonObject d = r["doppelstart"].toObject();
            f(d);
            r["doppelstart"] = d;
            o["regeln"] = r;
            return QJsonDocument(o).toJson();
        };
        const QJsonObject s1 = QJsonDocument::fromJson(lies(kDtvSchema1)).object();
        const QJsonObject s2 = QJsonDocument::fromJson(lies(kSchema2 + QStringLiteral("/einzel-dtv.json"))).object();
        for (const QJsonObject *o : {&s1, &s2}) {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(QJsonDocument(*o).toJson(), r, &f), qPrintable(f));
            QVERIFY(r.regeln.doppelstart.vorhanden);
            QCOMPARE(r.regeln.doppelstart.matrix.size(), std::size_t(12));
            QCOMPARE(r.regeln.doppelstart.zeile("Senioren I")->strittig.size(), std::size_t(1));
            QCOMPARE(r.regeln.doppelstart.klassenausnahmen.size(), std::size_t(3));
        }
        auto zusatz = [](QJsonObject &d) { d["zusatz"] = 1; };
        {
            Regelwerk r;
            QString f;
            QStringList w;
            QVERIFY2(lade(aendere(s1, zusatz), r, &f, &w), qPrintable(f));
            QVERIFY2(w.join(u'\n').contains(QStringLiteral("Feld regeln.doppelstart.zusatz: unbekannt, wird ignoriert")),
                     qPrintable(w.join(u'\n')));
        }
        {
            Regelwerk r;
            QString f;
            QVERIFY(!lade(aendere(s2, zusatz), r, &f));
            QVERIFY2(f.contains(QStringLiteral("Feld regeln.doppelstart.zusatz: unbekannt (in Schema 2 nicht zulässig)")),
                     qPrintable(f));
        }
        auto zeile = [](int i, const std::function<void(QJsonObject &)> &g) {
            return [i, g](QJsonObject &d) {
                QJsonArray m = d["matrix"].toArray();
                QJsonObject z = m[i].toObject();
                g(z);
                m[i] = z;
                d["matrix"] = m;
            };
        };
        struct Fall {
            std::function<void(QJsonObject &)> f;
            const char *erwartet;
        };
        const Fall faelle[] = {
            {zeile(0, [](QJsonObject &z) { z["startberechtigt"] = QJsonArray{"Kinder I", "Kinder III"}; }),
             "Feld regeln.doppelstart.matrix[0].startberechtigt[1]: Startgruppe „Kinder III“ in keiner Wettbewerbsart"},
            {zeile(1, [](QJsonObject &z) { z["einstufung"] = "Kinder I"; }), "Feld regeln.doppelstart.matrix[1].einstufung: „Kinder I“ doppelt"},
            {zeile(7, [](QJsonObject &z) { z["strittig"] = QJsonArray{QJsonObject{{"startgruppe", "Jugend"}, {"hinweis", "x"}}}; }),
             "Feld regeln.doppelstart.matrix[7].strittig[0].startgruppe: nicht in startberechtigt"},
            {zeile(2, [](QJsonObject &z) { z.remove("fundstelle"); }), "Feld regeln.doppelstart.matrix[2].fundstelle"},
            {[](QJsonObject &d) { d["ausgeschlosseneKlassen"] = QJsonArray{"Z"}; },
             "Feld regeln.doppelstart.ausgeschlosseneKlassen[0]: Startklasse „Z“ in keiner Wettbewerbsart"},
            {[](QJsonObject &d) { d["matrix"] = QJsonArray{}; }, "Feld regeln.doppelstart.matrix: darf nicht leer sein"},
            {[](QJsonObject &d) { d["fundstellen"] = QJsonObject{{"nachmeldung", "C 12.4.1"}}; },
             "Feld regeln.doppelstart.fundstellen.doppelstart: fehlt (Pflichtfeld)"},
            {[](QJsonObject &d) {
                 QJsonArray k = d["klassenausnahmen"].toArray();
                 QJsonObject x = k[0].toObject();
                 x["einstufungen"] = QJsonArray{"Unter 21"};
                 k[0] = x;
                 d["klassenausnahmen"] = k;
             },
             "Feld regeln.doppelstart.klassenausnahmen[0].einstufungen[0]: nicht in matrix"},
        };
        for (const Fall &x : faelle)
            for (const QJsonObject *o : {&s1, &s2}) {
                Regelwerk r;
                QString f;
                QVERIFY2(!lade(aendere(*o, x.f), r, &f), x.erwartet);
                QVERIFY2(f.contains(QString::fromUtf8(x.erwartet)), qPrintable(f));
            }
    }

    // Block kombinierter Turniere (regeln.kombiniert, Paket 1): wie Doppelstart.
    void kombiniertBlockSchema1Und2()
    {
        auto aendere = [](QJsonObject o, const std::function<void(QJsonObject &)> &f) {
            QJsonObject r = o["regeln"].toObject();
            QJsonObject k = r["kombiniert"].toObject();
            f(k);
            r["kombiniert"] = k;
            o["regeln"] = r;
            return QJsonDocument(o).toJson();
        };
        const QJsonObject s1 = QJsonDocument::fromJson(lies(kDtvSchema1)).object();
        const QJsonObject s2 = QJsonDocument::fromJson(lies(kSchema2 + QStringLiteral("/einzel-dtv.json"))).object();
        for (const QJsonObject *o : {&s1, &s2}) {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(QJsonDocument(*o).toJson(), r, &f), qPrintable(f));
            const Kombinationsregeln &k = r.regeln.kombiniert;
            QVERIFY(k.vorhanden);
            QCOMPARE(k.hoechstens, 2);
            QCOMPARE(k.gruppenfolge.size(), std::size_t(12));
            QCOMPARE(k.klassenpaare.size(), std::size_t(3));
            QVERIFY(k.hoehereKlasseBehaeltGesamt);
            QVERIFY(k.ueberEineGruppeMitAusnahme && k.genehmigungPflicht);
            QVERIFY(k.bereich("Jugend") && k.bereich("Jugend")->aeltereBehaeltGesamt);
            QVERIFY(k.bereich("Senioren II") && !k.bereich("Senioren II")->aeltereBehaeltGesamt);
            QVERIFY(!k.bereich("Unter 21"));
            QCOMPARE(k.fundstelle("genehmigung"), std::string("F I 6.2.7"));
        }
        auto zusatz = [](QJsonObject &k) { k["zusatz"] = 1; };
        {
            Regelwerk r;
            QString f;
            QStringList w;
            QVERIFY2(lade(aendere(s1, zusatz), r, &f, &w), qPrintable(f));
            QVERIFY2(w.join(u'\n').contains(QStringLiteral("Feld regeln.kombiniert.zusatz: unbekannt, wird ignoriert")),
                     qPrintable(w.join(u'\n')));
        }
        {
            Regelwerk r;
            QString f;
            QVERIFY(!lade(aendere(s2, zusatz), r, &f));
            QVERIFY2(f.contains(QStringLiteral("Feld regeln.kombiniert.zusatz: unbekannt (in Schema 2 nicht zulässig)")),
                     qPrintable(f));
        }
        struct Fall {
            std::function<void(QJsonObject &)> f;
            const char *erwartet;
        };
        const Fall faelle[] = {
            {[](QJsonObject &k) { k["klassenpaare"] = QJsonArray{QJsonValue(QJsonArray{"C", "Z"})}; },
             "Feld regeln.kombiniert.klassenpaare[0][1]: Startklasse „Z“ in keiner Wettbewerbsart"},
            {[](QJsonObject &k) { k["klassenpaare"] = QJsonArray{QJsonValue(QJsonArray{"C"})}; },
             "Feld regeln.kombiniert.klassenpaare[0]: Paar aus zwei verschiedenen Startklassen erwartet"},
            {[](QJsonObject &k) { k["gruppenfolge"] = QJsonArray{"Jugend", "Kinder III"}; },
             "Feld regeln.kombiniert.gruppenfolge[1]: Startgruppe „Kinder III“ in keiner Wettbewerbsart"},
            {[](QJsonObject &k) { k["gesamtergebnisKlasse"] = "beide"; }, "Feld regeln.kombiniert.gesamtergebnisKlasse: unbekannter Wert „beide“"},
            {[](QJsonObject &k) {
                 QJsonArray a = k["altersbereiche"].toArray();
                 QJsonObject b = a[1].toObject();
                 b["startgruppen"] = QJsonArray{"Jugend"};
                 a[1] = b;
                 k["altersbereiche"] = a;
             },
             "Feld regeln.kombiniert.altersbereiche[1].startgruppen[0]: „Jugend“ schon in einem anderen Altersbereich"},
            {[](QJsonObject &k) {
                 QJsonArray a = k["altersbereiche"].toArray();
                 QJsonObject b = a[1].toObject();
                 b["startgruppen"] = QJsonArray{"Unter 21"};
                 a[1] = b;
                 k["altersbereiche"] = a;
             },
             "Feld regeln.kombiniert.altersbereiche[1].startgruppen[0]: nicht in gruppenfolge"},
            {[](QJsonObject &k) { k["fundstellen"] = QJsonObject{{"kombiniert", "F I 6.1"}}; },
             "Feld regeln.kombiniert.fundstellen.ergebnis: fehlt (Pflichtfeld)"},
            {[](QJsonObject &k) { k.remove("klassenpaare"); }, "Feld regeln.kombiniert.klassenpaare"},
        };
        for (const Fall &x : faelle)
            for (const QJsonObject *o : {&s1, &s2}) {
                Regelwerk r;
                QString f;
                QVERIFY2(!lade(aendere(*o, x.f), r, &f), x.erwartet);
                QVERIFY2(f.contains(QString::fromUtf8(x.erwartet)), qPrintable(f));
            }
    }

    // Block regeln.errechneteKombination (F I 4.2.2, 6.8.3.2; Revision 6).
    void errechneteKombinationBlock()
    {
        const QJsonObject s2 = QJsonDocument::fromJson(lies(QStringLiteral(TZ_REGELWERK_ORDNER "/dtv-tso-2027.json"))).object();
        const QJsonObject s1 = QJsonDocument::fromJson(lies(kDtvSchema1)).object();
        const QJsonObject block = s2["regeln"].toObject()["errechneteKombination"].toObject();
        auto mit = [](QJsonObject o, const QJsonObject &k) {
            QJsonObject r = o["regeln"].toObject();
            r["errechneteKombination"] = k;
            o["regeln"] = r;
            return QJsonDocument(o).toJson();
        };
        for (const QJsonObject *o : {&s1, &s2}) {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(mit(*o, block), r, &f), qPrintable(f));
            const Errechnungsregeln &k = r.regeln.errechneteKombination;
            QVERIFY(k.vorhanden);
            QCOMPARE(k.meisterschaften.size(), std::size_t(2));
            QCOMPARE(k.meisterschaften[0].startgruppe, std::string("Unter 21"));
            QVERIFY(k.meisterschaften[0].startklasse.empty());
            QCOMPARE(k.meisterschaften[1].startklasse, std::string("S"));
            QCOMPARE(k.fundstelle("ergebnis"), std::string("F I 6.8.3.2"));
        }
        {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(QJsonDocument(s1).toJson(), r, &f), qPrintable(f));
            QVERIFY(!r.regeln.errechneteKombination.vorhanden); // optional
        }
        struct Fall {
            std::function<void(QJsonObject &)> f;
            const char *erwartet;
        };
        const Fall faelle[] = {
            {[](QJsonObject &k) { k["meisterschaften"] = QJsonArray{QJsonObject{{"turnierform", "DM"}, {"startgruppe", "Kinder III"}}}; },
             "Feld regeln.errechneteKombination.meisterschaften[0]: Turnierform, Startgruppe und Startklasse"},
            {[](QJsonObject &k) { k["meisterschaften"] = QJsonArray{"DM"}; }, "Feld regeln.errechneteKombination.meisterschaften[0]: Objekt erwartet"},
            {[](QJsonObject &k) { k["fundstellen"] = QJsonObject{{"ergebnis", "F I 6.8.3.2"}}; },
             "Feld regeln.errechneteKombination.fundstellen.meisterschaften: fehlt"},
        };
        for (const Fall &x : faelle)
            for (const QJsonObject *o : {&s1, &s2}) {
                QJsonObject k = block;
                x.f(k);
                Regelwerk r;
                QString f;
                QVERIFY2(!lade(mit(*o, k), r, &f), x.erwartet);
                QVERIFY2(f.contains(QString::fromUtf8(x.erwartet)), qPrintable(f));
            }
        QJsonObject zusatz = block;
        zusatz["zusatz"] = 1;
        Regelwerk r;
        QString f;
        QVERIFY(!lade(mit(s2, zusatz), r, &f));
        QVERIFY2(f.contains(QStringLiteral("Feld regeln.errechneteKombination.zusatz: unbekannt")), qPrintable(f));
    }

    // Gezielt fehlerhafte Varianten: jede Prüfregel lehnt mit Feldpfad ab.
    void fehlerhafteVariantenAbgelehnt_data()
    {
        QTest::addColumn<QString>("basis");
        QTest::addColumn<QJsonArray>("aenderungen");
        QTest::addColumn<QString>("erwartet");
        const QJsonObject d = QJsonDocument::fromJson(lies(kSchema2 + QStringLiteral("/fehlerfaelle.json"))).object();
        const QJsonArray faelle = d.value(QLatin1String("faelle")).toArray();
        QVERIFY(faelle.size() >= 60);
        for (const QJsonValue &v : faelle) {
            const QJsonObject f = v.toObject();
            QTest::newRow(qPrintable(f["regel"].toString())) << f["basis"].toString() << f["aenderungen"].toArray()
                                                             << f["erwartet"].toString();
        }
    }
    void fehlerhafteVariantenAbgelehnt()
    {
        QFETCH(QString, basis);
        QFETCH(QJsonArray, aenderungen);
        QFETCH(QString, erwartet);
        QJsonValue o = QJsonDocument::fromJson(lies(kSchema2 + u'/' + basis)).object();
        for (const QJsonValue &a : aenderungen)
            o = aendere(o, a.toObject().value(QLatin1String("pfad")).toArray(), 0, a.toObject());
        Regelwerk r;
        r.fassung = "unberuehrt";
        QString fehler;
        const bool ok = lade(QJsonDocument(o.toObject()).toJson(), r, &fehler);
        QVERIFY2(!ok, "Variante wurde angenommen (stiller Rückfall?)");
        QVERIFY2(fehler.contains(erwartet), qPrintable(QStringLiteral("erwartet: %1\nbekommen:\n%2").arg(erwartet, fehler)));
        QCOMPARE(r.fassung, std::string("unberuehrt")); // abgelehnt: Ziel unverändert
    }

    // Jede Basisdatei ist ohne Änderung gültig (sonst prüften die Varianten nichts).
    void basisdateienDerVariantenGueltig()
    {
        for (const char *n : {"einzel-dtv.json", "formation-dtv.json", "mannschaft-dtv.json", "showdance-wdsf.json", "hoffnungsrunde.json"}) {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(lies(kSchema2 + u'/' + QLatin1String(n)), r, &f), qPrintable(f));
        }
    }

    // Ein Wert in kanonischer Form: kompakt, Schlüssel sortiert, UTF-8 ohne Escapes.
    void kompakterWertKanonisch()
    {
        const auto wert = [](const char *json) { return kompakterWert(QJsonDocument::fromJson('[' + QByteArray(json) + ']').array().first()); };
        QCOMPARE(wert("3"), QStringLiteral("3"));
        QCOMPARE(wert("0.5"), QStringLiteral("0.5"));
        QCOMPARE(wert("true"), QStringLiteral("true"));
        QCOMPARE(wert("null"), QStringLiteral("null"));
        QCOMPARE(wert("\"für \\\"alle\\\"\""), QStringLiteral("\"für \\\"alle\\\"\""));
        QCOMPARE(wert("[ 1, [ 2, \"a\" ] ]"), QStringLiteral("[1,[2,\"a\"]]"));
        QCOMPARE(wert("{ \"b\": 1, \"a\": { \"d\": [], \"c\": {} } }"), QStringLiteral("{\"a\":{\"c\":{},\"d\":[]},\"b\":1}"));
    }

    // Der Kern vergleicht Bausteinparameter wörtlich: Was der Regelwerkslader liest,
    // muss nach Speichern und Laden der Veranstaltung Zeichen für Zeichen gleich sein.
    void parameterGleichAusRegelwerkUndVeranstaltung()
    {
        Rundenschnappschuss sn;
        sn.ablauf = "einzel";
        sn.wertung = "kreuze";
        bool mitListe = false;
        for (const char *n : {"formation-dtv.json", "hoffnungsrunde.json", "showdance-wdsf.json"}) {
            Regelwerk r;
            QString f;
            QVERIFY2(lade(lies(kSchema2 + u'/' + QLatin1String(n)), r, &f), qPrintable(f));
            for (const Ablaufdefinition &a : r.ablaeufe.ablaeufe)
                for (const Phase &p : a.phasen)
                    if (p.auswahl && !p.auswahl->parameter.empty() && findeBaustein(p.auswahl->kennung)->umgesetzt) { // anderes lehnt die Datei ab
                        sn.bausteine.push_back({Facette::Auswahl, p.auswahl->kennung, p.auswahl->parameter});
                        for (const auto &[name, wert] : p.auswahl->parameter)
                            mitListe = mitListe || wert.front() == '[';
                    }
        }
        QVERIFY(mitListe); // sonst prüft der Vergleich nur einfache Werte
        Veranstaltung v, w;
        v.turniere.resize(1);
        v.turniere[0].runden.resize(1);
        v.turniere[0].runden[0].schnappschuss = sn;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        const auto &gelesen = w.turniere.at(0).runden.at(0).schnappschuss.bausteine;
        QCOMPARE(gelesen.size(), sn.bausteine.size());
        for (std::size_t i = 0; i < gelesen.size(); ++i)
            QCOMPARE(gelesen[i].parameter, sn.bausteine[i].parameter);
    }

    // Katalog: jede Kennung genau einmal; Auswertung = kern/verfahren.h.
    void bausteinkatalog()
    {
        std::set<std::string> k;
        for (const Bausteinbeschreibung &b : tz::bausteinkatalog())
            QVERIFY2(k.insert(b.kennung).second, b.kennung.c_str());
        for (const char *x : {"kreuzsumme@1", "skating@1", "majoritaet@1", "ajs-3"}) {
            const Bausteinbeschreibung *b = findeBaustein(x);
            QVERIFY(b && b->umgesetzt && b->facette == Facette::Auswertung);
        }
        for (const char *x : {"ziffernsumme@1", "rangschnitt@1", "rundentabelle@1"})
            QVERIFY(findeBaustein(x) && !findeBaustein(x)->umgesetzt);
        for (const char *x : {"einzel-tso-runden@1", "einzel-tso-schnitt@1", "platz-nach-rangschluessel@1", "gruppen-gelost@1",
                              "stichrunde-skating@1", "kreuzmehrheit@1", "folge-gelost-je-runde@1", "untere-wr@1"})
            QVERIFY(findeBaustein(x) && findeBaustein(x)->umgesetzt);
        QVERIFY(!findeBaustein("skating"));   // keine Ergänzung der Version
        QVERIFY(!findeBaustein("skating@2")); // keine andere Version
    }
};

QTEST_GUILESS_MAIN(TstRegelwerkSchema2)
#include "tst_regelwerkschema2.moc"
