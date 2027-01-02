// Selbsttest-Schritt WDSF-Zugang: Token eintragen, prüfen (gegen einen
// Nachbau auf diesem Rechner), speichern, entfernen. Das Token steht nie in
// den Einstellungen.
#include "esvlizenzen.h"
#include "exportdialoge.h"
#include "hauptfenster.h"
#include "ablaufseite.h"
#include <QAction>
#include "kern/ablauf.h"
#include "auswahl.h"
#include "personalplanseite.h"
#include "seiten.h"
#include "stichrundendialog.h"
#include "stammseiten.h"
#include "wdsfdialog.h"
#include "wdsfhochladen.h"
#include "wdsfoffiziellehochladen.h"
#include "wdsflizenzen.h"
#include "wdsfrangliste.h"
#include "wdsfturnier.h"
#include "wdsfveranstaltung.h"

#include "daten/speicher.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include "http/httpserver.h"
#include "upload/zugangsdaten.h"

#include <QApplication>
#include <QMenuBar>
#include <QTreeWidgetItemIterator>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QScopeGuard>
#include <QTimer>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPlainTextEdit>
#include <QSettings>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QUrlQuery>

#include <functional>

namespace tz {

void wdsfTest(const std::function<void(bool, const QString &)> &pruefe)
{
    setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
    HttpServer http;
    int anfragen = 0;
    http.route(QStringLiteral("/api/2/country"), HttpMethode::Get, [&](const HttpAnfrage &a) {
        ++anfragen;
        if (a.value("X-WDSF-API-Key") != "nur-im-speicher")
            return HttpAntwort(HttpStatus::Unauthorized);
        return HttpAntwort("application/vnd.worlddancesport.countries+json", "[{\"name\":\"GER\",\"iso2Code\":\"DE\",\"isActiveNMB\":true}]");
    });
    http.oeffne(QHostAddress::LocalHost, 0);
    const QUrl basis(QStringLiteral("http://localhost:%1/api/2").arg(http.port()));
    const auto pruefeToken = [&](WdsfZugangSeite &d) {
        d.meldung()->clear();
        d.pruefKnopf()->click();
        QElapsedTimer uhr;
        uhr.start();
        while (!d.pruefKnopf()->isEnabled() && uhr.elapsed() < 5000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return d.meldung()->text();
    };
    {
        WdsfZugangSeite d;
        d.setzeBasis(basis);
        const bool ohne = pruefeToken(d).contains(QStringLiteral("eintragen")) && anfragen == 0;
        d.setzeEingabe(QStringLiteral("falsch"));
        const bool falsch = pruefeToken(d).contains(QStringLiteral("nimmt das Token nicht an"));
        d.setzeEingabe(QStringLiteral("nur-im-speicher"));
        const bool richtig = pruefeToken(d).startsWith(QStringLiteral("Verbunden"));
        pruefe(ohne && falsch && richtig && !d.entfernKnopf()->isEnabled(),
               QStringLiteral("WDSF-Zugang: ohne Token keine Anfrage, falsches abgelehnt, richtiges angenommen"));
        d.speichere();
        // Aufzeichnen: Vorgabe aus, wirksam erst mit OK
        const bool vorgabeAus = !wdsfAufzeichnen() && !d.aufzeichnenWahl()->isChecked();
        d.aufzeichnenWahl()->setChecked(true);
        const bool erstMitOk = !wdsfAufzeichnen() && d.speichere() && wdsfAufzeichnen() && WdsfZugangSeite().aufzeichnenWahl()->isChecked();
        d.aufzeichnenWahl()->setChecked(false);
        pruefe(vorgabeAus && erstMitOk && d.speichere() && !wdsfAufzeichnen(),
               QStringLiteral("WDSF-Zugang: Antworten aufzeichnen ist aus, gilt erst mit OK und lässt sich wieder abschalten"));
    }
    QSettings einst;
    einst.sync();
    bool imKlartext = false;
    for (const QString &k : einst.allKeys())
        imKlartext |= einst.value(k).toString().contains(QStringLiteral("nur-im-speicher"));
    pruefe(ladeWdsfToken(false) == QStringLiteral("nur-im-speicher") && !imKlartext,
           QStringLiteral("WDSF-Zugang: Token gespeichert, nicht in den Einstellungen"));
    {
        WdsfZugangSeite d;
        d.setzeBasis(basis);
        const bool gespeichertes = pruefeToken(d).startsWith(QStringLiteral("Verbunden")); // leeres Feld = das gespeicherte
        d.entfernKnopf()->click();
        const bool nochDa = ladeWdsfToken(false) == QStringLiteral("nur-im-speicher"); // erst mit OK
        d.speichere();
        pruefe(gespeichertes && nochDa && ladeWdsfToken(false).isEmpty(), QStringLiteral("WDSF-Zugang: gespeichertes Token geprüft und entfernt"));
    }
    setzeGeheimspeicher(nullptr);

    // Veranstaltung aus der WDSF-Datenbank: suchen, wählen, laden, speichern.
    int schreibend = 0;
    const auto json = [&](const char *typ, const QByteArray &inhalt) {
        return HttpAntwort(QByteArray("application/vnd.worlddancesport.") + typ + "+json", inhalt);
    };
    QByteArray land = "Austria"; // Austragungsland; in Deutschland geht die ESV vor
    http.route(QStringLiteral("/api/2/group"), HttpMethode::Get, [&](const HttpAnfrage &a) {
        const bool passt = a.query().queryItemValue("Location", QUrl::FullyDecoded) != QLatin1String("Nirgendwo");
        return json("groups", passt ? "[{\"id\":5,\"location\":\"Musterstadt\",\"country\":\"" + land + "\",\"startDate\":\"2027-03-13\",\"endDate\":\"2027-03-14\"}]" : QByteArray("[]"));
    });
    http.route(QStringLiteral("/api/2/competition"), HttpMethode::Get, [&] {
        return json("competitions",
                    "[{\"id\":1000,\"name\":\"Open Standard Adult\",\"discipline\":\"STANDARD\",\"age\":\"ADULT\",\"division\":\"General\","
                    "\"status\":\"Registering\",\"date\":\"2027-03-13\",\"competitionType\":\"OPEN\"},"
                    "{\"id\":1001,\"name\":\"Open Latin Youth\",\"discipline\":\"LATIN\",\"age\":\"YOUTH\",\"division\":\"General\","
                    "\"status\":\"Registering\",\"date\":\"2027-03-14\",\"competitionType\":\"WORLD OPEN NS\"},"
                    "{\"id\":1002,\"name\":\"Open Latin Adult\",\"discipline\":\"LATIN\",\"age\":\"ADULT\",\"division\":\"General\","
                    "\"status\":\"Canceled\",\"date\":\"2027-03-14\",\"competitionType\":\"OPEN\"}]");
    });
    QMap<int, QJsonObject> gemeldet; // POST official: nur der Schritt „Offizielle hochladen“ darf das
    http.route(QStringLiteral("/api/2/official"), HttpMethode::Post, [&](const HttpAnfrage &a) {
        const int id = 9100 + static_cast<int>(gemeldet.size());
        QJsonObject o = QJsonDocument::fromJson(a.body()).object();
        o["id"] = id;
        o["name"] = QStringLiteral("Gemeldet %1").arg(id);
        gemeldet[id] = o;
        return json("status", "{\"code\":201,\"messageId\":2,\"message\":\"Entity created.\",\"id\":\"" + QByteArray::number(id) + "\"}");
    });
    http.route(QStringLiteral("/api/2/official"), HttpMethode::Get, [&] {
        QByteArray neue;
        for (const QJsonObject &o : std::as_const(gemeldet))
            neue += ',' + QJsonDocument(o).toJson(QJsonDocument::Compact);
        return json("officials", "[{\"id\":9000,\"name\":\"Carla Chair (Chairman)\"},{\"id\":9001,\"name\":\"Anna Acht (Adjudicator)\"},"
                                 "{\"id\":9002,\"name\":\"Bernd Blick (Adjudicator)\"}" + neue + "]");
    });
    http.route(QStringLiteral("/api/2/official/<arg>"), HttpMethode::Get, [&](int id) {
        if (gemeldet.contains(id))
            return json("official", QJsonDocument(gemeldet.value(id)).toJson(QJsonDocument::Compact));
        const char *namen[] = {"Carla Chair", "Anna Acht", "Bernd Blick"};
        const int n = qBound(0, id - 9000, 2);
        return json("official", QStringLiteral("{\"id\":%1,\"name\":\"%2\",\"country\":\"Austria\",\"task\":\"%3\",\"letter\":%4,\"min\":%5}")
                                    .arg(id).arg(QLatin1String(namen[n]), n ? QStringLiteral("Adjudicator") : QStringLiteral("Chairman"),
                                         n ? QStringLiteral("\"%1\"").arg(QChar('A' + n - 1)) : QStringLiteral("null"))
                                    .arg(10090000 + n).toUtf8());
    });
    bool nummernGetauscht = false; // die beiden Paare tragen bei der WDSF die Nummer des anderen
    bool eineNummerFremd = false;  // die Nummer 14 trägt bei der WDSF ein dritter Teilnehmer
    http.route(QStringLiteral("/api/2/participant"), HttpMethode::Get, [&] {
        if (eineNummerFremd)
            return json("participants.couple", "[{\"id\":501,\"number\":12,\"name\":\"Muster, Max - Beispiel, Erika\",\"country\":\"Germany\",\"status\":\"Present\"},"
                                               "{\"id\":502,\"number\":99,\"name\":\"Probe, Paul - Test, Tina\",\"country\":\"Austria\",\"status\":\"Registered\"},"
                                               "{\"id\":503,\"number\":14,\"name\":\"Fremd, Fritz - Fremd, Frieda\",\"country\":\"Austria\",\"status\":\"Present\"}]");
        if (nummernGetauscht)
            return json("participants.couple", "[{\"id\":501,\"number\":14,\"name\":\"Muster, Max - Beispiel, Erika\",\"country\":\"Germany\",\"status\":\"Present\"},"
                                               "{\"id\":502,\"number\":12,\"name\":\"Probe, Paul - Test, Tina\",\"country\":\"Austria\",\"status\":\"Registered\"}]");
        return json("participants.couple", "[{\"id\":501,\"number\":12,\"name\":\"Muster, Max - Beispiel, Erika\",\"country\":\"Germany\",\"status\":\"Present\"},"
                                           "{\"id\":502,\"number\":14,\"name\":\"Probe, Paul - Test, Tina\",\"country\":\"Austria\",\"status\":\"Registered\"}]");
    });
    bool schreibfehler = false;      // die WDSF lehnt jede Änderung mit einem Serverfehler ab
    QMap<int, QByteArray> geaendert; // PUT participant/{id}: nur der Schritt „WDSF-Hochladen“ darf das
    http.route(QStringLiteral("/api/2/participant/<arg>"), HttpMethode::Put, [&](int id, const HttpAnfrage &a) {
        if (schreibfehler)
            return HttpAntwort(HttpStatus::NotImplemented);
        geaendert[id] = a.body();
        return json("status", "{\"code\":200,\"messageId\":3,\"message\":\"Entity updated.\"}");
    });
    // Endrunde der beiden Paare: beide Wertungsrichter setzen dasselbe.
    const auto endrunde = [](int platz) {
        QStringList taenze;
        for (const char *tanz : {"SAMBA", "CHA CHA CHA", "RUMBA", "PASO DOBLE", "JIVE"})
            taenze << QStringLiteral("{\"name\":\"%1\",\"isGroupDance\":false,\"scores\":[{\"kind\":\"final\",\"rank\":%2,\"adjudicator\":9001},"
                                     "{\"kind\":\"final\",\"rank\":%2,\"adjudicator\":9002}]}")
                          .arg(QLatin1String(tanz)).arg(platz);
        return taenze.join(QLatin1Char(','));
    };
    http.route(QStringLiteral("/api/2/participant/<arg>"), HttpMethode::Get, [&](int id) {
        const bool a = id == 501;
        return json("participant.couple",
                    QStringLiteral("{\"id\":%1,\"number\":%2,\"country\":\"%3\",\"coupleId\":\"rls-%1\",\"status\":\"Present\",\"athletes\":["
                                   "{\"name\":\"%4\",\"surname\":\"%5\",\"min\":%6},{\"name\":\"%7\",\"surname\":\"%8\",\"min\":%9}],"
                                   "\"rank\":\"%10\",\"rounds\":[{\"name\":\"F\",\"dances\":[%11]}]}")
                        .arg(id).arg(a ? 12 : 14).arg(a ? QStringLiteral("Germany") : QStringLiteral("Austria"),
                                                      a ? QStringLiteral("Max") : QStringLiteral("Paul"), a ? QStringLiteral("Muster") : QStringLiteral("Probe"))
                        .arg(10000000 + id).arg(a ? QStringLiteral("Erika") : QStringLiteral("Tina"), a ? QStringLiteral("Beispiel") : QStringLiteral("Test"))
                        .arg(10001000 + id).arg(a ? 1 : 2).arg(endrunde(a ? 1 : 2)).toUtf8());
    });
    // Bestand: zwei Paare; Einzelabrufe liefern Status und Ablauf.
    int exportAnfragen = 0;
    http.route(QStringLiteral("/api/2/person/export"), HttpMethode::Get, [&] {
        ++exportAnfragen;
        QByteArray l;
        for (int min : {10000501, 10001501, 10000502, 10001502})
            l += (l.isEmpty() ? "" : ",") + QByteArray("{\"id\":\"") + QByteArray::number(min) + "\",\"name\":\""
                 + (min == 10000501 ? "Max" : min == 10001501 ? "Erika" : min == 10000502 ? "Paul" : "Tina") + "\",\"surname\":\""
                 + (min == 10000501 ? "Muster" : min == 10001501 ? "Beispiel" : min == 10000502 ? "Probe" : "Test")
                 + "\",\"country\":\"Germany\",\"sex\":\"\",\"ageGroup\":\"Youth\",\"licenses\":[{\"type\":\"Athlete\",\"division\":\"General\"}]}";
        l += ",{\"id\":\"10090001\",\"name\":\"Anna\",\"surname\":\"Ahorn\",\"country\":\"Italy\",\"licenses\":[{\"type\":\"Adjudicator\",\"division\":\"General\"}]}";
        return json("persons.export", "[" + l + "]");
    });
    http.route(QStringLiteral("/api/2/couple/export"), HttpMethode::Get, [&] {
        return json("couples.export",
                    "[{\"id\":\"rls-501\",\"displayName\":\"Max Muster - Erika Beispiel\",\"manName\":\"Max\",\"manSurname\":\"Muster\",\"womanName\":\"Erika\","
                    "\"womanSurname\":\"Beispiel\",\"country\":\"Germany\",\"manMin\":10000501,\"womanMin\":10001501,\"division\":\"General\",\"agegroup\":\"YOUTH\"},"
                    "{\"id\":\"rls-502\",\"displayName\":\"Paul Probe - Tina Test\",\"manName\":\"Paul\",\"manSurname\":\"Probe\",\"womanName\":\"Tina\","
                    "\"womanSurname\":\"Test\",\"country\":\"Austria\",\"manMin\":10000502,\"womanMin\":10001502,\"division\":\"General\",\"agegroup\":\"YOUTH\"}]");
    });
    int personenAnfragen = 0;
    http.route(QStringLiteral("/api/2/person/<arg>"), HttpMethode::Get, [&](int min, const HttpAnfrage &a) {
        ++personenAnfragen;
        if (a.value("X-WDSF-API-Key") != "nur-im-speicher")
            return HttpAntwort(HttpStatus::Unauthorized);
        if (min == 10090404)
            return HttpAntwort(HttpStatus::NotFound);
        if (min == 10090001)
            return json("person", "{\"id\":10090001,\"name\":\"Anna\",\"surname\":\"Ahorn\",\"country\":\"Italy\",\"licenses\":["
                                  "{\"type\":\"Adjudicator\",\"status\":\"Active\",\"division\":\"General\",\"expiresOn\":\"2027-12-31\",\"cupOrChampionshipBlockedUntil\":\"2027-06-30\"},"
                                  "{\"type\":\"Athlete\",\"status\":\"Expired\",\"expiresOn\":\"2026-11-01\"}]}");
        if (min == 10090002) // wertete früher
            return json("person", "{\"id\":10090002,\"name\":\"Alt\",\"surname\":\"Richter\",\"licenses\":[{\"type\":\"Adjudicator\",\"status\":\"Expired\","
                                  "\"division\":\"General\",\"expiresOn\":\"2026-11-01\"}]}");
        // Der Herr des ersten Paares hat eine abgelaufene Lizenz.
        return json("person", QByteArray("{\"id\":") + QByteArray::number(min) + ",\"name\":\"Vor\",\"surname\":\"Nach\",\"licenses\":[{\"type\":\"Athlete\",\"status\":\""
                                  + (min == 10000501 ? "Expired" : "Active") + "\",\"division\":\"General\",\"expiresOn\":\""
                                  + (min == 10000501 ? "2026-11-01" : "2027-12-31") + "\"}]}");
    });
    http.route(QStringLiteral("/api/2/couple/<arg>"), HttpMethode::Get, [&](const QString &id) {
        return json("couple", "{\"id\":\"" + id.toUtf8() + "\",\"name\":\"Paar\",\"status\":\"Active\",\"man\":"
                                  + (id == QLatin1String("rls-501") ? "10000501,\"woman\":10001501}" : "10000502,\"woman\":10001502}"));
    });
    http.route(QStringLiteral("/api/2/ranking"), HttpMethode::Get, [&] {
        return json("ranking", "[{\"name\":\"Fremd, Franz - Fern, Frieda\",\"country\":\"Italy\",\"rank\":1,\"points\":900,\"manMin\":1,\"womanMin\":2,\"coupleId\":\"rls-1\"},"
                               "{\"name\":\"Probe, Paul - Test, Tina\",\"country\":\"Austria\",\"rank\":4,\"points\":700,\"manMin\":10000502,\"womanMin\":10001502,\"coupleId\":\"rls-502\"},"
                               "{\"name\":\"Muster, Max - Beispiel, Erika\",\"country\":\"Germany\",\"rank\":61,\"points\":300,\"manMin\":10000501,\"womanMin\":10001501,\"coupleId\":\"rls-501\"}]");
    });
    http.route(QStringLiteral("/api/2/competition/<arg>"), HttpMethode::Get, [&](int id) {
        if (id != 1001)
            return HttpAntwort(HttpStatus::NotFound);
        return json("competition", "{\"id\":1001,\"name\":\"Open Latin Youth\",\"discipline\":\"LATIN\",\"age\":\"YOUTH\","
                                   "\"division\":\"General\",\"status\":\"Registering\",\"date\":\"2027-03-14\",\"type\":\"OPEN\",\"country\":\"" + land + "\"}");
    });
    for (HttpMethode m : {HttpMethode::Post, HttpMethode::Put, HttpMethode::Delete}) {
        http.route(QStringLiteral("/api/2/<arg>"), m, [&](const QString &) {
            ++schreibend;
            return HttpAntwort(HttpStatus::Forbidden);
        });
        http.route(QStringLiteral("/api/2/<arg>/<arg>"), m, [&](const QString &, const QString &) {
            ++schreibend;
            return HttpAntwort(HttpStatus::Forbidden);
        });
    }
    const auto warte = [](const std::function<bool()> &fertig) {
        QElapsedTimer uhr;
        uhr.start();
        while (!fertig() && uhr.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return fertig();
    };
    {
        WdsfVeranstaltungDialog d(QStringLiteral("nur-im-speicher"));
        d.setzeBasis(basis);
        d.client().setzeAbstaende(0, 0, 0, 0, 5000);
        d.setzeZeitraum(QDate(2027, 3, 1), QDate(2027, 3, 31));
        const bool anfangs = !d.anlegeKnopf()->isEnabled();
        d.suchKnopf()->click();
        const bool gefunden = warte([&] { return d.wettbewerbsliste()->topLevelItemCount() == 3; }) && d.gruppenliste()->rowCount() == 1;
        // Der abgesagte Wettbewerb ist gesperrt und nicht angekreuzt.
        const bool wahl = gefunden && d.wettbewerbsliste()->topLevelItem(0)->checkState(0) == Qt::Checked
                          && d.wettbewerbsliste()->topLevelItem(2)->checkState(0) == Qt::Unchecked
                          && !(d.wettbewerbsliste()->topLevelItem(2)->flags() & Qt::ItemIsEnabled);
        pruefe(anfangs && wahl && d.titelfeld()->text() == QStringLiteral("WDSF Musterstadt 2027") && d.anlegeKnopf()->isEnabled(),
               QStringLiteral("WDSF-Veranstaltung: Suche zeigt die Veranstaltung, übernehmbare Wettbewerbe sind angekreuzt"));
        d.titelfeld()->setText(QStringLiteral("Musterstadt Open 2027"));
        d.anlegeKnopf()->click();
        const bool fertig = warte([&] { return d.result() == QDialog::Accepted; });
        Veranstaltung v = d.veranstaltung();
        belegeRegelwerkVor(v);
        bool inhalt = fertig && v.turniere.size() == 2 && v.starter.size() == 2 && v.wertungsrichter.size() == 2
                      && d.bericht().meldungen == 4 && v.funktionaere.size() == 1;
        if (inhalt) {
            const Turnier &st = v.turniere[0], &la = v.turniere[1];
            const Starter *s = starterMitNummer(v, la, 14);
            inhalt = st.turnierform == "WDSF Open" && la.turnierform == "WDSF World Open" && la.startgruppe == "Youth"
                     && la.turnierart == "Latein" && la.taenze.size() == 5 && st.wdsfNummer == "1000" && st.turnierNummer.empty()
                     && verbandDesTurniers(la) == Verband::WDSF && st.rollen.chairmanId == v.funktionaere[0].id
                     && v.wertungsrichter[0].kennung == "A" && v.wertungsrichter[0].verein.nation == "AUT" && s
                     && s->partner.nachname == "Probe" && s->partnerin.wdsfId == "10001502" && s->verein.nation == "AUT"
                     && starterMitNummer(v, st, 12) && v.datumVon == "2027-03-13" && v.datumBis == "2027-03-14";
        }
        pruefe(inhalt, QStringLiteral("WDSF-Veranstaltung: Turniere, Wertungsrichter, Chairperson und Paare mit MIN übernommen"));
        QTemporaryDir tmp;
        const QString pfad = tmp.filePath(QStringLiteral("wdsf.tanzturnier"));
        Veranstaltung gelesen;
        QString fehler;
        const bool rund = speichere(v, pfad, &fehler) && lade(pfad, gelesen, &fehler) && gelesen.turniere.size() == 2
                          && gelesen.turniere[1].meldungen.size() == 2 && gelesen.startnummernModus == StartnummernModus::JeTurnier;
        pruefe(rund && schreibend == 0, QStringLiteral("WDSF-Veranstaltung: gespeichert und wieder gelesen, an die WDSF nur lesende Anfragen"));
    }
    {
        WdsfVeranstaltungDialog d(QStringLiteral("nur-im-speicher"));
        d.setzeBasis(basis);
        d.client().setzeAbstaende(0, 0, 0, 0, 5000);
        d.ortfeld()->setText(QStringLiteral("Nirgendwo"));
        d.suchKnopf()->click();
        const bool leer = warte([&] { return d.meldung()->text().startsWith(QStringLiteral("Keine Veranstaltung gefunden")); });
        pruefe(leer && d.gruppenliste()->rowCount() == 0 && !d.anlegeKnopf()->isEnabled(),
               QStringLiteral("WDSF-Veranstaltung: unbekannter Ort liefert nichts, Anlegen bleibt gesperrt"));
    }
    // WDSF-Turnier in Deutschland: zuerst die ESV, dann die WDSF.
    {
        land = "Germany";
        WdsfVeranstaltungDialog neu(QStringLiteral("nur-im-speicher"));
        neu.setzeBasis(basis);
        neu.client().setzeAbstaende(0, 0, 0, 0, 5000);
        neu.setzeZeitraum(QDate(2027, 3, 1), QDate(2027, 3, 31));
        neu.suchKnopf()->click();
        const bool hinweis = warte([&] { return neu.wettbewerbsliste()->topLevelItemCount() == 3; }) && neu.anlegeKnopf()->isEnabled()
                             && neu.wettbewerbsliste()->topLevelItem(0)->checkState(0) == Qt::Checked
                             && neu.meldung()->text().contains(QStringLiteral("Aus der ESV"));
        // „Anlegen und öffnen“ fragt nach; Vorgabe ist Abbrechen, erst die Bestätigung lädt.
        int rueckfragen = 0;
        const auto antworteAuf = [&rueckfragen](QPushButton *ausloeser, const QString &verb) { // leer: Vorgabe
            QTimer::singleShot(0, ausloeser, [&rueckfragen, verb] {
                auto *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!b)
                    return;
                ++rueckfragen;
                QAbstractButton *knopf = b->defaultButton();
                for (QAbstractButton *k : b->buttons())
                    if (!verb.isEmpty() && k->text().remove(QLatin1Char('&')) == verb)
                        knopf = k;
                knopf->click();
            });
            ausloeser->click();
        };
        antworteAuf(neu.anlegeKnopf(), {});
        const bool abgebrochen = rueckfragen == 1 && neu.anlegeKnopf()->isEnabled() && neu.result() != QDialog::Accepted;
        antworteAuf(neu.anlegeKnopf(), WdsfVeranstaltungDialog::tr("Trotzdem herunterladen"));
        const bool trotzdem = rueckfragen == 2 && warte([&] { return neu.result() == QDialog::Accepted; })
                              && neu.veranstaltung().turniere.size() == 2 && neu.bericht().meldungen == 4
                              && !neu.veranstaltung().turniere[0].ausEsv;
        pruefe(hinweis && abgebrochen && trotzdem,
               QStringLiteral("WDSF in Deutschland: Anlegen erst nach Rückfrage, Abbrechen lädt nichts (%1%2%3)").arg(hinweis).arg(abgebrochen).arg(trotzdem));
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Turnier t;
        t.id = 4;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.startgruppe = "Youth";
        t.turnierart = "Latein";
        t.datum = "2027-03-14";
        t.wdsfNummer = "1001";
        v.turniere.push_back(t);
        bool einzeln[2] = {}, alle[2] = {}, gefragt = false;
        for (const int ausEsv : {0, 1}) {
            v.turniere[0].ausEsv = ausEsv;
            WdsfTurnierDialog d(QStringLiteral("nur-im-speicher"), v, 4);
            d.setzeBasis(basis);
            d.client().setzeAbstaende(0, 0, 0, 0, 5000);
            d.nummernfeld()->setText(QStringLiteral("1001"));
            d.abrufKnopf()->click();
            einzeln[ausEsv] = warte([&] { return d.uebernehmKnopf()->isEnabled() || d.meldung()->text().contains(QStringLiteral("Aus der ESV")); })
                              && d.uebernehmKnopf()->isEnabled();
            WdsfAktualisierenDialog a(QStringLiteral("nur-im-speicher"), v);
            a.setzeBasis(basis);
            a.client().setzeAbstaende(0, 0, 0, 0, 5000);
            alle[ausEsv] = warte([&] { return !a.vorschau()->toPlainText().isEmpty(); }) && a.uebernehmKnopf()->isEnabled();
            rueckfragen = 0;
            if (ausEsv) { // ohne Rückfrage
                a.uebernehmKnopf()->click();
                alle[1] = alle[1] && a.result() == QDialog::Accepted && !a.auswahl().ohneEsv;
                continue;
            }
            antworteAuf(a.uebernehmKnopf(), {});
            gefragt = rueckfragen == 1 && a.result() != QDialog::Accepted && !a.auswahl().ohneEsv;
            antworteAuf(a.uebernehmKnopf(), WdsfAktualisierenDialog::tr("Trotzdem übernehmen"));
            gefragt = gefragt && rueckfragen == 2 && a.result() == QDialog::Accepted && a.auswahl().ohneEsv && a.posten().size() == 1;
            if (gefragt) {
                Veranstaltung ziel = v;
                WdsfImportbericht b;
                uebernimmWdsf(ziel, ziel.turniere[0], a.posten()[0].daten, a.auswahl(), b, {}, "2027-03-14T12:00:00");
                gefragt = ziel.turniere[0].meldungen.size() == 2;
            }
        }
        pruefe(!einzeln[0] && alle[0] && gefragt && einzeln[1] && alle[1],
               QStringLiteral("WDSF in Deutschland: Aktualisieren ohne ESV erst nach Rückfrage, Übernehmen ins einzelne Turnier gesperrt, nach der ESV frei (%1%2%3%4%5)")
                   .arg(einzeln[0]).arg(alle[0]).arg(gefragt).arg(einzeln[1]).arg(alle[1]));
        land = "Austria";
    }
    // Offizielle und Startliste in ein bestehendes Turnier.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Starter bekannt;
        bekannt.id = 1;
        bekannt.partner = {"Max", "Muster", {}, "10000501"};
        bekannt.partnerin = {"Erika", "Beispiel", {}, "10001501"};
        v.starter.push_back(bekannt);
        Turnier t;
        t.id = 4;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.startgruppe = "Youth";
        t.turnierart = "Latein";
        t.datum = "2027-03-14";
        v.turniere.push_back(t);
        melde(v, v.turniere[0], 1); // Startnummer 1, bei der WDSF 12

        WdsfTurnierDialog d(QStringLiteral("nur-im-speicher"), v, 4);
        d.setzeBasis(basis);
        d.client().setzeAbstaende(0, 0, 0, 0, 5000);
        const bool anfangs = !d.abrufKnopf()->isEnabled() && !d.uebernehmKnopf()->isEnabled();
        // Der einzige Latein-Youth-Wettbewerb des Tages wird vorgeschlagen.
        const bool vorschlag = warte([&] { return d.nummernfeld()->text() == QStringLiteral("1001"); }) && d.wettbewerbsliste()->count() == 2;
        d.abrufKnopf()->click();
        const bool geladen = warte([&] { return d.uebernehmKnopf()->isEnabled(); });
        const QString text = d.vorschau()->toPlainText();
        pruefe(anfangs && vorschlag && geladen && text.contains(QStringLiteral("2 Wertungsrichter neu")) && text.contains(QStringLiteral("1 neue Meldungen"))
                   && text.contains(QStringLiteral("Startnummern: 1 ")) && v.wertungsrichter.empty() && v.starter.size() == 1,
               QStringLiteral("WDSF-Übernahme: Wettbewerb vorgeschlagen, Vorschau nennt die Änderungen, Bestand noch unverändert (%1)")
                   .arg(text.simplified().left(160)));
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, v.turniere[0], d.daten(), d.auswahl(), b, [&](const QString &land) { return d.kuerzel(land); });
        const Turnier &z = v.turniere[0];
        pruefe(z.wertungsrichterIds.size() == 2 && z.rollen.chairmanId != 0 && z.meldungen.size() == 2 && v.starter.size() == 2
                   && meldungVon(z, 1)->startnummer == 12 && v.starter[0].partner.wdsfId == "10000501" && z.wdsfNummer == "1001"
                   && starterMitNummer(v, z, 14) && starterMitNummer(v, z, 14)->verein.nation == "AUT",
               QStringLiteral("WDSF-Übernahme: Wertungsgericht, Chairperson und Paare im Turnier, bekanntes Paar ergänzt"));
        // Nur Offizielle: andere Wahl verwirft die Vorschau, der Abruf fragt keine Teilnehmer ab.
        d.startlisteWahl()->setChecked(false);
        const bool verworfen = !d.uebernehmKnopf()->isEnabled() && d.vorschau()->toPlainText().isEmpty();
        d.abrufKnopf()->click();
        const bool nurOffizielle = warte([&] { return d.uebernehmKnopf()->isEnabled(); }) && d.daten().teilnehmer.isEmpty()
                                   && d.vorschau()->toPlainText().contains(QStringLiteral("keine Änderung"));
        d.nummernfeld()->setText(QStringLiteral("999"));
        d.abrufKnopf()->click();
        const bool falsch = warte([&] { return d.abrufKnopf()->isEnabled() && !d.meldung()->text().isEmpty(); }) && !d.uebernehmKnopf()->isEnabled();
        pruefe(verworfen && nurOffizielle && falsch && schreibend == 0,
               QStringLiteral("WDSF-Übernahme: Auswahl nur Offizielle, unbekannte Nummer wird abgewiesen, nur lesende Anfragen"));
    }
    // Weltrangliste zum Turnier: Plätze den gemeldeten Paaren zuordnen, Freilos von Hand ankreuzen, übernehmen.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Turnier t;
        t.id = 4;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.startgruppe = "Youth";
        t.turnierart = "Latein";
        v.turniere.push_back(t);
        for (int i = 0; i < 2; ++i) {
            Starter s;
            s.id = i + 1;
            s.wdsfKennung = i ? "rls-502" : "rls-501";
            s.partner = {"Herr", i ? "Probe" : "Muster", {}, {}};
            s.partnerin = {"Dame", i ? "Test" : "Beispiel", {}, {}};
            v.starter.push_back(s);
            melde(v, v.turniere[0], s.id);
        }
        WdsfRanglisteDialog d(QStringLiteral("nur-im-speicher"), v, 4);
        d.setzeBasis(basis);
        d.client().setzeAbstaende(0, 0, 0, 0, 5000);
        const bool geladen = warte([&] { return d.uebernehmKnopf()->isEnabled(); });
        const bool zeilen = d.tabelle()->rowCount() == 3 && d.vorschlag().inRangliste == 2 && d.vorschlag().zeilen.value(0).starterId == 0
                            && d.gesetzt().isEmpty(); // WDSF Open: die Tabelle nennt keine Freilose
        d.nurGemeldeteWahl()->setChecked(true);
        const bool gefiltert = geladen && d.tabelle()->isRowHidden(0) && !d.tabelle()->isRowHidden(1);
        if (geladen)
            d.tabelle()->item(1, 5)->setCheckState(Qt::Checked);
        const int geaendert = geladen ? uebernimmSternpaare(v.turniere[0], d.vorschlag(), d.gesetzt(), d.stand()) : -1;
        const Turnier &z = v.turniere[0];
        pruefe(geladen && zeilen && gefiltert && geaendert == 1 && meldungVon(z, 2)->gesetztFuerRunde == 2 && meldungVon(z, 2)->weltranglistenplatz == 4
                   && meldungVon(z, 1)->gesetztFuerRunde == 0 && meldungVon(z, 1)->weltranglistenplatz == 61 && !z.weltranglisteStand.empty()
                   && schreibend == 0,
               QStringLiteral("WDSF-Rangliste: Plätze den gemeldeten Paaren zugeordnet, Freilos angekreuzt und übernommen, nur lesende Anfragen (%1)")
                   .arg(d.uebersicht()->text().left(120)));
    }
    // Bestand herunterladen, Lizenzen ohne Internet und online prüfen, im Bestand suchen, Kennungen eintragen.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Turnier t;
        t.id = 4;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.startgruppe = "Youth";
        t.turnierart = "Latein";
        t.datum = "2027-03-14";
        v.turniere.push_back(t);
        for (int i = 0; i < 2; ++i) {
            Starter s;
            s.id = i + 1;
            // Das erste Paar bringt die MIN mit, das zweite nur die Namen.
            s.partner = {i ? "Paul" : "Max", i ? "Probe" : "Muster", {}, i ? "" : "10000501"};
            s.partnerin = {i ? "Tina" : "Erika", i ? "Test" : "Beispiel", {}, i ? "" : "10001501"};
            v.starter.push_back(s);
            melde(v, v.turniere[0], s.id);
        }
        QTemporaryDir tmp;
        const QString datei = tmp.filePath(QStringLiteral("bestand.tzb"));
        bool leerGesperrt = false, geladen = false, offline = false, suche = false, online = false, eingetragen = false, abgelaufen = false;
        QString text;
        {
            WdsfLizenzDialog d(QStringLiteral("nur-im-speicher"), v, nullptr, datei);
            d.setzeBasis(basis);
            d.client().setzeAbstaende(0, 0, 0, 0, 5000);
            leerGesperrt = d.bestand().leer() && !d.pruefKnopf()->isEnabled() && !d.eintragKnopf()->isEnabled();
            d.ladeKnopf()->click();
            geladen = warte([&] { return !d.beschaeftigt() && !d.bestand().leer(); }) && d.bestand().personen.size() == 5
                      && d.bestand().paare.size() == 2 && QFile::exists(datei) && d.bestandZeile()->text().contains(QStringLiteral("gültig bis"));
            // Nach dem Herunterladen läuft die Prüfung von selbst: Paar 1 bekommt die Kennung, Paar 2 MIN und Kennung.
            offline = d.pruefung().geprueft == 2 && d.pruefung().fehler == 0 && d.pruefung().vorschlaege == 2 && d.eintragKnopf()->isEnabled()
                      && d.tabelle()->rowCount() == 2;
            d.suchfeld()->setText(QStringLiteral("probe"));
            suche = d.treffer()->rowCount() == 2; // das Paar und die Person
            eingetragen = ergaenzeWdsfKennungen(v, d.pruefung()) == 2 && v.starter[0].wdsfKennung == "rls-501" && v.starter[1].wdsfKennung == "rls-502"
                          && v.starter[1].partner.wdsfId == "10000502" && v.starter[1].partnerin.wdsfId == "10001502";
            d.onlineWahl()->setChecked(true);
            d.pruefKnopf()->click();
            online = warte([&] { return !d.beschaeftigt(); }) && d.pruefung().geprueft == 2 && d.pruefung().fehler == 1
                     && d.pruefung().befunde.value(0).texte.join(' ').contains(QStringLiteral("Expired"));
            text = d.uebersicht()->text();
        }
        {
            // Nach sieben Tagen gilt der Bestand nicht mehr: Die Prüfung ohne Internet ist gesperrt.
            WdsfBestand alt;
            ladeWdsfBestand(alt, datei);
            alt.stand = QDateTime::currentDateTime().addDays(-8);
            speichereWdsfBestand(alt, datei);
            WdsfLizenzDialog d(QString(), v, nullptr, datei);
            abgelaufen = !d.bestand().leer() && d.bestand().abgelaufen() && !d.pruefKnopf()->isEnabled()
                         && d.bestandZeile()->text().contains(QStringLiteral("abgelaufen")) && d.tabelle()->rowCount() == 0;
        }
        pruefe(leerGesperrt && geladen && offline && suche && eingetragen && online && abgelaufen && schreibend == 0,
               QStringLiteral("WDSF-Bestand: heruntergeladen und abgelegt, Lizenzen ohne Internet und online geprüft, Suche, MIN und Kennungen "
                              "eingetragen, nach sieben Tagen gesperrt, nur lesende Anfragen (%1%2%3%4%5%6%7, %8)")
                   .arg(leerGesperrt).arg(geladen).arg(offline).arg(suche).arg(eingetragen).arg(online).arg(abgelaufen).arg(text.left(60)));
    }
    // Protokoll und Musik/DJ: mehrere Personen je Turnier; der DJ braucht bei der WDSF eine Lizenz.
    {
        Veranstaltung v;
        const auto person = [&v](int id, const char *name, const char *min) {
            Funktionaer f;
            f.id = id;
            f.name = name;
            f.wdsfId = min;
            v.funktionaere.push_back(f);
        };
        person(1, "Paula Protokoll", "");
        person(2, "Dora Jockey", "904");
        person(3, "Otto Ohne", "");
        person(4, "Willi Werter", "905");
        Turnier t;
        t.id = 1;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.datum = QDate::currentDate().toString(Qt::ISODate).toStdString();
        v.turniere.push_back(t);
        Kontext k;
        k.v = &v;
        int geaendert = 0;
        k.geaendert = [&geaendert] { ++geaendert; };
        TurnierSeite seite(k);
        seite.zeige(0);
        QString warnung;
        leitungslizenzErsatz() = [&warnung](const QString &x) { warnung = x; };
        const auto waehle = [&](QPushButton *knopf, const QList<int> &zeilen, bool uebernehmen) {
            QTimer::singleShot(0, &seite, [&] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                auto *liste = d ? d->findChild<QListWidget *>() : nullptr;
                for (int i = 0; liste && i < liste->count(); ++i)
                    liste->item(i)->setCheckState(zeilen.contains(i) ? Qt::Checked : Qt::Unchecked);
                if (d)
                    d->done(uebernehmen ? QDialog::Accepted : QDialog::Rejected);
            });
            warnung.clear();
            knopf->click();
        };
        const Rollen &r = v.turniere[0].rollen;
        waehle(seite.protokollKnopf(), {3}, true);
        waehle(seite.protokollKnopf(), {0, 3}, true); // wer schon dasteht, bleibt vorn
        const bool protokoll = r.protokollIds == std::vector<int>{4, 1} && seite.protokollKnopf()->text() == QStringLiteral("Willi Werter, Paula Protokoll")
                               && warnung.isEmpty() && geaendert == 2;
        waehle(seite.musikKnopf(), {0}, false);
        const bool abgebrochen = r.musikIds.empty() && geaendert == 2;
        waehle(seite.musikKnopf(), {1, 2}, true);
        const bool musik = r.musikIds == std::vector<int>{2, 3} && seite.musikKnopf()->text() == QStringLiteral("Dora Jockey, Otto Ohne")
                           && warnung.contains(QStringLiteral("Otto Ohne")) && geaendert == 3;

        // Mit Bestand: 904 hat die Lizenz als DJ, 905 nur eine andere.
        QTemporaryDir ordner;
        const QString datei = ordner.filePath(QStringLiteral("bestand.tzb"));
        WdsfBestand b;
        b.stand = QDateTime::currentDateTime();
        for (const auto &[min, art] : {std::pair{904, "DJ"}, std::pair{905, "Adjudicator"}}) {
            WdsfPerson p;
            p.min = min;
            p.name = QStringLiteral("Person %1").arg(min);
            WdsfLizenz l;
            l.art = QString::fromLatin1(art);
            p.lizenzen << l;
            b.personen << p;
        }
        speichereWdsfBestand(b, datei);
        v.turniere[0].rollen.musikIds = {2, 4};
        warnung.clear();
        warneDjLizenz(nullptr, v, v.turniere[0], {}, datei);
        const bool lizenz = warnung.contains(QStringLiteral("905")) && !warnung.contains(QStringLiteral("904"));
        v.turniere[0].turnierform = "OT";
        v.turniere[0].zulassung = "offen";
        warnung.clear();
        warneDjLizenz(nullptr, v, v.turniere[0], {}, datei);
        const bool dtv = warnung.isEmpty();
        leitungslizenzErsatz() = {};
        pruefe(protokoll && abgebrochen && musik && lizenz && dtv,
               QStringLiteral("Turnierleitung: mehrere Personen für Protokoll und Musik/DJ, Warnung ohne DJ-Lizenz nur bei der WDSF (%1%2%3%4%5)")
                   .arg(protokoll).arg(abgebrochen).arg(musik).arg(lizenz).arg(dtv));
    }
    // Prüfrunde 2, WC-1: „WDSF“ in der Zulassung bringt Formen, Gruppen und Klassen aus dem Regelwerk der WDSF.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Kontext k;
        k.v = &v;
        k.regelwerk = findeRegelwerk(Verband::DTV, "2027");
        k.geaendert = [] {};
        Turnier t = vorlageTurnier(v, k.regelwerk);
        t.id = 1;
        t.datum = "2027-03-14";
        v.turniere.push_back(t);
        const Turnier urstand = t;
        TurnierSeite seite(k);
        QString frage;
        bool antwort = true;
        seite.setzeVerbandsfrage([&](const QString &x) { frage = x; return antwort; });
        seite.zeige(0);
        const Turnier &u = v.turniere[0];
        const auto liste = [](const QComboBox *b) {
            QStringList l;
            for (int i = 0; i < b->count(); ++i)
                l << b->itemText(i) + u'|' + b->itemData(i).toString();
            return l.join(u'\n');
        };
        const auto zulassung = [&](const QString &x) {
            seite.zulassungFeld()->setText(x);
            emit seite.zulassungFeld()->textEdited(x);
            emit seite.zulassungFeld()->editingFinished();
        };
        const auto fremd = [&] {
            return (liste(seite.turnierformWahl()) + liste(seite.startgruppenWahl()) + liste(seite.startklassenWahl())).contains(QStringLiteral("nicht im Regelwerk"));
        };
        const QString dtvFormen = liste(seite.turnierformWahl());
        zulassung(QStringLiteral("offen"));
        const bool dtv = liste(seite.turnierformWahl()) == dtvFormen && !dtvFormen.contains(QStringLiteral("WDSF")) && u.turnierform == urstand.turnierform && frage.isEmpty();
        zulassung(QStringLiteral("WDSF"));
        const QString formen = liste(seite.turnierformWahl());
        const bool wdsf = u.turnierform == "WDSF Open" && formen.contains(QStringLiteral("WDSF Open")) && formen.contains(QStringLiteral("WDSF WM"))
                          && !formen.contains(QStringLiteral("|OT")) && !fremd() && liste(seite.startgruppenWahl()).contains(QStringLiteral("Adult"))
                          && !u.taenze.empty() && frage.isEmpty(); // unbearbeitet: keine Rückfrage
        zulassung(QString());
        const bool zurueck = u.turnierform == urstand.turnierform && u.startgruppe == urstand.startgruppe && u.startklasse == urstand.startklasse
                             && u.taenze == urstand.taenze && liste(seite.turnierformWahl()) == dtvFormen;
        // Mit Meldungen: erst fragen; bei „Nein“ bleiben die Angaben, die Listen sind trotzdem die der WDSF.
        v.turniere[0].meldungen.push_back({});
        antwort = false;
        zulassung(QStringLiteral("WDSF"));
        const bool gefragt = frage.contains(QStringLiteral("WDSF umstellen")) && u.turnierform == urstand.turnierform
                             && liste(seite.turnierformWahl()).contains(QStringLiteral("WDSF WM"));
        pruefe(dtv && wdsf && zurueck && gefragt,
               QStringLiteral("Turnierdaten: Zulassung WDSF bietet die Formen, Gruppen und Klassen der WDSF an, der Weg zurück stellt alles her (%1%2%3%4)")
                   .arg(dtv).arg(wdsf).arg(zurueck).arg(gefragt));
        // Der Ablauf rechnet mit demselben Regelwerk.
        v.turniere[0].zulassung = "WDSF";
        v.turniere[0].turnierform = "WDSF Open";
        const Ablaufkontext ak = AblaufSeite::kontextFuer(v, &v.turniere[0], k.regelwerk);
        pruefe(ak.wettbewerbsart && ak.wettbewerbsart->turnierform("WDSF Open"),
               QStringLiteral("Ablauf: WDSF-Turnier wird mit dem Regelwerk der WDSF geprüft"));
    }
    // Prüfrunde 2, WC-1: Ein Tippfehler in der Zulassung wirft die gewählten Angaben nicht still weg.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Kontext k;
        k.v = &v;
        k.regelwerk = findeRegelwerk(Verband::DTV, "2027");
        k.geaendert = [] {};
        Turnier t = vorlageTurnier(v, k.regelwerk);
        t.id = 1;
        t.datum = "2027-03-14";
        v.turniere.push_back(t);
        TurnierSeite seite(k);
        QStringList fragen;
        bool antwort = true;
        seite.setzeVerbandsfrage([&](const QString &x) { fragen << x; return antwort; });
        seite.zeige(0);
        Turnier &u = v.turniere[0];
        const auto zulassung = [&](const QString &x) {
            seite.zulassungFeld()->setText(x);
            emit seite.zulassungFeld()->textEdited(x);
            emit seite.zulassungFeld()->editingFinished();
        };
        const std::vector<std::string> eigene{"Samba", "Jive"};
        const auto gewaehlt = [&] {
            return u.turnierform == "WDSF WM" && u.startgruppe == "Senior II" && u.turnierart == "Latein" && u.taenze == eigene;
        };
        zulassung(QStringLiteral("WDSF"));
        u.turnierform = "WDSF WM";
        u.startgruppe = "Senior II";
        u.turnierart = "Latein";
        u.taenze = eigene;
        const Turnier stand = u;
        QStringList stimmt;
        for (const int meldungen : {0, 20}) {
            u = stand;
            u.meldungen.resize(static_cast<std::size_t>(meldungen));
            fragen.clear();
            antwort = false; // Nein: alles bleibt
            zulassung(QStringLiteral("WSDF"));
            const bool nein = fragen.size() == 1 && fragen[0].contains(QStringLiteral("DTV umstellen")) && fragen[0].contains(QStringLiteral("Senior II"))
                              && fragen[0].contains(QStringLiteral("Samba")) && gewaehlt();
            zulassung(QStringLiteral("WDSF"));
            const bool berichtigt = fragen.size() == 1 && gewaehlt();
            antwort = true; // Ja: umgestellt, nach der Berichtigung ist der Stand wieder da (mit Meldungen fragt jedes Umstellen)
            zulassung(QStringLiteral("WSDF"));
            const bool ja = fragen.size() == 2 && u.turnierform == "OT" && u.turnierart == "Standard";
            u.titel = "Anderer Titel " + std::to_string(meldungen); // der Weg zurück überlebt Titel und Datum
            u.datum = "2027-03-15";
            seite.zeige(0);
            zulassung(QStringLiteral("WDSF"));
            const bool wieder = fragen.size() == (meldungen > 0 ? 3 : 2) && gewaehlt() && u.meldungen.size() == static_cast<std::size_t>(meldungen);
            stimmt << QStringLiteral("%1%2%3%4").arg(nein).arg(berichtigt).arg(ja).arg(wieder);
        }
        // Seit dem Umstellen auf den DTV geändert: Auch der Weg zur WDSF fragt.
        zulassung(QStringLiteral("WSDF"));
        u.turnierart = "Latein";
        fragen.clear();
        antwort = false;
        zulassung(QStringLiteral("WDSF"));
        const bool auchHin = fragen.size() == 1 && u.turnierform == "OT" && u.turnierart == "Latein";
        pruefe(stimmt == QStringList{QStringLiteral("1111"), QStringLiteral("1111")} && auchHin,
               QStringLiteral("Turnierdaten: Tippfehler in der Zulassung fragt vor dem Umstellen, die Angaben der WDSF kommen zurück (%1, %2)")
                   .arg(stimmt.join(u'/')).arg(auchHin));
    }
    // Prüfrunde 2: Mit angelegten Runden stellt die Zulassung den Verband nicht mehr wortlos um, in keiner Richtung.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Kontext k;
        k.v = &v;
        k.regelwerk = findeRegelwerk(Verband::DTV, "2027");
        k.geaendert = [] {};
        QStringList falsch;
        for (const QString art : {QStringLiteral("Runde"), QStringLiteral("ESV"), QStringLiteral("Kombination")})
            for (const char *form : {"OT", "WDSF Open", "WDSF ohne Form"}) {
                const bool wdsf = QLatin1String(form) != QLatin1String("OT");
                v.turniere.clear();
                Turnier t = vorlageTurnier(v, k.regelwerk);
                t.id = 1;
                t.turnierform = QLatin1String(form) == QLatin1String("WDSF Open") ? "WDSF Open" : "OT";
                t.zulassung = wdsf ? "WDSF" : "Hgr. S";
                v.turniere.push_back(t);
                t.id = 2;
                v.turniere.push_back(t);
                Turnier &u = v.turniere[0];
                if (art == QStringLiteral("Runde"))
                    u.runden.emplace_back();
                else if (art == QStringLiteral("ESV"))
                    u.ausEsv = true;
                else
                    u.kombination.mitTurnierIds = {2};
                TurnierSeite seite(k);
                QStringList fragen, hinweise;
                seite.setzeVerbandsfrage([&](const QString &x) { fragen << x; return true; });
                seite.setzeVerbandshinweis([&](const QString &x) { hinweise << x; });
                seite.zeige(0);
                const auto tippe = [&](const QString &x) { // Zeichen für Zeichen
                    for (int i = 1; i <= x.size(); ++i) {
                        seite.zulassungFeld()->setText(x.left(i));
                        emit seite.zulassungFeld()->textEdited(x.left(i));
                    }
                    emit seite.zulassungFeld()->editingFinished();
                    emit seite.zulassungFeld()->editingFinished(); // Eingabetaste, dann Fokus weg
                };
                const auto muss = [&](bool x, const char *was) {
                    if (!x)
                        falsch << QStringLiteral("%1/%2: %3").arg(art, QLatin1String(form), QLatin1String(was));
                };
                const Verband verband = verbandDesTurniers(u);
                const std::string alt = u.zulassung, formAlt = u.turnierform;
                tippe(wdsf ? QStringLiteral("offen") : QStringLiteral("WDSF"));
                muss(u.zulassung == alt && seite.zulassungFeld()->text().toStdString() == alt, "Zulassung zurückgestellt");
                muss(verbandDesTurniers(u) == verband && u.turnierform == formAlt && meldetAnEsv(u) == (!wdsf || u.ausEsv), "Verband unverändert");
                muss(fragen.isEmpty() && hinweise.size() == 1 && hinweise[0].contains(QString::fromStdString(alt)), "Grund einmal genannt");
                tippe(wdsf ? QStringLiteral("WDSF, offen") : QStringLiteral("offen")); // derselbe Verband
                muss(u.zulassung == (wdsf ? "WDSF, offen" : "offen") && hinweise.size() == 1, "gleicher Verband bleibt erlaubt");
            }
        // Entscheidung 2027-01-01: Ergebnisse aus der ESV gehen an beide. Knöpfe für Datei und Ausfallmeldung wie bei
        // der ESV-Pflicht; „papierhaft“ (TSO D 7.2) bleibt Sache des DTV.
        QStringList knoepfe;
        for (const auto &[form, ausEsv] : {std::pair{"OT", false}, std::pair{"WDSF Open", true}, std::pair{"WDSF Open", false}}) {
            v.turniere.clear();
            Turnier t = vorlageTurnier(v, k.regelwerk);
            t.id = 1;
            t.turnierform = form;
            t.ausEsv = ausEsv;
            t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            t.ablauf.schritt = Ablaufschritt::Turnierende;
            t.ablauf.runde = 0;
            Runde endrunde; // ohne Runde stünde die Seite vor dem Turnierende
            endrunde.art = Rundenart::Endrunde;
            t.runden = {endrunde};
            v.turniere.push_back(t);
            const auto lage = [&] {
                AblaufSeite seite(k, nullptr);
                seite.zeige(0);
                bool ausfall = false;
                for (const QAction *a : seite.findChildren<QAction *>())
                    if (a->text().contains(QStringLiteral("Ausfallmeldung")))
                        ausfall = a->isVisible();
                return QStringLiteral("%1%2").arg(!seite.papierhaft()->isHidden()).arg(ausfall);
            };
            knoepfe << lage();
            lasseTurnierAusfallen(v.turniere[0], "2027-03-13T10:00:00", "");
            knoepfe << lage().right(1);
        }
        pruefe(knoepfe == QStringList{QStringLiteral("10"), QStringLiteral("1"), QStringLiteral("00"), QStringLiteral("1"), QStringLiteral("00"), QStringLiteral("0")},
               QStringLiteral("ESV: Ausfallmeldung auch bei WDSF-Turnieren aus der ESV, „papierhaft“ nur beim DTV (%1)").arg(knoepfe.join(u' ')));
        pruefe(falsch.isEmpty(), QStringLiteral("Turnierdaten: Zulassung stellt den Verband nach angelegten Runden nicht um und nennt den Grund %1").arg(falsch.join(QStringLiteral("; "))));
    }
    // Prüfrunde 2, SK-2: Ausfall in der Stichrunde. Nur wer als ausgefallen vermerkt ist, steht hinten; die übrigen rücken auf.
    for (const bool wdsf : {false, true}) {
        const Regelwerk &regeln = *findeRegelwerk(wdsf ? Verband::WDSF : Verband::DTV, "2027");
        for (const bool formation : {false, true}) {
            if (wdsf && formation)
                continue; // dort gibt es keine Stichrunde
            Veranstaltung v;
            Turnier t;
            t.id = 1;
            t.wettbewerbsart = formation ? "Formation" : "Einzel";
            t.turnierform = wdsf ? "WDSF Open" : formation ? "AT" : "OT";
            t.zulassung = wdsf ? "WDSF" : "";
            t.taenze = formation ? std::vector<std::string>{"Vortrag"} : std::vector<std::string>{"LW", "TG"};
            for (int i = 1; i <= 3; ++i) {
                Wertungsrichter w;
                w.id = i;
                v.wertungsrichter.push_back(w);
                t.wertungsrichterIds.push_back(i);
            }
            const int taenze = static_cast<int>(t.taenze.size());
            const auto neu = [&](int n) { // jeder Wertungsrichter setzt 1, 2, 3 … von oben
                Stichrunde s;
                s.zweck = wdsf ? Stichrundenzweck::Schnitt : Stichrundenzweck::PlatzEins; // WDSF Einzel: nur die Redance am Schnitt
                s.taenze = t.taenze;
                for (int i = 0; i < n; ++i)
                    s.startnummern.push_back(11 + i);
                auto d = std::make_unique<StichrundenDialog>(v, t, s, regeln);
                for (int w = 0; w < 3; ++w)
                    for (int tanz = 0; tanz < taenze; ++tanz)
                        for (int i = 0; i < n; ++i)
                            d->setzePlatz(w, tanz, i, i + 1);
                return d;
            };
            const auto ok = [](const StichrundenDialog &d) { return d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled(); };
            // „11:1 12:2-3 …“, leer = nicht gewertet
            const auto rang = [&](const Stichrunde &s) {
                const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
                QStringList l;
                for (std::size_t i = 0; a.auswertbar && i < s.startnummern.size(); ++i) {
                    const Platzbereich p = a.ergebnis.rang[i];
                    l << QString::number(s.startnummern[i]) + u':' + QString::number(p.von) + (p.bis > p.von ? u'-' + QString::number(p.bis) : QString());
                }
                return l.join(u' ');
            };
            QStringList falsch;
            const auto soll = [&](const char *was, const StichrundenDialog &d, const char *erwartet) {
                const QString ist = rang(d.stichrunde());
                if (ist != QLatin1String(erwartet) || !ok(d))
                    falsch << QStringLiteral("%1: %2 statt %3").arg(QLatin1String(was), ist, QLatin1String(erwartet));
            };
            const auto muss = [&](bool x, const char *was) {
                if (!x)
                    falsch << QLatin1String(was);
            };
            // Ein einziger Vermerk
            auto d = neu(2);
            d->setzeAusfall(0, 0);
            soll("zwei Paare, 11 tritt nicht an", *d, "11:2 12:1");
            muss(stichrundenausfallSaetze(t, d->stichrunde()).size() == 1, "nur Nr. 11 ist ausgefallen");
            if (!formation) {
                d = neu(2); // Tanz 1: 11 vor 12. Tanz 2: 12 Erste. Tanzplätze 3 : 3, je Paar drei erste und drei zweite Plätze: geteilt.
                d->setzeAusfall(0, 1);
                soll("zwei Paare, 11 bricht im zweiten Tanz ab", *d, "11:1-2 12:1-2");
                muss(d->stichrunde().wertungen[0][0] == std::vector<int>{1, 1, 1} && d->stichrunde().wertungen[1][1] == std::vector<int>{1, 1, 1}
                         && stichrundenausfallSaetze(t, d->stichrunde()).front().find("Nr. 11 hat die Stichrunde abgebrochen") == 0,
                     "Abbruch ab dem zweiten Tanz");
            }
            d = neu(3);
            d->setzeAusfall(1, 0);
            soll("drei Paare, 12 tritt nicht an", *d, "11:1 12:3 13:2");
            d->setzePlatz(0, 0, 2, 1); // Tippfehler neben dem Ausfall
            muss(!ok(*d), "ein falscher Zettel sperrt auch neben einem Ausfall");
            d->setzePlatz(0, 0, 1, 1);
            muss(d->stichrunde().wertungen[0][1][0] == 3, "der Platz des ausgefallenen Paares steht fest");
            d = neu(4);
            d->setzeAusfall(2, 0);
            soll("vier Paare, 13 tritt nicht an", *d, "11:1 12:2 13:4 14:3");
            // Falsches Paar zuerst: vor oder nach dem richtigen zurückgenommen
            d = neu(3);
            d->setzeAusfall(0, 0);
            d->nimmAusfallZurueck(0);
            soll("zurückgenommen", *d, "11:1 12:2 13:3");
            d->setzeAusfall(1, 0);
            soll("falsches Paar zurückgenommen, dann das richtige", *d, "11:1 12:3 13:2");
            d = neu(3);
            d->setzeAusfall(0, 0);
            d->setzeAusfall(1, 0);
            soll("zwei Ausfälle", *d, "11:2-3 12:2-3 13:1");
            muss(d->stichrunde().erfassteZettel.size() == 3, "Zettel gelten als erfasst");
            d->nimmAusfallZurueck(0);
            soll("das falsche danach zurückgenommen", *d, "11:1 12:3 13:2");
            // Speichern, laden, wieder öffnen: Der eine Ausfall ist noch da und lässt sich zurücknehmen.
            {
                Veranstaltung x = v;
                x.turniere.push_back(t);
                x.turniere[0].stichrunden.push_back(d->stichrunde());
                Veranstaltung geladen;
                QString fehler;
                muss(ausJson(nachJson(x), geladen, &fehler) && geladen.turniere.size() == 1 && geladen.turniere[0].stichrunden.size() == 1, "gespeichert und geladen");
                StichrundenDialog e(v, t, geladen.turniere[0].stichrunden.at(0), regeln);
                soll("wieder geöffnet", e, "11:1 12:3 13:2");
                emit e.ausfallKnopf()->menu()->aboutToShow();
                muss(std::ranges::any_of(e.ausfallKnopf()->menu()->actions(), [](const QAction *a) { return a->text().contains(QStringLiteral("Nr. 12: Ausfall zurücknehmen")); }),
                     "Ausfall nach dem Öffnen zurücknehmbar");
                muss(e.zettel()->item(1, 0)->text() == QStringLiteral("3 (A)"), "die Marke überspringt das ausgefallene Paar");
                e.nimmAusfallZurueck(1); // Platz von Nr. 12 unter den anderen unbekannt: neu eingeben
                muss(!ok(e) && e.stichrunde().ausfaelle.empty() && e.stichrunde().wertungen[0] == std::vector<std::vector<int>>(3, {0, 0, 0}), "neu einzugeben");
                for (int w = 0; w < 3; ++w)
                    for (int tanz = 0; tanz < taenze; ++tanz)
                        for (int i = 0; i < 3; ++i)
                            e.setzePlatz(w, tanz, i, 3 - i);
                soll("neu eingegeben", e, "11:3 12:2 13:1");
                e.setzeAusfall(2, 0);
                soll("und der nächste Ausfall", e, "11:2 12:1 13:3");
            }
            // Gleiche letzte Plätze ohne Vermerk bleiben ein Fehler.
            d = neu(3);
            for (int w = 0; w < 3; ++w)
                for (int tanz = 0; tanz < taenze; ++tanz)
                    d->setzePlatz(w, tanz, 1, 3);
            muss(!ok(*d), "gleiche Plätze ohne Vermerk");
            pruefe(falsch.isEmpty(), QStringLiteral("Stichrunde (%1): Ausfall trifft nur das vermerkte Paar, die übrigen rücken auf %2")
                                         .arg(wdsf ? QStringLiteral("WDSF Einzel") : formation ? QStringLiteral("DTV Formation") : QStringLiteral("DTV Einzel"),
                                              falsch.join(QStringLiteral("; "))));
        }
    }
    // Stammdaten: Lizenzen der WDSF beim Eintragen der MIN und für die ganze Liste
    {
        const WdsfPrueferErsatz vorher = wdsfPrueferErsatz();
        QTemporaryDir ordner;
        const QString bestandDatei = ordner.filePath(QStringLiteral("bestand.tzb"));
        wdsfPrueferErsatz() = {basis, bestandDatei};
        setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
        const auto setzeToken = [](const QString &token) {
            WdsfZugangSeite d;
            d.setzeEingabe(token);
            d.speichere();
        };
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Turnier t;
        t.id = 4;
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.datum = "2027-03-14";
        v.turniere.push_back(t);
        int geaendert = 0;
        Kontext k;
        k.v = &v;
        k.geaendert = [&] { ++geaendert; };
        WertungsrichterSeite seite(k);
        seite.zeige(-1);
        const auto zelle = [&](int z, int s) { return seite.tabelle()->item(z, s); };
        const auto ruhe = [&](const WdsfLizenzspalte *w) { return warte([&] { return !w->laeuft(); }); };

        // Ohne Token und ohne Bestand geschieht nichts
        personenAnfragen = 0;
        seite.fuegeHinzu();
        zelle(0, 8)->setText(QStringLiteral("10090001"));
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        const bool still = personenAnfragen == 0 && !seite.wdsf()->laeuft() && seite.wdsf()->meldung()->isHidden() && v.wertungsrichter[0].wdsfId == "10090001";
        seite.wdsf()->knopf()->click();
        pruefe(still && personenAnfragen == 0 && seite.wdsf()->meldung()->text().contains(QStringLiteral("API-Token")) && seite.wdsf()->knopf()->isEnabled(),
               QStringLiteral("WDSF-Lizenzen: ohne Token beim Eintragen keine Anfrage und keine Meldung, der Knopf nennt das fehlende Token"));

        // MIN eintragen: Lizenzen zeigen, leere Angaben ergänzen, eigene behalten
        setzeToken(QStringLiteral("nur-im-speicher"));
        seite.fuegeHinzu();
        zelle(1, 8)->setText(QStringLiteral(" 10090001 "));
        ruhe(seite.wdsf());
        const Wertungsrichter &w = v.wertungsrichter[1];
        const bool gezeigt = personenAnfragen == 1 && w.wdsfId == "10090001" && w.name == "Anna Ahorn" && w.verein.nation == "ITA"
                             && zelle(1, 1)->text() == QStringLiteral("Anna Ahorn") && zelle(1, 10)->text() == QStringLiteral("Adjudicator (General)") // die abgelaufene Athletenlizenz zählt hier nicht
                             && !zelle(1, 10)->toolTip().contains(QStringLiteral("Athlete")) && !seite.wdsf()->meldung()->text().contains(QStringLiteral("Athlete"))
                             && zelle(1, 10)->toolTip().contains(QStringLiteral("30.06.2027"))
                             && zelle(1, 10)->foreground().style() == Qt::NoBrush && seite.wdsf()->meldung()->text().contains(QStringLiteral("Adjudicator"));
        zelle(1, 1)->setText(QStringLiteral("Berta Birke"));
        zelle(1, 8)->setText(QStringLiteral("10090404"));
        ruhe(seite.wdsf());
        const bool unbekannt = zelle(1, 10)->text() == QStringLiteral("der WDSF unbekannt") && zelle(1, 10)->foreground().style() != Qt::NoBrush
                               && v.wertungsrichter[1].wdsfLizenzen.unbekannt;
        zelle(1, 8)->setText(QStringLiteral("10090001"));
        ruhe(seite.wdsf());
        const bool fremd = v.wertungsrichter[1].name == "Berta Birke" && seite.wdsf()->meldung()->text().contains(QStringLiteral("eingetragen ist „Berta Birke“"));
        const int n = personenAnfragen;
        zelle(1, 8)->setText(QString());
        zelle(1, 2)->setText(QStringLiteral("Verein"));
        ruhe(seite.wdsf());
        pruefe(gezeigt && unbekannt && fremd && personenAnfragen == n && zelle(1, 10)->text().isEmpty() && v.wertungsrichter[1].wdsfLizenzen == WdsfLizenzstand{},
               QStringLiteral("WDSF-Lizenzen: MIN eingetragen, Lizenzen gezeigt, unbekannte MIN und fremder Name fallen auf, ohne MIN verfällt der Stand (%1%2%3)")
                   .arg(gezeigt).arg(unbekannt).arg(fremd));

        // Ganze Liste wie nach einem Abruf aus der WDSF; Speichern, Öffnen ohne neue Anfrage
        const char *min[] = {"10090001", "10000501", "10090404", "", "10090002"};
        for (int i = 0; i < 5; ++i) {
            Funktionaer f;
            f.id = i + 1;
            f.funktion = "Scrutiny";
            f.name = i == 0 ? "Anna Ahorn" : i == 4 ? "Alt Richter" : "Vor Nach";
            f.wdsfId = min[i];
            v.funktionaere.push_back(f);
        }
        OffizielleSeite leitung(k);
        leitung.zeige(-1);
        const auto amt = [&](int z) { return leitung.tabelle()->item(z, 9)->text(); };
        const auto rot = [&](int z) { return leitung.tabelle()->item(z, 9)->foreground().style() != Qt::NoBrush; };
        const int davor = personenAnfragen, vorExport = exportAnfragen;
        const bool leer = amt(0).isEmpty();
        // Einzeln fragt immer online: Abgelaufenes und unbekannte MIN stehen dann da
        for (int id : {3, 5}) {
            leitung.wdsf()->pruefe(id);
            ruhe(leitung.wdsf());
        }
        const bool einzeln = personenAnfragen == davor + 2 && exportAnfragen == vorExport && amt(2).contains(QStringLiteral("unbekannt"));
        geaendert = 0;
        // Ganze Liste: einmal der Bestand, online nur wer dort eine Lizenz als Offizieller hat
        leitung.wdsf()->knopf()->click();
        ruhe(leitung.wdsf());
        const QString meldung = leitung.wdsf()->meldung()->text();
        const bool liste = leer && einzeln && personenAnfragen == davor + 3 && exportAnfragen == vorExport + 1 && meldung.contains(QStringLiteral("3 davon ohne Onlineabfrage")) && geaendert == 1 && amt(0).startsWith(QStringLiteral("Adjudicator")) && amt(1) == QStringLiteral("keine aktive Offiziellenlizenz")
                           && !rot(1) && rot(2) && amt(4).contains(QStringLiteral("Adjudicator (General) – gültig nur bis 01.11.2026")) && rot(4)
                           && amt(2).contains(QStringLiteral("unbekannt")) && amt(3).isEmpty() && meldung.contains(QStringLiteral("4 Personen")) && meldung.contains(QStringLiteral("davon 2"))
                           && leitung.wdsf()->knopf()->isEnabled();
        const QString datei = ordner.filePath(QStringLiteral("wdsf.tanzturnier"));
        QString fehler;
        Veranstaltung geladen;
        bool wieder = speichere(v, datei, &fehler) && lade(datei, geladen, &fehler);
        Kontext k2;
        k2.v = &geladen;
        k2.geaendert = [] {};
        OffizielleSeite zweite(k2);
        zweite.zeige(-1);
        zweite.wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        wieder = wieder && personenAnfragen == davor + 3 && zweite.tabelle()->item(0, 9)->text() == amt(0);
        // Die Personalplanung nimmt den gespeicherten Stand, auch ohne Bestand auf dem Rechner
        geladen.turniere[0].wertungsrichterIds.clear();
        const Lizenzquellen q = lizenzquellen(geladen);
        const Eignungsbefund abgelaufen = q.wdsf ? q.wdsf(geladen.turniere[0], Planrolle::Chairperson, 2) : Eignungsbefund{};
        const bool plan = q.wdsf && abgelaufen.stufe == Eignungsstufe::Nein && QString::fromStdString(abgelaufen.text).contains(QStringLiteral("Chairperson"));
        pruefe(liste && wieder && plan, QStringLiteral("WDSF-Lizenzen: ganze Liste abgefragt, gespeichert, nach dem Öffnen ohne neue Anfrage da, in der Personalplanung verwendet (%1%2%3)")
                                            .arg(liste).arg(wieder).arg(plan));

        // Frisch aus der WDSF angelegt: das Fenster lädt beide Seiten im Hintergrund nach
        {
            Veranstaltung frisch;
            frisch.titel = "Frisch aus der WDSF";
            frisch.datumVon = frisch.datumBis = v.datumVon;
            Wertungsrichter r;
            r.id = 1;
            r.kennung = "A";
            r.name = "Anna Ahorn";
            r.wdsfId = "10090001";
            frisch.wertungsrichter.push_back(r);
            Funktionaer o;
            o.id = 1;
            o.name = "Vor Nach";
            o.wdsfId = "10000501";
            frisch.funktionaere.push_back(o);
            Hauptfenster fenster;
            const int vorFrisch = personenAnfragen;
            fenster.setzeVeranstaltung(frisch);
            auto *wr = fenster.findChild<WertungsrichterSeite *>();
            auto *tl = fenster.findChild<OffizielleSeite *>();
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            const bool vorherStill = personenAnfragen == vorFrisch; // Öffnen allein fragt nicht
            emit fenster.auswahlSeite()->ausWdsfAngelegt();
            warte([&] { return wr && tl && !wr->wdsf()->laeuft() && !tl->wdsf()->laeuft(); });
            fenster.zeigeSeite(Seitenart::Wertungsrichter);
            fenster.zeigeSeite(Seitenart::Offizielle);
            pruefe(vorherStill && wr && tl && personenAnfragen == vorFrisch + 1 && exportAnfragen == vorExport + 1 && wr->tabelle()->item(0, 10) && tl->tabelle()->item(0, 9)
                       && wr->tabelle()->item(0, 10)->text().startsWith(QStringLiteral("Adjudicator")) && !tl->tabelle()->item(0, 9)->text().isEmpty(),
                   QStringLiteral("WDSF-Lizenzen: nach dem Anlegen aus der WDSF im Hintergrund geladen, Öffnen allein fragt nicht"));
        }

        // Beide Seiten gleichzeitig ohne Bestand: Er wird nur einmal geladen
        {
            QFile::remove(bestandDatei);
            const int n = exportAnfragen, m = personenAnfragen;
            Veranstaltung w = v;
            for (Funktionaer &f : w.funktionaere)
                f.wdsfLizenzen = {};
            w.wertungsrichter.clear();
            for (const char *x : {"10090001", "10000501", "10000502"}) {
                Wertungsrichter r;
                r.id = static_cast<int>(w.wertungsrichter.size()) + 1;
                r.wdsfId = x;
                w.wertungsrichter.push_back(r);
            }
            Kontext k3;
            k3.v = &w;
            k3.geaendert = [] {};
            WertungsrichterSeite a(k3);
            OffizielleSeite b(k3);
            a.zeige(-1);
            b.zeige(-1);
            a.wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
            b.wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
            warte([&] { return !a.wdsf()->laeuft() && !b.wdsf()->laeuft(); });
            pruefe(exportAnfragen == n + 1 && personenAnfragen == m + 2 && a.tabelle()->item(0, 10)->text().startsWith(QStringLiteral("Adjudicator"))
                       && a.tabelle()->item(1, 10)->text() == QStringLiteral("keine aktive Offiziellenlizenz") && b.tabelle()->item(0, 9)->text().startsWith(QStringLiteral("Adjudicator"))
                       && a.wdsf()->knopf()->isEnabled() && b.wdsf()->knopf()->isEnabled(),
                   QStringLiteral("WDSF-Lizenzen: zwei Listen gleichzeitig laden den Bestand nur einmal (%1/%2)").arg(exportAnfragen - n).arg(personenAnfragen - m));
        }

        // Falsches Token: nach der ersten Absage ist Schluss
        setzeToken(QStringLiteral("falsch"));
        const int vorFalsch = personenAnfragen;
        leitung.wdsf()->knopf()->click();
        ruhe(leitung.wdsf());
        const bool abgebrochen = personenAnfragen == vorFalsch + 1 && leitung.wdsf()->meldung()->text().contains(QStringLiteral("Token nicht an"))
                                 && amt(0).startsWith(QStringLiteral("Adjudicator")) && leitung.wdsf()->knopf()->isEnabled();

        // Ohne Token antwortet der Bestand auf dem Rechner
        setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
        WdsfBestand b;
        b.stand = QDateTime::currentDateTime();
        WdsfPerson p;
        p.min = 10000501;
        p.vorname = QStringLiteral("Vor");
        p.nachname = QStringLiteral("Nach");
        p.lizenzen << WdsfLizenz{};
        p.lizenzen[0].art = QStringLiteral("DJ");
        b.personen << p;
        speichereWdsfBestand(b, bestandDatei);
        const int vorBestand = personenAnfragen;
        leitung.wdsf()->knopf()->click();
        ruhe(leitung.wdsf());
        const bool bestand = personenAnfragen == vorBestand && amt(1) == QStringLiteral("DJ") && amt(0) == QStringLiteral("keine aktive Offiziellenlizenz");
        pruefe(abgebrochen && bestand, QStringLiteral("WDSF-Lizenzen: abgelehntes Token beendet den Abruf und lässt den Stand stehen, ohne Token antwortet der Bestand (%1%2)")
                                           .arg(abgebrochen).arg(bestand));

        // Starter: MIN der Partnerin eintragen und das Feld verlassen
        setzeToken(QStringLiteral("nur-im-speicher"));
        StarterSeite starter(k);
        starter.zeige(-1);
        starter.neuerStarter();
        const int vorStarter = personenAnfragen;
        emit starter.wdsfId(true)->editingFinished(); // nichts geändert
        starter.wdsfId(true)->setText(QStringLiteral("10090001"));
        starter.wdsfId(true)->setModified(true); // wie getippt
        emit starter.wdsfId(true)->editingFinished();
        warte([&] { return !starter.wdsfLaeuft(); });
        pruefe(personenAnfragen == vorStarter + 1 && starter.nachnamePartnerin()->text() == QStringLiteral("Ahorn") && v.starter.back().partnerin.nachname == "Ahorn"
                   && v.starter.back().partnerin.wdsfId == "10090001" && starter.wdsfMeldung()->text().contains(QStringLiteral("Adjudicator")),
               QStringLiteral("WDSF-Lizenzen: Starter mit MIN, Lizenz gezeigt und leerer Name ergänzt"));
        setzeGeheimspeicher(nullptr);
        wdsfPrueferErsatz() = vorher;
    }
    // Geöffnete Veranstaltung: alle WDSF-Turniere auf den Stand der WDSF bringen, mit Runden, wiederholbar.
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-14";
        Turnier t;
        t.id = 4;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.startgruppe = "Youth";
        t.turnierart = "Latein";
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        t.datum = "2027-03-14";
        t.turnierNummer = "1001"; // alte Datei: Nummer der WDSF noch in der Turniernummer
        v.turniere.push_back(t);
        Turnier ohne = t; // ohne Nummer der WDSF: bleibt außen vor
        ohne.id = 5;
        ohne.turnierNummer.clear();
        v.turniere.push_back(ohne);
        const bool nurEins = WdsfAktualisierenDialog::wdsfTurniere(v) == std::vector<int>{0};
        int runden = 0, meldungen = 0;
        bool plaetze = false, zweiterLauf = false;
        for (int lauf = 0; lauf < 2; ++lauf) {
            WdsfAktualisierenDialog d(QStringLiteral("nur-im-speicher"), v);
            d.setzeBasis(basis);
            d.client().setzeAbstaende(0, 0, 0, 0, 5000);
            if (!warte([&] { return d.uebernehmKnopf()->isEnabled(); }))
                break;
            const bool vorschau = d.vorschau()->toPlainText().contains(QStringLiteral("1 Runde"));
            // Prüfrunde 3, R3-WS-1: Was hier anders steht, ersetzt nur, wer es ausdrücklich wählt.
            pruefe(!d.abweichendeWahl()->isChecked() && !d.auswahl().auchAbweichende, QStringLiteral("WDSF-Aktualisieren: „hier anders“ nicht vorbelegt"));
            for (const auto &p : d.posten())
                for (Turnier &ziel : v.turniere)
                    if (ziel.id == p.turnierId) {
                        WdsfImportbericht b;
                        uebernimmWdsf(v, ziel, p.daten, d.auswahl(), b, [&](const QString &land) { return d.kuerzel(land); }, "2027-03-14T12:00:00");
                        zweiterLauf = lauf == 1 && vorschau && b.rundenVerworfen == 0 && b.rundenUnveraendert == 1 && b.meldungen == 0;
                    }
            const Turnier &z = v.turniere[0];
            runden = static_cast<int>(z.runden.size());
            meldungen = static_cast<int>(z.meldungen.size());
            plaetze = runden == 1 && istPlatzierungsrunde(z.runden[0]) && z.runden[0].wertungen.size() == 5
                      && z.runden[0].wertungen[0] == std::vector<std::vector<int>>{{1, 1}, {2, 2}};
        }
        pruefe(nurEins && runden == 1 && meldungen == 2 && plaetze && zweiterLauf && v.turniere[1].runden.empty() && schreibend == 0 && geaendert.isEmpty(),
               QStringLiteral("WDSF-Aktualisieren: Startliste, Gericht und Endrunde mit Plätzen im Turnier, zweiter Abruf ohne Neues lässt die Runde stehen, nur "
                              "lesende Anfragen (Runden %1, Meldungen %2)").arg(runden).arg(meldungen));
        // Offizielle hochladen: Die WDSF führt Chairperson, A und B; C und der DJ fehlen dort, Protokoll hat keine MIN.
        {
            Veranstaltung o = v;
            Turnier &z = o.turniere[0];
            Wertungsrichter w;
            w.id = 77;
            w.kennung = "C";
            w.name = "Clara Cäsar";
            w.wdsfId = "10090077";
            o.wertungsrichter.push_back(w);
            z.wertungsrichterIds.push_back(77);
            for (const auto &[id, min] : {std::pair{78, "10090078"}, std::pair{79, ""}}) {
                Funktionaer f;
                f.id = id;
                f.name = id == 78 ? "Dora Jockey" : "Paula Protokoll";
                f.wdsfId = min;
                o.funktionaere.push_back(f);
            }
            z.rollen.musikIds = {78};
            z.rollen.protokollIds = {79};
            const auto lizenzVorher = exportErsatz().lizenz;
            const auto zurueck = qScopeGuard([&] { exportErsatz().lizenz = lizenzVorher; });
            exportErsatz().lizenz = [](const QDate &) {
                return Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), {QStringLiteral("wdsf")}, QDate(2026, 1, 1), {}}};
            };
            WdsfOffizielleHochladenDialog dialog(QStringLiteral("nur-im-speicher"), o, z.id);
            dialog.setzeBasis(basis);
            dialog.client().setzeAbstaende(0, 0, 0, 0, 5000);
            const bool geladen = warte([&] { return dialog.plan().vorhanden.size() == 3 && !dialog.laedt(); });
            const QString text = dialog.vorschau()->toPlainText();
            const bool plan = geladen && dialog.plan().schritte.size() == 2 && dialog.plan().nichtGesendet.size() == 1 && text.contains(QStringLiteral("C Clara Cäsar"))
                              && text.contains(QStringLiteral("Paula Protokoll")) && dialog.zielzeile()->text().contains(QStringLiteral("Open Latin Youth"));
            dialog.sendeKnopf()->click();
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            const bool gesperrtOhne = !dialog.sendeKnopf()->isEnabled() && gemeldet.isEmpty() && dialog.kennungen().empty();
            dialog.bestaetigung()->setChecked(true);
            dialog.sendeKnopf()->click();
            const bool gesendet = warte([&] { return !dialog.laeuft() && !dialog.laedt(); }) && dialog.ergebnis().gesendet == 2 && dialog.ergebnis().ganz()
                                  && gemeldet.size() == 2 && gemeldet.value(9100)["letter"].toString() == QLatin1String("C")
                                  && gemeldet.value(9101)["task"].toString() == QLatin1String("DJ");
            // Danach neu abgerufen: niemand fehlt mehr, ein zweiter Lauf ist gesperrt.
            const bool danach = dialog.plan().vorhanden.size() == 5 && dialog.plan().schritte.isEmpty() && !dialog.bestaetigung()->isEnabled()
                                && !dialog.client().schreibenErlaubt() && dialog.meldung()->text().startsWith(QStringLiteral("Fertig"));
            uebernimmWdsfKennungen(z, dialog.wettbewerb(), dialog.kennungen());
            const bool kennungen = z.wdsfZuordnung.offizielle.size() == 5
                                   && std::ranges::find(z.wdsfZuordnung.offizielle, 9100, &WdsfOffizielleneintrag::id)->wertungsrichterId == 77;
            pruefe(plan && gesperrtOhne && gesendet && danach && kennungen && schreibend == 0 && geaendert.isEmpty(),
                   QStringLiteral("WDSF-Offizielle: Vergleich mit der WDSF, ohne Bestätigung nichts gesendet, nur die Fehlenden gemeldet, zweiter Lauf "
                                  "gesperrt (%1%2%3%4%5)").arg(plan).arg(gesperrtOhne).arg(gesendet).arg(danach).arg(kennungen));
            WdsfTurnierDialog herunter(QStringLiteral("nur-im-speicher"), o, z.id, nullptr, true);
            pruefe(herunter.offizielleWahl()->isChecked() && !herunter.startlisteWahl()->isChecked() && !herunter.ergebnisseWahl()->isChecked(),
                   QStringLiteral("WDSF-Offizielle: „Offizielle herunterladen“ kreuzt nur die Offiziellen an"));
            gemeldet.clear();
        }
        // Hochladen: erst Vorschau, dann Bestätigung; ohne sie geht nichts hinaus.
        int gesperrt = 0;
        bool zu = false;
        {
            WdsfHochladenDialog d(QStringLiteral("nur-im-speicher"), v, 1); // Turnier ohne Nummer der WDSF
            zu = !d.plan().moeglich() && !d.bestaetigung()->isEnabled() && !d.sendeKnopf()->isEnabled();
        }
        {
            // Rückmeldung eines Anwenders (2026-12-31): Aus einer Testveranstaltung geht nichts an die WDSF.
            Veranstaltung uebung = v;
            uebung.titel = "Test: Übung";
            // Mit gültiger Lizenz: Die Sperre darf nicht an ihr hängen, und ohne Sperre soll der Test scheitern statt zu fragen.
            const auto lizenzVorher = exportErsatz().lizenz;
            const auto zurueck = qScopeGuard([&] { exportErsatz().lizenz = lizenzVorher; });
            exportErsatz().lizenz = [](const QDate &) {
                return Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), {QStringLiteral("wdsf")}, QDate(2026, 1, 1), {}}};
            };
            WdsfHochladenDialog u(QStringLiteral("nur-im-speicher"), uebung, 0);
            u.setzeBasis(basis);
            u.bestaetigung()->setChecked(true);
            u.sendeKnopf()->click();
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            warte([&] { return !u.laeuft(); });
            pruefe(!u.bestaetigung()->isEnabled() && !u.sendeKnopf()->isEnabled() && !u.laeuft() && geaendert.isEmpty() && schreibend == 0
                       && u.vorschau()->toPlainText().contains(QStringLiteral("Testveranstaltung")),
                   QStringLiteral("WDSF-Hochladen: in Testveranstaltungen gesperrt, die Vorschau nennt den Grund"));
        }
        WdsfHochladenDialog d(QStringLiteral("nur-im-speicher"), v, 0);
        d.setzeBasis(basis);
        d.client().setzeAbstaende(0, 0, 0, 0, 5000);
        const bool vorschau = d.plan().moeglich() && d.vorschau()->toPlainText().contains(QStringLiteral("12 "))
                              && d.vorschau()->toPlainText().contains(QStringLiteral("Runden F")) && d.zielzeile()->text().contains(basis.toString())
                              && d.zielzeile()->text().contains(QStringLiteral("1001"));
        gesperrt += !d.sendeKnopf()->isEnabled() && !d.client().schreibenErlaubt();
        d.sendeKnopf()->click();
        d.bestaetigung()->setChecked(true);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        gesperrt += !d.laeuft() && geaendert.isEmpty() && schreibend == 0;
        // Ohne Lizenz mit dem Modul WDSF am Turniertag geht nichts hinaus.
        const auto lizenzVorher = exportErsatz().lizenz;
        const auto wahlVorher = exportErsatz().lizenzwahl;
        const auto zurueck = qScopeGuard([&] { exportErsatz().lizenz = lizenzVorher; exportErsatz().lizenzwahl = wahlVorher; });
        QString mangel;
        QDate gefragt;
        QStringList module{QStringLiteral("dtv")};
        exportErsatz().lizenz = [&](const QDate &tag) {
            gefragt = tag;
            return Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), module, QDate(2026, 1, 1), {}}};
        };
        exportErsatz().lizenzwahl = [&](const QString &x) { mangel = x; return Lizenzwahl::Abbrechen; };
        d.sendeKnopf()->click();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        pruefe(!d.laeuft() && !d.client().schreibenErlaubt() && geaendert.isEmpty() && schreibend == 0 && gefragt == lizenztag(v, v.turniere[0])
                   && mangel.contains(QStringLiteral("Modul WDSF")) && d.meldung()->text().contains(QStringLiteral("Programmlizenz")),
               QStringLiteral("WDSF-Hochladen: ohne Programmlizenz mit dem Modul WDSF für den Turniertag geht nichts hinaus"));
        module = QStringList{QStringLiteral("wdsf")};
        d.sendeKnopf()->click();
        const bool durch = warte([&] { return !d.laeuft(); }) && d.ergebnis().gesendet == 2 && d.ergebnis().ganz();
        const bool danach = !d.client().schreibenErlaubt() && !d.sendeKnopf()->isEnabled();
        const bool inhalt = geaendert.size() == 2 && geaendert.value(501).contains("\"rank\":\"1\"") && geaendert.value(502).contains("\"rank\":\"2\"")
                            && geaendert.value(501).contains("{\"kind\":\"final\",\"adjudicator\":9001,\"rank\":1}");
        pruefe(zu && vorschau && gesperrt == 2 && durch && danach && inhalt && schreibend == 0,
               QStringLiteral("WDSF-Hochladen: Vorschau mit Zieladresse, ohne Bestätigung nichts gesendet, danach beide Paare mit Platz und "
                              "Wertungen (%1%2%3%4%5%6)").arg(zu).arg(vorschau).arg(gesperrt).arg(durch).arg(danach).arg(inhalt));
        // Prüfrunde 2, WS-1: Startnummern bei der WDSF getauscht. Nichts geht hinaus, der Dialog nennt Nummern und Weg.
        geaendert.clear();
        nummernGetauscht = true;
        WdsfHochladenDialog g(QStringLiteral("nur-im-speicher"), v, 0);
        g.setzeBasis(basis);
        g.client().setzeAbstaende(0, 0, 0, 0, 5000);
        g.bestaetigung()->setChecked(true);
        g.sendeKnopf()->click();
        const bool ruht = warte([&] { return !g.laeuft(); }) && geaendert.isEmpty() && schreibend == 0;
        const bool genannt = g.meldung()->text().contains(QStringLiteral("12, 14")) && g.vorschau()->toPlainText().contains(QStringLiteral("Startnummer 12 trägt bei der WDSF"));
        const bool satzWeg = !g.meldung()->text().contains(QStringLiteral("gefahrlos"));
        pruefe(ruht && genannt && satzWeg && !g.sendeKnopf()->isEnabled() && !g.bestaetigung()->isEnabled(),
               QStringLiteral("WDSF-Hochladen: getauschte Startnummern fallen vor dem Senden auf, ohne „gefahrlos möglich“ (%1%2%3): %4")
                   .arg(ruht).arg(genannt).arg(satzWeg).arg(g.meldung()->text()));
        nummernGetauscht = false;
        // R2-WS-3: Nach dem zweiten Lauf ohne die strittige Nummer gilt das Hochladen nicht als vollständig.
        eineNummerFremd = true;
        WdsfHochladenDialog h(QStringLiteral("nur-im-speicher"), v, 0);
        h.setzeBasis(basis);
        h.client().setzeAbstaende(0, 0, 0, 0, 5000);
        bool ok = true;
        for (int lauf = 0; lauf < 2; ++lauf) {
            h.bestaetigung()->setChecked(true);
            h.sendeKnopf()->click();
            ok = warte([&] { return !h.laeuft(); }) && ok;
        }
        pruefe(ok && h.ergebnis().gesendet == 1 && h.ergebnis().ganz() && !h.vollstaendig(),
               QStringLiteral("WDSF-Hochladen: eine strittige Startnummer bleibt offen (%1 %2 %3)").arg(ok).arg(h.ergebnis().gesendet).arg(h.vollstaendig()));
        // R4-WS-3: Der dritte Teilnehmer ist bei der WDSF noch offen; die Meldung nach dem Lauf nennt ihn.
        pruefe(h.meldung()->text().contains(QStringLiteral("Bei der WDSF noch offen")) && h.meldung()->text().contains(QStringLiteral("Fremd, Fritz")),
               QStringLiteral("WDSF-Hochladen: wer nur bei der WDSF steht, wird genannt: %1").arg(h.meldung()->text()));
        eineNummerFremd = false;
        geaendert.clear();
        // R2-WS-3: Das Hauptfenster merkt am Turnier, was hochgeladen wurde.
        {
            const WdsfPrueferErsatz vorher = wdsfPrueferErsatz();
            const auto ersatzZurueck = qScopeGuard([&] { wdsfPrueferErsatz() = vorher; });
            wdsfPrueferErsatz() = {basis, QString()}; // nie die echte WDSF
            setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>()); // nie der Schlüsselbund
            {
                WdsfZugangSeite z;
                z.setzeEingabe(QStringLiteral("nur-im-speicher"));
                z.speichere();
            }
            Hauptfenster h;
            h.setzeVeranstaltung(v);
            for (QTreeWidgetItemIterator i(h.turnierNavigation()); *i; ++i)
                if ((*i)->data(0, Qt::UserRole + 1).isValid() && (*i)->data(0, Qt::UserRole + 1).toInt() == 0) {
                    h.turnierNavigation()->setCurrentItem(*i);
                    break;
                }
            bool darin = false, gesendet = false;
            QTimer takt;
            QObject::connect(&takt, &QTimer::timeout, &takt, [&] {
                auto *x = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!x || darin)
                    return;
                darin = true;
                if (auto *d = qobject_cast<WdsfHochladenDialog *>(x)) {
                    d->bestaetigung()->setChecked(true);
                    d->sendeKnopf()->click();
                    gesendet = warte([d] { return !d->laeuft(); }) && d->vollstaendig();
                }
                x->reject();
                darin = false;
            });
            takt.start(20);
            QAction *hochladen = nullptr;
            for (QAction *m : h.menuBar()->actions())
                if (m->menu())
                    for (QAction *a : m->menu()->actions())
                        if (a->text().remove(u'&').startsWith(QStringLiteral("WDSF: Ergebnisse hochladen")))
                            hochladen = a;
            if (hochladen)
                hochladen->trigger();
            const std::string merker = h.veranstaltung().turniere[0].ablauf.wdsfHochgeladen;
            pruefe(gesendet && !merker.empty() && merker != "offen",
                   QStringLiteral("WDSF-Hochladen aus dem Hauptfenster steht am Turnier (%1 %2 %3)")
                       .arg(hochladen != nullptr).arg(gesendet).arg(QString::fromStdString(merker)));
            // R4-TQ-6: Kommt beim nächsten Lauf nicht alles an, steht am Turnier „offen“ statt des früheren Erfolgs.
            schreibfehler = true;
            gesendet = true;
            if (hochladen)
                hochladen->trigger();
            schreibfehler = false;
            const std::string danach = h.veranstaltung().turniere[0].ablauf.wdsfHochgeladen;
            pruefe(!gesendet && danach == "offen", QStringLiteral("WDSF-Hochladen mit Serverfehler steht am Turnier als offen (%1 %2)").arg(gesendet).arg(QString::fromStdString(danach)));
            geaendert.clear();
            setzeGeheimspeicher(nullptr);
        }
    }
}

} // namespace tz
