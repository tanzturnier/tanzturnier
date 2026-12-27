// Protokoll, Zugang und Brücke des KI-Assistenten (ADR-37), ohne Fenster und ohne Veranstaltung.
#include "assistent/bruecke.h"
#include "assistent/mcpserver.h"
#include "assistent/ort.h"
#include "assistent/schema.h"
#include "assistent/zugang.h"

#include <QDir>
#include <QDirIterator>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tz::assistent;

namespace {

QJsonObject json(const char *t) { return QJsonDocument::fromJson(t).object(); }
QByteArray zeile(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }

QJsonObject meta(const QString &fassung = QString::fromLatin1(kFassung))
{
    return {{"io.modelcontextprotocol/protocolVersion", fassung},
            {"io.modelcontextprotocol/clientInfo", QJsonObject{{"name", "Prüfprogramm"}, {"version", "1"}}},
            {"io.modelcontextprotocol/clientCapabilities", QJsonObject()}};
}

QByteArray neu(const QJsonValue &id, const QString &methode, QJsonObject params = {})
{
    params["_meta"] = meta();
    return zeile({{"jsonrpc", "2.0"}, {"id", id}, {"method", methode}, {"params", params}});
}

QByteArray alt(const QJsonValue &id, const QString &methode, const QJsonObject &params = {})
{
    return zeile({{"jsonrpc", "2.0"}, {"id", id}, {"method", methode}, {"params", params}});
}

const QJsonObject kWerkzeug{{"name", "echo"}, {"inputSchema", QJsonObject{{"type", "object"}}}};

// Ein Server, dessen Antworten sich zurückhalten lassen.
struct Pruefserver {
    QList<QJsonObject> aus;
    QList<std::function<void()>> gehalten;
    bool halten = false;
    McpServer s{QStringLiteral("9.9"), QStringLiteral("Anleitung"),
                [](auto fertig) { fertig(QJsonArray{kWerkzeug}); },
                [this](const QString &n, const QJsonObject &e, auto fertig) {
                    const auto los = [=] {
                        if (n == QLatin1String("echo"))
                            fertig({McpServer::textergebnis(e["t"].toString())});
                        else
                            fertig({{}, true});
                    };
                    if (halten)
                        gehalten << los;
                    else
                        los();
                }};
    Pruefserver()
    {
        QObject::connect(&s, &McpServer::sende, &s, [this](const QByteArray &z) {
            QVERIFY(!z.contains('\n'));
            aus << QJsonDocument::fromJson(z).object();
        });
    }
    QJsonObject nimm(const QByteArray &z)
    {
        aus.clear();
        s.nimm(z);
        return aus.isEmpty() ? QJsonObject() : aus.first();
    }
};

int code(const QJsonObject &o) { return o["error"].toObject()["code"].toInt(); }

QStringList namen(const QJsonObject &antwort)
{
    QStringList n;
    for (const QJsonValue &w : antwort["result"].toObject()["tools"].toArray())
        n << w.toObject()["name"].toString();
    return n;
}

QString text(const QJsonObject &antwort)
{
    return antwort["result"].toObject()["content"].toArray().at(0).toObject()["text"].toString();
}

} // namespace

class TestAssistent : public QObject {
    Q_OBJECT
    QTemporaryDir m_ort;

    // Brücke samt Mitschrift ihrer Ausgabe, ohne eigenen Prozess.
    struct Gegenstelle {
        Bruecke b{QStringLiteral("9.9")};
        QHash<QString, QJsonObject> antworten;
        QList<QJsonObject> mitteilungen;
        Gegenstelle()
        {
            QObject::connect(&b.mcp(), &McpServer::sende, &b, [this](const QByteArray &z) {
                const QJsonObject o = QJsonDocument::fromJson(z).object();
                if (o.contains("id"))
                    antworten[o["id"].toString()] = o;
                else
                    mitteilungen << o;
            });
        }
        QJsonObject frage(const QString &methode, const QJsonObject &params = {})
        {
            static int n = 0;
            const QString id = QStringLiteral("a%1").arg(++n);
            b.mcp().nimm(neu(id, methode, params));
            [&] { QTRY_VERIFY_WITH_TIMEOUT(antworten.contains(id), 8000); }();
            return antworten.value(id);
        }
        QJsonObject rufe(const QString &name, const QJsonObject &e = {}) { return frage(QStringLiteral("tools/call"), {{"name", name}, {"arguments", e}}); }
    };

private slots:
    void initTestCase()
    {
        QVERIFY(m_ort.isValid());
        qputenv("TANZTURNIER_ASSISTENT_ORT", m_ort.path().toUtf8());
    }

    void schema()
    {
        const QJsonObject s = json(R"({"type":"object","additionalProperties":false,"required":["a"],"properties":{
            "a":{"type":"string","enum":["x","y"]},"n":{"type":"integer","minimum":1,"maximum":5},
            "l":{"type":"array","maxItems":2,"items":{"type":"object","required":["t"],"properties":{"t":{"type":"string","maxLength":3}}}}}})");
        QCOMPARE(schemafehler(s, json(R"({"a":"x","n":3,"l":[{"t":"abc"}]})")), QString());
        for (const char *falsch : {R"({})", R"({"a":"z"})", R"({"a":1})", R"({"a":"x","n":2.5})", R"({"a":"x","n":0})", R"({"a":"x","n":6})",
                                   R"({"a":"x","n":"3"})", R"({"a":"x","b":1})", R"({"a":"x","l":{}})", R"({"a":"x","l":[1]})", R"({"a":"x","l":[{}]})",
                                   R"({"a":"x","l":[{"t":"abcd"}]})", R"({"a":"x","l":[{"t":""},{"t":""},{"t":""}]})", R"({"a":null})"})
            QVERIFY2(!schemafehler(s, json(falsch)).isEmpty(), falsch);
        QVERIFY(schemafehler(s, json(R"({"a":"x","l":[{"t":"abcd"}]})")).startsWith(QStringLiteral("l[0].t:")));
        QVERIFY(!schemafehler(s, QJsonValue(QJsonValue::Null)).isEmpty());
    }

    void neueFassung()
    {
        Pruefserver p;
        QJsonObject a = p.nimm(neu("d", "server/discover"));
        const QJsonObject e = a["result"].toObject();
        QCOMPARE(a["id"].toString(), QStringLiteral("d"));
        QCOMPARE(e["resultType"].toString(), QStringLiteral("complete"));
        QCOMPARE(e["supportedVersions"].toArray(), QJsonArray{QLatin1String(kFassung)});
        QVERIFY(e["capabilities"].toObject()["tools"].toObject()["listChanged"].toBool());
        QVERIFY(e.contains("ttlMs") && e.contains("cacheScope"));
        QCOMPARE(e["_meta"].toObject()["io.modelcontextprotocol/serverInfo"].toObject()["version"].toString(), QStringLiteral("9.9"));
        QCOMPARE(p.s.clientname(), QStringLiteral("Prüfprogramm"));
        a = p.nimm(neu(1, "tools/list"));
        QCOMPARE(namen(a), QStringList{"echo"});
        QCOMPARE(a["id"].toInt(), 1);
        QCOMPARE(text(p.nimm(neu(2, "tools/call", {{"name", "echo"}, {"arguments", QJsonObject{{"t", "Hüpf"}}}}))), QStringLiteral("Hüpf"));
        QCOMPARE(code(p.nimm(neu(3, "tools/call", {{"name", "gibtsnicht"}}))), -32602);
        QCOMPARE(code(p.nimm(neu(4, "ping"))), -32601); // gibt es in dieser Fassung nicht mehr
    }

    void falscheAnfragen()
    {
        Pruefserver p;
        QCOMPARE(code(p.nimm("{kein json")), -32700);
        QVERIFY(p.aus.first()["id"].isNull());
        QCOMPARE(code(p.nimm("[]")), -32600);
        QCOMPARE(code(p.nimm(R"({"id":1,"method":"tools/list"})")), -32600);
        QCOMPARE(code(p.nimm(R"({"jsonrpc":"2.0","id":null,"method":"tools/list"})")), -32600);
        QCOMPARE(code(p.nimm(R"({"jsonrpc":"2.0","id":1,"method":"tools/list","params":[1]})")), -32600);
        // Ohne Fassung und ohne initialize
        QCOMPARE(code(p.nimm(alt(1, "tools/list"))), -32602);
        QJsonObject m = meta(QStringLiteral("1900-01-01"));
        const QJsonObject f = p.nimm(alt(1, "tools/list", {{"_meta", m}}));
        QCOMPARE(code(f), -32022);
        QCOMPARE(f["error"].toObject()["data"].toObject()["requested"].toString(), QStringLiteral("1900-01-01"));
        m = meta();
        m.remove("io.modelcontextprotocol/clientCapabilities");
        QCOMPARE(code(p.nimm(alt(1, "tools/list", {{"_meta", m}}))), -32602);
        QCOMPARE(code(p.nimm(neu(1, "resources/list"))), -32601);
        QCOMPARE(code(p.nimm(neu(1, "tools/list", {{"cursor", "x"}}))), -32602);
        QCOMPARE(code(p.nimm(neu(1, "tools/call", {{"arguments", QJsonObject()}}))), -32602);
        QCOMPARE(code(p.nimm(neu(1, "tools/call", {{"name", "echo"}, {"arguments", QJsonArray()}}))), -32602);
        QCOMPARE(code(p.nimm(QByteArray(kHoechstlaenge + 1, 'x'))), -32600);
        // Leerzeilen, fremde Mitteilungen und Antworten bleiben ohne Antwort.
        for (const char *still : {"", "  ", R"({"jsonrpc":"2.0","method":"notifications/fremd"})", R"({"jsonrpc":"2.0","id":7,"result":{}})"}) {
            p.nimm(still);
            QVERIFY2(p.aus.isEmpty(), still);
        }
        QCOMPARE(namen(p.nimm(neu(1, "tools/list"))), QStringList{"echo"}); // danach geht es weiter
    }

    void clientnameOhneSteuerzeichen()
    {
        Pruefserver p;
        QJsonObject m = meta();
        m["io.modelcontextprotocol/clientInfo"] = QJsonObject{{"name", QStringLiteral("Bös\n\u202Eartig\t") + QString(100, QLatin1Char('x'))}};
        p.nimm(alt(1, "tools/list", {{"_meta", m}}));
        QVERIFY(p.s.clientname().startsWith(QStringLiteral("Bösartig")));
        QVERIFY(p.s.clientname().size() <= 40);
    }

    void alteFassung()
    {
        Pruefserver p;
        QJsonObject e = p.nimm(alt(0, "initialize", {{"protocolVersion", "2025-06-18"}, {"capabilities", QJsonObject()},
                                                     {"clientInfo", QJsonObject{{"name", "Altes Programm"}, {"version", "1"}}}}))["result"].toObject();
        QCOMPARE(e["protocolVersion"].toString(), QStringLiteral("2025-06-18"));
        QVERIFY(e.contains("serverInfo") && e.contains("instructions") && !e.contains("resultType"));
        p.nimm(R"({"jsonrpc":"2.0","method":"notifications/initialized"})");
        QVERIFY(p.aus.isEmpty());
        QVERIFY(p.nimm(alt(1, "ping")).contains("result"));
        const QJsonObject l = p.nimm(alt(2, "tools/list"));
        QCOMPARE(namen(l), QStringList{"echo"});
        QVERIFY(!l["result"].toObject().contains("resultType"));
        QCOMPARE(text(p.nimm(alt(3, "tools/call", {{"name", "echo"}, {"arguments", QJsonObject{{"t", "a"}}}}))), QStringLiteral("a"));
        p.aus.clear();
        p.s.werkzeugeGeaendert();
        QCOMPARE(p.aus.size(), 1);
        QCOMPARE(p.aus.first()["method"].toString(), QStringLiteral("notifications/tools/list_changed"));
        // Unbekannte Wunschfassung: der Server nennt seine.
        Pruefserver q;
        QCOMPARE(q.nimm(alt(0, "initialize", {{"protocolVersion", "2099-01-01"}}))["result"].toObject()["protocolVersion"].toString(), QStringLiteral("2025-11-25"));
    }

    void abo()
    {
        Pruefserver p;
        p.s.werkzeugeGeaendert();
        QVERIFY(p.aus.isEmpty()); // ohne Abo keine Meldung
        const QJsonObject b = p.nimm(neu("abo", "subscriptions/listen", {{"notifications", QJsonObject{{"toolsListChanged", true}, {"promptsListChanged", true}}}}));
        QCOMPARE(b["method"].toString(), QStringLiteral("notifications/subscriptions/acknowledged"));
        QCOMPARE(b["params"].toObject()["notifications"].toObject(), (QJsonObject{{"toolsListChanged", true}}));
        QCOMPARE(p.aus.size(), 1);
        p.aus.clear();
        p.s.werkzeugeGeaendert();
        QCOMPARE(p.aus.size(), 1);
        QCOMPARE(p.aus.first()["params"].toObject()["_meta"].toObject()["io.modelcontextprotocol/subscriptionId"].toString(), QStringLiteral("abo"));
        p.nimm(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"abo"}})");
        p.s.werkzeugeGeaendert();
        QVERIFY(p.aus.isEmpty());
        for (int i = 0; i < 8; ++i)
            p.nimm(neu(i, "subscriptions/listen", {{"notifications", QJsonObject{{"toolsListChanged", true}}}}));
        QCOMPARE(code(p.nimm(neu(99, "subscriptions/listen", {{"notifications", QJsonObject{{"toolsListChanged", true}}}}))), -32600);
    }

    void abbruchUndDoppelteId()
    {
        Pruefserver p;
        p.halten = true;
        p.nimm(neu(1, "tools/call", {{"name", "echo"}}));
        QVERIFY(p.aus.isEmpty());
        QCOMPARE(code(p.nimm(neu(1, "tools/call", {{"name", "echo"}}))), -32600);
        p.nimm(neu("1", "tools/call", {{"name", "echo"}})); // Text ist eine andere id
        QVERIFY(p.aus.isEmpty());
        p.nimm(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":1}})");
        for (const auto &g : std::as_const(p.gehalten))
            g();
        QCOMPARE(p.aus.size(), 1); // nur die nicht abgebrochene
        QCOMPARE(p.aus.first()["id"].toString(), QStringLiteral("1"));
        p.gehalten.clear();
        for (int i = 0; i < 32; ++i)
            p.nimm(neu(100 + i, "tools/call", {{"name", "echo"}}));
        QCOMPARE(code(p.nimm(neu(999, "tools/call", {{"name", "echo"}}))), -32600);
    }

    void zeilensammler()
    {
        Zeilensammler s(5);
        QList<QByteArray> z;
        int zuLang = 0;
        const auto nimm = [&](const QByteArray &d) { s.nimm(d, [&](const QByteArray &x) { z << x; }, [&] { ++zuLang; }); };
        nimm("ab");
        nimm("c\nde\n\n123456");
        nimm("789");
        nimm("0\nok\n");
        QCOMPARE(z, (QList<QByteArray>{"abc", "de", "", "ok"}));
        QCOMPARE(zuLang, 1);
    }

    void ausOhneSpur()
    {
        QDir(m_ort.path()).removeRecursively();
        QDir().mkpath(m_ort.path());
        Zugang z;
        QVERIFY(!z.laeuft());
        QVERIFY(z.findChildren<QObject *>().isEmpty());
        QVERIFY(QDir(m_ort.path()).entryList(QDir::AllEntries | QDir::System | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty());
        Gegenstelle g;
        QCOMPARE(namen(g.frage("tools/list")), QStringList{kStatuswerkzeug});
        QVERIFY(text(g.rufe(kStatuswerkzeug)).contains(QStringLiteral("Hilfe → KI-Assistent")));
        const QJsonObject a = g.rufe("video_vorlagen");
        QVERIFY(a["result"].toObject()["isError"].toBool());
    }

    void freigabeUndTrennen()
    {
        Zugang z;
        int aufrufe = 0;
        QJsonArray werkzeuge{kWerkzeug};
        z.werkzeuge = [&] { return werkzeuge; };
        z.rufe = [&](const QString &n, const QJsonObject &e, Zugang::Antworte fertig) {
            ++aufrufe;
            if (n == QLatin1String("echo"))
                fertig({McpServer::textergebnis(e["t"].toString())});
            else
                fertig({{}, true});
        };
        QVERIFY(z.starte());
#ifndef Q_OS_WIN
        QCOMPARE(QFile::permissions(m_ort.path()) & (QFile::ReadGroup | QFile::ReadOther | QFile::ExeGroup | QFile::ExeOther), QFile::Permissions());
        QCOMPARE(QFile::permissions(sockelname()) & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther), QFile::Permissions());
#endif
        Gegenstelle g;
        g.b.mcp().nimm(neu("abo", "subscriptions/listen", {{"notifications", QJsonObject{{"toolsListChanged", true}}}}));
        // Vor der Freigabe: nur der Status, kein Aufruf erreicht das Programm.
        QCOMPARE(namen(g.frage("tools/list")), QStringList{kStatuswerkzeug});
        QCOMPARE(z.anfragen().size(), 1);
        QCOMPARE(z.anfragen().first().name, QStringLiteral("Prüfprogramm"));
        QVERIFY(g.rufe("echo")["result"].toObject()["isError"].toBool());
        QCOMPARE(aufrufe, 0);
        g.mitteilungen.clear();
        z.lasseZu(z.anfragen().first().nr);
        QTRY_COMPARE(g.mitteilungen.size(), 1);
        QCOMPARE(namen(g.frage("tools/list")), (QStringList{kStatuswerkzeug, "echo"}));
        QCOMPARE(text(g.rufe("echo", {{"t", "ja"}})), QStringLiteral("ja"));
        QCOMPARE(code(g.rufe("fremd")), -32602);
        // Rechte weg: die Liste schrumpft, und das wird gemeldet.
        werkzeuge = {};
        z.werkzeugeGeaendert();
        QTRY_COMPARE(g.mitteilungen.size(), 2);
        QCOMPARE(namen(g.frage("tools/list")), QStringList{kStatuswerkzeug});
        werkzeuge = {kWerkzeug};
        z.trenneAlle();
        QTRY_VERIFY(text(g.rufe(kStatuswerkzeug)).contains(QStringLiteral("getrennt oder abgelehnt")));
        const int vorher = aufrufe;
        QVERIFY(g.rufe("echo")["result"].toObject()["isError"].toBool());
        QCOMPARE(aufrufe, vorher);
        // Weitere Programme fragen erst wieder, wenn der Anwender es erlaubt.
        Gegenstelle h;
        h.frage("tools/list");
        QVERIFY(z.anfragen().isEmpty());
        z.erlaubeWieder();
        QCOMPARE(z.anfragen().size(), 2);
        z.lehneAb(z.anfragen().first().nr);
        QVERIFY(z.anfragen().isEmpty() && z.gesperrt());
    }

    void abbruchDerVerbindung()
    {
        auto z = std::make_unique<Zugang>();
        Zugang::Antworte gehalten;
        z->werkzeuge = [] { return QJsonArray{kWerkzeug}; };
        z->rufe = [&](const QString &, const QJsonObject &, Zugang::Antworte f) { gehalten = f; };
        QVERIFY(z->starte());
        Gegenstelle g;
        g.frage("tools/list");
        z->lasseZu(z->anfragen().first().nr);
        QTRY_COMPARE(namen(g.frage("tools/list")).size(), 2);
        g.b.mcp().nimm(neu("lang", "tools/call", {{"name", "echo"}}));
        QTRY_VERIFY(gehalten);
        z.reset(); // Programm beendet
        QTRY_VERIFY(g.antworten.contains("lang"));
        QVERIFY(g.antworten["lang"]["result"].toObject()["isError"].toBool());
        gehalten({}); // die späte Antwort läuft ins Leere
        // Brücke geht zuerst
        Zugang y;
        QVERIFY(y.starte());
        {
            Gegenstelle h;
            h.frage("tools/list");
            QCOMPARE(y.anfragen().size(), 1);
        }
        QTRY_VERIFY(y.anfragen().isEmpty());
    }

    void wiederverbinden()
    {
        // Eine zugelassene Brücke wird nach kurzer Unterbrechung nicht erneut erfragt.
        Zugang z;
        z.werkzeuge = [] { return QJsonArray{kWerkzeug}; };
        QVERIFY(z.starte());
        const auto hallo = [](QLocalSocket &s, const QString &marke) {
            s.connectToServer(sockelname());
            s.write(zeile({{"m", "hallo"}, {"protokoll", kZwischenprotokoll}, {"client", "x"}, {"marke", marke}}) + '\n');
        };
        const auto stand = [](QLocalSocket &s) {
            [&] { QTRY_VERIFY(s.canReadLine()); }();
            return QJsonDocument::fromJson(s.readLine()).object();
        };
        QString marke;
        {
            QLocalSocket s;
            hallo(s, {});
            QCOMPARE(stand(s)["zustand"].toString(), QStringLiteral("wartet"));
            z.lasseZu(z.anfragen().first().nr);
            marke = stand(s)["marke"].toString();
            QVERIFY(!marke.isEmpty());
        }
        QTRY_VERIFY(z.verbundene().isEmpty());
        QLocalSocket s, falsch, alt;
        hallo(s, marke);
        QCOMPARE(stand(s)["zustand"].toString(), QStringLiteral("verbunden"));
        hallo(falsch, QStringLiteral("geraten"));
        QCOMPARE(stand(falsch)["zustand"].toString(), QStringLiteral("wartet"));
        alt.connectToServer(sockelname());
        alt.write("{\"m\":\"hallo\",\"protokoll\":0}\n");
        QCOMPARE(stand(alt)["zustand"].toString(), QStringLiteral("veraltet"));
        z.trenneAlle(); // zieht die Marke zurück
        QLocalSocket t;
        hallo(t, marke);
        QCOMPARE(stand(t)["zustand"].toString(), QStringLiteral("abgelehnt"));
    }

    void grenzen()
    {
        Zugang z;
        z.werkzeuge = [] { return QJsonArray{kWerkzeug}; };
        z.rufe = [](const QString &, const QJsonObject &, Zugang::Antworte f) { f({McpServer::textergebnis(QStringLiteral("ja"))}); };
        QVERIFY(z.starte());
        Gegenstelle g;
        g.frage("tools/list");
        z.lasseZu(z.anfragen().first().nr);
        QTRY_COMPARE(namen(g.frage("tools/list")).size(), 2);
        for (int i = 0; i < kAufrufeJeMinute; ++i)
            QCOMPARE(text(g.rufe("echo")), QStringLiteral("ja"));
        QVERIFY(text(g.rufe("echo")).startsWith(QStringLiteral("Zu viele Aufrufe")));
        // Höchstens vier Verbindungen; Unfug und Überlänge beenden nur die eigene.
        std::vector<std::unique_ptr<QLocalSocket>> s;
        for (int i = 0; i < kVerbindungenHoechstens + 1; ++i) {
            s.push_back(std::make_unique<QLocalSocket>());
            s.back()->connectToServer(sockelname());
            s.back()->write("{\"m\":\"aufruf\",\"id\":\"1\",\"name\":\"echo\"}\nUnfug\n");
        }
        QTRY_COMPARE(s.back()->state(), QLocalSocket::UnconnectedState);
        QTRY_VERIFY(s.front()->canReadLine());
        QVERIFY(QJsonDocument::fromJson(s.front()->readLine()).object()["unbekannt"].toBool()); // ohne Freigabe
        s.front()->write(QByteArray(2 * kHoechstlaenge + 100, 'x'));
        QTRY_COMPARE_WITH_TIMEOUT(s.front()->state(), QLocalSocket::UnconnectedState, 8000);
        QCOMPARE(z.verbundene().size(), 1);
    }

    void fristUndUpdate()
    {
        Zugang z;
        z.werkzeuge = [] { return QJsonArray{kWerkzeug}; };
        z.rufe = [](const QString &, const QJsonObject &, const Zugang::Antworte &) {};
        QVERIFY(z.starte());
        Gegenstelle g;
        g.b.aufrufFristMs = 100;
        g.frage("tools/list");
        z.lasseZu(z.anfragen().first().nr);
        QTRY_COMPARE(namen(g.frage("tools/list")).size(), 2);
        QVERIFY(text(g.rufe("echo")).startsWith(QStringLiteral("Tanzturnier antwortet nicht")));
        QSignalSpy ende(&g.b, &Bruecke::ende);
        QVERIFY(!brueckenAngehalten());
        halteBrueckenAn();
        QTRY_VERIFY_WITH_TIMEOUT(!ende.isEmpty(), 5000);
        gibBrueckenFrei();
        QVERIFY(!brueckenAngehalten());
    }

    void zweitesProgrammUndRest()
    {
        Zugang a, b;
        QVERIFY(a.starte());
        QString f;
        QVERIFY(!b.starte(&f));
        QVERIFY(!f.isEmpty());
        a.beende();
#ifndef Q_OS_WIN
        QFile rest(sockelname()); // wie nach einem Absturz
        QVERIFY(rest.open(QIODevice::WriteOnly));
        rest.close();
#endif
        QVERIFY2(b.starte(&f), qPrintable(f));
    }

    // Feste Sperre im Quelltext: Der Assistent-Teil des Programms kennt keine Funktion, die
    // Wertungen, Auslosung, Ergebnisse oder Sendungen verändert (ADR-37).
    void keineVerbotenenAufrufe()
    {
        static const QRegularExpression verboten(QStringLiteral(
            "kern/(auslosung|skating|ajs|majoritaet|stichrunde)|\\b(loseAus|setzeWertung|werteAus|rundeAbschliessen|schreibeEsv|sendeEsv|sendeErgebnis)\\w*\\s*\\("
            "|\\.(wertungen|ergebnisse|auslosung)\\s*(=[^=]|\\.(push_back|clear|erase|insert|emplace))"));
        int dateien = 0;
        QDirIterator it(QStringLiteral(TZ_APP), {QStringLiteral("assistent*.cpp"), QStringLiteral("assistent*.h")}, QDir::Files);
        while (it.hasNext()) {
            QFile f(it.next());
            if (f.fileName().contains(QLatin1String("selbsttest")))
                continue;
            QVERIFY(f.open(QIODevice::ReadOnly));
            const auto m = verboten.match(QString::fromUtf8(f.readAll()));
            QVERIFY2(!m.hasMatch(), qPrintable(f.fileName() + QStringLiteral(": ") + m.captured()));
            ++dateien;
        }
        if (dateien == 0)
            QFAIL("kein Assistent-Teil in src/app gefunden");
    }
};

QTEST_GUILESS_MAIN(TestAssistent)
#include "tst_assistent.moc"
