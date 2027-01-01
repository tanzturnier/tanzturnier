// Testserver für die digitale Wertung mit erfundener Veranstaltung: startet
// den Webserver, gibt Vor- und Endrunde frei und schreibt PINs und
// Anmelde-Adressen auf die Standardausgabe. Nur für Prüfungen mit Browser und App.
//   digi_testserver [port] [wdsf] [ajs|ajs24|formation] [name=Saal 2] [turnier=Titel] [zu] [suche] [suche=<UDP-Port>] [app=<Version>:<APK>]
//     wdsf: WDSF-Turnier (Anmelde- und Verwaltungsseite englisch); zu: noch nichts freigegeben
//     ajs: stattdessen AJS-Halbfinale (zwei Gruppen) und AJS-Finale mit Solotanz
//     ajs24: dasselbe nach AJS 24, Halbfinale mit zwei Werten, sechs kommen weiter
//     formation: Vor- und Endrunde mit WR-Gruppen und Punkten je Wertungsgebiet
//     app: dieses Paket als Update der Android-App ausliefern
//     suche: im Netz per Bonjour antworten (UDP 5353, echte Digis finden den Testserver); ohne: nur über die Adresse
// Befehle über die Standardeingabe (zeilenweise), <digi> = Kurzform wie K7M4:
//   digis | pins an|aus | frei <runde> [<tanz>] | sperre <runde> | binde <digi> | wr <digi> <kennung>
//   loese <digi> | name <digi> <text> | korrektur <runde> <kennung> [<tanz>] | bogen <runde> <kennung> [<tanz>]
//   uhr <runde> <tanz> <sekunden> | ausfall <runde> <nr> <tanz> | ende
// Sprachen: A ohne Angabe, B Nation GER, C Nation ITA, D ITA mit hinterlegtem Deutsch.
#include "kern/verfahren.h"
#include "server/digisuche.h"
#include "server/webserver.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QSocketNotifier>
#include <QTextStream>

#include <cstdio>

using namespace tz;

namespace {

// Halbfinale: ein Wert je Gruppe, Finale: zweiter Tanz solo. Festlegung wie in regelwerk/wdsf-2027.json.
void stelleAufAjs(Turnier &t, bool skating)
{
    for (Runde &r : t.runden) {
        r.taenze = t.taenze;
        r.wertungsrichterIds = t.wertungsrichterIds;
        r.verfahren = Wertungsverfahren::Ajs;
        AjsRegeln &g = r.ajs.regeln;
        g.vorhanden = true;
        g.fassung = "3.0";
        g.verfahren = "ajs-3";
        g.wertMin = 100;
        g.wertMax = 1000;
        g.schritt = 25;
        g.gruppen = {"TQ+PS", "MM+CP"};
        g.komponenten = {{"TQ", "Technical Qualities", 1000, 0, 0}, {"MM", "Movement to Music", 1000, 1, 0},
                         {"PS", "Partnering Skills", 1000, 0, 1}, {"CP", "Choreography and Presentation", 1000, 1, 1}};
        g.wertungsrichter = {4};
        r.ajs.gruppen = {{1, 3}, {2, 4}};
        r.ajs.toleranz = 150;
        r.ajs.tanzarten = {AjsTanzart::Gruppe, istPlatzierungsrunde(r) ? AjsTanzart::Solo : AjsTanzart::Gruppe};
        if (skating) { // AJS 24: alle werten alles, in Zehnteln, ohne Toleranz
            g.fassung = "24";
            g.verfahren = kAjs24;
            g.schritt = 10;
            g.wertungsrichter.clear(); // jede Zahl, gerade mit Hinweis
            g.gruppen = {"alle"};
            for (int k = 0; k < 4; ++k) {
                auto &x = g.komponenten[static_cast<std::size_t>(k)];
                x.gruppe = 0;
                x.wert = k;
                x.zusammen = k % 2;
            }
            r.ajs.gruppen = {t.wertungsrichterIds};
            r.ajs.toleranz = 0;
            r.ajs.kriterien = 2;
            r.zuQualifizieren = istPlatzierungsrunde(r) ? 0 : 6;
        }
    }
}

void befehl(Webserver &server, const QString &zeile)
{
    QTextStream aus(stdout);
    const QStringList w = zeile.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (w.isEmpty())
        return;
    DigiDienst &d = server.digi();
    DigiVerbindungen &v = server.verbindungen();
    const auto wr = [&](const QString &kennung) {
        for (const Wertungsrichter &x : d.veranstaltung().wertungsrichter)
            if (QString::fromStdString(x.kennung) == kennung)
                return x.id;
        return 0;
    };
    const auto geraet = [&](const QString &digi) {
        for (const DigiGeraet &g : v.digis())
            if (g.digi == digi)
                return g.geraet;
        return QString();
    };
    const QString b = w[0], x = w.value(1), wer = QStringLiteral("Testserver");
    if (b == "digis") {
        for (const DigiGeraet &g : v.digis())
            aus << g.digi << " name=" << g.name << " " << g.system << " ip=" << g.ip << " wlan=" << g.wlan << " signal=" << g.signal
                << " akku=" << g.akku << (g.verbunden ? " verbunden" : " getrennt") << (g.wertet ? " wertet" : "")
                << (g.wertetBei.isEmpty() ? QString() : " bei=" + g.wertetBei) << (g.gehoert.isEmpty() ? QString() : " gehoert=" + g.gehoert)
                << (g.fest ? " fest" : "") << " wr=" << g.wertungsrichterId << "\n";
    } else if (b == "pins") {
        d.setzePinFreigabe(1, x == "an", wer);
    } else if (b == "frei") {
        QString fehler;
        aus << (w.size() > 2 ? d.gibTanzFrei(1, x.toInt(), w.value(2).toInt(), &fehler) : d.gibFrei(1, x.toInt(), &fehler)) << fehler << "\n";
    } else if (b == "sperre") {
        d.sperre(1, x.toInt());
    } else if (b == "binde") {
        aus << v.binde(geraet(x), wer) << "\n";
    } else if (b == "wr") {
        aus << v.ordneZu(geraet(x), wr(w.value(2)), wer) << "\n";
    } else if (b == "loese") {
        v.loese(geraet(x), wer);
    } else if (b == "name") {
        v.benenne(geraet(x), w.mid(2).join(QLatin1Char(' ')), wer);
    } else if (b == "korrektur") {
        aus << (d.entsperreBogen(1, x.toInt(), wr(w.value(2)), "Test", wer, w.value(3, "-1").toInt()) ? "offen" : "nicht möglich") << "\n";
    } else if (b == "bogen") {
        const DigiBogen *g = d.bogen(1, x.toInt(), wr(w.value(2)), w.value(3, "-1").toInt());
        aus << (!g ? "keiner" : g->abgesendet ? "abgesendet" : "Entwurf");
        for (const auto &tanz : g ? g->werte : std::vector<std::vector<int>>{}) {
            aus << " |";
            for (const int wert : tanz)
                aus << " " << wert;
        }
        aus << (g && !g->unterschrift.empty() ? " unterschrieben" : "") << " wdsf=" << (g ? g->wdsfPruefsumme : -1) << "\n";
    } else if (b == "uhr") {
        aus << d.starteUhr(1, x.toInt(), w.value(2).toInt(), w.value(3).toInt()) << "\n";
    } else if (b == "ausfall") {
        Veranstaltung v2 = d.veranstaltung();
        v2.turniere[0].runden[static_cast<size_t>(x.toInt())].ausfaelle.push_back({w.value(2).toInt(), w.value(3).toInt()});
        server.setzeVeranstaltung(v2);
    } else if (b == "browser") {
        server.setzeBrowserwertung(x == QLatin1String("an"));
    } else if (b == "ende") {
        QCoreApplication::quit();
    }
    aus << "ok\n";
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? static_cast<quint16>(QString::fromLatin1(argv[1]).toUInt()) : 8090;

    QString name, titel;
    bool wdsf = false, zu = false, ajs = false, skating = false, formation = false;
    quint16 suchPort = 0;
    std::function<std::optional<Webserver::AppPaket>()> digiApp;
    for (const QString &a : app.arguments().mid(2)) {
        wdsf = wdsf || a == "wdsf";
        zu = zu || a == "zu";
        skating = skating || a == "ajs24";
        ajs = ajs || skating || a == "ajs";
        formation = formation || a == "formation";
        if (a == "suche")
            suchPort = kMdnsPort;
        if (a.startsWith("suche="))
            suchPort = static_cast<quint16>(a.mid(6).toUInt());
        if (a.startsWith("app=")) {
            const QString version = a.section(QLatin1Char('='), 1).section(QLatin1Char(':'), 0, 0), pfad = a.section(QLatin1Char(':'), 1);
            QFile f(pfad);
            if (!f.open(QIODevice::ReadOnly))
                qFatal("App-Paket nicht lesbar");
            const Webserver::AppPaket p{version, pfad, QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256)};
            digiApp = [p] { return std::optional(p); };
        }
        if (a.startsWith("name="))
            name = a.mid(5);
        if (a.startsWith("turnier="))
            titel = a.mid(8);
    }

    Veranstaltung v;
    v.titel = "Herbstball (Testdaten)";
    const char *namen[] = {"Anna Probe", "Bernd Beispiel", "Clara Muster", "Dirk Demo", "Eva Exempel"};
    for (int i = 0; i < 5; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, char('A' + i));
        w.name = namen[i];
        v.wertungsrichter.push_back(w);
    }
    v.wertungsrichter[1].verein.nation = "GER";
    v.wertungsrichter[2].verein.nation = v.wertungsrichter[3].verein.nation = "ITA";
    v.wertungsrichter[3].sprache = "de";
    Turnier t;
    t.id = 1;
    if (wdsf)
        t.turnierform = "WDSF Open";
    t.titel = titel.isEmpty() ? "Hgr. C Standard" : titel.toStdString();
    t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    Runde vor;
    vor.art = Rundenart::Vorrunde;
    vor.zuQualifizieren = 6;
    vor.eingabe = Eingabeweg::Digital;
    for (int nr = 101; nr <= 113; ++nr) {
        Starter s;
        s.id = nr;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = nr;
        m.startnummer = nr;
        t.meldungen.push_back(m);
        vor.startnummern.push_back(nr);
    }
    vor.auslosung.herkunft = Losherkunft::VonHand;
    vor.auslosung.gruppen = {{{101, 104, 107, 110, 113, 103, 106}, {102, 105, 108, 111, 109, 112}},
                             {{102, 103, 104, 108, 112, 113, 109}, {101, 105, 106, 107, 110, 111}},
                             {{101, 102, 103, 105, 107, 111, 113}, {104, 106, 108, 109, 110, 112}}};
    for (auto &tanz : vor.auslosung.gruppen)
        for (auto &g : tanz)
            std::sort(g.begin(), g.end());
    Runde end;
    end.art = Rundenart::Endrunde;
    end.eingabe = Eingabeweg::Digital;
    end.startnummern = {101, 103, 104, 107, 110, 112};
    if (ajs) {
        t.titel = "World Open Standard";
        t.taenze = {"Langsamer Walzer", "Tango"};
        t.wertungsrichterIds = skating ? std::vector<int>{1, 2, 3} : std::vector<int>{1, 2, 3, 4};
        vor.art = Rundenart::Zwischenrunde;
        vor.startnummern.pop_back();
        vor.auslosung.gruppen = {{{101, 104, 105, 107, 110, 112}, {102, 103, 106, 108, 109, 111}},
                                 {{102, 104, 106, 108, 110, 112}, {101, 103, 105, 107, 109, 111}}};
    }
    t.runden = {vor, end};
    if (ajs)
        stelleAufAjs(t, skating);
    if (formation) {
        t.wettbewerbsart = "Formation";
        t.titel = "Regionalliga Standard";
        t.taenze = {"Vortrag"};
        t.wertungsrichterIds = {1, 2, 3, 4};
        t.runden[0].startnummern.resize(8);
        t.runden[0].zuQualifizieren = 5;
        for (Runde &r : t.runden) {
            r.auslosung = {};
            r.einzelvortrag = true;
            r.wrGruppen = {{"untere", {"TQ", "MM"}, {1, 2}}, {"obere", {"TS", "CP"}, {3, 4}}};
        }
    }
    v.turniere = {t};

    Webserver server;
    server.digiApp = digiApp;
    if (wdsf)
        server.setzeSprache(QStringLiteral("en")); // Verwaltungsseite englisch
    if (!server.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    server.setzeVeranstaltung(v);
    server.setzeRechnername(name);
    // Je Port eine eigene Identität: Mehrere Testserver sind so mehrere Rechner.
    QString fehler;
    DigiSuche suche;
    if (!server.starteApp(QDir::temp().filePath(QStringLiteral("digi_testserver-%1").arg(port)), &fehler))
        QTextStream(stderr) << "Digi-App nicht verfügbar: " << fehler << "\n";
    else if (suchPort && !suche.starte(server.appPort(), server.kennung(), suchPort))
        QTextStream(stderr) << "Digi-Suche nicht verfügbar\n";
    QTextStream aus(stdout);
    for (int runde : {0, 1})
        for (int n = 0; n < (zu ? 0 : ajs ? 2 : 1); ++n) {
            if (server.digi().gibFrei(1, runde, &fehler).isEmpty())
                aus << "Nicht freigegeben: " << fehler << "\n";
        }
    if (ajs && !zu)
        server.digi().starteUhr(1, 0, 0, 105);
    const QStringList adressen = digiAdressen(port);
    aus << "Adressen: " << adressen.join(QStringLiteral(", ")) << "\n";
    for (const QJsonValue &p : server.digi().pinListe()) {
        const QJsonObject o = p.toObject();
        aus << o["kennung"].toString() << " PIN " << o["pin"].toString() << " TOKEN "
            << server.digi().anmeldeToken(o["id"].toInt()) << "\n";
    }
    aus << "App-Port " << server.appPort() << " Kennung " << server.kennung() << "\n";
    aus.flush();
#ifndef Q_OS_WIN // QSocketNotifier nimmt dort keine Konsole
    QSocketNotifier ein(0, QSocketNotifier::Read);
    QObject::connect(&ein, &QSocketNotifier::activated, &app, [&] {
        char puffer[512];
        if (!fgets(puffer, sizeof puffer, stdin))
            ein.setEnabled(false);
        else
            befehl(server, QString::fromUtf8(puffer).trimmed());
    });
    setvbuf(stdin, nullptr, _IONBF, 0);
#endif
    return app.exec();
}
