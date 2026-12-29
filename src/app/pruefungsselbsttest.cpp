// Selbsttest-Schritt „Veranstaltung prüfen“ (docs/veranstaltung-pruefen.md): Fenster ohne
// Befund, Befunde mit Sprung zur Stelle, Nachziehen nach einer Änderung, und die
// Demoveranstaltungen als Probe auf Fehlalarme. Personen und Vereine ERFUNDEN.
#include "demoturnier.h"
#include "hauptfenster.h"
#include "pruefungsfenster.h"
#include "seiten.h"
#include "turnierfenster.h"
#include "uebersicht.h"

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QTreeWidget>

#include <functional>
#include <vector>

namespace tz {

namespace {

const std::string kTag = "2027-03-13";

// Zwei vollständige Turniere: ein Paarturnier und ein Solo.
Veranstaltung sauber()
{
    Veranstaltung v;
    v.titel = "Prüfung der Veranstaltung";
    v.kennung = "veranstaltung-pruefen";
    v.datumVon = v.datumBis = kTag;
    v.regelwerk.tso = "2027";
    v.flaechen.push_back({1, "A", "Parkett", 20, 14, "", 0});
    for (int i = 0; i < 5; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = "Richter " + std::to_string(i + 1);
        w.verein = {"TSC Probe " + std::to_string(i + 1), "LTV " + std::to_string(i + 1), "GER"};
        w.verbandsId = "DE" + std::to_string(100200300 + i);
        w.esvLizenzen = {{"WR-S-Std", "WR-S-Lat", "WR-S-JMC"}, "2027-03-01", 2027, false};
        v.wertungsrichter.push_back(w);
    }
    for (int i = 0; i < 2; ++i) {
        Funktionaer f;
        f.id = i + 1;
        f.name = "Leitung " + std::to_string(i + 1);
        f.verbandsId = "DE" + std::to_string(300200100 + i);
        f.esvLizenzen = {{"TL", "TL-JMC"}, "2027-03-01", 2027, false};
        v.funktionaere.push_back(f);
    }
    for (int i = 0; i < 2; ++i) {
        const bool solo = i == 1;
        Turnier t;
        t.id = i + 1;
        t.wettbewerbsart = solo ? "SoloStdLat" : "Einzel";
        t.turnierform = "OT";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = solo ? "B/A/S" : "A"; // Solo: zusammen durchgeführt (F III 71.7)
        t.turnierart = "Standard";
        t.titel = solo ? "Solo Hauptgruppe A Standard" : "Hauptgruppe A Standard";
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        t.datum = kTag;
        t.uhrzeit = solo ? "14:00" : "10:00";
        t.flaecheId = 1;
        t.startgeld = 1500;
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        t.rollen.turnierleiterId = 1;
        t.rollen.beisitzerIds = {2};
        for (int n = 1; n <= 7; ++n) {
            Starter s;
            s.id = static_cast<int>(v.starter.size()) + 1;
            s.art = solo ? StarterArt::Einzel : StarterArt::Paar;
            s.partner = {solo ? "Clara" : "Anton", "Probe " + std::to_string(s.id), "", ""};
            if (!solo)
                s.partnerin = {"Berta", "Muster " + std::to_string(s.id), "", ""};
            s.verein.name = "TC Beispiel";
            v.starter.push_back(s);
            Meldung m;
            m.starterId = s.id;
            m.startnummer = s.id;
            t.meldungen.push_back(m);
        }
        v.turniere.push_back(t);
    }
    return v;
}

QTreeWidgetItem *zeileMit(QTreeWidget *w, const QString &text)
{
    for (int i = 0; i < w->topLevelItemCount(); ++i)
        for (int k = 0; k < w->topLevelItem(i)->childCount(); ++k)
            if (w->topLevelItem(i)->child(k)->text(0).contains(text))
                return w->topLevelItem(i)->child(k);
    return nullptr;
}

} // namespace

void pruefungSelbsttest(Hauptfenster &f, const std::vector<std::pair<QString, Veranstaltung>> &demos,
                        const std::function<void(const QString &)> &foto, const std::function<void(bool, const QString &)> &pruefe)
{
    f.setzeVeranstaltung(sauber());
    f.zeigeSeite(Seitenart::Uebersicht);
    QApplication::processEvents();
    if (auto *k = f.findChild<QPushButton *>(QStringLiteral("veranstaltungPruefen")))
        k->click();
    auto *p = f.findChild<Pruefungsfenster *>();
    pruefe(p && p->isVisible(), QStringLiteral("Veranstaltung prüfen: Knopf auf der Übersicht öffnet das Fenster"));
    if (!p)
        return;
    QStringList texte;
    for (const auto &b : p->ergebnis().befunde)
        texte << QString::fromStdString(b.wer + ": " + b.text);
    pruefe(p->ergebnis().befunde.empty() && p->stand()->text() == QStringLiteral("Nichts gefunden. Geprüft: 2 Turniere.") && p->umfang()->topLevelItemCount() == kPruefbereiche
               && p->umfang()->topLevelItem(1)->text(1) == QStringLiteral("14 Meldungen"),
           QStringLiteral("Veranstaltung prüfen: ohne Befund „Nichts gefunden“ mit Umfang %1").arg(texte.join(QStringLiteral(" · "))));
    p->umfang()->viewport()->grab();
    QApplication::processEvents();
    const auto *u = p->umfang();
    pruefe(u->visualItemRect(u->topLevelItem(0)).height() < 2 * u->fontMetrics().height(),
           QStringLiteral("Veranstaltung prüfen: Zeilen beim ersten Öffnen nicht höher als ihr Text"));
    if (foto)
        foto(QStringLiteral("pruefung-leer"));

    // Solo und Paar verwechselt, ein Wertungsrichter fehlt, Tänze falsch, Datum daneben.
    Veranstaltung v = sauber();
    v.turniere[1].wettbewerbsart = "Einzel";
    v.turniere[0].taenze.pop_back();
    v.turniere[0].datum = "2027-03-20";
    v.turniere[0].rollen.turnierleiterId = 0;
    v.turniere[0].meldungen[1].startnummer = 1;
    v.turniere[1].startgeld = 0;
    v.turniere[1].wertungsrichterIds = {1, 2};
    f.setzeVeranstaltung(v);
    p->pruefe();
    QApplication::processEvents();
    p->befunde()->viewport()->grab(); // legt die Spalten fest; danach folgen die Zeilenhöhen
    QApplication::processEvents();
    if (foto)
        foto(QStringLiteral("pruefung"));
    QTreeWidgetItem *solo = zeileMit(p->befunde(), QStringLiteral("alle Meldungen sind als Solo eingetragen"));
    pruefe(solo && solo->parent()->text(0) == QStringLiteral("Solo Hauptgruppe A Standard") && solo->text(1) == QStringLiteral("Fehler"),
           QStringLiteral("Veranstaltung prüfen: Solo- und Paarturnier verwechselt fällt auf, beim Turnier"));
    // Kein Befund ist abgeschnitten: Die Zeile ist so hoch wie der umbrochene Text.
    bool ganz = solo != nullptr;
    for (int i = 0; i < p->befunde()->topLevelItemCount(); ++i)
        for (int k = 0; k < p->befunde()->topLevelItem(i)->childCount(); ++k) {
            const QRect r = p->befunde()->visualItemRect(p->befunde()->topLevelItem(i)->child(k));
            const QString text = p->befunde()->topLevelItem(i)->child(k)->text(0);
            ganz = ganz && p->befunde()->fontMetrics().boundingRect(0, 0, p->befunde()->columnWidth(0) - r.left() - 8, 1000, Qt::TextWordWrap, text).height() <= r.height();
        }
    pruefe(ganz, QStringLiteral("Veranstaltung prüfen: lange Befunde sind umbrochen, nicht abgeschnitten"));
    auto *seite = f.findChild<TurnierSeite *>();
    const auto klicke = [&](const QString &text) {
        QTreeWidgetItem *z = zeileMit(p->befunde(), text);
        if (z)
            emit p->befunde()->itemClicked(z, 0);
        QApplication::processEvents();
        return z != nullptr;
    };
    const bool daten = klicke(QStringLiteral("als Solo eingetragen")) && seite->isVisible() && seite->reiter()->currentIndex() == 0;
    const bool richter = klicke(QStringLiteral("mindestens drei")) && seite->reiter()->currentIndex() == 1;
    const bool leitung = klicke(QStringLiteral("Kein Turnierleiter")) && seite->reiter()->currentIndex() == 2;
    pruefe(daten && richter && leitung && p->isVisible(),
           QStringLiteral("Veranstaltung prüfen: Klick springt zu Turnierdaten, Wertungsrichtern und Leitung, das Fenster bleibt offen"));
    const bool nummer = klicke(QStringLiteral("2-mal vergeben"));
    const auto fenster = f.turnierfenster();
    pruefe(nummer && !fenster.isEmpty() && fenster.last()->startliste()->isVisible(),
           QStringLiteral("Veranstaltung prüfen: doppelte Startnummer führt in die Startliste"));
    for (TurnierFenster *t : fenster)
        t->close();

    const int hinweise = p->ergebnis().hinweise();
    p->mitHinweisen()->setChecked(false);
    const bool ohne = !zeileMit(p->befunde(), QStringLiteral("Tänze weichen"));
    p->mitHinweisen()->setChecked(true);
    pruefe(hinweise > 0 && ohne && zeileMit(p->befunde(), QStringLiteral("Tänze weichen")), QStringLiteral("Veranstaltung prüfen: Hinweise lassen sich ausblenden"));
    p->close();

    // Mitten im Turniertag: vollständig besetzt und geplant, also kein Fehler.
    const Veranstaltungspruefung tag = pruefeVeranstaltung(laufendeDemoVeranstaltung(QDateTime(QDate(2027, 3, 13), QTime(14, 30))));
    pruefe(tag.turniere > 0 && tag.begonnen > 0 && tag.fehler() == 0, QStringLiteral("Veranstaltung prüfen: Turniertag-Demo ohne Fehlalarm (%1 geprüft, %2 begonnen)").arg(tag.turniere).arg(tag.begonnen));
    for (const auto &[name, demo] : demos) {
        const Veranstaltungspruefung e = pruefeVeranstaltung(demo);
        const auto art = std::find_if(e.befunde.begin(), e.befunde.end(), [](const auto &b) {
            return b.bereich == Pruefbereich::Starter && b.text != "Weniger als zwei gemeldete Paare." && b.text.find("weniger als zwei Meldungen") == std::string::npos; // dort noch ohne Meldungen
        });
        pruefe(e.turniere > 0 && art == e.befunde.end(), QStringLiteral("Veranstaltung prüfen: %1 ohne Fehlalarm bei den Startern (%2 geprüft)").arg(name).arg(e.turniere));
    }
}

} // namespace tz
