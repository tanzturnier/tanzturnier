// Versand der Ergebnisdaten (feedsender.*) gegen den Nachbau eines Empfängers:
// Köpfe, Reihenfolge, nur Neues, Störung, Ablehnung, Lebenszeichen, Beenden.
#include "feed/feedempfaenger.h"
#include "feed/feedsender.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

using namespace tz;

namespace {

QByteArray json(const QString &kennung, int version, const QString &text = {})
{
    return QJsonDocument(QJsonObject{{"format", 1}, {"type", "round"}, {"code", kennung}, {"version", version}, {"status", "live"}, {"text", text}}).toJson();
}

FeedSendung satz(std::map<QString, QByteArray> d) { return {QStringLiteral("v-1"), QStringLiteral("s-1"), QStringLiteral("public"), false, std::move(d)}; }

QStringList liste(const FeedEmpfaenger &e)
{
    QStringList l;
    for (const auto &x : e.eingaenge)
        l << (x.kennung.isEmpty() ? x.art : x.kennung + u'/' + QString::number(x.version));
    return l;
}

} // namespace

class TstFeedsender : public QObject {
    Q_OBJECT

    using Stand = FeedSender::Stand;

private slots:
    void adressen()
    {
        QVERIFY(!feedAdresse(QString()).isValid());
        QVERIFY(!feedAdresse(QStringLiteral("http://grafik.example.org/x")).isValid()); // Schlüssel ginge offen hinaus
        QVERIFY(!feedAdresse(QStringLiteral("http://127.0.0.1.example.org")).isValid());
        QVERIFY(!feedAdresse(QStringLiteral("https://ich:geheim@example.org")).isValid());
        QVERIFY(!feedAdresse(QStringLiteral("https://example.org/?key=1")).isValid());
        QCOMPARE(feedAdresse(QStringLiteral(" grafik.example.org/a/b ")).toString(), QStringLiteral("https://grafik.example.org/a/b"));
        QVERIFY(feedAdresse(QStringLiteral("http://localhost:8096/ergebnisse")).isValid());
        QVERIFY(feedAdresse(QStringLiteral("http://[::1]:8096")).isValid());
    }

    void nurNeues()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        FeedSender s;
        const FeedZiel z{e.adresse(), QStringLiteral("k"), false};
        s.sende(z, satz({{"a", json("a", 1)}, {"b", json("b", 1)}}));
        QTRY_COMPARE(s.stand(), Stand::Aktuell);
        QCOMPARE(liste(e), (QStringList{"a/1", "b/1"}));
        QVERIFY(s.zuletzt().isValid());
        s.sende(z, satz({{"a", json("a", 1)}, {"b", json("b", 2)}}));
        QTRY_COMPARE(liste(e), (QStringList{"a/1", "b/1", "b/2"}));
        // Anderer Zähler: der volle Satz von vorn.
        FeedSendung neu = satz({{"a", json("a", 1)}, {"b", json("b", 2)}});
        neu.stream = QStringLiteral("s-2");
        s.sende(z, neu);
        QTRY_COMPARE(e.eingaenge.size(), 5u);
    }

    // Während einer Störung ändert sich ein Dokument dreimal: Nur die letzte Fassung geht hinaus.
    void stoerung()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        int status = 503;
        e.antworte = [&](const auto &) { return status; };
        FeedSender s;
        s.setzeAbstaende(60000, {20});
        const FeedZiel z{e.adresse(), QStringLiteral("k"), false};
        for (int v = 1; v <= 3; ++v) {
            s.sende(z, satz({{"a", json("a", v)}}));
            QTRY_COMPARE(s.stand(), Stand::Fehler);
        }
        QTRY_VERIFY(e.anfragen > 3); // versucht es von selbst weiter
        status = 0;
        QTRY_COMPARE(s.stand(), Stand::Aktuell);
        QCOMPARE(liste(e), (QStringList{"a/3"}));
    }

    // Falscher Schlüssel: Wird er beim Empfänger berichtigt, läuft es ohne Zutun weiter.
    void falscherSchluessel()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        FeedSender s;
        s.setzeAbstaende(60000, {20});
        s.sende({e.adresse(), QStringLiteral("falsch"), false}, satz({{"a", json("a", 1)}}));
        QTRY_COMPARE(s.stand(), Stand::Fehler);
        QVERIFY(s.text().contains(QStringLiteral("Schlüssel")) && !s.text().contains(QStringLiteral("falsch")));
        QVERIFY(e.eingaenge.empty());
        s.sende({e.adresse(), QString(), false}, satz({{"a", json("a", 1)}}));
        QCOMPARE(s.stand(), Stand::Fehler);
        s.sende({e.adresse(), QStringLiteral("k"), false}, satz({{"a", json("a", 1)}}));
        QTRY_COMPARE(s.stand(), Stand::Aktuell);
    }

    // Ein abgewiesenes Dokument hält die übrigen nicht auf und kommt erst mit einer neuen Fassung wieder.
    void ablehnung()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        e.antworte = [](const auto &x) { return x.kennung == QLatin1String("a") && x.version == 1 ? 422 : 0; };
        FeedSender s;
        s.setzeAbstaende(60000, {20});
        const FeedZiel z{e.adresse(), QStringLiteral("k"), false};
        s.sende(z, satz({{"a", json("a", 1)}, {"b", json("b", 1)}}));
        QTRY_COMPARE(s.stand(), Stand::Fehler);
        QCOMPARE(liste(e), (QStringList{"b/1"}));
        QTest::qWait(100);
        QCOMPARE(e.anfragen, 2);
        s.sende(z, satz({{"a", json("a", 2)}, {"b", json("b", 1)}}));
        QTRY_COMPARE(s.stand(), Stand::Aktuell);
        QCOMPARE(liste(e), (QStringList{"b/1", "a/2"}));
    }

    void lebenszeichen()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        bool stoerung = false;
        e.antworte = [&](const auto &) { return stoerung ? 503 : 0; };
        FeedSender s;
        s.setzeAbstaende(30, {20});
        s.sende({e.adresse(), QStringLiteral("k"), false}, satz({{"a", json("a", 1)}}));
        QTRY_VERIFY(liste(e).count(QStringLiteral("alive")) >= 2);
        const QJsonObject o = QJsonDocument::fromJson(e.eingaenge.back().inhalt).object();
        QCOMPARE(o["stream"].toString(), QStringLiteral("s-1"));
        QCOMPARE(o["access"].toString(), QStringLiteral("public"));
        stoerung = true; // fällt auch auf, wenn es nichts zu senden gibt
        QTRY_COMPARE(s.stand(), Stand::Fehler);
        stoerung = false;
        QTRY_COMPARE(s.stand(), Stand::Aktuell);
        // Kennt der Empfänger keine Lebenszeichen, ist das kein Fehler.
        e.antworte = [](const auto &x) { return x.art == QLatin1String("alive") ? 400 : 0; };
        const int bisher = e.anfragen;
        QTRY_VERIFY(e.anfragen > bisher + 2);
        QCOMPARE(s.stand(), Stand::Aktuell);
        bool erlaubt = false; // Arbeitsplatz im Netz: nichts geht hinaus, auch kein Lebenszeichen
        s.setzeErlaubnis([&] { return erlaubt; });
        QTest::qWait(50);
        const int danach = e.anfragen;
        QTest::qWait(150);
        QCOMPARE(e.anfragen, danach);
        s.halteAn();
        QCOMPARE(s.stand(), Stand::Aus);
    }

    // XML: gzip und eigener Kopf für den Schlüssel; groß genug für eigene Huffman-Tabellen und Rückverweise.
    void xml()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        FeedSender s;
        s.setzeAbstaende(30, {20});
        QByteArray x = "<OdfBody DocumentType=\"DT_RESULT\" DocumentCode=\"C\" Version=\"4\" ResultStatus=\"LIVE\">";
        for (int i = 0; i < 5000; ++i)
            x += "<P n=\"" + QByteArray::number(i * 7919 % 10007) + "\">Größe</P>\n";
        x += "</OdfBody>";
        s.sende({e.adresse(), QStringLiteral("k"), true}, satz({{"a.xml", x}}));
        QTRY_VERIFY(e.eingaenge.size() >= 2u);
        QCOMPARE(e.eingaenge[0].inhalt, x);
        QCOMPARE(e.eingaenge[0].version, 4);
        QCOMPARE(e.eingaenge[1].art, QStringLiteral("DT_KA"));
        QCOMPARE(e.eingaenge[1].kennung.size(), 34);
        QVERIFY(e.eingaenge[1].version >= 1);
    }

    void pruefen()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        FeedSender s;
        QSignalSpy g(&s, &FeedSender::geprueft);
        for (const bool xml : {false, true}) {
            s.pruefe({e.adresse(), QStringLiteral("k"), xml}, satz({}));
            QTRY_COMPARE(g.size(), 1);
            QVERIFY(g.takeFirst().at(0).toBool());
            s.pruefe({e.adresse(), QStringLiteral("falsch"), xml}, satz({}));
            QTRY_COMPARE(g.size(), 1);
            QVERIFY(!g.takeFirst().at(0).toBool());
        }
        QCOMPARE(s.stand(), Stand::Aus); // die Prüfung schaltet nichts ein
    }

    // Beim Beenden geht Offenes noch hinaus; eine Störung hält das Programm nicht auf.
    void beenden()
    {
        FeedEmpfaenger e("k");
        QVERIFY(e.starte(0));
        const FeedZiel z{e.adresse(), QStringLiteral("k"), false};
        {
            FeedSender s;
            s.sende(z, satz({{"a", json("a", 1)}, {"b", json("b", 1)}, {"c", json("c", 1)}}));
            s.schliesseAb(5000);
            QCOMPARE(e.eingaenge.size(), 3u);
            QCOMPARE(s.stand(), Stand::Aus);
        }
        e.antworte = [](const auto &) { return 503; };
        FeedSender s;
        s.sende(z, satz({{"a", json("a", 2)}}));
        QTRY_COMPARE(s.stand(), Stand::Fehler);
        QElapsedTimer t;
        t.start();
        s.schliesseAb(5000);
        QVERIFY(t.elapsed() < 2000);
    }
};

QTEST_GUILESS_MAIN(TstFeedsender)
#include "tst_feedsender.moc"
