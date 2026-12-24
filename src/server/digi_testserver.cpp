// Testserver für die digitale Wertung mit erfundener Veranstaltung: startet
// den Webserver, gibt Vor- und Endrunde frei und schreibt PINs und
// Anmelde-Adressen auf die Standardausgabe. Nur für Browser-Prüfungen.
//   digi_testserver [port] [wdsf]   – wdsf: WDSF-Turnier (Anmelde- und Verwaltungsseite englisch)
// Sprachen: A ohne Angabe, B Nation GER, C Nation ITA, D ITA mit hinterlegtem Deutsch.
#include "server/webserver.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QTextStream>

using namespace tz;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = argc > 1 ? static_cast<quint16>(QString::fromLatin1(argv[1]).toUInt()) : 8090;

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
    if (argc > 2 && qstrcmp(argv[2], "wdsf") == 0)
        t.turnierform = "WDSF Open";
    t.titel = "Hgr. C Standard";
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
    t.runden = {vor, end};
    v.turniere = {t};

    Webserver server;
    if (argc > 2 && qstrcmp(argv[2], "wdsf") == 0)
        server.setzeSprache(QStringLiteral("en")); // Verwaltungsseite englisch
    if (!server.starte(port)) {
        QTextStream(stderr) << "Port " << port << " belegt\n";
        return 1;
    }
    server.setzeVeranstaltung(v);
    server.digi().gibFrei(1, 0);
    server.digi().gibFrei(1, 1);

    QTextStream aus(stdout);
    const QStringList adressen = digiAdressen(port);
    aus << "Adressen: " << adressen.join(QStringLiteral(", ")) << "\n";
    for (const QJsonValue &p : server.digi().pinListe()) {
        const QJsonObject o = p.toObject();
        aus << o["kennung"].toString() << " PIN " << o["pin"].toString() << " TOKEN "
            << server.digi().anmeldeToken(o["id"].toInt()) << "\n";
    }
    aus.flush();
    return app.exec();
}
