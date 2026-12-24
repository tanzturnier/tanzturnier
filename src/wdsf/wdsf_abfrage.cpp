// Lesende Abfragen an die WDSF-API von der Kommandozeile, zum Prüfen von
// Token und Antworten ohne die Oberfläche. Das Token kommt aus der
// Umgebungsvariable WDSF_API_KEY und nie über die Kommandozeile (sie stünde
// in der Prozessliste und im Verlauf der Shell).
//
//   WDSF_API_KEY=… wdsf_abfrage [--basis URL] <abfrage> [angaben]
//
//   pruefen                         Token prüfen
//   laender | altersgruppen
//   wettbewerbe <von> <bis>         Datum als JJJJ-MM-TT
//   wettbewerb <nummer>
//   veranstaltungen <von> <bis> [ort]   Ort genau wie bei der WDSF
//   veranstaltung <gruppe>          alle Wettbewerbe einer Veranstaltung
//   uebernahme <gruppe> [ergebnisse [wettbewerb]]   was „Aus WDSF-Datenbank …“ daraus anlegen würde
//   startliste <wettbewerb>
//   teilnehmer <nummer>
//   offizielle <wettbewerb>
//   person <MIN> | personen <name>
//   paar <kennung> | paare <name>
//   rangliste <altersgruppe> <disziplin> <division> [anzahl]
//   export-personen | export-paare  nur die Anzahl
#include "wdsfclient.h"
#include "wdsfbestand.h"
#include "wdsfimport.h"

#include "daten/regelwerkdatei.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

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
    WdsfClient c;
    if (arg.size() >= 2 && arg.at(0) == QLatin1String("--basis")) {
        QString grund;
        if (const QUrl u = wdsfBasis(arg.at(1), &grund); !u.isValid() || !c.setzeBasis(u)) {
            err << grund << "\n";
            return 2;
        }
        arg = arg.mid(2);
    }
    if (arg.isEmpty()) {
        err << "Aufruf: WDSF_API_KEY=… wdsf_abfrage [--basis URL] <abfrage> [angaben], siehe Kopf von wdsf_abfrage.cpp\n";
        return 2;
    }
    c.setzeToken(qEnvironmentVariable("WDSF_API_KEY"));
    const QString was = arg.at(0);
    const auto a = [&](int i) { return arg.value(i); };
    int ende = 0;
    // Gibt den Fehler aus und beendet; true, wenn es weitergeht.
    const auto gut = [&](const WdsfFehler &f) {
        if (f) {
            err << f.text << " [HTTP " << f.http << ", Meldung " << f.nummer << "]\n";
            ende = 1;
        }
        return !f;
    };
    const auto fertig = [&] {
        aus.flush();
        err.flush();
        QCoreApplication::exit(ende);
    };

const std::function<void(const WdsfVeranstaltungsdaten &)> zeigeUebernahme = [&](const WdsfVeranstaltungsdaten &daten) {
            WdsfImportbericht b;
            // Runden brauchen das Regelwerk; die App bettet es ein, hier kommt es aus der Datei.
            if (QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json")); f.open(QIODevice::ReadOnly)) {
                Regelwerk r;
                QString fehler;
                if (ladeRegelwerk(f.readAll(), r, &fehler))
                    registriereRegelwerk(r);
                else
                    err << fehler << "\n";
            }
            const Veranstaltung v = veranstaltungAusWdsf(daten, QStringLiteral("Probe"), &b);
            aus << QString::fromStdString(v.datumVon) << " bis " << QString::fromStdString(v.datumBis) << ": " << b.turniere
                << " Turniere, " << b.paare << " Starter, " << b.meldungen << " Meldungen, " << b.wertungsrichter << " Wertungsrichter, "
                << v.funktionaere.size() << " weitere Offizielle\n";
            for (const Turnier &t : v.turniere)
                aus << QString::fromStdString(t.datum) << "  " << QString::fromStdString(t.wdsfNummer) << "  "
                    << QString::fromStdString(t.turnierform) << " | " << QString::fromStdString(t.startgruppe) << " | "
                    << QString::fromStdString(t.turnierart) << "  " << t.meldungen.size() << " Starter, " << t.wertungsrichterIds.size()
                    << " WR, Chairperson " << (t.rollen.chairmanId ? "ja" : "nein") << "\n";
            for (const Turnier &t : v.turniere)
                for (std::size_t i = 0; i < t.runden.size(); ++i) {
                    const Runde &r = t.runden[i];
                    aus << "   " << QString::fromStdString(t.wdsfNummer) << " Runde " << i + 1 << ": "
                        << QString::fromStdString(r.bezeichnung) << " " << (istAjsRunde(r) ? "AJS" : istPlatzierungsrunde(r) ? "Plätze" : "Kreuze")
                        << ", " << r.startnummern.size() << " Starter, Kreuzvorgabe " << r.zuQualifizieren << ", weiter " << r.schnitt
                        << ", WR " << effektiveWertungsrichter(t, r).size() << ", Toleranz " << r.ajs.toleranz << "\n";
                }
            aus << b.runden << " Runden in " << b.turniereMitErgebnissen << " Turnieren, davon " << b.rundenRoh
                << " abweichend vom Rundenplan; Plätze gleich " << b.plaetzeGleich << " von " << b.plaetzeVerglichen << "\n";
            int ohneMin = 0;
            for (const Starter &st : v.starter)
                ohneMin += st.art == StarterArt::Paar && (st.partner.wdsfId.empty() || st.partnerin.wdsfId.empty());
            aus << "Paare ohne vollständige MIN: " << ohneMin << "\n";
            for (const QString &h : b.hinweise)
                aus << "Hinweis: " << h << "\n";
            fertig();
    };
        if (was == QLatin1String("pruefen")) {
        c.pruefeVerbindung([&](bool ok, const QString &text) {
            (ok ? aus : err) << text << "\n";
            ende = ok ? 0 : 1;
            fertig();
        });
    } else if (was == QLatin1String("laender")) {
        c.laender([&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfLand &l : e.wert)
                    aus << l.name << "  " << l.iso2 << (l.mitgliedsverband ? "" : "  (kein Mitgliedsverband)") << "\n";
            fertig();
        });
    } else if (was == QLatin1String("altersgruppen")) {
        c.altersgruppen([&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfAltersgruppe &g : e.wert)
                    aus << g.name << "  " << g.vonAlter << "-" << g.bisAlter << "  " << g.divisionen.join(", ") << "\n";
            fertig();
        });
    } else if (was == QLatin1String("wettbewerbe")) {
        WdsfWettbewerbFilter f;
        f.von = QDate::fromString(a(1), Qt::ISODate);
        f.bis = QDate::fromString(a(2), Qt::ISODate);
        c.wettbewerbe(f, [&](const auto &e) {
            if (gut(e.fehler)) {
                for (const WdsfWettbewerb &w : e.wert)
                    aus << w.id << "  " << w.datum.toString(Qt::ISODate) << "  " << w.status << "  " << w.name << "\n";
                aus << e.wert.size() << " Wettbewerbe\n";
            }
            fertig();
        });
    } else if (was == QLatin1String("bestand")) {
        // bestand <datei>: ganzen Bestand herunterladen und ablegen
        auto *lader = new WdsfBestandLader(&c, &c);
        QObject::connect(lader, &WdsfBestandLader::fortschritt, [&](const QString &t) { aus << t << "\n"; aus.flush(); });
        QObject::connect(lader, &WdsfBestandLader::fertig, [&, lader](bool ok, const QString &fehler) {
            QString grund;
            if (!ok)
                aus << "Fehler: " << fehler << "\n";
            else if (!speichereWdsfBestand(lader->bestand(), a(1), &grund))
                aus << grund << "\n";
            else
                aus << lader->bestand().personen.size() << " Personen, " << lader->bestand().paare.size() << " Paare, gültig bis "
                    << lader->bestand().gueltigBis().toString(Qt::ISODate) << ", Datei " << QFileInfo(a(1)).size() / 1024 << " KB\n";
            fertig();
        });
        lader->lade();
    } else if (was == QLatin1String("lizenzen")) {
        // lizenzen <gruppe> <datei>|online: Starter und Offizielle der Veranstaltung prüfen
        auto *lader = new WdsfVeranstaltungslader(c, &c);
        WdsfGruppe g;
        g.id = a(1).toInt();
        QObject::connect(lader, &WdsfVeranstaltungslader::fehlgeschlagen, [&](const QString &text) {
            aus << "Fehler: " << text << "\n";
            fertig();
        });
        QObject::connect(lader, &WdsfVeranstaltungslader::wettbewerbeGeladen,
                         [&, lader, g](const QList<WdsfWettbewerb> &l) { lader->ladeDaten(g, l, {}); });
        QObject::connect(lader, &WdsfVeranstaltungslader::datenGeladen, [&](const WdsfVeranstaltungsdaten &daten) {
            static Veranstaltung v;
            v = veranstaltungAusWdsf(daten, QStringLiteral("Probe"));
            const auto zeige = [&](const WdsfBestand &b) {
                const WdsfLizenzpruefung p = pruefeWdsfLizenzen(v, {}, b);
                for (const WdsfLizenzbefund &f : p.befunde)
                    if (f.stufe != WdsfBefundstufe::InOrdnung)
                        aus << (f.stufe == WdsfBefundstufe::Fehler ? "FEHLER  " : "Hinweis ") << f.turnierId << " " << f.rolle << " "
                            << f.startnummer << " " << f.wer << ": " << f.texte.join(QStringLiteral(" | ")) << "\n";
                aus << p.geprueft << " geprüft, " << p.fehler << " Fehler, " << p.hinweise << " Hinweise, " << p.vorschlaege
                    << " Vorschläge, " << p.teams << " Teams ungeprüft\n";
                fertig();
            };
            if (a(2) == QLatin1String("online")) {
                auto *abruf = new WdsfLizenzabruf(&c, &c);
                QObject::connect(abruf, &WdsfLizenzabruf::fertig, [&, abruf, zeige](bool ok, const QString &fehler) {
                    if (!ok)
                        aus << "Fehler: " << fehler << "\n";
                    aus << abruf->bestand().personen.size() << " Personen, " << abruf->bestand().paare.size() << " Paare abgefragt\n";
                    zeige(abruf->bestand());
                });
                abruf->lade(v, {});
            } else {
                WdsfBestand b;
                QString grund;
                if (!ladeWdsfBestand(b, a(2), &grund))
                    aus << "Bestand nicht lesbar: " << grund << "\n";
                zeige(b);
            }
        });
        lader->ladeWettbewerbe(g);
    } else if (was == QLatin1String("veranstaltungen")) {
        c.gruppen(a(3), QDate::fromString(a(1), Qt::ISODate), QDate::fromString(a(2), Qt::ISODate), [&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfGruppe &g : e.wert)
                    aus << g.id << "  " << g.von.toString(Qt::ISODate) << " bis " << g.bis.toString(Qt::ISODate) << "  " << g.ort << " ("
                        << g.land << ")\n";
            fertig();
        });
    } else if (was == QLatin1String("veranstaltung")) {
        WdsfWettbewerbFilter f;
        f.gruppe = a(1).toInt();
        c.wettbewerbe(f, [&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfWettbewerb &w : e.wert)
                    aus << w.id << "  " << w.datum.toString(Qt::ISODate) << "  " << w.altersgruppe << " " << w.disziplin << " "
                        << w.division << "  " << w.art << "  " << w.status << "\n";
            fertig();
        });
    } else if (was == QLatin1String("uebernahme") && a(1) == QLatin1String("wettbewerb")) {
        // uebernahme wettbewerb <nummer>: ein einzelner Wettbewerb mit Ergebnissen, ohne Veranstaltung
        c.wettbewerb(a(2).toInt(), [&](const auto &e) {
            if (!gut(e.fehler))
                return fertig();
            auto *lader = new WdsfVeranstaltungslader(c, &c);
            QObject::connect(lader, &WdsfVeranstaltungslader::fehlgeschlagen, [&](const QString &text) {
                aus << "Fehler: " << text << "\n";
                fertig();
            });
            QObject::connect(lader, &WdsfVeranstaltungslader::datenGeladen, [&](const WdsfVeranstaltungsdaten &daten) { zeigeUebernahme(daten); });
            WdsfUebernahme alles;
            alles.ergebnisse = true;
            lader->ladeDaten({}, {e.wert}, alles);
        });
    } else if (was == QLatin1String("uebernahme")) {
        auto *lader = new WdsfVeranstaltungslader(c, &c);
        WdsfGruppe g;
        g.id = a(1).toInt();
        QObject::connect(lader, &WdsfVeranstaltungslader::fehlgeschlagen, [&](const QString &text) {
            aus << "Fehler: " << text << "\n";
            fertig();
        });
        QObject::connect(lader, &WdsfVeranstaltungslader::wettbewerbeGeladen, [&, lader, g](const QList<WdsfWettbewerb> &l) {
            WdsfUebernahme alles;
            alles.ergebnisse = a(2) == QLatin1String("ergebnisse");
            lader->ladeDaten(g, a(3).isEmpty() ? l : [&] {
                QList<WdsfWettbewerb> nur;
                for (const WdsfWettbewerb &w : l)
                    if (w.id == a(3).toInt())
                        nur << w;
                return nur;
            }(), alles);
        });
        QObject::connect(lader, &WdsfVeranstaltungslader::datenGeladen, [&](const WdsfVeranstaltungsdaten &daten) { zeigeUebernahme(daten); });
        lader->ladeWettbewerbe(g);
    } else if (was == QLatin1String("wettbewerb")) {
        c.wettbewerb(a(1).toInt(), [&](const auto &e) {
            if (gut(e.fehler)) {
                const WdsfWettbewerb &w = e.wert;
                aus << w.id << "  " << w.name << "\n"
                    << w.datum.toString(Qt::ISODate) << "  " << w.ort << " (" << w.land << ")\n"
                    << w.altersgruppe << " " << w.disziplin << " " << w.division << ", Status " << w.status << ", Koeffizient "
                    << w.koeffizient << "\n";
            }
            fertig();
        });
    } else if (was == QLatin1String("startliste")) {
        c.teilnehmerliste(a(1).toInt(), [&](const auto &e) {
            if (gut(e.fehler)) {
                for (const WdsfTeilnehmer &t : e.wert)
                    aus << t.id << "  Nr. " << t.startnummer << "  " << t.land << "  " << t.status << "  " << t.name << "\n";
                aus << e.wert.size() << " Teilnehmer\n";
            }
            fertig();
        });
    } else if (was == QLatin1String("teilnehmer")) {
        c.teilnehmer(a(1).toInt(), [&](const auto &e) {
            if (gut(e.fehler)) {
                const WdsfTeilnehmer &t = e.wert;
                aus << t.id << "  Nr. " << t.startnummer << "  " << t.name << " (" << t.land << "), " << t.status << ", Platz " << t.platz
                    << ", Paar " << t.paarId << "\n";
                for (const WdsfAthlet &p : t.athleten)
                    aus << "  " << p.min << "  " << p.vorname << " " << p.nachname << "\n";
                for (const WdsfRunde &r : t.runden)
                    aus << "  Runde " << r.name << ": " << r.taenze.size() << " Tänze\n";
            }
            fertig();
        });
    } else if (was == QLatin1String("offizielle")) {
        c.offizielleGanz(a(1).toInt(), [&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfOffizieller &o : e.wert)
                    aus << o.id << "  " << o.kennung.leftJustified(3) << o.aufgabe.leftJustified(13) << o.min << "  " << o.name << " ("
                        << o.land << ")\n";
            fertig();
        });
    } else if (was == QLatin1String("person")) {
        c.person(a(1).toInt(), [&](const auto &e) {
            if (gut(e.fehler)) {
                const WdsfPerson &p = e.wert;
                aus << p.min << "  " << p.name << "  " << p.land << "  " << p.altersgruppe << "\n";
                for (const WdsfLizenz &l : p.lizenzen)
                    aus << "  " << l.art << " " << l.division << ": " << l.status << " bis " << l.gueltigBis.toString(Qt::ISODate) << "\n";
            }
            fertig();
        });
    } else if (was == QLatin1String("personen")) {
        WdsfPersonenFilter f;
        f.name = a(1);
        c.personen(f, [&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfPerson &p : e.wert)
                    aus << p.min << "  " << p.land << "  " << p.name << "  " << p.aktivesPaar << "\n";
            fertig();
        });
    } else if (was == QLatin1String("paar")) {
        c.paar(a(1), [&](const auto &e) {
            if (gut(e.fehler))
                aus << e.wert.id << "  " << e.wert.name << "  " << e.wert.land << "  " << e.wert.status << "  " << e.wert.minHerr << " + "
                    << e.wert.minDame << "\n";
            fertig();
        });
    } else if (was == QLatin1String("paare")) {
        WdsfPaarFilter f;
        f.name = a(1);
        c.paare(f, [&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfPaar &p : e.wert)
                    aus << p.id << "  " << p.land << "  " << p.altersgruppe << "  " << p.name << "\n";
            fertig();
        });
    } else if (was == QLatin1String("rangliste")) {
        WdsfRanglistenFilter f{a(1), a(2), a(3), {}, {}, a(4).toInt(), {}};
        c.rangliste(f, [&](const auto &e) {
            if (gut(e.fehler))
                for (const WdsfRanglistenplatz &p : e.wert)
                    aus << p.platz << ".  " << p.punkte << "  " << p.land << "  " << p.name << "\n";
            fertig();
        });
    } else if (was == QLatin1String("export-personen")) {
        c.personenExport({}, [&](const auto &e) {
            if (gut(e.fehler))
                aus << e.wert.size() << " Personen\n";
            fertig();
        });
    } else if (was == QLatin1String("export-paare")) {
        c.paareExport([&](const auto &e) {
            if (gut(e.fehler))
                aus << e.wert.size() << " Paare\n";
            fertig();
        });
    } else {
        err << "Unbekannte Abfrage: " << was << "\n";
        return 2;
    }
    return app.exec();
}
