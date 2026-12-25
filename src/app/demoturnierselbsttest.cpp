// Selbsttest-Schritt „Demo-Veranstaltung anlegen“ (demoturnier.h): Die Startseite
// legt die Demo in den Veranstaltungsordner, das Fenster öffnet sie ohne
// Rückfrage, die laufenden und die kommenden Turniere lassen sich mit den
// Hilfen des Testmodus weiterführen. Mit Bildpfad: Bildschirmfotos.
#include "ablaufseite.h"
#include "auswahl.h"
#include "demoturnier.h"
#include "hauptfenster.h"
#include "turnierfenster.h"
#include "uebersicht.h"
#include "zeitplanseite.h"

#include "daten/speicher.h"
#include "kern/ajs.h"
#include "kern/kombiniert.h"
#include "kern/planregeln.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QLabel>
#include <QApplication>
#include <QDir>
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
    const int hgrD = index("OT", "Hauptgruppe", "D", "Standard"), zehn = index("OT", "Hauptgruppe", "S", "Kombination");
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
                   && hf.ajs.toleranz > 0 && hf.ajs.gruppen.size() == 2,
               QStringLiteral("Demo Fläche B: World Open Standard im Halbfinale mit absoluter Wertung, %1 von %2 Werten erfasst")
                   .arg(hf.ajs.wertungen.size()).arg(voll));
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
        pruefe(!abweichendVomVeroeffentlichten(v) && befunde.verstoesse == 0 && befunde.hinweise == 0,
               QStringLiteral("Demo: Zeitplan wie veröffentlicht, keine Verstöße oder Hinweise der Planregeln (%1/%2)")
                   .arg(befunde.verstoesse).arg(befunde.hinweise));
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
        tf->reiter()->setCurrentWidget(s);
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
        }
        const bool durch = tf->ablauf()->laufeBisEndrunde();
        const Turnier &t = turnier(i);
        pruefe(durch && !t.runden.empty() && istPlatzierungsrunde(t.runden.back()) && t.ablauf.schritt == Ablaufschritt::Wertung,
               QStringLiteral("Demo weiterführen: %1 in einem Zug bis zur Endrunde (%2 Runden) %3")
                   .arg(QString::fromUtf8(name)).arg(t.runden.size()).arg(halt.join(u'|')));
        f.schliesseTurnierfenster();
    }
    f.uebersichtSeite()->setzeJetzt({});
    f.zeitplanSeite()->setzeUhr({});
    f.schliesseDatei();
}

} // namespace tz
