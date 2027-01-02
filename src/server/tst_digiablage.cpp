// Tests der dauerhaften Digi-Ablage (R4) und des Protokolls (R17):
// Neustart-Rundgang, Veranstaltungswechsel, „Speichern unter“, Entwürfe nach
// dem Neustart (älter/neuer), Protokollkette samt Manipulation, abgerissene
// Zeile, defekte Zustandsdatei. Alle Namen sind erfunden.
#include "server/digidienst.h"
#include "server/summenschutz.h"

#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "kern/eingabemaske.h"
#include "kern/regelfassung.h"
#include "kern/ablauf.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPasswordDigestor>
#include <QSignalSpy>
#include <QTemporaryDir>
#include "app/wachhalten.h"
#include "server/webserver.h"
#ifndef Q_OS_WIN
#include <csignal>
#include <sys/resource.h>
#endif
#include <QTest>

#include <limits>
#include <memory>
#include <openssl/evp.h>

using namespace tz;

namespace {

Wertungsrichter wr(int id, const char *kennung, const char *name)
{
    Wertungsrichter w;
    w.id = id;
    w.kennung = kennung;
    w.name = name;
    return w;
}

Veranstaltung erfunden(const char *titel = "Testball")
{
    Veranstaltung v;
    v.titel = titel;
    v.wertungsrichter = {wr(1, "A", "Anna Probe"), wr(2, "B", "Bernd Beispiel"), wr(3, "C", "Clara Muster")};
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int nr = 11; nr <= 16; ++nr) {
        Starter s;
        s.id = nr;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = nr;
        m.startnummer = nr;
        t.meldungen.push_back(m);
    }
    Runde vorrunde;
    vorrunde.art = Rundenart::Vorrunde;
    vorrunde.startnummern = {11, 12, 13, 14, 15, 16};
    vorrunde.zuQualifizieren = 3;
    vorrunde.eingabe = Eingabeweg::Digital;
    t.runden = {vorrunde};
    v.turniere = {t};
    return v;
}

// Mit den mitgelieferten Regeln der TSO 2027; ohne Regelwerk sind alle Schalter aus.
Veranstaltung mitTso(Veranstaltung v)
{
    static const Regelwerk regeln = [] {
        QFile datei(QFileInfo(QStringLiteral(__FILE__)).dir().filePath(QStringLiteral("../../regelwerk/dtv-tso-2027.json")));
        Regelwerk r;
        QString fehler;
        std::string regelfehler;
        if (!datei.open(QIODevice::ReadOnly) || !ladeRegelwerk(datei.readAll(), r, &fehler))
            qFatal("%s", qPrintable(fehler));
        r.herkunft = Regelherkunft::Eingebettet;
        r.pruefsumme = "test-digi-tso";
        if (!registriereRegelwerk(r, &regelfehler))
            qFatal("%s", regelfehler.c_str());
        return r;
    }();
    v.regelwerk.tso = regeln.fassung;
    v.regelwerk.tsoPruefsumme = regeln.pruefsumme;
    return v;
}

QJsonArray werte(std::initializer_list<std::initializer_list<int>> w)
{
    QJsonArray a;
    for (const auto &z : w) {
        QJsonArray zeile;
        for (int x : z)
            zeile.append(x);
        a.append(zeile);
    }
    return a;
}

QString sitzungVon(DigiDienst &d, int wrId, const char *geraet)
{
    return d.anmelden({{"pin", d.pin(wrId)}, {"geraet", geraet}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
}

QStringList arten(const DigiDienst &d)
{
    QStringList a;
    for (const QJsonObject &o : d.protokoll())
        a << o["art"].toString();
    return a;
}

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void schreib(const QString &pfad, const QByteArray &inhalt)
{
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(inhalt);
}

} // namespace

class TestDigiAblage : public QObject {
    Q_OBJECT

private slots:
    // D3-1: Bei freigegebener Digi-Runde bleibt der Rechner wach, nach dem Sperren nicht mehr.
    void rechnerBleibtWach()
    {
        int gehalten = 0;
        wachhalterFabrik() = [&gehalten] {
            ++gehalten;
            return std::shared_ptr<void>(&gehalten, [](int *n) { --*n; });
        };
        Webserver s;
        s.setzeVeranstaltung(erfunden());
        Wachbedarf w([&s] { return mussWachBleiben(s, 0); });
        w.pruefe();
        QCOMPARE(gehalten, 0);
        QVERIFY(!s.digi().gibFrei(7, 0).isEmpty());
        w.pruefe();
        w.pruefe();
        QCOMPARE(gehalten, 1);
        s.digi().sperre(7, 0);
        w.pruefe();
        QCOMPARE(gehalten, 0);
        wachhalterFabrik() = {};
    }

    // R4-VA-1: Unter Windows hob das Ende einer Anforderung auch die andere auf, und die zweite überschrieb die erste.
    void wachhaltenZaehltDieAnforderungen()
    {
        using Z = Wachzaehler::Zustand;
        QList<Z> gesetzt;
        Wachzaehler z([&](Z s) { gesetzt << s; });
        z.nimm(true);  // Videoausgabe
        z.nimm(false); // Digis: Der Bildschirm bleibt an
        QCOMPARE(gesetzt, (QList<Z>{Z::RechnerUndBildschirm, Z::RechnerUndBildschirm}));
        z.gib(true); // Video aus: Der Rechner bleibt wach
        QCOMPARE(gesetzt.last(), Z::Rechner);
        z.nimm(true);
        z.gib(false); // Digis weg: Die Videoausgabe läuft weiter
        QCOMPARE(gesetzt.last(), Z::RechnerUndBildschirm);
        z.gib(true);
        QCOMPARE(gesetzt.last(), Z::Frei);
    }

    // R4-DB-1: Ein Check-in-Terminal fragt nur über HTTP an; der Rechner schlief ein, wenn sonst nichts verbunden war.
    void checkinTerminalHaeltWach()
    {
        Webserver s;
        s.setzeVeranstaltung(erfunden());
        qint64 vor = 0; // so lange liegt der Kontakt zurück
        s.terminals().setzeUhr([&vor] { return QDateTime::currentMSecsSinceEpoch() - vor; });
        QVERIFY(!mussWachBleiben(s, 0));
        const QString sitzung = s.terminals().koppeln(s.terminals().code(), QStringLiteral("iPad"), QHostAddress(QStringLiteral("192.168.1.50"))).sitzung;
        QVERIFY(s.terminals().pruefe(sitzung));
        QCOMPARE(s.checkinTerminals(), 1);
        QVERIFY(mussWachBleiben(s, 0));
        vor = 61'000; // ausgeschaltet: nach einer Minute zählt es nicht mehr
        QVERIFY(s.terminals().pruefe(sitzung));
        QVERIFY(!mussWachBleiben(s, 0));
        vor = 0;
        QVERIFY(s.terminals().pruefe(sitzung));
        QVERIFY(mussWachBleiben(s, 0));
        s.terminals().widerrufeAlle();
        QVERIFY(!mussWachBleiben(s, 0));
    }

    // R2-DB-5: Eine volle Platte beschädigte das Protokoll dauerhaft (halbe Zeile, die nächste klebte daran).
    // R2-DS-4: Ein schon vorhandenes Protokoll behielt die Leserechte für andere Konten.
    void vorhandenesProtokollNurFuerBesitzer()
    {
#ifdef Q_OS_WIN
        QSKIP("Unter Windows bleiben die Rechte unverändert.");
#else
        QTemporaryDir dir;
        const QString pfad = dir.filePath(QStringLiteral("alt.digiprotokoll"));
        QFile alt(pfad);
        QVERIFY(alt.open(QIODevice::WriteOnly) && alt.write("{}\n") > 0);
        alt.close();
        QVERIFY(alt.setPermissions(alt.permissions() | QFileDevice::ReadGroup | QFileDevice::ReadOther));
        DigiProtokoll p;
        QVERIFY(p.setzeDatei(pfad, 1000));
        p.haengeAn("a", "eins", {}, 1000);
        QCOMPARE(QFile::permissions(pfad) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
#endif
    }

    void vollePlatte()
    {
#ifdef Q_OS_WIN
        QSKIP("Dateigrößengrenze nur unter Unix");
#else
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.digiprotokoll");
        DigiProtokoll p;
        QVERIFY(p.setzeDatei(pfad, 1000));
        p.haengeAn("a", "eins", {}, 1000);
        rlimit alt{};
        QCOMPARE(getrlimit(RLIMIT_FSIZE, &alt), 0);
        signal(SIGXFSZ, SIG_IGN);
        const rlimit knapp{rlim_t(QFileInfo(pfad).size() + 20), alt.rlim_max};
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &knapp), 0);
        p.haengeAn("b", "zwei, passt nicht mehr", {}, 2000);
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &alt), 0);
        QVERIFY(!p.fehler().isEmpty());
        p.haengeAn("c", "drei", {}, 3000);
        const auto r = pruefeDigiProtokoll(lies(pfad));
        QVERIFY2(r.ok, qPrintable(r.text));
        QCOMPARE(r.eintraege, 3);
#endif
    }

    // R4-DB-2: Die Meldung nennt die volle Platte und verschwindet, sobald das Protokoll wieder vollständig in der Datei steht.
    // R4-DB-3: Was wegen der vollen Platte fehlte, kommt von selbst nach, auch ohne weiteres Ereignis und beim Beenden.
    void vollePlatteErholtSich_data()
    {
        QTest::addColumn<bool>("beenden");
        QTest::newRow("läuft weiter") << false;
        QTest::newRow("wird beendet") << true;
    }
    void vollePlatteErholtSich()
    {
#ifdef Q_OS_WIN
        QSKIP("Dateigrößengrenze nur unter Unix");
#else
        QFETCH(bool, beenden);
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        const QString prot = DigiDienst::begleitdatei(pfad, "digiprotokoll");
        auto d = std::make_unique<DigiDienst>();
        d->setzeVeranstaltung(erfunden());
        d->setzeAblage(pfad);
        QVERIFY(d->speichereAblage());
        const qsizetype vorher = lies(prot).count('\n');

        rlimit alt{};
        QCOMPARE(getrlimit(RLIMIT_FSIZE, &alt), 0);
        signal(SIGXFSZ, SIG_IGN);
        freierPlatzErsatz() = [](const QString &) { return qint64(0); };
        const rlimit knapp{rlim_t(QFileInfo(prot).size() + 20), alt.rlim_max};
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &knapp), 0);
        d->anmelden({{"pin", "falsch"}, {"geraet", "g"}}, QHostAddress::LocalHost); // eine Zeile im Protokoll
        const QString meldung = d->ablageFehler(), ursache = plattenWarnung(prot);
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &alt), 0);
        freierPlatzErsatz() = {};
        QVERIFY(!ursache.isEmpty());
        QVERIFY2(meldung.contains(ursache) && !meldung.contains("Unknown"), qPrintable(meldung));
        QCOMPARE(lies(prot).count('\n'), vorher);

        if (beenden) {
            d.reset();
        } else {
            QCoreApplication::sendPostedEvents(d.get());
            QSignalSpy status(d.get(), &DigiDienst::statusGeaendert);
            QTRY_VERIFY_WITH_TIMEOUT(d->ablageFehler().isEmpty(), 5000);
            QTRY_VERIFY(!status.isEmpty()); // sonst bliebe die Warnung auf der Digi-Seite stehen
            QVERIFY2(d->pruefeProtokoll().ok, qPrintable(d->pruefeProtokoll().text));
        }
        QCOMPARE(lies(prot).count('\n'), vorher + 1);
        QVERIFY(pruefeDigiProtokoll(lies(prot)).ok);
        if (beenden) { // der Anker im Zustand passt zur Datei
            DigiDienst neu;
            neu.setzeVeranstaltung(erfunden());
            neu.setzeAblage(pfad);
            QVERIFY2(neu.pruefeProtokoll().ok, qPrintable(neu.pruefeProtokoll().text));
        }
#endif
    }

    // WDSF 7: je Tanz bestätigt und dann fest, Unterschrift je Runde, Prüfsumme; übersteht den Neustart.
    void bestaetigungUnterschriftPruefsumme()
    {
        QCOMPARE(wdsfPruefsumme({{"Waltz", wdsfTextKreuze({138, 100, 127, 5}, {1, 1, 1, 0})},
                                 {"Tango", wdsfTextKreuze({111, 102, 175}, {1, 1, 1})},
                                 {"Quickstep", wdsfTextKreuze({171, 198, 187}, {1, 1, 1})}}), 74); // Beispiele der WDSF
        QCOMPARE(wdsfPruefsumme({{"Waltz", wdsfTextPlaetze({100, 127, 138}, {1, 3, 2})},
                                 {"Tango", wdsfTextPlaetze({102, 111, 175}, {2, 1, 3})},
                                 {"Quickstep", wdsfTextPlaetze({171, 187, 198}, {1, 3, 2})}}), 2776);
        QCOMPARE(wdsfPruefsumme({{"Waltz", wdsfTextAjs({100, 187, 171}, {875, 750, 900}, {})},
                                 {"Tango", wdsfTextAjs({100, 187, 171}, {850, 950, 725}, {})},
                                 {"Quickstep", wdsfTextAjs({100, 187, 171}, {750, 900, 625}, {})}}), 6206);

        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        Veranstaltung v = erfunden();
        DigiDienst d;
        d.setzeVeranstaltung(v);
        d.setzeAblage(pfad);
        const QString id = d.gibFrei(7, 0), s = sitzungVon(d, 1, "g");
        const auto runde = [&](DigiDienst &x) { return x.auftrag(s, -1, -1).inhalt["runden"].toArray().at(0).toObject(); };
        const auto stand = [&](DigiDienst &x, int i) { return runde(x)["taenze"].toArray().at(i).toObject()["stand"].toInt(); };
        QVERIFY(runde(d)["unterschrift"].toBool() && stand(d, 0) == 4);
        const auto a = werte({{1, 1, 1, 0, 0, 0}, {0, 0, 0, 0, 0, 0}}), b = werte({{0, 1, 1, 1, 0, 0}, {0, 0, 0, 0, 0, 0}}),
                   c = werte({{1, 1, 1, 0, 0, 0}, {0, 0, 0, 1, 1, 1}});
        QCOMPARE(d.speichereEntwurf(s, id, {{"werte", a}, {"fest", QJsonArray{4, 0}}, {"revision", 1}}).status, 200);
        QCOMPARE(d.speichereEntwurf(s, id, {{"werte", b}, {"fest", QJsonArray{4, 0}}, {"revision", 2}}).inhalt["fehler"].toString(),
                 QStringLiteral("tanz_bestaetigt"));
        QCOMPARE(d.sendeAb(s, id, {{"werte", b}, {"bestaetigt", true}, {"revision", 2}}).status, 409);
        QVERIFY(d.speichereAblage());
        DigiDienst neu;
        neu.setzeVeranstaltung(v);
        neu.setzeAblage(pfad);
        QCOMPARE(runde(neu)["bogen"].toObject()["fest"].toArray(), (QJsonArray{4, 0}));
        const QJsonArray strich{QJsonValue(QJsonArray{0, 0, 500, 300})};
        const auto h = neu.sendeAb(s, id, {{"werte", c}, {"fest", QJsonArray{4, 4}}, {"unterschrift", strich}, {"revision", 3}});
        QCOMPARE(h.status, 200);
        QCOMPARE(h.inhalt["wdsf"].toInt(), wdsfPruefsumme({{"Waltz", "111213"}, {"Quickstep", "141516"}}));
        QVERIFY(neu.speichereAblage());
        const QString nachher = dir.filePath("nachher.json");
        QVERIFY(QFile::copy(DigiDienst::begleitdatei(pfad, "digi"), DigiDienst::begleitdatei(nachher, "digi")));
        {   // WDSF 7.23: in den Dateien nur verschlüsselt; verändert oder mit fremder PIN gibt es keine Prüfsumme.
            QFile f(DigiDienst::begleitdatei(pfad, "digi"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            QCOMPARE(o["summen"].toArray().size(), 1);
            for (const QJsonValue &bogen : o["boegen"].toArray())
                QVERIFY(!bogen.toObject().contains("wdsf"));
            QFile p(DigiDienst::begleitdatei(pfad, "digiprotokoll"));
            QVERIFY(p.open(QIODevice::ReadOnly));
            const QByteArray protokoll = p.readAll();
            QVERIFY(protokoll.contains("pruefsumme") && !protokoll.contains("\"wdsf\""));
            const QJsonObject block = o["summen"].toArray()[0].toObject();
            const QByteArray salz = salzVon(block);
            const auto liste = entschluessleSummen(summenschluessel(neu.pin(1), salz), block);
            QVERIFY(liste);
            QCOMPARE((*liste)[0].toArray()[3].toInt(), h.inhalt["wdsf"].toInt());
            QVERIFY(!entschluessleSummen(summenschluessel(neu.pin(2), salz), block));
            QJsonObject fremd = block; // der Block eines anderen Wertungsrichters
            fremd["wr"] = 2;
            QVERIFY(!entschluessleSummen(summenschluessel(neu.pin(1), salz), fremd));
            QJsonObject anders = block;
            QByteArray roh = QByteArray::fromBase64(block["daten"].toString().toLatin1());
            roh.back() = static_cast<char>(roh.back() ^ 1);
            anders["daten"] = QString::fromLatin1(roh.toBase64());
            QVERIFY(!entschluessleSummen(summenschluessel(neu.pin(1), salz), anders));
        }
        {   // Neue PIN: weiter lesbar, mit der neuen verschlüsselt.
            const QString andere = dir.filePath("andere.json");
            QVERIFY(QFile::copy(DigiDienst::begleitdatei(pfad, "digi"), DigiDienst::begleitdatei(andere, "digi")));
            DigiDienst x;
            x.setzeVeranstaltung(v);
            x.setzeAblage(andere);
            QVERIFY(x.erneuerePin(1, QStringLiteral("TL")));
            QVERIFY(x.speichereAblage());
            DigiDienst y;
            y.setzeVeranstaltung(v);
            y.setzeAblage(andere);
            QCOMPARE(y.bogen(7, 0, 1)->wdsfPruefsumme, h.inhalt["wdsf"].toInt());
        }
        const auto zeile = neu.status()["freigaben"].toArray().at(0).toObject()["wertungsrichter"].toArray().at(0).toObject();
        QVERIFY(zeile["unterschrieben"].toBool() && zeile["wdsf"].toInt() == h.inhalt["wdsf"].toInt());
        DigiDienst dritter;
        dritter.setzeVeranstaltung(v);
        dritter.setzeAblage(pfad);
        QCOMPARE(dritter.bogen(7, 0, 1)->unterschrift, (std::vector<std::vector<int>>{{0, 0, 500, 300}}));
        QCOMPARE(dritter.bogen(7, 0, 1)->wdsfPruefsumme, h.inhalt["wdsf"].toInt());
        // Korrektur: wieder offen und ohne Unterschrift.
        QVERIFY(dritter.entsperreBogen(7, 0, 1, QStringLiteral("Grund"), QStringLiteral("TL")));
        QVERIFY(dritter.bogen(7, 0, 1)->fest.empty() && dritter.bogen(7, 0, 1)->unterschrift.empty());
        // Ausfall ab dem zweiten Tanz: Der erste bleibt fest, der zweite ist wieder offen.
        QCOMPARE(dritter.speichereEntwurf(s, id, {{"werte", c}, {"fest", QJsonArray{4, 4}}, {"revision", 4}}).status, 200);
        v.turniere[0].runden[0].ausfaelle.push_back({14, 1});
        dritter.setzeVeranstaltung(v);
        QVERIFY(stand(dritter, 0) == 4 && stand(dritter, 1) == 1004);
        const auto e = werte({{1, 1, 1, 0, 0, 0}, {1, 0, 0, 0, 1, 1}});
        QCOMPARE(dritter.speichereEntwurf(s, id, {{"werte", e}, {"fest", QJsonArray{4, 0}}, {"revision", 5}}).status, 200);
        QCOMPARE(dritter.speichereEntwurf(s, id, {{"werte", b}, {"fest", QJsonArray{4, 0}}, {"revision", 6}}).status, 409);
        {   // WDSF 7.23: Die Prüfsumme bleibt nach dem Ende der Freigabe und auf einem anderen Gerät abrufbar, aber nur die eigene.
            DigiDienst spaeter;
            spaeter.setzeVeranstaltung(erfunden());
            spaeter.setzeAblage(nachher);
            spaeter.sperre(7, 0);
            const auto summen = [&](int wr, const char *geraet) {
                const auto an = spaeter.anmelden({{"pin", spaeter.pin(wr)}, {"geraet", geraet}, {"ersetzen", true}}, QHostAddress::LocalHost);
                return spaeter.auftrag(an.inhalt["sitzung"].toString(), -1, -1).inhalt["pruefsummen"].toArray();
            };
            const QJsonArray eigene = summen(1, "anderes");
            QCOMPARE(eigene.size(), 1);
            QCOMPARE(eigene[0].toObject()["zahl"].toInt(), h.inhalt["wdsf"].toInt());
            QCOMPARE(eigene[0].toObject()["runde"].toInt(), 0);
            QVERIFY(!eigene[0].toObject()["rundenNameEn"].toString().isEmpty());
            QVERIFY(summen(2, "g2").isEmpty());
        }
    }

    // Befund GV-06: Der Schlüssel zur PIN hielt den Turnierrechner beim ersten Bogen jedes Wertungsrichters auf. Er bleibt
    // derselbe (sonst wären alte Prüfsummen weg), nur schneller gerechnet. Zeitmaß ist OpenSSL auf demselben Rechner:
    // Wie viel langsamer Qt ist, hängt von dessen Bau ab (auf dem Mac rechnet Qt selbst etwa gleich schnell).
    void schluesselSchnellUndUnveraendert()
    {
        const QByteArray salz = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
        qint64 neu = std::numeric_limits<qint64>::max(), ssl = neu, qt = neu;
        for (int i = 0; i < 5; ++i) {
            QElapsedTimer uhr;
            uhr.start();
            const Summenschluessel s = summenschluessel(QStringLiteral("123456"), salz);
            neu = std::min(neu, uhr.nsecsElapsed());
            QByteArray k(32, Qt::Uninitialized);
            uhr.start();
            QCOMPARE(PKCS5_PBKDF2_HMAC("123456", 6, reinterpret_cast<const unsigned char *>(salz.constData()), static_cast<int>(salz.size()), 100'000,
                                       EVP_sha256(), static_cast<int>(k.size()), reinterpret_cast<unsigned char *>(k.data())),
                     1);
            ssl = std::min(ssl, uhr.nsecsElapsed());
            uhr.start();
            const QByteArray mitQt = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, "123456", salz, 100'000, 32);
            qt = std::min(qt, uhr.nsecsElapsed());
            QCOMPARE(s.schluessel, mitQt);
        }
        const QString zeiten = QStringLiteral("%1 ms gegen %2 ms mit OpenSSL, %3 ms mit Qt").arg(double(neu) / 1e6).arg(double(ssl) / 1e6).arg(double(qt) / 1e6);
        qInfo("%s", qPrintable(zeiten));
        QVERIFY2(neu * 2 < ssl * 3, qPrintable(zeiten));
    }
    void begleitdateien()
    {
        // begleitdatei() macht den Pfad absolut; unter Windows wird "/x" dabei
        // zu "<Laufwerk>:/x". Erwartung daher über dieselbe Auflösung bilden.
        const QString x = QFileInfo(QStringLiteral("/x/ball.json")).absolutePath();
        QCOMPARE(DigiDienst::begleitdatei("/x/Herbstball 2026.json", "digi"), x + QStringLiteral("/Herbstball 2026.digi"));
        QCOMPARE(DigiDienst::begleitdatei("/x/ball.json", "digiprotokoll"), x + QStringLiteral("/ball.digiprotokoll"));
        QVERIFY(DigiDienst::begleitdatei({}, "digi").isEmpty());
    }

    void neustartRundgang()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        qint64 uhr = 1'800'000'000'000;
        QString freigabe, sitzung1, token3;
        QString pins[4];
        {
            DigiDienst d;
            d.setzeUhr([&] { return uhr; });
            d.setzeVeranstaltung(mitTso(erfunden()));
            d.setzeAblage(pfad);
            QVERIFY(QFile::exists(dir.filePath("ball.digi")));
            QVERIFY(QFile::exists(dir.filePath("ball.digiprotokoll")));
#ifndef Q_OS_WIN
            QCOMPARE(QFile::permissions(dir.filePath("ball.digi")) & 0x0077, QFileDevice::Permissions());
#endif
            for (int i = 1; i <= 3; ++i)
                pins[i] = d.pin(i);
            freigabe = d.gibFrei(7, 0);
            QVERIFY(!freigabe.isEmpty());
            token3 = d.anmeldeToken(3);
            sitzung1 = sitzungVon(d, 1, "Tablet-1");
            QString bindFehler;
            QVERIFY(d.bindeGeraet(1, "Wertungsgerät 1", "Testleitung", &bindFehler));
            QVERIFY(bindFehler.isEmpty());
            QCOMPARE(d.speichereEntwurf(sitzung1, freigabe, {{"werte", werte({{1, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})},
                                                             {"revision", 2}, {"lifts", werte({{}, {12}})}})
                         .status,
                     200);
            // Entprellt: spätestens nach ~1 s auf Platte.
            QTRY_VERIFY_WITH_TIMEOUT(lies(dir.filePath("ball.digi")).contains("\"Tablet-1\"")
                                         && QJsonDocument::fromJson(lies(dir.filePath("ball.digi")))["boegen"][0]["revision"]
                                                    .toInt()
                                                == 2,
                                     1000);
            const QString sitzung2 = sitzungVon(d, 2, "Tablet-2");
            QCOMPARE(d.sendeAb(sitzung2, freigabe, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {0, 0, 1, 1, 1, 0}})},
                                                   {"revision", 4}})
                         .status,
                     200);
            // Kein ausdrückliches Speichern: Absenden schreibt sofort, der
            // Destruktor schreibt Ausstehendes (Anmeldung/Token) hinterher.
        }
        // „Neustart“: neuer Dienst, Veranstaltung wie aus der Datei, dann Ablage.
        DigiDienst d;
        uhr += 60'000;
        d.setzeUhr([&] { return uhr; });
        d.setzeVeranstaltung(mitTso(erfunden()));
        d.setzeAblage(pfad);
        QVERIFY2(d.ablageFehler().isEmpty(), qPrintable(d.ablageFehler()));
        for (int i = 1; i <= 3; ++i)
            QCOMPARE(d.pin(i), pins[i]);
        QCOMPARE(d.freigaben().size(), 1);
        QCOMPARE(d.freigaben().first().id, freigabe); // Browser-Entwurf (localStorage) passt wieder
        QVERIFY(d.freigaben().first().passt);
        QVERIFY(d.gebunden(1));
        QCOMPARE(d.geraetename(1), QString("Wertungsgerät 1"));
        const DigiBogen *b1 = d.bogen(7, 0, 1);
        QVERIFY(b1 && !b1->abgesendet && b1->revision == 2 && b1->geraet == "Tablet-1");
        QCOMPARE(b1->werte, (std::vector<std::vector<int>>{{1, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}}));
        QCOMPARE(b1->lifts, (std::vector<std::vector<int>>{{}, {12}}));
        const DigiBogen *b2 = d.bogen(7, 0, 2);
        QVERIFY(b2 && b2->abgesendet && b2->revision == 4 && b2->lifts.empty());
        QCOMPARE(d.veranstaltung().turniere[0].runden[0].erfassteZettel, std::vector<int>{2});
        // Sitzung übersteht den Neustart: das Gerät arbeitet ohne neue Anmeldung weiter.
        const auto auftrag = d.auftrag(sitzung1, -1, -1);
        QCOMPARE(auftrag.status, 200);
        QCOMPARE(auftrag.inhalt["runden"][0]["bogen"]["revision"].toInt(), 2);
        // Älterer Entwurf des Geräts wird nicht zurückgespielt …
        const auto alt = d.speichereEntwurf(sitzung1, freigabe, {{"werte", werte({{0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})},
                                                                 {"revision", 1}});
        QVERIFY(alt.inhalt["veraltet"].toBool());
        QCOMPARE(d.bogen(7, 0, 1)->werte[0][0], 1);
        // … ein neuerer gewinnt über die Revision.
        const auto neu = d.speichereEntwurf(sitzung1, freigabe, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})},
                                                                 {"revision", 5}});
        QCOMPARE(neu.inhalt["revision"].toInt(), 5);
        QCOMPARE(d.bogen(7, 0, 1)->werte[0][2], 1);
        // Gedruckter QR-Code (Einmal-Token) gilt nach dem Neustart weiter.
        QCOMPARE(d.anmeldeToken(3), token3);
        QCOMPARE(d.anmelden({{"token", token3}, {"geraet", "Tablet-3"}}, QHostAddress::LocalHost).status, 200);
        QVERIFY(d.pruefeProtokoll().ok);
        QVERIFY(arten(d).contains("ablage_geladen"));
    }

    // Während der Runde geöffnet: ein Vermerk mit Grund und Person für den Turnierbericht, keiner je Wert.
    void oeffnungWaehrendDerRundeImBericht()
    {
        Veranstaltung v = erfunden();
        DigiDienst d;
        d.setzeVeranstaltung(v);
        const QString f = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "Tablet-1");
        QCOMPARE(d.sendeAb(s, f, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 1}}).status, 200);
        QVERIFY(d.wendeAn(v));
        const auto &l = v.turniere[0].ablauf.vermerke;
        QVERIFY(l.empty());
        QVERIFY(d.entsperreBogen(7, 0, 1, "Nr. 13 verwechselt", "Tina Leitung"));
        nimmBogenHeraus(v, 7, 0, 1, -1, "2026-12-25T09:55:00", "Nr. 13 verwechselt", "Tina Leitung");
        QCOMPARE(l.size(), std::size_t(1));
        QCOMPARE(l[0].art, std::string("Wertungsgericht"));
        for (const char *x : {"zur Korrektur geöffnet", "Nr. 13 verwechselt", "Tina Leitung"})
            QVERIFY2(l[0].text.find(x) != std::string::npos, l[0].text.c_str());
        QVERIFY(l[0].text.find("Rundenende") == std::string::npos);
        QCOMPARE(d.sendeAb(s, f, {{"werte", werte({{1, 1, 0, 1, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 2}}).status, 200);
        QVERIFY(d.wendeAn(v));
        QCOMPARE(l.size(), std::size_t(1));
    }

    // Nach dem Rundenende geöffnet und neu abgesendet: Grund und jeder geänderte Wert stehen im Turnierbericht.
    void korrekturNachRundenendeImBericht()
    {
        Veranstaltung v = erfunden();
        DigiDienst d;
        d.setzeVeranstaltung(v);
        const QString f = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "Tablet-1");
        const QJsonArray erst = werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}});
        QCOMPARE(d.sendeAb(s, f, {{"werte", erst}, {"revision", 1}}).status, 200);
        QVERIFY(d.wendeAn(v));
        Turnier &t = v.turniere[0];
        QVERIFY(t.ablauf.vermerke.empty()); // während der Runde ist es Eingabe
        t.runden[0].beendet = "2026-12-25T10:00:00";
        d.setzeVeranstaltung(v);
        QSignalSpy auf(&d, &DigiDienst::bogenEntsperrt);
        QVERIFY(d.entsperreBogen(7, 0, 1, "Nr. 13 verwechselt", "Tina Leitung"));
        QCOMPARE(auf.size(), 1);
        nimmBogenHeraus(v, 7, 0, 1, auf[0][3].toInt(), "2026-12-25T10:05:00", auf[0][4].toString().toStdString(), auf[0][5].toString().toStdString());
        const auto &l = t.ablauf.vermerke;
        QVERIFY(l.front().text.find("Nr. 13 verwechselt") != std::string::npos && l.front().text.find("Tina Leitung") != std::string::npos);
        QCOMPARE(l.size(), std::size_t(7));
        QCOMPARE(t.runden[0].wertungen[0][0][0], 0);
        QCOMPARE(d.sendeAb(s, f, {{"werte", werte({{1, 1, 0, 1, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 2}}).status, 200);
        QVERIFY(d.wendeAn(v));
        QCOMPARE(l.size(), std::size_t(3)); // Unverändertes verschwindet: Öffnung, Nr. 13 weg, Nr. 14 dazu
        d.wendeAn(v);
        QCOMPARE(l.size(), std::size_t(3));
    }

    // Abgleich: Was am Turnierrechner an einem abgegebenen Bogen geändert wird, steht mit Name und Werten im Protokoll.
    void handaenderungImProtokoll()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        Veranstaltung v = erfunden();
        const auto hand = [](const DigiDienst &d) { return int(arten(d).count("handaenderung")); };
        const auto stand = [](const DigiDienst &d, const Veranstaltung &w) {
            auto r = vergleicheDigital(w.turniere[0], d.vergleichsdaten(7));
            return r.at(0);
        };
        {
            DigiDienst d;
            d.setzeBediener("tina");
            d.setzeVeranstaltung(v);
            d.setzeAblage(pfad);
            const QString f = d.gibFrei(7, 0);
            const QString s = sitzungVon(d, 1, "Tablet-1");
            const auto ab = [&](const QJsonArray &w, int rev) {
                QCOMPARE(d.sendeAb(s, f, {{"werte", w}, {"revision", rev}}).status, 200);
                const bool ja = trageBogenEin(v, *d.bogen(7, 0, 1)); // wie die Oberfläche
                v.turniere[0].runden[0].eingabe = Eingabeweg::Digital;
                d.meldeUebernahme(7, 0, 1, ja);
                d.setzeVeranstaltung(v);
            };
            ab(werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}}), 1);
            QCOMPARE(hand(d), 0);
            QCOMPARE(stand(d, v).anzahl(Bogenvergleich::Gleich), 1);
            QCOMPARE(stand(d, v).anzahl(Bogenvergleich::KeineDigiDaten) + stand(d, v).anzahl(Bogenvergleich::Offen), 2);

            auto &wert = v.turniere[0].runden[0].wertungen;
            wert[0][2][0] = 0;
            wert[0][3][0] = 1;
            d.setzeVeranstaltung(v);
            d.setzeVeranstaltung(v); // unverändert: kein zweiter Eintrag
            QCOMPARE(hand(d), 1);
            const QJsonObject o = d.protokoll().last();
            QCOMPARE(o["wer"].toString(), QString("tina"));
            QCOMPARE(o["aenderungen"].toArray().size(), 2);
            QVERIFY2(o["text"].toString().contains("Langsamer Walzer Nr. 13: "), qPrintable(o["text"].toString()));
            QCOMPARE(stand(d, v).abweichungen(), 2);

            wert[0][2][0] = 1; // eine der beiden zurück, mit Anlass (WDSF: von der Chairperson angeordnet)
            d.pruefeHandaenderungen(v, QStringLiteral("tina"), false, QStringLiteral("angeordnet von C. Hair"));
            QCOMPARE(d.vergleichsdaten(7).ereignisse.back().grund, std::string("angeordnet von C. Hair"));
            d.setzeVeranstaltung(v);
            QCOMPARE(hand(d), 2);
            QCOMPARE(d.protokoll().last()["aenderungen"].toArray().size(), 1);
            QCOMPARE(stand(d, v).abweichungen(), 1);
            QCOMPARE(stand(d, v).zurueckgenommen.size(), std::size_t(1));
        }
        {
            DigiDienst d; // Neustart mit unverändertem Stand: bekannt, kein neuer Eintrag
            d.setzeVeranstaltung(v);
            d.setzeAblage(pfad);
            QCOMPARE(hand(d), 2);
            QCOMPARE(stand(d, v).abweichungen(), 1);
        }
        v.turniere[0].runden[0].wertungen[1][5][0] = 1; // Datei außerhalb geändert
        DigiDienst d;
        d.setzeBediener("tina");
        d.setzeVeranstaltung(v);
        d.setzeAblage(pfad);
        QCOMPARE(hand(d), 3);
        const auto r = stand(d, v);
        QCOMPARE(r.abweichungen(), 2);
        for (const DigiBogenstand &b : r.boegen)
            for (const DigiAbweichung &x : b.abweichungen)
                if (x.zelle.tanz == 1) {
                    QVERIFY(x.beimLaden && x.wer.empty()); // wer es war, ist nicht bekannt
                } else {
                    QVERIFY(!x.beimLaden);
                    QCOMPARE(x.wer, std::string("tina"));
                }
        // Am Gerät korrigiert: Der neue Bogen gilt, die alten Änderungen sind überholt.
        QVERIFY(d.entsperreBogen(7, 0, 1, "verrutscht", "Tina Leitung"));
        nimmBogenHeraus(v, 7, 0, 1, -1, "2026-12-25T10:05:00", "verrutscht", "Tina Leitung");
        d.setzeVeranstaltung(v);
        QCOMPARE(hand(d), 3); // geöffnet: keine Änderung am Turnierrechner
        QCOMPARE(stand(d, v).anzahl(Bogenvergleich::KorrekturOffen), 1);
        const QString s = sitzungVon(d, 1, "Tablet-1");
        QCOMPARE(d.sendeAb(s, d.freigaben().first().id, {{"werte", werte({{1, 0, 1, 1, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 5}}).status, 200);
        QVERIFY(trageBogenEin(v, *d.bogen(7, 0, 1)));
        d.meldeUebernahme(7, 0, 1, true);
        d.setzeVeranstaltung(v);
        QCOMPARE(hand(d), 3);
        QCOMPARE(stand(d, v).anzahl(Bogenvergleich::Gleich), 1);
        QCOMPARE(stand(d, v).korrekturen.size(), std::size_t(1));
        QCOMPARE(stand(d, v).korrekturen[0].grund, std::string("verrutscht"));
        QCOMPARE(stand(d, v).korrekturen[0].zellen.size(), std::size_t(2));
        QVERIFY(d.pruefeProtokoll().ok);
        QVERIFY(d.vergleichsdaten(7).protokollOk);
        QVERIFY(d.vergleichsdaten(99).abgaben.empty());
    }

    // Abgleich: ganzer Zettel gelöscht, Änderung vor dem Öffnen, Runde storniert und neu angelegt.
    void handaenderungUndRundenwechsel()
    {
        Veranstaltung v = erfunden();
        DigiDienst d;
        qint64 uhr = 1'800'000'000'000;
        d.setzeUhr([&] { return uhr; });
        d.setzeBediener("tina");
        d.setzeVeranstaltung(v);
        QString f = d.gibFrei(7, 0);
        const QJsonArray w = werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}});
        const auto stand = [&] { return vergleicheDigital(v.turniere[0], d.vergleichsdaten(7)).at(0); };
        const auto ab = [&](int wr, int rev) {
            const auto h = d.sendeAb(sitzungVon(d, wr, "Tablet"), f, {{"werte", w}, {"revision", rev}});
            QVERIFY2(h.status == 200, qPrintable(h.inhalt["text"].toString()));
            QVERIFY(trageBogenEin(v, *d.bogen(7, 0, wr)));
            v.turniere[0].runden[0].eingabe = Eingabeweg::Digital;
            d.meldeUebernahme(7, 0, wr, true);
            d.setzeVeranstaltung(v);
        };
        ab(1, 1);
        ab(2, 1);

        // Zettel von A ganz gelöscht: eine Änderung mit Name, keine fehlende Wertung
        const Veranstaltung vorher = v;
        for (auto &tanz : v.turniere[0].runden[0].wertungen)
            for (auto &s : tanz)
                s[0] = 0;
        std::erase(v.turniere[0].runden[0].erfassteZettel, 1);
        d.setzeVeranstaltung(v);
        QCOMPARE(stand().abweichungen(), 6);
        for (const DigiBogenstand &b : stand().boegen)
            for (const DigiAbweichung &x : b.abweichungen)
                QCOMPARE(x.wer, std::string("tina"));

        // Zurückgesetzt, geöffnet und bei zurückgestellter Uhr neu abgegeben: Die Änderungen bleiben sichtbar.
        v = vorher;
        d.setzeVeranstaltung(v);
        QCOMPARE(stand().abweichungen(), 0);
        QVERIFY(d.entsperreBogen(7, 0, 1, "Akku leer", "Tina Leitung"));
        nimmBogenHeraus(v, 7, 0, 1, -1, "2026-12-25T10:05:00", "Akku leer", "Tina Leitung");
        d.setzeVeranstaltung(v);
        uhr -= 3'600'000;
        ab(1, 2);
        QCOMPARE(stand().anzahl(Bogenvergleich::Gleich), 2);
        QCOMPARE(stand().zurueckgenommen.size(), std::size_t(2));
        QCOMPARE(stand().korrekturen.size(), std::size_t(1));
        QVERIFY(stand().korrekturen[0].erneut);

        // Runde storniert, mit gleichem Feld neu angelegt: alte Bögen zählen nicht mehr, neu abgeben geht.
        const Runde neu = erfunden().turniere[0].runden[0];
        v.turniere[0].runden.clear();
        d.setzeVeranstaltung(v);
        QCOMPARE(d.vergleichsdaten(7).ausErsetztenRunden, 2);
        v.turniere[0].runden = {neu};
        d.setzeVeranstaltung(v);
        QCOMPARE(stand().anzahl(Bogenvergleich::Offen), 3);
        QVERIFY(stand().korrekturen.empty() && stand().zurueckgenommen.empty());
        f = d.gibFrei(7, 0);
        ab(1, 3);
        ab(2, 3);
        QCOMPARE(stand().anzahl(Bogenvergleich::Gleich), 2);
        // In einem Schritt durch eine neue ersetzt
        v.turniere[0].runden = {neu};
        d.setzeVeranstaltung(v);
        QCOMPARE(d.vergleichsdaten(7).ausErsetztenRunden, 4);
        QVERIFY(d.vergleichsdaten(7).abgaben.empty());
        QVERIFY(d.pruefeProtokoll().ok);
    }

    // Eingabe nach jedem Tanz und Digi in derselben Runde: ein übernommener Tanzzettel überlebt weder Bogen noch Rücknahme.
    void bogenUndTanzzettel()
    {
        Veranstaltung v = erfunden();
        Runde &r = v.turniere[0].runden[0];
        r.maske = Eingabemaske::Tanz;
        DigiDienst d;
        d.setzeVeranstaltung(v);
        const QString f = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "Tablet-1");
        QCOMPARE(d.sendeAb(s, f, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 1}}).status, 200);
        r.erfassteTanzzettel = {{1, d.bogen(7, 0, 1)->taenze[0]}, {2, d.bogen(7, 0, 1)->taenze[0]}};
        QVERIFY(d.wendeAn(v));
        QCOMPARE(r.erfassteZettel, std::vector<int>{1});
        QCOMPARE(r.erfassteTanzzettel.size(), std::size_t(1)); // nur der des anderen
        QCOMPARE(tanzzettelzustand(v.turniere[0], r, 1, 0), Zettelzustand::Fertig);
        QCOMPARE(tanzzettelzustand(v.turniere[0], r, 1, 1), Zettelzustand::Fertig);
        d.wendeAn(v); // zweimal übernommen zählt einmal
        QCOMPARE(r.erfassteZettel, std::vector<int>{1});
        r.erfassteTanzzettel.push_back({1, d.bogen(7, 0, 1)->taenze[0]});
        nimmBogenHeraus(v, 7, 0, 1, -1, "2026-12-25T10:05:00", "Test", "Tina Leitung");
        QCOMPARE(r.erfassteTanzzettel.size(), std::size_t(1));
        QCOMPARE(tanzzettelzustand(v.turniere[0], r, 1, 0), Zettelzustand::Offen); // leer heißt offen, nicht „keine Kreuze“
    }

    void protokollInhalt()
    {
        QTemporaryDir dir;
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        const QString f = d.gibFrei(7, 0);
        QCOMPARE(d.anmelden({{"pin", "000000x"}, {"geraet", "Fremd"}}, QHostAddress("192.168.1.50")).status, 401);
        const QString s1 = sitzungVon(d, 1, "Tablet-1");
        d.speichereEntwurf(s1, f, {{"werte", werte({{0, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}, {"revision", 1}});
        d.speichereEntwurf(s1, f, {{"werte", werte({{1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}, {"revision", 2}});
        const QString s1b = d.anmelden({{"pin", d.pin(1)}, {"geraet", "Ersatz"}, {"ersetzen", true}},
                                       QHostAddress::LocalHost)
                                .inhalt["sitzung"]
                                .toString();
        const QJsonArray voll = werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}});
        QCOMPARE(d.sendeAb(s1b, f, {{"werte", voll}, {"revision", 3}}).status, 200);
        QVERIFY(!d.entsperreBogen(7, 0, 1, "  ", "Turnierleitung")); // Begründung ist Pflicht
        QVERIFY(d.entsperreBogen(7, 0, 1, "Kreuz bei Nr. 13 versehentlich", "Tina Leitung"));
        QCOMPARE(d.sendeAb(s1b, f, {{"werte", werte({{1, 1, 0, 1, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 4}}).status,
                 200);
        d.meldeUebernahme(7, 0, 1, true);
        d.sperre(7, 0);
        d.sperre(7, 0); // zweites Sperren ohne Freigabe: kein Eintrag

        const QStringList a = arten(d);
        for (const char *art : {"ablage_angelegt", "freigabe", "anmeldung_fehlgeschlagen", "anmeldung", "entwurf",
                                "verdraengt", "absendung", "entsperrt", "korrektur", "uebernahme", "sperre"})
            QVERIFY2(a.contains(art), art);
        QCOMPARE(a.count("sperre"), 1);
        const QByteArray roh = lies(dir.filePath("ball.digiprotokoll"));
        QVERIFY(!roh.contains("000000x")); // keine eingegebenen PINs
        QVERIFY(!roh.contains(d.pin(1).toUtf8()));
        for (const QJsonObject &o : d.protokoll()) {
            if (o["art"] == "entwurf" && o["revision"] == 2) {
                // Änderung je Zelle: Tanz, Startnummer, alt → neu
                const QJsonArray z = o["aenderungen"].toArray();
                QCOMPARE(z.size(), 2);
                QCOMPARE(z[0]["startnummer"].toInt(), 11);
                QCOMPARE(z[0]["neu"].toInt(), 1);
                QCOMPARE(z[1]["startnummer"].toInt(), 12);
                QCOMPARE(z[1]["alt"].toInt(), 1);
                QCOMPARE(o["gesetzt"].toInt(), 1);
            }
            if (o["art"] == "absendung") {
                QVERIFY(o["pruefsumme"].toString().startsWith("sha256:"));
                QCOMPARE(o["bogen"]["werte"].toArray(), voll);
                QCOMPARE(o["geraet"].toString(), QString("Ersatz"));
            }
            if (o["art"] == "entsperrt") {
                QCOMPARE(o["wer"].toString(), QString("Tina Leitung"));
                QCOMPARE(o["begruendung"].toString(), QString("Kreuz bei Nr. 13 versehentlich"));
            }
            QVERIFY(!o["text"].toString().isEmpty());
        }
        QVERIFY(d.pruefeProtokoll().ok);
    }

    void protokollManipulation()
    {
        QTemporaryDir dir;
        const QString prot = dir.filePath("ball.digiprotokoll");
        {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(dir.filePath("ball.json"));
            const QString f = d.gibFrei(7, 0);
            const QString s = sitzungVon(d, 2, "Tablet-2");
            d.sendeAb(s, f, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 1}});
            d.sperre(7, 0);
            QVERIFY(d.speichereAblage());
        }
        const QByteArray echt = lies(prot);
        QList<QByteArray> zeilen = echt.split('\n');
        zeilen.removeLast();
        QVERIFY(zeilen.size() >= 5);
        const QJsonObject anker = QJsonDocument::fromJson(lies(dir.filePath("ball.digi")))["protokoll"].toObject();
        QCOMPARE(anker["nr"].toInteger(), qint64(zeilen.size()));
        QVERIFY(pruefeDigiProtokoll(echt, anker["nr"].toInteger(), anker["hash"].toString()).ok);

        const auto ohne = [&](int weg) {
            QByteArray r;
            for (int i = 0; i < zeilen.size(); ++i)
                if (i != weg)
                    r += zeilen[i] + '\n';
            return r;
        };
        // Wert in einer mittleren Zeile geändert (abgesendeter Bogen).
        int absendung = -1;
        for (int i = 0; i < zeilen.size(); ++i)
            if (zeilen[i].contains("\"art\":\"absendung\""))
                absendung = i;
        QVERIFY(absendung > 0 && absendung < zeilen.size() - 1);
        QByteArray geaendert = echt;
        geaendert.replace(zeilen[absendung], QByteArray(zeilen[absendung]).replace("[1,1,1,0,0,0]", "[1,1,0,1,0,0]"));
        auto p = pruefeDigiProtokoll(geaendert);
        QVERIFY(!p.ok);
        QCOMPARE(p.fehlerZeile, absendung + 2); // die Folgezeile bemerkt es
        // Zeile entfernt.
        p = pruefeDigiProtokoll(ohne(1));
        QVERIFY(!p.ok);
        QCOMPARE(p.fehlerZeile, 2);
        // Letzte Zeile entfernt: nur mit Anker erkennbar.
        QVERIFY(pruefeDigiProtokoll(ohne(static_cast<int>(zeilen.size()) - 1)).ok);
        QVERIFY(!pruefeDigiProtokoll(ohne(static_cast<int>(zeilen.size()) - 1), anker["nr"].toInteger(), anker["hash"].toString()).ok);
        // Letzte Zeile geändert: nur mit Anker erkennbar.
        QByteArray letzte = echt;
        letzte.replace(zeilen.last(), QByteArray(zeilen.last()).replace("gesperrt", "gesperrX"));
        QVERIFY(pruefeDigiProtokoll(letzte).ok);
        QVERIFY(!pruefeDigiProtokoll(letzte, anker["nr"].toInteger(), anker["hash"].toString()).ok);

        // Beim Laden einer manipulierten Datei meldet der Dienst den Befund.
        const QByteArray digiEcht = lies(dir.filePath("ball.digi"));
        schreib(prot, geaendert);
        {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(dir.filePath("ball.json"));
            QVERIFY(d.ablageFehler().contains("Protokollprüfung"));
            QVERIFY(!d.pruefeProtokoll().ok);
        }
        // Abgeschnittenes Ende: einmal beim Laden erkannt, danach bleibt der
        // Befund stehen, obwohl stimmig weitergeschrieben und der Anker erneuert wird.
        schreib(prot, ohne(static_cast<int>(zeilen.size()) - 1));
        schreib(dir.filePath("ball.digi"), digiEcht);
        for (int lauf = 0; lauf < 2; ++lauf) {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(dir.filePath("ball.json"));
            d.gibFrei(7, 0);
            QVERIFY(d.speichereAblage());
            QVERIFY2(!d.pruefeProtokoll().ok, qPrintable(QString::number(lauf)));
            QVERIFY(d.pruefeProtokoll().text.contains("Beim Laden festgestellt"));
        }
        // Abgerissene letzte Zeile (Absturz beim Schreiben): abgetrennt,
        // vermerkt, die Kette bleibt prüfbar und gilt nicht als Befund.
        schreib(prot, echt + "{\"nr\":99,\"art\":\"entw");
        schreib(dir.filePath("ball.digi"), digiEcht);
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        QVERIFY(arten(d).contains("protokoll_abgerissen"));
        QVERIFY2(d.pruefeProtokoll().ok, qPrintable(d.pruefeProtokoll().text));
    }

    void wechselUndSpeichernUnter()
    {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.json"), b = dir.filePath("b.json"), c = dir.filePath("c.json");
        DigiDienst d;
        d.setzeVeranstaltung(erfunden("Ball A"));
        d.setzeAblage(a);
        const QString pinA = d.pin(1);
        const QString freigabeA = d.gibFrei(7, 0);
        // Veranstaltungswechsel wie in der Oberfläche: zurücksetzen, neue Veranstaltung, deren Ablage.
        d.zuruecksetzen();
        d.setzeVeranstaltung(erfunden("Ball B"));
        d.setzeAblage(b);
        QVERIFY(d.freigaben().isEmpty());
        d.zuruecksetzen();
        d.setzeVeranstaltung(erfunden("Ball A"));
        d.setzeAblage(a);
        QCOMPARE(d.pin(1), pinA);
        QCOMPARE(d.freigaben().first().id, freigabeA);
        // „Speichern unter“: ohne Zurücksetzen auf neuen Pfad, Zustand und Kette ziehen mit.
        const qint64 vorher = d.protokoll().size();
        d.setzeAblage(c);
        QVERIFY(QFile::exists(dir.filePath("c.digi")));
        QCOMPARE(d.pin(1), pinA);
        QVERIFY(d.protokoll().size() > vorher);
        QCOMPARE(d.protokoll().last()["art"].toString(), QString("ablage_umgezogen"));
        QVERIFY(pruefeDigiProtokoll(lies(dir.filePath("c.digiprotokoll"))).ok);
        // Ohne Datei: nur im Speicher, nichts auf Platte.
        d.zuruecksetzen();
        d.setzeVeranstaltung(erfunden("Ohne Datei"));
        d.gibFrei(7, 0);
        QVERIFY(d.ablagePfad().isEmpty());
        QVERIFY(!d.protokoll().isEmpty());
        // Erstes Speichern schreibt den bisher gesammelten Stand samt Protokoll –
        // auch wenn am Ziel schon (verwaiste) Begleitdateien liegen: die werden
        // beiseitegelegt, nie geladen.
        const QString pinOhne = d.pin(1);
        schreib(dir.filePath("neu.digi"), lies(dir.filePath("a.digi")));
        d.setzeAblage(dir.filePath("neu.json"), true);
        QCOMPARE(d.pin(1), pinOhne);
        QCOMPARE(d.freigaben().size(), 1);
        QVERIFY(lies(dir.filePath("neu.digiprotokoll")).contains("\"art\":\"freigabe\""));
        QCOMPARE(QDir(dir.path()).entryList({"neu.digi.ersetzt-*"}).size(), 1);
    }

    void pinFreigabeUeberstehtNeustart()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        const int id = erfunden().turniere.front().id;
        {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(pfad);
            QVERIFY(d.setzePinFreigabe(id, true, "Test"));
        }
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(pfad);
        QVERIFY(d.pinsFrei(id));
        d.zuruecksetzen();
        QVERIFY(!d.pinsFrei(id));
    }

    // DK-3: Quittiert wird nur, was auf der Platte liegt. Ein Verzeichnis unter dem
    // Namen der Ablage lässt jedes Schreiben scheitern (auch für root).
    void abgabeErstNachDemSpeichern()
    {
        QTemporaryDir dir;
        const QString digi = dir.filePath("ball.digi");
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        const QString id = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "g1");
        QSignalSpy abgesendet(&d, &DigiDienst::bogenAbgesendet);
        const QJsonObject bogen{{"revision", 5}, {"werte", werte({{1, 1, 1, 0, 0, 0}, {0, 0, 0, 1, 1, 1}})}};

        QVERIFY(QFile::remove(digi));
        QVERIFY(QDir().mkpath(digi + "/x"));
        for (int i = 0; i < 2; ++i) {
            const DigiDienst::Antwort a = d.sendeAb(s, id, bogen);
            QCOMPARE(a.status, 503);
            QCOMPARE(a.inhalt["fehler"].toString(), QString("nicht_gespeichert"));
        }
        QCOMPARE(abgesendet.size(), 0);
        QVERIFY(!d.bogen(7, 0, 1)->abgesendet);
        QCOMPARE(d.bogen(7, 0, 1)->werte[0][0], 1); // als Teilergebnis im Speicher
        QVERIFY(!d.ablageFehler().isEmpty());
        QCOMPARE(arten(d).count("abgabe_nicht_gespeichert"), 1);
        QCOMPARE(arten(d).count("absendung"), 0);

        QVERIFY(QDir(digi).removeRecursively());
        QCOMPARE(d.sendeAb(s, id, bogen).status, 200);
        QVERIFY(d.ablageFehler().isEmpty());
        QCOMPARE(abgesendet.size(), 1);
        // Ein Absturz gleich nach der Quittung: Der Bogen steht in der Datei.
        const QJsonArray boegen = QJsonDocument::fromJson(lies(digi)).object()["boegen"].toArray();
        QCOMPARE(boegen.size(), 1);
        QVERIFY(boegen[0]["abgesendet"].toBool());
    }

    // Nach einem Schreibfehler schreibt der Rechner von selbst nach.
    void teilergebnisWirdNachgeschrieben()
    {
        QTemporaryDir dir;
        const QString digi = dir.filePath("ball.digi");
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        const QString id = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "g1");
        QVERIFY(QFile::remove(digi));
        QVERIFY(QDir().mkpath(digi + "/x"));
        QCOMPARE(d.speichereEntwurf(s, id, {{"revision", 1}, {"werte", werte({{1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}}).status, 200);
        QTRY_VERIFY(!d.ablageFehler().isEmpty());
        QVERIFY(QDir(digi).removeRecursively());
        QTRY_VERIFY_WITH_TIMEOUT(d.ablageFehler().isEmpty(), 5000);
        QCOMPARE(QJsonDocument::fromJson(lies(digi)).object()["boegen"].toArray().size(), 1);
    }

    // Digi mitten in der Runde getauscht: Das neue bekommt den letzten Stand.
    void getauschtesDigiMachtWeiter()
    {
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        const QString id = d.gibFrei(7, 0);
        const QString alt = sitzungVon(d, 1, "alt");
        const QJsonArray teil = werte({{1, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}});
        QCOMPARE(d.speichereEntwurf(alt, id, {{"revision", 2}, {"werte", teil}}).status, 200);
        const auto bogen = [&](const QString &s) { return d.auftrag(s, -1, -1).inhalt["runden"][0]["bogen"].toObject(); };
        QCOMPARE(bogen(alt)["eigen"].toBool(), true);
        const auto a = d.anmelden({{"pin", d.pin(1)}, {"geraet", "neu"}, {"ersetzen", true}}, QHostAddress::LocalHost);
        const QString neu = a.inhalt["sitzung"].toString();
        QCOMPARE(bogen(neu)["werte"].toArray(), teil);
        QCOMPARE(bogen(neu)["revision"].toInt(), 2);
        QCOMPARE(bogen(neu)["eigen"].toBool(true), false);
        QCOMPARE(d.speichereEntwurf(neu, id, {{"revision", 3}, {"werte", werte({{1, 1, 1, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}}).status, 200);
        // Das alte Digi hat wieder WLAN: Es kommt nicht mehr durch.
        QCOMPARE(d.speichereEntwurf(alt, id, {{"revision", 9}, {"werte", teil}}).status, 401);
        QCOMPARE(d.bogen(7, 0, 1)->werte[0][2], 1);
    }

    void defekteZustandsdatei()
    {
        QTemporaryDir dir;
        schreib(dir.filePath("ball.digi"), "{kaputt");
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        QVERIFY(d.ablageFehler().contains("nicht lesbar"));
        QVERIFY(!d.pin(1).isEmpty());
        const QStringList beiseite = QDir(dir.path()).entryList({"ball.digi.defekt-*"});
        QCOMPARE(beiseite.size(), 1);
        QCOMPARE(lies(dir.filePath(beiseite.first())), QByteArray("{kaputt"));
        QVERIFY(QJsonDocument::fromJson(lies(dir.filePath("ball.digi"))).isObject());
    }
};

QTEST_GUILESS_MAIN(TestDigiAblage)
#include "tst_digiablage.moc"
