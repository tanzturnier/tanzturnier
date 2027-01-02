// Ergebnisse eines Wettbewerbs der WDSF als Runden ins Turnier übernehmen
// (wdsfimport.h, uebernimmWdsfErgebnisse).
#include "wdsfimport.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QDateTime>
#include <QHash>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {


enum class Art { Kreuze, Plaetze, Ajs, Unbekannt };

// Was die WDSF zu einer Runde liefert, über alle Teilnehmer zusammengetragen.
struct Quellrunde {
    QString name; // 1, R, 2 … 9, F
    Art art = Art::Unbekannt;
    QString wertungsart; // „mark“, „final“, „onScale3“ …
    double maxAbweichung = 0;
    int kreuze = 0; // verlangt, soweit die WDSF es nennt
    bool mitSkating() const { return wertungsart.compare(QLatin1String("onScaleSkating"), Qt::CaseInsensitive) == 0; }
    std::vector<int> feld; // Startnummern, aufsteigend; ohne Gesetzte, die nicht tanzen
    QHash<int, const WdsfRunde *> jeStarter; // Startnummer → Runde des Teilnehmers
    QSet<int> gesetzt; // mussten die Runde nicht tanzen: lauter „set“-Kreuze (Sternregel, in der Redance die direkt Qualifizierten)
};

// Reihenfolge der Rundennamen: 1, R (Redance), 2 … 9, F.
double lage(const QString &name)
{
    if (name.compare(QLatin1String("F"), Qt::CaseInsensitive) == 0)
        return 1000;
    if (name.compare(QLatin1String("R"), Qt::CaseInsensitive) == 0)
        return 1.5;
    bool ok = false;
    const int n = name.toInt(&ok);
    return ok ? n : 999;
}

Art artAus(const QString &wertungsart)
{
    const QString a = wertungsart.toLower();
    if (a == QLatin1String("mark"))
        return Art::Kreuze;
    if (a == QLatin1String("final"))
        return Art::Plaetze;
    if (a.startsWith(QLatin1String("onscale"))) // „onScale3“ oder „onScaleSkating“ (AJS 24)
        return Art::Ajs;
    return Art::Unbekannt;
}

// Tanz der WDSF („SLOW FOXTROT“) → Index in den Tänzen der Runde; -1 = unbekannt.
int tanzindex(const QString &wdsf, const std::vector<std::string> &taenze)
{
    static const QHash<QString, QString> namen{
        {QStringLiteral("WALTZ"), QStringLiteral("Langsamer Walzer")}, {QStringLiteral("SLOW WALTZ"), QStringLiteral("Langsamer Walzer")},
        {QStringLiteral("TANGO"), QStringLiteral("Tango")},            {QStringLiteral("VIENNESE WALTZ"), QStringLiteral("Wiener Walzer")},
        {QStringLiteral("SLOW FOXTROT"), QStringLiteral("Slowfox")},   {QStringLiteral("QUICKSTEP"), QStringLiteral("Quickstep")},
        {QStringLiteral("SAMBA"), QStringLiteral("Samba")},            {QStringLiteral("CHA CHA CHA"), QStringLiteral("Cha-Cha-Cha")},
        {QStringLiteral("RUMBA"), QStringLiteral("Rumba")},            {QStringLiteral("PASO DOBLE"), QStringLiteral("Paso Doble")},
        {QStringLiteral("JIVE"), QStringLiteral("Jive")}};
    const QString gross = wdsf.simplified().toUpper();
    const QString unser = namen.value(gross);
    for (std::size_t i = 0; i < taenze.size(); ++i) {
        const QString t = QString::fromStdString(taenze[i]);
        if ((!unser.isEmpty() && t.compare(unser, Qt::CaseInsensitive) == 0) || t.compare(gross, Qt::CaseInsensitive) == 0)
            return static_cast<int>(i);
    }
    // Formation: ein Vortrag, bei der WDSF nach der Disziplin benannt („FORMATION LATIN“).
    return taenze.size() == 1 ? 0 : -1;
}

int hundertstel(double wert) { return static_cast<int>(std::lround(wert * 100)); }

} // namespace

bool uebernimmWdsfErgebnisse(Veranstaltung &, Turnier &t, const WdsfWettbewerbsdaten &d, const Regelwerk &regeln,
                             WdsfImportbericht &b, const std::string &jetzt)
{
    const QString kurz = QStringLiteral("%1 %2").arg(QString::fromStdString(t.startgruppe), QString::fromStdString(t.turnierart)).simplified();
    const auto hinweis = [&](const QString &text) { b.hinweise << QStringLiteral("%1: %2").arg(kurz, text); };
    if (!t.runden.empty()) {
        hinweis(WdsfVeranstaltungslader::tr("Das Turnier hat schon Runden; die Ergebnisse der WDSF wurden nicht übernommen."));
        return false;
    }

    // --- Runden der WDSF zusammentragen ------------------------------------------
    QList<Quellrunde> quelle;
    b.toleranzGenannt.clear();
    QHash<int, int> freilose; // Startnummer → so viele Runden ab Runde 1 gesetzt (Sternregel)
    for (const WdsfTeilnehmer &p : d.teilnehmer) {
        if (p.runden.isEmpty())
            continue;
        const int starter = b.starterZuTeilnehmer.value(p.id);
        const Meldung *m = starter ? meldungVon(t, starter) : nullptr;
        if (!m) {
            b.nichtZugeordnet = WdsfVeranstaltungslader::tr("%1 ist hier nicht gemeldet").arg(p.name);
            hinweis(WdsfVeranstaltungslader::tr("%1 hat bei der WDSF Wertungen, ist im Turnier aber nicht gemeldet; ohne dieses Paar sind die Runden "
                          "unvollständig. Ergebnisse nicht übernommen.").arg(p.name));
            return false;
        }
        for (const WdsfRunde &r : p.runden) {
            QString wertungsart;
            bool nurGesetzt = true, irgendeine = false;
            for (const WdsfTanz &tanz : r.taenze)
                for (const WdsfWertung &w : tanz.wertungen) {
                    if (wertungsart.isEmpty())
                        wertungsart = w.art;
                    irgendeine = true;
                    nurGesetzt = nurGesetzt && w.gesetzt;
                }
            auto it = std::find_if(quelle.begin(), quelle.end(), [&](const Quellrunde &q) { return q.name == r.name; });
            if (it == quelle.end()) {
                quelle << Quellrunde{};
                it = quelle.end() - 1;
                it->name = r.name;
            }
            if (it->wertungsart.isEmpty() && !wertungsart.isEmpty()) {
                it->wertungsart = wertungsart;
                it->art = artAus(wertungsart);
            }
            it->maxAbweichung = std::max(it->maxAbweichung, r.maxAbweichung);
            it->kreuze = std::max(it->kreuze, r.kreuzeVerlangt > 0 ? r.kreuzeVerlangt : r.weiter);
            // Wer eine Runde nicht tanzen musste, steht dort mit lauter „set“-Kreuzen: Paare mit Freilos
            // (Sternregel, Runde 1 oder 1 und 2) und in der Redance die schon Qualifizierten.
            if (irgendeine && nurGesetzt) {
                it->gesetzt.insert(m->startnummer);
                continue;
            }
            it->feld.push_back(m->startnummer);
            it->jeStarter.insert(m->startnummer, &r);
        }
    }
    if (quelle.isEmpty())
        return true; // noch nichts getanzt
    std::stable_sort(quelle.begin(), quelle.end(), [](const Quellrunde &x, const Quellrunde &y) { return lage(x.name) < lage(y.name); });
    for (Quellrunde &q : quelle)
        std::sort(q.feld.begin(), q.feld.end());

    const auto istRedance = [&](qsizetype i) { return i >= 0 && i < quelle.size() && lage(quelle[i].name) == 1.5; };
    // Wer getanzt hat, war da. Freilose: in Runde 1 gesetzt = im Programm „gesetzt für Runde 2“,
    // in Runde 1 und 2 gesetzt = „für Runde 3“. Die Redance zählt dabei nicht als Runde.
    for (Meldung &m : t.meldungen) {
        bool dabei = false;
        int frei = 0;
        bool luecke = false;
        for (qsizetype i = 0; i < quelle.size(); ++i) {
            const Quellrunde &q = quelle[i];
            dabei = dabei || q.gesetzt.contains(m.startnummer) || std::binary_search(q.feld.begin(), q.feld.end(), m.startnummer);
            if (istRedance(i))
                continue;
            if (!luecke && q.gesetzt.contains(m.startnummer))
                ++frei;
            else
                luecke = true;
        }
        if (dabei && m.anwesenheit == Anwesenheit::Offen)
            m.anwesenheit = Anwesenheit::Anwesend;
        if (frei > 0)
            m.gesetztFuerRunde = frei + 1;
    }

    const auto weiterAus = [&](qsizetype i) { // so viele aus Runde i kommen weiter
        if (i + 1 >= quelle.size())
            return 0;
        int n = 0;
        if (istRedance(i + 1)) {
            // Vor der Redance: direkt weiter ist, wer in der Redance gesetzt ist.
            for (int nr : quelle[i].feld)
                n += quelle[i + 1].gesetzt.contains(nr);
            return n;
        }
        for (int nr : quelle[i + 1].feld)
            n += std::binary_search(quelle[i].feld.begin(), quelle[i].feld.end(), nr);
        return n;
    };
    // Runde so anlegen, wie die WDSF sie führt, ohne den Rundenplan des Regelwerks.
    const auto legeRohAn = [&](qsizetype i, const QString &grund) {
        const Quellrunde &q = quelle[i];
        Runde r;
        const bool endrunde = q.art == Art::Plaetze || lage(q.name) >= 1000;
        r.art = endrunde ? Rundenart::Endrunde : i == 0 ? Rundenart::Vorrunde : Rundenart::Zwischenrunde;
        r.startnummern = q.feld;
        r.zuQualifizieren = endrunde ? 0 : weiterAus(i);
        if (istRedance(i))
            r.bezeichnung = "Redance";
        t.runden.push_back(r);
        normalisiere(t);
        ++b.rundenRoh;
        hinweis(grund.isEmpty() ? WdsfVeranstaltungslader::tr("Runde %1 mit %2 Startern sieht der Rundenplan des Regelwerks so nicht vor; sie steht, wie die WDSF sie führt.")
                                      .arg(q.name).arg(q.feld.size())
                                : WdsfVeranstaltungslader::tr("Runde %1 mit %2 Startern steht, wie die WDSF sie führt (%3).").arg(q.name).arg(q.feld.size()).arg(grund));
    };

    for (qsizetype i = 0; i < quelle.size(); ++i) {
        const Quellrunde &q = quelle[i];
        if (q.art == Art::Unbekannt) {
            hinweis(WdsfVeranstaltungslader::tr("Runde %1 hat die Wertungsart „%2“, die das Programm nicht führt; ab hier nicht übernommen.").arg(q.name, q.wertungsart));
            break;
        }
        if (q.feld.size() < 2) {
            hinweis(WdsfVeranstaltungslader::tr("Runde %1 hat weniger als zwei Starter; ab hier nicht übernommen.").arg(q.name));
            break;
        }
        // --- anlegen: erst über den Ablauf des Programms, sonst roh ------------------
        if (i == 0) {
            std::string fehler;
            if (!legeErsteRundeAn(t, true, regeln, &fehler))
                legeRohAn(i, QString::fromStdString(fehler));
        } else if (static_cast<qsizetype>(t.runden.size()) < i + 1) {
            const Quellrunde &davor = quelle[i - 1];
            const int ri = static_cast<int>(t.runden.size()) - 1;
            const int anzahl = weiterAus(i - 1);
            const bool redance = istRedance(i) || istRedance(i - 1);
            std::string fehler;
            bool ok = false;
            if (redance) {
                fehler = WdsfVeranstaltungslader::tr("Redance").toStdString();
            } else {
                const Rundenart art = q.art == Art::Plaetze || lage(q.name) >= 1000 ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
                ok = davor.art == Art::Ajs ? legeFolgerundeNachAjsAn(t, ri, anzahl, art, regeln, &fehler)
                                           : legeNaechsteRundeAn(t, ri, anzahl, art, regeln, &fehler);
                // Mehr als eine Folgerunde (parallele Phasen) oder gar keine: nicht das, was die WDSF führt.
                if (ok && static_cast<int>(t.runden.size()) != ri + 2) {
                    ok = false;
                    fehler = WdsfVeranstaltungslader::tr("andere Rundenfolge").toStdString();
                }
            }
            if (!ok) {
                t.runden.resize(static_cast<std::size_t>(ri) + 1);
                t.runden[static_cast<std::size_t>(ri)].schnitt = anzahl;
                // Die Begründung des Kerns gilt seinem eigenen Plan und führt hier in die Irre.
                legeRohAn(i, redance ? QString::fromStdString(fehler) : QString());
            }
        }
        const int ri = static_cast<int>(t.runden.size()) - 1;
        {
            Runde &r = t.runden[static_cast<std::size_t>(ri)];
            // Art und Feld sind Tatsachen der WDSF; weicht der Plan ab, gilt die WDSF.
            // Bei absoluter Wertung sagt nur der Name, ob die Runde die Plätze vergibt; Kreuze oder Plätze sagen es selbst.
            const bool andereArt = q.art == Art::Ajs ? (lage(q.name) >= 1000) != istPlatzierungsrunde(r)
                                                     : (q.art == Art::Plaetze) != (istPlatzierungsrunde(r) && !istAjsRunde(r));
            if (andereArt) {
                t.runden.pop_back();
                legeRohAn(i, WdsfVeranstaltungslader::tr("andere Rundenart"));
            } else if (r.startnummern != q.feld) {
                hinweis(WdsfVeranstaltungslader::tr("Runde %1: Das Starterfeld der WDSF (%2) weicht von dem ab, das das Programm errechnet (%3); es gilt das der WDSF.")
                            .arg(q.name).arg(q.feld.size()).arg(r.startnummern.size()));
                r.feldBehalten = r.startnummern; // so entschieden: Es hat niemand nachträglich korrigiert (kern/ablauf.h, folgefeldWarnung)
                std::sort(r.feldBehalten.begin(), r.feldBehalten.end());
                r.startnummern = q.feld;
                r.wertungen.clear();
                normalisiere(t);
            }
        }
        // Wertungsrichter dieser Runde: wer bei der WDSF gewertet hat. Wer hier schon vorher ohne Ersatz ausgefallen ist, steht
        // dort nur mit Nullen („nicht gewertet“) oder einem Freilos: Die hat das Programm selbst gesendet.
        const std::vector<int> ausgefallen = ausgefalleneOhneErsatz(t, ri);
        const auto nurGemeldet = [&](int id, const WdsfWertung &w) {
            return std::ranges::find(ausgefallen, id) != ausgefallen.end()
                   && (w.gesetzt || (!w.komponenten.isEmpty() && std::ranges::all_of(w.komponenten, [](double x) { return x == 0; })));
        };
        QList<int> richterDerRunde;
        QSet<int> unbekannt; // Offiziellen-IDs ohne Person im Programm
        for (auto it = q.jeStarter.begin(); it != q.jeStarter.end(); ++it)
            for (const WdsfTanz &tanz : it.value()->taenze)
                for (const WdsfWertung &w : tanz.wertungen) {
                    const int id = b.richterZuOffiziellem.value(w.wertungsrichter);
                    if (!id)
                        unbekannt.insert(w.wertungsrichter);
                    else if (!richterDerRunde.contains(id) && !nurGemeldet(id, w))
                        richterDerRunde << id;
                }
        if (!unbekannt.isEmpty()) {
            b.nichtZugeordnet = WdsfVeranstaltungslader::tr("Wertungsrichter fehlen in der Liste der Offiziellen");
            hinweis(WdsfVeranstaltungslader::tr("Runde %1: Die WDSF nennt Wertungen von %2 Wertungsrichter(n), die nicht in ihrer Liste der Offiziellen stehen; "
                          "diese Wertungen fehlen, das Ergebnis kann abweichen.").arg(q.name).arg(unbekannt.size()));
        }
        {
            Runde &r = t.runden[static_cast<std::size_t>(ri)];
            std::vector<int> ids;
            for (int id : t.wertungsrichterIds)
                if (richterDerRunde.contains(id))
                    ids.push_back(id);
            if (ids.size() != static_cast<std::size_t>(richterDerRunde.size())) {
                hinweis(WdsfVeranstaltungslader::tr("Runde %1: Wertungen von Personen, die nicht im Wertungsgericht des Turniers stehen; ab hier nicht übernommen.").arg(q.name));
                t.runden.pop_back();
                break;
            }
            if (ids != effektiveWertungsrichter(t, r)) {
                r.wertungsrichterIds = ids;
                r.wertungen.clear();
                normalisiere(t);
            }
        }
        // Verfahren der Runde wie bei der WDSF.
        std::string fehler;
        const bool ajs = q.art == Art::Ajs;
        std::vector<std::string> tanzfolge = t.runden[static_cast<std::size_t>(ri)].taenze;
        if (istAjsRunde(t.runden[static_cast<std::size_t>(ri)]) && std::is_permutation(tanzfolge.begin(), tanzfolge.end(), t.taenze.begin(), t.taenze.end()))
            tanzfolge.clear(); // gleich als Finale mit absoluter Wertung angelegt und dabei vorbelegt
        std::string fassung; // die des Regelwerks, die so rechnet wie die WDSF in dieser Runde
        if (ajs)
            for (const std::string &x : ajsFassungen(regeln, t, ri))
                if (fassung.empty() && ajsMitSkating(ajsRegelnDerFassung(regeln, t, ri, x)) == q.mitSkating())
                    fassung = x;
        const Runde &bisher = t.runden[static_cast<std::size_t>(ri)];
        if (ajs && fassung.empty() && !(istAjsRunde(bisher) && ajsMitSkating(bisher.ajs.regeln) == q.mitSkating())) {
            hinweis(WdsfVeranstaltungslader::tr("Runde %1: Das Regelwerk des Turniers kennt die absolute Wertung „%2“ nicht; ab hier nicht übernommen.").arg(q.name, q.wertungsart));
            t.runden.pop_back();
            break;
        }
        if ((ajs != istAjsRunde(bisher) || (ajs && ajsMitSkating(bisher.ajs.regeln) != q.mitSkating()))
            && !(ajs ? stelleRundeAufAjsUm(t, ri, regeln, &fehler, fassung) : stelleRundeAufKreuzeUm(t, ri, &fehler))) {
            hinweis(WdsfVeranstaltungslader::tr("Runde %1 lässt sich nicht auf das Wertungsverfahren der WDSF umstellen (%2); ab hier nicht übernommen.")
                        .arg(q.name, QString::fromStdString(fehler)));
            t.runden.pop_back();
            break;
        }
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        r.taenze = tanzfolge; // welche Tänze solo waren, steht in den Daten; keine Vorgabe des Programms
        if (istAuswahlrunde(r)) { // vier Tänze in frühen Runden (Rules E.8.1.1): es gilt, was gewertet ist, nicht der Vorschlag des Programms
            std::vector<std::string> gewertet;
            for (std::size_t i = 0; i < t.taenze.size(); ++i)
                if (std::ranges::any_of(q.jeStarter, [&](const WdsfRunde *wr) {
                        return std::ranges::any_of(wr->taenze, [&](const WdsfTanz &x) { return !x.wertungen.isEmpty() && tanzindex(x.name, t.taenze) == static_cast<int>(i); });
                    }))
                    gewertet.push_back(t.taenze[i]);
            const std::vector<std::string> bisherige = effektiveTaenze(t, r);
            if (!gewertet.empty() && !std::is_permutation(gewertet.begin(), gewertet.end(), bisherige.begin(), bisherige.end())) {
                r.taenze = gewertet == t.taenze ? std::vector<std::string>{} : std::move(gewertet);
                r.wertungen.clear();
                normalisiere(t);
            }
        }
        const std::vector<std::string> taenze = effektiveTaenze(t, r);
        const std::vector<int> richter = effektiveWertungsrichter(t, r);
        const auto spalte = [&](int wdsfId) {
            const int id = b.richterZuOffiziellem.value(wdsfId);
            const auto it = std::find(richter.begin(), richter.end(), id);
            return it == richter.end() ? -1 : static_cast<int>(it - richter.begin());
        };
        QStringList fremdeTaenze;
        if (!ajs) {
            // Kreuzrunde: Die WDSF liefert je Kreuz einen Eintrag. Endrunde: den Platz.
            for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
                const WdsfRunde *wr = q.jeStarter.value(r.startnummern[s]);
                if (!wr)
                    continue;
                for (const WdsfTanz &tanz : wr->taenze) {
                    const int ti = tanzindex(tanz.name, taenze);
                    if (ti < 0) {
                        if (!fremdeTaenze.contains(tanz.name))
                            fremdeTaenze << tanz.name;
                        continue;
                    }
                    for (const WdsfWertung &w : tanz.wertungen)
                        if (const int k = spalte(w.wertungsrichter); k >= 0)
                            r.wertungen[static_cast<std::size_t>(ti)][s][static_cast<std::size_t>(k)] = q.art == Art::Plaetze ? w.platz : 1;
                }
            }
            r.eingabeart = Eingabeart::Einzelkreuze;
        } else if (q.mitSkating()) {
            // AJS 24: jeder Wertungsrichter meldet alle vier Komponenten. Wie viele Werte er wirklich gegeben hat,
            // sagt die Meldung nicht; zusammengefasste Komponenten haben dort denselben Wert.
            static const char *namen[] = {"tq", "mm", "ps", "cp"};
            r.ajs.gruppen = {richter};
            r.ajs.kriterien = 1;
            r.ajs.tanzarten.assign(taenze.size(), AjsTanzart::Gruppe);
            const auto wert = [](const WdsfWertung &w, const char *k) { return hundertstel(w.komponenten.value(QLatin1String(k))); };
            // Lauter Nullen („nicht gewertet“): ohne Ersatz ausgefallen.
            const auto nullen = [&](const WdsfWertung &w) { return std::ranges::all_of(namen, [&](const char *n) { return wert(w, n) == 0; }); };
            QSet<int> genannt, wertend;
            for (const WdsfRunde *wr : std::as_const(q.jeStarter))
                for (const WdsfTanz &tanz : wr->taenze)
                    for (const WdsfWertung &w : tanz.wertungen)
                        if (const int id = b.richterZuOffiziellem.value(w.wertungsrichter); spalte(w.wertungsrichter) >= 0 && !w.komponenten.isEmpty())
                            (nullen(w) ? genannt : wertend).insert(id);
            for (int id : std::as_const(genannt))
                if (!wertend.contains(id))
                    setzeAjsAusgefallen(r.ajs, id, true);
            for (const WdsfRunde *wr : std::as_const(q.jeStarter))
                for (const WdsfTanz &tanz : wr->taenze) {
                    const int ti = tanzindex(tanz.name, taenze);
                    if (ti >= 0 && !tanz.gruppentanz)
                        r.ajs.tanzarten[static_cast<std::size_t>(ti)] = AjsTanzart::Solo;
                    for (const WdsfWertung &w : tanz.wertungen) {
                        if (!tanz.gruppentanz || !b.richterZuOffiziellem.value(w.wertungsrichter))
                            continue;
                        if (wert(w, "tq") != wert(w, "ps") || wert(w, "mm") != wert(w, "cp"))
                            r.ajs.kriterien = 4;
                        else if (r.ajs.kriterien == 1 && wert(w, "tq") != wert(w, "mm"))
                            r.ajs.kriterien = 2;
                    }
                }
            for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
                const WdsfRunde *wr = q.jeStarter.value(r.startnummern[s]);
                if (!wr)
                    continue;
                for (const WdsfTanz &tanz : wr->taenze) {
                    const int ti = tanzindex(tanz.name, taenze);
                    if (ti < 0) {
                        if (!fremdeTaenze.contains(tanz.name))
                            fremdeTaenze << tanz.name;
                        continue;
                    }
                    for (const WdsfWertung &w : tanz.wertungen) {
                        const int id = b.richterZuOffiziellem.value(w.wertungsrichter);
                        if (spalte(w.wertungsrichter) < 0 || ajsAusgefallen(r.ajs, id))
                            continue;
                        std::vector<int> werte(ajsSpalten(r.ajs, ti).size(), -1);
                        for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten)
                            for (const char *n : namen)
                                if (QString::fromStdString(k.kuerzel).compare(QLatin1String(n), Qt::CaseInsensitive) == 0)
                                    werte[static_cast<std::size_t>(ajsSpalteDerKomponente(r.ajs, ti, k))] = wert(w, n);
                        setzeAjsWerte(r.ajs, ti, r.startnummern[s], id, werte);
                    }
                }
            }
            if (!istPlatzierungsrunde(r))
                r.zuQualifizieren = q.kreuze > 0 ? q.kreuze : weiterAus(i);
            if (const AjsAuswertung e = werteAjsRunde(t, r); !e.auswertbar)
                hinweis(WdsfVeranstaltungslader::tr("Runde %1: Die absolute Wertung ist im Programm noch nicht auswertbar (%2).")
                            .arg(q.name, e.fehler.empty() ? WdsfVeranstaltungslader::tr("Wertungen fehlen") : QString::fromStdString(e.fehler.front())));
        } else {
            // Absolute Wertung. Gruppe 0 wertet TQ (Solotanz: und PS), Gruppe 1 MM (und CP);
            // Formation: Gruppe 0 TQ und MM, Gruppe 1 TS (bei der WDSF „ps“) und CP.
            const bool formation = t.wettbewerbsart == "Formation";
            const auto gruppeVon = [&](const WdsfWertung &w) {
                const auto hat = [&](const char *k) { return w.komponenten.value(QLatin1String(k)) > 0; };
                if (formation)
                    return hat("tq") || hat("mm") ? 0 : hat("ps") || hat("cp") ? 1 : -1;
                return hat("tq") || hat("ps") ? 0 : hat("mm") || hat("cp") ? 1 : -1;
            };
            QHash<int, int> gruppeDesRichters; // WR-ID → Gruppe
            std::vector<AjsTanzart> tanzarten(taenze.size(), formation ? AjsTanzart::Solo : AjsTanzart::Gruppe);
            for (auto it = q.jeStarter.begin(); it != q.jeStarter.end(); ++it)
                for (const WdsfTanz &tanz : it.value()->taenze) {
                    if (const int ti = tanzindex(tanz.name, taenze); ti >= 0 && !formation)
                        tanzarten[static_cast<std::size_t>(ti)] = tanz.gruppentanz ? AjsTanzart::Gruppe : AjsTanzart::Solo;
                    for (const WdsfWertung &w : tanz.wertungen)
                        if (const int id = b.richterZuOffiziellem.value(w.wertungsrichter), g = gruppeVon(w); id && g >= 0)
                            gruppeDesRichters.insert(id, g);
                }
            // Lauter Nullen („nicht gewertet“): ohne Ersatz ausgefallen. Die Gruppe verrät dann nur, welche Komponente dasteht.
            QHash<int, int> nurNullen;
            for (auto it = q.jeStarter.begin(); it != q.jeStarter.end(); ++it)
                for (const WdsfTanz &tanz : it.value()->taenze)
                    for (const WdsfWertung &w : tanz.wertungen) {
                        const int id = b.richterZuOffiziellem.value(w.wertungsrichter);
                        if (!id || gruppeDesRichters.contains(id))
                            continue;
                        const auto da = [&](const char *k) { return w.komponenten.contains(QLatin1String(k)); };
                        const bool erste = da("tq") || (formation ? da("mm") : da("ps")), zweite = da("cp") || (formation ? da("ps") : da("mm"));
                        if (erste != zweite)
                            nurNullen.insert(id, erste ? 0 : 1);
                    }
            for (auto it = nurNullen.cbegin(); it != nurNullen.cend(); ++it) {
                gruppeDesRichters.insert(it.key(), it.value());
                setzeAjsAusgefallen(r.ajs, it.key(), true);
            }
            std::vector<std::vector<int>> gruppen(2);
            for (int id : richter)
                if (gruppeDesRichters.contains(id))
                    gruppen[static_cast<std::size_t>(gruppeDesRichters.value(id))].push_back(id);
            r.ajs.gruppen = gruppen;
            r.ajs.tanzarten = tanzarten;
            if (q.maxAbweichung > 0) {
                r.ajs.toleranz = hundertstel(q.maxAbweichung);
                b.toleranzGenannt.insert(ri);
            }
            bool abzug = false;
            for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
                const WdsfRunde *wr = q.jeStarter.value(r.startnummern[s]);
                if (!wr)
                    continue;
                for (const WdsfTanz &tanz : wr->taenze) {
                    const int ti = tanzindex(tanz.name, taenze);
                    if (ti < 0) {
                        if (!fremdeTaenze.contains(tanz.name))
                            fremdeTaenze << tanz.name;
                        continue;
                    }
                    const bool solo = tanzarten[static_cast<std::size_t>(ti)] == AjsTanzart::Solo;
                    double abzugPunkte = 0;
                    for (const WdsfWertung &w : tanz.wertungen) {
                        const int id = b.richterZuOffiziellem.value(w.wertungsrichter);
                        abzugPunkte = std::max(abzugPunkte, w.komponenten.value(QStringLiteral("reduction")));
                        if (!id || !gruppeDesRichters.contains(id) || nurNullen.contains(id))
                            continue;
                        const auto wert = [&](const char *k) { return hundertstel(w.komponenten.value(QLatin1String(k))); };
                        const int g = gruppeDesRichters.value(id);
                        const int w1 = formation ? (g == 0 ? wert("tq") : wert("ps")) : (g == 0 ? wert("tq") : wert("mm"));
                        const int w2 = formation ? (g == 0 ? wert("mm") : wert("cp")) : (g == 0 ? wert("ps") : wert("cp"));
                        setzeAjsWertung(r.ajs, ti, r.startnummern[s], id, w1, solo ? w2 : -1);
                    }
                    if (abzugPunkte > 0) {
                        setzeAjsAbzug(r.ajs, ti, r.startnummern[s], static_cast<int>(std::lround(abzugPunkte * 1000)),
                                      WdsfVeranstaltungslader::tr("von der WDSF übernommen").toStdString());
                        abzug = true;
                    }
                }
            }
            if (abzug)
                hinweis(WdsfVeranstaltungslader::tr("Runde %1: Abzüge der Chairperson übernommen; bitte prüfen.").arg(q.name));
            if (const AjsAuswertung e = werteAjsRunde(t, r); !e.auswertbar)
                hinweis(WdsfVeranstaltungslader::tr("Runde %1: Die absolute Wertung ist im Programm noch nicht auswertbar (%2).")
                            .arg(q.name, e.fehler.empty() ? WdsfVeranstaltungslader::tr("Wertungen fehlen") : QString::fromStdString(e.fehler.front())));
        }
        if (!fremdeTaenze.isEmpty())
            hinweis(WdsfVeranstaltungslader::tr("Runde %1: Tänze der WDSF, die das Turnier nicht hat: %2.").arg(q.name, fremdeTaenze.join(QStringLiteral(", "))));
        r.erfassteZettel = richter;
        r.zettelstandBekannt = true;
        if (i + 1 < quelle.size()) {
            r.schnitt = weiterAus(i);
            // Die verlangte Kreuzzahl nennt die WDSF nicht; für eine entschiedene Runde gilt, was weiterkam.
            if (q.art == Art::Kreuze && r.schnitt > 0)
                r.zuQualifizieren = r.schnitt;
        }
        ++b.runden;
    }
    // Vorbei ist der Wettbewerb, wenn die WDSF es sagt oder der Turniertag um ist. Der endet erst um 6 Uhr: Turniere laufen über Mitternacht.
    const QDateTime zeitpunkt = QDateTime::fromString(QString::fromStdString(jetzt), Qt::ISODate);
    const QDate turniertag = QDate::fromString(QString::fromStdString(t.datum.substr(0, 10)), Qt::ISODate);
    const bool vorbei = d.wettbewerb.status.compare(QLatin1String("Closed"), Qt::CaseInsensitive) == 0
                        || (turniertag.isValid() && zeitpunkt.isValid() && zeitpunkt.addSecs(-6 * 3600).date() > turniertag);
    const bool wdsfHatEndrunde = lage(quelle.last().name) >= 1000;
    const bool endrundeDa = static_cast<qsizetype>(t.runden.size()) == quelle.size() && wdsfHatEndrunde;
    // Zu Ende, aber ohne vollständiges Ergebnis: Das bleibt offen, und der Bericht sagt, was zu tun ist.
    if ((vorbei || wdsfHatEndrunde) && !(endrundeDa && endergebnisSteht(t))) {
        QString grund = !wdsfHatEndrunde ? WdsfVeranstaltungslader::tr("die WDSF führt keine Endrunde") : WdsfVeranstaltungslader::tr("die Endrunde ist nicht übernommen");
        if (endrundeDa) {
            const Rundenergebnis e = werteRunde(t, t.runden.back());
            grund = e.fehler.empty() ? WdsfVeranstaltungslader::tr("in der Endrunde fehlen Wertungen") : QString::fromStdString(e.fehler.front());
        }
        b.ohneEndergebnis = grund;
        hinweis(WdsfVeranstaltungslader::tr("Kein vollständiges Endergebnis (%1); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen "
                      "ergänzen oder den Ausfall erfassen und das Turnier dort abschließen.").arg(grund));
    }
    if (t.runden.empty())
        return false;
    // Kamen bei der WDSF alle weiter, ohne dass es hier nach Gleichstand aussieht, hat trotzdem niemand etwas nachträglich korrigiert.
    for (std::size_t i = 0; i + 1 < t.runden.size(); ++i)
        if (Runde &folge = t.runden[i + 1]; folge.feldBehalten.empty() && folge.startnummern == t.runden[i].startnummern && !folgefeldWarnung(t, static_cast<int>(i), regeln).empty())
            folge.feldBehalten = folge.startnummern;

    if (istRedance(static_cast<qsizetype>(t.runden.size()) - 1))
        hinweis(WdsfVeranstaltungslader::tr("Die letzte übernommene Runde ist eine Redance. Das Regelwerk im Programm führt keine Redance mehr; das Feld der "
                      "nächsten Runde (Gesetzte, direkt Qualifizierte und Qualifizierte der Redance) bitte von Hand prüfen."));
    // Der Ablauf steht an der letzten Runde bei der Wertung, mit Endergebnis beim Ergebnis: von dort geht es im Programm weiter.
    const std::string beginnVorher = t.ablauf.beginn;
    beginneTurnier(t, jetzt);
    beginneErsteRunde(t, jetzt); // geht gleich in die Wertung
    t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    begrenzeSchritt(t);
    if (endrundeDa && endergebnisSteht(t))
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis; // nichts mehr zu erfassen

    // Beginn und Ende kennt die WDSF nicht. Ist die Endrunde schon getanzt, wäre die Zeit der Übernahme als Beginn erfunden.
    if (wdsfHatEndrunde)
        t.ablauf.beginn = beginnVorher;
    // Vorbei und mit Endergebnis: abgeschlossen.
    if (endrundeDa && vorbei && endergebnisSteht(t)) {
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        // Frühere Fassungen trugen hier die Zeit der Übernahme ein; an einem anderen Tag hat das Turnier nicht begonnen.
        if (!t.datum.empty() && t.ablauf.beginn.substr(0, 10) != t.datum.substr(0, 10))
            t.ablauf.beginn.clear();
        ++b.abgeschlossen;
    }

    // Plätze des Programms gegen die der WDSF, soweit das Turnier dort zu Ende ist.
    if (endrundeDa && endergebnisSteht(t)) {
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
        QStringList anders;
        int verglichen = 0;
        for (const WdsfTeilnehmer &p : d.teilnehmer) {
            const int starter = b.starterZuTeilnehmer.value(p.id);
            const Meldung *m = starter ? meldungVon(t, starter) : nullptr;
            if (!m || p.platz <= 0 || p.runden.isEmpty())
                continue;
            ++verglichen;
            const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &e) { return e.startnummer == m->startnummer; });
            if (z == g.zeilen.end() || z->platz.von != p.platz)
                anders << QStringLiteral("%1 (WDSF %2, Programm %3)")
                              .arg(m->startnummer).arg(p.platz).arg(z == g.zeilen.end() ? QStringLiteral("–") : QString::fromStdString(platzText(z->platz)));
        }
        b.plaetzeVerglichen += verglichen;
        b.plaetzeGleich += verglichen - static_cast<int>(anders.size());
        if (!anders.isEmpty())
            hinweis(WdsfVeranstaltungslader::tr("Plätze weichen von der WDSF ab bei Startnummer %1.").arg(anders.join(QStringLiteral(", "))));
    }
    return true;
}

} // namespace tz
