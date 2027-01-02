// Selbsttest-Schritt Serienwertung (Turnier → „Serienwertung …“), allein: TANZTURNIER_SELBSTTEST_TEIL=serienwertung.
// Veranstaltungsdateien mit beiden Cups, ein Turnier von Hand, Abschluss, Zuordnung, Speichern und Laden, Druck.
// Paare und Vereine ERFUNDEN.
#include "hauptfenster.h"
#include "serienfenster.h"
#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/ablauf.h"
#include "kern/engine.h"

#include <QAction>
#include <QApplication>
#include <QFile>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTextEdit>

#include <functional>

namespace tz {

namespace {

// Ein Turnier je Startgruppe mit vier Paaren, nur Endrunde; `platz[i]` Platz des Paares i+1 bei allen fünf WR.
Veranstaltung cuptag(const std::string &ort, const std::string &datum, const std::vector<int> &platz, bool fertig = true)
{
    static const char *const namen[] = {"Ahorn", "Birke", "Linde", "Ulme"};
    Veranstaltung v;
    v.titel = "Senioren-Turniertag " + ort;
    v.datumVon = v.datumBis = datum;
    v.regelwerk.tso = "2027";
    v.turnierstaette.ort = ort;
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
    }
    for (const char *gruppe : {"Senioren Gold", "Senioren Diamond"}) {
        Turnier t;
        t.id = static_cast<int>(v.turniere.size()) + 1;
        t.titel = std::string(gruppe) + " Cup";
        t.wettbewerbsart = "Einzel";
        t.turnierform = "EL"; // so liefert die ESV die Cups
        t.turnierart = "Standard";
        t.startgruppe = gruppe;
        t.startklasse = "A/S";
        t.datum = datum;
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        for (int i = 1; i <= 4; ++i) {
            Starter s;
            s.id = static_cast<int>(v.starter.size()) + 1;
            s.partner.vorname = "Jan";
            s.partnerin.vorname = "Eva";
            s.partner.nachname = s.partnerin.nachname = namen[i - 1];
            s.verein.name = std::string("TSC ") + namen[i - 1];
            v.starter.push_back(s);
            Meldung m;
            m.starterId = s.id;
            m.startnummer = i;
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
        }
        std::string fehler;
        if (fertig && legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &fehler, 0, "endrunde"))
            for (auto &tanz : t.runden[0].wertungen)
                for (std::size_t s = 0; s < t.runden[0].startnummern.size(); ++s)
                    tanz[s].assign(5, platz[static_cast<std::size_t>(t.runden[0].startnummern[s] - 1)]);
        v.turniere.push_back(t);
    }
    return v;
}

} // namespace

void serienSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                      const std::function<void(bool, const QString &)> &pruefe)
{
    QAction *aktion = nullptr;
    for (QAction *a : f.findChildren<QAction *>())
        if (a->text().remove(QLatin1Char('&')) == SerienFenster::tr("Serienwertung") + QStringLiteral(" …"))
            aktion = a;
    pruefe(aktion && aktion->isEnabled(), QStringLiteral("Serienwertung: Menüpunkt vorhanden und bedienbar"));
    if (!aktion)
        return;
    aktion->trigger();
    auto *l = f.findChild<SerienFenster *>();
    pruefe(l && l->isVisible(), QStringLiteral("Serienwertung: Fenster öffnet sich"));
    if (!l)
        return;

    QTemporaryDir o;
    const QString a = o.filePath(QStringLiteral("a.json")), b = o.filePath(QStringLiteral("b.json")), c = o.filePath(QStringLiteral("c.json"));
    speichere(cuptag("Bremen", "2027-02-20", {1, 2, 3, 4}), a);
    speichere(cuptag("Ulm", "2027-10-30", {2, 1, 3, 4}), b);
    speichere(cuptag("Kiel", "2027-04-10", {}, false), c);
    const auto inhalt = [](const QString &p) {
        QFile d(p);
        return d.open(QIODevice::ReadOnly) ? d.readAll() : QByteArray();
    };
    const QByteArray vorher = inhalt(a);
    QString meldung;
    QStringList angeboten;
    const int erstes = l->nimmDatei(a, [&angeboten](const QStringList &t) { angeboten = t; return QList<int>{0}; }, &meldung);
    const int zweites = l->nimmDatei(b, {}, &meldung); // der andere Cup fällt von selbst weg
    pruefe(erstes == 1 && zweites == 1 && meldung.isEmpty() && angeboten.size() == 2 && l->turniere()->rowCount() == 2
               && l->tabelle()->rowCount() == 4 && l->zusammenstellung().startgruppe == "Senioren Gold",
           QStringLiteral("Serienwertung: Gold Cup aus zwei Dateien, Diamond Cup bleibt draußen (%1)").arg(meldung));
    if (l->turniere()->rowCount() < 2)
        return;
    const bool abgelehnt = !l->nimmDatei(c, {}, &meldung);
    pruefe(abgelehnt && !meldung.isEmpty(), QStringLiteral("Serienwertung: unfertiges Turnier mit Grund abgelehnt (%1)").arg(meldung));
    pruefe(!vorher.isEmpty() && inhalt(a) == vorher, QStringLiteral("Serienwertung: Veranstaltungsdatei unverändert"));

    const auto zeile = [l](const QString &name) {
        for (int z = 0; z < l->tabelle()->rowCount(); ++z)
            if (l->tabelle()->item(z, 2)->text().contains(name))
                return z;
        return 0;
    };
    const auto stand = [&](const QString &name) {
        const int z = zeile(name);
        return l->tabelle()->item(z, 0)->text() + u' ' + l->tabelle()->item(z, 1)->text();
    };
    // Abschluss: Ulm zählt doppelt. Ahorn 80 + 2 × 75 = 230, Birke 75 + 2 × 80 = 235.
    l->turniere()->selectRow(1);
    l->abschlussKnopf()->click();
    pruefe(stand(QStringLiteral("Birke")) == QStringLiteral("1. 235") && stand(QStringLiteral("Ahorn")) == QStringLiteral("2. 230"),
           QStringLiteral("Serienwertung: Abschlussturnier zählt doppelt (%1, %2)").arg(stand(QStringLiteral("Birke")), stand(QStringLiteral("Ahorn"))));

    // Zweite Qualifikation von Hand (Spalte 5 zwischen Bremen und Ulm). Bei zwei Turnieren zählt eines, das bessere.
    l->nimmHandturnier(QStringLiteral("Celle"), QStringLiteral("2027-03-13"), false, &meldung);
    l->qualifikationen()->setValue(2);
    const auto trageEin = [&](const QString &name, const QString &wert) {
        l->tabelle()->item(zeile(name), 5)->setText(wert);
        QApplication::processEvents();
    };
    trageEin(QStringLiteral("Birke"), QStringLiteral("1"));
    trageEin(QStringLiteral("Ahorn"), QStringLiteral("2"));
    pruefe(stand(QStringLiteral("Birke")) == QStringLiteral("1. 240") && stand(QStringLiteral("Ahorn")) == QStringLiteral("2. 230")
               && l->tabelle()->item(zeile(QStringLiteral("Ahorn")), 5)->text() == QStringLiteral("(2. / 75)"),
           QStringLiteral("Serienwertung: Platz von Hand, schlechtere Wertung gestrichen (%1)").arg(l->tabelle()->item(zeile(QStringLiteral("Ahorn")), 5)->text()));
    pruefe(l->befund()->toPlainText().contains(QStringLiteral("Birke")) && l->befund()->toPlainText().contains(QStringLiteral("240")),
           QStringLiteral("Serienwertung: Sieger genannt (%1)").arg(l->befund()->toPlainText()));
    trageEin(QStringLiteral("Ahorn"), QStringLiteral("2,5"));
    pruefe(stand(QStringLiteral("Ahorn")) == QStringLiteral("2. 230") && l->befund()->toPlainText().size() > 60,
           QStringLiteral("Serienwertung: falscher Platz abgewiesen (%1)").arg(l->befund()->toPlainText().section(QLatin1Char('\n'), 0, 0)));
    if (foto)
        foto(QStringLiteral("serienwertung"));

    {
        SerienzuordnungDialog d(l->zusammenstellung(), l);
        const bool belegt = d.ordneZu(1, l->zusammenstellung().turniere[0].teilnehmer[0].paarId);
        const bool neu = d.ordneZu(1, kNeuesSerienpaar);
        pruefe(d.tabelle()->rowCount() == 8 && !belegt && neu && d.ergebnis().paare.size() == 5, QStringLiteral("Serienwertung: Zuordnung von Hand"));
    }

    const QString datei = o.filePath(QStringLiteral("gold.serie"));
    const bool gespeichert = l->speichereUnter(datei) && !l->geaendert();
    SerienFenster anderes(o.path());
    pruefe(gespeichert && anderes.ladeVon(datei) && anderes.tabelle()->rowCount() == 4 && anderes.qualifikationen()->value() == 2
               && anderes.tabelle()->item(0, 1)->text() == QStringLiteral("240"),
           QStringLiteral("Serienwertung: speichern und wieder laden"));
    speichere(cuptag("Ulm", "2027-10-30", {1, 2, 3, 4}), b);
    meldung.clear();
    l->leseNeuEin(2, &meldung); // Ahorn 80 + 160 = 240, Birke 80 + 150 = 230
    pruefe(meldung.isEmpty() && stand(QStringLiteral("Ahorn")) == QStringLiteral("1. 240"), QStringLiteral("Serienwertung: neu eingelesen, Abschluss bleibt (%1)").arg(meldung));
    QFile::remove(b);
    l->leseNeuEin(2, &meldung);
    pruefe(!meldung.isEmpty() && l->turniere()->rowCount() == 3, QStringLiteral("Serienwertung: fehlende Datei, Stand bleibt"));

    const Dokument d = serienwertung(l->zusammenstellung());
    pruefe(d.fehler.isEmpty() && d.abschnitte[0].zeilen.size() == 4, QStringLiteral("Serienwertung: Ausdruck"));
    l->speichereUnter(datei);
    l->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

} // namespace tz
