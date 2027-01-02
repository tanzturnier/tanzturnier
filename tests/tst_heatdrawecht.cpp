// Versand gegen den echten Dienst https://heatdraw.app, mit dem eingebauten Token des Programms (docs/heatdraw.md).
// Ohne Token oder ohne Netz wird übersprungen. Jeder Lauf legt eine eigene Veranstaltung „TEST …“ mit erfundenen
// Startern an und zieht sie am Ende zurück. Kein Lasttest: wenige Dokumente, 429 hält der Sender selbst ein.
#include "heatdraw/heatdrawsender.h"
#include "heatdrawbeispiele.h"
#include "kern/ablauf.h"

#include <QNetworkReply>
#include <QSignalSpy>
#include <QTest>
#include <QTimeZone>
#include <QUuid>

using namespace Qt::StringLiterals;
using namespace tz;
using namespace tz::beispiel;
using Stand = HeatdrawSender::Stand;
using Art = HeatdrawDokument::Art;

namespace {

constexpr int kFrist = 60'000;

// Heutiger Tag: Bliebe nach einem Abbruch etwas liegen, läuft es beim Dienst nach sieben Tagen ab.
Veranstaltung testturnier()
{
    Veranstaltung v = veranstaltung(4);
    const std::string heute = QDate::currentDate().toString(Qt::ISODate).toStdString();
    v.titel = "TEST Tanzturnier, automatischer Testlauf";
    v.heatdraw.test = true;
    v.datumVon = v.datumBis = v.turniere[0].datum = heute;
    int nr = 0; // Nummern, die es nicht gibt: Niemand, der sich selbst verfolgt, bekommt eine Nachricht
    for (Starter &s : v.starter)
        for (Person *p : {&s.partner, &s.partnerin}) {
            p->wdsfId = QString::number(++nr).rightJustified(8, u'0').toStdString();
            p->dtvId = p->wdsfId;
        }
    Runde r = runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0);
    werte(r, kEndrunde, kEndrunde);
    for (Meldung &m : v.turniere[0].meldungen)
        m.anwesenheit = Anwesenheit::Anwesend;
    v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere[0].runden = {r};
    schliesseTurnierAb(v.turniere[0], heute + "T08:50");
    // Zweites Turnier: Einzel, Team mit Kennungen und Team, von dem keine bekannt sind.
    Turnier andere;
    andere.id = 8;
    andere.titel = "TEST Einzel und Teams";
    andere.turnierart = "Standard";
    andere.datum = heute;
    for (int i = 0; i < 3; ++i) {
        Starter s;
        s.id = 201 + i;
        s.art = i == 0 ? StarterArt::Einzel : StarterArt::Team;
        s.verein = {"TSC Beispiel", "TBW", "GER"};
        if (i == 0)
            s.partner = {"Kim", "Probe", "00000091", "00000091"};
        else
            s.teamname = "TEST Team " + std::to_string(i);
        if (i == 1) {
            s.aufstellung.resize(2);
            s.aufstellung[0].person = {"Max", "Muster", "00000092", "00000092"};
            s.aufstellung[1].person = {"Alex", "Muster", "00000093", ""};
        }
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 11 + i;
        andere.meldungen.push_back(m);
    }
    v.turniere.push_back(andere);
    Zeitplanposition pause;
    pause.art = Positionsart::FreierBlock;
    pause.titel = "Pause";
    pause.dauer = 900;
    fuegePositionEin(v, pause, heute, 1, 0);
    veroeffentlicheZeitplan(v, heute + "T08:00:00");
    return v;
}

HeatdrawSatz satz(const Veranstaltung &v, bool mitErgebnissen)
{
    HeatdrawSatz s = heatdrawDokumente(v, {QDate::currentDate().toString(Qt::ISODate) + u"T09:00:00"_s, u"Europe/Berlin"_s});
    if (!mitErgebnissen)
        std::erase_if(s.dokumente, [](const HeatdrawDokument &d) { return d.art == Art::Runde || d.art == Art::Ergebnis; });
    return s;
}

} // namespace

class TstHeatdrawecht : public QObject {
    Q_OBJECT

    struct Antwort {
        int status = 0;
        QJsonObject inhalt;
    };
    HeatdrawZugang m_zugang;
    QNetworkAccessManager m_netz;
    QString m_event;

    Antwort rufe(const QByteArray &methode, const QString &pfad)
    {
        for (int versuch = 0;; ++versuch) {
            QNetworkRequest r(QUrl(m_zugang.adresse.toString() + u"/v1"_s + pfad));
            r.setRawHeader("Authorization", "Bearer " + m_zugang.token.toUtf8());
            r.setHeader(QNetworkRequest::UserAgentHeader, u"Tanzturnier/test"_s);
            r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            r.setTransferTimeout(20'000);
            std::unique_ptr<QNetworkReply> a(m_netz.sendCustomRequest(r, methode));
            QSignalSpy fertig(a.get(), &QNetworkReply::finished);
            if (!a->isFinished())
                fertig.wait(25'000);
            const int status = a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status != 429 || versuch == 3)
                return {status, QJsonDocument::fromJson(a->readAll()).object()};
            QTest::qWait(std::clamp(a->rawHeader("Retry-After").toInt(), 1, 60) * 1000);
        }
    }
    QString ereignis(const QString &rest = {}) const { return u"/events/"_s + m_event + rest; }

    // Alles angekommen? Sonst der Grund.
    static QString sendeAlles(HeatdrawSender &s, const HeatdrawSatz &soll)
    {
        s.setzeSoll(soll);
        if (QTest::qWaitFor([&] { return s.stand() == Stand::Aktuell; }, kFrist))
            return {};
        return s.text() + u" / "_s + s.letzterFehler();
    }
    // Jedes Feld, das wir geschickt haben, steht so beim Dienst. Zeiten zählen als Zeitpunkt.
    static QString abweichung(const QJsonValue &soll, const QJsonValue &ist, const QString &stelle)
    {
        if (soll.isObject()) {
            const QJsonObject o = soll.toObject();
            for (auto it = o.begin(); it != o.end(); ++it)
                if (const QString f = abweichung(it.value(), ist.toObject()[it.key()], stelle + u'/' + it.key()); !f.isEmpty())
                    return f;
            return {};
        }
        if (soll.isArray()) {
            const QJsonArray a = soll.toArray(), b = ist.toArray();
            if (a.size() != b.size())
                return stelle + u": Anzahl"_s;
            for (qsizetype i = 0; i < a.size(); ++i)
                if (const QString f = abweichung(a[i], b[i], stelle + u'/' + QString::number(i)); !f.isEmpty())
                    return f;
            return {};
        }
        if (soll == ist)
            return {};
        const QDateTime x = QDateTime::fromString(soll.toString(), Qt::ISODate), y = QDateTime::fromString(ist.toString(), Qt::ISODate);
        return soll.toString().contains(u'T') && x.isValid() && x == y ? QString() : stelle;
    }
    QString vergleiche(const HeatdrawSatz &s)
    {
        for (const HeatdrawDokument &d : s.dokumente) {
            const Antwort a = rufe("GET", ereignis(d.pfad));
            if (a.status != 200)
                return d.pfad + u": "_s + QString::number(a.status) + u' ' + a.inhalt["code"].toString();
            QJsonObject soll = d.inhalt;
            soll.remove("test"); // hat seinen eigenen Test
            if (const QString f = abweichung(soll, a.inhalt, d.pfad); !f.isEmpty())
                return f;
        }
        return {};
    }

private slots:
    void initTestCase()
    {
        m_zugang = heatdrawZugang();
        if (m_zugang.token.isEmpty())
            QSKIP("Ohne TANZTURNIER_HEATDRAW_TOKEN gebaut: kein Test gegen den echten Dienst.");
        m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
        if (rufe("GET", u"/client"_s).status == 0)
            QSKIP("heatdraw.app ist von hier nicht erreichbar.");
    }
    void init() { m_event = QUuid::createUuid().toString(QUuid::WithoutBraces); }
    void cleanup() // auch nach einem Fehlschlag
    {
        if (m_zugang.token.isEmpty())
            return;
        const int status = rufe("DELETE", ereignis()).status;
        QVERIFY2(status == 204 || status == 404, qPrintable(u"Zurückziehen: %1"_s.arg(status)));
        QCOMPARE(rufe("GET", ereignis()).status, 404);
    }

    void verbindung()
    {
        HeatdrawSender s(m_zugang);
        QSignalSpy geprueft(&s, &HeatdrawSender::geprueft);
        s.pruefeVerbindung();
        QVERIFY(geprueft.wait(kFrist));
        QVERIFY2(geprueft[0][0].toBool(), qPrintable(geprueft[0][1].toString()));
    }

    void veranstaltungTurnierZeitplan()
    {
        Veranstaltung v = testturnier();
        HeatdrawStand gemerkt(m_event);
        {
            HeatdrawSender s(m_zugang);
            s.setzeSicherung([&](const HeatdrawStand &x) { gemerkt = x; });
            s.starte(HeatdrawStand(m_event));
            const HeatdrawSatz soll = satz(v, false);
            QCOMPARE(soll.dokumente.size(), std::size_t(4));
            QCOMPARE(sendeAlles(s, soll), QString());
            QCOMPARE(vergleiche(soll), QString());
            v.turniere[0].titel = "TEST geändert";
            v.turniere[0].meldungen[3].anwesenheit = Anwesenheit::FehltUnentschuldigt;
            QCOMPARE(sendeAlles(s, satz(v, false)), QString());
            QCOMPARE(vergleiche(satz(v, false)), QString());
        }
        // Versionen verloren, etwa an einem anderen Rechner: Der Dienst nennt seine, danach stimmt der Stand wieder.
        v.turniere[0].titel = "TEST nach Verlust der Versionen";
        HeatdrawSender s(m_zugang);
        s.starte(HeatdrawStand(m_event));
        QCOMPARE(sendeAlles(s, satz(v, false)), QString());
        QCOMPARE(vergleiche(satz(v, false)), QString());
    }

    void testkennzeichen()
    {
        Veranstaltung v = testturnier();
        HeatdrawSender s(m_zugang);
        s.starte(HeatdrawStand(m_event));
        QCOMPARE((*inhalt(satz(v, false), {}))["test"], QJsonValue(true));
        QCOMPARE(sendeAlles(s, satz(v, false)), QString());
        const Antwort a = rufe("GET", ereignis());
        QCOMPARE(a.status, 200);
        if (!a.inhalt.contains("test"))
            QSKIP("Der Server kann das Testkennzeichen noch nicht.");
        QCOMPARE(a.inhalt["test"], QJsonValue(true));
        QSignalSpy fest(&s, &HeatdrawSender::kennzeichenFest);
        v.heatdraw.test = false;
        s.setzeSoll(satz(v, false));
        QVERIFY(QTest::qWaitFor([&] { return !fest.isEmpty(); }, kFrist));
    }

    void offizielle()
    {
        Veranstaltung v = testturnier();
        mitOffiziellen(v);
        v.wertungsrichter[0].wdsfId = "00000081";
        v.wertungsrichter[0].verbandsId = v.funktionaere[1].verbandsId = "00000081";
        v.wertungsrichter[2].verbandsId = "00000083";
        v.funktionaere[0].verbandsId = "00000084";
        const HeatdrawSatz soll = satz(v, false);
        QCOMPARE((*inhalt(soll, {}))["officials"].toArray().size(), 3);
        HeatdrawSender s(m_zugang);
        s.starte(HeatdrawStand(m_event));
        QCOMPARE(sendeAlles(s, soll), QString());
        const Antwort a = rufe("GET", ereignis());
        QCOMPARE(a.status, 200);
        if (!a.inhalt.contains("officials"))
            QSKIP("Der Server kann Offizielle noch nicht.");
        QCOMPARE(vergleiche(soll), QString());
    }

    void rundeUndErgebnis()
    {
        // Ein älterer Stand des Dienstes kennt die Pfade nicht.
        for (const QString &pfad : {u"/competitions/t7/rounds/r1"_s, u"/competitions/t7/result"_s}) {
            const Antwort a = rufe("GET", ereignis(pfad));
            if (a.inhalt["code"] == "route_not_found"_L1 || a.status == 405 || a.status == 501)
                QSKIP("Der Server kann Runden und Endergebnis noch nicht.");
        }
        const HeatdrawSatz soll = satz(testturnier(), true);
        QCOMPARE(soll.dokumente.size(), std::size_t(6));
        HeatdrawSender s(m_zugang);
        s.starte(HeatdrawStand(m_event));
        QCOMPARE(sendeAlles(s, soll), QString());
        QCOMPARE(vergleiche(soll), QString());
    }
};

QTEST_GUILESS_MAIN(TstHeatdrawecht)
#include "tst_heatdrawecht.moc"
