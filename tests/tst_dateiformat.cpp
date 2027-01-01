// Hält die Beschreibung der Veranstaltungsdatei (dateiformat/) und den Code
// zusammen: Schema, Beispiele und Änderungsprotokoll. Hilfsprogramme in anderen
// Repositories lesen die Datei nach dieser Beschreibung. Wer ein Feld ergänzt,
// sieht hier, was nachzuziehen ist (dateiformat/README.md).
#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "netz/protokoll.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTest>

#include <functional>

using namespace tz;
using namespace Qt::StringLiterals;

namespace {

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
QJsonObject liesJson(const QString &pfad) { return QJsonDocument::fromJson(lies(pfad)).object(); }
const QString kOrdner = QStringLiteral(TZ_DATEIFORMAT);

// So viel JSON-Schema, wie die Datei benutzt. Strenger als für Leser vorgesehen: Ein Feld, das im
// Schema fehlt, ist hier ein Fehler; Leser sollen es übergehen. `benutzt` sammelt die Schemastellen
// der gesehenen Felder.
struct Pruefer {
    QJsonObject wurzel = liesJson(kOrdner + "/veranstaltung.schema.json"_L1);
    QSet<QString> benutzt;

    QString pruefe(const QJsonValue &w, const QJsonObject &s, const QString &stelle, const QString &wo)
    {
        static const QSet<QString> bekannt{"$schema", "$comment", "$defs", "$ref", "title", "description", "x-seit", "type", "enum", "minimum", "maximum",
                                           "minLength", "minItems", "maxItems", "minProperties", "items", "required", "properties", "additionalProperties"};
        for (const QString &k : s.keys())
            if (!bekannt.contains(k))
                return wo + ": Prüfer kennt "_L1 + k + " nicht"_L1;
        if (const QString r = s["$ref"].toString(); !r.isEmpty()) {
            const QString name = r.section(u'/', -1);
            return pruefe(w, wurzel["$defs"][name].toObject(), name, wo);
        }
        const QString typ = s["type"].toString();
        const bool passt = (typ == "string"_L1 && w.isString()) || (typ == "boolean"_L1 && w.isBool()) || (typ == "array"_L1 && w.isArray())
                           || (typ == "object"_L1 && w.isObject()) || (typ == "number"_L1 && w.isDouble())
                           || (typ == "integer"_L1 && w.isDouble() && w.toDouble() == double(w.toInteger()));
        if (!passt)
            return wo + ": kein "_L1 + typ;
        if (s.contains("enum") && !s["enum"].toArray().contains(w))
            return wo + ": Wert nicht vorgesehen: "_L1 + w.toString();
        if ((s.contains("minimum") && w.toDouble() < s["minimum"].toDouble()) || (s.contains("maximum") && w.toDouble() > s["maximum"].toDouble()))
            return wo + ": außerhalb der Grenzen"_L1;
        if (w.toString().size() < s["minLength"].toInt())
            return wo + ": zu kurz"_L1;
        if (w.isArray()) {
            const QJsonArray a = w.toArray();
            if (a.size() < s["minItems"].toInt() || (s.contains("maxItems") && a.size() > s["maxItems"].toInt()))
                return wo + ": falsche Länge"_L1;
            for (const auto &x : a)
                if (const QString e = pruefe(x, s["items"].toObject(), stelle + "[]"_L1, wo + "[]"_L1); !e.isEmpty())
                    return e;
        }
        // Eigenes Format, anderswo beschrieben: Inhalt nicht prüfen.
        if (w.isObject() && !s["additionalProperties"].toBool()) {
            const QJsonObject o = w.toObject(), felder = s["properties"].toObject();
            if (o.size() < s["minProperties"].toInt())
                return wo + ": leer"_L1;
            for (const auto &x : s["required"].toArray())
                if (!o.contains(x.toString()))
                    return wo + ": fehlt "_L1 + x.toString();
            for (auto it = o.begin(); it != o.end(); ++it) {
                if (!felder.contains(it.key()) && s["additionalProperties"].isObject()) { // freie Schlüssel, z. B. IDs
                    if (const QString e = pruefe(it.value(), s["additionalProperties"].toObject(), stelle + "{}"_L1, wo + u'.' + it.key()); !e.isEmpty())
                        return e;
                    continue;
                }
                if (!felder.contains(it.key()))
                    return wo + ": nicht im Schema: "_L1 + it.key();
                const QString feld = stelle + u'.' + it.key();
                benutzt.insert(feld);
                if (const QString e = pruefe(it.value(), felder[it.key()].toObject(), feld, wo + u'.' + it.key()); !e.isEmpty())
                    return e;
            }
        }
        return {};
    }
    QString pruefe(const QJsonObject &datei) { return pruefe(datei, wurzel, u"Veranstaltung"_s, u"Veranstaltung"_s); }

    // Jedes Feld des Schemas mit seiner Stelle.
    template <class F> void jedesFeld(const F &f) const
    {
        gehe(wurzel, u"Veranstaltung"_s, f);
        const QJsonObject d = wurzel["$defs"].toObject();
        for (auto it = d.begin(); it != d.end(); ++it)
            gehe(it.value().toObject(), it.key(), f);
    }
    template <class F> static void gehe(const QJsonObject &s, const QString &stelle, const F &f)
    {
        const QJsonObject p = s["properties"].toObject();
        for (auto it = p.begin(); it != p.end(); ++it) {
            const QString feld = stelle + u'.' + it.key();
            f(feld, it.key(), it.value().toObject());
            gehe(it.value().toObject(), feld, f);
        }
        if (s.contains("items"))
            gehe(s["items"].toObject(), stelle + "[]"_L1, f);
    }
};

// Erster Unterschied zweier JSON-Werte, leer = gleich.
QString unterschied(const QJsonValue &a, const QJsonValue &b, const QString &wo)
{
    if (a.isObject() && b.isObject()) {
        const QJsonObject x = a.toObject(), y = b.toObject();
        for (const QString &k : y.keys())
            if (!x.contains(k))
                return wo + ": neu "_L1 + k;
        for (const QString &k : x.keys())
            if (const QString u = y.contains(k) ? unterschied(x[k], y[k], wo + u'.' + k) : wo + ": verloren "_L1 + k; !u.isEmpty())
                return u;
        return {};
    }
    if (a.isArray() && b.isArray() && a.toArray().size() == b.toArray().size()) {
        for (qsizetype i = 0; i < a.toArray().size(); ++i)
            if (const QString u = unterschied(a.toArray()[i], b.toArray()[i], wo + u'[' + QString::number(i) + u']'); !u.isEmpty())
                return u;
        return {};
    }
    return a == b ? QString() : wo + ": anderer Wert"_L1;
}

QStringList beispiele() { return QDir(kOrdner + "/beispiele"_L1).entryList({"*.json"}, QDir::Files, QDir::Name); }

} // namespace

class TstDateiformat : public QObject {
    Q_OBJECT
private slots:
    void beispiel_data()
    {
        QTest::addColumn<QString>("name");
        QVERIFY(beispiele().size() >= 3);
        for (const QString &n : beispiele())
            QTest::newRow(qPrintable(n)) << n;
    }
    // Entspricht dem Schema, wird geladen und unverändert zurückgeschrieben.
    void beispiel()
    {
        QFETCH(QString, name);
        const QJsonObject datei = liesJson(kOrdner + "/beispiele/"_L1 + name);
        QVERIFY(!datei.isEmpty());
        QCOMPARE(Pruefer().pruefe(datei), QString());
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(datei, v, &fehler), qPrintable(fehler));
        QCOMPARE(unterschied(datei, nachJson(v), u"Veranstaltung"_s), QString());
    }
    // Findet neue Felder im Code. Grenze: Ein Name, den es an anderer Stelle der Datei schon gibt, fällt nicht auf.
    void jederSchluesselStehtImSchema()
    {
        QSet<QString> bekannt{
            // nur Format 1 (migriereV1)
            "rolle", "staat", "fehlt",
            // Vorgaben, die nie geschrieben werden
            "vorgabe", "einzelkreuze", "zettel",
            // je Verband davor: tsoMitgeliefert, tsoInhalt usw.
            "Mitgeliefert", "Inhalt",
            // Inhalt des Regelwerks (docs/regelwerk-format.md) und Aufstiegstabelle (regelwerk/dtv-aufstieg.json)
            "fassung", "klassenfolge", "klassenOhnePunkte", "punkteHoechstens", "I", "II", "inKlasse", "bisPlatz",
            // Buchung vom Check-in, nur im Netz
            "eintraege", "startbuchVorher", "ruecknahme",
            // Vorlagendatei eines Layouts
            "layout", "bilder",
        };
        const Pruefer p;
        p.jedesFeld([&](const QString &, const QString &name, const QJsonObject &s) {
            bekannt.insert(name);
            for (const QJsonArray &werte : {s["enum"].toArray(), s["items"]["enum"].toArray()})
                for (const auto &w : werte)
                    bekannt.insert(w.toString());
        });
        static const QRegularExpression schluessel(uR"re((?:\{|\[|\(|\bu)"([A-Za-z][A-Za-z0-9]*)")re"_s);
        QStringList fehlt;
        for (const QString &datei : {u"speicher.cpp"_s, u"layoutdatei.cpp"_s}) {
            const QString text = QString::fromUtf8(lies(QStringLiteral(TZ_QUELLEN "/daten/") + datei));
            QVERIFY2(!text.isEmpty(), qPrintable(datei));
            for (auto it = schluessel.globalMatch(text); it.hasNext();)
                if (const QString k = it.next().captured(1); !bekannt.contains(k) && !fehlt.contains(k))
                    fehlt << k;
        }
        QVERIFY2(fehlt.isEmpty(), qPrintable("Im Code, aber nicht im Schema: "_L1 + fehlt.join(", "_L1)));
    }
    // AENDERUNGEN.md nennt jedes später ergänzte Feld in dem Abschnitt, auf den `x-seit` zeigt.
    void protokollNenntJedesFeld()
    {
        QHash<QString, QString> abschnitte;
        QString titel;
        for (const QString &z : QString::fromUtf8(lies(kOrdner + "/AENDERUNGEN.md"_L1)).split(u'\n')) {
            if (z.startsWith("## "_L1))
                titel = z.mid(3).trimmed();
            else
                abschnitte[titel] += z + u'\n';
        }
        const Pruefer p;
        for (int f = p.wurzel["properties"]["format"]["minimum"].toInt(); f <= kFormatHoechstens; ++f)
            QVERIFY2(abschnitte.contains(u"Format %1"_s.arg(f)), qPrintable(u"Abschnitt fehlt: Format %1"_s.arg(f)));
        QStringList fehlt;
        p.jedesFeld([&](const QString &feld, const QString &name, const QJsonObject &s) {
            const QString seit = s["x-seit"].toString();
            if (!seit.isEmpty() && seit != "Format 2"_L1 && !abschnitte.value(seit).contains(u'`' + name + u'`'))
                fehlt << feld + " ("_L1 + seit + u')';
        });
        QVERIFY2(fehlt.isEmpty(), qPrintable("Nicht im Protokoll: "_L1 + fehlt.join(", "_L1)));
    }
    // Turniere und Starter gehen im Mehrplatzbetrieb hin und zurück. Ein Stand, der ein Feld nicht kennt, schickt sie ohne
    // zurück, der Hauptrechner verliert es still. Deshalb bekommt jedes neue Feld eine neue Protokollnummer (netz/protokoll.h).
    void netzfelderJeProtokoll()
    {
        const Pruefer p;
        const QJsonObject defs = p.wurzel["$defs"].toObject();
        QSet<QString> felder, besucht;
        const std::function<void(const QJsonObject &, const QString &)> gehe = [&](const QJsonObject &s, const QString &stelle) {
            if (const QString r = s["$ref"].toString().section(u'/', -1); !r.isEmpty()) {
                if (!besucht.contains(r)) {
                    besucht.insert(r);
                    gehe(defs[r].toObject(), r);
                }
                return;
            }
            const QJsonObject e = s["properties"].toObject();
            for (auto it = e.begin(); it != e.end(); ++it) {
                const QString feld = stelle + u'.' + it.key();
                felder.insert(feld);
                gehe(it.value().toObject(), feld);
            }
            for (const char *k : {"items", "additionalProperties"})
                if (s[QLatin1String(k)].isObject())
                    gehe(s[QLatin1String(k)].toObject(), stelle + "[]"_L1);
        };
        for (const char *k : {"turniere", "starter"})
            gehe(p.wurzel["properties"][QLatin1String(k)].toObject(), QLatin1String(k));
        QVERIFY(felder.size() > 100);
        QStringList soll = felder.values();
        soll.sort();
        soll.prepend(u"Protokoll %1"_s.arg(netz::kProtokollVersion));
        const QString datei = QStringLiteral(TZ_NETZFELDER);
        const QStringList ist = QString::fromUtf8(lies(datei)).split(u'\n', Qt::SkipEmptyParts);
        QStringList neu, weg;
        for (const QString &z : soll)
            if (!ist.contains(z))
                neu << z;
        for (const QString &z : ist)
            if (!soll.contains(z))
                weg << z;
        QVERIFY2(neu.isEmpty() && weg.isEmpty(),
                 qPrintable("kProtokollVersion erhöhen, dann "_L1 + datei + " nachziehen. Neu: "_L1 + neu.join(", "_L1) + ". Weg: "_L1 + weg.join(", "_L1)));
    }
    void hoechstesFormat()
    {
        const Pruefer p;
        QCOMPARE(p.wurzel["properties"]["format"]["maximum"].toInt(), kFormatHoechstens);
    }
    // Prüfrunde 3, R3-VW-2: „Schreiben“ in der README nennt zu jeder Formatnummer, wofür sie nötig ist.
    void readmeNenntJedesFormat()
    {
        const QString readme = QString::fromUtf8(lies(kOrdner + "/README.md"_L1));
        const QString regel = readme.section("## Schreiben"_L1, 1).section("\n## "_L1, 0, 0).section("Die niedrigste Version"_L1, 1).section(u'\n', 0, 0);
        QVERIFY(!regel.isEmpty());
        for (int f = 3; f <= kFormatHoechstens; ++f)
            QVERIFY2(regel.contains(QRegularExpression(u"\\b%1\\b"_s.arg(f))), qPrintable(u"Format %1 fehlt"_s.arg(f)));
        for (const char *feld : {"nachmeldungOffen", "digitalAbgegeben", "esvRanglistenId", "ausfaelle", "dqPlatzFrei"})
            QVERIFY2(regel.contains(QLatin1String(feld)), feld);
    }
    // Ohne Beispiel bliebe ein Feld im Schema ungeprüft, etwa mit falschem Namen oder Typ. Steht zuletzt: Das
    // Anmelden der Regelwerke gilt für den ganzen Prozess, danach betten auch die Beispiele oben eines ein.
    void jedesFeldHatEinBeispiel()
    {
        Pruefer p;
        for (const QString &n : beispiele())
            QCOMPARE(p.pruefe(liesJson(kOrdner + "/beispiele/"_L1 + n)), QString());
        // Mit eingebettetem Regelwerk, wie das Programm speichert. In den Beispielen fehlt es, es hätte tausende Zeilen.
        QStringList meldungen;
        QVERIFY2(meldeMitgelieferteRegelwerkeAn(&meldungen, QStringLiteral(TZ_REGELWERK_ORDNER)) > 0, qPrintable(meldungen.join(u'\n')));
        for (const QString &n : beispiele()) {
            QJsonObject datei = liesJson(kOrdner + "/beispiele/"_L1 + n);
            datei.remove("regelwerk");
            Veranstaltung v;
            QString fehler;
            QVERIFY2(ausJson(datei, v, &fehler), qPrintable(n + ": "_L1 + fehler));
            const QJsonObject mit = nachJson(v);
            QVERIFY2(mit["regelwerk"].toObject()["tsoInhalt"].isObject(), qPrintable(n));
            QCOMPARE(p.pruefe(mit), QString());
        }
        QStringList ohne;
        p.jedesFeld([&](const QString &feld, const QString &, const QJsonObject &) {
            if (!p.benutzt.contains(feld))
                ohne << feld;
        });
        QVERIFY2(ohne.isEmpty(), qPrintable("Im Schema, aber in keinem Beispiel: "_L1 + ohne.join(", "_L1)));
    }
};

QTEST_GUILESS_MAIN(TstDateiformat)
#include "tst_dateiformat.moc"
