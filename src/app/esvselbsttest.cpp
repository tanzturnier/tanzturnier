// Selbsttest-Schritt ESV im Netz: Zugang eintragen und prüfen, Veranstaltung
// aus der ESV anlegen, Ergebnis senden. Gegenstelle ist ein Nachbau auf diesem
// Rechner; Kennwort und Kennschlüssel stehen nie in den Einstellungen.
#include "aufstellungsdialog.h"
#include "auswahl.h"
#include "checkin.h"
#include "esvausfaelle.h"
#include "kern/ablauf.h"
#include "kern/aufstellung.h"
#include <QListWidget>
#include "esvveranstaltung.h"
#include "esvlizenzen.h"
#include "seiten.h"
#include "stammseiten.h"
#include "esvzugang.h"
#include "hauptfenster.h"
#include "wdsfdialog.h"
#include "wdsflizenzen.h"
#include "zugangsdialog.h"
#include "exportdialoge.h"
#include "druckoptionen.h"
#include "lizenzdialog.h"

#include "http/httpserver.h"
#include "upload/zugangsdaten.h"

#include <QComboBox>
#include <QDialog>
#include <QTreeWidgetItemIterator>
#include <QTimer>
#include <QApplication>
#include "daten/speicher.h"
#include <QCheckBox>
#include <QCoreApplication>
#include <QDate>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFrame>
#include <QGroupBox>
#include <QHash>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QFile>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>

#include <functional>

namespace tz {

void esvNetzTest(const Veranstaltung &fertig, const std::function<void(bool, const QString &)> &pruefe)
{
    setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
    ersetzeEingebautenEsvToken(QString()); // auch im Paket: Der Testserver hat seinen eigenen
    QTemporaryDir bestandordner;
    setzeEsvBestandDatei(bestandordner.filePath(QStringLiteral("bestand.tze")));
    QSettings einst;
    const QVariant adresseVorher = einst.value(QStringLiteral("esvNetz/adresse"));
    einst.remove(QStringLiteral("esvNetz"));

    // Herunterladen geht ohne Programmlizenz; nur das Senden braucht eine.
    const auto alteLizenz = exportErsatz().lizenz;
    const auto alteWahl = exportErsatz().lizenzwahl;
    const auto mitLizenz = [](const QStringList &module) {
        return [module](const QDate &) {
            return Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), module, QDate(2026, 1, 1), {}}};
        };
    };
    const auto ohneLizenz = [](const QDate &) { return Lizenzpruefung{}; };
    exportErsatz().lizenz = ohneLizenz;

    HttpServer http;
    int anfragen = 0, schreibend = 0;
    QByteArray gesendet, inhaltstyp, agent;
    const QByteArray anmeldung = "Basic " + QByteArray("verein:ganz-geheim").toBase64();
    const auto erlaubt = [&](const HttpAnfrage &a) {
        ++anfragen;
        agent = a.value("User-Agent");
        return a.value("Authorization") == anmeldung && a.value("User-Agent").endsWith("; Token=nur-im-speicher");
    };
    const auto abgelehnt = [] { return HttpAntwort("application/json", "{\"code\":403,\"fehler\":\"Login inkorrekt\"}", HttpStatus::Forbidden); };
    http.route(QStringLiteral("/api/v1/veranstaltungen"), HttpMethode::Get, [&](const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        return HttpAntwort("application/json", "[{\"id\":4711,\"datumVon\":\"2027-03-13T00:00:00+01:00\",\"datumBis\":\"2027-03-13T00:00:00+01:00\","
                                               "\"ort\":\"Musterstadt\",\"titel\":\"Frühjahrsturnier\"}]");
    });
    // Lizenzträger: eine bekannte Person mit Lizenz, eine ohne; alles andere 404
    int lizenzAnfragen = 0;
    bool lehneJahrAb = false; // Lizenzträger mit Jahr: 400
    const auto jahrFalsch = [] { return HttpAntwort("application/json", "{\"code\":400,\"fehler\":\"Jahr unzulässig\"}", HttpStatus::BadRequest); };
    const auto lizenztraeger = [&](const QString &id, const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        ++lizenzAnfragen;
        if (id == QLatin1String("DE100000001"))
            return HttpAntwort("application/json", "{\"id\":\"DE100000001\",\"wdsfMin\":\"10090001\",\"titel\":\"Dr.\",\"vorname\":\"Anna\","
                                                   "\"nachname\":\"Ahorn\",\"club\":{\"id\":501,\"name\":\"TSC Erfunden\",\"ltv\":{\"id\":10,"
                                                   "\"name\":\"TBW\"}},\"staat\":\"GER\",\"lizenzen\":[\"WR-A-Std\",\"WR-A-Lat\"]}");
        if (id == QLatin1String("DE100000007"))
            return HttpAntwort("application/json", "{\"id\":\"DE100000007\",\"vorname\":\"Theo\",\"nachname\":\"Tanne\",\"club\":{\"id\":501,"
                                                   "\"name\":\"TSC Erfunden\",\"ltv\":{\"id\":10,\"name\":\"TBW\"}},\"staat\":\"GER\",\"lizenzen\":[]}");
        return HttpAntwort("application/json", "{\"code\":404,\"fehler\":\"Nicht gefunden\"}", HttpStatus::NotFound);
    };
    http.route(QStringLiteral("/api/v1/funktionaer/<arg>"), HttpMethode::Get,
               [&](const QString &id, const HttpAnfrage &a) { return lizenztraeger(id, a); });
    http.route(QStringLiteral("/api/v1/funktionaer/<arg>/<arg>"), HttpMethode::Get,
               [&](const QString &id, int, const HttpAnfrage &a) { return lehneJahrAb ? ++lizenzAnfragen, jahrFalsch() : lizenztraeger(id, a); });
    // Gesamtliste: Theo Tanne führt eine Turnierleiterlizenz, Britta Buche nicht
    int listenAnfragen = 0;
    QByteArray weitere; // zusätzliche Einträge der Gesamtliste
    const auto alle = [&](const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        ++listenAnfragen;
        return HttpAntwort("application/json", "[{\"id\":\"DE100000021\",\"vorname\":\"Tilda\",\"nachname\":\"Tann\",\"staat\":\"GER\",\"lizenzen\":[\"TL\"]},"
                                               "{\"id\":\"DE100000022\",\"vorname\":\"Bert\",\"nachname\":\"Busch\",\"staat\":\"GER\",\"lizenzen\":[\"WR-C\"]}" + weitere + "]");
    };
    http.route(QStringLiteral("/api/v1/funktionaere"), HttpMethode::Get, alle);
    http.route(QStringLiteral("/api/v1/funktionaere/<arg>"), HttpMethode::Get, [&](int, const HttpAnfrage &a) { return lehneJahrAb ? ++listenAnfragen, jahrFalsch() : alle(a); });
    http.route(QStringLiteral("/api/v1/turniere/<arg>"), HttpMethode::Get, [&](int, const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        const QByteArray person = "{\"id\":\"DE10000000%1\",\"vorname\":\"%2\",\"nachame\":\"%3\",\"club\":{\"id\":501,\"name\":\"TSC Erfunden\","
                                  "\"ltv\":{\"id\":10,\"name\":\"TBW\"}},\"staat\":\"GER\",\"lizenzen\":[\"%4\"]}";
        const auto p = [&](int n, const char *v, const char *nn, const char *l) {
            return QString::fromUtf8(person).arg(n).arg(QLatin1String(v), QLatin1String(nn), QLatin1String(l)).toUtf8();
        };
        const QByteArray turnier = "{\"id\":%1,\"datumVon\":\"2027-03-13T00:00:00+01:00\",\"startzeitPlan\":\"14:00\",\"wettbewerbsart\":\"%2\","
                                   "\"turnierform\":\"OT\",\"startgruppe\":\"Hgr\",\"startklasseLiga\":\"D\",\"turnierart\":\"%3\",\"zulassung\":[\"DTV\"],"
                                   "\"wertungsrichter\":[\"DE100000001\",\"DE100000002\",\"DE100000003\"],\"turnierleiter\":\"DE100000007\","
                                   "\"beisitzer\":\"DE100000008\",\"chairman\":null,\"flaechenID\":\"A\"}";
        const auto t = [&](int id, const char *art, const char *ta) {
            return QString::fromUtf8(turnier).arg(id).arg(QLatin1String(art), QLatin1String(ta)).toUtf8();
        };
        return HttpAntwort("application/json",
                           "{\"id\":4711,\"datumVon\":\"2027-03-13T00:00:00+01:00\",\"datumBis\":\"2027-03-13T00:00:00+01:00\","
                           "\"turnierstaette\":{\"name\":\"Stadthalle\",\"ort\":\"Musterstadt\"},\"titel\":\"Frühjahrsturnier\","
                           "\"ausrichter\":{\"id\":501,\"name\":\"TSC Erfunden\",\"ltv\":{\"id\":10,\"name\":\"TBW\"}},"
                           "\"wertungsrichter\":[" + p(1, "Anna", "Ahorn", "WR-A-Std") + "," + p(2, "Bernd", "Birke", "WR-A-Std") + ","
                               + p(3, "Clara", "Castanie", "WR-A-Std") + "],\"funktionaere\":[" + p(7, "Theo", "Tanne", "TL") + ","
                               + p(8, "Britta", "Buche", "TL") + "],\"flaechen\":[{\"id\":\"A\",\"typ\":\"Parkett\",\"laenge\":16,\"breite\":10}],"
                           "\"turniere\":[" + t(9001, "Einzel", "Std") + "," + t(9003, "FormationStdLat", "Lat") + "]}");
    });
    http.route(QStringLiteral("/api/v1/startliste/veranstaltung/<arg>"), HttpMethode::Get, [&](int, const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        const QByteArray paar = "{\"id\":%1,\"team\":null,\"personen\":[{\"id\":\"DE2000000%2\",\"vorname\":\"%3\",\"nachname\":\"%4\",\"geschlecht\":\"m\"},"
                                "{\"id\":\"DE2000001%2\",\"vorname\":\"%5\",\"nachname\":\"%6\",\"geschlecht\":\"w\"}],"
                                "\"club\":{\"id\":501,\"name\":\"TSC Erfunden\",\"ltv\":{\"id\":10,\"name\":\"TBW\"}},\"staat\":\"GER\","
                                "\"meldungen\":[{\"turnierId\":9001,\"meldung\":true,\"startsperre\":false}],"
                                "\"startbuch\":[{\"turnierart\":\"Std\",\"startgruppe\":\"Hgr\",\"startklasse\":\"D\",\"punkte\":{\"ist\":%7,\"ziel\":100}}]}";
        const auto s = [&](int id, const char *v, const char *n, const char *v2, const char *n2, int punkte) {
            return QString::fromUtf8(paar).arg(id).arg(id % 100, 2, 10, QLatin1Char('0')).arg(QLatin1String(v), QLatin1String(n), QLatin1String(v2), QLatin1String(n2)).arg(punkte).toUtf8();
        };
        return HttpAntwort("application/json", "{\"status\":2,\"nachmeldungen\":[],\"starter\":[" + s(70001, "Max", "Muster", "Erika", "Beispiel", 95)
                                                   + "," + s(70002, "Paul", "Probe", "Tina", "Test", 20) + "]}");
    });
    // Startaufstellung: je Team-ID eine Antwort, unbekannte 404; die verlangten Kürzel werden notiert
    QHash<int, std::pair<HttpStatus, QByteArray>> aufstellungen;
    QStringList aufstellungsabrufe;
    http.route(QStringLiteral("/api/v1/startaufstellung/<arg>/<arg>"), HttpMethode::Get, [&](int turnier, int team, const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        aufstellungsabrufe << QStringLiteral("%1/%2 %3 %4").arg(turnier).arg(team).arg(a.query().queryItemValue(QStringLiteral("startkarte")),
                                                                                       a.query().queryItemValue(QStringLiteral("gelesen")));
        const auto da = aufstellungen.constFind(team);
        return da == aufstellungen.constEnd()
                   ? HttpAntwort("application/json", "{\"code\":404,\"fehler\":\"Keine Startaufstellung vorhanden\"}", HttpStatus::NotFound)
                   : HttpAntwort("application/json", da->second, da->first);
    });
    bool ohneAntwortobjekt = false; // Schreibzugriffe: HTTP 200 mit einer Wartungsseite
    const auto wartungsseite = [] { return HttpAntwort("text/html", "<html><body>Wartungsarbeiten</body></html>"); };
    QList<int> ausfaelle;
    http.route(QStringLiteral("/api/v1/ausgefallen/<arg>"), HttpMethode::Post, [&](int id, const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        if (ohneAntwortobjekt)
            return wartungsseite();
        ausfaelle << id;
        if (id == 9003)
            return HttpAntwort("application/json", "{\"code\":404,\"fehler\":\"Ressource existiert nicht\"}", HttpStatus::NotFound);
        return HttpAntwort("application/json", "{\"code\":200,\"fehler\":null,\"detail\":null}");
    });
    http.route(QStringLiteral("/api/v1/ergebnis/<arg>"), HttpMethode::Post, [&](int id, const HttpAnfrage &a) {
        if (!erlaubt(a))
            return abgelehnt();
        ++schreibend;
        gesendet = a.body();
        inhaltstyp = a.value("Content-Type");
        if (ohneAntwortobjekt)
            return wartungsseite();
        if (id != 9001)
            return HttpAntwort("application/json", "{\"code\":404,\"fehler\":\"Ressource existiert nicht\"}", HttpStatus::NotFound);
        return HttpAntwort("application/json", "{\"code\":200,\"fehler\":null}");
    });
    http.oeffne(QHostAddress::LocalHost, 0);
    const QString adresse = QStringLiteral("http://localhost:%1/api/v1/").arg(http.port());

    const auto warte = [](const std::function<bool()> &fertig) {
        QElapsedTimer uhr;
        uhr.start();
        while (!fertig() && uhr.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return fertig();
    };
    const auto pruefeZugang = [&](EsvZugangSeite &d) {
        d.meldung()->clear();
        d.pruefKnopf()->click();
        warte([&] { return d.pruefKnopf()->isEnabled() && !d.meldung()->text().isEmpty(); });
        return d.meldung()->text();
    };

    // Zugang
    {
        einst.setValue(QStringLiteral("esvNetz/adresse"), kEsvTestsystemAlt);
        const bool umgestellt = esvAdresse() == kEsvTestsystem;
        einst.remove(QStringLiteral("esvNetz/adresse"));
        pruefe(umgestellt, QStringLiteral("ESV-Zugang: die alte Adresse des Testsystems wird durch die neue ersetzt"));
        EsvZugangSeite d;
        const bool vorschlag = d.adresse() == kEsvArbeitssystem && esvAdresse().isEmpty(); // nur Vorschlag, nichts gespeichert
        d.systemWahl()->setCurrentIndex(1);
        const bool test = d.adresse() == kEsvTestsystem;
        d.setzeEingabe(QStringLiteral("https://esv.example.org/api/v1"), QString(), QString(), QString());
        const bool andere = test && d.systemWahl()->currentIndex() == 2;
        d.setzeEingabe(kEsvArbeitssystem + QStringLiteral("/api/v1"), QString(), QString(), QString());
        const bool erkannt = andere && d.systemWahl()->currentIndex() == 0; // auch mit angehängtem /api/v1
        d.setzeEingabe(QString(), QString(), QString(), QString());
        const bool ohneAdresse = vorschlag && erkannt && pruefeZugang(d).contains(QStringLiteral("Adresse")) && anfragen == 0;
        d.setzeEingabe(QStringLiteral("http://esv.example.org"), QStringLiteral("verein"), QStringLiteral("ganz-geheim"), QStringLiteral("nur-im-speicher"));
        const bool offen = pruefeZugang(d).contains(QStringLiteral("https")) && anfragen == 0; // nie unverschlüsselt hinaus
        d.setzeEingabe(adresse, QStringLiteral("verein"), QString(), QString());
        const bool ohneDaten = pruefeZugang(d).contains(QStringLiteral("eintragen")) && anfragen == 0;
        d.setzeEingabe(adresse, QStringLiteral("verein"), QStringLiteral("falsch"), QStringLiteral("nur-im-speicher"));
        const QString text = pruefeZugang(d);
        const bool falsch = !text.startsWith(QStringLiteral("Verbunden")) && !text.contains(QStringLiteral("falsch")) && anfragen == 1;
        d.setzeEingabe(adresse, QStringLiteral("verein"), QStringLiteral("ganz-geheim"), QStringLiteral("nur-im-speicher"));
        const bool richtig = pruefeZugang(d).startsWith(QStringLiteral("Verbunden"));
        // User-Agent: Vorgabe mit Programmversion, eintragbar; die Vorschau zeigt den Kennschlüssel nicht
        const bool vorgabeKopf = d.kennungFeld()->text() == esvKennungVorgabe() && agent == esvKennungVorgabe().toUtf8() + "; Token=nur-im-speicher";
        d.kennungFeld()->setText(QStringLiteral("Probeprogramm/0.9"));
        const bool eigenerKopf = pruefeZugang(d).startsWith(QStringLiteral("Verbunden")) && agent == "Probeprogramm/0.9; Token=nur-im-speicher"
                                 && d.kopfVorschau()->text().contains(QStringLiteral("Probeprogramm/0.9; Token="))
                                 && !d.kopfVorschau()->text().contains(QStringLiteral("nur-im-speicher"));
        pruefe(vorgabeKopf && eigenerKopf, QStringLiteral("ESV-Zugang: User-Agent mit Vorgabe und eigener Kennung, Kennschlüssel in der Vorschau verdeckt"));
        pruefe(ohneAdresse && offen && ohneDaten && falsch && richtig,
               QStringLiteral("ESV-Zugang: ohne Adresse, mit http oder ohne Daten keine Anfrage; falsches Kennwort abgelehnt, richtiges angenommen"));
        d.speichere();
        // Aufzeichnen: Vorgabe aus, wirksam erst mit OK
        const bool vorgabeAus = !esvAufzeichnen() && !d.aufzeichnenWahl()->isChecked();
        d.aufzeichnenWahl()->setChecked(true);
        const bool erstMitOk = !esvAufzeichnen() && d.speichere() && esvAufzeichnen() && EsvZugangSeite().aufzeichnenWahl()->isChecked();
        d.aufzeichnenWahl()->setChecked(false);
        pruefe(vorgabeAus && erstMitOk && d.speichere() && !esvAufzeichnen(),
               QStringLiteral("ESV-Zugang: Antworten aufzeichnen ist aus, gilt erst mit OK und lässt sich wieder abschalten"));
    }
    einst.sync();
    bool imKlartext = false;
    for (const QString &k : einst.allKeys())
        imKlartext |= einst.value(k).toString().contains(QStringLiteral("nur-im-speicher")) || einst.value(k).toString().contains(QStringLiteral("ganz-geheim"));
    const EsvZugang z = ladeEsvZugang(false);
    pruefe(z.vollstaendig() && z.benutzer == QStringLiteral("verein") && !imKlartext && esvAdresse() == adresse
               && esvKennung() == QStringLiteral("Probeprogramm/0.9"),
           QStringLiteral("ESV-Zugang: gespeichert, Kennwort und Kennschlüssel nicht in den Einstellungen"));

    // Kennschlüssel beim Bau eingebaut: kein Feld, er geht dem gespeicherten vor und wird selbst nicht gespeichert
    {
        const auto gespeichertesToken = [] {
            const auto text = geheimspeicher().lies(QStringLiteral("esv-api|zugang"), false);
            return text ? QJsonDocument::fromJson(text->toUtf8())[QLatin1String("token")].toString() : QStringLiteral("?");
        };
        ersetzeEingebautenEsvToken(QStringLiteral("eingebaut-42"));
        EsvZugangSeite d;
        const bool vor = ladeEsvZugang(false).token == QStringLiteral("eingebaut-42") && gespeichertesToken() == QStringLiteral("nur-im-speicher");
        const bool feld = !d.tokenFeld()->isVisibleTo(&d) && !d.kennungFeld()->isVisibleTo(&d) && !d.kopfVorschau()->isVisibleTo(&d);
        d.setzeEingabe(adresse, QStringLiteral("verein"), QStringLiteral("ganz-geheim"), QString());
        pruefeZugang(d);
        const bool gesandt = agent == esvKennungVorgabe().toUtf8() + "; Token=eingebaut-42";
        const bool ohne = d.speichere() && gespeichertesToken().isEmpty() && ladeEsvZugang(false).vollstaendig();
        ersetzeEingebautenEsvToken(QString());
        EsvZugangSeite zurueck;
        const bool wieder = zurueck.tokenFeld()->isVisibleTo(&zurueck);
        zurueck.setzeEingabe(adresse, QStringLiteral("verein"), QStringLiteral("ganz-geheim"), QStringLiteral("nur-im-speicher"));
        zurueck.kennungFeld()->setText(QStringLiteral("Probeprogramm/0.9"));
        pruefe(vor && feld && gesandt && ohne && wieder && zurueck.speichere(),
               QStringLiteral("ESV-Zugang: eingebauter Kennschlüssel ohne Feld, wird gesendet, aber nicht gespeichert"));
    }

    // Veranstaltung aus der ESV
    {
        EsvVeranstaltungDialog d;
        const bool anfangs = !d.anlegeKnopf()->isEnabled() && d.findChild<QLabel *>(QStringLiteral("programmlizenzHinweis"));
        const bool geladen = warte([&] { return d.turnierliste()->topLevelItemCount() == 2; }) && d.veranstaltungsliste()->rowCount() == 1;
        // Auch die Formation lässt sich übernehmen; hier bleibt sie abgewählt.
        const bool wahl = geladen && d.turnierliste()->topLevelItem(0)->checkState(0) == Qt::Checked
                          && d.turnierliste()->topLevelItem(1)->checkState(0) == Qt::Checked
                          && d.turnierliste()->topLevelItem(1)->text(0).startsWith(QStringLiteral("Formation"));
        if (wahl)
            d.turnierliste()->topLevelItem(1)->setCheckState(0, Qt::Unchecked);
        pruefe(anfangs && wahl && d.anlegeKnopf()->isEnabled(),
               QStringLiteral("ESV-Veranstaltung: Liste und Turniere geladen, übernehmbare Turniere sind angekreuzt"));
        d.anlegeKnopf()->click();
        const Veranstaltung &v = d.veranstaltung();
        bool inhalt = d.result() == QDialog::Accepted && v.turniere.size() == 1 && v.starter.size() == 2 && v.wertungsrichter.size() == 3
                      && v.funktionaere.size() == 2 && d.bericht().meldungen == 2;
        if (inhalt) {
            const Turnier &t = v.turniere[0];
            inhalt = t.turnierNummer == "9001" && t.startgruppe == "Hauptgruppe" && t.startklasse == "D" && t.turnierart == "Standard"
                     && t.meldungen.size() == 2 && t.wertungsrichterIds.size() == 3 && t.rollen.turnierleiterId != 0
                     && v.starter[0].partner.dtvId == "DE200000001" && v.starter[0].partnerin.nachname == "Beispiel"
                     && v.wertungsrichter[0].name == "Anna Ahorn" && v.titel == "Frühjahrsturnier" && v.datumVon == "2027-03-13"
                     // D-Klasse: die Tänze kommen aus dem Regelwerk, nicht alle fünf
                     && !t.taenze.empty() && t.taenze.size() < 5 && !d.bericht().hinweise.join(QLatin1Char(' ')).contains(QStringLiteral("Tänze"));
        }
        pruefe(inhalt && schreibend == 0, QStringLiteral("ESV-Veranstaltung: Turnier mit ESV-Nummer, Wertungsrichter, Turnierleitung und Paare übernommen, nur gelesen"));

        // Anlegen und Öffnen ist ein Balken: zwei Schritte hier, zwei beim Öffnen, dazwischen (Meldungen) unsichtbar
        {
            QTemporaryDir ordner;
            AuswahlSeite a;
            a.setzeOrdner(ordner.path(), false);
            const auto *balken = a.fortschrittsfeld()->findChild<QProgressBar *>();
            const bool ohne = !a.uebernimmVeranstaltung(v).isEmpty() && a.fortschrittsfeld()->isHidden(); // ohne beginneFortschritt() still
            a.beginneFortschritt(4);
            const bool angelegt = !a.uebernimmVeranstaltung(v).isEmpty() && !a.fortschrittsfeld()->isHidden() && balken->value() == 2;
            a.verbergeFortschritt();
            const bool pause = a.fortschrittsfeld()->isHidden();
            a.beginneFortschritt(2); // so ruft es das Öffnen auf
            a.naechsterSchritt(QStringLiteral("x"));
            a.naechsterSchritt(QStringLiteral("y"));
            const bool weiter = balken->value() == 4 && balken->maximum() == 5;
            a.beendeFortschritt();
            pruefe(ohne && angelegt && pause && weiter && a.fortschrittsfeld()->isHidden(),
                   QStringLiteral("ESV-Veranstaltung: Fortschritt beim Anlegen und Öffnen läuft durch, bei Meldungen verdeckt er nichts"));
        }

        // Lizenzträger: mit der Startliste geladen, Suche nur per DE-Nummer, Warnung ohne Turnierleiterlizenz
        {
            const int vorher = lizenzAnfragen;
            EsvLizenzsucheDialog s(2027);
            const auto suche = [&](const char *text) {
                s.nummer()->setText(QString::fromUtf8(text));
                s.sucheKnopf()->click();
                warte([&] { return s.sucheKnopf()->isEnabled(); });
                return s.ergebnis()->text();
            };
            const bool perNummer = suche("DE 100000021").contains(QStringLiteral("Tilda Tann")) && suche("de100000022").contains(QStringLiteral("WR-C"))
                                   && lizenzAnfragen == vorher; // aus dem Bestand, ohne Abfrage
            const bool keinName = !suche("Tann").contains(QStringLiteral("DE1000000")) && !suche("DE10000002").contains(QStringLiteral("Tilda"));
            QFile roh(esvBestandDatei());
            const bool geheim = roh.open(QIODevice::ReadOnly) && !roh.readAll().contains("Tann");
            pruefe(perNummer && keinName && geheim, QStringLiteral("ESV-Lizenzträger: verschlüsselt abgelegt, nur mit vollständiger DE-Nummer zu finden"));
            lizenzAnfragen = 0;

            Veranstaltung w;
            const auto person = [&](int id, const char *name, const char *nr) {
                Funktionaer f;
                f.id = id;
                f.name = name;
                f.verbandsId = nr;
                w.funktionaere.push_back(f);
            };
            person(1, "Tilda Tann", "DE100000021");
            person(2, "Bert Busch", "DE100000022");
            person(3, "Ute Unbekannt", "DE199999999");
            person(4, "Otto Ohne", "");
            Turnier t;
            t.id = 1;
            t.ausEsv = true;
            t.datum = "2027-03-13"; // Lizenzjahr der geladenen Veranstaltung
            QStringList warnungen;
            leitungslizenzErsatz() = [&](const QString &x) { warnungen << x; };
            const auto waehle = [&](Rollen r) {
                const Rollen alt = std::exchange(t.rollen, r);
                warnungen.clear();
                warneLeitungslizenz(nullptr, w, t, alt);
                return warnungen.join(QLatin1Char('\n'));
            };
            Rollen r;
            r.turnierleiterId = 1;
            const bool gut = waehle(r).isEmpty();
            r.beisitzerIds = {2};
            const bool ohneTl = waehle(r).contains(QStringLiteral("Bert Busch")) && waehle(r).isEmpty(); // unverändert: keine zweite Warnung
            r.chairmanId = 3;
            const bool unbekannt = waehle(r).contains(QStringLiteral("nicht zu finden"));
            r.turnierleiterId = 4;
            const bool ohneId = waehle(r).contains(QStringLiteral("keine DTV-ID"));
            t.wettbewerbsart = "Solo";
            r.turnierleiterId = 1;
            const bool jmc = waehle(r).contains(QStringLiteral("TL-JMC"));
            leitungslizenzErsatz() = {};
            pruefe(gut && ohneTl && unbekannt && ohneId && jmc,
                   QStringLiteral("ESV-Lizenzen: Warnung bei Turnierleiter, Beisitzer und Chairperson ohne gültige Turnierleiterlizenz"));
        }

        // Aufstellung einer Formation: Prüfung und Änderung im Dialog
        {
            Veranstaltung w;
            Turnier t;
            t.id = 1;
            t.wettbewerbsart = "Formation";
            w.turniere.push_back(t);
            Starter s;
            s.id = 1;
            s.art = StarterArt::Team;
            s.teamname = "Team Erfunden";
            s.aufstellung = {{{"Max", "Muster", "DE200000001", ""}, "m", "GER", true}, {{"Erika", "Äpfel", "DE200000002", ""}, "w", "GER", false}};
            s.aufstellungMin = 1;
            w.starter.push_back(s);
            melde(w, w.turniere[0], 1);
            AufstellungsDialog d(w, 1, 0);
            const bool vorher = d.aktive()->rowCount() == 2 && d.aktive()->item(0, 0)->text().startsWith(QStringLiteral("Äpfel, Erika / GER (w)"))
                                && d.teams()->item(0)->text().startsWith(QStringLiteral("⚠")) && d.befund()->text().contains(QStringLiteral("Damen"));
            d.aktive()->item(0, 0)->setCheckState(Qt::Checked);
            pruefe(vorher && !d.teams()->item(0)->text().startsWith(QStringLiteral("⚠")) && d.geaendert().size() == 1 && d.geaendert()[0].aktive.size() == 2,
                   QStringLiteral("Aufstellung: Aktive in der Form des Formblatts, Grenzen geprüft, Änderung übernommen"));
            // Ohne ESV von Hand: eintragen, ankreuzen, berichtigen
            w.starter[0].aufstellung.clear();
            AufstellungsDialog h(w, 1, 0);
            const Aktiver neu{{"Nele", "Neu", "", ""}, "w", "GER", false};
            Aktiver besser = neu;
            besser.person.nachname = "Neumann";
            const bool angelegt = h.aktive()->rowCount() == 0 && h.aendere({}, neu).isEmpty() && !h.aendere({}, neu).isEmpty() && h.aktive()->rowCount() == 1;
            h.kreuzeAlleAn();
            const bool geaendert = h.aendere("Neu, Nele", besser).isEmpty() && h.aktive()->item(0, 0)->checkState() == Qt::Checked;
            pruefe(angelegt && geaendert && h.stammaenderungen().size() == 2 && h.geaendert().size() == 1
                       && h.geaendert()[0].aktive == std::vector<std::string>{"Neumann, Nele"},
                   QStringLiteral("Aufstellung: Aktive von Hand eintragen, ankreuzen und berichtigen"));
            // Frühere Runde berichtigen; die laufende behält ihren Stand
            w.starter[0].aufstellung = {{{"Max", "Muster", "", "1"}, "m", "GER", true, true}, {{"Erika", "Muster", "", "2"}, "w", "GER", true, true}};
            w.turniere[0].runden.resize(2);
            for (Runde &r : w.turniere[0].runden)
                r.startnummern = {w.turniere[0].meldungen[0].startnummer};
            AufstellungsDialog b(w, 1, 1);
            b.rundenwahl()->setCurrentIndex(0);
            b.aktive()->item(0, 0)->setCheckState(Qt::Unchecked);
            const bool erste = b.aktive()->item(0, 0)->checkState() == Qt::Unchecked;
            b.rundenwahl()->setCurrentIndex(1);
            pruefe(erste && b.aktive()->item(0, 0)->checkState() == Qt::Checked && b.geaendert().size() == 1 && b.geaendert()[0].runde == 0
                       && b.geaendert()[0].aktive.size() == 1,
                   QStringLiteral("Aufstellung: frühere Runde berichtigen, die Runde danach bleibt"));
            // Ersatz: in der ersten Runde melden, in der zweiten nur diese einwechseln
            w.starter[0].aufstellung.clear();
            for (int i = 1; i <= 4; ++i)
                w.starter[0].aufstellung.push_back({{"Vorname", "Name" + std::to_string(i), "", std::to_string(i)}, "w", "GER", i == 1, true});
            AufstellungsDialog m(w, 1, 0);
            const auto zelle = [](AufstellungsDialog &x, int zeile, int spalte) { return x.aktive()->item(zeile, spalte); };
            zelle(m, 1, AufstellungsDialog::Tanzt)->setCheckState(Qt::Checked);
            zelle(m, 1, AufstellungsDialog::Ersatz)->setCheckState(Qt::Checked); // Ersatz statt Tanzt
            zelle(m, 2, AufstellungsDialog::Ersatz)->setCheckState(Qt::Checked);
            zelle(m, 2, AufstellungsDialog::Tanzt)->setCheckState(Qt::Checked); // und umgekehrt
            const auto ersatz = m.ersatzmeldungen();
            const bool gemeldet = ersatz.size() == 1 && ersatz[0].aktive == std::vector<std::string>{"2"} && m.geaendert().size() == 1
                                  && m.geaendert()[0].aktive == std::vector<std::string>{"1", "3"} && m.befund()->text().contains(QStringLiteral("2 Aktive"));
            berichtigeStartende(w, w.turniere[0], 0, 1, m.geaendert()[0].aktive);
            meldeErsatz(w.turniere[0], w.starter[0], ersatz[0].aktive);
            AufstellungsDialog f(w, 1, 1);
            const auto frei = [&](int zeile) { return zelle(f, zeile, AufstellungsDialog::Tanzt)->flags().testFlag(Qt::ItemIsEnabled); };
            const bool gesperrt = frei(0) && frei(1) && frei(2) && !frei(3)
                                  && !zelle(f, 1, AufstellungsDialog::Ersatz)->flags().testFlag(Qt::ItemIsUserCheckable);
            f.kreuzeAlleAn();
            pruefe(gemeldet && gesperrt && zelle(f, 1, AufstellungsDialog::Tanzt)->checkState() == Qt::Unchecked
                       && zelle(f, 3, AufstellungsDialog::Tanzt)->checkState() == Qt::Unchecked,
                   QStringLiteral("Aufstellung: Ersatz in der ersten Runde melden, danach nur diese Personen einsetzbar"));
        }

        // Nachmelder im Check-in: Startbuch aus der Starterliste der ESV, erst mit dem Speichern
        {
            Veranstaltung w;
            Turnier t;
            t.id = 1;
            t.startgruppe = "Hauptgruppe";
            t.startklasse = "D";
            t.turnierart = "Standard";
            t.zulassung = "DTV";
            t.datum = "2027-03-13";
            t.ausEsv = t.esvNachmeldung = true;
            w.turniere.push_back(t);
            Starter s;
            s.id = 1;
            s.partner = {"Nils", "Neu", "DE200000092"};
            s.partnerin = {"Nora", "Neu", "DE200000091"};
            w.starter.push_back(s);
            melde(w, w.turniere[0], 1).status = Meldestatus::Nachgemeldet;
            EsvStarter es;
            es.id = 70099;
            es.personen = {EsvPerson{QStringLiteral("DE200000092"), {}, QStringLiteral("Nils"), QStringLiteral("Neu"), QStringLiteral("m"), {}, {}, false},
                           EsvPerson{QStringLiteral("DE200000091"), {}, QStringLiteral("Nora"), QStringLiteral("Neu"), QStringLiteral("w"), {}, {}, false}};
            EsvStartbuch sb;
            sb.turnierart = QStringLiteral("Std");
            sb.startklasse = QStringLiteral("C");
            es.startbuch = {sb};
            EsvVeranstaltungsdaten daten;
            daten.nachmelder.insert(QStringLiteral("Einzel"), {es});
            merkeEsvBestand(daten);
            PaarCheckinDialog d(w, {}, 1);
            const bool angeboten = !d.esvAbgleichKnopf()->isHidden();
            d.esvAbgleichKnopf()->click();
            const bool erstEntwurf = w.starter[0].startbuch.empty();
            const bool gespeichert = d.speichere();
            const bool da = w.starter[0].startbuch.size() == 1 && w.starter[0].startbuch[0].startklasse == "C" && w.starter[0].paarId == "70099";
            w.turniere[0].esvNachmeldung = false; // ohne Erlaubnis kein Abgleich
            PaarCheckinDialog ohne(w, {}, 1);
            pruefe(angeboten && erstEntwurf && gespeichert && da && ohne.esvAbgleichKnopf()->isHidden(),
                   QStringLiteral("ESV-Nachmelder: Startbuch im Check-in mit der Starterliste abgeglichen, nur bei erlaubter Nachmeldung"));
        }

        // Dieselbe Startliste noch einmal: Vorschau, dann übernehmen; Abmeldung im Programm bleibt.
        if (inhalt) {
            Veranstaltung w = v;
            w.esv.status = 1;
            w.turniere[0].meldungen[0].status = Meldestatus::Abgemeldet;
            w.starter[1].partner.nachname = "Falsch";
            const bool warnt = esvMeldestandFehlt(w, QDate(2027, 3, 12)) && !esvMeldestandFehlt(w, QDate(2027, 3, 11));
            EsvStartlisteDialog s(w);
            const bool da = warte([&] { return s.uebernehmenKnopf()->isEnabled(); }) && s.meldung()->text().contains(QStringLiteral("final"));
            const bool unberuehrt = w.starter[1].partner.nachname == "Falsch"; // bis hierhin nur Vorschau
            s.uebernehmenKnopf()->click();
            const EsvAbgleichbericht b = aktualisiereAusEsv(w, s.daten());
            pruefe(warnt && da && unberuehrt && s.result() == QDialog::Accepted && b.fehler.isEmpty() && b.aktualisiert == 2 && w.esv.status == 2
                       && w.starter[1].partner.nachname == "Probe" && w.turniere[0].meldungen[0].status == Meldestatus::Abgemeldet && schreibend == 0,
                   QStringLiteral("ESV-Startliste: erneut geladen, Stammdaten überschrieben, Abmeldung im Programm bleibt, Meldestand final"));
            // Herkunft, Meldestand, Schrittverwarnung und Aufstellung stehen in der Datei
            {
                Kontext k;
                k.v = &w;
                k.geaendert = [] {};
                StarterSeite seite(k);
                seite.zeige(-1);
                seite.liste()->setCurrentCell(0, 0);
                const bool gesperrt = seite.nachname()->isReadOnly() && !seite.artWahl()->isEnabled();
                TurnierSeite turnier(k);
                turnier.zeige(0);
                pruefe(gesperrt && turnier.turnierNummer()->isReadOnly(),
                       QStringLiteral("ESV-Stammdaten: Namen der Starter und Turniernummer sind nicht änderbar"));
            }
            Starter &x = w.starter[0];
            x.startbuch.resize(1);
            x.startbuch[0].verwarnungSchritt = true;
            x.aufstellung = {{{"Erna", "Erfunden", "DE200000098", ""}, "w", "GER", true}, {{"Udo", "Unecht", "", ""}, "m", "AUT", false}};
            x.aufstellungMin = 6;
            x.aufstellungMax = 8;
            x.aufstellungAusland = 2;
            w.turniere[0].esvNachmeldung = true;
            QTemporaryDir ordner;
            const QString datei = ordner.filePath(QStringLiteral("esv.tanzturnier"));
            QString fehler;
            Veranstaltung g;
            bool rund = speichere(w, datei, &fehler) && lade(datei, g, &fehler) && g.starter.size() == w.starter.size() && g.turniere.size() == 1;
            if (rund) {
                const Starter &y = g.starter[0];
                rund = g.esv == w.esv && y.ausEsv && y.startbuch.size() == 1 && y.startbuch[0].verwarnungSchritt && y.aufstellung.size() == 2
                       && y.aufstellung[0].person.nachname == "Erfunden" && y.aufstellung[0].person.dtvId == "DE200000098"
                       && y.aufstellung[0].geschlecht == "w" && y.aufstellung[0].startet && y.aufstellung[1].nationalitaet == "AUT"
                       && !y.aufstellung[1].startet && y.aufstellungMin == 6 && y.aufstellungMax == 8 && y.aufstellungAusland == 2
                       && g.starter[1].aufstellung.empty() && g.starter[1].aufstellungMin == -1 && g.turniere[0].ausEsv
                       && g.turniere[0].esvNachmeldung && g.turniere[0].meldungen[0].ausEsv && g.wertungsrichter[0].ausEsv && g.funktionaere[0].ausEsv;
            }
            pruefe(rund, QStringLiteral("ESV-Herkunft: Meldestand, Kennzeichen und Aufstellung überstehen Speichern und Öffnen"));
        }
    }

    // Ergebnis senden: dieselben Bytes wie die Datei, erst nach der Rückfrage
    if (!fertig.turniere.empty()) {
        Veranstaltung v = fertig;
        v.turniere[0].turnierNummer = "9001";
        v.turniere[0].ausEsv = true;
        {
            Veranstaltung hand = v;
            hand.turniere[0].ausEsv = false;
            exportErsatz().lizenz = mitLizenz({QStringLiteral("dtv")});
            EsvDialog d(hand, 0, EsvDialog::Art::Ergebnis);
            d.setzeTrotzdem(true);
            const int vorher = schreibend;
            pruefe(!d.sende() && schreibend == vorher && d.statusText().contains(QStringLiteral("von Hand")),
                   QStringLiteral("ESV senden: ein von Hand angelegtes Turnier geht nicht hinaus"));
        }
        exportErsatz().lizenz = mitLizenz({QStringLiteral("dtv")});
        const auto alteFrage = exportErsatz().rueckfrage;
        {
            EsvDialog d(v, 0, EsvDialog::Art::Ergebnis);
            if (d.hatFehler())
                d.setzeTrotzdem(true);
            const esv::Ergebnisdatei soll = esv::erzeugeErgebnis(v, 0);
            int fragen = 0;
            QString frage;
            exportErsatz().rueckfrage = [&](const QString &, const QString &x) { ++fragen; frage = x; return false; };
            const int vorher = schreibend;
            const bool nein = !d.sende() && fragen == 1 && schreibend == vorher;
            // Prüfrunde 2026-12-31, DTV-4: Die Rückfrage behauptete, eine Korrektur sei danach nicht mehr möglich.
            pruefe(soll.endergebnis && frage.contains(QStringLiteral("vier Stunden")) && frage.contains(QStringLiteral("noch einmal hochladen"))
                       && !frage.contains(QStringLiteral("zurück")),
                   QStringLiteral("ESV senden: Rückfrage zum Endergebnis nennt die Korrekturfrist"));
            exportErsatz().rueckfrage = [&](const QString &, const QString &) { ++fragen; return true; };
            gesendet.clear();
            const bool los = d.sende() && d.sendet() && !d.sendeKnopf()->isEnabled();
            const bool durch = warte([&] { return !d.sendet(); }) && d.gesendet() && d.angenommen() && d.statusText().contains(QStringLiteral("angenommen"));
            const bool kennung = agent == "Probeprogramm/0.9; Token=nur-im-speicher"; // auch beim Senden
            const bool kopf = kennung && inhaltstyp == "application/vnd.tanzsport.esv.v1.ergebnis.l2+json";
            pruefe(nein && los && durch && gesendet == soll.daten && !gesendet.isEmpty() && kopf,
                   QStringLiteral("ESV senden: erst nach Rückfrage, Bytes der Datei unverändert, Medientyp der Fassung 2.0"));
        }
        {
            v.turniere[0].turnierNummer = "9999";
            EsvDialog d(v, 0, EsvDialog::Art::Ergebnis);
            d.setzeTrotzdem(true);
            exportErsatz().rueckfrage = [](const QString &, const QString &) { return true; };
            const bool los = d.sende();
            const bool fehler = los && warte([&] { return !d.sendet(); }) && !d.gesendet() && d.statusText().contains(QStringLiteral("Nicht angenommen"));
            v.turniere[0].turnierNummer.clear();
            EsvDialog ohne(v, 0, EsvDialog::Art::Ergebnis);
            ohne.setzeTrotzdem(true);
            const int vorher = schreibend;
            pruefe(fehler && !ohne.sende() && schreibend == vorher && ohne.statusText().contains(QStringLiteral("Turniernummer")),
                   QStringLiteral("ESV senden: Ablehnung der ESV steht im Status, ohne ESV-Turniernummer geht nichts hinaus"));
        }
        // R2-ESV-8: Das Hauptfenster merkt am Turnier, ob die ESV den zuletzt abgegebenen Stand angenommen hat.
        {
            QTemporaryDir ablage;
            const auto alteWahlDatei = exportErsatz().dateiwahl;
            exportErsatz().dateiwahl = [&](const QString &vorschlag) { return ablage.filePath(QFileInfo(vorschlag).fileName()); };
            exportErsatz().rueckfrage = [](const QString &, const QString &) { return true; };
            Veranstaltung w = v;
            w.turniere[0].turnierNummer = "9001";
            w.turniere[0].ablauf.esvErstellt = false;
            Hauptfenster h;
            h.setzeVeranstaltung(w);
            bool senden = false;
            // Ein früherer Abschnitt kann Dialoge noch abfangen; hier danach wieder wie vorgefunden.
            const auto alterAbfang = druckoptionenAbfangen();
            druckoptionenAbfangen() = [&](QDialog &x) {
                if (auto *d = qobject_cast<EsvDialog *>(&x)) {
                    if (d->hatFehler())
                        d->setzeTrotzdem(true);
                    if (senden && d->sende())
                        warte([d] { return !d->sendet(); });
                    else if (!senden)
                        d->speichere();
                }
                return false;
            };
            const auto merker = [&] { return h.veranstaltung().turniere[0].ablauf; };
            h.oeffneEsvDatei(0, false);
            const bool gespeichert = merker().esvErstellt && !merker().esvAngenommen;
            senden = true;
            h.oeffneEsvDatei(0, false);
            const bool angenommen = merker().esvAngenommen;
            senden = false;
            h.oeffneEsvDatei(0, false);
            pruefe(gespeichert && angenommen && !merker().esvAngenommen,
                   QStringLiteral("ESV: nur gespeichert, angenommen, neu gespeichert steht so am Turnier (%1 %2 %3)")
                       .arg(gespeichert).arg(angenommen).arg(merker().esvAngenommen));
            druckoptionenAbfangen() = alterAbfang;
            exportErsatz().dateiwahl = alteWahlDatei;
        }
        // ESV-1: Wer den Meldestatus von Hand ändert, dem nimmt die ESV die Abmeldung nicht mehr zurück.
        {
            Veranstaltung w = v;
            Turnier &t = w.turniere[0];
            t.runden.clear();
            t.ablauf = {};
            t.meldungen[0].status = Meldestatus::Abgemeldet;
            t.meldungen[0].abmeldungAusEsv = true;
            Kontext k;
            k.v = &w;
            k.geaendert = [] {};
            StartlisteSeite seite(k);
            seite.zeige(0);
            auto *box = qobject_cast<QComboBox *>(seite.tabelle()->cellWidget(0, 5));
            if (box && box->currentIndex() == static_cast<int>(Meldestatus::Abgemeldet)) {
                box->setCurrentIndex(0);
                emit box->activated(0);
            }
            const Meldung &m = w.turniere[0].meldungen[0];
            pruefe(box && m.status == Meldestatus::Regulaer && !m.abmeldungAusEsv,
                   QStringLiteral("ESV: Handeingabe beim Meldestatus hebt die Herkunft aus der ESV auf (%1 %2)").arg(box != nullptr).arg(m.abmeldungAusEsv));
        }
        // Prüfrunde 2026-12-31, R2-ESV-1: HTTP 200 ohne Antwortobjekt ist keine Annahme; danach geht es noch einmal.
        {
            exportErsatz().rueckfrage = [](const QString &, const QString &) { return true; };
            v.turniere[0].turnierNummer = "9001";
            EsvDialog d(v, 0, EsvDialog::Art::Ergebnis);
            d.setzeTrotzdem(true);
            ohneAntwortobjekt = true;
            const bool los = d.sende() && warte([&] { return !d.sendet(); });
            const QString text = d.statusText();
            const bool offen = !d.gesendet() && !d.angenommen() && text.contains(QStringLiteral("Keine Bestätigung")) && text.contains(QStringLiteral("offen"));
            Veranstaltung w;
            Turnier t;
            t.id = 1;
            t.datum = "2027-03-13";
            t.turnierNummer = "9001";
            t.ausEsv = true;
            lasseTurnierAusfallen(t, "2027-03-13T10:00:00", "");
            w.turniere.push_back(t);
            EsvAusfallDialog a(w);
            a.sendeKnopf()->click();
            const bool ausfallOffen = warte([&] { return !a.laeuft(); }) && !a.geaendert() && a.liste()->count() == 1 && !w.turniere[0].ablauf.esvErstellt;
            ohneAntwortobjekt = false;
            a.sendeKnopf()->click();
            const bool ausfallDann = warte([&] { return !a.laeuft(); }) && w.turniere[0].ablauf.esvErstellt;
            const bool dann = d.sende() && warte([&] { return !d.sendet(); }) && d.angenommen();
            ausfaelle.clear();
            pruefe(los && offen && ausfallOffen && ausfallDann && dann,
                   QStringLiteral("ESV senden: ohne lesbare Bestätigung bleiben Ergebnis und Ausfallmeldung offen und lassen sich noch einmal senden (%1)").arg(text));
        }
        // Rückmeldung aus der Praxis, 2027-01-01: Kommt ein Turnier nur von der WDSF, gibt es keinen ESV-Upload;
        // aus der ESV geladen gehen die Ergebnisse auch mit WDSF-Angaben an die ESV.
        {
            Veranstaltung w;
            Turnier t;
            t.id = 1;
            t.datum = "2027-03-13";
            t.turnierNummer = "9001";
            t.turnierform = "WDSF Open";
            w.turniere.push_back(t);
            const auto alt = druckoptionenAbfangen();
            int dateidialoge = 0;
            druckoptionenAbfangen() = [&](QDialog &d) {
                dateidialoge += qobject_cast<EsvDialog *>(&d) != nullptr;
                return true;
            };
            QString meldung;
            QTimer schliesser;
            QObject::connect(&schliesser, &QTimer::timeout, [&] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    meldung = box->text() + box->informativeText();
                    box->accept();
                }
            });
            schliesser.start(20);
            zeigeEsvDatei(w, 0, EsvDialog::Art::Ergebnis, nullptr, {}, nullptr);
            const bool gesperrt = dateidialoge == 0 && meldung.contains(QStringLiteral("nicht aus der ESV"));
            w.turniere[0].ausEsv = true;
            zeigeEsvDatei(w, 0, EsvDialog::Art::Ergebnis, nullptr, {}, nullptr);
            druckoptionenAbfangen() = alt;
            pruefe(gesperrt && dateidialoge == 1,
                   QStringLiteral("ESV-Datei: nur für WDSF-Turniere, die aus der ESV kommen (%1 %2 %3)").arg(gesperrt).arg(dateidialoge).arg(meldung));
        }
        // Ausgefallene Turniere gesammelt melden
        {
            Veranstaltung w;
            for (int i = 1; i <= 4; ++i) {
                Turnier t;
                t.id = i;
                t.datum = i == 2 ? "2027-03-14" : "2027-03-13";
                t.turnierNummer = std::to_string(9000 + i);
                t.ausEsv = i != 4; // von Hand angelegt: nicht dabei
                lasseTurnierAusfallen(t, "2027-03-13T10:00:00", "");
                w.turniere.push_back(t);
            }
            const bool tage = ungemeldeteAusfaelle(w) == std::vector<int>{0, 1, 2} && ungemeldeteAusfaelle(w, "2027-03-14") == std::vector<int>{1};
            {
                // Rückmeldung eines Anwenders (2026-12-31): Aus einer Testveranstaltung geht nichts an die ESV.
                Veranstaltung uebung = w;
                uebung.titel = "Test: Übung";
                int fragen = 0;
                exportErsatz().rueckfrage = [&](const QString &, const QString &) { ++fragen; return true; };
                EsvAusfallDialog u(uebung);
                const bool knopf = u.sendeKnopf()->isEnabled();
                u.sendeKnopf()->click();
                uebung.titel = "Übung"; // Titel ändert sich bei offenem Dialog: Der Klick selbst prüft noch einmal
                EsvAusfallDialog o(uebung);
                const bool sonst = o.sendeKnopf()->isEnabled();
                uebung.titel = "Test: Übung";
                o.sendeKnopf()->click();
                warte([&] { return !u.laeuft() && !o.laeuft(); });
                pruefe(!knopf && sonst && fragen == 0 && ausfaelle.isEmpty() && !u.geaendert() && !o.geaendert(),
                       QStringLiteral("ESV: Testveranstaltung meldet keine ausgefallenen Turniere"));
            }
            EsvAusfallDialog d(w);
            exportErsatz().rueckfrage = [](const QString &, const QString &) { return false; };
            d.sendeKnopf()->click();
            const bool nein = ausfaelle.isEmpty() && !d.laeuft() && d.liste()->count() == 3;
            exportErsatz().rueckfrage = [](const QString &, const QString &) { return true; };
            d.sendeKnopf()->click();
            const bool fertigGesendet = warte([&] { return !d.laeuft(); });
            pruefe(tage && nein && fertigGesendet && ausfaelle == QList<int>{9001, 9003, 9002} && d.geaendert() && d.liste()->count() == 1
                       && ungemeldeteAusfaelle(w) == std::vector<int>{2}
                       && [&] {
                              nimmAusfallZurueck(w.turniere[0], "2027-03-13T11:00:00", "");
                              return !w.turniere[0].ablauf.esvErstellt;
                          }(),
                   QStringLiteral("ESV: ausgefallene Turniere gesammelt gemeldet, abgelehnte bleiben offen"));
        }
        // Digitale Startaufstellung: Vorschau, verbindlich, Konflikt, ohne Aufstellung, ohne Netz; von Hand geht weiter
        {
            Veranstaltung w;
            Turnier t;
            t.id = 1;
            t.wettbewerbsart = "FormationJMC";
            t.turnierNummer = "61234";
            t.digitaleAufstellung = true;
            w.turniere.push_back(t);
            for (int i = 1; i <= 3; ++i) {
                Starter s;
                s.id = i;
                s.art = StarterArt::Team;
                s.ausEsv = true;
                s.teamname = "Team Erfunden " + std::to_string(i);
                s.paarId = std::to_string(4710 + i);
                s.startkarte = 3;
                s.startkarteEsv = i == 2 ? 4 : 3;
                s.aufstellungMin = 1; // sonst warnt schon die Mindestbesetzung
                for (int k = 1; k <= 3; ++k)
                    s.aufstellung.push_back({{"Vorname" + std::to_string(k), "Nachname" + std::to_string(i), "DE" + std::to_string(i) + "0" + std::to_string(k), ""},
                                             "w", "GER", false});
                w.starter.push_back(s);
                melde(w, w.turniere[0], i);
            }
            const auto antwort = [](int team, int version, const char *einsatz, const char *ersatz) {
                return QStringLiteral("{\"turnier\":61234,\"mannschaft\":%1,\"startkarte\":3,\"version\":%2,\"erstelltAm\":\"2027-03-13T13:41:07+01:00\","
                                      "\"gelesenAm\":null,\"einsatz\":[%3],\"ersatz\":[%4]}")
                    .arg(team).arg(version).arg(QLatin1String(einsatz), QLatin1String(ersatz)).toUtf8();
            };
            aufstellungen[4711] = {HttpStatus::Ok, antwort(4711, 2, "{\"id\":\"DE101\"},{\"id\":\"DE102\"}", "{\"id\":\"DE103\"}")};
            aufstellungen[4712] = {HttpStatus::Conflict, "{\"code\":409,\"fehler\":\"Startkartenversion 3 ist veraltet, aktuell ist Version 4\"}"};
            int fragen = 0;
            bool ja = false;
            exportErsatz().rueckfrage = [&](const QString &, const QString &) { ++fragen; return ja; };
            const auto haken = [](const AufstellungsDialog &d) {
                int n = 0;
                for (int i = 0; i < d.aktive()->rowCount(); ++i)
                    n += d.aktive()->item(i, 0)->checkState() == Qt::Checked;
                return n;
            };
            {
                AufstellungsDialog d(w, 1, 0); // noch keine Runde: nur Vorschau, ohne Rückfrage und ohne Kürzel
                const bool gesperrt = !d.esvKasten()->isHidden() && !d.esvAlle()->isEnabled() && !d.esvTeam()->isEnabled() && d.esvVorschau()->isEnabled();
                d.esvVorschau()->click();
                const bool da = warte([&] { return !d.laeuft(); });
                pruefe(gesperrt && da && fragen == 0 && haken(d) == 0 && aufstellungsabrufe == QStringList{QStringLiteral("61234/4711 3 ")} && d.geaendert().empty()
                           && d.aktive()->item(0, 0)->text().endsWith(QStringLiteral("ESV: Einsatz")) && d.aktive()->item(2, 0)->text().endsWith(QStringLiteral("ESV: Ersatz"))
                           && d.esvStand()->text().contains(QStringLiteral("2 im Einsatz, 1 Ersatz")),
                       QStringLiteral("Digitale Aufstellung: Vorschau zeigt Einsatz und Ersatz, ändert nichts und meldet nichts als gelesen"));
            }
            {
                // Alle nachsehen, auch ohne Kennzeichen der ESV: wer hat online aufgestellt, wer nicht; nichts gilt als gelesen
                Veranstaltung o = w;
                o.turniere[0].digitaleAufstellung = false;
                o.turniere[0].ausEsv = true;
                o.turniere[0].runden.resize(1);
                for (const Meldung &m : o.turniere[0].meldungen)
                    o.turniere[0].runden[0].startnummern.push_back(m.startnummer);
                aufstellungsabrufe.clear();
                AufstellungsDialog d(o, 1, 0);
                const bool da = !d.esvKasten()->isHidden() && d.esvNachsehen()->isEnabled();
                d.seheNach();
                const bool fertig2 = warte([&] { return !d.laeuft(); });
                const auto endet = [&](int zeile, const QString &text) { return d.teams()->item(zeile)->text().endsWith(text); };
                pruefe(da && fertig2 && fragen == 0 && haken(d) == 0 && d.geaendert().empty()
                           && aufstellungsabrufe == QStringList{QStringLiteral("61234/4711 3 "), QStringLiteral("61234/4712 3 "), QStringLiteral("61234/4713 3 ")}
                           && endet(0, QStringLiteral("  online")) && endet(1, QStringLiteral("  bitte klären")) && endet(2, QStringLiteral("  nicht online"))
                           && d.esvMeldung()->text().startsWith(QStringLiteral("Online aufgestellt: 1 von 3")) && d.esvMeldung()->text().contains(QStringLiteral("von Hand ankreuzen: Nr. 3")),
                       QStringLiteral("Digitale Aufstellung: alle Teams nachsehen, auch ohne Kennzeichen, zeigt online, abgelehnt und nicht online"));
                if (const QString bild = qEnvironmentVariable("TANZTURNIER_AUFSTELLUNG_BILD"); !bild.isEmpty())
                    d.grab().save(bild);
                // Übernehmen fragt danach nur noch die Teams, die online sind; die übrigen von Hand
                aufstellungsabrufe.clear();
                ja = true;
                d.esvAlle()->click();
                warte([&] { return !d.laeuft(); });
                const bool nurOnline = fragen == 1 && aufstellungsabrufe == QStringList{QStringLiteral("61234/4711 3 ER")} && haken(d) == 2
                                       && endet(0, QStringLiteral("  übernommen")) && !d.esvAlle()->isEnabled();
                d.teams()->setCurrentRow(2);
                d.kreuzeAlleAn();
                pruefe(nurOnline && haken(d) == 3 && d.geaendert().size() == 2,
                       QStringLiteral("Digitale Aufstellung: nach dem Nachsehen nur Online-Teams übernommen, die übrigen von Hand"));
                ja = false;
                fragen = 0;
            }
            w.turniere[0].runden.resize(1);
            for (const Meldung &m : w.turniere[0].meldungen)
                w.turniere[0].runden[0].startnummern.push_back(m.startnummer);
            aufstellungsabrufe.clear();
            AufstellungsDialog d(w, 1, 0);
            d.esvAlle()->click();
            const bool nein = fragen == 1 && !d.laeuft() && aufstellungsabrufe.isEmpty();
            ja = true;
            d.esvAlle()->click();
            const bool fertigAbgerufen = warte([&] { return !d.laeuft(); });
            const bool erstes = haken(d) == 2 && d.esvStand()->text().contains(QStringLiteral("Übernommen für ER: Version 2"));
            d.teams()->setCurrentRow(1);
            const bool zweites = haken(d) == 0 && d.teams()->item(1)->text().startsWith(QStringLiteral("⚠")) && d.esvStand()->text().contains(QStringLiteral("aktuell ist Version 4"));
            d.teams()->setCurrentRow(2);
            const bool drittes = d.esvStand()->text().contains(QStringLiteral("Papierausdruck"));
            pruefe(nein && fertigAbgerufen && erstes && zweites && drittes && d.geaendert().size() == 1 && d.abrufe().size() == 3
                       && aufstellungsabrufe == QStringList{QStringLiteral("61234/4711 3 ER"), QStringLiteral("61234/4712 3 ER"), QStringLiteral("61234/4713 3 ER")},
                   QStringLiteral("Digitale Aufstellung: übernommen erst nach Rückfrage, Konflikt und fehlende Aufstellung ändern nichts"));
            // Alle noch einmal: nur das Team ohne Aufstellung; der Konflikt wird nicht von selbst wiederholt
            aufstellungsabrufe.clear();
            d.esvAlle()->click();
            warte([&] { return !d.laeuft(); });
            const bool nurOffen = aufstellungsabrufe == QStringList{QStringLiteral("61234/4713 3 ER")};
            // Startkarte: nur auf ausdrückliche Bestätigung, dann einzeln
            d.teams()->setCurrentRow(1);
            const bool angeboten = !d.esvStartkarte()->isHidden();
            d.esvStartkarte()->click();
            aufstellungsabrufe.clear();
            d.esvTeam()->click();
            warte([&] { return !d.laeuft(); });
            pruefe(nurOffen && angeboten && d.esvStartkarte()->isHidden() && d.bestaetigteStartkarten() == std::vector<int>{2}
                       && aufstellungsabrufe == QStringList{QStringLiteral("61234/4712 4 ER")},
                   QStringLiteral("Digitale Aufstellung: Konflikt nicht wiederholt, neue Startkarte erst nach Bestätigung"));
            // Von Hand nach dem Abruf und bei einem Team, das die ESV ablehnt
            d.kreuzeAlleAn();
            d.teams()->setCurrentRow(0);
            d.aktive()->item(2, 0)->setCheckState(Qt::Checked);
            const bool vonHand = d.geaendert().size() == 2 && d.geaendert()[0].aktive.size() == 3 && d.geaendert()[1].aktive.size() == 3
                                 && d.esvStand()->text().contains(QStringLiteral("von Hand geändert")) && !d.teams()->item(1)->text().startsWith(QStringLiteral("⚠"));
            ja = false;
            d.show();
            d.reject(); // Gelesenes nicht versehentlich verwerfen
            const bool bleibt = d.isVisible();
            pruefe(vonHand && bleibt, QStringLiteral("Digitale Aufstellung: danach von Hand änderbar, Abbrechen fragt nach"));
            ja = true;
            // Eine andere Version desselben Teams; dann ist die ESV weg: letzter Stand, gekennzeichnet
            for (const AufstellungsDialog::Abruf &a : d.abrufe())
                merkeAbruf(w.turniere[0], a.runde, a.aufstellung);
            for (const AufstellungsDialog::Aenderung &a : d.geaendert())
                berichtigeStartende(w, w.turniere[0], a.runde, a.starterId, a.aktive);
            w.turniere[0].runden.push_back(w.turniere[0].runden[0]);
            w.turniere[0].runden[1].aufstellungen.clear();
            w.turniere[0].runden[1].digitaleAufstellungen.clear();
            aufstellungen[4711] = {HttpStatus::Ok, antwort(4711, 5, "{\"id\":\"DE103\"}", "")};
            AufstellungsDialog n(w, 1, 1);
            n.esvVorschau()->click();
            warte([&] { return !n.laeuft(); });
            const int vorher = haken(n);
            aufstellungen[4711] = {HttpStatus::ServiceUnavailable, "{}"};
            aufstellungsabrufe.clear();
            n.esvAlle()->click();
            warte([&] { return !n.laeuft(); });
            pruefe(vorher == 3 && haken(n) == 3 && aufstellungsabrufe.size() == 1 && !n.teams()->item(0)->text().startsWith(QStringLiteral("⚠"))
                       && n.esvStand()->text().contains(QStringLiteral("Nicht aktuell")) && n.esvStand()->text().contains(QStringLiteral("Version 5")),
                   QStringLiteral("Digitale Aufstellung: Fehler der ESV ändert nichts und warnt nicht, steht nur im Kasten"));
            // Testveranstaltung: nie verbindlich. Turnier ohne Kennzeichen: Dialog wie bisher
            w.titel = "Test: Probe";
            AufstellungsDialog probe(w, 1, 1);
            w.titel.clear();
            w.turniere[0].digitaleAufstellung = false;
            AufstellungsDialog papier(w, 1, 1);
            pruefe(!probe.esvAlle()->isEnabled() && !probe.esvTeam()->isEnabled() && papier.esvKasten()->isHidden() && papier.aktive()->isEnabled(),
                   QStringLiteral("Digitale Aufstellung: in Testveranstaltungen nur Vorschau, ohne Kennzeichen der ESV bleibt es bei Hand"));
            exportErsatz().rueckfrage = [](const QString &, const QString &) { return true; };
        }
        // Zwischenstand, solange die Besten in keiner Folgerunde stehen, und bei Formationen: gesperrt
        {
            Turnier t;
            Runde a, b;
            a.art = Rundenart::Vorrunde;
            a.startnummern = {1, 2, 3, 4, 5, 6};
            a.eingabeart = Eingabeart::Kreuzsumme;
            a.kreuzsummen = {9, 9, 8, 2, 1, 1};
            b.art = Rundenart::Vorrunde;
            b.startnummern = {4, 5, 6};
            t.runden = {a, b};
            const bool hoffnung = !esv::uploadSperre(t, false).isEmpty();
            Runde c;
            c.art = Rundenart::Endrunde;
            c.startnummern = {1, 2, 3, 4};
            t.runden.push_back(c);
            const bool danach = esv::uploadSperre(t, false).isEmpty();
            t.wettbewerbsart = "FormationJMC";
            pruefe(hoffnung && danach && !esv::uploadSperre(t, false).isEmpty() && esv::uploadSperre(t, true).isEmpty(),
                   QStringLiteral("ESV senden: gesperrt vor Hoffnungslauf oder B-Finale und für Zwischenstände von Formationen"));
        }
        // Ohne Programmlizenz: nichts geht hinaus, auch keine Rückfrage; die Datei geht trotzdem.
        {
            v = fertig;
            v.titel = "Lizenzprobe";
            v.turniere[0].ausEsv = true;
            v.turniere.resize(1);
            v.turniere[0].turnierNummer = "9001";
            v.turniere[0].datum = "2027-03-13";
            v.turniere[0].ablauf.esvErstellt = false;
            QList<QDate> gefragt;
            QString text;
            int fragen = 0;
            QTemporaryDir ordner;
            const QString ziel = ordner.filePath(QStringLiteral("ergebnis.json"));
            const auto alteDatei = exportErsatz().dateiwahl;
            exportErsatz().dateiwahl = [&](const QString &) { return ziel; };
            exportErsatz().rueckfrage = [&](const QString &, const QString &) { ++fragen; return true; };
            Lizenzwahl wahl = Lizenzwahl::Abbrechen;
            exportErsatz().lizenzwahl = [&](const QString &t) { text = t; return wahl; };
            exportErsatz().lizenz = [&](const QDate &tag) { gefragt << tag; return Lizenzpruefung{}; };
            const int vorher = schreibend, anfragenVorher = anfragen;
            EsvDialog d(v, 0, EsvDialog::Art::Ergebnis);
            d.setzeTrotzdem(true);
            const bool ohne = d.sendeKnopf()->isEnabled() && !d.sende() && d.statusText().contains(QStringLiteral("Programmlizenz"))
                              && gefragt.contains(QDate(2027, 3, 13)) && text.contains(QStringLiteral("13.03.2027"));
            wahl = Lizenzwahl::DateiSpeichern;
            const bool datei = !d.sende() && d.gespeichert() == ziel && QFileInfo::exists(ziel);
            exportErsatz().lizenz = mitLizenz({QStringLiteral("wdsf")});
            const bool falschesModul = !d.sende() && text.contains(QStringLiteral("Modul DTV nicht"));
            EsvDialog ausfall(v, 0, EsvDialog::Art::Ausfall);
            ausfall.setzeTrotzdem(true);
            const bool auchAusfall = !ausfall.sende();
            pruefe(ohne && datei && falschesModul && auchAusfall && fragen == 0 && schreibend == vorher && anfragen == anfragenVorher,
                   QStringLiteral("ESV senden: ohne Programmlizenz für den Turniertag geht nichts hinaus, die Datei lässt sich speichern"));

            // Eintragen und gleich weiter: danach kommt die Rückfrage und es wird gesendet.
            exportErsatz().lizenz = ohneLizenz;
            const auto abfangen = druckoptionenAbfangen();
            bool lizenzdialog = false;
            druckoptionenAbfangen() = [&](QDialog &q) {
                lizenzdialog = dynamic_cast<LizenzDialog *>(&q) != nullptr;
                exportErsatz().lizenz = mitLizenz({QStringLiteral("dtv")});
                return true;
            };
            wahl = Lizenzwahl::Eintragen;
            EsvDialog e(v, 0, EsvDialog::Art::Ergebnis);
            e.setzeTrotzdem(true);
            const bool los = e.sende() && lizenzdialog && fragen == 1;
            druckoptionenAbfangen() = abfangen;
            pruefe(los && warte([&] { return !e.sendet(); }) && e.gesendet() && schreibend == vorher + 1,
                   QStringLiteral("ESV senden: Lizenz aus dem Hinweis eingetragen, danach Rückfrage und Versand"));

            {
                // Rückmeldung eines Anwenders (2026-12-31): Aus einer Testveranstaltung geht nichts an die ESV, auch mit Lizenz.
                Veranstaltung uebung = v;
                uebung.titel = "Test: Übung";
                const int schreibendVorher = schreibend;
                fragen = 0;
                bool zu = true;
                for (const auto art : {EsvDialog::Art::Ergebnis, EsvDialog::Art::Ausfall}) {
                    EsvDialog u(uebung, 0, art);
                    u.setzeTrotzdem(true);
                    zu = zu && !u.sendeKnopf()->isEnabled() && !u.sende();
                }
                EsvDialog speichern(uebung, 0, EsvDialog::Art::Ergebnis);
                speichern.setzeTrotzdem(true);
                const bool dateiGeht = speichern.speichere(ordner.filePath(QStringLiteral("uebung.json")));
                uebung.titel = "Übung"; // Titel ändert sich bei offenem Dialog: Das Senden prüft noch einmal
                EsvDialog o(uebung, 0, EsvDialog::Art::Ergebnis);
                o.setzeTrotzdem(true);
                const bool sonst = o.sendeKnopf()->isEnabled();
                uebung.titel = "Test: Übung";
                const bool nachher = !o.sende() && o.statusText().contains(QStringLiteral("Testveranstaltung"));
                pruefe(zu && dateiGeht && sonst && nachher && fragen == 0 && schreibend == schreibendVorher,
                       QStringLiteral("ESV senden: in Testveranstaltungen gesperrt, die Datei lässt sich speichern"));
            }

            // Hinweis vor dem Turnier: nur mit ESV-Nummer, nicht im Testmodus, nicht nach gespeicherter Datei
            const bool mit = !esvVersandlizenzFehlt(v) && esvHerunterladenHinweis().isEmpty();
            exportErsatz().lizenz = ohneLizenz;
            const bool fehlt = esvVersandlizenzFehlt(v) && !esvHerunterladenHinweis().isEmpty();
            Veranstaltung w = v;
            w.titel = "Test: Lizenzprobe";
            const bool test = !esvVersandlizenzFehlt(w);
            w = v;
            w.turniere[0].turnierNummer.clear();
            const bool ohneNummer = !esvVersandlizenzFehlt(w);
            w = v;
            w.turniere[0].ablauf.esvErstellt = true;
            // Die Lizenz muss am Turniertag gelten, nicht heute.
            exportErsatz().lizenz = [&](const QDate &tag) {
                return tag == QDate(2027, 3, 13) ? mitLizenz({QStringLiteral("dtv")})(tag) : Lizenzpruefung{Lizenzbefund::Abgelaufen, {}};
            };
            pruefe(mit && fehlt && test && ohneNummer && !esvVersandlizenzFehlt(w) && !esvVersandlizenzFehlt(v),
                   QStringLiteral("Programmlizenz: Hinweis nur bei Turnieren mit ESV-Nummer ohne Lizenz am Turniertag"));
            exportErsatz().dateiwahl = alteDatei;
            exportErsatz().lizenzwahl = alteWahl;
        }
        exportErsatz().lizenz = ohneLizenz; // Abrufe wieder ohne
        exportErsatz().rueckfrage = alteFrage;
    }

    // Lizenzen und Stammdaten zu den DTV-IDs
    {
        Veranstaltung v;
        v.datumVon = "2027-03-13";
        const auto richter = [&](const char *kennung, const char *name, const char *dtv) {
            Wertungsrichter w;
            w.id = static_cast<int>(v.wertungsrichter.size()) + 1;
            w.kennung = kennung;
            w.name = name;
            w.verbandsId = dtv;
            v.wertungsrichter.push_back(w);
        };
        richter("A", "A. Ahorn", "DE100000001"); // von Hand getippt
        richter("B", "Bernd Buche", "");         // ohne DTV-ID: keine Anfrage
        richter("C", "Clara Unbekannt", "DE199999999");
        Funktionaer f;
        f.id = 1;
        f.funktion = "Turnierleiter";
        f.name = "Theo Tanne";
        f.verbandsId = "DE100000007";
        v.funktionaere.push_back(f);

        EsvLizenzDialog d(v);
        QElapsedTimer uhr;
        uhr.start();
        while ((d.laeuft() || lizenzAnfragen < 3) && uhr.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        const auto zelle = [&](int z, int s) { return d.tabelle()->item(z, s)->text(); };
        const bool gezeigt = lizenzAnfragen == 3 && zelle(0, 3) == QStringLiteral("Dr. Anna Ahorn") && zelle(0, 4) == QStringLiteral("TSC Erfunden (TBW)")
                             && zelle(0, 5) == QStringLiteral("WR-A-Std, WR-A-Lat") && zelle(1, 6).contains(QStringLiteral("keine DTV-ID"))
                             && zelle(2, 6).contains(QStringLiteral("unbekannt")) && zelle(3, 6) == QStringLiteral("keine Lizenz")
                             && v.wertungsrichter[0].name == "A. Ahorn" // Name und Verein erst mit „übernehmen“
                             && v.wertungsrichter[0].esvLizenzen.lizenzen == std::vector<std::string>{"WR-A-Std", "WR-A-Lat"}
                             && v.wertungsrichter[0].esvLizenzen.abgerufen == QDate::currentDate().toString(Qt::ISODate).toStdString()
                             && v.wertungsrichter[1].esvLizenzen.abgerufen.empty() && v.wertungsrichter[2].esvLizenzen.unbekannt
                             && v.funktionaere[0].esvLizenzen.lizenzen.empty() && !v.funktionaere[0].esvLizenzen.abgerufen.empty() && d.geaendert();
        pruefe(gezeigt, QStringLiteral("ESV-Lizenzen: Abruf je DTV-ID, Lizenzen gezeigt, ohne ID keine Anfrage, unbekannt und ohne Lizenz hervorgehoben"));
        d.uebernehmKnopf()->click();
        const Wertungsrichter &a = v.wertungsrichter[0];
        pruefe(d.geaendert() && a.name == "Dr. Anna Ahorn" && a.verein.name == "TSC Erfunden" && a.verein.ltv == "TBW" && a.verein.nation == "GER"
                   && a.wdsfId == "10090001" && a.verbandsId == "DE100000001" && v.wertungsrichter[1].name == "Bernd Buche"
                   && v.wertungsrichter[2].name == "Clara Unbekannt",
               QStringLiteral("ESV-Lizenzen: Stammdaten übernommen (Name, Verein, LTV, Nation, WDSF-ID), übrige Personen unberührt"));
    }

    // Mehrere Personen: einmal die Gesamtliste, danach sieben Tage der Bestand; einzeln nur, wen sie nicht führt
    {
        const auto eintrag = [](const char *id, const char *lizenz) { // ohne Namen
            return QByteArray(",{\"id\":\"") + id + "\",\"vorname\":null,\"nachname\":null,\"club\":{\"id\":501,\"name\":\"TSC Liste\",\"ltv\":{\"id\":10,\"name\":\"TBW\"}},"
                   "\"staat\":\"GER\",\"lizenzen\":[\"" + lizenz + "\"]}";
        };
        weitere = eintrag("DE100000001", "WR-S-Std") + eintrag("DE100000031", "WR-C") + eintrag("DE100000032", "WR-C");
        QFile::remove(esvBestandDatei());
        EsvStarter nachmelder;
        nachmelder.id = 70099;
        EsvBestand alt; // Starterliste von vorgestern: bleibt, mit ihrer eigenen Frist
        {
            EsvVeranstaltungsdaten daten;
            daten.nachmelder.insert(QStringLiteral("Einzel"), {nachmelder});
            merkeEsvBestand(daten);
            alt = esvBestand();
        }
        Veranstaltung v;
        v.datumVon = "2027-03-13";
        const auto richter = [&](const char *name, const char *dtv) {
            Wertungsrichter w;
            w.id = static_cast<int>(v.wertungsrichter.size()) + 1;
            w.name = name;
            w.verbandsId = dtv;
            v.wertungsrichter.push_back(w);
        };
        richter("Eins", "DE100000031");
        richter("Zwei", "DE100000032");
        richter("Clara Unbekannt", "DE199999999");
        richter("", "DE100000001"); // ohne Namen: Die Liste nennt keinen, also einzeln
        const auto ruhe = [&](EsvLizenzDialog &d) {
            QElapsedTimer uhr;
            uhr.start();
            do
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            while ((d.laeuft() || !d.meldung()->text().contains(QStringLiteral("beendet"))) && uhr.elapsed() < 10000);
        };
        const auto zaehle = [&](auto tue) {
            listenAnfragen = lizenzAnfragen = 0;
            tue();
            return QPair<int, int>{listenAnfragen, lizenzAnfragen};
        };
        EsvLizenzDialog d(v);
        const auto erst = zaehle([&] { ruhe(d); });
        const bool inhalt = d.tabelle()->item(0, 5)->text() == QStringLiteral("WR-C") && d.tabelle()->item(2, 6)->text().contains(QStringLiteral("unbekannt"))
                            && d.tabelle()->item(3, 3)->text() == QStringLiteral("Dr. Anna Ahorn") && v.wertungsrichter[1].esvLizenzen.lizenzen == std::vector<std::string>{"WR-C"};
        const EsvBestand neu = esvBestand();
        const bool bewahrt = neu.hatLizenztraeger() && neu.hatNachmelder(QStringLiteral("Einzel")) && neu.geladen == alt.geladen && neu.lizenzstand() == QDate::currentDate();
        EsvLizenzDialog d2(v);
        const auto dann = zaehle([&] { ruhe(d2); });
        const auto erneut = zaehle([&] { d2.abrufKnopf()->click(); QCoreApplication::processEvents(); ruhe(d2); });
        pruefe(erst == QPair<int, int>{1, 2} && inhalt && bewahrt && dann == QPair<int, int>{0, 2} && erneut == QPair<int, int>{1, 2},
               QStringLiteral("ESV-Lizenzen: Gesamtliste einmal geladen, danach aus dem Bestand, einzeln nur Fehlende, „Erneut abrufen“ lädt neu (%1/%2 %3/%4 %5/%6 %7%8)")
                   .arg(erst.first).arg(erst.second).arg(dann.first).arg(dann.second).arg(erneut.first).arg(erneut.second).arg(inhalt).arg(bewahrt));

        // Rückmeldung aus der Praxis (400 beim Abruf der Lizenzträger): Die ESV nimmt das Jahr der Veranstaltung nicht an.
        // Gezeigt und gespeichert wird der Stand des laufenden Jahres als solcher, geladen nur einmal.
        {
            QFile::remove(esvBestandDatei());
            lehneJahrAb = true;
            const int heuer = QDate::currentDate().year(), naechstes = heuer + 1;
            Veranstaltung w;
            w.datumVon = QStringLiteral("%1-03-13").arg(naechstes).toStdString();
            w.wertungsrichter = {v.wertungsrichter[0], v.wertungsrichter[1]};
            w.wertungsrichter[0].esvLizenzen = {};
            w.wertungsrichter[1].esvLizenzen = {};
            w.wertungsrichter[1].esvLizenzen.abgerufen = "2026-12-01"; // schon für das richtige Jahr da
            w.wertungsrichter[1].esvLizenzen.jahr = naechstes;
            w.wertungsrichter[1].esvLizenzen.lizenzen = {"WR-A-Std"};
            EsvLizenzDialog e1(w);
            const auto einmal = zaehle([&] { ruhe(e1); });
            const QString zelle = e1.tabelle()->item(0, 5)->text(), meldung = e1.meldung()->text();
            const EsvLizenzstand &s = w.wertungsrichter[0].esvLizenzen;
            const bool ehrlich = zelle.contains(QStringLiteral("WR-C")) && zelle.contains(QString::number(heuer)) && s.jahr == heuer
                                 && meldung.contains(QString::number(naechstes)) && meldung.contains(QStringLiteral("Jahr unzulässig"))
                                 && w.wertungsrichter[1].esvLizenzen.jahr == naechstes && esvBestand().lizenzjahr() == heuer
                                 && esvLizenztext(s, naechstes).contains(QString::number(heuer)) && esvLizenztext(s, heuer) == QStringLiteral("WR-C");
            EsvLizenzDialog e2(w);
            const auto nochmal = zaehle([&] { ruhe(e2); });
            Turnier t;
            t.ausEsv = true;
            t.datum = w.datumVon;
            Funktionaer leitung;
            leitung.name = "Eins";
            leitung.verbandsId = "DE100000031";
            const QString warnung = leitungslizenzWarnung(leitung, t, esvBestand());
            pruefe(einmal == QPair<int, int>{2, 0} && nochmal == QPair<int, int>{0, 0} && ehrlich && e2.meldung()->text().contains(QString::number(naechstes))
                       && warnung.contains(QString::number(heuer)) && warnung.contains(QStringLiteral("selbst prüfen")),
                   QStringLiteral("ESV-Lizenzen: Jahr abgelehnt (400), Stand des laufenden Jahres gekennzeichnet und nur einmal geladen (%1/%2 %3/%4 %5)")
                       .arg(einmal.first).arg(einmal.second).arg(nochmal.first).arg(nochmal.second).arg(ehrlich));
            lehneJahrAb = false;
        }

        // Import aus dem ZWE-Portal mit leerem Bestand: ein Abruf für alle, der Name aus dem Export bleibt
        QFile::remove(esvBestandDatei());
        Veranstaltung z;
        z.datumVon = "2027-03-13";
        Kontext k;
        k.v = &z;
        k.geaendert = [] {};
        WertungsrichterSeite seite(k);
        seite.zeige(-1);
        QTemporaryDir ordner;
        QFile f(ordner.filePath(QStringLiteral("20270313-3-1_Export.zwex")));
        const bool da = f.open(QIODevice::WriteOnly) && f.write(R"([{"id":"DE100000031","nachname":"Eins","lizenzen":["WR-A-Std"]},{"id":"DE100000032","nachname":"Zwei","lizenzen":["WR-C"]}])") > 0;
        f.close();
        QString fehler;
        const auto import = zaehle([&] {
            const bool ok = da && seite.importiereZwe(f.fileName(), &fehler);
            QElapsedTimer uhr;
            uhr.start();
            while (ok && seite.esvLaeuft() && uhr.elapsed() < 10000)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        });
        pruefe(import == QPair<int, int>{1, 0} && z.wertungsrichter.size() == 2 && z.wertungsrichter[0].name == "Eins" && z.wertungsrichter[0].verein.name == "TSC Liste"
                   && z.wertungsrichter[0].esvLizenzen.lizenzen == std::vector<std::string>{"WR-C"} && seite.esvMeldung()->text().contains(QStringLiteral("2 Personen")),
               QStringLiteral("ZWE-Portal: Abgleich mit der ESV in einem einzigen Abruf (%1/%2)").arg(import.first).arg(import.second));
        weitere.clear();
        QFile::remove(esvBestandDatei());
    }

    // Export des ZWE-Portals: Knopf auf der Seite, Liste gefüllt, Lizenzen mit Herkunft; fremde Datei ändert nichts
    {
        Veranstaltung v;
        v.datumVon = "2027-03-13";
        int geaendert = 0;
        Kontext k;
        k.v = &v;
        k.geaendert = [&] { ++geaendert; };
        WertungsrichterSeite seite(k);
        seite.zeige(-1);
        QTemporaryDir ordner;
        const auto datei = [&](const char *name, const QByteArray &inhalt) {
            QFile f(ordner.filePath(QString::fromLatin1(name)));
            return f.open(QIODevice::WriteOnly) && f.write(inhalt) == inhalt.size() ? f.fileName() : QString();
        };
        const QString gut = datei("20270313-1-1_Export.zwex",
                                  R"([{"id":"DE100000001","wdsfMin":null,"titel":"Dr.","vorname":"Anna","nachname":"Ahorn","club":{"name":"TSC Alter Verein","ltv":"TBW"},)"
                                  R"("staat":"GER","lizenzen":["WR-A-Std","WR-A-Lat"],"turniere":[]},{"id":null,"wdsfMin":null,"titel":null,"vorname":"Cees",)"
                                  R"("nachname":"van Dam","club":{"name":"Niederlande","ltv":null},"staat":"NED","lizenzen":["WR-S-Std"],"turniere":[]}])");
        QString fehler;
        const bool falsch = seite.importiereZwe(datei("fremd.zwex", "{}"), &fehler);
        const bool unberuehrt = !falsch && !fehler.isEmpty() && geaendert == 0 && v.wertungsrichter.empty();
        const int vorher = lizenzAnfragen;
        const bool ok = seite.importiereZwe(gut, &fehler);
        const auto zelle = [&](int z, int s) { return seite.tabelle()->item(z, s); };
        pruefe(unberuehrt && ok && geaendert == 1 && seite.tabelle()->rowCount() == 2 && zelle(0, 1)->text() == QStringLiteral("Dr. Anna Ahorn")
                   && zelle(0, 9)->text() == QStringLiteral("WR-A-Std, WR-A-Lat") && zelle(0, 9)->toolTip().contains(QStringLiteral("ZWE"))
                   && (zelle(0, 1)->flags() & Qt::ItemIsEditable) && zelle(1, 2)->text().isEmpty() && zelle(1, 4)->text() == QStringLiteral("NED")
                   && seite.esvMeldung()->text().contains(QStringLiteral("2 neu")) && seite.findChild<QPushButton *>(QStringLiteral("zweImport")),
               QStringLiteral("ZWE-Portal: Export eingelesen, Lizenzen mit Herkunft gezeigt, fremde Datei abgelehnt"));
        // Zugang ist hinterlegt: gleich danach die ESV, nur zu Personen mit DTV-ID; sie gilt, die Abweichung wird genannt
        const auto wartet = [&] {
            QElapsedTimer uhr;
            uhr.start();
            while (seite.esvLaeuft() && uhr.elapsed() < 10000)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        };
        const bool laeuft = seite.esvLaeuft() && !seite.importiereZwe(gut, &fehler);
        wartet();
        const Wertungsrichter &a = v.wertungsrichter[0];
        pruefe(laeuft && lizenzAnfragen == vorher + 1 && a.ausEsv && a.verein.name == "TSC Erfunden" && a.wdsfId == "10090001" && a.esvLizenzen.quelle.empty()
                   && zelle(0, 2)->text() == QStringLiteral("TSC Erfunden") && seite.esvMeldung()->text().contains(QStringLiteral("Dr. Anna Ahorn (Verein)"))
                   && v.wertungsrichter[1].name == "Cees van Dam" && !v.wertungsrichter[1].ausEsv && geaendert == 2,
               QStringLiteral("ZWE-Portal: Eingelesene anhand der DTV-ID bei der ESV geprüft, Abweichung genannt"));
        // Falscher Zugang: nach der ersten Ablehnung Schluss, der Import bleibt
        {
            const EsvZugang richtig = ladeEsvZugang(false);
            const QString viele = datei("20270313-2-1_Export.zwex", R"([{"id":"DE100000031","nachname":"Eins","lizenzen":["WR-C"]},{"id":"DE100000032","nachname":"Zwei","lizenzen":["WR-C"]}])");
            EsvZugangSeite z;
            z.setzeEingabe(esvAdresse(), richtig.benutzer, QStringLiteral("falsch"), richtig.token);
            z.speichere();
            const int n = anfragen;
            const bool gelesen = seite.importiereZwe(viele, &fehler);
            wartet();
            const bool einmal = anfragen == n + 1;
            z.setzeEingabe(esvAdresse(), richtig.benutzer, richtig.kennwort, richtig.token);
            z.speichere();
            pruefe(gelesen && einmal && v.wertungsrichter.size() == 4 && v.wertungsrichter[3].esvLizenzen.quelle == kLizenzquelleZwe
                       && seite.esvMeldung()->text().contains(QStringLiteral("nicht vollständig")),
                   QStringLiteral("ZWE-Portal: lehnt die ESV den Zugang ab, bleibt der Import und es folgt keine weitere Anfrage"));
        }
    }

    // DTV-ID eintragen und das Feld verlassen: Die Prüfung läuft von selbst
    {
        Veranstaltung v;
        v.datumVon = "2027-03-13";
        int geaendert = 0;
        Kontext k;
        k.v = &v;
        k.geaendert = [&] { ++geaendert; };
        WertungsrichterSeite seite(k);
        seite.zeige(-1);
        const auto warte = [&] {
            QElapsedTimer uhr;
            uhr.start();
            do
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            while (seite.esvLaeuft() && uhr.elapsed() < 10000);
        };
        const auto zelle = [&](int z, int s) { return seite.tabelle()->item(z, s); };
        seite.fuegeHinzu();
        const int vorher = lizenzAnfragen;
        zelle(0, 5)->setText(QStringLiteral(" DE100000001 ")); // wie nach dem Verlassen des Felds
        warte();
        const Wertungsrichter &a = v.wertungsrichter[0];
        const bool gefuellt = lizenzAnfragen == vorher + 1 && a.verbandsId == "DE100000001" && a.name == "Dr. Anna Ahorn" && a.verein.name == "TSC Erfunden"
                              && a.verein.ltv == "TBW" && a.wdsfId == "10090001" && zelle(0, 1)->text() == QStringLiteral("Dr. Anna Ahorn")
                              && zelle(0, 8)->text() == QStringLiteral("10090001") && zelle(0, 5)->toolTip().contains(QStringLiteral("WR-A-Std"))
                              && seite.esvMeldung()->text().contains(QStringLiteral("WR-A-Std, WR-A-Lat"));
        // Der Stand steht in der Veranstaltung und nach Speichern und Öffnen wieder in der Tabelle
        bool wieder = a.esvLizenzen.jahr > 0 && zelle(0, 9)->text() == QStringLiteral("WR-A-Std, WR-A-Lat");
        {
            QTemporaryDir ordner;
            const QString datei = ordner.filePath(QStringLiteral("lizenzen.tanzturnier"));
            QString fehler;
            Veranstaltung geladen;
            wieder = wieder && speichere(v, datei, &fehler) && lade(datei, geladen, &fehler);
            Kontext k2;
            k2.v = &geladen;
            k2.geaendert = [] {};
            WertungsrichterSeite zweite(k2);
            const int n = anfragen;
            zweite.zeige(-1);
            QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
            wieder = wieder && anfragen == n && zweite.tabelle()->rowCount() == 1 // Öffnen fragt die ESV nicht
                     && zweite.tabelle()->item(0, 9)->text() == QStringLiteral("WR-A-Std, WR-A-Lat")
                     && zweite.tabelle()->item(0, 9)->toolTip().contains(QDate::currentDate().toString(QStringLiteral("dd.MM.yyyy")));
        }
        pruefe(wieder, QStringLiteral("ESV-Lizenzen: in der Datei gespeichert, nach dem Öffnen mit dem Tag des Abrufs gezeigt, ohne neue Anfrage"));
        pruefe(gefuellt, QStringLiteral("ESV-Prüfung von selbst: DTV-ID eingetragen, Lizenzen gezeigt, leere Felder aus der ESV gefüllt"));
        // Was die ESV liefert, ist gesperrt; die DTV-ID bleibt frei
        zelle(0, 1)->setText(QStringLiteral("Von Hand"));
        zelle(0, 3)->setText(QStringLiteral("XYZ"));
        pruefe(v.wertungsrichter[0].ausEsv && v.wertungsrichter[0].name == "Dr. Anna Ahorn" && v.wertungsrichter[0].verein.ltv == "TBW"
                   && zelle(0, 1)->text() == QStringLiteral("Dr. Anna Ahorn") && !(zelle(0, 1)->flags() & Qt::ItemIsEditable)
                   && (zelle(0, 5)->flags() & Qt::ItemIsEditable) && (zelle(0, 0)->flags() & Qt::ItemIsEditable),
               QStringLiteral("ESV-Stammdaten: Name und Verein eines Wertungsrichters aus der ESV sind nicht änderbar"));
        // Mit der ID gilt die Person der ESV; unbekannte ID und fehlende Lizenz fallen auf
        seite.fuegeHinzu();
        zelle(1, 1)->setText(QStringLiteral("Theo von Hand"));
        zelle(1, 5)->setText(QStringLiteral("DE100000007"));
        warte();
        const bool behalten = v.wertungsrichter[1].name == "Theo Tanne" && v.wertungsrichter[1].verein.name == "TSC Erfunden"
                              && zelle(1, 5)->toolTip().contains(QStringLiteral("keine Lizenz")) && zelle(1, 9)->text() == QStringLiteral("keine Lizenz");
        zelle(1, 5)->setText(QStringLiteral("DE199999999"));
        warte();
        const bool unbekannt = seite.esvMeldung()->text().contains(QStringLiteral("unbekannt")) && !v.wertungsrichter[1].ausEsv
                               && (zelle(1, 1)->flags() & Qt::ItemIsEditable);
        const int n = lizenzAnfragen;
        zelle(1, 5)->setText(QString()); // geleert: keine Anfrage
        zelle(0, 1)->setText(QStringLiteral("Anna Ahorn")); // anderes Feld: keine Anfrage
        warte();
        pruefe(behalten && unbekannt && lizenzAnfragen == n && zelle(1, 5)->toolTip().isEmpty() && geaendert > 0
                   && zelle(1, 9)->text().isEmpty() && v.wertungsrichter[1].esvLizenzen.abgerufen.empty(), // mit der ID verfällt der Stand
               QStringLiteral("ESV-Prüfung von selbst: Stammdaten der ESV gelten, ohne Lizenz und unbekannt fallen auf, sonst keine Anfrage"));
    }

    // Mit WDSF-Token: Die ESV nennt die MIN, damit fragt das Programm gleich die WDSF
    {
        int wdsfAnfragen = 0;
        http.route(QStringLiteral("/api/2/person/<arg>"), HttpMethode::Get, [&](int min) {
            ++wdsfAnfragen;
            return HttpAntwort("application/vnd.worlddancesport.person+json",
                               "{\"id\":" + QByteArray::number(min) + ",\"name\":\"Anna\",\"surname\":\"Ahorn\",\"country\":\"Germany\",\"licenses\":[{\"type\":"
                               "\"Adjudicator\",\"status\":\"Active\",\"division\":\"General\",\"expiresOn\":\"2027-12-31\"}]}");
        });
        const WdsfPrueferErsatz vorher = wdsfPrueferErsatz();
        wdsfPrueferErsatz().basis = QUrl(QStringLiteral("http://localhost:%1/api/2").arg(http.port()));
        WdsfZugangSeite zugang;
        zugang.setzeEingabe(QStringLiteral("token-wdsf"));
        zugang.speichere();
        Veranstaltung v;
        v.datumVon = "2027-03-13";
        Funktionaer f;
        f.id = 1;
        v.funktionaere.push_back(f);
        Kontext k;
        k.v = &v;
        k.geaendert = [] {};
        WertungsrichterSeite richter(k);
        OffizielleSeite leitung(k);
        richter.fuegeHinzu();
        leitung.zeige(-1);
        richter.tabelle()->item(0, 5)->setText(QStringLiteral("DE100000001"));
        leitung.tabelle()->item(0, 5)->setText(QStringLiteral("DE100000001"));
        QElapsedTimer uhr;
        uhr.start();
        while ((wdsfAnfragen < 2 || richter.wdsf()->laeuft() || leitung.wdsf()->laeuft()) && uhr.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        const QString soll = QStringLiteral("Adjudicator (General)");
        pruefe(wdsfAnfragen == 2 && richter.tabelle()->item(0, 10)->text() == soll && leitung.tabelle()->item(0, 9)->text() == soll
                   && v.wertungsrichter[0].name == "Dr. Anna Ahorn" && v.wertungsrichter[0].verein.nation == "GER" && v.wertungsrichter[0].wdsfLizenzen.min == 10090001
                   && v.funktionaere[0].wdsfId == "10090001" && !richter.wdsf()->meldung()->text().contains(QStringLiteral("Achtung"))
                   && richter.esvMeldung()->text().contains(QStringLiteral("WR-A-Std")),
               QStringLiteral("DTV-ID eingetragen: MIN aus der ESV, danach die Lizenz der WDSF, für Wertungsrichter und Turnierleitung"));
        wdsfPrueferErsatz() = vorher;
        WdsfZugangSeite weg; // neue Seite: der Knopf ist nur frei, wenn beim Öffnen ein Token da ist
        weg.entfernKnopf()->click();
        weg.speichere();
    }

    // Entfernen
    {
        EsvZugangSeite d;
        d.entfernKnopf()->click();
        const bool nochDa = ladeEsvZugang(false).vollstaendig(); // erst mit OK
        d.speichere();
        pruefe(nochDa && !ladeEsvZugang(false).vollstaendig(), QStringLiteral("ESV-Zugang: gespeicherte Zugangsdaten entfernt"));
    }
    // Ohne hinterlegten Zugang geschieht nichts
    {
        Veranstaltung v;
        Kontext k;
        k.v = &v;
        k.geaendert = [] {};
        OffizielleSeite seite(k);
        Funktionaer f;
        f.id = 1;
        v.funktionaere.push_back(f);
        seite.zeige(-1);
        const int n = anfragen;
        seite.tabelle()->item(0, 5)->setText(QStringLiteral("DE100000007"));
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        pruefe(anfragen == n && !seite.esvLaeuft() && seite.esvMeldung()->isHidden() && v.funktionaere[0].verbandsId == "DE100000007",
               QStringLiteral("ESV-Prüfung von selbst: ohne hinterlegten Zugang keine Anfrage und keine Meldung"));
        QTemporaryDir ordner;
        QFile f2(ordner.filePath(QStringLiteral("Export.zwex")));
        const bool da = f2.open(QIODevice::WriteOnly) && f2.write(R"([{"id":"DE100000001","nachname":"Ahorn","lizenzen":["WR-C"]}])") > 0;
        f2.close();
        WertungsrichterSeite richter(k);
        const bool ok = da && richter.importiereZwe(f2.fileName());
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        pruefe(ok && anfragen == n && !richter.esvLaeuft() && v.wertungsrichter.size() == 1 && !richter.esvMeldung()->text().contains(QStringLiteral("ESV")),
               QStringLiteral("ZWE-Portal: ohne Zugang zur ESV gilt der Export, keine Anfrage"));
    }
    // Beide Zugänge in einem Dialog
    {
        einst.remove(QStringLiteral("esvNetz"));
        ZugangsDialog d(ZugangsDialog::Reiter::Wdsf);
        const bool gewaehlt = d.reiter()->count() == 2 && d.reiter()->currentWidget() == d.wdsf();
        d.wdsf()->setzeEingabe(QStringLiteral("token-wdsf"));
        d.esv()->setzeEingabe(QStringLiteral("http://esv.example.org"), QString(), QString(), QString());
        d.accept();
        const bool haelt = d.result() != QDialog::Accepted && d.reiter()->currentWidget() == d.esv() && !d.esv()->meldung()->text().isEmpty()
                           && ladeWdsfToken(false).isEmpty(); // unbrauchbare Adresse: nichts gespeichert
        d.esv()->setzeEingabe(kEsvArbeitssystem, QString(), QString(), QString());
        d.accept();
        pruefe(gewaehlt && haelt && d.result() == QDialog::Accepted && ladeWdsfToken(false) == QStringLiteral("token-wdsf") && esvAdresse().isEmpty(),
               QStringLiteral("Zugangsdaten DTV/WDSF: ungültige ESV-Adresse hält auf, nur WDSF eingetragen lässt die ESV unberührt"));
        ZugangsDialog e(ZugangsDialog::Reiter::Esv);
        const bool esvOffen = e.reiter()->currentWidget() == e.esv();
        e.esv()->setzeEingabe(kEsvTestsystem, QStringLiteral("verein"), QStringLiteral("ganz-geheim"), QStringLiteral("nur-im-speicher"));
        e.accept();
        pruefe(esvOffen && e.result() == QDialog::Accepted && esvAdresse() == kEsvTestsystem && ladeEsvZugang(false).vollstaendig()
                   && ladeWdsfToken(false) == QStringLiteral("token-wdsf"),
               QStringLiteral("Zugangsdaten DTV/WDSF: ESV gespeichert, das Token der WDSF bleibt"));
    }
    exportErsatz().lizenz = alteLizenz;
    ersetzeEingebautenEsvToken(std::nullopt);
    setzeGeheimspeicher(nullptr);
    setzeEsvBestandDatei({});
    einst.remove(QStringLiteral("esvNetz"));
    if (adresseVorher.isValid())
        einst.setValue(QStringLiteral("esvNetz/adresse"), adresseVorher);
}

} // namespace tz
