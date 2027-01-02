#include "digieingabe.h"
#include "digibogen.h"
#include "digihilfen.h"
#include "digiregeln.h"

#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/punktzettel.h"
#include "kern/qsatz.h"
#include "kern/regelfassung.h"

#include <algorithm>
#include <set>

namespace tz::digi {

using Tabelle = std::vector<std::vector<int>>;

static std::vector<int> zahlenAusJson(const QJsonValue &v, bool *ok)
{
    std::vector<int> r;
    for (const QJsonValue &x : v.toArray()) {
        if (!x.isDouble() || x.toDouble() != static_cast<double>(x.toInt()))
            *ok = false;
        r.push_back(x.toInt());
    }
    return r;
}

static DigiAntwort mitMeldungen(DigiAntwort a, const QJsonArray &meldungen, const char *feld = "meldungen")
{
    a.inhalt[QLatin1String(feld)] = meldungen;
    return a;
}

static DigiAntwort schonAbgesendet()
{
    return fehlerAntwort(409, "abgesendet", QSATZ("Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner."));
}

static DigiAntwort istBestaetigt()
{
    return fehlerAntwort(409, "tanz_bestaetigt", QSATZ("Bestätigte Wertungen sind fest. Änderungen nur nach Freigabe am Turnierrechner."));
}

// --- Kreuze und Plätze lesen -----------------------------------------------------------------------------------

static bool leseWerte(const Veranstaltung &v, const DigiFreigabe &f, const QJsonObject &anfrage, Tabelle *werte, QString *fehler)
{
    const QJsonArray taenze = anfrage["werte"].toArray();
    const int n = static_cast<int>(f.startnummern.size());
    const bool endrunde = istEndrunde(v, f);
    if (taenze.size() != static_cast<int>(f.taenze.size())) {
        *fehler = QSATZ("Anzahl der Tänze passt nicht.");
        return false;
    }
    werte->clear();
    for (const QJsonValue &tv : taenze) {
        const QJsonArray zeile = tv.toArray();
        if (zeile.size() != n) {
            *fehler = starterSatz(v, findeTurnier(v, f.turnierId), QSATZ("Anzahl der Paare passt nicht."));
            return false;
        }
        std::vector<int> z;
        for (const QJsonValue &w : zeile) {
            const int x = w.toInt(-1);
            if (!w.isDouble() || x < 0 || x > (endrunde ? n : 1)) {
                *fehler = QSATZ("Ungültiger Wert.");
                return false;
            }
            z.push_back(x);
        }
        werte->push_back(std::move(z));
    }
    return true;
}

static bool lesePunkte(const Veranstaltung &v, const DigiFreigabe &f, const QJsonObject &anfrage, const std::vector<std::string> &gebiete, Tabelle *punkte)
{
    punkte->clear();
    // Vor einer neuen Losung der WR-Gruppen erfasst: andere Gebiete, die Punkte gelten nicht mehr.
    const QJsonArray namen = anfrage["gebiete"].toArray();
    std::vector<std::string> erfasst;
    for (const QJsonValue &n : namen)
        erfasst.push_back(n.toString().toStdString());
    if (gebiete.empty() || erfasst != gebiete)
        return true;
    bool ok = true;
    for (const QJsonValue &z : anfrage["punkte"].toArray())
        punkte->push_back(zahlenAusJson(z, &ok));
    if (punkte->empty())
        return ok;
    const Turnier *t = findeTurnier(v, f.turnierId);
    std::vector<bool> null;
    for (const std::string &g : gebiete)
        null.push_back(t && nullErlaubt(g, *t, regelnDesTurniers(v, *t)));
    return ok && punkteGueltig(*punkte, null, static_cast<int>(f.startnummern.size()));
}

// „lifts“ der Anfrage: je Tanz die Startnummern mit L. Fehlt es (Digi-App ohne Liftwertung), bleibt der Stand am Turnierrechner.
static bool leseLifts(const Veranstaltung &v, const DigiFreigabe &f, const QJsonObject &anfrage, Tabelle *lifts)
{
    if (!liftErlaubt(v, f)) {
        lifts->clear();
        return true;
    }
    bool ok = true;
    if (anfrage.contains("lifts")) {
        const QJsonArray taenze = anfrage["lifts"].toArray();
        if (!taenze.isEmpty() && taenze.size() != static_cast<int>(f.taenze.size()))
            return false;
        lifts->clear();
        for (const QJsonValue &z : taenze)
            lifts->push_back(zahlenAusJson(z, &ok));
    }
    const Runde *r = findeRunde(v, f);
    bool leer = true;
    for (std::size_t i = 0; i < lifts->size(); ++i) {
        std::vector<int> &z = (*lifts)[i];
        std::sort(z.begin(), z.end());
        z.erase(std::unique(z.begin(), z.end()), z.end());
        ok = ok && std::all_of(z.begin(), z.end(), [&](int nr) { return spalte(f.startnummern, nr) >= 0; });
        const std::set<int> aus = ausgefalleneImTanz(*r, static_cast<int>(i));
        std::erase_if(z, [&](int nr) { return aus.count(nr) > 0; });
        leer = leer && z.empty();
    }
    if (leer)
        lifts->clear(); // ohne Lift bleiben Protokoll und Prüfsumme, wie sie waren
    return ok;
}

static bool leseUnterschrift(const QJsonObject &anfrage, Tabelle *ziel)
{
    constexpr int kStriche = 200, kZahlen = 8000;
    ziel->clear();
    const QJsonArray striche = anfrage["unterschrift"].toArray();
    int zahlen = 0;
    if (striche.size() > kStriche)
        return false;
    for (const QJsonValue &v : striche) {
        const QJsonArray punkte = v.toArray();
        zahlen += static_cast<int>(punkte.size());
        if (punkte.isEmpty() || punkte.size() % 2 || zahlen > kZahlen)
            return false;
        std::vector<int> strich;
        for (int i = 0; i < punkte.size(); ++i) {
            const int x = punkte[i].toInt(-1);
            if (x < 0 || x > (i % 2 ? 300 : 1000))
                return false;
            strich.push_back(x);
        }
        ziel->push_back(std::move(strich));
    }
    return true;
}

// Wer den Tanz nicht mehr tanzt oder ein „L“ hat, bekommt weder Kreuz noch Platz.
static void nimmWerteHeraus(const Veranstaltung &v, const DigiFreigabe &f, DigiEingabe *e)
{
    e->paareImTanz.assign(e->werte.size(), static_cast<int>(f.startnummern.size()));
    const Runde *endrunde = istEndrunde(v, f) ? findeRunde(v, f) : nullptr;
    for (std::size_t i = 0; i < e->werte.size(); ++i) {
        // „L“ steht an der Stelle des Kreuzes (F I 6.7.2: „so gibt er in seiner Wertung ein L“).
        const std::vector<int> lifts = liftsImTanz(e->lifts, i);
        std::set<int> ohne(lifts.begin(), lifts.end());
        // Endrunde: Wer den Tanz nicht mehr tanzt (F I 6.7.5) oder ein „L“ hat (6.7.2), bekommt keinen Platz; die übrigen teilen sich 1 bis n.
        if (endrunde)
            ohne.merge(ausgefalleneImTanz(*endrunde, static_cast<int>(i)));
        for (int nr : ohne)
            if (const int s = spalte(f.startnummern, nr); s >= 0) {
                e->werte[i][static_cast<std::size_t>(s)] = 0;
                e->paareImTanz[i] -= endrunde ? 1 : 0;
            }
    }
}

static std::optional<DigiAntwort> leseBogen(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                                            const DigiBogen *alt, DigiEingabe *e)
{
    QString text;
    if (!leseWerte(v, f, anfrage, &e->werte, &text))
        return fehlerAntwort(422, "werte_ungueltig", text);
    e->gebiete = gebieteVon(v, f, wertungsrichterId);
    e->lifts = alt ? alt->lifts : Tabelle{};
    if (!lesePunkte(v, f, anfrage, e->gebiete, &e->punkte) || !leseLifts(v, f, anfrage, &e->lifts))
        return fehlerAntwort(422, "werte_ungueltig", QSATZ("Ungültiger Wert."));
    nimmWerteHeraus(v, f, e);
    return std::nullopt;
}

// --- Gegen den bisherigen Bogen --------------------------------------------------------------------------------

// Nach der Frage, ob schon abgesendet ist: Entwürfe und Abgaben, die der Stand am Turnierrechner überholt hat.
static std::optional<DigiAntwort> ueberholt(const DigiBogen *alt, const QJsonObject &anfrage, int revision, bool nurEntwurf)
{
    if (!alt)
        return std::nullopt;
    if (nurEntwurf && revision <= alt->revision)
        return DigiAntwort{200, QJsonObject{{"revision", alt->revision}, {"veraltet", true}}};
    if (anfrage.contains("verworfen") && anfrage["verworfen"].toInt() < alt->verworfen)
        return fehlerAntwort(409, "entwurf_verworfen", QSATZ("Der Entwurf wurde am Turnierrechner verworfen."));
    // R4-WT-2: Abgabe von vor der Freigabe zur Korrektur (die Quittung ging verloren). „abgesendet“ kennt auch ein älteres
    // Programm am Gerät: Es sendet nicht weiter und öffnet den Bogen beim nächsten Abgleich.
    if (!nurEntwurf && alt->korrektur && revision < alt->revision)
        return schonAbgesendet();
    return std::nullopt;
}

// Bestätigte Tänze (AJS: Paare) und die Unterschrift; `anzahl`: so viele lassen sich bestätigen.
static std::optional<DigiAntwort> leseBestaetigung(const QJsonObject &anfrage, std::size_t anzahl, DigiEingabe *e)
{
    bool gueltig = true;
    e->fest = zahlenAusJson(anfrage["fest"], &gueltig);
    if (!gueltig || (!e->fest.empty() && e->fest.size() != anzahl) || !leseUnterschrift(anfrage, &e->unterschrift))
        return fehlerAntwort(422, "werte_ungueltig", QSATZ("Bestätigung oder Unterschrift ist ungültig."));
    return std::nullopt;
}

// Ein bestätigter Tanz bleibt es, solange Vorgabe und Ausfälle dieselben sind. false = ein bestätigter Wert soll sich ändern.
static bool behalteBestaetigte(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen &alt, DigiEingabe *e)
{
    if (alt.freigabeId != f.id || alt.fest.size() != f.taenze.size() || alt.werte.size() != e->werte.size())
        return true;
    const bool andererePunkte = !e->punkte.empty() && alt.gebiete == e->gebiete && alt.punkte != e->punkte;
    e->fest.resize(f.taenze.size());
    for (std::size_t i = 0; i < e->fest.size(); ++i) {
        if (!alt.fest[i] || alt.fest[i] != festStand(v, f, static_cast<int>(i)))
            continue; // offen, oder Vorgabe/Ausfälle haben sich seither geändert
        if (alt.werte[i] != e->werte[i] || liftsImTanz(alt.lifts, i) != liftsImTanz(e->lifts, i) || andererePunkte)
            return false;
        e->fest[i] = alt.fest[i];
    }
    return true;
}

// --- Inhalt ----------------------------------------------------------------------------------------------------

static int kreuzeIn(const DigiFreigabe &f, const std::vector<int> &werte, const std::vector<int> &paarung, const std::set<int> &ausgefallen)
{
    int kreuze = 0;
    for (int nr : paarung)
        if (const int s = spalte(f.startnummern, nr); s >= 0 && !ausgefallen.count(nr))
            kreuze += werte[static_cast<std::size_t>(s)] == 1;
    return kreuze;
}

// Battle: In jeder Paarung bekommt nur einer das Kreuz. Geräte ohne diese Regel dürfen so weder bestätigen noch absenden.
static QJsonArray pruefeBegegnungen(const Veranstaltung &v, const DigiFreigabe &f, DigiEingabe *e)
{
    QJsonArray beide;
    const Runde *r = findeRunde(v, f);
    if (!r || !r->begegnungen || istEndrunde(v, f) || r->auslosung.gruppen.empty())
        return beide;
    for (std::size_t i = 0; i < e->werte.size(); ++i) {
        const std::set<int> weg = ausgefalleneImTanz(*r, static_cast<int>(i));
        for (const std::vector<int> &p : r->auslosung.gruppen[std::min(i, r->auslosung.gruppen.size() - 1)]) {
            if (kreuzeIn(f, e->werte[i], p, weg) <= 1)
                continue;
            beide.append(QSATZ("Nr. %1 gegen Nr. %2: nur einer bekommt das Kreuz.").arg(p.front()).arg(p.back()));
            if (i < e->fest.size())
                e->fest[i] = 0;
        }
    }
    return beide;
}

// Plätze eines Tanzes; `n` Paare bekommen einen, `mitL` haben ein „L“. Liefert, ob die Plätze falsch vergeben sind.
static bool pruefePlaetze(const QString &tanz, const std::vector<int> &werte, int n, int mitL, int starter, QJsonArray *meldungen)
{
    // Haben mehrere aufgehört zu tanzen, bekommen sie alle den letzten Platz, die übrigen 1 bis n ohne Lücke (WDSF 7.20, TSO F I 6.7.5).
    // Gerechnet wird erst, wenn die Turnierleitung den Ausfall einträgt.
    const int letzter = letzterPlatz(n, mitL, starter);
    if (const int k = mehrereLetzte(werte, n, mitL, letzter); k > 0) {
        meldungen->append((mitL > 0 ? QSATZ("%1: Platz %2 für %3 Paare, Lift mitgezählt: ohne Lift nur, wer aufgehört hat zu tanzen.")
                                    : QSATZ("%1: Platz %2 für %3 Paare, die aufgehört haben zu tanzen.")).arg(tanz).arg(letzter).arg(k));
        return false;
    }
    const int hinten = mitL > 0 ? static_cast<int>(std::count(werte.begin(), werte.end(), letzter)) : 0;
    const auto vorher = meldungen->size();
    for (int x : werte)
        if (x > n && x != letzter)
            meldungen->append(QSATZ("%1: Platz %2 gibt es nicht, nur 1 bis %3.").arg(tanz).arg(x).arg(n));
    for (int platz = 1; platz <= n; ++platz) {
        const auto k = std::count(werte.begin(), werte.end(), platz);
        if (k > 1 || (k == 0 && platz <= std::max(1, n - hinten)))
            meldungen->append(k == 0 ? QSATZ("%1: Platz %2 fehlt.").arg(tanz).arg(platz)
                                     : QSATZ("%1: Platz %2 ist %3-mal vergeben.").arg(tanz).arg(platz).arg(k));
    }
    return meldungen->size() > vorher;
}

// Plätze und Kreuzzahlen aller Tänze. Eine Antwort heißt: So lässt sich der Bogen nicht absenden.
static std::optional<DigiAntwort> pruefeAnzahlen(const Veranstaltung &v, const DigiFreigabe &f, const DigiEingabe &e, QJsonArray *meldungen)
{
    const bool endrunde = istEndrunde(v, f);
    const int vorgabe = kreuzvorgabe(v, f);
    bool plaetzeFalsch = false;
    for (std::size_t i = 0; i < e.werte.size(); ++i) {
        const QString tanz = q(f.taenze[i]);
        if (endrunde) {
            const int mitL = static_cast<int>(liftsImTanz(e.lifts, i).size()); // ohne Ausgefallene, siehe leseLifts()
            plaetzeFalsch |= pruefePlaetze(tanz, e.werte[i], e.paareImTanz[i], mitL, static_cast<int>(f.startnummern.size()), meldungen);
        } else if (const auto k = std::count(e.werte[i].begin(), e.werte[i].end(), 1); vorgabe > 0 && k != vorgabe) {
            meldungen->append(QSATZ("%1: %2 statt %3 Kreuze.").arg(tanz).arg(k).arg(vorgabe));
        }
    }
    if (plaetzeFalsch)
        return mitMeldungen(fehlerAntwort(422, "plaetze", QSATZ("Jeder Platz muss je Tanz genau einmal vergeben sein.")), *meldungen);
    if (!meldungen->isEmpty() && kreuzzahlFest(v, f))
        return mitMeldungen(fehlerAntwort(422, "kreuzzahl", QSATZ("Bei diesem Turnier muss die Kreuzzahl genau stimmen.")), *meldungen);
    return std::nullopt;
}

// Wer schon nicht angetreten ist, kann kein Kreuz bekommen haben: verrutscht oder verzählt. Fällt ein Paar erst später
// aus, bleibt der Zettel, wie er abgegeben ist.
static QJsonArray kreuzeFuerAbwesende(const Veranstaltung &v, const DigiFreigabe &f, const Tabelle &werte)
{
    QJsonArray meldungen;
    const Runde *r = istEndrunde(v, f) ? nullptr : findeRunde(v, f);
    if (!r)
        return meldungen;
    for (const Rundenausfall &a : r->ausfaelle) {
        const int s = spalte(f.startnummern, a.startnummer);
        if (a.art == Ausfallart::Disqualifikation || a.abTanz > 0 || s < 0)
            continue;
        const auto k = std::count_if(werte.begin(), werte.end(), [s](const std::vector<int> &z) { return z[static_cast<std::size_t>(s)] == 1; });
        if (k > 0)
            meldungen.append(k == 1 ? QSATZ("Nr. %1 tanzt in dieser Runde nicht. Das Kreuz dafür zählt im Ergebnis nicht.").arg(a.startnummer)
                                    : QSATZ("Nr. %1 tanzt in dieser Runde nicht. %2 Kreuze dafür zählen im Ergebnis nicht.").arg(a.startnummer).arg(k));
    }
    return meldungen;
}

static QString warnungstext(bool kreuzzahl, bool endrunde, bool nichtDa)
{
    if (kreuzzahl)
        return endrunde ? QSATZ("Mehrere Paare auf dem letzten Platz.") : QSATZ("Kreuzzahl weicht von der Vorgabe ab.");
    return nichtDa ? QSATZ("Kreuz für ein Paar, das nicht tanzt.") : QSATZ("Die Wertung passt nicht zu den Punkten.");
}

// Ist der Bogen so vollständig und stimmig, dass er sich absenden lässt?
static std::optional<DigiAntwort> pruefeVollstaendig(const Veranstaltung &v, const DigiFreigabe &f, const QJsonObject &anfrage, DigiEingabe *e)
{
    QJsonArray meldungen;
    if (auto a = pruefeAnzahlen(v, f, *e, &meldungen))
        return a;
    // DTV-Zertifizierung 1.9.2: Kreuze (Plätze) gegen die Summen über die Wertungsgebiete.
    const bool kreuzzahl = !meldungen.isEmpty();
    // Digi-Apps ohne Punkteingabe schicken „gebiete“ nicht mit: Den Hinweis bekommt dann nur die Turnierleitung (rundenstand).
    if (anfrage.contains("gebiete"))
        for (const QString &s : punktBefunde(v, f, e->gebiete, e->punkte, e->werte[0]))
            meldungen.append(s);
    const QJsonArray abwesende = kreuzeFuerAbwesende(v, f, e->werte);
    for (const QJsonValue &x : abwesende)
        meldungen.append(x);
    e->warnung = !meldungen.isEmpty();
    if (e->warnung && !anfrage["bestaetigt"].toBool())
        return mitMeldungen(fehlerAntwort(409, "warnung", warnungstext(kreuzzahl, istEndrunde(v, f), !abwesende.isEmpty())), meldungen, "warnungen");
    return std::nullopt;
}

std::optional<DigiAntwort> pruefeEingabe(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                                         bool nurEntwurf, DigiEingabe *e)
{
    const DigiBogen *alt = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId);
    e->revision = anfrage["revision"].toInt();
    if (auto a = leseBogen(s.veranstaltung, f, wertungsrichterId, anfrage, alt, e))
        return a;
    if (alt && alt->abgesendet) {
        if (!nurEntwurf && alt->werte == e->werte && alt->lifts == e->lifts)
            return DigiAntwort{200, QJsonObject{{"abgesendet", true}, {"wiederholt", true}, {"revision", alt->revision},
                                                {"wdsf", alt->wdsfPruefsumme}}};
        return schonAbgesendet();
    }
    if (auto a = ueberholt(alt, anfrage, e->revision, nurEntwurf))
        return a;
    if (auto a = leseBestaetigung(anfrage, f.taenze.size(), e))
        return a;
    if (alt && !behalteBestaetigte(s.veranstaltung, f, *alt, e))
        return istBestaetigt();
    const QJsonArray beide = pruefeBegegnungen(s.veranstaltung, f, e);
    if (nurEntwurf)
        return std::nullopt;
    if (!beide.isEmpty())
        return mitMeldungen(fehlerAntwort(422, "kreuzzahl", QSATZ("In jeder Begegnung bekommt genau einer das Kreuz.")), beide);
    return pruefeVollstaendig(s.veranstaltung, f, anfrage, e);
}

// --- Absolute Wertung ------------------------------------------------------------------------------------------

static bool leseAjsZeile(const QJsonValue &wert, std::size_t anzahl, const AjsRegeln &regeln, std::vector<int> *ziel)
{
    const QJsonArray zeile = wert.toArray();
    if (zeile.size() != static_cast<int>(anzahl))
        return false;
    ziel->clear();
    for (const QJsonValue &x : zeile) {
        if (!x.isDouble() || x.toDouble() != x.toInt())
            return false;
        const int n = x.toInt();
        if (n != -1 && !pruefeAjsWert(n, regeln).empty())
            return false;
        ziel->push_back(n);
    }
    return true;
}

// Je weiterem Kriterium eine Zeile.
static QString leseWeitereZeilen(const QJsonArray &zeilen, int werte, std::size_t anzahl, const AjsRegeln &regeln, Tabelle *weitere)
{
    weitere->assign(static_cast<std::size_t>(werte - 1), {});
    bool ok = zeilen.size() == werte - 1;
    for (int k = 0; ok && k < zeilen.size(); ++k)
        ok = leseAjsZeile(zeilen[k], anzahl, regeln, &(*weitere)[static_cast<std::size_t>(k)]);
    return ok ? QString() : QSATZ("AJS-Bogen: Es werden %1 Werte je Paar erwartet.").arg(werte);
}

// Liefert, was nicht stimmt, sonst leer.
static QString leseAjsWerte(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage, DigiEingabe *e)
{
    const Runde *r = findeRunde(v, f);
    const AjsAufgabe vorgabe = ajsVorgabe(v, f, wertungsrichterId);
    if (!r || vorgabe.gruppe < 0)
        return QSATZ("Wertungsrichter gehört keiner AJS-Gruppe an.");
    if (anfrage.contains("komponenten")) {
        QStringList erhalten;
        for (const QJsonValue &x : anfrage["komponenten"].toArray())
            erhalten << x.toString();
        if (erhalten != vorgabe.komponenten)
            return QSATZ("Die angeforderten Komponenten gehören nicht zur eigenen Gruppe.");
    }
    const AjsRegeln &regeln = r->ajs.regeln;
    const std::size_t anzahl = f.startnummern.size();
    const QJsonArray werte = anfrage["werte"].toArray(), werte2 = anfrage["werte2"].toArray();
    e->werte.assign(1, {});
    if (werte.size() != 1 || !leseAjsZeile(werte[0], anzahl, regeln, &e->werte[0]))
        return QSATZ("AJS-Bogen: Anzahl oder Werte des ersten Werts sind ungültig.");
    if (vorgabe.skating || vorgabe.werte > 2)
        return leseWeitereZeilen(werte2, vorgabe.werte, anzahl, regeln, &e->werte2);
    e->werte2.assign(1, std::vector<int>(anzahl, -1));
    if (werte2.isEmpty()) // die Seite schickt im Gruppentanz []
        return {};
    if (!vorgabe.solo || vorgabe.werte < 2)
        return QSATZ("Ein Gruppentanz hat keinen zweiten AJS-Wert.");
    if (werte2.size() != 1 || !leseAjsZeile(werte2[0], anzahl, regeln, &e->werte2[0]))
        return QSATZ("AJS-Bogen: Anzahl oder Werte des zweiten Werts sind ungültig.");
    return {};
}

static bool andererWert(const DigiBogen &alt, const DigiEingabe &e, std::size_t paar)
{
    if (alt.werte[0][paar] != e.werte[0][paar])
        return true;
    for (std::size_t k = 0; k < e.werte2.size(); ++k) {
        const std::vector<int> &vorher = alt.werte2[k], &neu = e.werte2[k];
        if (paar >= vorher.size() || paar >= neu.size() || vorher[paar] != neu[paar])
            return true;
    }
    return false;
}

// Bestätigte Paare bleiben es. false = ein bestätigter Wert soll sich ändern.
static bool behalteBestaetigtePaare(const DigiFreigabe &f, const DigiBogen &alt, DigiEingabe *e)
{
    if (alt.fest.size() != f.startnummern.size() || alt.werte.size() != 1 || alt.werte2.size() != e->werte2.size())
        return true;
    e->fest.resize(f.startnummern.size());
    for (std::size_t i = 0; i < e->fest.size(); ++i) {
        if (!alt.fest[i])
            continue;
        if (andererWert(alt, *e, i))
            return false;
        e->fest[i] = 1;
    }
    return true;
}

static std::optional<DigiAntwort> pruefeAjsVollstaendig(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId, const DigiBogen *alt,
                                                        const DigiEingabe &e)
{
    DigiBogen probe;
    probe.werte = e.werte;
    probe.werte2 = e.werte2;
    probe.wertungsrichterId = wertungsrichterId;
    if (const int fehlend = fehlendeAjsWerte(v, f, probe); fehlend > 0)
        return mitMeldungen(fehlerAntwort(422, "unvollstaendig", QSATZ("Der AJS-Bogen ist noch nicht vollständig.")),
                            QJsonArray{QSATZ("%1 Werte fehlen.").arg(fehlend)});
    if (const QStringList unklar = unklareAjsWerte(v, f, wertungsrichterId, e.werte[0], e.werte2); !unklar.isEmpty())
        return mitMeldungen(fehlerAntwort(422, "unklar", unklar.front()), QJsonArray::fromStringList(unklar));
    const Runde *r = findeRunde(v, f);
    if (r && alt && ajsBogenStehtImModell(*r, *alt))
        return fehlerAntwort(409, "runde_geaendert", QSATZ("Die Wertung wurde am Turnierrechner bereits manuell erfasst."));
    return std::nullopt;
}

std::optional<DigiAntwort> pruefeAjsEingabe(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                                            bool nurEntwurf, DigiEingabe *e)
{
    if (const QString text = leseAjsWerte(s.veranstaltung, f, wertungsrichterId, anfrage, e); !text.isEmpty())
        return fehlerAntwort(422, "werte_ungueltig", text);
    const DigiBogen *alt = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz);
    e->revision = anfrage["revision"].toInt();
    if (alt && alt->abgesendet) {
        if (!nurEntwurf && alt->werte == e->werte && alt->werte2 == e->werte2)
            return DigiAntwort{200, QJsonObject{{"abgesendet", true}, {"wiederholt", true}, {"revision", alt->revision},
                                                {"pruefsumme", alt->pruefsumme}, {"kurz", kurzePruefsumme(alt->pruefsumme)},
                                                {"wdsf", alt->wdsfPruefsumme}}};
        return schonAbgesendet();
    }
    if (auto a = ueberholt(alt, anfrage, e->revision, nurEntwurf))
        return a;
    if (auto a = leseBestaetigung(anfrage, f.startnummern.size(), e))
        return a;
    // AJS 24: Bestätigt heißt dort nur „gewertet“. Die Werte des Tanzes stehen zueinander, deshalb bleiben sie bis zum Absenden änderbar.
    const bool aenderbar = ajsVorgabe(s.veranstaltung, f, wertungsrichterId).skating;
    if (alt && !aenderbar && !behalteBestaetigtePaare(f, *alt, e))
        return istBestaetigt();
    return nurEntwurf ? std::nullopt : pruefeAjsVollstaendig(s.veranstaltung, f, wertungsrichterId, alt, *e);
}

// --- Änderungen für das Protokoll ------------------------------------------------------------------------------

static bool enthaelt(const std::vector<int> &liste, int nr)
{
    return std::find(liste.begin(), liste.end(), nr) != liste.end();
}

DigiAenderungen aenderungen(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen &alt, const DigiEingabe &neu)
{
    const bool gleicheForm = alt.freigabeId == f.id && alt.werte.size() == f.taenze.size()
                             && std::all_of(alt.werte.begin(), alt.werte.end(), [&](const std::vector<int> &z) {
                                    return z.size() == f.startnummern.size();
                                });
    DigiAenderungen a;
    if (gleicheForm)
        a.fertigVorher = fertigeTaenze(v, f, alt.werte, alt.lifts);
    for (std::size_t i = 0; i < neu.werte.size(); ++i) {
        const std::vector<int> lifts = liftsImTanz(neu.lifts, i), vorherLifts = liftsImTanz(alt.lifts, i);
        for (std::size_t s = 0; s < neu.werte[i].size(); ++s) {
            const int nr = f.startnummern[s], wert = neu.werte[i][s], vorher = gleicheForm ? alt.werte[i][s] : 0;
            a.gesetzt += wert != 0;
            if (vorher != wert)
                a.zellen.append(QJsonObject{{"tanz", q(f.taenze[i])}, {"startnummer", nr}, {"alt", vorher}, {"neu", wert}});
            if (const bool lift = enthaelt(lifts, nr); lift != enthaelt(vorherLifts, nr))
                a.zellen.append(QJsonObject{{"tanz", q(f.taenze[i])}, {"startnummer", nr}, {"lift", lift}});
        }
    }
    return a;
}

QString zellenText(const QJsonArray &zellen)
{
    QStringList teile;
    for (const QJsonValue &a : zellen) {
        const QJsonObject o = a.toObject();
        if (o.contains("lift")) {
            teile << (o["lift"].toBool() ? QSATZ("%1 Nr. %2: L") : QSATZ("%1 Nr. %2: L zurückgenommen")).arg(o["tanz"].toString()).arg(o["startnummer"].toInt());
            continue;
        }
        teile << QSATZ("%1 Nr. %2: %3→%4")
                     .arg(o["tanz"].toString())
                     .arg(o["startnummer"].toInt())
                     .arg(o["alt"].toInt())
                     .arg(o["neu"].toInt());
    }
    return teile.isEmpty() ? QSATZ("keine Zelle geändert") : teile.join(QStringLiteral(", "));
}

} // namespace tz::digi
