// Abfragen an die ESV von der Kommandozeile, zum Prüfen von Zugang und
// Antworten ohne die Oberfläche. Zugangsdaten und Kennschlüssel kommen aus den
// Umgebungsvariablen ESV_BENUTZER, ESV_KENNWORT, ESV_TOKEN (dazu wahlweise
// ESV_USERAGENT, die Kennung „Name/Version“ im Kopf User-Agent) und nie über die
// Kommandozeile (sie stünden in der Prozessliste und im Verlauf der Shell).
// Die Adresse aus --basis oder ESV_BASIS; die Doku der ESV nennt keine.
//
//   ESV_BENUTZER=… ESV_KENNWORT=… ESV_TOKEN=… esv_abfrage [--basis URL] <abfrage> [angaben]
//
//   pruefen                           Zugang prüfen
//   veranstaltungen
//   veranstaltung <id>                Turniere einer Veranstaltung
//   startliste <veranstaltung>
//   gesamtstartliste <wettbewerbsart> nur die Anzahl
//   uebernahme <veranstaltung>        was „Aus der ESV …“ daraus anlegen würde
//   ranglisten <id,id,…> [JJJJ-MM-TT]
//   funktionaer <personen-id> [jahr] | funktionaere [jahr]
//   aufstiegstabelle <wettbewerbsart> <jahr>
//   sende-ergebnis <turnier-id> <datei.json>
//   sende-ausfall <turnier-id> <datei.json>
//   sende-pdf <turnier-id> <datei.pdf> …
//   sende-digi <turnier-id> <runde> <datei.json>
#include "esvclient.h"
#include "esvimport.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

using namespace tz;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStringList arg = app.arguments().mid(1);
    QTextStream aus(stdout), err(stderr);
    EsvClient c;
    QString basis = qEnvironmentVariable("ESV_BASIS");
    while (arg.size() >= 2 && arg.at(0).startsWith(QLatin1String("--"))) {
        if (arg.at(0) == QLatin1String("--basis")) {
            basis = arg.at(1);
        } else {
            err << "Unbekannte Angabe " << arg.at(0) << "\n";
            return 2;
        }
        arg = arg.mid(2);
    }
    if (arg.isEmpty()) {
        err << "Aufruf: esv_abfrage [--basis URL] <abfrage> [angaben], siehe Kopf von esv_abfrage.cpp\n";
        return 2;
    }
    QString grund;
    if (const QUrl u = esvBasis(basis, &grund); !u.isValid() || !c.setzeBasis(u)) {
        err << grund << "\n";
        return 2;
    }
    c.setzeKennung(qEnvironmentVariable("ESV_USERAGENT")); // „Name/Version“; leer: Tanzturnier/0
    c.setzeZugang({qEnvironmentVariable("ESV_BENUTZER"), qEnvironmentVariable("ESV_KENNWORT"), qEnvironmentVariable("ESV_TOKEN")});
    const QString was = arg.at(0);
    const auto a = [&](int i) { return arg.value(i); };
    int ende = 0;
    const auto gut = [&](const EsvFehler &f) {
        if (f) {
            err << f.text << " [Code " << f.code << "]" << (f.detail.isEmpty() ? QString() : QStringLiteral(" ") + f.detail) << "\n";
            ende = 1;
        }
        return !f;
    };
    const auto fertig = [&] {
        aus.flush();
        err.flush();
        QCoreApplication::exit(ende);
    };
    const auto datei = [&](const QString &pfad, QByteArray *inhalt) {
        QFile f(pfad);
        if (!f.open(QIODevice::ReadOnly)) {
            err << "Datei nicht lesbar: " << pfad << "\n";
            return false;
        }
        *inhalt = f.readAll();
        return true;
    };
    const EsvRueckruf<EsvAntwort> gesendet = [&](const EsvErgebnis<EsvAntwort> &e) {
        if (gut(e.fehler))
            aus << "angenommen (Code " << e.wert.code << ") " << e.wert.fehler << "\n";
        fertig();
    };
    const auto lizenz = [&](const EsvLizenztraeger &l) {
        aus << l.id << "  " << l.titel << " " << l.vorname << " " << l.nachname << "  " << l.club.name << " (" << l.club.ltv.name << ")  "
            << l.lizenzen.join(QLatin1Char(' ')) << "\n";
    };
    const auto jahr = [&](int gefragt, int geliefert, const QString &ablehnung) {
        if (const QString h = esvJahrhinweis(gefragt, geliefert, ablehnung); !h.isEmpty())
            err << h << "\n";
    };
    QByteArray inhalt;

    if (was == QLatin1String("pruefen")) {
        c.pruefeVerbindung([&](bool ok, const QString &text) {
            (ok ? aus : err) << text << "\n";
            ende = ok ? 0 : 1;
            fertig();
        });
    } else if (was == QLatin1String("veranstaltungen")) {
        c.veranstaltungen([&](const EsvErgebnis<QList<EsvVeranstaltungKurz>> &e) {
            if (gut(e.fehler))
                for (const auto &v : e.wert)
                    aus << v.id << "  " << v.von.toString(Qt::ISODate) << " – " << v.bis.toString(Qt::ISODate) << "  " << v.ort << "  " << v.titel << "\n";
            fertig();
        });
    } else if (was == QLatin1String("veranstaltung")) {
        c.veranstaltung(a(1).toInt(), [&](const EsvErgebnis<EsvVeranstaltung> &e) {
            if (gut(e.fehler)) {
                aus << e.wert.titel << ", " << e.wert.staetteName << ", " << e.wert.staetteOrt << "\n";
                for (const auto &t : e.wert.turniere)
                    aus << t.id << "  " << t.von.date().toString(Qt::ISODate) << " " << t.startzeit << "  " << t.wettbewerbsart << " " << t.turnierform
                        << " " << t.startgruppe << " " << t.startklasseLiga << " " << t.turnierart << "  WR: " << t.wertungsrichter.size() << "\n";
            }
            fertig();
        });
    } else if (was == QLatin1String("startliste") || was == QLatin1String("gesamtstartliste")) {
        const EsvRueckruf<EsvStartliste> zeige = [&](const EsvErgebnis<EsvStartliste> &e) {
            if (gut(e.fehler)) {
                aus << "Status " << e.wert.status << ", " << e.wert.starter.size() << " Starter\n";
                if (was == QLatin1String("startliste"))
                    for (const auto &s : e.wert.starter) {
                        QStringList namen, turniere;
                        for (const auto &p : s.personen)
                            namen << p.vorname + QLatin1Char(' ') + p.nachname;
                        for (const auto &m : s.meldungen)
                            turniere << (m.meldung ? QString() : QStringLiteral("-")) + QString::number(m.turnierId);
                        aus << s.id << "  " << (s.team ? s.teamName : namen.join(QStringLiteral(" / "))) << "  " << s.club.name << "  Turniere: "
                            << turniere.join(QLatin1Char(' ')) << "\n";
                    }
            }
            fertig();
        };
        if (was == QLatin1String("startliste"))
            c.startliste(a(1).toInt(), zeige);
        else
            c.startlisteWettbewerbsart(a(1), zeige);
    } else if (was == QLatin1String("uebernahme")) {
        auto *lader = new EsvVeranstaltungslader(c, &app);
        QObject::connect(lader, &EsvVeranstaltungslader::fehlgeschlagen, &app, [&](const QString &text) {
            err << text << "\n";
            ende = 1;
            fertig();
        });
        QObject::connect(lader, &EsvVeranstaltungslader::datenGeladen, &app, [&](const EsvVeranstaltungsdaten &d) {
            EsvImportbericht b;
            const Veranstaltung v = veranstaltungAusEsv(d, {}, &b);
            aus << QString::fromStdString(v.titel) << ": " << b.turniere << " Turniere, " << b.starter << " Starter, " << b.meldungen
                << " Meldungen, " << b.wertungsrichter << " Wertungsrichter\n";
            for (const QString &h : b.hinweise)
                aus << "  " << h << "\n";
            fertig();
        });
        lader->ladeDaten(a(1).toInt());
    } else if (was == QLatin1String("ranglisten")) {
        c.ranglisten(a(1).split(QLatin1Char(',')), QDate::fromString(a(2), Qt::ISODate), [&](const EsvErgebnis<QList<EsvRangliste>> &e) {
            if (gut(e.fehler))
                for (const auto &r : e.wert) {
                    aus << r.id << ", Stand " << r.stand.toString(Qt::ISODate) << "\n";
                    for (const auto &s : r.starter) {
                        QStringList namen;
                        for (const auto &p : s.personen)
                            namen << p.vorname + QLatin1Char(' ') + p.nachname;
                        aus << "  " << s.rang << ".  " << namen.join(QStringLiteral(" / ")) << "  " << s.club.name << "  " << s.punkte << "\n";
                    }
                }
            fertig();
        });
    } else if (was == QLatin1String("funktionaer")) {
        c.funktionaer(a(1), a(2).toInt(), [&](const EsvErgebnis<EsvLizenztraeger> &e) {
            if (gut(e.fehler)) {
                jahr(a(2).toInt(), e.jahr, e.ablehnung);
                lizenz(e.wert);
            }
            fertig();
        });
    } else if (was == QLatin1String("funktionaere")) {
        c.funktionaere(a(1).toInt(), [&](const EsvErgebnis<QList<EsvLizenztraeger>> &e) {
            if (gut(e.fehler)) {
                jahr(a(1).toInt(), e.jahr, e.ablehnung);
                for (const auto &l : e.wert)
                    lizenz(l);
            }
            fertig();
        });
    } else if (was == QLatin1String("aufstiegstabelle")) {
        c.aufstiegstabellen(a(1), a(2).toInt(), [&](const EsvErgebnis<QList<EsvAufstiegstabellen>> &e) {
            if (gut(e.fehler))
                for (const auto &t : e.wert)
                    for (const auto &tab : t.tabellen) {
                        aus << tab.startgruppen.join(QLatin1Char('/')) << " " << tab.turnierart << "\n";
                        for (const auto &k : tab.kriterien)
                            aus << "  " << k.klasse << " → " << (k.zielklasse.isEmpty() ? QStringLiteral("–") : k.zielklasse) << "  " << k.punkte
                                << " Punkte, " << k.plaetze << " Plätze bis Platz " << k.bisPlatz << (k.doppelstart ? "  (Doppelstart)" : "") << "\n";
                    }
            fertig();
        });
    } else if (was == QLatin1String("sende-ergebnis") && datei(a(2), &inhalt)) {
        c.sendeErgebnis(a(1).toInt(), inhalt, gesendet);
    } else if (was == QLatin1String("sende-ausfall") && datei(a(2), &inhalt)) {
        c.sendeAusfall(a(1).toInt(), inhalt, gesendet);
    } else if (was == QLatin1String("sende-digi") && datei(a(3), &inhalt)) {
        c.sendeWrZettelDigital(a(1).toInt(), a(2), inhalt, gesendet);
    } else if (was == QLatin1String("sende-pdf") && arg.size() > 2) {
        QList<EsvPdf> pdfs;
        for (const QString &pfad : arg.mid(2)) {
            if (!datei(pfad, &inhalt))
                return 2;
            pdfs << EsvPdf{QFileInfo(pfad).fileName(), inhalt};
        }
        c.sendeWrZettelPdf(a(1).toInt(), pdfs, gesendet);
    } else {
        err << "Unbekannte oder unvollständige Abfrage: " << was << "\n";
        return 2;
    }
    return app.exec();
}
