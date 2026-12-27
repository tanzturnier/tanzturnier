// Selbsttest-Schritt Ligatabelle (Turnier → „Ligatabelle …“): zwei Veranstaltungsdateien,
// ein Turnier von Hand, Zuordnung, Gleichstand, Speichern und Laden, Druck.
// Formationen und Vereine ERFUNDEN.
#include "hauptfenster.h"
#include "ligafenster.h"
#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/ablauf.h"

#include <QAction>
#include <QApplication>
#include <QFile>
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

} // namespace

void ligaSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                    const std::function<void(bool, const QString &)> &pruefe)
{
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
