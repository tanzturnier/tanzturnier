// Selbsttest-Schritt Ligatabelle (Turnier → „Ligatabelle …“): zwei Veranstaltungsdateien,
// ein Turnier von Hand, Zuordnung, Gleichstand, Speichern und Laden, Druck.
// Formationen und Vereine ERFUNDEN.
#include "ablaufseite.h"
#include "hauptfenster.h"
#include "ligafenster.h"
#include "runden.h"
#include "uebersicht.h"
#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/stichrunde.h"

#include <QAction>
#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTextEdit>

#include <functional>

namespace tz {

namespace {

// Ligaturnier mit fünf Formationen, ohne Vorrunde (I 17.9); `platz[i]` Platz der Formation i+1 bei allen fünf WR.
Veranstaltung ligatag(const std::string &ort, const std::string &datum, const std::vector<int> &platz, bool fertig = true)
{
    static const char *const namen[] = {"Impuls", "Fokus", "Motion", "Kontrast", "Aurora"};
    Veranstaltung v;
    v.titel = "Ligatag " + ort;
    v.datumVon = v.datumBis = datum;
    v.regelwerk.tso = "2027";
    v.turnierstaette.ort = ort;
    Turnier t;
    t.id = 1;
    t.titel = "Hauptgruppe Regionalliga Süd JMC";
    t.wettbewerbsart = "FormationJMC";
    t.turnierform = "LT";
    t.turnierart = "JMC";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "Regionalliga";
    t.datum = datum;
    t.taenze = {"Vortrag"};
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
        Starter s;
        s.id = i;
        s.art = StarterArt::Team;
        s.teamname = namen[i - 1];
        s.verein.name = std::string("TSC ") + namen[i - 1];
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    std::string fehler;
    if (fertig && legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &fehler, 0, "endrunde"))
        for (std::size_t s = 0; s < t.runden[0].startnummern.size(); ++s)
            t.runden[0].wertungen[0][s].assign(5, platz[static_cast<std::size_t>(t.runden[0].startnummern[s] - 1)]);
    v.turniere = {t};
    return v;
}

// Relegation bei der DM (TSO I 21.3, 24.5): Eingabe unter „Sonderfall …“, Platzierungsrunde, Stand auf der Ergebnisseite.
void relegationSelbsttest(const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v = ligatag("Bremen", "2027-05-08", {1, 2, 3, 4, 5}, false);
    Turnier &t = v.turniere[0];
    t.turnierform = "DM";
    t.startklasse.clear();
    for (int i = 6; i <= 12; ++i) {
        Starter s = v.starter[0];
        s.id = i;
        s.teamname = "Formation " + std::to_string(i);
        v.starter.push_back(s);
        Meldung m = t.meldungen[0];
        m.starterId = m.startnummer = i;
        t.meldungen.push_back(m);
    }
    const Regelwerk &rw = regelnDesTurniers(v, t);
    Kontext k;
    k.v = &v;
    k.regelwerk = &rw;
    int geaendert = 0;
    k.geaendert = [&geaendert] { ++geaendert; };
    RundenSeite runden(k);
    AblaufSeite seite(k, &runden);
    QString meldung, eingabe = QStringLiteral("3, 7, 9, 99");
    seite.setzeMeldung([&meldung](const QString &, const QString &x) { meldung = x; });
    seite.setzeRueckfrage([](const QString &, const QString &) { return true; });
    seite.setzeTexteingabe([&eingabe](const QString &, const QString &) { return eingabe; });
    seite.zeige(0);
    const bool sichtbar = seite.relegationAktion()->isVisible();
    seite.relegationAktion()->trigger();
    const bool abgelehnt = meldung.contains(QStringLiteral("99")) && t.relegation.empty() && geaendert == 0;
    eingabe = QStringLiteral("9, 3,7, 9 12");
    seite.relegationAktion()->trigger();
    pruefe(sichtbar && abgelehnt && t.relegation == std::vector<int>{3, 7, 9, 12} && geaendert > 0,
           QStringLiteral("Relegation: fremde Nummer abgewiesen, Teilnehmer eingetragen"));
    // Wer die Platzierungsrunde tanzt, entscheidet diese Liste: Änderung mit Vermerk (Befund BC-10 vom 2026-12-31).
    const std::size_t vermerke = t.ablauf.vermerke.size();
    seite.relegationAktion()->trigger(); // unverändert: kein Vermerk
    const bool ohne = t.ablauf.vermerke.size() == vermerke;
    eingabe = QStringLiteral("3, 7, 9, 11");
    seite.relegationAktion()->trigger();
    const std::string letzter = t.ablauf.vermerke.empty() ? std::string() : t.ablauf.vermerke.back().text;
    eingabe = QStringLiteral("3, 7, 9, 12");
    seite.relegationAktion()->trigger();
    pruefe(ohne && letzter == "Teilnehmer der Relegation: Nr. 3, 7, 9, 11 (vorher 3, 7, 9, 12)" && t.ablauf.vermerke.size() == vermerke + 2,
           QStringLiteral("Relegation: Änderung der Teilnehmer steht mit alten und neuen Nummern im Turnierbericht (%1)").arg(QString::fromStdString(letzter)));

    std::string fehler;
    bool ok = legeErsteRundeAn(t, true, rw, &fehler);
    const int kreuze[] = {5, 5, 5, 5, 5, 5, 2, 2, 2, 1, 1, 0};
    for (std::size_t s = 0; ok && s < 12; ++s)
        for (std::size_t w = 0; w < 5; ++w)
            t.runden[0].wertungen[0][s][w] = static_cast<int>(w) < kreuze[s];
    ok = ok && legeNaechsteRundeAn(t, 0, 6, zielFuerSchnitt(t, 0, 6, rw), rw, &fehler);
    for (std::size_t s = 0; ok && s < 6; ++s)
        t.runden[1].wertungen[0][s].assign(5, static_cast<int>(s) + 1);
    t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.runde = 1;
    seite.zeige(0);
    const bool knopf = seite.meisterschaftsStichKnopf()->isVisibleTo(&seite) && seite.meisterschaftsStichKnopf()->isEnabled();
    const QString text = seite.meisterschaftsStichKnopf()->text();
    if (const Stichrundenanlass a = stichrundeZurMeisterschaft(t, rw); ok && a.moeglich)
        ok = legeStichrundeAn(t, a, "2027-05-08T21:00:00", "TL", rw, &fehler);
    if (!t.stichrunden.empty())
        t.stichrunden[0].wertungen = {{{3, 3, 3, 3, 3}, {2, 2, 2, 2, 2}, {1, 1, 1, 1, 1}}};
    seite.zeige(0);
    const QString stand = seite.stichrundenStand()->text();
    pruefe(ok && knopf && text == AblaufSeite::tr("Platzierungsrunde zur Relegation …") && stand.contains(QStringLiteral("3, 12"))
               && !seite.relegationAktion()->isVisible(),
           QStringLiteral("Relegation: Platzierungsrunde angeboten, Startplätze auf der Ergebnisseite (%1; %2)").arg(text, stand));

    // Ligaturnier: Platzziffern auf der Ergebnisseite (I 22)
    v = ligatag("Bremen", "2027-05-08", {1, 2, 3, 4, 5});
    v.turniere[0].ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
    seite.zeige(0);
    pruefe(seite.stichrundenStand()->text().contains(AblaufSeite::tr("Nr. %1: %2").arg(5).arg(QStringLiteral("5"))) && !seite.relegationAktion()->isVisible(),
           QStringLiteral("Ligaturnier: Platzziffern auf der Ergebnisseite (%1)").arg(seite.stichrundenStand()->text()));

    // Übersicht am Turniertag: „bereit zum Abschließen“ erst ohne offene Punkte (Befund UX-8 vom 2026-12-31).
    Turnier &ende = v.turniere[0];
    ende.ablauf.schritt = Ablaufschritt::Turnierende;
    ende.ablauf.runde = 0;
    const auto karte = [&k] {
        UebersichtSeite u(k);
        u.setzeJetzt(QDateTime(QDate(2027, 5, 8), QTime(20, 0)));
        u.zeige(-1);
        QStringList l;
        for (const QLabel *x : u.findChildren<QLabel *>())
            l << x->text();
        return l.join(QLatin1Char('|'));
    };
    const auto offen = offenePunkteImTurnier(v, ende, AblaufSeite::kontextFuer(v, &ende, &regelnDesTurniers(v, ende)).abschluss).size();
    const QString vorher = karte();
    ende.rollen.turnierleiterId = 1;
    ende.rollen.beisitzerIds = {2};
    ende.ablauf.ergebnislisteErstellt = ende.ablauf.berichtErstellt = ende.ablauf.zettelZurEinsendung = ende.ablauf.esvErstellt = true;
    const auto rest = offenePunkteImTurnier(v, ende, AblaufSeite::kontextFuer(v, &ende, &regelnDesTurniers(v, ende)).abschluss);
    const QString nachher = karte();
    pruefe(offen > 1 && vorher.contains(QStringLiteral("Abschluss: %1 Punkte offen").arg(offen)) && !vorher.contains(QStringLiteral("bereit zum Abschließen"))
               && rest.empty() && nachher.contains(QStringLiteral("bereit zum Abschließen")),
           QStringLiteral("Übersicht: offene Punkte vor dem Abschluss statt „bereit“ (%1 vorher, %2 nachher%3)").arg(offen).arg(rest.size())
               .arg(rest.empty() ? QString() : QStringLiteral(": ") + QString::fromStdString(rest.front())));
}

} // namespace

void ligaSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                    const std::function<void(bool, const QString &)> &pruefe)
{
    relegationSelbsttest(pruefe);
    QAction *aktion = nullptr;
    for (QAction *a : f.findChildren<QAction *>())
        if (a->text().remove(QLatin1Char('&')) == LigaFenster::tr("Ligatabelle") + QStringLiteral(" …"))
            aktion = a;
    pruefe(aktion && aktion->isEnabled(), QStringLiteral("Ligatabelle: Menüpunkt vorhanden und bedienbar"));
    if (!aktion)
        return;
    aktion->trigger();
    auto *l = f.findChild<LigaFenster *>();
    pruefe(l && l->isVisible(), QStringLiteral("Ligatabelle: Fenster öffnet sich"));
    if (!l)
        return;

    QTemporaryDir o;
    const QString a = o.filePath(QStringLiteral("a.json")), b = o.filePath(QStringLiteral("b.json")), c = o.filePath(QStringLiteral("c.json"));
    speichere(ligatag("Bremen", "2027-01-16", {1, 2, 3, 4, 5}), a);
    speichere(ligatag("Ulm", "2027-02-13", {2, 1, 3, 4, 5}), b);
    speichere(ligatag("Kiel", "2027-03-13", {}, false), c);
    const auto inhalt = [](const QString &p) {
        QFile d(p);
        return d.open(QIODevice::ReadOnly) ? d.readAll() : QByteArray();
    };
    const QByteArray vorher = inhalt(a);
    QString meldung;
    const int genommen = l->nimmDatei(a, {}, &meldung) + l->nimmDatei(b, {}, &meldung);
    pruefe(genommen == 2 && meldung.isEmpty() && l->tabelle()->rowCount() == 5 && l->turniere()->rowCount() == 2,
           QStringLiteral("Ligatabelle: zwei Dateien, fünf Formationen zusammengeführt (%1)").arg(meldung));
    if (l->turniere()->rowCount() < 2)
        return;
    const bool abgelehnt = !l->nimmDatei(c, {}, &meldung);
    pruefe(abgelehnt && !meldung.isEmpty(), QStringLiteral("Ligatabelle: unfertiges Turnier mit Grund abgelehnt (%1)").arg(meldung));
    pruefe(!vorher.isEmpty() && inhalt(a) == vorher, QStringLiteral("Ligatabelle: Veranstaltungsdatei unverändert"));

    // Frühestes Turnier von Hand: Spalte 3; Impuls und Fokus geteilt → Regel 11 fehlen die Wertungen.
    l->nimmHandturnier(QStringLiteral("Celle"), QStringLiteral("2027-01-09"), &meldung);
    const auto trageEin = [&](const QString &name, const QString &wert) {
        for (int z = 0; z < l->tabelle()->rowCount(); ++z)
            if (l->tabelle()->item(z, 1)->text() == name) {
                l->tabelle()->item(z, 3)->setText(wert);
                break;
            }
        QApplication::processEvents();
    };
    const auto platz = [&](const QString &name) {
        for (int z = 0; z < l->tabelle()->rowCount(); ++z)
            if (l->tabelle()->item(z, 1)->text() == name)
                return l->tabelle()->item(z, 0)->text();
        return QString();
    };
    pruefe(l->tabelle()->item(0, 0)->text().trimmed().remove(QLatin1Char('?')).trimmed().size() <= 1,
           QStringLiteral("Ligatabelle: ohne alle Platzziffern keine Plätze (%1)").arg(l->tabelle()->item(0, 0)->text()));
    trageEin(QStringLiteral("Impuls"), QStringLiteral("1,5"));
    trageEin(QStringLiteral("Fokus"), QStringLiteral("1,5"));
    trageEin(QStringLiteral("Motion"), QStringLiteral("3"));
    trageEin(QStringLiteral("Kontrast"), QStringLiteral("4"));
    trageEin(QStringLiteral("Aurora"), QStringLiteral("n"));
    pruefe(platz(QStringLiteral("Impuls")).endsWith(QLatin1Char('?')) && platz(QStringLiteral("Motion")) == QStringLiteral("3."),
           QStringLiteral("Ligatabelle: Gleichstand ohne Einzelwertungen bleibt offen (%1)").arg(platz(QStringLiteral("Impuls"))));
    trageEin(QStringLiteral("Impuls"), QStringLiteral("1"));
    trageEin(QStringLiteral("Fokus"), QStringLiteral("2"));
    pruefe(platz(QStringLiteral("Impuls")) == QStringLiteral("1.") && platz(QStringLiteral("Fokus")) == QStringLiteral("2."),
           QStringLiteral("Ligatabelle: Platzziffern von Hand ergänzt"));
    trageEin(QStringLiteral("Fokus"), QStringLiteral("2,3"));
    pruefe(platz(QStringLiteral("Fokus")) == QStringLiteral("2.") && l->befund()->toPlainText().contains(QStringLiteral("3,5")),
           QStringLiteral("Ligatabelle: falsche Platzziffer abgewiesen (%1)").arg(l->befund()->toPlainText().section(QLatin1Char('\n'), 0, 0)));
    trageEin(QStringLiteral("Impuls"), QStringLiteral("1,5"));
    trageEin(QStringLiteral("Fokus"), QStringLiteral("1,5"));
    if (foto)
        foto(QStringLiteral("ligatabelle"));

    {
        LigazuordnungDialog d(l->zusammenstellung(), l);
        const bool belegt = d.ordneZu(1, l->zusammenstellung().turniere[1].teilnehmer[0].formationId);
        const bool neu = d.ordneZu(1, kNeueFormation);
        pruefe(d.tabelle()->rowCount() == 10 && !belegt && neu && d.ergebnis().formationen.size() == 6,
               QStringLiteral("Ligatabelle: Zuordnung von Hand"));
    }

    const QString datei = o.filePath(QStringLiteral("saison.liga"));
    const bool gespeichert = l->speichereUnter(datei) && !l->geaendert();
    const QString vorherText = l->befund()->toPlainText();
    LigaFenster zweites(o.path());
    pruefe(gespeichert && zweites.ladeVon(datei) && zweites.befund()->toPlainText() == vorherText && zweites.tabelle()->rowCount() == 5,
           QStringLiteral("Ligatabelle: speichern und wieder laden"));
    speichere(ligatag("Ulm", "2027-02-13", {1, 2, 3, 4, 5}), b);
    meldung.clear();
    l->leseNeuEin(2, &meldung);
    pruefe(meldung.isEmpty() && platz(QStringLiteral("Impuls")) == QStringLiteral("1."), QStringLiteral("Ligatabelle: neu eingelesen (%1)").arg(meldung));
    QFile::remove(b);
    l->leseNeuEin(2, &meldung);
    pruefe(!meldung.isEmpty() && l->turniere()->rowCount() == 3, QStringLiteral("Ligatabelle: fehlende Datei, Stand bleibt"));

    const Dokument d = ligatabelle(l->zusammenstellung());
    pruefe(d.fehler.isEmpty() && d.abschnitte[0].zeilen.size() == 5, QStringLiteral("Ligatabelle: Ausdruck"));
    l->speichereUnter(datei);
    l->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

} // namespace tz
