// Inhalt der Listen je Turnier und Runde: aus dem Modell werden Dokumente
// (reine Daten) gebaut. Dazu Katalog, Rundenauswahl und Verfügbarkeit.
#include "druck.h"
#include "kern/qsatz.h"
#include "kern/solofinale.h"
#include "kern/regelfassung.h"
#include "kern/equality.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/punktzettel.h"
#include "digilisten.h"
#include "intern.h"
#include "kern/verfahren.h"

#include "kern/auslosung.h"
#include "kern/begriffe.h"
#include "kern/auswertung.h"
#include "kern/paarsperre.h"
#include "kern/partnerlosung.h"
#include "kern/rundenablauf.h"
#include "kern/skating.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <QDate>
#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace tz {

namespace druckintern {

// Equality-Paare (TSO 2027 Anhang 8) mit Kennzeichen; gewöhnliche Starter
// unverändert. Die Legende ergänzt `erzeuge`, sobald das Kennzeichen vorkommt.
QString paar(const Starter &s)
{
    return istEquality(s) ? q(anzeigename(s)) + QStringLiteral(" (%1)").arg(QLatin1String(kEqualityKennzeichen))
                          : q(anzeigename(s));
}

// Legende zum Kennzeichen „(Equality)“ (TSO 2027 Anhang 8): nur, wenn das
// Kennzeichen im Dokument steht – Einzel bleibt bytegleich. Unter die letzte
// Tabelle, sonst an den letzten Abschnitt. Mehrfacher Aufruf ergänzt nichts.
void ergaenzeEqualityLegende(const Veranstaltung &v, int turnierIndex, DruckSprache sprache, Dokument &d)
{
    const QString kennzeichen = QStringLiteral(" (%1)").arg(QLatin1String(kEqualityKennzeichen));
    const QString anfang = QStringLiteral("%1: ").arg(QLatin1String(kEqualityKennzeichen));
    Abschnitt *ziel = nullptr;
    bool gefunden = false;
    for (Abschnitt &ab : d.abschnitte) {
        for (const QString &h : ab.hinweise)
            if (h.startsWith(anfang))
                return; // schon ergänzt
        for (const Zeile &z : ab.zeilen)
            for (const QString &c : z.zellen)
                gefunden = gefunden || c.contains(kennzeichen);
        for (const QString &k : ab.kopfzeilen)
            gefunden = gefunden || k.contains(kennzeichen);
        gefunden = gefunden || ab.ueberschrift.contains(kennzeichen);
        if (!ab.zeilen.isEmpty() || !ziel)
            ziel = &ab;
    }
    if (!gefunden || !ziel)
        return;
    const bool turnier = turnierIndex >= 0 && turnierIndex < static_cast<int>(v.turniere.size());
    QString fundstelle = q(turnier ? equalityFundstelle(v, v.turniere[static_cast<std::size_t>(turnierIndex)])
                                   : std::string("TSO Anhang 8"));
    const Sprachrahmen sprachrahmen(sprache);
    if (englisch())
        fundstelle.replace(QStringLiteral("Anhang"), QStringLiteral("Annex"));
    ziel->hinweise << tx("%1: Equality-Paar, ohne Aufstiegswertung (Pilot DVET, %2)")
                          .arg(QLatin1String(kEqualityKennzeichen), fundstelle);
}

QString datum(const std::string &iso)
{
    const QDate d = QDate::fromString(q(iso), Qt::ISODate);
    if (!d.isValid())
        return q(iso);
    return englisch() ? QLocale(QLocale::English).toString(d, QStringLiteral("d MMM yyyy"))
                      : d.toString(QStringLiteral("dd.MM.yyyy"));
}

QString zahl(double x)
{
    if (x == std::floor(x))
        return QString::number(static_cast<long long>(x));
    const QString s = QString::number(x, 'f', 1);
    return englisch() ? s : QString(s).replace(u'.', u',');
}

QString tanzKuerzel(const std::string &tanz)
{
    static const std::map<std::string, const char *> kuerzel = {
        {"Langsamer Walzer", "LW"}, {"Tango", "TG"},      {"Wiener Walzer", "WW"},
        {"Slowfox", "SF"},          {"Quickstep", "QS"},  {"Samba", "SB"},
        {"Cha-Cha-Cha", "CC"},      {"Cha Cha Cha", "CC"}, {"Rumba", "RB"},
        {"Paso Doble", "PD"},       {"Jive", "JV"},
    };
    if (englisch())
        if (const std::string e = englischesTanzkuerzel(tanz); !e.empty())
            return q(e);
    const auto it = kuerzel.find(tanz);
    if (it != kuerzel.end())
        return QString::fromLatin1(it->second);
    return q(tanz).left(2).toUpper();
}

QString ausrechnungsTitel(int c)
{
    if (englisch())
        return c == 1 ? QStringLiteral("1") : QStringLiteral("1–%1").arg(c);
    return c == 1 ? QStringLiteral("1.") : QStringLiteral("1.–%1.").arg(c);
}

QList<QPair<QString, QString>> turnierAngaben(const Turnier *t)
{
    auto wert = [&](const std::string &s) { return t ? q(s) : QString(); };
    return {{tx("Form"), wert(t ? t->turnierform : std::string())},
            {tx("Startgruppe"), t ? bezeichnung(begriffOderWert(t->startgruppe)) : QString()},
            {tx("Startklasse"), wert(t ? t->startklasse : std::string())},
            {tx("Turnierart"), t ? begriffOderWert(t->turnierart) : QString()}};
}

QList<QPair<QString, QString>> ortAngaben(const Veranstaltung &v, const Turnier *t)
{
    if (!t)
        return {{tx("Turnier am"), QString()}, {tx("in"), QString()}};
    return {{tx("Turnier am"), datum(t->datum.empty() ? v.datumVon : t->datum)},
            {tx("in"), q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort)}};
}

QString platzBereich(int von, int bis)
{
    if (von <= 0)
        return tx("disq."); // C 19.1: ohne Platz
    if (englisch())
        return von == bis ? QString::number(von) : QStringLiteral("%1–%2").arg(von).arg(bis);
    return von == bis ? QStringLiteral("%1.").arg(von) : QStringLiteral("%1.–%2.").arg(von).arg(bis);
}

QString platzZelle(const Ergebniszeile &z)
{
    const QString d = txk("Platzzelle", "D");
    if (z.status != Ergebnisstatus::Disqualifiziert)
        return z.platz.ohnePlatz() ? QString() : platzBereich(z.platz.von, z.platz.bis);
    return z.platz.ohnePlatz() ? d : platzBereich(z.platz.von, z.platz.bis) + u' ' + d;
}

std::map<int, Ergebnisstand> ergebnisstand(const Veranstaltung &v, const Turnier &t)
{
    std::map<int, Ergebnisstand> m;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)).zeilen)
        m[z.startnummer] = {true, z.status == Ergebnisstatus::Disqualifiziert, z.geschlagen};
    return m;
}

QString geschlagenText(const std::map<int, Ergebnisstand> &m, int startnummer)
{
    const auto it = m.find(startnummer);
    return it == m.end() || it->second.geschlagen < 0 ? QStringLiteral("–") : QString::number(it->second.geschlagen);
}

QString sonderstartText(Sonderstart s)
{
    switch (s) {
    case Sonderstart::Keine: break;
    case Sonderstart::MittanzenderSieger: return tx("mittanzender Sieger");
    case Sonderstart::Aufsteiger: return tx("Aufsteiger");
    }
    return {};
}

QStringList schrittvermerkZeilen(const Turnier &t, const std::set<int> *nur)
{
    QStringList l;
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri)
        for (const Schrittvermerk &x : t.runden[ri].schrittvermerke)
            if (!nur || nur->count(x.startnummer))
                l << tx("Nr. %1 (%2): %3")
                     .arg(x.startnummer)
                     .arg(rundeText(t, static_cast<int>(ri)),
                          x.disqualifikation ? tx("Disqualifikation wegen Schrittbegrenzung")
                                             : tx("Verwarnung wegen Schrittbegrenzung"));
    return l;
}

QStringList trickvermerkZeilen(const Turnier &t, const std::set<int> *nur)
{
    QStringList l;
    const auto zeile = [&l, nur](int nr, const QString &wo, bool dq) {
        if (!nur || nur->count(nr))
            l << tx("Nr. %1 (%2): %3").arg(nr).arg(wo, dq ? tx("Disqualifikation wegen Trickbegrenzung") : tx("Verwarnung wegen Trickbegrenzung"));
    };
    for (const Meldung &m : t.meldungen)
        if (std::count(t.trickProbe.begin(), t.trickProbe.end(), m.starterId))
            zeile(m.startnummer, tx("Probe"), false);
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri)
        for (const Trickvermerk &x : t.runden[ri].trickvermerke)
            zeile(x.startnummer, rundeText(t, static_cast<int>(ri)), x.disqualifikation);
    return l;
}

QString landTitel(const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF ? tx("Nation") : tx("LTV"); }
QString land(const Turnier &t, const Starter *s) { return !s ? QString() : q(verbandDesTurniers(t) == Verband::WDSF ? s->verein.nation : s->verein.ltv); }

QString vereinOderNation(const Turnier &t, const Starter *s)
{
    if (!s)
        return {};
    // WDSF: Die Paare starten für ihre Nation; ohne Verein steht sie allein.
    return q(s->verein.name.empty() && verbandDesTurniers(t) == Verband::WDSF ? s->verein.nation : s->verein.name);
}

QString vereinUndLtv(const Turnier &t, const Starter *s)
{
    if (!s)
        return {};
    QStringList l;
    for (const std::string &x : {s->verein.name, land(t, s).toStdString()})
        if (!x.empty())
            l << q(x);
    return l.join(QStringLiteral(", "));
}

QString vereinUndNation(const Turnier &t, const Starter *s)
{
    return verbandDesTurniers(t) == Verband::WDSF ? vereinUndLtv(t, s) : s ? q(s->verein.name) : QString();
}

Dokument kopf(const Veranstaltung &v, int turnierIndex, Liste liste)
{
    Dokument d;
    d.liste = tx(listenName(liste));
    d.sprache = sprache();
    d.kennung = eintrag(liste).kennung;
    d.querformat = eintrag(liste).quer;
    d.veranstaltung = q(v.titel);
    d.datum = datum(v.datumVon);
    if (!v.datumBis.empty() && v.datumBis != v.datumVon)
        d.datum += QStringLiteral(" – ") + datum(v.datumBis);
    QStringList ort;
    if (!v.turnierstaette.name.empty())
        ort << q(v.turnierstaette.name);
    if (!v.turnierstaette.ort.empty())
        ort << q(v.turnierstaette.ort);
    d.ort = ort.join(QStringLiteral(", "));
    // Veranstaltungslisten brauchen kein Turnier; alle übrigen ein gültiges.
    if (eintrag(liste).ebene == Ebene::Veranstaltung)
        return d;
    if (turnierIndex < 0) {
        d.fehler = QSATZ("Bitte ein Turnier wählen.");
        return d;
    }
    if (turnierIndex >= static_cast<int>(v.turniere.size())) {
        d.fehler = QSATZ("Turnier %1 gibt es nicht.").arg(turnierIndex + 1);
        return d;
    }
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    d.turnier = bezeichnung(turnierBezeichnung(t));
    d.wasserzeichen = q(t.kuerzel).trimmed();
    d.regelwerk = regelwerkText(regelwerkVermerk(v, t)); // ADR 2026-12-19: Fassung sichtbar
    // Angaben zum Turnier auf jeder Turnierliste; einzelne Listen ergänzen sie.
    d.angabenLinks = ortAngaben(v, &t);
    d.angabenRechts = turnierAngaben(&t);
    return d;
}

// Was „D“ in der Platzspalte heißt: je nach Regelwerk mit letztem Platz der Runde oder ohne Platz.
QString disqualifikationsHinweis(const Regelwerk &regeln)
{
    const std::string &art = regeln.regeln.schalter.dqPlatzEndrunde;
    if (art == "letzterDerRunde")
        return tx("D = disqualifiziert, letzter Platz der Runde; die übrigen Paare rücken auf.");
    if (art == "aufruecken")
        return tx("D = disqualifiziert, ohne Platz; die dahinter platzierten Paare rücken auf.");
    if (art == "letzterBleibtLeer")
        return tx("D = disqualifiziert, ohne Platz; die dahinter platzierten Paare rücken auf, der letzte Platz der Runde wird nicht vergeben.");
    return tx("D = disqualifiziert, ohne Platz; der frei gewordene Platz bleibt unbesetzt "
              "(TSO C 19.1).");
}

} // namespace druckintern

using namespace druckintern;

namespace {

QString herkunftText(const Rundenauslosung &a)
{
    QString s;
    switch (a.herkunft) {
    case Losherkunft::Ausgelost:
        s = !a.jeTanz && a.startwert == 0 ? tx("feste Gruppen nach Startnummer") : tx("ausgelost (Startwert %1)").arg(a.startwert);
        break;
    case Losherkunft::VonHand: s = tx("von Hand festgelegt"); break;
    case Losherkunft::Extern: s = tx("extern übernommen"); break;
    case Losherkunft::Keine: return tx("keine");
    }
    const QDateTime z = QDateTime::fromString(q(a.zeitpunkt), Qt::ISODate);
    if (z.isValid())
        s += QStringLiteral(", ") + zeitpunkt(z, sprache());
    return s;
}

// --- Endrunde ---------------------------------------------------------------

struct Endrunde {
    const Runde *runde = nullptr;
    Endergebnis ergebnis;
    QString fehler;
};

Endrunde pruefeEndrunde_(const Veranstaltung &v, const Turnier &t, const Runde *r)
{
    Endrunde e;
    e.runde = r;
    if (!r || r->startnummern.empty()) {
        e.fehler = QSATZ("Das Turnier hat noch keine Endrunde.");
        return e;
    }
    if (r->wertungen.empty() || ohneWertungen(*r)) {
        e.fehler = QSATZ("Für die Endrunde sind noch keine Wertungen erfasst.");
        return e;
    }
    if (r->wertungen.size() != effektiveTaenze(t, *r).size()) {
        e.fehler = QSATZ("Endrunde: Anzahl der Tänze passt nicht zum Turnier.");
        return e;
    }
    // Ein Auswertungsweg (kern/auswertung): Lift und Ausfälle eingerechnet.
    const Endrundenauswertung a = werteEndrundeImTurnier(t, *r);
    if (!a.auswertbar) {
        QStringList h;
        // Mit der Kennung des Wertungsrichters statt der Spaltennummer.
        if (const std::string m = zettelmaengelText(v, t, *r); !m.empty())
            h << q(m);
        else
            for (const auto &s : a.fehler)
                h << q(s);
        e.fehler = QSATZ("Endrunde unvollständig: ")
                   + (a.vollstaendig ? h.join(QStringLiteral("; ")) : QSATZ("Wertungen fehlen."));
        return e;
    }
    e.ergebnis = a.ergebnis;
    return e;
}

Endrunde letzteEndrunde(const Veranstaltung &v, const Turnier &t)
{
    return pruefeEndrunde_(v, t, platzierungsrunde(t));
}

} // namespace

// Grund, warum die Endrunde (Skating) noch kein Ergebnis hat; leer = auswertbar.
// Dieselbe Prüfung wie Ergebnisliste und Wertungstabelle.
QString druckintern::endrundeOffen(const Veranstaltung &v, const Turnier &t) { return letzteEndrunde(v, t).fehler; }

namespace {

QString platzText(const std::vector<Endplatz> &plaetze, std::size_t i)
{
    const Endplatz &p = plaetze[i];
    if (!p.geteilt)
        return ordnungszahl(zahl(p.platz));
    int gleiche = 0;
    for (const auto &o : plaetze)
        if (o.geteilt && o.platz == p.platz)
            ++gleiche;
    const int von = static_cast<int>(std::lround(p.platz - (gleiche - 1) / 2.0));
    return platzBereich(von, von + gleiche - 1);
}

// Platz wie im Gesamtergebnis `g`; Paare ohne Zeile dort behalten den der Skating-Tabelle.
QString platzAusGesamt(const Gesamtergebnis &g, int nummer, const std::vector<Endplatz> &plaetze, std::size_t i)
{
    for (const Ergebniszeile &z : g.zeilen)
        if (z.startnummer == nummer && (z.status == Ergebnisstatus::Disqualifiziert || !z.platz.ohnePlatz()))
            return platzZelle(z);
    return platzText(plaetze, i);
}

// „Technik (max. 10)“ je Kriterium der Platzierungsrunde (TAF F.2.7).
QStringList kriterienzeilen(const Turnier &t, const Runde &r, const Regelwerk &regeln)
{
    QStringList l;
    for (const Wertungskriterium &k : wertungskriterien(t, r, regeln))
        l << tx("%1 (max. %2)").arg(tx(q(k.name))).arg(k.hoechstwert);
    return l;
}

// Anzeigefolge aus dem Kern: disqualifizierte Paare hinter den platzierten (C 19.1).
std::vector<std::size_t> nachPlatz(const Turnier &t, const Endrunde &e)
{
    return endrundenAnzeigefolge(t, *e.runde, e.ergebnis.plaetze);
}

QStringList regelHinweise(const std::vector<Endplatz> &plaetze)
{
    bool r10 = false, r11 = false, geteilt = false;
    for (const auto &p : plaetze) {
        r10 |= p.regel == 10;
        r11 |= p.regel == 11;
        geteilt |= p.geteilt;
    }
    QStringList h;
    if (r10)
        h << tx("R10: Platz bei gleicher Summe nach Regel 10 entschieden "
                            "(Mehrheit des umstrittenen Platzes).");
    if (r11)
        h << tx("R11: Platz nach Regel 11 entschieden "
                            "(alle Wertungen der betroffenen Paare wie ein Tanz).");
    if (geteilt)
        h << tx("Geteilter Platz: auch Regel 11 trennt die Paare nicht.");
    return h;
}

QString regelText(const Endplatz &p)
{
    QString s = p.regel == 9 ? QString() : tx("R%1").arg(p.regel);
    if (p.geteilt)
        s += s.isEmpty() ? tx("geteilt") : tx(" geteilt");
    return s;
}

// Kennungen der Wertungsrichter einer Runde: zentrale Liste, sonst A, B, C …
QStringList kennungen(const Veranstaltung &v, const Turnier &t, const Runde &r, int anzahl,
                      QStringList *namen = nullptr)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    QStringList k;
    for (int i = 0; i < anzahl; ++i) {
        const Wertungsrichter *w = i < static_cast<int>(ids.size()) ? findeWertungsrichter(v, ids[i]) : nullptr;
        k << (w && !w->kennung.empty() ? q(w->kennung) : q(wrKennung(i)));
        if (namen)
            *namen << (w ? q(w->name) : QString());
    }
    return k;
}

// Ausrechnung eines Tanzes nach dem Skatingsystem: je Paar und Spalte c, wie viele Wertungsrichter es
// auf Platz c oder besser gesetzt haben, und die Summe dieser Plätze.
struct Tanzausrechnung {
    int n, mehrheit;
    std::vector<std::vector<int>> anzahl, summe; // [Paar][c - 1]
    std::vector<int> bis;                        // letzte ausgefüllte Spalte je Paar

    Tanzausrechnung(const std::vector<std::vector<int>> &w, const std::vector<double> &plaetze, int paare, int mehrheit_)
        : n(paare), mehrheit(mehrheit_), anzahl(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), 0)),
          summe(anzahl), bis(static_cast<std::size_t>(n), n)
    {
        for (std::size_t i = 0; i < anzahl.size(); ++i) {
            int erste = n;
            for (int c = n; c >= 1; --c) {
                const auto s = static_cast<std::size_t>(c - 1);
                for (int platz : w[i])
                    if (platz <= c) {
                        ++anzahl[i][s];
                        summe[i][s] += platz;
                    }
                if (anzahl[i][s] >= mehrheit)
                    erste = c;
            }
            bis[i] = std::min(n, std::max(erste, static_cast<int>(std::ceil(plaetze[i]))));
        }
    }

    QString zelle(std::size_t i, int c) const
    {
        if (c > bis[i])
            return {};
        const auto s = static_cast<std::size_t>(c - 1);
        const int a = anzahl[i][s];
        bool gleich = false;
        for (std::size_t j = 0; j < anzahl.size() && a >= mehrheit; ++j)
            gleich = gleich || (j != i && c <= bis[j] && anzahl[j][s] == a);
        return gleich ? QStringLiteral("%1 (%2)").arg(a).arg(summe[i][s]) : a == 0 ? QStringLiteral("–") : QString::number(a);
    }
};

// Platz je Startnummer in der Endrunde; wer ihn vor einer Disqualifikation teilte, hat ihn jetzt allein.
struct Gesamtplaetze {
    std::vector<Endplatz> fuerHinweis;
    bool mitDisqualifizierten = false;
};

// Ergebnis über alle Tänze. Ohne Stichrunde (steht darunter), aber nach Disqualifikationen aufgerückt wie überall.
Gesamtplaetze setzeGesamtzeilen(Abschnitt &g, const Veranstaltung &v, const Turnier &t, const Endrunde &e)
{
    const Runde &r = *e.runde;
    const Gesamtergebnis ohneStich = gesamtergebnisOhneStichrunden(t, &regelnDesTurniers(v, t));
    const std::map<int, Platzbereich> imGesamt = plaetzeImGesamt(ohneStich, static_cast<int>(e.runde - t.runden.data()));
    const std::vector<int> dqListe = disqualifizierte(t);
    Gesamtplaetze p{e.ergebnis.plaetze};
    for (std::size_t i : nachPlatz(t, e)) {
        const int nr = r.startnummern[i];
        const Starter *s = starterMitNummer(v, t, nr);
        p.mitDisqualifizierten |= std::find(dqListe.begin(), dqListe.end(), nr) != dqListe.end();
        if (const auto x = imGesamt.find(nr); x != imGesamt.end() && !x->second.geteilt())
            p.fuerHinweis[i].geteilt = false; // wer den Platz teilte, ist disqualifiziert
        Zeile z;
        z.zellen << QString::number(nr) << (s ? paar(*s) : QString());
        for (const auto &tanz : e.ergebnis.tanzplaetze)
            z.zellen << zahl(tanz[i]);
        z.zellen << zahl(e.ergebnis.plaetze[i].summe) << platzAusGesamt(ohneStich, nr, e.ergebnis.plaetze, i)
                 << regelText(p.fuerHinweis[i]);
        z.hervorheben = e.ergebnis.plaetze[i].regel != 9 || p.fuerHinweis[i].geteilt;
        g.zeilen << z;
    }
    return p;
}

// Die Tabelle zeigt den Rechenweg der Endrunde; eine Stichrunde um Platz 1
// entscheidet danach (Plätze im Ergebnis: Ergebnisliste, Gesamtergebnis).
void setzeStichrundenhinweise(Abschnitt &g, const Veranstaltung &v, const Turnier &t)
{
    for (const Stichrunde &sr : t.stichrunden)
        if (aendertPlaetze(sr))
            if (const QString x = stichrundenSatz(t, sr, regelnDesTurniers(v, t)); !x.isEmpty())
                g.hinweise << x;
}

// Wertungstabelle (Skating) einer geprüften Endrunde in `d`.
void wertungstabelleInhalt(Dokument &d, const Veranstaltung &v, const Turnier &t, const Endrunde &e)
{
    const Runde &r = *e.runde;
    // Die Plätze, mit denen gerechnet wurde: Lift, Aufgabe und Disqualifikation verschieben sie gegenüber den Zetteln.
    // Sonst passten Majorität, Summe und Platz in der Tabelle nicht zusammen.
    const auto wirksam = werteEndrundeImTurnier(t, r).wertungen;
    const auto &taenze = effektiveTaenze(t, r);
    const int n = static_cast<int>(r.startnummern.size());
    const int wr = n ? static_cast<int>(wirksam[0][0].size()) : 0;
    const int mehrheit = wr / 2 + 1;
    QStringList namen;
    const QStringList kennung = kennungen(v, t, r, wr, &namen);
    d.angabenLinks = ortAngaben(v, &t);
    d.angabenLinks << QPair<QString, QString>{tx("Majorität bei"), QString::number(mehrheit)};
    d.angabenRechts = turnierAngaben(&t);
    std::vector<double> laufend(static_cast<std::size_t>(n), 0); // Summe der Tanzplätze bis zu diesem Tanz

    std::vector<std::size_t> ordnung(static_cast<std::size_t>(n));
    std::iota(ordnung.begin(), ordnung.end(), std::size_t{0});
    std::sort(ordnung.begin(), ordnung.end(), [&](std::size_t a, std::size_t b) { return r.startnummern[a] < r.startnummern[b]; });

    for (std::size_t ti = 0; ti < wirksam.size(); ++ti) {
        const auto &plaetze = e.ergebnis.tanzplaetze[ti];
        Abschnitt a;
        a.ueberschrift = tanzName(taenze[ti]) + (istSolotanz(t, r, static_cast<int>(ti)) ? tx(" (Solo, Gruppe)") : QString());
        a.zusammenhalten = true;
        a.spaltenlinien = true;
        a.spalten.append({tx("Nr."), 1.0, true});
        for (const auto &k : kennung)
            a.spalten.append({k, 0.7, false, true});
        for (int c = 1; c <= n; ++c)
            a.spalten.append({ausrechnungsTitel(c), 1.0, false, true});
        a.spalten.append({tx("Platz"), 1.0, true});
        a.spalten.append({tx("Summe"), 1.0, true});
        const Tanzausrechnung rechnung(wirksam[ti], plaetze, n, mehrheit);
        for (std::size_t i : ordnung) {
            Zeile z;
            z.zellen << QString::number(r.startnummern[i]);
            for (int platz : wirksam[ti][i])
                z.zellen << QString::number(platz);
            for (int c = 1; c <= n; ++c)
                z.zellen << rechnung.zelle(i, c);
            laufend[i] += plaetze[i];
            z.zellen << ordnungszahl(zahl(plaetze[i])) << zahl(laufend[i]);
            a.zeilen << z;
        }
        d.abschnitte << a;
    }

    Abschnitt g;
    g.ueberschrift = tx("Gesamtergebnis");
    g.zusammenhalten = true;
    g.spalten.append({tx("Nr."), 0.8, true});
    g.spalten.append({tx("Paar"), 4.5});
    for (const auto &tanz : taenze)
        g.spalten.append({tanzKuerzel(tanz), 0.7, false, true});
    g.spalten.append({tx("Summe"), 1.0, true});
    g.spalten.append({tx("Platz"), 1.1, true});
    g.spalten.append({tx("Regel"), 1.1, false, true});
    const Gesamtplaetze gesamt = setzeGesamtzeilen(g, v, t, e);
    QStringList l;
    for (int k = 0; k < wr; ++k)
        l << (namen[k].isEmpty() ? kennung[k] : kennung[k] + u' ' + namen[k]);
    g.hinweise << tx("Wertungsrichter: ") + l.join(QStringLiteral(", "));
    g.hinweise << tx("Spalten 1, 1–2, …: Anzahl der Wertungsrichter, die das Paar auf "
                                 "diesen oder einen besseren Platz gesetzt haben (Mehrheit: %1); "
                                 "in Klammern die Summe dieser Plätze bei gleicher Mehrheit.")
                      .arg(mehrheit);
    g.hinweise << regelHinweise(gesamt.fuerHinweis);
    if (gesamt.mitDisqualifizierten)
        g.hinweise << disqualifikationsHinweis(regelnDesTurniers(v, t));
    setzeStichrundenhinweise(g, v, t);
    setzeUnterschriften(g, v, t);
    d.abschnitte << g;
}

// --- Runde ------------------------------------------------------------------

// Prüft den Rundenindex; setzt bei Problemen d.fehler und liefert nullptr.
const Runde *rundeFuer(Dokument &d, const Turnier &t, int ri)
{
    if (ri < 0) {
        d.fehler = QSATZ("Bitte eine Runde wählen.");
        return nullptr;
    }
    if (ri >= static_cast<int>(t.runden.size())) {
        d.fehler = QSATZ("Die Runde ist erst geplant und noch nicht angelegt.");
        return nullptr;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    static const Regelwerk ohnePlan; // angelegte Runde: Name hängt nicht von der Rundentabelle ab
    d.runde = rundeText(t, ri, ohnePlan);
    if (r.startnummern.empty()) {
        d.fehler = mitBezeichnung(QSATZ("Die Runde hat keine Paare."));
        return nullptr;
    }
    return &r;
}

std::vector<int> sortiert(std::vector<int> v)
{
    std::sort(v.begin(), v.end());
    return v;
}

int kreuzeVon(const Turnier &t, const Runde &r, int startnummer)
{
    const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), startnummer);
    if (it == r.startnummern.end())
        return 0;
    const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
    const std::vector<int> summen = rundensummen(t, r); // Eingabeart und Ausfälle beachtet
    return i < summen.size() ? summen[i] : 0;
}

// Gespeicherte Auslosung, geprüft; nullptr + Fehler, wenn keine oder unpassend.
const Auslosung *auslosungFuer(Dokument &d, const Turnier &t, const Runde &r)
{
    if (!hatAuslosung(r)) {
        d.fehler = QSATZ("Für die Runde liegt keine Auslosung vor (auf der Runden-Seite "
                                  "auslosen oder eine externe Auslosung übernehmen).");
        return nullptr;
    }
    if (!auslosungPasst(t, r)) {
        d.fehler = QSATZ("Die gespeicherte Auslosung passt nicht mehr zum Starterfeld der Runde "
                                  "(auf der Runden-Seite anpassen oder neu auslosen).");
        return nullptr;
    }
    return &r.auslosung.gruppen;
}

bool istReihenfolge(const Auslosung &a)
{
    for (const auto &tanz : a)
        for (const auto &g : tanz)
            if (g.size() != 1)
                return false;
    return true;
}

// Finale mit Solotänzen: Ist die Startfolge jedes Solotanzes gelost? Sonst Fehler.
bool pruefeSolofolgen(Dokument &d, const Turnier &t, const Runde &r)
{
    if (!solofolgenGelost(t, r))
        d.fehler = QSATZ("Die gespeicherte Auslosung passt nicht mehr zum Starterfeld der Runde "
                                  "(auf der Runden-Seite anpassen oder neu auslosen).");
    return d.fehler.isEmpty();
}

// Duell-Finale: je Tanz eine Zeile „Samba: 11 – 14 · 12 – 16 · 13 – 15“, damit der Wertungsrichter sieht, wer tanzt.
QStringList duellZeilen(const Turnier &t, const Runde &r)
{
    QStringList l;
    if (!istDuellfinale(r) || !duelleGelost(t, r))
        return l;
    const auto &taenze = effektiveTaenze(t, r);
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        QStringList heats;
        for (const auto &heat : r.auslosung.gruppen[ti]) {
            QStringList nr;
            for (int x : heat)
                nr << QString::number(x);
            heats << nr.join(QStringLiteral(" – "));
        }
        l << tanzName(taenze[ti]) + QStringLiteral(": ") + heats.join(QStringLiteral(" · "));
    }
    return l;
}

// „1. Cha-Cha-Cha (Gruppe) · 2. Samba (Solo) …“
QString auftrittsfolge(const Turnier &t, const Runde &r)
{
    QStringList l;
    for (const auto &[tanz, solo] : auftritteDerRunde(t, r))
        l << QStringLiteral("%1. ").arg(l.size() + 1) + tanzName(tanz) + (solo ? tx(" (Solo)") : tx(" (Gruppe)"));
    return l.join(QStringLiteral(" · "));
}

// Rundenkürzel der Kennzeile: F Endrunde, R Hoffnungsrunde, sonst 1 … n in
// der Reihenfolge der übrigen Kreuzrunden (Vorrunde = 1).
QString rundenKuerzel(const Turnier &t, int ri)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (istPlatzierungsrunde(r))
        return QStringLiteral("F");
    if (istHoffnungsrunde(t, ri))
        return QStringLiteral("R");
    int nr = 0;
    for (int i = 0; i <= ri; ++i)
        if (istAuswahlrunde(t.runden[static_cast<std::size_t>(i)]) && !istHoffnungsrunde(t, i))
            ++nr;
    return QString::number(nr);
}

QString klassenText(const Turnier &t)
{
    QStringList teile;
    for (const auto &s : {artzusatz(t), t.startgruppe, t.startklasse, artImNamen(t)})
        if (!s.empty())
            teile << q(s);
    return bezeichnung(teile.isEmpty() ? turnierBezeichnung(t) : teile.join(u' '));
}

// „2. Bundesliga Süd“ → Liga und Bereich (Staffel); ohne Himmelsrichtung nur die Liga.
QPair<QString, QString> ligaUndBereich(const std::string &klasse)
{
    static const QStringList bereiche{QStringLiteral("Nord"), QStringLiteral("Ost"), QStringLiteral("Süd"), QStringLiteral("West")};
    const QString k = q(klasse).trimmed();
    const auto i = k.lastIndexOf(u' ');
    if (i > 0 && bereiche.contains(k.mid(i + 1)))
        return {k.left(i), k.mid(i + 1)};
    return {k, QString()};
}

// Angaben des DTV-Formulars für Formationen: Gebiete und Standort der WR-Gruppe, Liga.
void setzeFormationszettel(WrZettel &z, const Turnier &t, const Wrgruppe &g)
{
    for (const std::string &x : g.gebiete)
        z.gebiete << qMakePair(q(x), q(gebietsname(x)));
    z.standort = g.name == "untere" ? tx("UNTEN") : g.name == "obere" ? tx("OBEN") : q(g.name).toUpper();
    const auto [liga, bereich] = ligaUndBereich(t.startklasse);
    z.liga = bezeichnung(liga);
    z.bereich = bezeichnung(bereich);
    z.turnierart = bezeichnung(q(t.turnierart));
}

// Tanzt das gemeldete Paar nach heutigem Stand mit? Nicht: vor der ersten Runde gesperrt, nie auf der Fläche, nie aufgenommen.
bool nimmtTeil(const Veranstaltung &v, const Turnier &t, const Meldung &m)
{
    return startet(m) && !(t.runden.empty() ? istGesperrt(v, m.starterId) : nieGestartet(t, m.startnummer));
}

// Ausgefüllte Zettel zeigen, was abgegeben ist: Wer nie auf der Fläche stand, fehlt nur ohne jede Wertung.
void ohneNieGestartete(std::vector<int> &nummern, const Turnier &t, const Runde &r)
{
    std::erase_if(nummern, [&](int nr) {
        const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin());
        return nieGestartet(t, nr) && std::none_of(r.wertungen.begin(), r.wertungen.end(), [i](const auto &tanz) {
                   return i < tanz.size() && std::any_of(tanz[i].begin(), tanz[i].end(), [](int w) { return w != 0; });
               });
    });
}

// Leere Zettel: ohne Paare, die vor der Runde ausgefallen oder gesperrt sind; bliebe keins übrig, alle.
// R2-MT-10: Mitten in der Runde ausgefallen und im Tanz `ti` nicht mehr dabei.
bool ausgefallenIm(const Runde &r, int nr, std::size_t ti)
{
    return std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &a) {
        return a.startnummer == nr && a.abTanz > 0 && static_cast<std::size_t>(a.abTanz) <= ti;
    });
}

void nurAntretende(std::vector<int> &nummern, const Runde &r)
{
    const std::vector<int> da = antretendePaare(r);
    if (!da.empty())
        std::erase_if(nummern, [&](int nr) { return std::find(da.begin(), da.end(), nr) == da.end(); });
}

} // namespace

std::vector<int> zettelfolge(const Turnier &t, const Runde &r)
{
    // Einzelvorträge (Formation): in Auftrittsfolge, sobald sie gelost ist (WDSF CR F.7.6).
    std::vector<int> nummern = r.einzelvortrag ? startfolge(t, r) : std::vector<int>{};
    return nummern.empty() ? sortiert(r.startnummern) : nummern;
}

// Schnitt der Zettel:
//  - Kreuzrunde: je Wertungsrichter ein Zettel mit allen Tänzen und einer
//    Summenzeile, die Startnummern in Blöcken zu 15 untereinander. Passt
//    das nicht auf ein Blatt (großes Feld), je Tanz ein Zettel ohne
//    Summenzeile; mehr Blöcke, als ein Blatt fasst, laufen auf Seite 2 weiter.
//  - Platzierungsrunde: je Wertungsrichter und Tanz ein Zettel (wird nach
//    jedem Tanz eingesammelt), mit der Aufstellung im Wertungsgericht.
Zettelaufteilung zettelaufteilung(const Turnier &t, const Runde &r, bool nachGruppen)
{
    Zettelaufteilung z;
    z.nummern = static_cast<int>(r.startnummern.size());
    z.taenze = static_cast<int>(effektiveTaenze(t, r).size());
    const bool rjs = !istAjsRunde(r) && !r.wrGruppen.empty();
    // Nach Gruppen sortiert steht jeder Tanz auf seinem Zettel, wenn die Gruppen je Tanz wechseln.
    const auto wechseln = [&] {
        const Auslosung &los = r.auslosung.gruppen;
        if (los.empty() || los.front().size() <= 1)
            return false;
        const auto je = [](std::vector<std::vector<int>> tanz) {
            for (auto &g : tanz)
                std::sort(g.begin(), g.end());
            return tanz;
        };
        return std::any_of(los.begin(), los.begin() + std::min(los.size(), static_cast<std::size_t>(z.taenze)),
                           [&](const auto &tanz) { return je(tanz) != je(los.front()); });
    };
    z.alleTaenze = istAuswahlrunde(r) && !rjs && zettelmass::zettelHoehe(z.nummern, z.taenze, true, 2) <= zettelmass::blattHoehe
                   && !(nachGruppen && wechseln());
    int je = std::max(z.nummern, 1);
    if (!z.alleTaenze)
        while (je > zettelFelder && zettelmass::zettelHoehe(je, 1, false, 2) > zettelmass::blattHoehe)
            je -= zettelFelder;
    if (!z.alleTaenze && je < z.nummern)
        je -= je % zettelFelder; // volle Blöcke, der Rest steht auf der letzten Seite
    z.jeZettel = rjs ? rjsFelder : je;
    return z;
}

namespace {

// Warum es für die Runde keine Zettel gibt; leer = es gibt welche.
QString zettelHindernis(const Turnier &t, const Runde &r, bool ausgefuellt)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    if (ids.empty())
        return QSATZ("Der Runde sind keine Wertungsrichter zugeteilt.");
    if (effektiveTaenze(t, r).empty())
        return QSATZ("Für die Runde sind keine Tänze festgelegt.");
    const bool kreuzrunde = istAuswahlrunde(r);
    if (istAjsRunde(r))
        return ausgefuellt ? QSATZ("Die Runde wird absolut gewertet (AJS); dafür gibt es die Einzelwertungen AJS.")
                           : QSATZ("Die Runde wird absolut gewertet (AJS); dafür gibt es den Wertungsrichterzettel AJS.");
    if (ausgefuellt && kreuzrunde && r.eingabeart == Eingabeart::Kreuzsumme)
        return QSATZ("Für die Runde sind nur Kreuzsummen erfasst, keine Einzelkreuze.");
    if (ausgefuellt && (kreuzrunde ? !kreuzeLiegenVor(r) : r.wertungen.empty() || ohneWertungen(r)))
        return QSATZ("Für die Runde sind noch keine Wertungen erfasst.");
    // Formation: Ohne Losung stünde nicht fest, wer welche Gebiete wertet.
    if (!r.wrGruppen.empty() && std::any_of(ids.begin(), ids.end(), [&](int id) { return !wrGruppe(r, id); }))
        return q(wrGruppenHindernis(t, r));
    return {};
}

// Was für alle Zettel einer Runde gleich ist.
struct Zettelstand {
    const Veranstaltung &v;
    const Turnier &t;
    const Runde &r;
    bool ausgefuellt, kreuzrunde;
    // Formation (RJS): Zettel nach dem DTV-Formular, erst die unteren, dann die oberen Wertungsrichter.
    bool rjs;
    bool nachGruppen = false;
    std::vector<int> nummern;
    std::vector<std::map<int, int>> gruppeVon; // Gruppe je Tanz und Startnummer, nur mit `nachGruppen`
    // Kriterien der Endrunde als Zeilen über dem Platz: Gedächtnisstütze, erfasst wird nur der Platz.
    QStringList kriterien;
    Zettelaufteilung schnitt;
    QStringList namen, kennung; // je Wertungsrichter
    WrZettel vorlage;
};

// Spalten der Wertungsrichter in der Reihenfolge ihrer Zettel.
std::vector<int> zettelreihenfolge(const Zettelstand &s)
{
    const auto &ids = effektiveWertungsrichter(s.t, s.r);
    std::vector<int> spalten(ids.size());
    std::iota(spalten.begin(), spalten.end(), 0);
    if (s.rjs)
        std::stable_sort(spalten.begin(), spalten.end(), [&](int x, int y) {
            return wrGruppe(s.r, ids[static_cast<std::size_t>(x)]) < wrGruppe(s.r, ids[static_cast<std::size_t>(y)]);
        });
    return spalten;
}

// Wer auf den leeren Zetteln steht und wer nicht.
Zettelrunde zettelrunde(const Turnier &t, const Runde &r, const std::vector<int> &nummern)
{
    Zettelrunde z{t.id, static_cast<int>(&r - t.runden.data()), r.startnummern, {}};
    for (int nr : r.startnummern)
        if (std::find(nummern.begin(), nummern.end(), nr) == nummern.end())
            z.ohne.push_back(nr);
    std::sort(z.ohne.begin(), z.ohne.end());
    return z;
}

// Gruppe je Tanz und Startnummer aus der gespeicherten Auslosung.
std::vector<std::map<int, int>> gruppenJeTanz(const Auslosung &los, std::size_t taenze)
{
    std::vector<std::map<int, int>> gruppeVon(taenze);
    for (std::size_t ti = 0; ti < taenze; ++ti) {
        const auto &tanz = los[std::min(ti, los.size() - 1)];
        for (std::size_t g = 0; g < tanz.size(); ++g)
            for (int nr : tanz[g])
                gruppeVon[ti][nr] = static_cast<int>(g) + 1;
    }
    return gruppeVon;
}

// Startnummern in der Reihenfolge des Zettels für Tanz `ti`.
std::vector<int> nummernDesTanzes(const Zettelstand &s, int ti)
{
    std::vector<int> nummern = s.nummern;
    if (s.nachGruppen) {
        const auto &gruppe = s.gruppeVon[static_cast<std::size_t>(ti)];
        const auto rang = [&](int nr) {
            const auto it = gruppe.find(nr);
            return std::pair(it == gruppe.end() ? 0 : it->second, nr);
        };
        std::sort(nummern.begin(), nummern.end(), [&](int x, int y) { return rang(x) < rang(y); });
    }
    return nummern;
}

// Erfasste Wertung des Wertungsrichters in Spalte `k`; 0 = keine.
int erfassteWertung(const Runde &r, int tanz, std::size_t stelle, int k)
{
    if (static_cast<std::size_t>(tanz) >= r.wertungen.size())
        return 0;
    const auto &w = r.wertungen[static_cast<std::size_t>(tanz)];
    return stelle < w.size() && static_cast<std::size_t>(k) < w[stelle].size() ? w[stelle][static_cast<std::size_t>(k)] : 0;
}

// Ein Feld wie abgegeben. „L“ statt des Platzes (F I 6.7.2); in Kreuzrunden bleibt
// das Kreuz daneben, dort zählt es weiter (annahmen.h, F6).
QString zettelfeld(bool kreuzrunde, int wertung, bool lift)
{
    if (kreuzrunde)
        return (wertung ? QStringLiteral("X") : QStringLiteral("-")) + (lift ? QStringLiteral(" L") : QString());
    return lift ? QStringLiteral("L") : wertung > 0 ? QString::number(wertung) : QString();
}

// Wie abgegeben, ohne spätere Ausfälle: der Zettel des Wertungsrichters.
void trageWertungenEin(WrZettel &z, const Zettelstand &s, int k, int vonTanz, int bisTanz)
{
    const auto &alle = s.r.startnummern;
    std::vector<int> summen(static_cast<std::size_t>(z.nummern.size()), 0);
    z.eintraege = QList<QStringList>(s.kriterien.size());
    for (int tj = vonTanz; tj < bisTanz; ++tj) {
        QStringList l;
        for (int i = 0; i < z.nummern.size(); ++i) {
            const auto stelle = static_cast<std::size_t>(std::find(alle.begin(), alle.end(), z.nummern[i].toInt()) - alle.begin());
            const int wertung = erfassteWertung(s.r, tj, stelle, k);
            summen[static_cast<std::size_t>(i)] += wertung ? 1 : 0;
            l << zettelfeld(s.kreuzrunde, wertung, feldIstLift(s.t, s.r, tj, static_cast<int>(stelle), k));
        }
        z.eintraege << l;
    }
    if (z.summenzeile)
        for (int x : summen)
            z.summen << QString::number(x);
}

// Ein Zettel des Wertungsrichters in Spalte `k` mit den Startnummern ab Stelle `von`.
WrZettel einZettel(const Zettelstand &s, int k, int ti, const std::vector<int> &nummern, int von)
{
    const int id = effektiveWertungsrichter(s.t, s.r)[static_cast<std::size_t>(k)];
    const Wertungsrichter *w = findeWertungsrichter(s.v, id);
    WrZettel z = s.vorlage;
    z.kennzeile += w ? q(verbandsnummer(*w, s.t)).trimmed() : QString();
    z.seite = von / s.schnitt.jeZettel + 1;
    const int bis = std::min(static_cast<int>(nummern.size()), von + s.schnitt.jeZettel);
    for (int i = von; i < bis; ++i)
        z.nummern << QString::number(nummern[static_cast<std::size_t>(i)]);
    if (s.nachGruppen) {
        const auto &gruppe = s.gruppeVon[static_cast<std::size_t>(ti)];
        for (int i = std::max(von, 1); i < bis; ++i)
            if (gruppe.at(nummern[static_cast<std::size_t>(i)]) != gruppe.at(nummern[static_cast<std::size_t>(i - 1)]))
                z.gruppenwechsel << i - von;
    }
    const auto &taenze = effektiveTaenze(s.t, s.r);
    const int vonTanz = s.schnitt.alleTaenze ? 0 : ti, bisTanz = s.schnitt.alleTaenze ? static_cast<int>(taenze.size()) : ti + 1;
    z.taenze << s.kriterien;
    for (int tj = vonTanz; tj < bisTanz; ++tj)
        z.taenze << (s.kriterien.isEmpty() ? QStringLiteral("%1") : tx("%1: Platz")).arg(tanzName(taenze[static_cast<std::size_t>(tj)])) + (istSolotanz(s.t, s.r, tj) ? tx(" (Solo, Gruppe)") : QString());
    if (s.ausgefuellt)
        trageWertungenEin(z, s, k, vonTanz, bisTanz);
    z.kuerzel = s.kennung[k];
    z.name = s.namen[k];
    z.position = s.kreuzrunde ? 0 : k + 1;
    if (s.rjs)
        setzeFormationszettel(z, s.t, *wrGruppe(s.r, id));
    return z;
}

// Angaben, die auf jedem Zettel der Runde gleich sind; die Verbandsnummer hängt `einZettel` an die Kennzeile.
WrZettel zettelvorlage(const Dokument &d, const Zettelstand &s)
{
    WrZettel z;
    z.kennzeile = q(s.t.turnierNummer).trimmed() + QStringLiteral(" # ") + rundenKuerzel(s.t, static_cast<int>(&s.r - s.t.runden.data())) + QStringLiteral(" # ");
    z.datum = datum(s.t.datum.empty() ? s.v.datumVon : s.t.datum);
    z.ort = s.v.turnierstaette.ort.empty() ? d.ort : q(s.v.turnierstaette.ort);
    z.klasse = klassenText(s.t);
    z.runde = d.runde;
    z.summenzeile = s.schnitt.alleTaenze;
    z.paare = static_cast<int>(s.nummern.size());
    if (abweichendeBezeichnung())
        z.paareText = tx("%1 Paare").arg(z.paare);
    if (s.kreuzrunde)
        z.vorgabe = s.r.zuQualifizieren > 0 ? tx("%1 Kreuze").arg(s.r.zuQualifizieren) : tx("___ Kreuze");
    if (s.ausgefuellt)
        z.hinweis = tx("Ausgefüllt aus den erfassten Wertungen");
    if (d.zettelrunde && !d.zettelrunde->ohne.empty()) {
        QStringList fehlen;
        for (int nr : d.zettelrunde->ohne)
            fehlen << QString::number(nr);
        z.ohne = tx("ohne Nr. %1").arg(fehlen.join(QStringLiteral(", ")));
    }
    return z;
}

// Kreuzzettel für Auswahlrunden, Platzzettel für die Platzierungsrunde (nach der
// Phase; AJS hat eigene Zettel, Liste::AjsZettel).
// `ausgefuellt`: mit den erfassten Wertungen statt als Formular.
Dokument wrZettel(const Veranstaltung &v, const Druckauftrag &a, bool ausgefuellt = false)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = rundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    d.fehler = zettelHindernis(t, *r, ausgefuellt);
    if (!d.fehler.isEmpty())
        return d;
    Zettelstand s{v, t, *r, ausgefuellt, istAuswahlrunde(*r), !r->wrGruppen.empty()};
    const auto &taenze = effektiveTaenze(t, *r);
    if (s.kreuzrunde && !ausgefuellt && hatAuslosung(*r)) {
        const Auslosung *los = auslosungFuer(d, t, *r);
        if (!los)
            return d;
        // Bei einer Gruppe oder Einzelvorträgen ist nichts zu sortieren.
        s.nachGruppen = a.nachGruppen && los->front().size() > 1 && !s.rjs;
        if (s.nachGruppen)
            s.gruppeVon = gruppenJeTanz(*los, taenze.size());
    }
    s.nummern = zettelfolge(t, *r);
    if (ausgefuellt) {
        ohneNieGestartete(s.nummern, t, *r);
    } else {
        nurAntretende(s.nummern, *r);
        d.zettelrunde = zettelrunde(t, *r, s.nummern);
    }
    s.kennung = kennungen(v, t, *r, static_cast<int>(effektiveWertungsrichter(t, *r).size()), &s.namen);
    s.schnitt = zettelaufteilung(t, *r, s.nachGruppen);
    if (!s.kreuzrunde && !s.rjs)
        s.kriterien = kriterienzeilen(t, *r, regelnDesTurniers(v, t));
    s.vorlage = zettelvorlage(d, s);
    d.zettelJeBlatt = s.rjs ? zettelmass::rjsJeBlatt : std::clamp(a.zettelJeBlatt, 1, zettelmass::hoechstensJeBlatt);
    const int teile = s.schnitt.alleTaenze ? 1 : static_cast<int>(taenze.size());
    for (const int k : zettelreihenfolge(s))
        for (int ti = 0; ti < teile; ++ti) {
            const std::vector<int> nummern = nummernDesTanzes(s, ti);
            for (int von = 0; von < static_cast<int>(nummern.size()); von += s.schnitt.jeZettel)
                d.zettel << einZettel(s, k, ti, nummern, von);
        }
    return d;
}

// --- Stichrunden (kern/stichrunde.h) ------------------------------------------

const Stichrunde *stichrundeFuer(Dokument &d, const Turnier &t, int index)
{
    if (t.stichrunden.empty()) {
        d.fehler = QSATZ("Für das Turnier ist keine Stichrunde angesetzt.");
        return nullptr;
    }
    const int i = index < 0 || index >= static_cast<int>(t.stichrunden.size()) ? static_cast<int>(t.stichrunden.size()) - 1 : index;
    const Stichrunde &s = t.stichrunden[static_cast<std::size_t>(i)];
    d.runde = s.zweck == Stichrundenzweck::PlatzEins && s.platzVon > 1 ? tx("Stichrunde um Platz %1").arg(s.platzVon)
              : s.zweck == Stichrundenzweck::PlatzEins                     ? tx("Stichrunde um Platz 1")
              : s.zweck == Stichrundenzweck::Schnitt                       ? tx("Redance am Schnitt")
              : s.zweck == Stichrundenzweck::Qualifikation                 ? tx("Platzierungsrunde zur Qualifikation")
              : s.zweck == Stichrundenzweck::Relegation                    ? tx("Platzierungsrunde zur Relegation")
                                                                           : tx("Stichrunde Meisterschaftsqualifikation");
    return &s;
}

QString stichrundenKennung(const Veranstaltung &v, const Turnier &t, const Stichrunde &s, int i, QString *name = nullptr)
{
    const auto &ids = richterDerStichrunde(t, s);
    const Wertungsrichter *w = i < static_cast<int>(ids.size()) ? findeWertungsrichter(v, ids[static_cast<std::size_t>(i)]) : nullptr;
    if (name)
        *name = w ? q(w->name) : QString();
    return w && !w->kennung.empty() ? q(w->kennung) : q(wrKennung(i));
}

// Gruppe des Wertungsrichters in Spalte `k`; nullptr = keine.
const Wrgruppe *gruppeDerStichrunde(const Turnier &t, const Stichrunde &s, int k)
{
    const int id = richterDerStichrunde(t, s)[static_cast<std::size_t>(k)];
    const auto it = std::find_if(s.wrGruppen.begin(), s.wrGruppen.end(), [&](const Wrgruppe &g) {
        return std::find(g.wertungsrichterIds.begin(), g.wertungsrichterIds.end(), id) != g.wertungsrichterIds.end();
    });
    return it == s.wrGruppen.end() ? nullptr : &*it;
}

// Wie in der Endrunde: je Wertungsrichter und Tanz ein Zettel. `vorlage`: was auf allen gleich ist.
WrZettel zettelDerStichrunde(const Veranstaltung &v, const Turnier &t, const Stichrunde &s, int k, WrZettel vorlage)
{
    WrZettel z = std::move(vorlage);
    const Wertungsrichter *w = findeWertungsrichter(v, richterDerStichrunde(t, s)[static_cast<std::size_t>(k)]);
    z.kennzeile = q(t.turnierNummer).trimmed() + QStringLiteral(" # S # ") + (w ? q(verbandsnummer(*w, t)).trimmed() : QString());
    z.kuerzel = stichrundenKennung(v, t, s, k, &z.name);
    z.position = k + 1;
    if (const Wrgruppe *g = gruppeDerStichrunde(t, s, k)) {
        setzeFormationszettel(z, t, *g);
        z.runde = tx("Stichrunde"); // schmales Feld im Formular, um welchen Platz steht in der Fußzeile
    }
    return z;
}

Dokument stichrundenZettel(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Stichrunde *s = stichrundeFuer(d, t, a.rundenIndex);
    if (!s)
        return d;
    const auto &ids = richterDerStichrunde(t, *s);
    const auto &taenze = taenzeDerStichrunde(t, *s);
    if (ids.empty() || taenze.empty()) {
        d.fehler = QSATZ("Der Stichrunde fehlen Wertungsrichter oder Tänze.");
        return d;
    }
    const QStringList kriterien = t.runden.empty() ? QStringList() : kriterienzeilen(t, t.runden.back(), regelnDesTurniers(v, t));
    // Formation: das DTV-Formular mit den Gebieten der gelosten Gruppe, erst die unteren.
    const bool rjs = !s->wrGruppen.empty();
    std::vector<int> spalten(ids.size());
    std::iota(spalten.begin(), spalten.end(), 0);
    if (rjs)
        std::stable_sort(spalten.begin(), spalten.end(), [&](int x, int y) { return gruppeDerStichrunde(t, *s, x) < gruppeDerStichrunde(t, *s, y); });
    d.zettelJeBlatt = rjs ? zettelmass::rjsJeBlatt : std::clamp(a.zettelJeBlatt, 1, zettelmass::hoechstensJeBlatt);
    WrZettel vorlage;
    vorlage.datum = datum(t.datum.empty() ? v.datumVon : t.datum);
    vorlage.ort = v.turnierstaette.ort.empty() ? d.ort : q(v.turnierstaette.ort);
    vorlage.klasse = klassenText(t);
    vorlage.runde = d.runde;
    for (int nr : sortiert(s->startnummern))
        vorlage.nummern << QString::number(nr);
    vorlage.paare = static_cast<int>(vorlage.nummern.size());
    if (abweichendeBezeichnung())
        vorlage.paareText = tx("%1 Paare").arg(vorlage.paare);
    vorlage.hinweis = tx("Plätze 1 bis %1 je Tanz, jeder Platz genau einmal").arg(vorlage.paare);
    for (const int k : spalten)
        for (const auto &einTanz : taenze) {
            vorlage.taenze = kriterien;
            vorlage.taenze << (kriterien.isEmpty() ? QStringLiteral("%1") : tx("%1: Platz")).arg(tanzName(einTanz));
            d.zettel << zettelDerStichrunde(v, t, *s, k, vorlage);
        }
    return d;
}

Dokument stichrundenwertung(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Stichrunde *s = stichrundeFuer(d, t, a.rundenIndex);
    if (!s)
        return d;
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    const Stichrundenauswertung e = werteStichrundeImTurnier(t, *s, regeln);
    if (!e.auswertbar) {
        d.fehler = q(stichrundeUnvollstaendig(t, *s, regeln));
        return d;
    }
    const auto &taenze = taenzeDerStichrunde(t, *s);
    const int wr = static_cast<int>(richterDerStichrunde(t, *s).size());
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        Abschnitt ab;
        ab.ueberschrift = tanzName(taenze[ti]);
        ab.spalten = {{tx("Nr."), 0.6, true}, {tx("Paar"), 3.2}};
        for (int k = 0; k < wr; ++k)
            ab.spalten.append({stichrundenKennung(v, t, *s, k), 0.5, true});
        ab.spalten.append({tx("Tanzplatz"), 0.9, true});
        for (std::size_t i = 0; i < s->startnummern.size(); ++i) {
            const Starter *st = starterMitNummer(v, t, s->startnummern[i]);
            QStringList z{QString::number(s->startnummern[i]), st ? paar(*st) : QString()};
            for (int k = 0; k < wr; ++k)
                z << QString::number(s->wertungen[ti][i][static_cast<std::size_t>(k)]);
            z << QString::number(e.ergebnis.auswertung.tanzplaetze[ti][i], 'g', 3);
            ab.zeilen.append({z});
        }
        d.abschnitte << ab;
    }
    Abschnitt erg;
    erg.ueberschrift = tx("Ergebnis");
    erg.spalten = {{tx("Rang"), 0.9}, {tx("Nr."), 0.6, true}, {tx("Paar"), 3.2},
                   {tx("Summe"), 0.8, true}, {tx("Regel"), 1}};
    for (std::size_t i = 0; i < s->startnummern.size(); ++i) {
        const Starter *st = starterMitNummer(v, t, s->startnummern[i]);
        const Endplatz &p = e.ergebnis.auswertung.plaetze[i];
        erg.zeilen.append({{platzAusgabe(platzText(e.ergebnis.rang[i])), QString::number(s->startnummern[i]), st ? paar(*st) : QString(),
                            QString::number(p.summe, 'g', 4), regelText(p)}});
    }
    std::sort(erg.zeilen.begin(), erg.zeilen.end(), [](const Zeile &x, const Zeile &y) { return x.zellen.at(0) < y.zellen.at(0); });
    if (!s->gleichstandGruppe.empty())
        for (const std::string &h : e.ergebnis.hinweise) // Gleichstand über die unteren Wertungsrichter entschieden
            erg.hinweise << kernsatz(q(h));
    for (const std::string &x : stichrundenausfallSaetze(t, *s))
        erg.hinweise << kernsatz(q(x));
    erg.hinweise << (stichrundeUeberholt(t, *s) && s->zweck == Stichrundenzweck::Meisterschaft
                         ? tx("Zählt nicht: Das Ergebnis wurde geändert, die Stichrunde passt nicht mehr dazu")
                     : stichrundeUeberholt(t, *s)
                         ? tx("Zählt nicht: Das Ergebnis der Endrunde wurde geändert, die Paare teilen den Platz nicht mehr")
                         : stichrundenSatz(t, *s, regeln));
    if (!s->angesetztDurch.empty())
        erg.hinweise << tx("Angesetzt durch: ") + q(s->angesetztDurch);
    d.abschnitte << erg;
    return d;
}

// --- Absolute Wertung (WDSF AJS, kern/ajs.h) -----------------------------------
// Druckauftrag::rundenIndex = Index in Turnier::runden; -1 oder keine AJS-Runde
// dort = letzte AJS-Runde des Turniers.

const Runde *ajsRundeFuer(Dokument &d, const Turnier &t, int ri)
{
    int i = ri >= 0 && ri < static_cast<int>(t.runden.size()) && istAjsRunde(t.runden[static_cast<std::size_t>(ri)]) ? ri : -1;
    for (int k = static_cast<int>(t.runden.size()) - 1; i < 0 && k >= 0; --k)
        if (istAjsRunde(t.runden[static_cast<std::size_t>(k)]))
            i = k;
    if (i < 0) {
        d.fehler = QSATZ("Im Turnier ist keine Runde mit absoluter Wertung (AJS).");
        return nullptr;
    }
    static const Regelwerk ohnePlan;
    d.runde = rundeText(t, i, ohnePlan);
    return &t.runden[static_cast<std::size_t>(i)];
}

QString ajsWrKennung(const Veranstaltung &v, int id)
{
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    return w && !w->kennung.empty() ? q(w->kennung) : QString::number(id);
}

QStringList ajsVermerkZeilen(const Veranstaltung &v, const Turnier &t, const Runde &r, bool begruendungen = true)
{
    QStringList l;
    for (const auto &s : ajsVermerke(t, r, v.wertungsrichter, begruendungen))
        l << kernsatz(q(s));
    return l;
}

using Positionsspalten = std::map<qsizetype, std::vector<int>>; // Spalte → Startfolge des Solotanzes

// Je Startnummer eine Zeile zum Ausfüllen, in den Positionsspalten der Platz in der Startfolge.
void setzeNummernzeilen(Abschnitt &ab, const std::vector<int> &nummern, const Positionsspalten &positionen)
{
    for (int nr : nummern) {
        QStringList z{QString::number(nr)};
        for (int c = 1; c < ab.spalten.size(); ++c) {
            const auto p = positionen.find(c);
            const auto it = p == positionen.end() ? std::vector<int>::const_iterator{} : std::find(p->second.begin(), p->second.end(), nr);
            z << (p == positionen.end() || it == p->second.end() ? QString() : QString::number(it - p->second.begin() + 1));
        }
        ab.zeilen.append({z});
    }
}

// Spalte für die Startposition, wenn die Folge des Solotanzes gelost ist.
void ergaenzePositionsspalte(Abschnitt &ab, Positionsspalten &positionen, const std::string &tanz, const std::vector<int> &folge)
{
    if (folge.empty())
        return;
    positionen[ab.spalten.size()] = folge;
    ab.spalten.append({tanzKuerzel(tanz) + tx(" Pos."), 0.7, true});
}

QString erlaubteWerte(const AjsRegeln &g)
{
    return tx("Erlaubte Werte: %1 bis %2 in Schritten von %3.")
        .arg(dezimal(ajsWertText(g.wertMin, g)), dezimal(ajsWertText(g.wertMax, g)), dezimal(ajsWertText(g.schritt, g)));
}

// Formular eines Wertungsrichters, noch ohne Spalten.
Abschnitt ajsFormular(const Dokument &d, const Veranstaltung &v, int id, const QString &name)
{
    Abschnitt ab;
    ab.ueberschrift = tx("Wertungsrichter %1%2").arg(ajsWrKennung(v, id), name);
    ab.neueSeite = !d.abschnitte.isEmpty();
    ab.gitter = true;
    ab.zeilenFaktor = 1.6;
    return ab;
}

// AJS 24: je Tanz ein bis vier Felder. Mehr als 16 Felder (zehn Tänze) gehen auf eine zweite Seite.
void ajsZettelMitSkating(Dokument &d, const Veranstaltung &v, const Turnier &t, const Runde &r, const Wertungsrichter &w, const std::vector<int> &nummern)
{
    const AjsRegeln &g = r.ajs.regeln;
    const auto &taenze = effektiveTaenze(t, r);
    std::size_t ti = 0;
    while (ti < taenze.size()) {
        Abschnitt ab = ajsFormular(d, v, w.id, w.name.empty() ? QString() : QStringLiteral(" – ") + q(w.name));
        ab.kopfzeilen << erlaubteWerte(g)
                      << (istPlatzierungsrunde(r)
                              ? tx("Finale: In jeder Spalte bekommt jedes Paar einen eigenen Wert, kein Wert doppelt.")
                              : tx("%1 Kreuze je Spalte für die höchsten Werte. Gleiche Werte sind erlaubt, nicht aber an der Grenze zwischen Kreuz und keinem Kreuz.")
                                    .arg(r.zuQualifizieren));
        ab.spalten = {{tx("Nr."), 0.7, true}};
        Positionsspalten positionen;
        for (; ti < taenze.size(); ++ti) {
            const std::vector<AjsSpalte> s = ajsSpalten(r.ajs, static_cast<int>(ti));
            const std::vector<int> folge = solofolge(t, r, static_cast<int>(ti));
            if (ab.spalten.size() > 1 && ab.spalten.size() + static_cast<qsizetype>(s.size()) + !folge.empty() > 17)
                break;
            ergaenzePositionsspalte(ab, positionen, taenze[ti], folge);
            for (const AjsSpalte &x : s)
                ab.spalten.append({tanzKuerzel(taenze[ti]) + (istAjsSolotanz(r, static_cast<int>(ti)) ? tx(" Solo ") : QStringLiteral(" "))
                                       + (s.size() > 1 ? q(x.kuerzel) : QString()),
                                   1, false, true});
        }
        setzeNummernzeilen(ab, nummern, positionen);
        if (!positionen.empty())
            ab.hinweise << tx("Pos. = Startposition des Paares im Solotanz.");
        ab.hinweise << duellZeilen(t, r) << ajsVermerkZeilen(v, t, r).mid(0, 1);
        ab.unterschriften << tx("Unterschrift Wertungsrichter");
        d.abschnitte << ab;
    }
}

// Team Match: eine Zeile je Auftritt, eine Spalte je Mannschaft.
void setzeTeamMatchFelder(Abschnitt &ab, const Turnier &t, const Runde &r, const std::vector<int> &nummern)
{
    const AjsRegeln &g = r.ajs.regeln;
    ab.zeilenFaktor = 1.2;
    ab.kopfzeilen << tx("Je Auftritt eine Note, die beste ist %1. Erlaubte Werte: %1 bis %2 in Schritten von %3.")
                         .arg(dezimal(ajsWertText(g.wertMin, g)), dezimal(ajsWertText(g.wertMax, g)), dezimal(ajsWertText(g.schritt, g)));
    ab.spalten = {{tx("Auftritt"), 3}};
    for (int nr : nummern)
        ab.spalten.append({QString::number(nr), 1, false, true});
    for (const std::string &tanz : effektiveTaenze(t, r)) {
        QStringList z{tanzName(tanz)};
        for (std::size_t i = 0; i < nummern.size(); ++i)
            z << QString();
        ab.zeilen.append({z});
    }
}

// Was je Komponente einzutragen ist: eine Klasse oder Punkte bis zum Höchstwert.
QStringList einstufungsangaben(const AjsRegeln &g)
{
    QStringList namen, punkte;
    bool nurKlassen = true;
    for (const auto &k : g.komponenten) {
        nurKlassen = nurKlassen && !k.stufen.empty();
        for (const auto &[name, wert] : k.stufen)
            if (wert > 0)
                namen << q(name);
        punkte << tx("%1: %2 bis %3 Punkte").arg(tx(k.name.c_str()), dezimal(ajsWertText(g.wertMin, g)), dezimal(ajsWertText(k.hoechstens > 0 ? k.hoechstens : g.wertMax, g)));
    }
    return nurKlassen ? QStringList{tx("Bitte je Starter genau eine Klasse eintragen: %1.").arg(namen.join(QStringLiteral(", ")))} : punkte;
}

// Punkte und Buchstaben bzw. Klasse (TAF).
void setzeBuchstabenfelder(Abschnitt &ab, const AjsRegeln &g, const std::vector<int> &nummern)
{
    if (ajsBuchstaben(g))
        ab.kopfzeilen << tx("Punkte von %1 bis %2, dazu für die Besten einen Buchstaben: je %3-mal A, B, C und D, den übrigen X.")
                             .arg(dezimal(ajsWertText(g.wertMin, g)), dezimal(ajsWertText(g.wertMax, g))).arg(ajsBuchstabenJeWr(g, static_cast<int>(nummern.size())));
    else
        ab.kopfzeilen << einstufungsangaben(g);
    ab.spalten = {{tx("Nr."), 0.7, true}};
    for (const auto &k : g.komponenten)
        ab.spalten.append({q(k.kuerzel), 1, false, true});
    setzeNummernzeilen(ab, nummern, {});
}

// Je Tanz die Felder der Wertungsrichtergruppe `gruppe`: Gruppentanz eins, Solotanz je Komponente eins.
void setzeKomponentenfelder(Abschnitt &ab, const Turnier &t, const Runde &r, int gruppe, const std::vector<int> &nummern)
{
    const AjsRegeln &g = r.ajs.regeln;
    const auto &taenze = effektiveTaenze(t, r);
    ab.kopfzeilen << tx("Gruppe %1: Sie werten %2.")
                         .arg(q(g.gruppen[static_cast<std::size_t>(gruppe)]),
                              q(ajsKomponentenDerGruppe(g, gruppe, AjsTanzart::Solo)))
                  << (g.immerZweiWerte
                          ? tx("Je Vortrag und Komponente ein Wert.")
                          : tx("Gruppentanz: ein Wert je Paar (zählt für beide Komponenten). Solotanz: je Komponente ein Wert."))
                  << tx("Erlaubte Werte: %1 bis %2 in Schritten von %3.")
                         .arg(dezimal(ajsWertText(g.wertMin)), dezimal(ajsWertText(g.wertMax)), dezimal(ajsWertText(g.schritt)));
    ab.spalten = {{tx("Nr."), 0.7, true}};
    Positionsspalten positionen;
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        if (ajsTanzart(r, static_cast<int>(ti)) != AjsTanzart::Solo) {
            ab.spalten.append({tanzKuerzel(taenze[ti]), 1.2, false, true});
            continue;
        }
        ergaenzePositionsspalte(ab, positionen, taenze[ti], solofolge(t, r, static_cast<int>(ti)));
        const QString vorsatz = !g.immerZweiWerte ? tanzKuerzel(taenze[ti]) + tx(" Solo ")
                                : taenze.size() > 1 ? tanzKuerzel(taenze[ti]) + QLatin1Char(' ') : QString();
        for (int wi = 0; wi < kAjsWerteHoechstens; ++wi)
            for (const auto &k : g.komponenten)
                if (k.gruppe == gruppe && k.wert == wi)
                    ab.spalten.append({vorsatz + q(k.kuerzel), 1, false, true});
    }
    ab.hinweise << duellZeilen(t, r);
    setzeNummernzeilen(ab, nummern, positionen);
    if (!positionen.empty())
        ab.hinweise << tx("Pos. = Startposition des Paares im Solotanz.");
}

// Wertungsrichterzettel: je WR eine Seite, Zeilen = Paare, je Tanz ein Feld
// (Gruppentanz) bzw. zwei Felder (Solotanz) für seine Komponenten.
Dokument ajsZettel(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = ajsRundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    const AjsRunde &aj = r->ajs;
    // Einzelvorträge (Formation): in Auftrittsfolge, sobald sie gelost ist (WDSF CR F.7.6).
    std::vector<int> nummern = r->einzelvortrag ? startfolge(t, *r) : std::vector<int>{};
    if (nummern.empty())
        nummern = sortiert(r->startnummern);
    nurAntretende(nummern, *r);
    d.querformat = true;
    for (int id : effektiveWertungsrichter(t, *r)) {
        const int g = ajsGruppeVon(aj, id);
        if (g < 0 || ajsAusgefallen(aj, id))
            continue;
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        if (ajsMitSkating(aj.regeln)) {
            Wertungsrichter wer = w ? *w : Wertungsrichter{};
            wer.id = id;
            ajsZettelMitSkating(d, v, t, *r, wer, nummern);
            continue;
        }
        Abschnitt ab = ajsFormular(d, v, id, w ? QStringLiteral(" – ") + q(w->name) : QString());
        if (ajsNotensumme(aj.regeln))
            setzeTeamMatchFelder(ab, t, *r, nummern);
        else if (ajsBuchstaben(aj.regeln) || ajsEinstufung(aj.regeln))
            setzeBuchstabenfelder(ab, aj.regeln, nummern);
        else
            setzeKomponentenfelder(ab, t, *r, g, nummern);
        ab.hinweise << ajsVermerkZeilen(v, t, *r).mid(0, 1);
        ab.unterschriften << tx("Unterschrift Wertungsrichter");
        d.abschnitte << ab;
    }
    if (d.abschnitte.isEmpty())
        d.fehler = QSATZ("Den Wertungsrichtern der Runde sind keine AJS-Gruppen zugeordnet.");
    return d;
}

// Vermerke und Hinweise der Auswertung; die Liste hängt aus.
QStringList ajsErgebnishinweise(const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e)
{
    QStringList l = ajsVermerkZeilen(v, t, r, false);
    for (const auto &h : e.hinweise)
        l << kernsatz(q(h));
    return l;
}

// TAF: Setzliste nach Buchstaben oder Klassen der Sichtung.
Abschnitt ajsSetzliste(const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e)
{
    const bool buchstaben = ajsBuchstaben(r.ajs.regeln);
    Abschnitt erg;
    erg.ueberschrift = buchstaben ? tx("Setzliste") : tx("Ergebnis der Sichtung");
    if (buchstaben)
        erg.spalten = {{tx("Platz"), 0.9}, {tx("Nr."), 0.6, true}, {tx("Name"), 3.4}, {tx("Buchstaben"), 1, true}, {tx("Anzahl"), 0.8, true}, {tx("Punkte"), 0.8, true}, {tx("Redance"), 0.8, true}};
    else
        erg.spalten = {{tx("Nr."), 0.6, true}, {tx("Name"), 3.4}, {tx("Klasse"), 1.6}};
    for (std::size_t k : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[k];
        const Starter *st = starterMitNummer(v, t, p.startnummer);
        QStringList z{QString::number(p.startnummer), st ? paar(*st) : QString()};
        if (buchstaben) {
            z.prepend(platzAusgabe(platzText(p.platz)));
            z << dezimal(ajsPunkteText(p.gesamt)) << QString::number(p.buchstaben) << QString::number(p.punktsumme / 100) << (p.redance > 0 ? QString::number(p.redance) : QString());
        } else {
            z << q(p.klasse);
        }
        erg.zeilen.append({z});
    }
    erg.hinweise << ajsErgebnishinweise(v, t, r, e);
    return erg;
}

// Disqualifizierte wie in der Ergebnisliste: Platz mit „D“ (WDSF) oder ohne Platz.
QString ajsPlatz(const AjsPaarergebnis &p, const Gesamtergebnis &gesamt, int ri)
{
    if (p.disqualifiziert)
        for (const Ergebniszeile &z : gesamt.zeilen)
            if (z.startnummer == p.startnummer && z.letzteRunde == ri)
                return platzZelle(z);
    return platzAusgabe(platzText(p.platz));
}

// Spalten der Gesamttabelle; `noten`: Team Match, ohne Tänze.
void setzeAjsGesamtspalten(Abschnitt &erg, const Turnier &t, const Runde &r, const AjsAuswertung &e, bool noten)
{
    const auto &taenze = effektiveTaenze(t, r);
    const bool punkte = e.art == AjsErgebnisart::Punkte, plaetze = e.art == AjsErgebnisart::Plaetze;
    erg.ueberschrift = noten ? tx("Ergebnis") : tx("Ergebnis (absolute Wertung)");
    erg.spalten = {{tx("Platz"), 0.9}, {tx("Nr."), 0.6, true}, {noten ? tx("Mannschaft") : tx("Paar"), 3.4}};
    for (std::size_t ti = 0; ti < taenze.size() && !noten; ++ti)
        erg.spalten.append({tanzKuerzel(taenze[ti]) + (istAjsSolotanz(r, static_cast<int>(ti)) ? tx(" (S)") : QString()),
                            0.9, true});
    erg.spalten.append({punkte ? tx("Gesamt") : plaetze ? tx("Summe") : tx("Kreuze"), 1.0, true});
    if (plaetze)
        erg.spalten.append({tx("Regel"), 0.7, true});
}

// Platz, Tanzergebnisse und Gesamt je Paar.
Abschnitt ajsGesamttabelle(const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e)
{
    // Team Match hat 20 bis 40 Auftritte: hier nur die Summe, die Noten stehen je Auftritt darunter.
    const bool noten = ajsNotensumme(r.ajs.regeln);
    const bool plaetze = e.art == AjsErgebnisart::Plaetze;
    Abschnitt erg;
    setzeAjsGesamtspalten(erg, t, r, e, noten);
    const Gesamtergebnis gesamt = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
    for (std::size_t k : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[k];
        const Starter *st = starterMitNummer(v, t, p.startnummer);
        QStringList z{ajsPlatz(p, gesamt, static_cast<int>(&r - t.runden.data())), QString::number(p.startnummer), st ? paar(*st) : QString()};
        for (const auto &te : p.taenze)
            if (!noten)
                z << dezimal(ajsTanzText(e, te));
        if (plaetze)
            z << (p.letzter ? QString() : dezimal(QString::number(p.skating.summe).replace(QLatin1Char('.'), QLatin1Char(',')).toStdString()))
              << (p.letzter || p.skating.regel < 10 ? QString() : QString::number(p.skating.regel));
        else
            z << dezimal(ajsErgebnisText(e, p));
        erg.zeilen.append({z});
    }
    erg.hinweise << ajsErgebnishinweise(v, t, r, e);
    return erg;
}

// Team Match: je Auftritt die Note jeder Mannschaft.
Abschnitt ajsNotenJeAuftritt(const std::vector<std::string> &taenze, const AjsAuswertung &e)
{
    Abschnitt ab;
    ab.ueberschrift = tx("Noten je Auftritt");
    ab.spalten = {{tx("Auftritt"), 3}};
    for (std::size_t k : e.rangfolge)
        ab.spalten.append({QString::number(e.paare[k].startnummer), 1, true});
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        QStringList z{tanzName(taenze[ti])};
        for (std::size_t k : e.rangfolge)
            z << (ti < e.paare[k].taenze.size() ? dezimal(ajsTanzText(e, e.paare[k].taenze[ti])) : QString());
        ab.zeilen.append({z});
    }
    return ab;
}

// AJS 24: je Wert die Kreuze oder Plätze aller Wertungsrichter.
void setzeStimmentabelle(Abschnitt &ab, const Runde &r, const AjsAuswertung &e, std::size_t ti)
{
    const bool plaetze = e.art == AjsErgebnisart::Plaetze;
    for (const AjsSpalte &s : ajsSpalten(r.ajs, static_cast<int>(ti)))
        ab.spalten.append({q(s.kuerzel), plaetze ? 2.4 : 0.9, !plaetze});
    ab.spalten.append({plaetze ? tx("Platz in Tanz") : tx("Kreuze"), 0.9, true});
    for (std::size_t k : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[k];
        const AjsTanzergebnis &te = p.taenze[ti];
        if (te.komponenten.empty())
            continue; // nicht getanzt
        QStringList z{QString::number(p.startnummer)};
        for (const auto &c : te.komponenten) {
            QStringList stimmen;
            for (int x : c.stimmen)
                stimmen << QString::number(x);
            z << (plaetze ? stimmen.join(QLatin1Char(' ')) : QString::number(std::accumulate(c.stimmen.begin(), c.stimmen.end(), 0)));
        }
        z << dezimal(ajsTanzText(e, te));
        ab.zeilen.append({z});
    }
}

void setzePunktetabelle(Abschnitt &ab, const Runde &r, const AjsAuswertung &e, std::size_t ti)
{
    for (const auto &k : r.ajs.regeln.komponenten)
        ab.spalten.append({q(k.kuerzel), 0.9, true});
    if (kAjsAbzugSichtbar)
        ab.spalten.append({tx("Abzug"), 0.8, true});
    ab.spalten.append({tx("Tanz"), 0.9, true});
    for (std::size_t k : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[k];
        const AjsTanzergebnis &te = p.taenze[ti];
        QStringList z{QString::number(p.startnummer)};
        for (const auto &c : te.komponenten)
            z << dezimal(ajsPunkteText(c.ergebnis)) + (c.rueckfall ? QStringLiteral("*") : QString());
        if (kAjsAbzugSichtbar)
            z << (te.abzug ? QStringLiteral("−") + dezimal(ajsPunkteText(te.abzug)) : QString());
        z << dezimal(ajsPunkteText(te.summe));
        ab.zeilen.append({z});
    }
    ab.hinweise << tx("* kein Wert im Toleranzfenster: Mittel aller Werte der Gruppe");
}

// Ergebnisliste: Platz, Tanzergebnisse, Gesamt; je Tanz die Komponenten.
Dokument ajsErgebnis(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = ajsRundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    const AjsAuswertung e = werteAjsRunde(t, *r);
    if (!e.auswertbar) {
        QStringList f;
        for (const auto &x : e.fehler)
            f << q(x);
        d.fehler = QSATZ("Die AJS-Runde ist noch nicht auswertbar: ") + f.join(QStringLiteral(" "));
        return d;
    }
    d.querformat = true;
    const auto &taenze = effektiveTaenze(t, *r);
    if (ajsBuchstaben(r->ajs.regeln) || ajsEinstufung(r->ajs.regeln)) {
        d.abschnitte << ajsSetzliste(v, t, *r, e);
        return d;
    }
    d.abschnitte << ajsGesamttabelle(v, t, *r, e);
    if (ajsNotensumme(r->ajs.regeln)) {
        d.abschnitte << ajsNotenJeAuftritt(taenze, e);
        return d;
    }
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        Abschnitt ab;
        ab.ueberschrift = tanzName(taenze[ti]) + (istAjsSolotanz(*r, static_cast<int>(ti)) ? tx(" (Solo)") : QString());
        ab.zusammenhalten = true;
        ab.spalten = {{tx("Nr."), 0.6, true}};
        if (e.art == AjsErgebnisart::Punkte)
            setzePunktetabelle(ab, *r, e, ti);
        else
            setzeStimmentabelle(ab, *r, e, ti);
        d.abschnitte << ab;
    }
    return d;
}

// Tabelle mit einer Spalte je Wertungsrichter, der in der Runde gewertet hat; `ids`: wer das ist.
Abschnitt ajsRichtertabelle(const Veranstaltung &v, const Turnier &t, const Runde &r, const QString &ueberschrift, std::vector<int> &ids)
{
    Abschnitt ab;
    ab.zusammenhalten = true;
    ab.ueberschrift = ueberschrift;
    ab.spalten = {{tx("Nr."), 0.6, true}};
    ids.clear();
    for (int id : effektiveWertungsrichter(t, r))
        if (!ajsAusgefallen(r.ajs, id)) {
            ids.push_back(id);
            ab.spalten.append({ajsWrKennung(v, id), 1.0, true});
        }
    return ab;
}

// TAF: je Komponente die Punkte, Buchstaben oder Klassen der Wertungsrichter.
QList<Abschnitt> ajsEinzelnoten(const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e)
{
    QList<Abschnitt> l;
    for (const AjsKomponentenregel &regel : r.ajs.regeln.komponenten) {
        std::vector<int> ids;
        Abschnitt ab = ajsRichtertabelle(v, t, r, q(regel.name), ids);
        for (std::size_t k : e.rangfolge) {
            QStringList z{QString::number(e.paare[k].startnummer)};
            for (int id : ids) {
                const int w = ajsWert(ajsWertung(r.ajs, 0, e.paare[k].startnummer, id), regel.wert);
                z << (w < 0 ? QStringLiteral("–") : dezimal(ajsWertText(w, r.ajs.regeln, regel.wert)));
            }
            ab.zeilen.append({z});
        }
        l << ab;
    }
    return l;
}

// Der Wert des Wertungsrichters und was daraus wurde: Platz in Klammern oder „x“ für ein Kreuz.
QString ajsStimme(const AjsKomponentenergebnis &c, int id, const AjsRegeln &regeln, bool plaetze)
{
    QString x;
    for (std::size_t i = 0; i < c.wertungsrichterIds.size(); ++i)
        if (c.wertungsrichterIds[i] == id)
            x = dezimal(ajsWertText(c.werte[i], regeln))
                + (plaetze ? QStringLiteral(" (%1)").arg(c.stimmen[i]) : c.stimmen[i] ? QStringLiteral(" x") : QString());
    return x.isEmpty() ? QStringLiteral("–") : x;
}

// AJS 24: je Tanz und Kriterium eine Tabelle.
QList<Abschnitt> ajsEinzelstimmen(const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e)
{
    const bool plaetze = e.art == AjsErgebnisart::Plaetze;
    const auto &taenze = effektiveTaenze(t, r);
    QList<Abschnitt> l;
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        const QString tanz = tanzName(taenze[ti]) + (istAjsSolotanz(r, static_cast<int>(ti)) ? tx(" (Solo)") : QString()) + QStringLiteral(" – ");
        const std::vector<AjsSpalte> spalten = ajsSpalten(r.ajs, static_cast<int>(ti));
        for (std::size_t s = 0; s < spalten.size(); ++s) {
            std::vector<int> ids;
            Abschnitt ab = ajsRichtertabelle(v, t, r, tanz + q(spalten[s].kuerzel), ids);
            for (const AjsPaarergebnis &p : e.paare) {
                QStringList z{QString::number(p.startnummer)};
                const auto &komp = p.taenze[ti].komponenten;
                for (int id : ids)
                    z << (s < komp.size() ? ajsStimme(komp[s], id, r.ajs.regeln, plaetze) : QStringLiteral("–"));
                ab.zeilen.append({z});
            }
            l << ab;
        }
    }
    if (!l.isEmpty())
        l.last().hinweise << (plaetze ? tx("In Klammern der Platz beim Wertungsrichter; – = nicht getanzt")
                                      : tx("x = Kreuz; – = nicht getanzt"));
    return l;
}

// Werte eines Wertungsrichters in einem Tanz, gestrichene in [ ].
QString ajsPunktwerte(const AjsTanzergebnis &te, int id)
{
    QStringList w;
    for (const auto &c : te.komponenten)
        for (std::size_t i = 0; i < c.wertungsrichterIds.size(); ++i)
            // je Komponente höchstens einmal je WR ausgeben; Gruppentanz: ein Wert
            if (c.wertungsrichterIds[i] == id && (te.art == AjsTanzart::Solo || w.isEmpty()))
                w << (c.gestrichen[i] ? QStringLiteral("[%1]") : QStringLiteral("%1")).arg(dezimal(ajsWertText(c.werte[i])));
    return w.join(QStringLiteral(" / "));
}

QList<Abschnitt> ajsEinzelpunkte(const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e)
{
    const auto &taenze = effektiveTaenze(t, r);
    std::vector<int> ids;
    for (const auto &g : r.ajs.gruppen)
        ids.insert(ids.end(), g.begin(), g.end());
    QList<Abschnitt> l;
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        Abschnitt ab;
        ab.ueberschrift = tanzName(taenze[ti]) + (istAjsSolotanz(r, static_cast<int>(ti)) ? tx(" (Solo)") : QString());
        ab.spalten = {{tx("Nr."), 0.6, true}};
        for (int id : ids)
            ab.spalten.append({ajsWrKennung(v, id) + QStringLiteral(" (") + q(r.ajs.regeln.gruppen[static_cast<std::size_t>(ajsGruppeVon(r.ajs, id))]) + u')',
                               1.1, true});
        for (const AjsPaarergebnis &p : e.paare) {
            QStringList z{QString::number(p.startnummer)};
            for (int id : ids)
                z << (ajsAusgefallen(r.ajs, id) ? tx("ausg.") : ajsPunktwerte(p.taenze[ti], id));
            ab.zeilen.append({z});
        }
        l << ab;
    }
    if (!l.isEmpty())
        l.last().hinweise << tx("[ ] = außerhalb des Toleranzfensters gestrichen; ausg. = für diese Runde ausgefallen");
    return l;
}

// Einzelwertungen je Tanz: Spalten = Wertungsrichter; [ ] = gestrichen.
Dokument ajsEinzelwertungen(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = ajsRundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    const AjsAuswertung e = werteAjsRunde(t, *r);
    if (!e.auswertbar) {
        d.fehler = QSATZ("Die AJS-Runde ist noch nicht auswertbar.");
        return d;
    }
    d.querformat = true;
    d.abschnitte = ajsBuchstaben(r->ajs.regeln) || ajsEinstufung(r->ajs.regeln) ? ajsEinzelnoten(v, t, *r, e)
                   : e.art != AjsErgebnisart::Punkte                            ? ajsEinzelstimmen(v, t, *r, e)
                                                                                : ajsEinzelpunkte(v, t, *r, e);
    if (!d.abschnitte.isEmpty())
        d.abschnitte.last().hinweise << ajsVermerkZeilen(v, t, *r);
    return d;
}

// Kurzzeile „WR:<Kürzel>; TL:<Nr>; BS:<Nr>“ (Nr = Verbands-ID, fehlt sie: der Name; nicht benannt: entfällt)
QString wrTlBsZeile(const Veranstaltung &v, const Turnier &t)
{
    QStringList wr;
    for (int id : t.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            wr << q(w->kennung);
    auto nr = [&](int id) {
        const Funktionaer *f = id ? findeFunktionaer(v, id) : nullptr;
        const QString n = f ? q(verbandsnummer(*f, t)) : QString();
        return n.isEmpty() && f ? q(f->name) : n;
    };
    QStringList bs;
    for (int id : t.rollen.beisitzerIds)
        if (const QString n = nr(id); !n.isEmpty())
            bs << n;
    if (verbandDesTurniers(t) == Verband::TAF) // keine Nummern des DTV, kein Beisitzer
        return tx("WR:%1").arg(wr.join(u','));
    QStringList l{tx("WR:%1").arg(wr.join(u','))};
    if (const QString tl = nr(t.rollen.turnierleiterId); !tl.isEmpty())
        l << tx("TL:%1").arg(tl);
    if (!bs.isEmpty())
        l << tx("BS:%1").arg(bs.join(u','));
    return l.join(QStringLiteral("; "));
}

// Angaben zur Runde im Kasten der Auslosung: Paare und Kreuzvorgabe.
QList<QPair<QString, QString>> auslosungsAngaben(const Turnier &t, const Runde &r, const Regelwerk &regeln)
{
    QList<QPair<QString, QString>> l{{tx("Paare"), QString::number(antretendePaare(r).size())}};
    if (r.zuQualifizieren > 0)
        l << QPair<QString, QString>{tx("Kreuzvorgabe"), tx("%1 Kreuze").arg(r.zuQualifizieren)};
    if (const std::string m = musikangabe(t, r, regeln); !m.empty())
        l << QPair<QString, QString>{tx("Musik"), kernsatz(q(m))};
    return l;
}

bool enthalten(const std::vector<int> &l, int nr) { return std::find(l.begin(), l.end(), nr) != l.end(); }

// Je Solotanz die geloste Startfolge.
QList<Abschnitt> solofolgenAbschnitte(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const auto &taenze = effektiveTaenze(t, r);
    QList<Abschnitt> l;
    for (std::size_t ti = 0; ti < taenze.size(); ++ti) {
        const std::vector<int> folge = solofolge(t, r, static_cast<int>(ti));
        if (folge.empty())
            continue;
        Abschnitt s;
        s.ueberschrift = tanzName(taenze[ti]) + tx(" (Solo)");
        s.zusammenhalten = true;
        s.spalten = {{tx("Pos."), 0.6, true}, {tx("Nr."), 0.6, true}, {tx("Paar"), 5}, {tx("Verein / Land"), 4}};
        for (std::size_t i = 0; i < folge.size(); ++i) {
            const Starter *st = starterMitNummer(v, t, folge[i]);
            s.zeilen.append({{QString::number(i + 1), QString::number(folge[i]), st ? paar(*st) : QString(), vereinOderNation(t, st)}});
        }
        l << s;
    }
    return l;
}

// Startnummer mit Vermerk, wenn das Paar ab diesem Tanz fehlt.
QString nummerMitAusfall(const Runde &r, int nr, std::size_t abTanz)
{
    return ausgefallenIm(r, nr, abTanz) ? tx("%1 (ausgefallen)").arg(nr) : QString::number(nr);
}

// Einzeln nacheinander: je Paar eine Zeile mit der Position. `da`: wer antritt.
void setzeStartreihenfolge(Abschnitt &s, const Veranstaltung &v, const Turnier &t, const Runde &r,
                           const std::vector<std::vector<int>> &gruppen, std::size_t abTanz, const std::vector<int> &da)
{
    s.spalten = {{tx("Pos."), 0.6, true},
                 {tx("Nr."), 0.6, true},
                 {tx("Paar"), 5},
                 {tx("Verein"), 4}};
    int pos = 1;
    for (const auto &g : gruppen) {
        if (!enthalten(da, g.front()))
            continue;
        const Starter *st = starterMitNummer(v, t, g.front());
        s.zeilen.append({{QString::number(pos++), nummerMitAusfall(r, g.front(), abTanz), st ? paar(*st) : QString(), vereinOderNation(t, st)}});
    }
}

void setzeGruppen(Abschnitt &s, const Runde &r, const std::vector<std::vector<int>> &gruppen, std::size_t abTanz, const std::vector<int> &da)
{
    s.spalten = {{tx("Gruppe"), 0.9, true},
                 {tx("Startnummern"), 8},
                 {tx("Paare"), 0.8, true}};
    s.hoechstBreiteMm = 150;
    int g = 1;
    for (const auto &gruppe : gruppen) {
        QStringList nr;
        for (int x : sortiert(gruppe))
            if (enthalten(da, x))
                nr << nummerMitAusfall(r, x, abTanz);
        s.zeilen.append({{QString::number(g++), nr.join(QStringLiteral(", ")), QString::number(nr.size())}});
    }
}

Dokument auslosungGruppen(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = rundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    const Auslosung *los = auslosungFuer(d, t, *r);
    if (!los)
        return d;
    d.angabenLinks << auslosungsAngaben(t, *r, regelnDesTurniers(v, t));
    d.angabenZusatz = wrTlBsZeile(v, t);
    const auto &taenze = effektiveTaenze(t, *r);
    const std::vector<int> da = antretendePaare(*r); // Ausgefallene behalten nur ihren Platz für die Rücknahme
    const QString herkunft = tx("%1 Paare · Auslosung: %2.").arg(da.size()).arg(herkunftText(r->auslosung));
    if (hatSolotaenze(t, *r)) {
        d.liste = tx("Startfolge der Solotänze");
        if (!pruefeSolofolgen(d, t, *r))
            return d;
        d.abschnitte << solofolgenAbschnitte(v, t, *r);
        d.abschnitte.last().hinweise << tx("Tanzfolge: ") + auftrittsfolge(t, *r) << herkunft;
        return d;
    }
    const bool jeTanz = r->auslosung.jeTanz, reihe = istReihenfolge(*los);
    for (std::size_t ti = 0; ti < (jeTanz ? los->size() : 1); ++ti) {
        Abschnitt s;
        s.ueberschrift = jeTanz ? tanzName(taenze[ti]) : tx("Alle Tänze");
        s.zusammenhalten = true;
        const std::size_t ab = jeTanz ? ti : taenze.size(); // eine Einteilung für alle: jeder Ausfall zählt
        if (reihe)
            setzeStartreihenfolge(s, v, t, *r, (*los)[ti], ab, da);
        else
            setzeGruppen(s, *r, (*los)[ti], ab, da);
        d.abschnitte << s;
    }
    if (!d.abschnitte.isEmpty())
        d.abschnitte.last().hinweise << herkunft;
    return d;
}

// Gruppe oder Startposition des Paares in einem Tanz; leer, wenn es dort nicht steht.
QString losplatz(const std::vector<std::vector<int>> &tanz, int nr, bool reihe, const std::vector<int> &da)
{
    QString g;
    int pos = 0; // Startfolge: ohne die Ausgefallenen gezählt, wie in der Liste nach Gruppen
    for (const auto &gruppe : tanz) {
        pos += !reihe || enthalten(da, gruppe.front()) ? 1 : 0;
        if (enthalten(gruppe, nr))
            g = QString::number(pos);
    }
    return g;
}

// Nur die Solotänze: je Tanz die Startfolge als Gruppen zu einem Paar; `taenze` danach ohne die übrigen.
Auslosung nurSolotaenze(const Turnier &t, const Runde &r, std::vector<std::string> &taenze)
{
    Auslosung los;
    std::vector<std::string> namen;
    for (std::size_t ti = 0; ti < taenze.size(); ++ti)
        if (const std::vector<int> folge = solofolge(t, r, static_cast<int>(ti)); !folge.empty()) {
            los.emplace_back();
            for (int nr : folge)
                los.back().push_back({nr});
            namen.push_back(taenze[ti]);
        }
    taenze = namen;
    return los;
}

Dokument auslosungPaare(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = rundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    const Auslosung *los = auslosungFuer(d, t, *r);
    if (!los)
        return d;
    d.angabenLinks << auslosungsAngaben(t, *r, regelnDesTurniers(v, t));
    d.angabenZusatz = wrTlBsZeile(v, t);
    std::vector<std::string> taenze = effektiveTaenze(t, *r);
    bool reihe = istReihenfolge(*los);
    Auslosung nurSolo;
    if (hatSolotaenze(t, *r)) { // Spalten nur für die Solotänze
        if (!pruefeSolofolgen(d, t, *r))
            return d;
        nurSolo = nurSolotaenze(t, *r, taenze);
        los = &nurSolo;
        reihe = true;
    }
    Abschnitt s;
    s.spalten = {{tx("Nr."), 0.7, true}, {tx("Paar"), 5}, {tx("Verein"), 3.5}};
    for (const auto &tanz : taenze)
        s.spalten.append({tanzKuerzel(tanz), 0.6, false, true});
    const std::vector<int> da = antretendePaare(*r);
    for (int nr : sortiert(da)) {
        const Starter *st = starterMitNummer(v, t, nr);
        Zeile z;
        z.zellen << QString::number(nr) << (st ? paar(*st) : QString())
                 << vereinUndNation(t, st);
        for (std::size_t ti = 0; ti < los->size(); ++ti) {
            const QString g = losplatz((*los)[ti], nr, reihe, da);
            z.zellen << (ausgefallenIm(*r, nr, ti) ? tx("%1 (ausgefallen)").arg(g) : g);
        }
        s.zeilen << z;
    }
    QStringList legende;
    for (const auto &tanz : taenze)
        legende << tanzKuerzel(tanz) + QStringLiteral(" = ") + tanzName(tanz);
    s.hinweise << (!nurSolo.empty() ? tx("Je Solotanz die Startposition des Paares. ")
                   : reihe          ? tx("Je Tanz die Startposition des Paares. ")
                         : tx("Je Tanz die Gruppe, in der das Paar tanzt. "))
                      + legende.join(QStringLiteral(", "));
    s.hinweise << tx("Auslosung: ") + herkunftText(r->auslosung) + u'.';
    d.abschnitte << s;
    return d;
}

// Gemeinsame Prüfung für qualifizierte/ausgeschiedene Paare.
const Runde *kreuzrundeMitNachfolger(Dokument &d, const Turnier &t, int ri)
{
    const Runde *r = rundeFuer(d, t, ri);
    if (!r)
        return nullptr;
    if (istPlatzierungsrunde(*r)) {
        d.fehler = QSATZ("Nach der Endrunde gibt es keine weitere Runde.");
        return nullptr;
    }
    if (ri + 1 >= static_cast<int>(t.runden.size())) {
        d.fehler = QSATZ("Die nächste Runde ist noch nicht angelegt; erst dann steht fest, wer weiterkommt.");
        return nullptr;
    }
    return r;
}

// Ein Tanz (im Finale alle): wer mit wem. `p`: Turnier der Partner. Liefert, ob jemand ohne Wertung mittanzt.
bool setzePartnerzeilen(Abschnitt &s, const Veranstaltung &v, const Turnier &t, const Turnier &p, std::vector<Partnerzuteilung> l, bool finale)
{
    const auto name = [&v](const Turnier &x, int nr) {
        const Starter *s = starterMitNummer(v, x, nr);
        return QStringLiteral("%1  %2").arg(nr).arg(s ? paar(*s) : QString());
    };
    bool mehrfach = false;
    std::stable_sort(l.begin(), l.end(), [](const Partnerzuteilung &x, const Partnerzuteilung &y) { return x.gruppe < y.gruppe; });
    std::set<int> hier, dort; // beim zweiten Auftritt im selben Tanz ohne Wertung
    for (const Partnerzuteilung &x : l) {
        const bool nochmal = !hier.insert(x.startnummer).second, partnerNochmal = !dort.insert(x.partner).second;
        const int ohne = finale ? 0 : nochmal ? x.startnummer : partnerNochmal ? x.partner : 0;
        mehrfach = mehrfach || ohne > 0;
        s.zeilen.append({{QString::number(x.gruppe), name(t, x.startnummer), name(p, x.partner), ohne > 0 ? tx("Nr. %1 ohne Wertung").arg(ohne) : QString()}});
    }
    return mehrfach;
}

// Jack & Jill (TAF F.4): je Tanz, wer mit wem in welcher Gruppe tanzt.
Dokument partnerliste(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const int ri = a.rundenIndex >= 0 ? a.rundenIndex : static_cast<int>(t.runden.size()) - 1;
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    const int pi = partnerturnier(v, a.turnierIndex, regeln);
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || t.runden[static_cast<std::size_t>(ri)].partner.empty() || pi < 0) {
        d.fehler = QSATZ("Für diese Runde sind keine Partner gelost.");
        return d;
    }
    const Turnier &p = v.turniere[static_cast<std::size_t>(pi)];
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const auto &taenze = effektiveTaenze(t, r);
    const bool finale = istPlatzierungsrunde(r);
    // Alle Tänze gleich (Finale, jeder mit jedem): einmal drucken.
    const std::size_t zahl = finale ? 1 : r.partner.size();
    bool mehrfach = false;
    for (std::size_t ti = 0; ti < zahl; ++ti) {
        Abschnitt s;
        s.ueberschrift = finale || ti >= taenze.size() ? tx("Jeder mit jedem, in allen Tänzen gleich") : tanzName(taenze[ti]);
        s.zusammenhalten = true;
        s.spalten = {{finale ? tx("Durchgang") : tx("Gruppe"), 0.9, true}, {tx(t.wettbewerbsart.c_str()), 4}, {tx(p.wettbewerbsart.c_str()), 4}, {tx("Wertung"), 2.2}};
        mehrfach |= setzePartnerzeilen(s, v, t, p, r.partner[ti], finale);
        d.abschnitte << s;
    }
    if (mehrfach)
        d.abschnitte.last().hinweise << tx("Wer mehrfach tanzt, wird nur im ersten Durchgang gewertet (TAF F.4).");
    if (!finale)
        d.abschnitte.last().hinweise << tx("In der Präsentation tanzen die Partner des ersten Tanzes.");
    return d;
}

Dokument qualifiziertePaare(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = kreuzrundeMitNachfolger(d, t, a.rundenIndex);
    if (!r)
        return d;
    const int folge = rundeDerGewaehlten(t, a.rundenIndex);
    const std::vector<int> weiter = feldDerGewaehlten(t, a.rundenIndex);
    Abschnitt s;
    if (const std::string w = folgefeldWarnung(t, a.rundenIndex, regelnDesTurniers(v, t)); !w.empty())
        s.kopfzeilen << kernsatz(q(w));
    // „in die Endrunde“, aber „in das Große Finale“ (nur der deutsche Text beugt).
    const QString ziel = folge >= 0 ? rundeText(t, folge, regelnDesTurniers(v, t)) : tx("nächste Runde");
    const QString gebeugt = q(rundeMitArtikel(ziel.toStdString()));
    const bool das = gebeugt.startsWith(u"das ");
    s.ueberschrift = das ? tx("Weiter in das %1").arg(gebeugt.mid(4)) : tx("Weiter in die %1").arg(ziel);
    s.spalten = {{tx("Nr."), 0.7, true},
                 {tx("Paar"), 5},
                 {tx("Verein"), 4},
                 {istAjsRunde(*r) && !ajsMitSkating(r->ajs.regeln) ? tx("Punkte") : tx("Kreuze"), 0.9, true}};
    int freilose = 0; // MT3-5: weiter, ohne in dieser Runde getanzt zu haben
    QStringList verwarnt; // Schrittbegrenzung (docs/anforderungen-dtv.md 4.5, additiv 2026-12-26)
    for (int nr : sortiert(weiter)) {
        const Starter *st = starterMitNummer(v, t, nr);
        if (const std::string wo = schrittverwarnungVorhanden(v, t, nr); !wo.empty())
            verwarnt << tx("Nr. %1 (%2): %3").arg(nr).arg(kernsatz(QString::fromStdString(wo)), tx("Verwarnung wegen Schrittbegrenzung"));
        s.zeilen.append({{QString::number(nr), st ? paar(*st) : QString(), vereinUndLtv(t, st),
                          summenText(*r, kreuzeVon(t, *r, nr))}});
        if (std::find(r->startnummern.begin(), r->startnummern.end(), nr) == r->startnummern.end()) {
            ++freilose;
            s.zeilen.last().zellen.last() = tx("Freilos");
        }
    }
    s.hinweise << (das ? tx("%1 von %2 Paaren erreichen das %3.") : tx("%1 von %2 Paaren erreichen die %3."))
                      .arg(static_cast<int>(weiter.size()) - freilose)
                      .arg(gestartetePaare(t, *r))
                      .arg(das ? gebeugt.mid(4) : ziel);
    if (freilose > 0)
        s.hinweise << tx("Dazu %1 mit Freilos.").arg(freilose);
    const auto nummern = [](const std::vector<int> &l) {
        QStringList n;
        for (int nr : sortiert(l))
            n << QString::number(nr);
        return n.join(QStringLiteral(", "));
    };
    if (folgtKleinesFinale(t, a.rundenIndex))
        s.hinweise << tx("Im Kleinen Finale: Nr. %1. Dessen Sieger tanzt auch im Großen Finale.")
                          .arg(nummern(t.runden[static_cast<std::size_t>(a.rundenIndex) + 1].startnummern));
    else // OP-2: Kleines Finale der Übrigen (Formation), nach „Finals anlegen“
        for (int j : rundenDerUebrigen(t, a.rundenIndex))
            if (t.runden[static_cast<std::size_t>(j)].phase == "kleines-finale")
                s.hinweise << tx("Im Kleinen Finale: Nr. %1.").arg(nummern(t.runden[static_cast<std::size_t>(j)].startnummern));
    if (folgtHoffnungsrunde(t, a.rundenIndex))
        s.hinweise << tx("In der Hoffnungsrunde: Nr. %1.").arg(nummern(t.runden[static_cast<std::size_t>(a.rundenIndex) + 1].startnummern));
    if (const std::vector<int> direkt = direktQualifizierte(t, a.rundenIndex); !direkt.empty())
        s.hinweise << tx("Direkt qualifiziert: Nr. %1.").arg(nummern(direkt));
    s.hinweise << verwarnt;
    d.abschnitte << s;
    return d;
}

// R2-DTV-Z-02, R4-DTV-Z-01: bei gemeinsam getanzten Turnieren Platz und geschlagene Paare wie im Teilergebnis;
// liefert den Platz je Startnummer in der eigenen Gruppe.
std::map<int, QString> uebernimmTeilergebnisse(const Veranstaltung &v, const Turnier &t, std::map<int, Ergebnisstand> &stand)
{
    std::map<int, QString> eigen;
    if (t.kombination.mitTurnierIds.empty())
        return eigen;
    for (const Turnier &x : v.turniere)
        if (x.id == t.id || fuehrendesTurnier(v, x) == &t)
            for (const Ergebniszeile &z : endstandDesTurniers(v, x).ergebnis.zeilen) {
                stand[z.startnummer].geschlagen = z.geschlagen;
                if (!z.platz.ohnePlatz())
                    eigen[z.startnummer] = platzBereich(z.platz.von, z.platz.bis);
            }
    return eigen;
}

// Spalte „Kreuze“ (AJS: Punkte) eines ausgeschiedenen Paares.
QString kreuzeDesAusgeschiedenen(const Turnier &t, const Runde &r, const AusgeschiedenesPaar &p)
{
    if (p.ohneKreuze)
        return QStringLiteral("–");
    if (istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln))
        return dezimal(ajsPunkteText(p.kreuze));
    return r.kreuzeAusRunden.empty() ? QString::number(p.kreuze) : q(wertungskreuzeText(t, r, p.startnummer));
}

Dokument ausgeschiedenePaareDok(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = kreuzrundeMitNachfolger(d, t, a.rundenIndex);
    if (!r)
        return d;
    Abschnitt s;
    if (const std::string w = folgefeldWarnung(t, a.rundenIndex, regelnDesTurniers(v, t)); !w.empty())
        s.kopfzeilen << kernsatz(q(w));
    s.spalten = {{tx("Platz"), 1.1, true},
                 {tx("Nr."), 0.7, true},
                 {tx("Paar"), 5},
                 {tx("Verein"), 4},
                 {istAjsRunde(*r) && !ajsMitSkating(r->ajs.regeln) ? tx("Punkte") : tx("Kreuze"), r->kreuzeAusRunden.empty() ? 0.9 : 1.6, true},
                 {tx("Geschl."), 1.0, true}};
    const auto aus = ausgeschiedenePaare(t, a.rundenIndex);
    auto stand = ergebnisstand(v, t);
    const bool kombiniert = !t.kombination.mitTurnierIds.empty();
    const std::map<int, QString> eigen = uebernimmTeilergebnisse(v, t, stand);
    if (kombiniert)
        s.spalten.append({tx("Platz eigene Gruppe"), 1.4, true});
    for (const auto &p : aus) {
        const Starter *st = starterMitNummer(v, t, p.startnummer);
        const QString dq = p.disqualifiziert && p.platzVon > 0 ? u' ' + txk("Platzzelle", "D") : QString(); // R2-AG-5: WDSF-Disqualifikation am Platz
        Zeile z{{platzBereich(p.platzVon, p.platzBis) + dq, QString::number(p.startnummer), st ? paar(*st) : QString(),
                 vereinUndLtv(t, st), kreuzeDesAusgeschiedenen(t, *r, p), geschlagenText(stand, p.startnummer)}};
        if (kombiniert) {
            const auto platz = eigen.find(p.startnummer);
            z.zellen << (platz == eigen.end() ? QStringLiteral("–") : platz->second);
        }
        s.zeilen << z;
    }
    if (!aus.empty())
        s.hinweise << geschlagenHinweisText(regelnDesTurniers(v, t));
    const bool ohneKreuze = !aus.empty() && aus.front().ohneKreuze;
    s.hinweise << (aus.empty()  ? tx("In dieser Runde ist kein Paar ausgeschieden.")
                   : ohneKreuze ? tx("%1 Paare ausgeschieden. Kreuze dieser Runde liegen nicht vor; "
                                                 "angegeben ist der Platzbereich der Runde.")
                                      .arg(aus.size())
                                : tx("%1 Paare ausgeschieden; gleich viele Kreuze ergeben denselben "
                                                 "Platzbereich.")
                                      .arg(aus.size()));
    if (!r->kreuzeAusRunden.empty())
        s.hinweise << tx("In Klammern stehen die Kreuze der einzelnen Runden; für Weiterkommen und Platz zählt die Summe.");
    d.abschnitte << s;
    return d;
}

// Kreuze einer Auswahlrunde, wie sie in allen Tabellen der Runde stehen.
struct Kreuzbild {
    const Veranstaltung &v;
    const Turnier &t;
    const Runde &r;
    bool nurSummen;
    std::vector<std::vector<std::vector<int>>> kreuze; // Ausfälle angewandt
    std::vector<std::string> taenze;                   // leer, wenn nur Summen erfasst sind
    int wr = 0;
    QStringList kennung, namen;
    std::vector<std::size_t> ordnung; // Stellen nach Startnummer

    bool kreuz(std::size_t tanz, std::size_t i, int k) const
    {
        const auto &w = kreuze[tanz];
        return i < w.size() && k < static_cast<int>(w[i].size()) && w[i][static_cast<std::size_t>(k)];
    }
    QString paarname(std::size_t i) const
    {
        const Starter *st = starterMitNummer(v, t, r.startnummern[i]);
        return st ? paar(*st) : QString();
    }
};

Kreuzbild kreuzbild(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const bool nurSummen = r.eingabeart == Eingabeart::Kreuzsumme;
    Kreuzbild b{v, t, r, nurSummen, effektiveKreuze(r), nurSummen ? std::vector<std::string>{} : effektiveTaenze(t, r)};
    b.wr = static_cast<int>(r.wertungen[0].empty() ? 0 : r.wertungen[0][0].size());
    b.kennung = kennungen(v, t, r, b.wr, &b.namen);
    b.ordnung.resize(r.startnummern.size());
    std::iota(b.ordnung.begin(), b.ordnung.end(), std::size_t{0});
    std::sort(b.ordnung.begin(), b.ordnung.end(),
              [&](std::size_t x, std::size_t y) { return r.startnummern[x] < r.startnummern[y]; });
    return b;
}

// Paar × Wertungsrichter (Kreuze über alle Tänze).
Abschnitt kreuzeJeRichter(const Kreuzbild &b)
{
    Abschnitt u;
    u.spalten = {{tx("Nr."), 0.7, true}, {tx("Paar"), 5}};
    for (const auto &k : b.kennung)
        u.spalten.append({k, 0.6, false, true});
    u.spalten.append({tx("Summe"), 0.9, true});
    for (std::size_t i : b.ordnung) {
        Zeile z;
        z.zellen << QString::number(b.r.startnummern[i]) << b.paarname(i);
        for (int k = 0; k < b.wr; ++k) {
            int x = 0;
            for (std::size_t ti = 0; ti < b.kreuze.size(); ++ti)
                x += b.kreuz(ti, i, k);
            z.zellen << QString::number(x);
        }
        z.zellen << summenText(b.r, kreuzeVon(b.t, b.r, b.r.startnummern[i]));
        u.zeilen << z;
    }
    return u;
}

// Hinweise unter der Übersicht der Kreuze je Tanz.
QStringList kreuzhinweise(const Kreuzbild &b)
{
    QStringList l, h;
    for (int k = 0; k < b.wr; ++k)
        l << (b.namen[k].isEmpty() ? b.kennung[k] : b.kennung[k] + u' ' + b.namen[k]);
    h << tx("Wertungsrichter: ") + l.join(QStringLiteral(", "));
    if (b.r.zuQualifizieren > 0)
        h << tx("Kreuzvorgabe: %1 Kreuze je Wertungsrichter und Tanz.").arg(b.r.zuQualifizieren);
    if (!b.r.kreuzeAusRunden.empty())
        h << tx("In Klammern stehen die Kreuze der einzelnen Runden; für Weiterkommen und Platz zählt die Summe.");
    if (b.nurSummen)
        h << tx("Eingabe als Kreuzsumme je Paar; Einzelkreuze liegen nicht vor.");
    if (!b.r.ausfaelle.empty())
        h << (verbandDesTurniers(b.t) != Verband::DTV ? tx("Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz.")
                                                      : tx("Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz (TSO F I 6.7.4)."));
    return h;
}

// Übersicht Paar × Tanz mit Summe, meiste Kreuze zuerst.
Abschnitt kreuzeJeTanz(const Kreuzbild &b, int ri)
{
    const Runde &r = b.r;
    const bool weiterBekannt = ri + 1 < static_cast<int>(b.t.runden.size());
    const std::vector<int> naechste = weiterBekannt ? feldDerGewaehlten(b.t, ri) : std::vector<int>{};
    const bool summiert = !r.kreuzeAusRunden.empty();
    const std::vector<int> rang = wertungskreuze(b.t, r);
    Abschnitt g;
    g.ueberschrift = tx("Kreuze je Tanz");
    g.neueSeite = !b.nurSummen;
    g.spalten = {{tx("Nr."), 0.7, true}, {tx("Paar"), 5}};
    for (const auto &tanz : b.taenze)
        g.spalten.append({tanzKuerzel(tanz), 0.6, true});
    g.spalten.append({tx("Summe"), summiert ? 1.6 : 0.9, true});
    if (weiterBekannt)
        g.spalten.append({tx("weiter"), 0.9, false, true});
    std::vector<std::pair<int, std::size_t>> nachSumme;
    for (std::size_t i : b.ordnung)
        nachSumme.push_back({summiert && i < rang.size() ? rang[i] : kreuzeVon(b.t, r, r.startnummern[i]), i});
    std::stable_sort(nachSumme.begin(), nachSumme.end(),
                     [](const auto &x, const auto &y) { return x.first > y.first; });
    for (const auto &[summe, i] : nachSumme) {
        const int nr = r.startnummern[i];
        Zeile z;
        z.zellen << QString::number(nr) << b.paarname(i);
        for (std::size_t ti = 0; ti < b.taenze.size() && ti < b.kreuze.size(); ++ti) {
            const auto &tanz = b.kreuze[ti];
            z.zellen << QString::number(i < tanz.size() ? std::count_if(tanz[i].begin(), tanz[i].end(), [](int x) { return x != 0; }) : 0);
        }
        z.zellen << (summiert ? q(wertungskreuzeText(b.t, r, nr)) : QString::number(summe));
        if (weiterBekannt) {
            const bool weiter = std::find(naechste.begin(), naechste.end(), nr) != naechste.end();
            z.zellen << (weiter ? QStringLiteral("✓") : QString());
            z.hervorheben = weiter;
        }
        g.zeilen << z;
    }
    g.hinweise = kreuzhinweise(b);
    return g;
}

// Ein Tanz: Paar × Wertungsrichter, unten die Kreuze je Wertungsrichter.
Abschnitt kreuzeDesTanzes(const Kreuzbild &b, std::size_t ti)
{
    Abschnitt s;
    s.ueberschrift = tanzName(b.taenze[ti]);
    s.zusammenhalten = true;
    s.spalten = {{tx("Nr."), 1.0, true}};
    for (const auto &k : b.kennung)
        s.spalten.append({k, 0.6, false, true});
    s.spalten.append({tx("Summe"), 1.0, true});
    s.hoechstBreiteMm = 22 + 9.0 * b.wr;
    std::vector<int> jeWr(static_cast<std::size_t>(b.wr), 0);
    for (std::size_t i : b.ordnung) {
        Zeile z;
        z.zellen << QString::number(b.r.startnummern[i]);
        int summe = 0;
        for (int k = 0; k < b.wr; ++k) {
            const bool x = b.kreuz(ti, i, k);
            z.zellen << (x ? QStringLiteral("x") : QString());
            summe += x;
            jeWr[static_cast<std::size_t>(k)] += x;
        }
        z.zellen << QString::number(summe);
        s.zeilen << z;
    }
    Zeile fuss;
    fuss.hervorheben = true;
    fuss.zellen << QStringLiteral("Σ");
    for (int x : jeWr)
        fuss.zellen << QString::number(x);
    fuss.zellen << QString::number(std::accumulate(jeWr.begin(), jeWr.end(), 0));
    s.zeilen << fuss;
    return s;
}

Dokument wertungenDerRunde(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const Runde *r = rundeFuer(d, t, a.rundenIndex);
    if (!r)
        return d;
    if (istAjsPunkterunde(*r)) // keine Kreuze oder Plätze: Punkte je Tanz und Komponente
        return ajsErgebnis(v, a);
    if (istAjsRunde(*r)) {
        d.fehler = QSATZ("Die Runde wird absolut gewertet (AJS); dafür gibt es die Einzelwertungen AJS.");
        return d;
    }
    if (istPlatzierungsrunde(*r)) {
        const Endrunde e = pruefeEndrunde_(v, t, r);
        if (!e.fehler.isEmpty()) {
            d.fehler = e.fehler;
            return d;
        }
        wertungstabelleInhalt(d, v, t, e);
        return d;
    }
    if (!kreuzeLiegenVor(*r)) {
        d.fehler = QSATZ("Für die Runde sind noch keine Wertungen erfasst.");
        return d;
    }
    const Kreuzbild b = kreuzbild(v, t, *r);
    if (!b.nurSummen)
        d.abschnitte << kreuzeJeRichter(b);
    d.abschnitte << kreuzeJeTanz(b, a.rundenIndex);
    for (std::size_t ti = 0; ti < b.kreuze.size() && ti < b.taenze.size(); ++ti)
        d.abschnitte << kreuzeDesTanzes(b, ti);
    return d;
}

Dokument nationenVereine(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d = kopf(v, a.turnierIndex, a.liste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    std::vector<int> nummern;
    if (a.rundenIndex >= 0) {
        const Runde *r = rundeFuer(d, t, a.rundenIndex);
        if (!r)
            return d;
        nummern = r->startnummern;
        std::erase_if(nummern, [&](int nr) { return nieGestartet(t, nr); });
    } else {
        for (const auto &m : t.meldungen)
            if (nimmtTeil(v, t, m))
                nummern.push_back(m.startnummer);
        if (nummern.empty()) {
            d.fehler = mitBezeichnung(QSATZ("Im Turnier startet kein Paar."));
            return d;
        }
    }
    std::map<QString, int> nationen;
    std::map<std::pair<QString, QString>, int> vereine;
    for (int nr : nummern) {
        const Starter *st = starterMitNummer(v, t, nr);
        const QString nation = st && !st->verein.nation.empty() ? q(st->verein.nation) : QStringLiteral("–");
        ++nationen[nation];
        ++vereine[{st ? q(st->verein.name) : QStringLiteral("–"), st ? q(st->verein.ltv) : QString()}];
    }
    auto absteigend = [](auto &liste) {
        std::stable_sort(liste.begin(), liste.end(), [](const auto &x, const auto &y) { return x.second > y.second; });
    };
    std::vector<std::pair<QString, int>> n(nationen.begin(), nationen.end());
    absteigend(n);
    Abschnitt sn;
    sn.ueberschrift = tx("Nationen");
    sn.spalten = {{tx("Nation"), 3}, {tx("Paare"), 1, true}};
    sn.hoechstBreiteMm = 80;
    for (const auto &[name, anzahl] : n)
        sn.zeilen.append({{name, QString::number(anzahl)}});
    sn.hinweise << tx("%1 Paare aus %2 Nationen.").arg(nummern.size()).arg(n.size());
    d.abschnitte << sn;
    std::vector<std::pair<std::pair<QString, QString>, int>> ve(vereine.begin(), vereine.end());
    absteigend(ve);
    Abschnitt sv;
    sv.ueberschrift = tx("Vereine");
    sv.spalten = {{tx("Verein"), 6}, {tx("LTV"), 1}, {tx("Paare"), 1, true}};
    sv.hoechstBreiteMm = 130;
    for (const auto &[name, anzahl] : ve)
        sv.zeilen.append({{name.first, name.second, QString::number(anzahl)}});
    sv.hinweise << tx("%1 Vereine.").arg(ve.size());
    d.abschnitte << sv;
    return d;
}

Dokument korrigierteStartliste(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::KorrigierteStartliste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &eigenes = v.turniere[static_cast<std::size_t>(ti)];
    const Turnier *fuehrend = fuehrendesTurnier(v, eigenes); // gemeinsam getanzt: Meldungen und Runden stehen dort
    const Turnier &t = fuehrend ? *fuehrend : eigenes;
    std::vector<const Meldung *> meldungen = meldungenDesTurniers(v, eigenes);
    std::stable_sort(meldungen.begin(), meldungen.end(),
                     [](const Meldung *x, const Meldung *y) { return x->startnummer < y->startnummer; });
    Abschnitt da;
    da.ueberschrift = tx("Startende Paare");
    da.spalten = {{tx("Nr."), 0.7, true},
                  {tx("Paar"), 5},
                  {tx("Verein"), 4},
                  {landTitel(t), 0.9}};
    Abschnitt fehlt;
    fehlt.ueberschrift = tx("Nicht startend");
    fehlt.spalten = {{tx("Nr."), 0.7, true},
                     {tx("Paar"), 5},
                     {tx("Verein"), 3.2},
                     {tx("Vermerk"), 1.7}};
    for (const Meldung *m : meldungen) {
        const Starter *s = findeStarter(v, m->starterId);
        const QString p = s ? paar(*s) : QString();
        const QString verein = s ? q(s->verein.name) : QString();
        // Noch im Partnerturnier (ältere Datei) und nicht übernommen: tanzt nicht mit, sobald dort Runden stehen.
        if (nimmtTeil(v, t, *m) && !(fuehrend && m->ursprungTurnierId == 0 && !t.runden.empty())) {
            da.zeilen.append({{QString::number(m->startnummer), p, verein, land(t, s)}});
            continue;
        }
        QString vermerk = m->status == Meldestatus::Abgemeldet                  ? tx("abgemeldet")
                          : m->anwesenheit == Anwesenheit::FehltEntschuldigt   ? tx("entschuldigt")
                          : m->anwesenheit == Anwesenheit::FehltUnentschuldigt ? tx("fehlt unentschuldigt")
                                                                               : tx("startet nicht");
        fehlt.zeilen.append({{QString::number(m->startnummer), p, vereinUndNation(t, s), vermerk}}); // R4-WC-2
    }
    if (da.zeilen.isEmpty()) {
        d.fehler = mitBezeichnung(QSATZ("Im Turnier startet kein Paar."));
        return d;
    }
    da.hinweise << tx("%1 von %2 gemeldeten Paaren starten.").arg(da.zeilen.size()).arg(meldungen.size());
    d.abschnitte << da;
    if (!fehlt.zeilen.isEmpty())
        d.abschnitte << fehlt;
    return d;
}

} // namespace

// --- Katalog ----------------------------------------------------------------

const QList<Listeneintrag> &listenkatalog()
{
    static const QList<Listeneintrag> k = {
        {Liste::Startliste, QStringLiteral("startliste"), QStringLiteral("Startliste"), Ebene::Turnier, false},
        {Liste::KorrigierteStartliste, QStringLiteral("startliste-korrigiert"), QStringLiteral("Korrigierte Startliste"),
         Ebene::Turnier, false},
        {Liste::Ergebnisliste, QStringLiteral("ergebnisliste"), QStringLiteral("Ergebnisliste"), Ebene::Turnier, false},
        {Liste::Wertungstabelle, QStringLiteral("wertungstabelle"), QStringLiteral("Wertungstabelle Endrunde"),
         Ebene::Turnier, false},
        {Liste::Wertungsrichterzettel, QStringLiteral("wr-zettel"), QStringLiteral("Wertungsrichterzettel"),
         Ebene::Runde, false},
        {Liste::AuslosungGruppen, QStringLiteral("auslosung-gruppen"), QStringLiteral("Rundenauslosung nach Gruppen"),
         Ebene::Runde, false},
        {Liste::AuslosungPaare, QStringLiteral("auslosung-paare"), QStringLiteral("Rundenauslosung nach Paaren"),
         Ebene::Runde, false},
        {Liste::QualifiziertePaare, QStringLiteral("qualifizierte"), QStringLiteral("Qualifizierte Paare"), Ebene::Runde,
         false},
        {Liste::AusgeschiedenePaare, QStringLiteral("ausgeschiedene"), QStringLiteral("Ausgeschiedene Paare"),
         Ebene::Runde, false},
        {Liste::Wertungen, QStringLiteral("wertungen"), QStringLiteral("Wertungen der Runde"), Ebene::Runde, false},
        {Liste::NationenVereine, QStringLiteral("nationen-vereine"), QStringLiteral("Nationen und Vereine"),
         Ebene::Runde, false},
        {Liste::Wertungsrichterliste, QStringLiteral("wertungsrichter"), QStringLiteral("Wertungsrichter"),
         Ebene::Veranstaltung, false},
        {Liste::WertungsrichterPanels, QStringLiteral("panels"), QStringLiteral("Wertungspanels"),
         Ebene::Veranstaltung, false},
        {Liste::Offizielle, QStringLiteral("offizielle"), QStringLiteral("Turnierleitung und Offizielle"),
         Ebene::Veranstaltung, false},
        {Liste::WertungsrichterEinsatzplan, QStringLiteral("wr-einsatzplan"),
         QStringLiteral("Wertungsrichter-Einsatzplan"), Ebene::Veranstaltung, true},
        {Liste::EinsatzplanTurnierleitung, QStringLiteral("einsatzplan-turnierleitung"),
         QStringLiteral("Einsatzplan Turnierleitung"), Ebene::Veranstaltung, true},
        {Liste::GesamteStartliste, QStringLiteral("gesamte-startliste"), QStringLiteral("Gesamte Startliste"),
         Ebene::Veranstaltung, false},
        {Liste::Programm, QStringLiteral("programm"), QStringLiteral("Programm"), Ebene::Veranstaltung, false},
        {Liste::Zeitplan, QStringLiteral("zeitplan"), QStringLiteral("Zeitplan"), Ebene::Veranstaltung, false},
        {Liste::BlankoEndrundentabelle, QStringLiteral("blanko-endrundentabelle"),
         QStringLiteral("Blanko-Endrundentabelle"), Ebene::Veranstaltung, true},
        {Liste::Turnierbericht, QStringLiteral("turnierbericht"), QStringLiteral("Turnierbericht"), Ebene::Turnier,
         false},
        {Liste::StartlisteMitErgebnis, QStringLiteral("startliste-ergebnis"), QStringLiteral("Startliste mit Ergebnis"),
         Ebene::Turnier, false},
        {Liste::WertungstabelleGesamt, QStringLiteral("wertungstabelle-gesamt"),
         QStringLiteral("Wertungstabelle gesamt"), Ebene::Turnier, false},
        {Liste::Qualifikationsuebersicht, QStringLiteral("qualifikation"), QStringLiteral("Qualifikationsübersicht"),
         Ebene::Turnier, false},
        {Liste::Deckblatt, QStringLiteral("deckblatt"), QStringLiteral("Deckblatt"), Ebene::Turnier, false},
        {Liste::Urkunden, QStringLiteral("urkunden"), QStringLiteral("Urkunden"), Ebene::Turnier, false},
        {Liste::Startnummern, QStringLiteral("startnummern"), QStringLiteral("Startnummern"), Ebene::Turnier, true},
        {Liste::StichrundenZettel, QStringLiteral("stichrunde-zettel"), QStringLiteral("Wertungsrichterzettel Stichrunde"),
         Ebene::Turnier, false},
        {Liste::Stichrundenwertung, QStringLiteral("stichrunde-wertung"), QStringLiteral("Wertung der Stichrunde"),
         Ebene::Turnier, false},
        {Liste::AjsZettel, QStringLiteral("ajs-zettel"), QStringLiteral("Wertungsrichterzettel AJS"), Ebene::Turnier, true},
        {Liste::AjsErgebnis, QStringLiteral("ajs-ergebnis"), QStringLiteral("Ergebnisliste AJS"), Ebene::Turnier, true},
        {Liste::AjsEinzelwertungen, QStringLiteral("ajs-einzelwertungen"), QStringLiteral("Einzelwertungen AJS"),
         Ebene::Turnier, true},
        {Liste::AjsAbweichungen, QStringLiteral("ajs-abweichungen"), QStringLiteral("Wertungsabweichungen AJS (vertraulich)"),
         Ebene::Turnier, true},
        {Liste::Platzabweichungen, QStringLiteral("platzabweichungen"), QStringLiteral("Wertungsabweichungen Endrunde (vertraulich)"),
         Ebene::Turnier, true},
        {Liste::CheckinCodes, QStringLiteral("checkin-codes"), QStringLiteral("Check-in-Liste mit Codes"),
         Ebene::Veranstaltung, false},
        {Liste::Siegerehrungsliste, QStringLiteral("siegerehrung"), QStringLiteral("Siegerehrungsliste"),
         Ebene::Turnier, false},
        {Liste::Vorstellungsliste, QStringLiteral("vorstellung"), QStringLiteral("Vorstellungsliste"), Ebene::Runde,
         false},
        {Liste::Medaillenspiegel, QStringLiteral("medaillenspiegel"), QStringLiteral("Medaillenspiegel"),
         Ebene::Veranstaltung, false},
        {Liste::StartgeldAbrechnung, QStringLiteral("startgeld-abrechnung"), QStringLiteral("Startgeld-Abrechnung"),
         Ebene::Veranstaltung, true},
        {Liste::IndividuelleWertungen, QStringLiteral("individuelle-wertungen"), QStringLiteral("Individuelle Wertungen"),
         Ebene::Turnier, false},
        {Liste::VorlaeufigeWertungstabelle, QStringLiteral("wertungstabelle-vorlaeufig"),
         QStringLiteral("Vorläufige Wertungstabelle"), Ebene::Turnier, false},
        {Liste::WertungstabelleSkating, QStringLiteral("wertungstabelle-skating"),
         QStringLiteral("Wertungstabelle Skating"), Ebene::Turnier, false},
        {Liste::ErgebnisNachLtv, QStringLiteral("ergebnis-ltv"), QStringLiteral("Ergebnis nach LTV"), Ebene::Turnier, false},
        {Liste::Startbuchpunkte, QStringLiteral("startbuchpunkte"), QStringLiteral("Punkte und Aufstieg"), Ebene::Turnier, false},
        {Liste::AusgefuellteZettel, QStringLiteral("wr-zettel-ausgefuellt"),
         QStringLiteral("Ausgefüllte Wertungsrichterzettel"), Ebene::Runde, false},
        {Liste::WdsfTurnierbericht, QStringLiteral("wdsf-turnierbericht"), QStringLiteral("WDSF-Turnierbericht"),
         Ebene::Turnier, false},
        {Liste::OffizielleDesTurniers, QStringLiteral("offizielle-turnier"), QStringLiteral("Offizielle des Turniers"),
         Ebene::Turnier, false},
        {Liste::WdsfPruefsummen, QStringLiteral("wdsf-pruefsummen"), QStringLiteral("WDSF-Prüfsummen"), Ebene::Turnier, false},
        {Liste::ErrechneteKombinationen, QStringLiteral("errechnete-kombination"), QStringLiteral("Errechnete Kombination"),
         Ebene::Veranstaltung, false},
        {Liste::DigiAbgleich, QStringLiteral("digi-abgleich"), QStringLiteral("Abgleich der digitalen Wertung"), Ebene::Turnier, true},
        {Liste::Partnerliste, QStringLiteral("partnerliste"), QStringLiteral("Zugeloste Partner"), Ebene::Runde, false},
    };
    return k;
}

const Listeneintrag &eintrag(Liste liste)
{
    for (const auto &e : listenkatalog())
        if (e.liste == liste)
            return e;
    return listenkatalog().front();
}

QList<Liste> listenDerEbene(Ebene ebene)
{
    QList<Liste> l;
    for (const auto &e : listenkatalog())
        if (e.ebene == ebene)
            l << e.liste;
    return l;
}

QString listenName(Liste liste) { return eintrag(liste).name; }

QString turnierBezeichnung(const Turnier &t)
{
    if (!t.titel.empty())
        return q(t.titel);
    QStringList teile;
    for (const auto &s : {artzusatz(t), t.startgruppe, t.startklasse, artImNamen(t)})
        if (!s.empty())
            teile << q(s);
    return teile.join(u' '); // die Turnierform steht im Kopf unter „Form“
}

namespace {
QString nameFuer(Rundenart art, int zwischenNr)
{
    switch (art) {
    case Rundenart::Vorrunde: return QStringLiteral("Vorrunde");
    case Rundenart::Zwischenrunde: return QStringLiteral("%1. Zwischenrunde").arg(zwischenNr);
    case Rundenart::Endrunde: break;
    }
    return QStringLiteral("Endrunde");
}
} // namespace

std::vector<Rundeneintrag> rundenEintraege(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<Rundeneintrag> l;
    int zwischen = 0;
    // Name nach der Lage im Turnier: die erste Kreuzrunde ist die Vorrunde,
    // jede weitere eine Zwischenrunde – auch wenn eine Quelle (Import) mehrere
    // Runden als „Vorrunde“ führt.
    // Hoffnungsrunden (Redance) heißen so und zählen nicht als Zwischenrunde.
    for (std::size_t i = 0; i < t.runden.size(); ++i) {
        const Runde &r = t.runden[i];
        const int ri = static_cast<int>(i);
        if (istAuswahlrunde(r) && i > 0 && !istHoffnungsrunde(t, ri))
            ++zwischen;
        l.push_back({ri, QString::fromStdString(rundenName(t, ri)), false, static_cast<int>(r.startnummern.size())});
    }
    if (platzierungErreicht(t))
        return l;
    int paare = 0;
    if (!t.runden.empty()) {
        paare = static_cast<int>(t.runden.front().startnummern.size());
    } else {
        for (const auto &m : t.meldungen)
            paare += startet(m) ? 1 : 0;
    }
    // Sternchen (DM/RLT): Plan nach allen Paaren im Turnier (F I 4.2.4, 6.5.4.6).
    const auto plan = sternchenWirksam(t, regeln) || hatEigenenRundenplan(t, regeln) ? rundenplanDesTurniers(t, false, regeln)
                                                  : schlageRundenfolgeVor(paare, true, regeln, t.turnierart);
    // Eine Hoffnungsrunde ist eingeschoben und steht nicht im Plan.
    const auto getanzt = static_cast<std::size_t>(std::count_if(t.runden.begin(), t.runden.end(), [](const Runde &r) { return r.direktWeiter.empty(); }));
    std::vector<GeplanteRunde> rest(plan.begin() + static_cast<std::ptrdiff_t>(std::min(getanzt, plan.size())), plan.end());
    passeRestplanAn(t, rest, plan.empty() ? GeplanteRunde{Rundenart::Endrunde, regeln.regeln.runden.endrundePaare} : plan.back(), regeln);
    for (const GeplanteRunde &g : rest) {
        if (g.art == Rundenart::Zwischenrunde)
            ++zwischen;
        l.push_back({l.empty() ? 0 : l.back().index + 1, g.name.empty() ? nameFuer(g.art, zwischen) : QString::fromStdString(g.name), true, g.paare});
    }
    return l;
}

QString rundenBezeichnung(const Turnier &t, int index, const Regelwerk &regeln)
{
    for (const auto &e : rundenEintraege(t, regeln))
        if (e.index == index)
            return e.name;
    return {};
}

// --- Erzeugen ---------------------------------------------------------------

Dokument startliste(const Veranstaltung &v, int turnierIndex, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    Dokument d = kopf(v, turnierIndex, Liste::Startliste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    const Turnier *fuehrend = fuehrendesTurnier(v, t);
    std::vector<const Meldung *> meldungen = meldungenDesTurniers(v, t);
    std::stable_sort(meldungen.begin(), meldungen.end(),
                     [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    if (meldungen.empty()) {
        d.fehler = mitBezeichnung(QSATZ("Zum Turnier ist noch kein Paar gemeldet."));
        return d;
    }
    d.angabenLinks = ortAngaben(v, &t);
    d.angabenLinks << QPair<QString, QString>{tx("Veranstalter"), q(v.veranstalter.name)}
                   << QPair<QString, QString>{tx("Ausrichter"), q(v.ausrichter.name)};
    d.angabenRechts = turnierAngaben(&t);
    d.angabenZusatz = wrTlBsZeile(v, fuehrend ? *fuehrend : t);
    Abschnitt a;
    a.spalten = {{tx("Nr."), 0.7, true},
                 {tx("Paar"), 5},
                 {tx("Club"), 4},
                 {landTitel(t), 0.9}};
    int entschuldigt = 0;
    int abgemeldet = 0;
    for (const Meldung *m : meldungen) {
        const Starter *s = findeStarter(v, m->starterId);
        QString p = s ? paar(*s) : QString();
        if (m->status == Meldestatus::Abgemeldet) {
            p += tx(" (abgemeldet)");
            ++abgemeldet;
        } else if (m->anwesenheit == Anwesenheit::FehltEntschuldigt) {
            p += tx(" (entschuldigt)");
            ++entschuldigt;
        }
        if (const QString so = sonderstartText(m->sonderstart); !so.isEmpty())
            p += QStringLiteral(" (") + so + u')'; // F I 6.6, C 16.3.4
        if (m->gesetztFuerRunde == 2 || m->gesetztFuerRunde == 3) // Sternchen (F I 4.2.4, 4.4.4; Glossar)
            p += m->gesetztFuerRunde == 2 ? QStringLiteral(" *") : QStringLiteral(" **");
        a.zeilen.append({{QString::number(m->startnummer), p, s ? q(s->verein.name) : QString(), land(t, s)}});
    }
    QStringList davon;
    if (entschuldigt)
        davon << tx("%1 entschuldigt").arg(entschuldigt);
    if (abgemeldet)
        davon << tx("%1 abgemeldet").arg(abgemeldet);
    a.hinweise << tx("%1 Paare gemeldet").arg(meldungen.size())
                      + (davon.isEmpty() ? QString() : tx(", davon ") + davon.join(QStringLiteral(", ")))
                      + u'.';
    if (std::any_of(meldungen.begin(), meldungen.end(),
                    [](const Meldung *m) { return m->gesetztFuerRunde == 2 || m->gesetztFuerRunde == 3; }))
        a.hinweise << tx("* gesetzt für die 1. Zwischenrunde, ** für die 2. Zwischenrunde (Sternchenpaare).");
    d.abschnitte << a;
    return d;
}

// Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10): Teilliste eines
// Ursprungsturniers aus dem gemeinsamen Ergebnis des führenden Turniers.
// Name eines Turniers wie im Listenkopf (Bezeichnung, englisch übersetzt).
QString druckName(const Veranstaltung &v, int turnierId)
{
    for (const Turnier &x : v.turniere)
        if (x.id == turnierId)
            return bezeichnung(turnierBezeichnung(x));
    return {};
}

Abschnitt teilergebnisAbschnitt(const Veranstaltung &v, const Turnier &fuehrend, const Teilergebnis &te)
{
    Abschnitt a;
    a.ueberschrift = tx("Teilergebnis %1").arg(druckName(v, te.turnierId));
    a.spalten = {{tx("Platz"), 0.9, true}, {tx("Gesamt"), 1.1, true}, {tx("Nr."), 0.6, true}, {tx("Paar"), 4.6},
                 {tx("Verein"), 3.6}, {tx("Geschl."), 1.0, true}};
    // R2-DTV-Z-02: geschlagene Paare je Teilliste (F I 7.1.10.x.3/4)
    std::map<int, int> geschlagen;
    for (const Turnier &x : v.turniere)
        if (x.id == te.turnierId)
            for (const Ergebniszeile &z : endstandDesTurniers(v, x).ergebnis.zeilen)
                geschlagen[z.startnummer] = z.geschlagen;
    for (const Teilzeile &z : te.zeilen) {
        const Starter *s = starterMitNummer(v, fuehrend, z.startnummer);
        a.zeilen.append({{z.turnier.ohnePlatz() ? txk("Platzzelle", "D") : platzBereich(z.turnier.von, z.turnier.bis),
                          z.gesamt.ohnePlatz() ? txk("Platzzelle", "D") : platzBereich(z.gesamt.von, z.gesamt.bis),
                          QString::number(z.startnummer), s ? paar(*s) : QString(), s ? q(s->verein.name) : QString(),
                          geschlagen.count(z.startnummer) && geschlagen[z.startnummer] >= 0 ? QString::number(geschlagen[z.startnummer]) : QStringLiteral("–")}});
    }
    a.hinweise << (te.lautGesamt ? tx("Plätze laut Gesamtergebnis (%1).")
                                 : tx("Plätze nach der Platzierung in der eigenen Startgruppe bzw. Startklasse, neu "
                                      "durchnummeriert; geteilte Plätze bleiben geteilt (%1)."))
                      .arg(q(te.fundstelle));
    return a;
}

namespace {

// Die Abschnitte der Ergebnisliste eines Turniers mit auswertbarer Endrunde.
class Ergebnisaufstellung {
public:
    Ergebnisaufstellung(const Veranstaltung &v, const Turnier &t, Endrunde e)
        : v_(v), t_(t), regeln_(regelnDesTurniers(v, t)), e_(std::move(e)), gesamt_(gesamtergebnisImTurnier(t, regeln_)),
          beschluss_(beschlussangaben(v, t)), stand_(ergebnisstand(v, t))
    {
        for (const Ergebniszeile &z : gesamt_.zeilen)
            if (z.nachStichrunde && z.status == Ergebnisstatus::Platziert && !z.platz.ohnePlatz())
                durchStichrunde_[z.startnummer] = z.platz;
    }
    Abschnitt endrunde() const;
    QList<Abschnitt> weitereFinals() const;
    Abschnitt ausgeschiedene() const;
    QList<Abschnitt> vermerke() const;
    QList<Abschnitt> teilergebnisliste() const;

private:
    QString rundenTitel(const Runde &x) const { return rundeText(t_, static_cast<int>(&x - t_.runden.data()), regeln_); }
    bool disqualifiziert(int nummer) const
    {
        const auto st = stand_.find(nummer);
        return st != stand_.end() && st->second.disqualifiziert;
    }
    QList<Spalte> spalten(const Runde &x) const;
    void setzeWertung(Zeile &z, const Endrunde &er, std::size_t i, const QString &regel) const;
    static QStringList hinweiseZumPlatz(const Runde &runde, const std::vector<Endplatz> &plaetze);
    QString paarMitVermerk(int nummer, const Starter *s) const;
    Zeile zeile(const Endrunde &er, std::size_t i, const QString &regel) const;
    std::vector<std::size_t> anzeigefolge() const;
    QStringList stichrundenhinweise(bool mitSr) const;
    QStringList hinweiseZuAusgeschiedenen(bool mitD, const QStringList &ohneKreuze) const;

    const Veranstaltung &v_;
    const Turnier &t_;
    const Regelwerk &regeln_;
    const Endrunde e_;
    const Gesamtergebnis gesamt_;
    const Beschlussangaben beschluss_;
    const std::map<int, Ergebnisstand> stand_;
    // Stichrunde um Platz 1 (kern/stichrunde.h): wo sie entschieden hat, gilt
    // der Platz des Gesamtergebnisses (wie Siegerehrungsliste, „Geschl.“ und
    // HTML); die betroffenen Zeilen stehen danach geordnet. Alle übrigen
    // Zeilen bleiben, wie die Skating-Auswertung der Endrunde sie liefert.
    std::map<int, Platzbereich> durchStichrunde_;
};

// Absolute Wertung: Punkte statt Tanzplätze, keine Skating-Regel.
QList<Spalte> Ergebnisaufstellung::spalten(const Runde &x) const
{
    const bool punkte = istAjsPunkterunde(x);
    QList<Spalte> l{{tx("Platz"), 0.9, true}, {tx("Nr."), 0.6, true}, {tx("Paar"), 4.6}, {tx("Verein"), 3.6}};
    for (const auto &tanz : effektiveTaenze(t_, x))
        l.append({tanzKuerzel(tanz), punkte ? 1.0 : 0.62, false, true});
    l.append({punkte ? tx("Punkte") : tx("Summe"), 1.05, true});
    if (!punkte)
        l.append({tx("Regel"), 0.85, false, true});
    l.append({tx("Geschl."), 1.0, true});
    return l;
}

// Zellen je Tanz, Summe und Regel; bei absoluter Wertung die Punkte ohne Regel.
void Ergebnisaufstellung::setzeWertung(Zeile &z, const Endrunde &er, std::size_t i, const QString &regel) const
{
    if (istAjsPunkterunde(*er.runde)) {
        const AjsAuswertung aj = werteAjsRunde(t_, *er.runde); // Paare wie die Startnummern
        for (const AjsTanzergebnis &te : aj.paare[i].taenze)
            z.zellen << dezimal(ajsPunkteText(te.summe));
        z.zellen << dezimal(ajsPunkteText(aj.paare[i].gesamt));
        return;
    }
    const auto wert = [](double x) { return x > 0 ? zahl(x) : QString(); };
    for (const auto &tanz : er.ergebnis.tanzplaetze)
        z.zellen << wert(tanz[i]);
    z.zellen << wert(er.ergebnis.plaetze[i].summe) << regel;
}

QStringList Ergebnisaufstellung::hinweiseZumPlatz(const Runde &runde, const std::vector<Endplatz> &plaetze)
{
    if (!istAjsPunkterunde(runde))
        return regelHinweise(plaetze);
    const bool geteilt = std::any_of(plaetze.begin(), plaetze.end(), [](const Endplatz &p) { return p.geteilt; });
    return geteilt ? QStringList{tx("Geteilter Platz: gleiche Gesamtpunktzahl.")} : QStringList{};
}

// Paarname mit Vermerk zum Sonderstart (F I 6.6, C 16.3.4) und zum Aufstieg
// durch Beschluss (F I 7.2.4; nur wenn weiterhin zulässig, wie in der ESV-Datei).
QString Ergebnisaufstellung::paarMitVermerk(int nummer, const Starter *s) const
{
    QString p = s ? paar(*s) : QString();
    for (const Meldung &m : t_.meldungen)
        if (m.startnummer == nummer && m.sonderstart != Sonderstart::Keine)
            p += QStringLiteral(" (") + sonderstartText(m.sonderstart) + u')';
    if (beschlussWirksam(t_, regeln_, gesamt_, nummer, beschluss_))
        p += QStringLiteral(" (") + tx("Aufstieg durch Beschluss") + u')';
    return p;
}

Zeile Ergebnisaufstellung::zeile(const Endrunde &er, std::size_t i, const QString &regel) const
{
    const int nummer = er.runde->startnummern[i];
    const Starter *s = starterMitNummer(v_, t_, nummer);
    Zeile z;
    z.zellen << platzAusGesamt(gesamt_, nummer, er.ergebnis.plaetze, i) << QString::number(nummer) << paarMitVermerk(nummer, s)
             << vereinUndLtv(t_, s);
    setzeWertung(z, er, i, regel);
    z.zellen << geschlagenText(stand_, nummer);
    return z;
}

std::vector<std::size_t> Ergebnisaufstellung::anzeigefolge() const
{
    std::vector<std::size_t> folge = nachPlatz(t_, e_);
    const auto entschieden = [&](std::size_t i) { return durchStichrunde_.find(e_.runde->startnummern[i]); };
    std::vector<std::size_t> stellen, block;
    for (std::size_t k = 0; k < folge.size(); ++k)
        if (entschieden(folge[k]) != durchStichrunde_.end()) {
            stellen.push_back(k);
            block.push_back(folge[k]);
        }
    std::stable_sort(block.begin(), block.end(), [&](std::size_t x, std::size_t y) {
        return entschieden(x)->second.von < entschieden(y)->second.von;
    });
    for (std::size_t k = 0; k < stellen.size(); ++k)
        folge[stellen[k]] = block[k];
    return folge;
}

// `mitSr`: In der Spalte „Regel“ steht „SR“.
QStringList Ergebnisaufstellung::stichrundenhinweise(bool mitSr) const
{
    QStringList l;
    if (stichrundeUmPlatzEins(t_, regeln_).siegerDisqualifiziert)
        l << tx("Vorläufig: Der Sieger ist disqualifiziert, die beiden Nächsten tanzen noch um Platz 1.");
    for (const Stichrunde &sr : t_.stichrunden) {
        if (!aendertPlaetze(sr))
            continue;
        if (const QString x = stichrundenSatz(t_, sr, regeln_); !x.isEmpty())
            l << (mitSr ? tx("SR = Platz durch Stichrunde entschieden. ") + x : x);
        else if (sr.zweck == Stichrundenzweck::Qualifikation)
            l << tx("Die Platzierungsrunde zur Qualifikation ist noch nicht ausgewertet; die Plätze ab %1 stehen noch nicht fest.")
                     .arg(sr.platzVon);
        else if (sr.platzVon > 1)
            l << tx("Eine Stichrunde um Platz %1 ist angesetzt, aber noch nicht ausgewertet; dieser Platz steht "
                    "noch nicht fest.").arg(sr.platzVon);
        else
            l << tx("Eine Stichrunde um Platz 1 ist angesetzt, aber noch nicht ausgewertet; Platz 1 steht "
                    "noch nicht fest.");
    }
    return l;
}

Abschnitt Ergebnisaufstellung::endrunde() const
{
    const Runde &r = *e_.runde;
    Abschnitt a;
    // Mehrere Finals (Großes und Kleines): jedes unter seinem Namen.
    const bool mehrereFinals = std::count_if(t_.runden.begin(), t_.runden.end(), [](const Runde &x) { return istPlatzierungsrunde(x); }) > 1;
    a.ueberschrift = mehrereFinals ? rundenTitel(r) : rundeText(std::string("Endrunde"));
    a.spalten = spalten(r);
    std::vector<Endplatz> plaetzeFuerHinweis = e_.ergebnis.plaetze; // „geteilt“ nur, wo die Stichrunde nicht entschied
    const std::map<int, Platzbereich> imGesamt = plaetzeImGesamt(gesamt_, static_cast<int>(e_.runde - t_.runden.data()));
    bool mitD = false, mitSr = false;
    for (std::size_t i : anzeigefolge()) {
        const int nummer = r.startnummern[i];
        const bool dq = disqualifiziert(nummer); // C 19.1: ohne Platz, Status D
        mitD |= dq;
        if (const auto p = imGesamt.find(nummer); p != imGesamt.end() && !p->second.geteilt())
            plaetzeFuerHinweis[i].geteilt = false; // wer den Platz teilte, ist disqualifiziert oder in der Stichrunde unterlegen
        const auto sr = durchStichrunde_.find(nummer);
        // Entschieden; bleibt der Platz geteilt, gilt weiter „geteilt“.
        const bool stichrunde = !dq && sr != durchStichrunde_.end() && sr->second.von == sr->second.bis;
        mitSr |= stichrunde && !istAjsPunkterunde(r);
        a.zeilen << zeile(e_, i, stichrunde ? txk("Regelzelle", "SR") : regelText(plaetzeFuerHinweis[i]));
    }
    QStringList legende;
    for (const auto &tanz : effektiveTaenze(t_, r))
        legende << tanzKuerzel(tanz) + QStringLiteral(" = ") + tanzName(tanz);
    a.hinweise << legende.join(QStringLiteral(", "));
    a.hinweise << hinweiseZumPlatz(r, plaetzeFuerHinweis);
    a.hinweise << stichrundenhinweise(mitSr);
    a.hinweise << geschlagenHinweisText(regeln_);
    if (mitD)
        a.hinweise << disqualifikationsHinweis(regeln_);
    // Führendes Turnier einer Kombination: Hier stehen auch die Paare der anderen Startgruppe oder -klasse.
    QStringList partner;
    for (const Turnier *p : partnerturniere(v_, t_))
        partner << druckName(v_, p->id);
    if (!partner.isEmpty())
        a.kopfzeilen << tx("Gesamtergebnis (gemeinsam mit „%1“)").arg(partner.join(QStringLiteral(" / ")))
                            + QStringLiteral(". ") + tx("Die Plätze dieses Turniers stehen unter „%1“.").arg(tx("Teilergebnis %1").arg(druckName(v_, t_.id)));
    return a;
}

// Kleines Finale: Plätze hinter dem Großen.
QList<Abschnitt> Ergebnisaufstellung::weitereFinals() const
{
    QList<Abschnitt> l;
    for (const Runde &weitere : t_.runden) {
        if (&weitere == e_.runde || !istPlatzierungsrunde(weitere))
            continue;
        Endrunde k = pruefeEndrunde_(v_, t_, &weitere);
        if (!k.fehler.isEmpty())
            continue;
        for (Endplatz &p : k.ergebnis.plaetze)
            p.platz += plaetzeVorDerEndrunde(t_, weitere);
        Abschnitt b;
        b.ueberschrift = rundenTitel(weitere);
        b.spalten = spalten(weitere);
        bool mitD = false;
        for (std::size_t i : nachPlatz(t_, k)) {
            mitD |= disqualifiziert(weitere.startnummern[i]);
            b.zeilen << zeile(k, i, regelText(k.ergebnis.plaetze[i]));
        }
        b.hinweise << hinweiseZumPlatz(weitere, k.ergebnis.plaetze);
        if (mitD)
            b.hinweise << disqualifikationsHinweis(regeln_);
        l << b;
    }
    return l;
}

// `ohneKreuze`: Runden, deren Kreuze nicht vorliegen.
QStringList Ergebnisaufstellung::hinweiseZuAusgeschiedenen(bool mitD, const QStringList &ohneKreuze) const
{
    const auto auswahl = [&](bool absolut) {
        return std::any_of(t_.runden.begin(), t_.runden.end(), [absolut](const Runde &x) { return istAuswahlrunde(x) && istAjsPunkterunde(x) == absolut; });
    };
    QStringList l;
    if (auswahl(false))
        l << tx("Ausgeschiedene Paare nach Kreuzen; gleich viele Kreuze ergeben denselben "
                "Platzbereich.");
    if (auswahl(true))
        l << tx("Absolut gewertete Runden (AJS): ausgeschiedene Paare nach Punkten; gleiche Punktzahl ergibt "
                "denselben Platzbereich.");
    if (mitD)
        l << disqualifikationsHinweis(regeln_);
    if (!ohneKreuze.isEmpty())
        l << tx("Kreuze dieser Runde liegen nicht vor (%1): angegeben ist der Platzbereich "
                "aller in der Runde ausgeschiedenen Paare.")
                 .arg(ohneKreuze.join(QStringLiteral(", ")));
    return l;
}

// Ausgeschiedene Paare der Vor- und Zwischenrunden, bester Platz zuerst.
Abschnitt Ergebnisaufstellung::ausgeschiedene() const
{
    Abschnitt aus;
    aus.ueberschrift = tx("Vor- und Zwischenrunden");
    aus.spalten = {{tx("Platz"), 1.1, true},
                   {tx("Nr."), 0.6, true},
                   {tx("Paar"), 4.6},
                   {tx("Verein"), 3.6},
                   {tx("Runde"), 2.2},
                   {tx("Geschl."), 1.0, true}};
    QStringList ohneKreuze;
    bool mitD = false;
    for (int ri = static_cast<int>(t_.runden.size()) - 2; ri >= 0; --ri)
        for (const auto &p : ausgeschiedenePaare(t_, ri)) {
            const QString runde = rundeText(t_, ri, regeln_);
            if (p.ohneKreuze && !ohneKreuze.contains(runde))
                ohneKreuze << runde;
            const Starter *s = starterMitNummer(v_, t_, p.startnummer);
            const bool dq = p.platzVon > 0 && disqualifiziert(p.startnummer); // ohne Platz steht dort „disq.“
            mitD |= dq;
            aus.zeilen.append({{platzBereich(p.platzVon, p.platzBis) + (dq ? u' ' + txk("Platzzelle", "D") : QString()), QString::number(p.startnummer),
                                paarMitVermerk(p.startnummer, s), vereinUndLtv(t_, s),
                                runde, geschlagenText(stand_, p.startnummer)}});
        }
    if (!aus.zeilen.isEmpty())
        aus.hinweise = hinweiseZuAusgeschiedenen(mitD, ohneKreuze);
    return aus;
}

// F I 10.2.2/10.2.3, TSO G I 8.3.1: Vermerke wegen Schritt- und Trickbegrenzung gehören zum Ergebnis.
QList<Abschnitt> Ergebnisaufstellung::vermerke() const
{
    QList<Abschnitt> l;
    const auto ergaenze = [&](const QString &ueberschrift, const QStringList &zeilen) {
        if (zeilen.isEmpty())
            return;
        Abschnitt verm;
        verm.ueberschrift = ueberschrift;
        verm.kopfzeilen = zeilen;
        l << verm;
    };
    ergaenze(tx("Vermerke der Kontrollkommission"), schrittvermerkZeilen(t_));
    ergaenze(tx("Vermerke der Turnierleitung (Trickbegrenzung)"), trickvermerkZeilen(t_));
    return l;
}

// Kombiniertes Turnier: Teillisten je Ursprungsturnier (nur wenn verknüpft).
QList<Abschnitt> Ergebnisaufstellung::teilergebnisliste() const
{
    QList<Abschnitt> l;
    if (!t_.kombination.gesetzt())
        return l;
    for (const Teilergebnis &te : teilergebnisse(v_, t_, gesamt_))
        l << teilergebnisAbschnitt(v_, t_, te);
    if (!l.isEmpty())
        l.first().kopfzeilen << tx("Kombiniertes Turnier: gemeinsam getanzt, Plätze getrennt je Ursprungsturnier.");
    return l;
}

// Partnerturnier eines kombinierten Turniers: nur seine Teilliste.
void setzeTeilergebnis(Dokument &d, const Veranstaltung &v, const Turnier &t, const Turnier &fuehrend)
{
    if (!letzteEndrunde(v, fuehrend).fehler.isEmpty()) {
        d.fehler = tx("Kombiniert mit „%1“: das Teilergebnis gibt es erst nach dessen Endrunde.").arg(druckName(v, fuehrend.id));
        return;
    }
    const std::vector<Teilergebnis> teil = teilergebnisse(v, fuehrend);
    if (const Teilergebnis *te = teilergebnisVon(teil, t.id)) {
        Abschnitt a = teilergebnisAbschnitt(v, fuehrend, *te);
        a.kopfzeilen << tx("Kombiniertes Turnier: gemeinsam getanzt in „%1“, Plätze getrennt je Ursprungsturnier.")
                            .arg(druckName(v, fuehrend.id));
        d.abschnitte << a;
    }
}

// TAF F.2.8.10: Klassen, keine Plätze.
void setzeSichtungsergebnis(Dokument &d, const Veranstaltung &v, const Turnier &t)
{
    if (!werteAjsRunde(t, t.runden.back()).auswertbar) {
        d.fehler = QSATZ("Die AJS-Endrunde ist noch nicht auswertbar.");
        return;
    }
    Abschnitt a;
    a.ueberschrift = tx("Ergebnis der Sichtung");
    a.spalten = {{tx("Nr."), 0.6, true}, {tx("Paar"), 4.6}, {tx("Verein"), 3.6}, {tx("Klasse"), 1.6}};
    const std::map<int, std::string> klassen = sichtungsklassen(t);
    for (const Ergebniszeile &z : nachKlassen(t, gesamtergebnisImTurnier(t, regelnDesTurniers(v, t))).zeilen) {
        const Starter *s = starterMitNummer(v, t, z.startnummer);
        const auto k = klassen.find(z.startnummer);
        a.zeilen.append({{QString::number(z.startnummer), s ? paar(*s) : QString(), s ? q(s->verein.name) : QString(), k == klassen.end() ? QString() : q(k->second)}});
    }
    d.abschnitte << a;
}

} // namespace

Dokument ergebnisliste(const Veranstaltung &v, int turnierIndex, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    Dokument d = kopf(v, turnierIndex, Liste::Ergebnisliste);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    d.angabenLinks << QPair<QString, QString>{tx("Veranstalter"), q(v.veranstalter.name)}
                   << QPair<QString, QString>{tx("Ausrichter"), q(v.ausrichter.name)};
    if (const Turnier *f = fuehrendesTurnier(v, t)) {
        setzeTeilergebnis(d, v, t, *f);
        return d;
    }
    if (istSichtung(t)) {
        setzeSichtungsergebnis(d, v, t);
        return d;
    }
    const Endrunde e = letzteEndrunde(v, t);
    if (!e.fehler.isEmpty()) {
        d.fehler = e.fehler;
        return d;
    }
    const Ergebnisaufstellung erg(v, t, e);
    d.abschnitte << erg.endrunde() << erg.weitereFinals();
    if (const Abschnitt aus = erg.ausgeschiedene(); !aus.zeilen.isEmpty())
        d.abschnitte << aus;
    d.abschnitte << erg.vermerke() << erg.teilergebnisliste();
    return d;
}

Dokument wertungstabelle(const Veranstaltung &v, int turnierIndex, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    Dokument d = kopf(v, turnierIndex, Liste::Wertungstabelle);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    if (const Runde *r = platzierungsrunde(t); r && istAjsRunde(*r)) {
        d.fehler = QSATZ("Die Endrunde wird absolut gewertet (AJS); dafür gibt es die Ergebnisliste AJS und die Einzelwertungen AJS.");
        return d;
    }
    const Endrunde e = letzteEndrunde(v, t);
    if (!e.fehler.isEmpty()) {
        d.fehler = e.fehler;
        return d;
    }
    wertungstabelleInhalt(d, v, t, e);
    return d;
}

namespace {
Dokument erzeugeInSprache(const Veranstaltung &v, const Druckauftrag &a);

// Überschrift der Rundenlisten („Wertungen der Vorrunde“);
// leer: „Liste – Runde“, auch bei sächlichen Rundennamen („Halbfinale“).
QString rundenTitel(const Veranstaltung &v, const Druckauftrag &a)
{
    QString muster;
    int ri = a.rundenIndex;
    const Turnier *t = a.turnierIndex >= 0 && a.turnierIndex < static_cast<int>(v.turniere.size())
                           ? &v.turniere[static_cast<std::size_t>(a.turnierIndex)] : nullptr;
    if (!t || ri < 0 || ri >= static_cast<int>(t->runden.size()))
        return {};
    switch (a.liste) {
    case Liste::Wertungen: muster = tx("Wertungen der %1"); break;
    case Liste::AuslosungGruppen:
    case Liste::AuslosungPaare:
        muster = t->runden[static_cast<std::size_t>(ri)].einzelvortrag ? tx("Startfolge: %1") : tx("Rundenauslosung für die %1");
        if (hatSolotaenze(*t, t->runden[static_cast<std::size_t>(ri)]))
            return tx("Startfolge der Solotänze: %1").arg(rundeText(*t, ri, regelnDesTurniers(v, *t)));
        break;
    case Liste::AusgeschiedenePaare: muster = tx("Ausgeschiedene Paare der %1"); break;
    case Liste::QualifiziertePaare:
        muster = tx("Qualifizierte Paare für die %1");
        ri = rundeDerGewaehlten(*t, ri);
        break;
    default: return {};
    }
    if (ri < 0 || rundeMitArtikel(rundenName(*t, ri)).rfind("das ", 0) == 0)
        return {};
    return muster.arg(rundeText(*t, ri, regelnDesTurniers(v, *t)));
}
} // namespace

QString sperrwarnung(const Veranstaltung &v, const Druckauftrag &a)
{
    switch (a.liste) { // bleiben bei Wertungsgericht, Turnierleitung und Verband oder nennen keine Paare
    case Liste::Wertungsrichterzettel:
    case Liste::AusgefuellteZettel:
    case Liste::AjsZettel:
    case Liste::StichrundenZettel:
    case Liste::Turnierbericht:
    case Liste::WdsfTurnierbericht:
    case Liste::WdsfPruefsummen:
    case Liste::DigiAbgleich:
    case Liste::OffizielleDesTurniers:
    case Liste::StartgeldAbrechnung:
    case Liste::CheckinCodes:
    case Liste::Wertungsrichterliste:
    case Liste::WertungsrichterPanels:
    case Liste::Offizielle:
    case Liste::WertungsrichterEinsatzplan:
    case Liste::EinsatzplanTurnierleitung:
    case Liste::Programm:
    case Liste::Zeitplan:
    case Liste::BlankoEndrundentabelle:
    case Liste::Medaillenspiegel: return {};
    default: break;
    }
    const bool alle = eintrag(a.liste).ebene == Ebene::Veranstaltung;
    std::set<int> nummern;
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        const Turnier &t = v.turniere[i];
        if (!alle && static_cast<int>(i) != a.turnierIndex)
            continue;
        const Runde *r = eintrag(a.liste).ebene == Ebene::Runde && a.rundenIndex >= 0 && a.rundenIndex < static_cast<int>(t.runden.size())
                             ? &t.runden[static_cast<std::size_t>(a.rundenIndex)] : nullptr;
        for (const Meldung *m : meldungenDesTurniers(v, t)) {
            const Starter *s = findeStarter(v, m->starterId);
            if (s && s->gesperrt && (!r || std::find(r->startnummern.begin(), r->startnummern.end(), m->startnummer) != r->startnummern.end()))
                nummern.insert(m->startnummer);
        }
    }
    if (nummern.empty())
        return {};
    QStringList l;
    for (int nr : nummern)
        l << QString::number(nr);
    return QSATZ("Diese Liste nennt gesperrte Starter (Nr. %1). Nicht aushängen oder verteilen; ohne sie zeigt der Webseiten-Export die Listen.").arg(l.join(QStringLiteral(", ")));
}

namespace {
// Listen über den Schnitt einer Runde: Passt das Feld der Folgerunde nach einer Korrektur noch?
QString feldwarnung(const Veranstaltung &v, const Druckauftrag &a)
{
    if (a.turnierIndex < 0 || a.turnierIndex >= static_cast<int>(v.turniere.size()))
        return {};
    const Turnier &t = v.turniere[static_cast<std::size_t>(a.turnierIndex)];
    const auto warnung = [&](int ri) { return q(folgefeldWarnung(t, ri, regelnDesTurniers(v, t))); };
    if (a.liste == Liste::QualifiziertePaare || a.liste == Liste::AusgeschiedenePaare)
        return warnung(a.rundenIndex);
    QString w;
    if (a.liste == Liste::Qualifikationsuebersicht)
        for (int ri = 0; w.isEmpty() && ri + 1 < static_cast<int>(t.runden.size()); ++ri)
            w = warnung(ri);
    return w;
}
} // namespace

Dokument erzeuge(const Veranstaltung &v, const Druckauftrag &a)
{
    const Sprachrahmen sprachrahmen(a.sprache);
    // Starterbezeichnung nur für Listen eines Turniers oder einer Runde; Listen
    // auf Veranstaltungsebene (auch die Check-in-Liste je Tag) bleiben bei „Paar“.
    const Bezeichnungsrahmen bezeichnungsrahmen(v, eintrag(a.liste).ebene == Ebene::Veranstaltung ? -1 : a.turnierIndex);
    Dokument d = erzeugeInSprache(v, a);
    d.sprache = a.liste == Liste::WdsfTurnierbericht || a.liste == Liste::WdsfPruefsummen ? DruckSprache::Englisch : a.sprache;
    if (d.fehler.isEmpty() && d.titel.isEmpty())
        d.titel = rundenTitel(v, a);
    if (d.fehler.isEmpty()) {
        QStringList warnungen{sperrwarnung(v, a), feldwarnung(v, a)};
        warnungen.removeAll(QString());
        d.warnung = warnungen.join(u'\n');
    }
    ergaenzeEqualityLegende(v, a.turnierIndex, a.sprache, d);
    return d;
}

namespace {
// Tag des Turniers; leer ohne gültigen Index.
std::string turniertag(const Veranstaltung &v, int i)
{
    return i >= 0 && i < static_cast<int>(v.turniere.size()) ? v.turniere[static_cast<std::size_t>(i)].datum.substr(0, 10) : std::string();
}

Dokument erzeugeInSprache(const Veranstaltung &v, const Druckauftrag &a)
{
    Dokument d;
    switch (a.liste) {
    case Liste::Startliste: d = startliste(v, a.turnierIndex, a.sprache); break;
    case Liste::KorrigierteStartliste: d = korrigierteStartliste(v, a.turnierIndex); break;
    case Liste::Ergebnisliste: d = ergebnisliste(v, a.turnierIndex, a.sprache); break;
    case Liste::Wertungstabelle: d = wertungstabelle(v, a.turnierIndex, a.sprache); break;
    case Liste::Wertungsrichterzettel: d = wrZettel(v, a); break;
    case Liste::AusgefuellteZettel: d = wrZettel(v, a, true); break;
    case Liste::IndividuelleWertungen: d = individuelleWertungen(v, a.turnierIndex); break;
    case Liste::VorlaeufigeWertungstabelle: d = vorlaeufigeWertungstabelle(v, a.turnierIndex); break;
    case Liste::WertungstabelleSkating: d = wertungstabelleSkating(v, a.turnierIndex); break;
    case Liste::ErgebnisNachLtv: d = ergebnisNachLtv(v, a.turnierIndex); break;
    case Liste::Startbuchpunkte: d = startbuchpunkte(v, a.turnierIndex); break;
    case Liste::WdsfTurnierbericht: d = wdsfTurnierbericht(v, a.turnierIndex); break;
    case Liste::OffizielleDesTurniers: d = offizielleDesTurniers(v, a.turnierIndex); break;
    case Liste::WdsfPruefsummen: d = wdsfPruefsummen(v, a.turnierIndex); break;
    case Liste::DigiAbgleich: d = digiAbgleich(v, a.turnierIndex, a.digi.get()); break;
    case Liste::AuslosungGruppen: d = auslosungGruppen(v, a); break;
    case Liste::AuslosungPaare: d = auslosungPaare(v, a); break;
    case Liste::QualifiziertePaare: d = qualifiziertePaare(v, a); break;
    case Liste::Partnerliste: d = partnerliste(v, a); break;
    case Liste::AusgeschiedenePaare: d = ausgeschiedenePaareDok(v, a); break;
    case Liste::Wertungen: d = wertungenDerRunde(v, a); break;
    case Liste::NationenVereine: d = nationenVereine(v, a); break;
    case Liste::Wertungsrichterliste:
    case Liste::WertungsrichterPanels:
    case Liste::Offizielle:
    case Liste::WertungsrichterEinsatzplan:
    case Liste::EinsatzplanTurnierleitung:
    case Liste::GesamteStartliste:
    case Liste::Programm:
    case Liste::Zeitplan:
    case Liste::BlankoEndrundentabelle:
    case Liste::Medaillenspiegel: d = erzeugeVeranstaltungsliste(v, a.liste); break;
    case Liste::ErrechneteKombinationen: d = errechneteKombinationsliste(v, 0, false, a.sprache); break;
    case Liste::Siegerehrungsliste:
        d = siegerehrungsliste(v, a.turnierIndex, a.siegerehrungAbPlatzEins, a.sprache);
        break;
    case Liste::Vorstellungsliste: d = vorstellungsliste(v, a.turnierIndex, a.rundenIndex, a.sprache); break;
    case Liste::StartgeldAbrechnung: d = startgeldabrechnungInhalt(v, true); break;
    case Liste::Turnierbericht: d = turnierbericht(v, a.turnierIndex, a.sprache); break;
    case Liste::StartlisteMitErgebnis: d = startlisteMitErgebnis(v, a.turnierIndex, a.sprache); break;
    case Liste::WertungstabelleGesamt: d = wertungstabelleGesamt(v, a.turnierIndex, a.sprache); break;
    case Liste::Qualifikationsuebersicht: d = qualifikationsuebersicht(v, a.turnierIndex, a.sprache); break;
    case Liste::Deckblatt: d = deckblatt(v, a.turnierIndex, a.sprache); break;
    case Liste::Urkunden: {
        Urkundenauftrag u;
        u.turnierIndex = a.turnierIndex;
        u.sprache = a.sprache;
        d = urkunden(v, u);
        break;
    }
    case Liste::StichrundenZettel: d = stichrundenZettel(v, a); break;
    case Liste::Stichrundenwertung: d = stichrundenwertung(v, a); break;
    case Liste::AjsZettel: d = ajsZettel(v, a); break;
    case Liste::AjsErgebnis: d = ajsErgebnis(v, a); break;
    case Liste::AjsEinzelwertungen: d = ajsEinzelwertungen(v, a); break;
    case Liste::AjsAbweichungen: d = ajsAbweichungsliste(v, a.turnierIndex); break;
    case Liste::Platzabweichungen: d = platzabweichungsliste(v, a.turnierIndex); break;
    case Liste::CheckinCodes: d = checkinListeMitCodes(v, turniertag(v, a.turnierIndex), a.sprache); break;
    case Liste::Startnummern: {
        Startnummernauftrag s;
        s.turnierIndex = a.turnierIndex;
        s.sprache = a.sprache;
        d = startnummern(v, s);
        if (a.ausrichtung == Ausrichtung::Quer)
            return d; // Ausrichtung ergibt sich aus dem Format
        break;
    }
    }
    if (!d.freieSeiten.isEmpty())
        return d; // Ausrichtung gehört zum Format der freien Blätter
    if (a.ausrichtung != Ausrichtung::Vorgabe)
        d.querformat = a.ausrichtung == Ausrichtung::Quer;
    return d;
}
} // namespace

QString nichtVerfuegbar(const Veranstaltung &v, const Druckauftrag &auftrag)
{
    return erzeuge(v, auftrag).fehler;
}

} // namespace tz
