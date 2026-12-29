#include "videoautomatik.h"

#include "kern/auslosung.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>

#include <algorithm>

namespace tz {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("tz::VideoSteuerung", text); }

// Alle Seiten einer Tafel; leer, wenn es nichts zu zeigen gibt oder es mehr als `hoechstens` sind.
QList<Automatikschritt> tafeln(const Veranstaltung &v, Videowahl w, int sekunden, int hoechstens)
{
    QList<Automatikschritt> aus;
    const Videoszene s = baueVideoszene(v, w);
    if (s.form == Videoform::Leer || s.seiten > hoechstens)
        return aus;
    for (w.seite = 0; w.seite < s.seiten; ++w.seite)
        aus << Automatikschritt{w, sekunden, false, false};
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
    return {w, 8, true, false};
}

void laufendes(Automatikplan &p, const Veranstaltung &v, const Turnier &t)
{
    Videowahl w;
    w.turnier = p.turnier;
    const Turnierablauf &a = t.ablauf;
    if (a.schritt == Ablaufschritt::Pruefung || a.schritt == Ablaufschritt::Checkin) {
        p.schritte << bauchbinde(w, videoTurnierName(t), tr("Gleich geht es los"));
        return;
    }
    if (a.runde < 0 || a.runde >= static_cast<int>(t.runden.size()))
        return;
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
        paare = einteilung(v, t, w);
        if (paare.isEmpty())
            paare = qualifizierte();
        // Welcher Tanz läuft, weiß das Programm nur, wenn es einen gibt.
        const Runde &r = t.runden[static_cast<std::size_t>(a.runde)];
        if (r.einzelvortrag || effektiveTaenze(t, r).size() == 1) {
            Videowahl tanz = w;
            tanz.bild = Videobild::Tanz;
            p.schritte << Automatikschritt{tanz, 8, true, false};
        } else {
            p.schritte << bauchbinde(w, videoTurnierName(t), videoRundenName(t, a.runde));
        }
    } else {
        // Qualifikation: Die Entscheidung fällt gerade. Danach steht die Siegerehrung aus.
        p.hinweis = tr("bis zur nächsten Runde oder bis das Turnier abgeschlossen ist, bleibt das Bild frei");
        return;
    }
    p.runde = a.runde;
    for (Automatikschritt &x : paare)
        x.folgerunde = a.runde > 0;
    p.schritte = paare + p.schritte;
}

} // namespace

Automatikplan videoAutomatik(const Veranstaltung &v, const std::function<bool(const Turnier &)> &gehoertDazu, const QDateTime &jetzt)
{
    Automatikplan p;
    int erstes = -1, fertig = -1;
    QDateTime ende;
    bool ohneAblauf = false;
    for (int i = 0; i < static_cast<int>(v.turniere.size()) && p.turnier < 0; ++i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        if (!gehoertDazu(t))
            continue;
        if (erstes < 0)
            erstes = i;
        if (t.ablauf.zustand == Ablaufzustand::Laeuft)
            p.turnier = i;
        else if (t.ablauf.zustand == Ablaufzustand::Unbestimmt && turnierstand(t).zustand == Turnierzustand::Laeuft)
            ohneAblauf = true;
        // Nur wer „Turnier abschließen“ gewählt hat; eine fertig gewertete Endrunde genügt nicht.
        const QDateTime e = QDateTime::fromString(QString::fromStdString(t.ablauf.ende), Qt::ISODate);
        if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen && e.isValid() && e <= jetzt
            && e.secsTo(jetzt) < kAutomatikErgebnisMinuten * 60 && (fertig < 0 || e >= ende) && videoErgebnisSteht(t)) {
            fertig = i;
            ende = e;
        }
    }
    if (p.turnier >= 0) {
        laufendes(p, v, v.turniere[static_cast<std::size_t>(p.turnier)]);
    } else if (ohneAblauf) {
        p.hinweis = tr("das laufende Turnier ist nicht im geführten Ablauf");
    } else {
        Videowahl w;
        w.turnier = p.turnier = fertig >= 0 ? fertig : erstes;
        w.jetzt = jetzt;
        if (fertig >= 0) {
            w.bild = Videobild::Ergebnis;
            p.schritte = tafeln(v, w, 12, 99);
            if (!p.schritte.isEmpty()) { // Seite 1 ist die Endrunde, sie kehrt wieder
                Automatikschritt x = p.schritte.first();
                x.wiederholt = true;
                p.schritte << x;
            }
        }
        w.bild = Videobild::AlsNaechstes;
        w.jetzt = QDateTime(); // auf Sendung rückt die Zeit nach
        if (baueVideoszene(v, w).form != Videoform::Leer)
            p.schritte << Automatikschritt{w, 8, true, false};
        if (p.schritte.isEmpty())
            p.hinweis = tr("es läuft kein Turnier, und im Zeitplan kommt nichts mehr");
    }

    p.turnierId = p.turnier < 0 ? 0 : v.turniere[static_cast<std::size_t>(p.turnier)].id;
    // Die Zeiten aus dem Zeitplan rücken jede Minute und zählen nicht mit.
    p.lage = QStringLiteral("%1/%2/%3").arg(p.turnierId).arg(p.runde).arg(p.schritte.size());
    for (const Automatikschritt &x : std::as_const(p.schritte)) {
        p.lage += QStringLiteral("|%1").arg(static_cast<int>(x.wahl.bild));
        if (ausZeitplan(x.wahl.bild))
            continue;
        const Videoszene s = baueVideoszene(v, x.wahl);
        p.lage += s.titel + s.untertitel + s.nummern.join(QLatin1Char(','));
        for (const Videozeile &z : s.zeilen)
            p.lage += z.links + z.mitte + z.rechts;
    }
    return p;
}

} // namespace tz
