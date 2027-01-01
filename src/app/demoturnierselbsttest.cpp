// Selbsttest-Schritt „Demo-Veranstaltung anlegen“ (demoturnier.h): Die Startseite
// legt die Demo in den Veranstaltungsordner, das Fenster öffnet sie ohne
// Rückfrage, die laufenden und die kommenden Turniere lassen sich mit den
// Hilfen des Testmodus weiterführen. Mit Bildpfad: Bildschirmfotos.
#include "checkin.h"
#include "ablaufseite.h"
#include "auswahl.h"
#include "demoturnier.h"
#include "flaggen.h"
#include "druckoptionen.h"
#include "hauptfenster.h"
#include "turnierfenster.h"
#include "uebersicht.h"
#include "videoausgabe.h"
#include "zeitplanseite.h"

#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/ajs.h"
#include "kern/kombiniert.h"
#include "kern/planregeln.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "kern/trickbegrenzung.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QSet>
#include <QLabel>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>

#include <algorithm>
#include <functional>

namespace tz {

// `bildpfad`: Dateiname zu einem Bildnamen; leer = keine Fotos.
void demoturniertagTest(Hauptfenster &f, const std::function<QString(const QString &)> &bildpfad,
                        const std::function<void(bool, const QString &)> &pruefe)
{
    auto foto = [&](QWidget &w, const char *name) {
        if (!bildpfad)
            return;
        for (int i = 0; i < 5; ++i)
            QApplication::processEvents();
        w.grab().save(bildpfad(QString::fromLatin1(name)));
    };
    qInfo("Demo-Veranstaltung mitten im Turniertag");
    const QDateTime jetzt(QDate(2027, 3, 13), QTime(14, 3));
    const std::string uhr = jetzt.toString(Qt::ISODate).toStdString();

    // Zu jeder Uhrzeit ohne Stocken, auch kurz nach Mitternacht (der Tag beginnt nie am Vortag).
    QStringList bericht;
    for (const QTime &zeit : {QTime(0, 5), QTime(1, 30), QTime(3, 0), QTime(9, 15), QTime(23, 55)}) {
        const Veranstaltung v = laufendeDemoVeranstaltung(QDateTime(jetzt.date(), zeit), &bericht);
        const auto laeuft = std::ranges::count(v.turniere, Ablaufzustand::Laeuft, [](const Turnier &t) { return t.ablauf.zustand; });
        if (laeuft != 2 || !pruefeZeitplan(v).empty())
            bericht << QStringLiteral("%1: %2 laufende Turniere, %3 Abweichungen im Zeitplan")
                           .arg(zeit.toString(QStringLiteral("HH:mm"))).arg(laeuft).arg(pruefeZeitplan(v).size());
        for (const Zeitplantag &tag : v.zeitplan.tage)
            if (tag.tag != v.datumVon)
                bericht << QStringLiteral("%1: Zeitplan am falschen Tag").arg(zeit.toString(QStringLiteral("HH:mm")));
    }
    pruefe(bericht.isEmpty(), QStringLiteral("Demo-Turniertag: zu jeder Uhrzeit zwei laufende Turniere, Zeitplan passt %1").arg(bericht.join(u'|')));

    // Über die Startseite: Datei im Ordner, geöffnet ohne Rückfrage.
    QTemporaryDir tmp;
    f.setzeVeranstaltungsordner(QDir(tmp.path()).filePath(QStringLiteral("Veranstaltungen")), false);
    f.zeigeAuswahl();
    AuswahlSeite *a = f.auswahlSeite();
    QString fehler;
    const QString pfad = a->demoVeranstaltung(jetzt, &fehler);
    const QString zweite = a->demoVeranstaltung(jetzt, &fehler);
    pruefe(a->knopfDemo()->isVisibleTo(a) && !pfad.isEmpty() && !zweite.isEmpty() && pfad != zweite && a->eintraege().size() == 2
               && a->eintraege()[0].titel == QStringLiteral("Test: Demo-Turniertag") && a->eintraege()[0].turniere == 15,
           QStringLiteral("Startseite: „Demo-Veranstaltung anlegen“ legt die Datei in den Ordner, ein zweites Mal daneben %1").arg(fehler));
    f.resize(1360, 860);
    foto(f, "demotag-startseite");
    QStringList meldungen;
    f.setzeRegelwerkMeldung([&](const QString &, const QString &text) { meldungen << text; });
    f.uebersichtSeite()->setzeJetzt(jetzt);
    f.zeitplanSeite()->setzeUhr([uhr] { return uhr; });
    const bool offen = f.oeffneVeranstaltungsdatei(pfad, &fehler);
    f.setzeRegelwerkMeldung({});
    pruefe(offen && meldungen.isEmpty() && istTestveranstaltung(f.veranstaltung()),
           QStringLiteral("Demo geöffnet, ohne Rückfrage zum Regelwerk, Testmodus eingeschaltet %1 %2").arg(fehler, meldungen.join(u'|')));
    if (!offen)
        return;

    const Veranstaltung &v = f.veranstaltung();
    auto index = [&](const char *form, const char *gruppe, const char *klasse, const char *art) {
        for (std::size_t i = 0; i < v.turniere.size(); ++i) {
            const Turnier &t = v.turniere[i];
            if (t.turnierform == form && t.startgruppe == gruppe && t.startklasse == klasse && t.turnierart == art)
                return static_cast<int>(i);
        }
        return -1;
    };
    const int hgrB = index("OT", "Hauptgruppe", "B", "Standard"), hgrA = index("OT", "Hauptgruppe", "A", "Standard");
    const int hgrD = index("OT", "Hauptgruppe", "D", "Standard"), zehn = index("LM", "Hauptgruppe", "S", "Kombination");
    const int liga = index("LT", "Hauptgruppe", "Regionalliga", "Latein"), wm = index("WDSF WM", "Adult", "", "Latein");
    const int offenLatein = index("WDSF World Open", "Adult", "", "Latein"), offenStandard = index("WDSF World Open", "Adult", "", "Standard");
    const int tenDance = index("WDSF Open", "Adult", "", "Kombination"), youth = index("WDSF Open", "Youth", "", "Latein");
    const bool alle = std::min({hgrB, hgrA, hgrD, zehn, liga, wm, offenLatein, offenStandard, tenDance, youth}) >= 0;
    pruefe(alle, QStringLiteral("Demo: Einzel TSO und WDSF, kombiniert, Formation, 10 Tänze, absolute Wertung vorhanden"));
    if (!alle)
        return;
    auto turnier = [&](int i) -> const Turnier & { return v.turniere[static_cast<std::size_t>(i)]; };
    {
        const Turnier &d = turnier(hgrD), &l = turnier(offenLatein);
        const bool ajs = l.runden.size() == 3 && !istAjsRunde(l.runden[0]) && istAjsRunde(l.runden[1]) && istAjsRunde(l.runden[2])
                         && werteAjsRunde(l, l.runden[2]).auswertbar;
        pruefe(d.ablauf.zustand == Ablaufzustand::Abgeschlossen && platzierungAusgewertet(d) && !d.siegerehrungIst.ende.empty()
                   && l.ablauf.zustand == Ablaufzustand::Abgeschlossen && ajs,
               QStringLiteral("Demo: Hauptgruppe D und World Open Latein abgeschlossen, dort Halbfinale und Finale absolut gewertet"));
    }
    {
        const Turnier &b = turnier(hgrB), &s = turnier(offenStandard);
        const Runde &zr = b.runden.back(), &hf = s.runden.back();
        const auto teil = teilergebnisse(v, b);
        pruefe(b.ablauf.zustand == Ablaufzustand::Laeuft && b.ablauf.schritt == Ablaufschritt::Wertung && b.runden.size() == 2
                   && !zr.erfassteZettel.empty() && zr.erfassteZettel.size() < effektiveWertungsrichter(b, zr).size()
                   && !zr.istzeiten.empty() && zr.beendet.empty() && b.kombination.gesetzt() && turnier(hgrA).meldungen.empty()
                   && fuehrendesTurnier(v, turnier(hgrA)) == &b && teil.size() == 2,
               QStringLiteral("Demo Fläche A: Hauptgruppe B / A kombiniert, Zwischenrunde läuft, %1 von %2 Zetteln erfasst")
                   .arg(zr.erfassteZettel.size()).arg(effektiveWertungsrichter(b, zr).size()));
        const std::size_t voll = hf.startnummern.size() * effektiveTaenze(s, hf).size() * effektiveWertungsrichter(s, hf).size();
        pruefe(s.ablauf.zustand == Ablaufzustand::Laeuft && s.ablauf.schritt == Ablaufschritt::Wertung && s.runden.size() == 3
                   && istAjsRunde(hf) && istAuswahlrunde(hf) && !hf.ajs.wertungen.empty() && hf.ajs.wertungen.size() < voll
                   && ajsMitSkating(hf.ajs.regeln) && hf.ajs.kriterien == 1 && hf.ajs.gruppen.size() == 1,
               QStringLiteral("Demo Fläche B: World Open Standard im Halbfinale mit absoluter Wertung, %1 von %2 Werten erfasst")
                   .arg(hf.ajs.wertungen.size()).arg(voll));
    }
    // Junioren II B / Jugend B Latein, gemeinsam getanzt und fertig: Urkunden und Video nennen je Turnier dessen Plätze.
    for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
        const Turnier &t = turnier(ti);
        const Turnier *fuehrend = t.kombination.gesetzt() ? &t : fuehrendesTurnier(v, t);
        if (!fuehrend || fuehrend->ablauf.zustand != Ablaufzustand::Abgeschlossen)
            continue;
        const auto teile = teilergebnisse(v, *fuehrend);
        const Teilergebnis *te = teilergebnisVon(teile, t.id);
        QStringList soll, urkunde, video;
        if (te)
            for (const Teilzeile &z : te->zeilen) {
                if (z.turnier.ohnePlatz())
                    continue;
                const QString nr = QString::number(z.startnummer) + u':';
                soll << nr + QString::fromStdString(platzText(z.turnier));
                urkunde << nr + urkundenWerte(v, ti, z.startnummer, 0, DruckSprache::Deutsch).value(QStringLiteral("platz"));
            }
        Videowahl w;
        w.turnier = ti;
        w.bild = Videobild::Ergebnis;
        for (int seiten = 1; w.seite < seiten; ++w.seite) {
            const Videoszene sz = baueVideoszene(v, w);
            seiten = std::max(1, sz.seiten);
            for (const Videozeile &z : sz.zeilen)
                if (z.rang != kOhnePlatz)
                    video << z.nummer + u':' + z.links;
        }
        for (QStringList *l : {&soll, &urkunde, &video})
            l->sort();
        pruefe(!soll.isEmpty() && urkunde == soll && video == soll,
               QStringLiteral("Demo: %1 (gemeinsam getanzt) mit eigenen Plätzen auf Urkunden und Video: %2 | %3 | %4")
                   .arg(videoTurnierName(t), soll.join(u' '), urkunde.join(u' '), video.join(u' ')));
    }
    {
        const Zeitplanprognose prognose = berechnePrognose(v, v.datumVon, uhr);
        const auto laeuft = std::ranges::count(prognose.zeiten, Prognosezeit::Stand::Laeuft, &Prognosezeit::stand);
        const auto beendet = std::ranges::count(prognose.zeiten, Prognosezeit::Stand::Beendet, &Prognosezeit::stand);
        const bool bekannt = prognose.flaechen.size() == 2 && prognose.flaechen[0].bekannt && prognose.flaechen[1].bekannt;
        int anwesend = 0, gemeldet = 0;
        for (int i : {zehn, liga, youth, tenDance, wm})
            for (const Meldung &m : turnier(i).meldungen) {
                ++gemeldet;
                anwesend += m.anwesenheit == Anwesenheit::Anwesend;
            }
        const Befundzahl befunde = zaehleBefunde(pruefePlanregeln(v));
        QStringList welche;
        for (const Regelergebnis &r : pruefePlanregeln(v))
            for (const Planbefund &b : r.befunde)
                welche << QStringLiteral("Turnier %1: %2").arg(b.turnierId).arg(QString::fromStdString(b.text));
        pruefe(!abweichendVomVeroeffentlichten(v) && befunde.verstoesse == 0 && befunde.hinweise == 0,
               QStringLiteral("Demo: Zeitplan wie veröffentlicht, keine Verstöße oder Hinweise der Planregeln (%1/%2) %3")
                   .arg(befunde.verstoesse).arg(befunde.hinweise).arg(welche.join(QStringLiteral("; "))));
        pruefe(!v.zeitplan.veroeffentlichtUm.empty() && laeuft == 2 && beendet >= 20 && bekannt && pruefeZeitplan(v).empty()
                   && anwesend > 10 && anwesend < gemeldet && !v.zahlungen.empty() && !v.wrCheckin.empty(),
               QStringLiteral("Demo: Zeitplan veröffentlicht, je Fläche ein laufender Block (Verspätung A %1 min, B %2 min), "
                              "kommende Turniere teils eingecheckt (%3 von %4), Startgeld gebucht")
                   .arg(bekannt ? prognose.flaechen[0].minuten : -99).arg(bekannt ? prognose.flaechen[1].minuten : -99)
                   .arg(anwesend).arg(gemeldet));
    }
    if (bildpfad) {
        f.resize(1360, 860);
        f.zeigeSeite(Seitenart::Uebersicht);
        foto(f, "demotag-uebersicht");
        f.zeigeSeite(Seitenart::Zeitplan);
        foto(f, "demotag-zeitplan");
    }

    // Weiterführen mit den Hilfen des Testmodus: laufende Runden füllen, kommende Turniere bis zur Endrunde.
    QStringList halt;
    auto fenster = [&](int i) {
        TurnierFenster *tf = f.oeffneTurnierfenster(i);
        AblaufSeite *s = tf->ablauf();
        s->setzeRueckfrage([](const QString &, const QString &) { return true; });
        s->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
        s->setzeMeldung([&halt, i](const QString &, const QString &text) { halt << QStringLiteral("%1: %2").arg(i).arg(text); });
        s->setzeUhr([uhr] { return uhr; });
        tf->waehleReiter(0);
        QApplication::processEvents();
        return tf;
    };
    {
        TurnierFenster *tf = fenster(hgrB);
        tf->resize(1280, 860);
        foto(*tf, "demotag-zwischenrunde");
        const bool knopf = tf->ablauf()->zufallKnopf()->isVisibleTo(tf->ablauf());
        tf->ablauf()->fuelleZufaellig();
        const bool weiter = tf->ablauf()->weiter();
        pruefe(knopf && weiter && turnier(hgrB).ablauf.schritt == Ablaufschritt::Qualifikation,
               QStringLiteral("Demo weiterführen: laufende Zwischenrunde zufällig gefüllt, weiter zur Qualifikation %1").arg(halt.join(u'|')));
        f.schliesseTurnierfenster();
    }
    for (const auto &[i, name] : {std::pair(offenStandard, "World Open Standard (Halbfinale läuft)"), std::pair(zehn, "Hauptgruppe S, 10 Tänze"),
                                  std::pair(liga, "Formation Regionalliga"), std::pair(tenDance, "WDSF Ten Dance"),
                                  std::pair(wm, "WDSF-Weltmeisterschaft Formation"), std::pair(youth, "WDSF Open Youth")}) {
        halt.clear();
        TurnierFenster *tf = fenster(i);
        if (i == offenStandard) {
            tf->resize(1280, 860);
            foto(*tf, "demotag-halbfinale-ajs");
            const QString kopf = tf->ablauf()->kopf()->text();
            pruefe(kopf.startsWith(QStringLiteral("Adult Standard (WDSF World Open) – Halbfinale (")),
                   QStringLiteral("Demo: Ablauf nennt Turnierform und Halbfinale (%1)").arg(kopf));

            // Reiter der laufenden Runde: die ganze Arbeitsansicht; frühere AJS-Runde: ihr Ergebnis.
            const int hf = turnier(i).ablauf.runde;
            tf->zeigeRunde(hf);
            QApplication::processEvents();
            foto(*tf, "demotag-reiter-halbfinale");
            pruefe(tf->ablauf()->isVisibleTo(tf) && !tf->runden()->isVisibleTo(tf) && tf->ablauf()->ajsStand()->isVisibleTo(tf)
                       && tf->ablauf()->ajsStand()->rowCount() > 0,
                   QStringLiteral("Rundenreiter: laufende AJS-Runde zeigt Stand und Erfassung"));
            tf->zeigeRunde(hf - 1);
            QApplication::processEvents();
            foto(*tf, "demotag-reiter-viertelfinale");
            pruefe(tf->runden()->isVisibleTo(tf) && !tf->ablauf()->isVisibleTo(tf),
                   QStringLiteral("Rundenreiter: frühere Runde zeigt ihre Wertung und Auswertung"));
            tf->zeigeRunde(hf);
        }
        const bool durch = tf->ablauf()->laufeBisEndrunde();
        const Turnier &t = turnier(i);
        pruefe(durch && !t.runden.empty() && istPlatzierungsrunde(t.runden.back()) && t.ablauf.schritt == Ablaufschritt::Wertung,
               QStringLiteral("Demo weiterführen: %1 in einem Zug bis zur Endrunde (%2 Runden) %3")
                   .arg(QString::fromUtf8(name)).arg(t.runden.size()).arg(halt.join(u'|')));
        if (i == offenStandard) {
            QApplication::processEvents();
            const QString text = tf->reiter()->tabText(tf->reiter()->currentIndex());
            pruefe(text.startsWith(QStringLiteral("● Endrunde")) && tf->ablauf()->isVisibleTo(tf),
                   QStringLiteral("Rundenreiter: Ablauf nimmt den Reiter zur nächsten Runde mit (%1)").arg(text));
            foto(*tf, "demotag-reiter-endrunde");
            const int hf = t.ablauf.runde - 1;
            const Runde &davorRunde = t.runden[static_cast<std::size_t>(hf)];
            tf->zeigeRunde(hf);
            QApplication::processEvents();
            foto(*tf, "demotag-reiter-halbfinale-fertig");
            const QTableWidget *erg = tf->runden()->ajsErgebnis();
            int weiter = 0;
            for (int z = 0; z < erg->rowCount(); ++z)
                weiter += erg->item(z, erg->columnCount() - 1)->text() == QStringLiteral("✓");
            pruefe(istAjsRunde(davorRunde) && erg->isVisibleTo(tf) && erg->rowCount() == static_cast<int>(davorRunde.startnummern.size())
                       && !erg->item(0, 2)->text().isEmpty() && weiter == static_cast<int>(t.runden[static_cast<std::size_t>(hf) + 1].startnummern.size()),
                   QStringLiteral("Rundenreiter: frühere AJS-Runde zeigt Ergebnis mit Paaren und wer weiterkam (%1 von %2)").arg(weiter).arg(erg->rowCount()));
            tf->waehleReiter(0);
            pruefe(solofolgenGelost(t, t.runden.back()) && hatSolotaenze(t, t.runden.back()),
                   QStringLiteral("Demo: Finale der World Open mit zwei Solotänzen, je Solotanz eine Startfolge gelost"));
            tf->ablauf()->zurueck();
            QApplication::processEvents();
            foto(*tf, "demotag-solofinale");
            const Dokument folgen = erzeuge(v, {Liste::AuslosungGruppen, i, t.ablauf.runde});
            if (bildpfad)
                speicherePdf(folgen, QFileInfo(bildpfad(QStringLiteral("demotag-solofolge"))).dir().filePath(QStringLiteral("demotag-solofolge.pdf")));
            // Von Hand: im ersten Solotanz das erste Paar einen Platz nach hinten.
            const std::vector<int> vorher = solofolge(t, t.runden.back(), 1), zweiter = solofolge(t, t.runden.back(), 3);
            druckoptionenAbfangen() = [&](QDialog &d) {
                foto(d, "demotag-solofolge-dialog");
                auto *liste = d.findChild<QListWidget *>(QStringLiteral("solofolge0"));
                for (QPushButton *b : liste ? liste->parentWidget()->findChildren<QPushButton *>() : QList<QPushButton *>{})
                    if (b->text() == AblaufSeite::tr("Später"))
                        b->click();
                return liste != nullptr;
            };
            tf->ablauf()->folgeKnopf()->click();
            druckoptionenAbfangen() = {};
            std::vector<int> soll = vorher;
            std::swap(soll[0], soll[1]);
            pruefe(folgen.fehler.isEmpty() && folgen.abschnitte.size() == 2 && solofolge(t, t.runden.back(), 1) == soll
                       && solofolge(t, t.runden.back(), 3) == zweiter && t.runden.back().auslosung.herkunft == Losherkunft::VonHand,
                   QStringLiteral("Demo: Startfolge der Solotänze gedruckt und von Hand geändert"));
            Videowahl bild;
            bild.bild = Videobild::Einteilung;
            bild.turnier = i;
            bild.runde = t.ablauf.runde;
            bild.tanz = 1;
            const Videoszene szene = baueVideoszene(v, bild);
            bild.tanz = 0;
            const Videoszene gruppentanz = baueVideoszene(v, bild);
            pruefe(szene.zeilen.size() == static_cast<qsizetype>(soll.size()) && szene.titel.contains(AblaufSeite::tr("Tango")) && gruppentanz.zeilen.isEmpty(),
                   QStringLiteral("Demo: Videoausgabe zeigt die Startfolge des Solotanzes, zum Gruppentanz keine (%1)").arg(szene.titel));
            tf->ablauf()->zurueck();
            const QString davor = tf->reiter()->tabText(tf->reiter()->currentIndex());
            tf->waehleReiter(0);
            pruefe(davor.startsWith(QStringLiteral("● Halbfinale")) && tf->ablauf()->isVisibleTo(tf),
                   QStringLiteral("Rundenreiter: „Zurück“ führt zum Reiter der Runde davor (%1)").arg(davor));
        }
        if (i == liga && durch) { // Trickbegrenzung (TSO G I 8.3.1) im Dialog: Probe verwarnen, Finale disqualifizieren, beides zurücknehmen
            AblaufSeite *seite = tf->ablauf();
            Turnier &lt = const_cast<Turnier &>(t);
            const int ri = t.ablauf.runde, nr = t.runden[static_cast<std::size_t>(ri)].startnummern.front();
            const auto dq = [&] { return std::ranges::count(disqualifizierte(t), nr) == 1; };
            const auto dialog = [&](int ort, bool zurueck, int vorschlag) { // vorschlag: 0 Verwarnung, 1 Disqualifikation
                bool passt = false;
                druckoptionenAbfangen() = [&](QDialog &d) {
                    const auto wahl = d.findChildren<QComboBox *>();
                    if (wahl.size() != 3)
                        return false;
                    wahl[0]->setCurrentIndex(wahl[0]->findData(ort));
                    wahl[1]->setCurrentIndex(wahl[1]->findData(nr));
                    passt = wahl[2]->currentIndex() == vorschlag && wahl[2]->isEnabled() == (ort != kTrickProbe);
                    foto(d, ort == kTrickProbe ? "trickbegrenzung-probe" : "trickbegrenzung-finale");
                    for (QPushButton *b : d.findChildren<QPushButton *>())
                        if (b->text() == (zurueck ? AblaufSeite::tr("Vermerk zurücknehmen") : AblaufSeite::tr("Vermerken")) && b->isEnabled() && b->isVisibleTo(&d)) {
                            b->click();
                            return d.result() == QDialog::Accepted;
                        }
                    return false;
                };
                seite->trickAktion()->trigger();
                druckoptionenAbfangen() = {};
                return passt;
            };
            const auto vermerkeVorher = t.ablauf.vermerke;
            const bool sichtbar = seite->trickAktion()->isVisible();
            const bool probe = dialog(kTrickProbe, false, 0) && t.trickProbe.size() == 1 && !dq();
            const bool finale = dialog(ri, false, 1) && dq() && t.runden[static_cast<std::size_t>(ri)].trickvermerke.size() == 1;
            const bool weg = dialog(ri, true, 1) && !dq() && dialog(kTrickProbe, true, 0) && t.trickProbe.empty();
            pruefe(sichtbar && probe && finale && weg && t.ablauf.vermerke.size() == vermerkeVorher.size() + 4,
                   QStringLiteral("Ablauf: Trickbegrenzung – Probe verwarnt, im Finale Disqualifikation vorgeschlagen, beides zurückgenommen (%1%2%3%4)")
                       .arg(sichtbar).arg(probe).arg(finale).arg(weg));
            lt.ablauf.vermerke = vermerkeVorher;
        }
        f.schliesseTurnierfenster();
    }
    // Runden ohne „Turnier beginnen“ (Import, alte Datei): Der Knopf „Zurück“ führt bis zur Prüfung vor dem Start.
    {
        Turnier &t = const_cast<Turnier &>(turnier(liga));
        const Turnierablauf vorher = t.ablauf;
        t.ablauf = {};
        TurnierFenster *tf = f.oeffneTurnierfenster(liga);
        QApplication::processEvents();
        const bool anfang = t.ablauf.schritt == Ablaufschritt::Wertung;
        bool checkin = false;
        int klicks = 0;
        for (; klicks < 30 && tf->ablauf()->zurueckKnopf()->isEnabled(); ++klicks) {
            tf->ablauf()->zurueckKnopf()->click();
            QApplication::processEvents();
            if (t.ablauf.schritt == Ablaufschritt::Checkin) {
                checkin = tf->ablauf()->isVisibleTo(tf);
                foto(*tf, "zurueck-bis-checkin");
            }
        }
        pruefe(anfang && checkin && t.ablauf.schritt == Ablaufschritt::Pruefung && tf->ablauf()->isVisibleTo(tf),
               QStringLiteral("Ablauf: „Zurück“ führt ohne begonnenen Ablauf bis zur Prüfung vor dem Start (%1 Klicks)").arg(klicks));
        f.schliesseTurnierfenster();
        t.ablauf = vorher;
    }
    // Prüfung vor dem Start: Wertungsgericht untereinander, WDSF mit Land, DTV mit Verein und
    // Landesverband; zehn Wertungsrichter bei der Formations-WM sind kein Fehler (auch Fassung 2026).
    {
        Veranstaltung &w = const_cast<Veranstaltung &>(v);
        QSet<int> zeilen; // Höhe der Auswahl „anwesend“ je Wertungsrichter
        const auto pruefseite = [&](int i, const char *name) {
            Turnier &t = w.turniere[static_cast<std::size_t>(i)];
            t.runden.clear();
            t.ablauf = {};
            TurnierFenster *tf = f.oeffneTurnierfenster(i);
            tf->resize(1200, 760);
            QApplication::processEvents();
            foto(*tf, name);
            zeilen.clear();
            for (int id : t.wertungsrichterIds)
                if (const QComboBox *c = tf->ablauf()->wrListe(Ablaufschritt::Pruefung)->auswahl(id); c && c->isVisibleTo(tf))
                    zeilen.insert(c->mapTo(tf, QPoint()).y());
            QString text;
            for (const QLabel *l : tf->ablauf()->findChildren<QLabel *>())
                if (l->isVisibleTo(tf))
                    text += l->text() + u'\n';
            f.schliesseTurnierfenster();
            return text;
        };
        const auto richter = [&](int i, int nr) -> Wertungsrichter & {
            const int id = turnier(i).wertungsrichterIds[static_cast<std::size_t>(nr)];
            return *std::ranges::find(w.wertungsrichter, id, &Wertungsrichter::id);
        };
        const auto zelle = [](const QString &x) { return u'\n' + x + u'\n'; }; // jede Spalte ein Feld
        w.regelwerk.wdsf = "2026";
        richter(wm, 0).verein = {"Belgium", "", ""}; // Land nur als Vereinsname
        richter(wm, 1).verein = {"TSC Beispiel", "TBW", "GER"};
        richter(wm, 2).verein = richter(wm, 3).verein = richter(wm, 4).verein = {"Germany", "", ""}; // TSO D 8.3.3 gilt hier nicht
        const QString international = pruefseite(wm, "pruefung-wertungsgericht-wdsf");
        pruefe(turnier(wm).wertungsrichterIds.size() == 10 && !international.contains(QStringLiteral("Gerade Zahl"))
                   && international.contains(QStringLiteral("Formationen gemeldet)")) && !international.contains(QStringLiteral("Vortrag")) && !international.contains(QStringLiteral("8.3.3"))
                   && zeilen.size() == 10 && international.contains(zelle(laendername(QStringLiteral("BEL"))))
                   && international.contains(zelle(laendername(QStringLiteral("GER")))) && !international.contains(QStringLiteral("TSC Beispiel")),
               QStringLiteral("Prüfung vor dem Start: Formations-WM mit zehn Wertungsrichtern ohne Fehler, untereinander mit Land"));
        richter(hgrD, 0).verein = {"TSC Beispiel", "TBW", "GER"};
        richter(hgrD, 1).verein = {"Niederlande", "", "NED"};
        const QString national = pruefseite(hgrD, "pruefung-wertungsgericht-dtv");
        pruefe(national.contains(QStringLiteral("<br>•&nbsp;Tango<br>•&nbsp;Slowfox<br>•&nbsp;Quickstep<br><br><b>")),
               QStringLiteral("Prüfung vor dem Start: mehrere Tänze als Liste, Leerzeile vor dem Wertungsgericht"));
        pruefseite(zehn, "pruefung-wertungsgericht-zehn-taenze");
        pruefe(national.contains(QStringLiteral("\nTSC Beispiel\nTBW\n"))
                   && national.count(laendername(QStringLiteral("NED"))) == 1,
               QStringLiteral("Prüfung vor dem Start: DTV-Turnier mit Verein und Landesverband, Ausland mit Nation"));
    }
    f.uebersichtSeite()->setzeJetzt({});
    f.zeitplanSeite()->setzeUhr({});
    f.schliesseDatei();
}

} // namespace tz
