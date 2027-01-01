#include "videoautomatik.h"

#include "sprache.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCoreApplication>

#include <algorithm>
#include <functional>
#include <utility>

namespace tz {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("tz::VideoSteuerung", text); }

// Was der Schritt zeigt. Die Zeiten aus dem Zeitplan rücken jede Minute und zählen nicht mit.
QString inhalt(const Veranstaltung &v, const Automatikschritt &x)
{
    QString aus = QString::number(static_cast<int>(x.wahl.bild));
    if (ausZeitplan(x.wahl.bild))
        return aus;
    const Videoszene s = baueVideoszene(v, x.wahl);
    aus += s.titel + s.untertitel + s.nummern.join(QLatin1Char(','));
    for (const Videozeile &z : s.zeilen)
        aus += z.links + z.mitte + z.rechts;
    return aus;
}

// Alle Seiten einer Tafel; leer, wenn es nichts zu zeigen gibt oder es mehr als `hoechstens` sind.
QList<Automatikschritt> tafeln(const Veranstaltung &v, Videowahl w, int sekunden, int hoechstens)
{
    QList<Automatikschritt> aus;
    const Videoszene s = baueVideoszene(v, w);
    if (s.form == Videoform::Leer || s.seiten > hoechstens)
        return aus;
    for (w.seite = 0; w.seite < s.seiten; ++w.seite)
        aus << Automatikschritt{.wahl = w, .sekunden = sekunden};
    return aus;
}

QList<Automatikschritt> einteilung(const Veranstaltung &v, const Turnier &t, Videowahl w)
{
    const Rundenauslosung &a = t.runden[static_cast<std::size_t>(w.runde)].auslosung;
    if (a.gruppen.empty() || !auslosungPasst(t, t.runden[static_cast<std::size_t>(w.runde)]))
        return {};
    w.bild = Videobild::Einteilung;
    QList<Automatikschritt> aus;
    // Einzelvorträge stehen in einer einzigen Liste, jeder in seiner eigenen „Gruppe“.
    const int gruppen = t.runden[static_cast<std::size_t>(w.runde)].einzelvortrag ? 1 : static_cast<int>(a.gruppen.front().size());
    for (w.gruppe = 0; w.gruppe < gruppen; ++w.gruppe) {
        const QList<Automatikschritt> x = tafeln(v, w, 10, kAutomatikTafeln);
        if (x.isEmpty() || aus.size() + x.size() > kAutomatikTafeln)
            return {};
        aus += x;
    }
    return aus;
}

Automatikschritt bauchbinde(Videowahl w, const QString &oben, const QString &unten)
{
    w.bild = Videobild::Infotext;
    w.text1 = oben;
    w.text2 = unten;
    return {.wahl = w, .wiederholt = true};
}

bool hatWertungen(const Runde &r)
{
    for (const auto &tanz : r.wertungen)
        for (const auto &paar : tanz)
            if (std::any_of(paar.begin(), paar.end(), [](int x) { return x != 0; }))
                return true;
    return !r.ajs.wertungen.empty();
}

// Wann „Turnier abschließen“ gewählt wurde. `ablauf.ende` taugt nur als Ersatz: Es steht schon mit der
// ESV-Datei fest und bleibt beim Wiederöffnen stehen.
QDateTime abschlusszeit(const Turnier &t)
{
    if (t.ablauf.zustand != Ablaufzustand::Abgeschlossen)
        return {};
    const auto it = std::find_if(t.ablauf.vermerke.rbegin(), t.ablauf.vermerke.rend(), [](const Vermerk &x) { return x.art == "Abschluss"; });
    return QDateTime::fromString(QString::fromStdString(it != t.ablauf.vermerke.rend() ? it->zeitpunkt : t.ablauf.ende), Qt::ISODate);
}

// Wo getanzt wird, geht vor. Ein zur Korrektur wieder geöffnetes Turnier steht auf Turnierende.
int nachrang(Ablaufschritt s)
{
    return s == Ablaufschritt::Turnierende ? 3 : s == Ablaufschritt::Pruefung || s == Ablaufschritt::Checkin ? 2 : s == Ablaufschritt::Endrundenergebnis ? 1 : 0;
}

void laufendes(Automatikplan &p, const Veranstaltung &v, const Turnier &t, bool einteilungNamen)
{
    Videowahl w;
    w.namen = einteilungNamen;
    w.turnier = p.turnier;
    const Turnierablauf &a = t.ablauf;
    if (a.schritt == Ablaufschritt::Pruefung || a.schritt == Ablaufschritt::Checkin) {
        const Englischbereich bereich(videoEnglisch(t));
        p.schritte << bauchbinde(w, videoKlassenName(v, t), tr("Gleich geht es los"));
        return;
    }
    if (a.runde < 0 || a.runde >= static_cast<int>(t.runden.size()))
        return;
    // Zurück an einer früheren Runde: Dort wird berichtigt, nicht getanzt. Kleines und Großes Finale stehen nebeneinander.
    const Runde &r = t.runden[static_cast<std::size_t>(a.runde)];
    if (a.runde + 1 < static_cast<int>(t.runden.size()) && !istPlatzierungsrunde(r)) {
        p.hinweis = tr("der Ablauf steht auf einer früheren Runde");
        return;
    }
    const auto qualifizierte = [&] {
        if (a.runde == 0)
            return QList<Automatikschritt>();
        Videowahl q = w;
        q.bild = Videobild::Qualifizierte;
        q.runde = a.runde - 1;
        return tafeln(v, q, 10, kAutomatikTafeln);
    };
    QList<Automatikschritt> paare;
    if (a.schritt == Ablaufschritt::Rundenermittlung) {
        paare = qualifizierte();
    } else if (a.schritt == Ablaufschritt::Wertung) {
        w.runde = a.runde;
        if (!hatWertungen(r)) // sonst ist die Runde schon im Gang, womöglich beim nächsten Tanz mit anderen Gruppen
            paare = einteilung(v, t, w);
        if (paare.isEmpty())
            paare = qualifizierte();
        // Welcher Tanz läuft, weiß das Programm nur, wenn es einen gibt.
        if (r.einzelvortrag || effektiveTaenze(t, r).size() == 1) {
            Videowahl tanz = w;
            tanz.bild = Videobild::Tanz;
            p.schritte << Automatikschritt{.wahl = tanz, .wiederholt = true};
        } else {
            const Englischbereich bereich(videoEnglisch(t));
            p.schritte << bauchbinde(w, videoKlassenName(v, t), videoRundenName(v, t, a.runde));
        }
    } else {
        // Qualifikation: Die Entscheidung fällt gerade. Danach steht die Siegerehrung aus.
        p.hinweis = tr("bis zur nächsten Runde oder bis das Turnier abgeschlossen ist, bleibt das Bild frei");
        return;
    }
    for (Automatikschritt &x : paare)
        x.wartetAuf = a.runde > 0 ? a.runde : -1;
    p.schritte = paare + p.schritte;
}

} // namespace

Automatikplan videoAutomatik(const Veranstaltung &alle, const std::function<bool(const Turnier &)> &gehoertDazu, const QDateTime &jetzt, bool einteilungNamen)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    Automatikplan p;
    int erstes = -1;
    QList<std::pair<QDateTime, int>> fertige;
    bool ohneAblauf = false;
    // Nur wer „Turnier abschließen“ gewählt hat; eine fertig gewertete Endrunde genügt nicht.
    const auto pruefeFertig = [&](const Turnier &getanzt, int i) {
        const QDateTime e = abschlusszeit(getanzt);
        if (e.isValid() && e <= jetzt && e.secsTo(jetzt) < kAutomatikErgebnisMinuten * 60 && videoErgebnisSteht(v, getanzt))
            fertige.emplaceBack(e, i);
    };
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        // Gemeinsam getanzt: Das andere Turnier wird mit dem führenden fertig und zeigt sein eigenes Ergebnis.
        if (const Turnier *f = fuehrendesTurnier(v, t)) {
            if (gehoertDazu(*f))
                pruefeFertig(*f, i);
            continue;
        }
        if (!gehoertDazu(t))
            continue;
        if (erstes < 0)
            erstes = i;
        if (t.ablauf.zustand == Ablaufzustand::Laeuft) {
            if (p.turnier < 0 || nachrang(t.ablauf.schritt) < nachrang(v.turniere[static_cast<std::size_t>(p.turnier)].ablauf.schritt))
                p.turnier = i;
        }
        else if (t.ablauf.zustand == Ablaufzustand::Unbestimmt && turnierstand(t).zustand == Turnierzustand::Laeuft)
            ohneAblauf = true;
        pruefeFertig(t, i);
    }
    p.laeuft = p.turnier >= 0 || ohneAblauf;
    // Das zuletzt abgeschlossene Turnier. Dahinter ältere Sichtungen: Ihre Seiten kommen in Blöcken und sind
    // vielleicht noch nicht alle gezeigt.
    std::sort(fertige.begin(), fertige.end(), [](const auto &a, const auto &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    const auto getanztIn = [&](int i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        const Turnier *f = fuehrendesTurnier(v, t);
        return f ? f->id : t.id;
    };
    const int fertig = fertige.isEmpty() ? -1 : fertige.first().second;
    QList<Automatikschritt> ergebnis;
    for (const auto &[ende, i] : std::as_const(fertige)) {
        // Seite 1 ist die ganze Endrunde; eine Sichtung hat keine, dort braucht es alle Seiten (jede Klasse).
        const bool sichtung = istSichtung(v.turniere[static_cast<std::size_t>(i)]);
        if (getanztIn(i) != getanztIn(fertig) && !sichtung)
            continue;
        Videowahl w;
        w.turnier = i;
        w.bild = Videobild::Ergebnis;
        for (Automatikschritt x : tafeln(v, w, 12, 99).mid(0, sichtung ? 99 : p.turnier >= 0 ? 1 : kAutomatikTafeln)) {
            x.wartetAuf = kAutomatikErgebnis;
            x.merkmal = inhalt(v, x);
            x.abschlussVor = static_cast<int>(ende.secsTo(jetzt));
            ergebnis << x;
        }
    }
    if (p.turnier >= 0) {
        laufendes(p, v, v.turniere[static_cast<std::size_t>(p.turnier)], einteilungNamen);
    } else if (ohneAblauf) {
        p.hinweis = tr("das laufende Turnier ist nicht im geführten Ablauf");
    } else {
        Videowahl w;
        w.turnier = p.turnier = fertig >= 0 ? fertig : erstes;
        w.jetzt = jetzt;
        if (!ergebnis.isEmpty()) { // Seite 1 kehrt wieder
            for (const Automatikschritt &x : std::as_const(ergebnis))
                if (x.wahl.seite == 0 && getanztIn(x.wahl.turnier) == getanztIn(fertig)) { // gemeinsam getanzt: jedes Turnier
                    p.schritte << x;
                    p.schritte.last().wiederholt = true;
                }
        }
        w.bild = Videobild::AlsNaechstes;
        w.jetzt = QDateTime(); // auf Sendung rückt die Zeit nach
        if (baueVideoszene(v, w).form != Videoform::Leer)
            p.schritte << Automatikschritt{.wahl = w, .wiederholt = true};
        if (p.schritte.isEmpty() && ergebnis.isEmpty())
            p.hinweis = tr("es läuft kein Turnier, und im Zeitplan kommt nichts mehr");
    }

    p.schritte = ergebnis + p.schritte;
    // Womit die Automatik von vorn beginnt, wenn es sich ändert.
    p.lage = QString::number(p.turnier < 0 ? 0 : v.turniere[static_cast<std::size_t>(p.turnier)].id);
    for (Automatikschritt &x : p.schritte) {
        x.turnierId = x.wahl.turnier < 0 ? 0 : v.turniere[static_cast<std::size_t>(x.wahl.turnier)].id;
        p.lage += QStringLiteral("|%1/%2").arg(x.wartetAuf).arg(inhalt(v, x));
    }
    return p;
}

} // namespace tz
