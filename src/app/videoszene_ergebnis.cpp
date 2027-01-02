// Videoausgabe, erste Schicht: das Endergebnis – Ergebnisliste, Podest, Siegerehrung, Wertung, Sichtung
// (Überblick in videoszene.h). Nur wenn die Endrunde vollständig und fehlerfrei ausgewertet ist.
#include "videoszene_intern.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace tz {

namespace {

// Platzfeld einer Ergebniszeile: "1.", "8.–9.". Wer keinen Platz hat, bekommt ein
// graues „–“ und „ohne Platz“ in Worten; den Grund nennt die Einblendung nicht.
void setzePlatz(Videozeile &zeile, const Ergebniszeile &z)
{
    const bool ohne = z.platz.ohnePlatz(); // bei der WDSF ist auch ein disqualifiziertes Paar platziert (Letzter der Runde)
    zeile.links = ohne ? QStringLiteral("–") : q(platzText(z.platz));
    if (!ohne && z.status == Ergebnisstatus::Disqualifiziert)
        zeile.links += QStringLiteral(" D"); // wie auf den Listen
    zeile.rang = ohne ? kOhnePlatz : z.platz.von;
    if (ohne)
        zeile.rechtsUnten = tr("ohne Platz");
}

// Die eingestuften Paare einer Sichtung mit ihrer Klasse, nach Startnummern.
Videoszene sichtungsliste(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const AjsAuswertung e = werteAjsRunde(t, t.runden.back());
    if (!videoErgebnisSteht(v, t) || !e.auswertbar)
        return leereSzene(tr("Das Ergebnis steht erst nach der vollständigen und fehlerfreien Auswertung "
                             "der Endrunde."));
    Videoszene s;
    QList<Videozeile> alle;
    for (const AjsPaarergebnis &p : e.paare) {
        if (p.letzter || p.klasse.empty())
            continue;
        Videozeile z = zeileFuer(v, t, p.startnummer, s);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(p.startnummer);
        z.links = z.nummer;
        z.rechtsUnten = z.rechts;
        z.rechts = anzeigeBezeichnung(q(p.klasse));
        alle.append(z);
    }
    std::stable_sort(alle.begin(), alle.end(), [](const Videozeile &x, const Videozeile &y) { return x.nummer.toInt() < y.nummer.toInt(); });
    s.form = Videoform::Liste;
    if (alle.isEmpty() || !setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Ergebnis der Sichtung");
    s.untertitel = verbinde(videoTurnierName(t), seitenText(s, w.seite));
    return s;
}

} // namespace

// Sichtung (TAF): Das Ergebnis ist die Klasse, es gibt weder Plätze noch Sieger. Die Stufenwerte sind intern.
// Ohne Wert: Das Bild sieht aus wie bei jedem anderen Turnier.
std::optional<Videoszene> sichtungsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    if (w.bild == Videobild::Ergebnis)
        return sichtungsliste(v, t, w);
    for (Videobild b : {Videobild::Podest, Videobild::Siegerehrung, Videobild::Wertung, Videobild::Zwischenstand, Videobild::Tanzpunkte, Videobild::KissAndCry})
        if (w.bild == b)
            return leereSzene(tr("Eine Sichtung vergibt keine Plätze; dafür „Ergebnis“ wählen."));
    return std::nullopt;
}

namespace {

// Was gegen Ergebnis, Podest und Siegerehrung spricht; leer = nichts.
QString ergebnissperre(const Veranstaltung &v, const Turnier &t, const Turnier &getanzt, Videobild bild)
{
    // Die Liste nennt auch die Ausgeschiedenen; ihr Platz kommt aus den Kreuzen, ihr Fehlen aus dem alten Feld.
    if (bild == Videobild::Ergebnis)
        for (int ri = 0; ri + 1 < static_cast<int>(getanzt.runden.size()); ++ri)
            if (const std::string warnung = folgefeldWarnung(getanzt, ri, regelnDesTurniers(v, getanzt)); !warnung.empty())
                return tr("Ergebnis wird geprüft. %1").arg(q(warnung));
    if (videoStichrundeOffen(v, t))
        return tr("Eine Stichrunde ist noch nicht ausgewertet.");
    if (!videoErgebnisSteht(v, t))
        return tr("Das Ergebnis steht erst nach der vollständigen und fehlerfreien Auswertung "
                  "der Endrunde.");
    return QString();
}

Videoszene siegerehrungsszene(const Veranstaltung &v, const Turnier &t, const Turnierendstand &stand, const Videowahl &w)
{
    const Gesamtergebnis &g = stand.ergebnis;
    if (!gueltig(g.zeilen, w.platz))
        return leereSzene(tr("Kein Platz gewählt."));
    const Ergebniszeile &z = g.zeilen[static_cast<std::size_t>(w.platz)];
    const bool abweichend = starterAbweichend(v, t);
    if (z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz())
        return leereSzene(abweichend ? tr("Diese Startnummer gehört nicht zur Siegerehrung.") : tr("Dieses Paar gehört nicht zur Siegerehrung."));
    if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
        return leereSzene(abweichend ? tr("Diese Startnummer hat keinen Platz.") : tr("Dieses Paar hat keinen Platz."));
    const Starter *st = starterMitNummer(v, *stand.getanzt, z.startnummer);
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.kennung = q(platzText(z.platz));
    s.rang = z.platz.von;
    s.sieger = z.platz.von == 1; // auch bei geteiltem ersten Platz
    s.titel = st ? q(anzeigename(*st)) : tr("Startnummer %1").arg(z.startnummer);
    s.titelKurz = st ? kurzfassungen(*st) : QStringList();
    if (st)
        setzeHerkunft(s, st->verein, t);
    // Wofür, steht über dem Balken; darunter, woher das Paar kommt.
    s.oberzeile = verbinde(s.sieger ? tr("Sieger") : QString(), videoTurnierName(t));
    if (st)
        setzeUntertitel(s, QString(), vereinVon(*st));
    return s;
}

Videoszene podestszene(const Veranstaltung &v, const Turnier &t, const Turnierendstand &stand)
{
    const Turnier &getanzt = *stand.getanzt;
    Videoszene s;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz() || z.platz.von > 3)
            continue;
        const Starter *st = starterMitNummer(v, getanzt, z.startnummer);
        Videozeile zeile = zeileFuer(v, getanzt, z.startnummer, s);
        setzePlatz(zeile, z);
        if (!st)
            zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
        s.zeilen.append(zeile);
    }
    if (s.zeilen.size() > 4)
        return leereSzene(tr("Mehr als vier auf den ersten drei Plätzen; dafür „Ergebnis“ wählen."));
    s.form = Videoform::Podest;
    s.titel = tr("Siegerehrung");
    s.untertitel = videoTurnierName(t);
    return s;
}

Videoszene ergebnisliste(const Veranstaltung &v, const Turnier &t, const Turnierendstand &stand, const Videowahl &w)
{
    const Turnier &getanzt = *stand.getanzt;
    Videoszene s;
    QList<Videozeile> alle;
    int endrunde = 0;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        const Starter *st = starterMitNummer(v, getanzt, z.startnummer);
        Videozeile zeile = zeileFuer(v, getanzt, z.startnummer, s);
        setzePlatz(zeile, z);
        if (!st)
            zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
        alle.append(zeile);
        if (gehoertZurSiegerehrung(stand, z) && zeile.rang != kOhnePlatz) // auch Platz 3 aus der Battle davor
            ++endrunde;
    }
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite, endrunde))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Ergebnis");
    s.untertitel = verbinde(videoTurnierName(t), seitenText(s, w.seite));
    return s;
}

} // namespace

// Ergebnis, Podest und Siegerehrung.
Videoszene ergebnisszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    // Gemeinsam getanzte Turniere: jedes mit seinen Paaren und Plätzen (TSO F I 7.1.10).
    const Turnierendstand stand = endstandDesTurniers(v, t);
    if (const QString sperre = ergebnissperre(v, t, *stand.getanzt, w.bild); !sperre.isEmpty())
        return leereSzene(sperre);
    if (stand.ergebnis.zeilen.empty())
        return leereSzene(tr("Das Gesamtergebnis ist leer."));
    if (w.bild == Videobild::Siegerehrung)
        return siegerehrungsszene(v, t, stand, w);
    return w.bild == Videobild::Podest ? podestszene(v, t, stand) : ergebnisliste(v, t, stand, w);
}

namespace {

// Was in der Wertung einer Endrunde zusammengehört.
struct Wertungsdaten {
    Turnierendstand stand; // gemeinsam getanzt: die Paare dieses Turniers mit ihren Plätzen
    int ri = 0;            // die gezeigte Endrunde
    Endrundenauswertung e; // nach dem Skatingsystem …
    AjsAuswertung punkte;  // … oder absolut
    Tanzteil teil;
    bool kategorien = false; // ein Vortrag mit absoluter Wertung: TQ, MM, TS, CP
    QList<Videozeile> kategorienzeilen;
    std::vector<std::size_t> offeneSpalten; // Wertungsrichter einer offenen Platzwertung
    bool gleichstand = false;
    bool stichrunde = false;

    const Turnier &getanzt() const { return *stand.getanzt; }
    const Runde &runde() const { return getanzt().runden[static_cast<std::size_t>(ri)]; }
};

// Was gegen die Wertung spricht; leer = nichts.
QString wertungssperre(const Veranstaltung &v, const Turnier &t, const Turnier &getanzt, int runde)
{
    // Das Kleine Finale zeigt seine Wertung, sobald es selbst gewertet ist.
    if (videoNachrangig(getanzt, runde) && videoWertungSteht(getanzt, runde))
        return QString();
    if (videoStichrundeOffen(v, t))
        return tr("Eine Stichrunde ist noch nicht ausgewertet.");
    if (!videoErgebnisSteht(v, t))
        return tr("Die Wertung wird erst nach der vollständigen und fehlerfreien Auswertung "
                  "der Endrunde gezeigt.");
    return QString();
}

bool rundeMitPlaetzen(const Turnier &t, int i)
{
    if (!gueltig(t.runden, i))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(i)];
    return erfassungsart(r) == Erfassungsart::Plaetze || (istAjsRunde(r) && istPlatzierungsrunde(r));
}

// Spaltenköpfe der Wertung; `d` erhält, was die Zeilen dafür brauchen.
void setzeWertungsspalten(Videoszene &s, Wertungsdaten &d, const Veranstaltung &v, const Videowahl &w)
{
    const Turnier &getanzt = d.getanzt();
    const Runde &r = d.runde();
    const bool ajs = istAjsRunde(r);
    d.teil = setzeTanzspalten(s, effektiveTaenze(getanzt, r), w);
    if (ajs && d.punkte.art == AjsErgebnisart::Punkte && s.summenspalte)
        s.spalten.last() = tr("Gesamt");
    beschrifteSumme(s, d.teil);
    // Ein Vortrag mit offener Platzwertung (Formation, G I 17.2): die Plätze der
    // Wertungsrichter, wie sie im Saal gezeigt werden, erst die unteren
    // (G I 18.4). Eine Spalte „Vortrag“ sagte nichts über den Platz hinaus.
    d.kategorien = ajs && r.einzelvortrag && effektiveTaenze(getanzt, r).size() == 1;
    if (d.kategorien) {
        s.spalten.clear();
        d.kategorienzeilen = kategorienListe(s, v, getanzt, r, d.punkte, 0);
    }
    if (videoOffenePlaetze(r)) {
        s.spalten.clear();
        for (const auto &[spalte, kennung] : offeneWertung(v, getanzt, r)) {
            d.offeneSpalten.push_back(spalte);
            s.spalten << kennung;
        }
    }
}

// Zahlen eines Paars bei absoluter Wertung.
void setzePunktwerte(Videozeile &zeile, const Wertungsdaten &d, int startnummer, bool summenspalte)
{
    if (!d.kategorien) {
        if (const AjsPaarergebnis *x = ajsPaar(d.punkte, startnummer))
            zeile.werte = ajsWerte(d.punkte, *x, summenspalte);
        return;
    }
    for (std::size_t k = 0; k < d.punkte.rangfolge.size(); ++k)
        if (d.punkte.paare[d.punkte.rangfolge[k]].startnummer == startnummer) {
            zeile.werte = d.kategorienzeilen[static_cast<qsizetype>(k)].werte;
            zeile.kuerzel = d.kategorienzeilen[static_cast<qsizetype>(k)].kuerzel;
        }
}

// Zahlen eines Paars nach dem Skatingsystem, `i` ist seine Stelle im Starterfeld.
void setzePlatzwerte(Videozeile &zeile, const Wertungsdaten &d, std::size_t i, bool summenspalte)
{
    const Runde &r = d.runde();
    for (std::size_t k : d.offeneSpalten)
        if (k < r.wertungen[0][i].size())
            zeile.werte << QString::number(r.wertungen[0][i][k]);
    if (d.offeneSpalten.empty())
        for (const std::vector<double> &tanz : d.e.ergebnis.tanzplaetze)
            zeile.werte << zahl(tanz[i]);
    if (summenspalte)
        zeile.werte << zahl(d.e.ergebnis.plaetze[i].summe);
}

// Platz wie in der Ergebnisliste (Disqualifikation, Stichrunde), dazu die Zahlen.
Videozeile wertungszeile(Videoszene &s, Wertungsdaten &d, const Veranstaltung &v, const Ergebniszeile &z, std::size_t i)
{
    Videozeile zeile = zeileFuer(v, d.getanzt(), z.startnummer, s);
    setzePlatz(zeile, z);
    if (zeile.mitte.isEmpty())
        zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
    // Ohne Platz auch keine Zahlen: Tanzsiege oder die niedrigste Summe
    // widersprächen sonst dem Platz am Ende. Kein Grund, nur neutral.
    if (zeile.rang == kOhnePlatz) {
        zeile.rechts = tr("ohne Platz");
        zeile.rechtsUnten.clear();
    } else if (z.status == Ergebnisstatus::Disqualifiziert) { // WDSF: Letzter der Runde, mit Platz, aber ebenso ohne Zahlen
        zeile.rechts.clear(); // sonst stünde der Verein in den Zahlenspalten
        zeile.rechtsUnten.clear();
    } else if (istAjsRunde(d.runde())) {
        setzePunktwerte(zeile, d, z.startnummer, s.summenspalte);
    } else {
        setzePlatzwerte(zeile, d, i, s.summenspalte);
        const Endplatz &p = d.e.ergebnis.plaetze[i];
        d.stichrunde = d.stichrunde || z.nachStichrunde;
        d.gleichstand = d.gleichstand || (p.regel > 9 && !p.geteilt);
    }
    return zeile;
}

// Für Zuschauer: wie die Zahlen zu lesen sind.
QString wertungserklaerung(const Wertungsdaten &d, bool summenspalte)
{
    if (istAjsRunde(d.runde()) && d.punkte.art == AjsErgebnisart::Punkte)
        return tr("Höchste Punktzahl gewinnt");
    if (!d.offeneSpalten.empty())
        return videoNachrangig(d.getanzt(), d.ri) ? tr("1 = bester Platz in diesem Finale, die Mehrheit entscheidet")
                                                  : tr("Plätze der Wertungsrichter, die Mehrheit entscheidet");
    if (!summenspalte)
        return QString();
    if (d.stichrunde)
        return tr("Niedrigste Summe gewinnt, Platz 1 nach Stichrunde");
    return d.gleichstand ? tr("Niedrigste Summe gewinnt, bei Gleichstand die Skatingregel") : tr("Niedrigste Summe gewinnt");
}

void setzeWertungskopf(Videoszene &s, const Wertungsdaten &d, const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const Turnier &getanzt = d.getanzt();
    s.titel = tr("Wertung %1").arg(videoRundenName(v, getanzt, d.ri));
    if (d.teil.geteilt)
        s.titel += QStringLiteral(", ") + d.teil.text();
    const QString erklaerung = wertungserklaerung(d, s.summenspalte);
    QString worum = verbinde(videoTurnierName(t), umPlaetze(getanzt, d.ri));
    if (!partnerturniere(v, getanzt).empty()) // die Tanzplätze zählen über alle Klassen
        worum = verbinde(worum, tr("gemeinsam gewertet"));
    s.untertitel = verbinde(verbinde(worum, erklaerung), seitenText(s, w.seite));
    // Im schmalen Feld eines Satzes erst die Erklärung kürzen, dann weglassen; die Seitenzahl bleibt.
    if (d.stichrunde || d.gleichstand)
        s.untertitelKurz << verbinde(verbinde(worum, tr("Niedrigste Summe gewinnt")), seitenText(s, w.seite));
    if (!erklaerung.isEmpty())
        s.untertitelKurz << verbinde(worum, seitenText(s, w.seite));
    if (d.kategorien)
        setzeLegende(s, d.runde());
}

} // namespace

Videoszene wertungsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    Wertungsdaten d;
    d.stand = endstandDesTurniers(v, t);
    const Turnier &getanzt = d.getanzt();
    if (const QString sperre = wertungssperre(v, t, getanzt, w.runde); !sperre.isEmpty())
        return leereSzene(sperre);
    // Die gewählte Endrunde (z. B. Kleines Finale), sonst die letzte.
    d.ri = rundeMitPlaetzen(getanzt, w.runde) ? w.runde : static_cast<int>(getanzt.runden.size()) - 1;
    if (!rundeMitPlaetzen(getanzt, d.ri))
        return leereSzene(tr("Die Wertung je Tanz gibt es nur in Endrunden."));
    const Runde &r = d.runde();
    if (istAjsRunde(r))
        d.punkte = werteAjsRunde(getanzt, r);
    else
        d.e = werteEndrundeImTurnier(getanzt, r);
    if (!(istAjsRunde(r) ? d.punkte.auswertbar : d.e.auswertbar))
        return leereSzene(tr("Diese Endrunde ist noch nicht vollständig ausgewertet."));
    Videoszene s;
    setzeWertungsspalten(s, d, v, w);
    QList<Videozeile> alle;
    for (const Ergebniszeile &z : d.stand.ergebnis.zeilen) {
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
        if (z.letzteRunde == d.ri && it != r.startnummern.end())
            alle.append(wertungszeile(s, d, v, z, static_cast<std::size_t>(it - r.startnummern.begin())));
    }
    if (alle.isEmpty())
        return leereSzene(tr("Das Gesamtergebnis ist leer."));
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeTanzseite(s, alle, d.teil, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    setzeWertungskopf(s, d, v, t, w);
    return s;
}

} // namespace tz
