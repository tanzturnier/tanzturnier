#include "sonderfaelle.h"

#include "kern/fundstellen.h"

#include <algorithm>
#include <map>
#include <set>

namespace tz {

namespace {

std::string zahl(int n)
{
    return std::to_string(n);
}

Pruefhinweis fehler(std::string t)
{
    return {Pruefhinweis::Schwere::Fehler, std::move(t)};
}

Pruefhinweis warnung(std::string t)
{
    return {Pruefhinweis::Schwere::Warnung, std::move(t)};
}

} // namespace

void trageAusfallInKreuzrundeEin(Kreuzwertungen &w, int starter, int abTanz)
{
    if (starter < 0)
        return;
    for (std::size_t t = static_cast<std::size_t>(std::max(0, abTanz)); t < w.size(); ++t)
        if (static_cast<std::size_t>(starter) < w[t].size())
            for (int &k : w[t][static_cast<std::size_t>(starter)])
                k = 0;
}

void trageAusfallInEndrundeEin(std::vector<TanzWertungen> &w, int starter, int abTanz)
{
    if (starter < 0)
        return;
    for (std::size_t t = static_cast<std::size_t>(std::max(0, abTanz)); t < w.size(); ++t) {
        const int n = static_cast<int>(w[t].size());
        if (starter < n)
            for (int &p : w[t][static_cast<std::size_t>(starter)])
                p = n;
    }
}

std::vector<std::string> pruefeEndrundeMitAusfaellen(const std::vector<TanzWertungen> &w,
                                                     const std::vector<Endrundenausfall> &ausfaelle,
                                                     const std::vector<Endrundenlift> &lifts)
{
    std::vector<std::string> h;
    for (std::size_t t = 0; t < w.size(); ++t) {
        const int n = static_cast<int>(w[t].size());
        std::set<int> aus;
        for (const auto &a : ausfaelle)
            if (a.abTanz <= static_cast<int>(t) && a.starter >= 0 && a.starter < n)
                aus.insert(a.starter);
        const int frei = n - static_cast<int>(aus.size());
        std::size_t wr = 0;
        for (const auto &zeile : w[t])
            wr = std::max(wr, zeile.size());
        for (std::size_t j = 0; j < wr; ++j) {
            const std::string ort = "Tanz " + zahl(static_cast<int>(t) + 1) + ", WR "
                                    + zahl(static_cast<int>(j) + 1) + ": ";
            std::map<int, int> anzahl;
            std::set<int> lift;
            for (const auto &l : lifts)
                if (l.tanz == static_cast<int>(t) && l.wertungsrichter == static_cast<int>(j) && !aus.count(l.starter))
                    lift.insert(l.starter);
            const int freiHier = frei - static_cast<int>(lift.size());
            for (int s = 0; s < n; ++s) {
                const auto &zeile = w[t][static_cast<std::size_t>(s)];
                const int p = j < zeile.size() ? zeile[j] : 0;
                if (aus.count(s) || lift.count(s)) {
                    if (p != n)
                        h.push_back(ort + (aus.count(s) ? "ausgefallenes Paar" : "Paar mit Lift") + " (Starter "
                                    + zahl(s + 1) + ") braucht die schlechteste Wertung " + zahl(n)
                                    + (aus.count(s) ? " (TSO F I 6.7.5)" : " (TSO F I 6.7.2)"));
                    continue;
                }
                if (p < 1 || p > freiHier)
                    h.push_back(ort + "Platz " + zahl(p) + " außerhalb 1.." + zahl(freiHier));
                else
                    ++anzahl[p];
            }
            for (int p = 1; p <= freiHier; ++p) {
                if (anzahl[p] == 0)
                    h.push_back(ort + "Platz " + zahl(p) + " fehlt");
                else if (anzahl[p] > 1)
                    h.push_back(ort + "Platz " + zahl(p) + " doppelt");
            }
        }
    }
    return h;
}

std::string ergebnisvermerk(const Ausfall &a, const std::vector<std::string> &taenze)
{
    std::string art;
    switch (a.art) {
    case Ausfallart::NichtAngetreten:
        art = a.entschuldigt ? "Nicht angetreten (entschuldigt)" : "Nicht angetreten";
        break;
    case Ausfallart::Aufgabe:
        art = "Aufgabe";
        break;
    case Ausfallart::Verletzung:
        art = "Aufgabe (Verletzung)";
        break;
    case Ausfallart::Disqualifikation:
        return "Disqualifiziert (Status D) nach Runde " + zahl(a.runde + 1);
    }
    if (a.abTanz <= 0)
        return art + " zu Runde " + zahl(a.runde + 1);
    std::string s = art + " ab Tanz " + zahl(a.abTanz + 1);
    if (a.abTanz < static_cast<int>(taenze.size()))
        s += " (" + taenze[static_cast<std::size_t>(a.abTanz)] + ")";
    return s + " in Runde " + zahl(a.runde + 1);
}

bool gehoertInTurnierbericht(const Ausfall &a)
{
    switch (a.art) {
    case Ausfallart::Disqualifikation:
        return true; // C 19.2
    case Ausfallart::NichtAngetreten:
        return !a.entschuldigt; // C 12.5 Verstoß → C 16.3.2
    case Ausfallart::Aufgabe:
    case Ausfallart::Verletzung:
        return true; // besonderes Vorkommnis (Annahme, C 16.3.2)
    }
    return true;
}

std::vector<std::string> pruefeAusfall(const Ausfall &a, int taenzeDerRunde)
{
    std::vector<std::string> h;
    if (a.startnummer <= 0)
        h.push_back("Startnummer fehlt");
    if (a.runde < 0)
        h.push_back("Runde fehlt");
    if (a.abTanz < 0 || (taenzeDerRunde > 0 && a.abTanz >= taenzeDerRunde))
        h.push_back("Tanz " + zahl(a.abTanz + 1) + " gibt es in der Runde nicht");
    if (a.art == Ausfallart::Disqualifikation && a.begruendung.empty())
        h.push_back("Disqualifikation ohne Begründung (TSO C 19.2)");
    return h;
}

bool liftMehrheit(const std::vector<bool> &l)
{
    const auto ja = std::count(l.begin(), l.end(), true);
    return !l.empty() && 2 * ja > static_cast<long>(l.size());
}

int ersetzeLiftInEndrunde(std::vector<TanzWertungen> &w)
{
    int ersetzt = 0;
    for (auto &tanz : w) {
        const int n = static_cast<int>(tanz.size());
        for (auto &zeile : tanz)
            for (int &p : zeile)
                if (p == kLift) {
                    p = n;
                    ++ersetzt;
                }
    }
    return ersetzt;
}

std::vector<Pruefhinweis> pruefeWertungsgericht(const Wertungsgerichtslage &lage)
{
    std::vector<Pruefhinweis> h;
    const int n = static_cast<int>(lage.wertungsrichter.size());
    if (n < 3) {
        h.push_back(fehler("Mindestens drei Wertungsrichter (TSO D 8.1.5/8.1.8: kleinste ungerade "
                           "Zahl für Einzelwettbewerbe)"));
        h.back().zahl = true;
    }
    const bool ohneGenehmigung
        = std::find(lage.zulaessig.begin(), lage.zulaessig.end(), n) != lage.zulaessig.end();
    // Eine gerade Zahl, die die Regeldatei für die Turnierform ausdrücklich
    // zulässt (WDSF: 8/10/12 für die absolute Wertung), ist kein Fehler.
    if (n % 2 == 0 && n > 0 && !ohneGenehmigung)
        h.push_back(fehler("Gerade Zahl von Wertungsrichtern (" + zahl(n)
                           + "); bei Einzelwettbewerben nur ungerade Zahlen (TSO D 8.1.1 bis "
                             "8.1.5, 8.1.8)"));
    if (lage.sollAnzahl > 0 && n < lage.sollAnzahl && n >= 3 && !ohneGenehmigung) {
        if (!lage.abweichungGenehmigt)
            h.push_back(warnung("Weniger Wertungsrichter (" + zahl(n) + ") als für die Turnierform "
                                "vorgesehen (" + zahl(lage.sollAnzahl)
                                + "); nur mit Genehmigung nach TSO D 8.1.8, im Turnierbericht "
                                  "vermerken"));
    }
    if (lage.sollAnzahl > 0 && n > lage.sollAnzahl && !ohneGenehmigung)
        h.push_back(warnung("Mehr Wertungsrichter (" + zahl(n) + ") als vorgesehen ("
                            + zahl(lage.sollAnzahl) + "); zulässig nur nach D 8.1.7 oder mit "
                                                      "Genehmigung D 8.1.8"));

    std::set<std::string> kennungen;
    std::map<std::string, int> jeVerein;
    for (const auto &w : lage.wertungsrichter) {
        if (w.kennung.empty())
            h.push_back(fehler("Wertungsrichter ohne Kennung"));
        else if (!kennungen.insert(w.kennung).second)
            h.push_back(fehler("Kennung " + w.kennung + " doppelt"));
        if (!w.verein.empty())
            ++jeVerein[w.verein];
        if (!w.person.empty()
            && std::find(lage.personenAktivAmTag.begin(), lage.personenAktivAmTag.end(), w.person)
                   != lage.personenAktivAmTag.end())
            h.push_back(fehler("Wertungsrichter " + w.kennung
                               + " tanzt am selben Tag aktiv (TSO D 11.10)"));
    }
    // D 8.3.3: ab fünf Wertungsrichtern genau einmal zwei eines Vereins, wenn
    // kein Paar dieses Vereins startet; sonst je Verein höchstens einer.
    int doppelte = 0;
    for (const auto &[verein, anzahl] : jeVerein) {
        if (anzahl < 2)
            continue;
        if (anzahl > 2 || n < 5) {
            h.push_back(fehler(zahl(anzahl) + " Wertungsrichter aus " + verein + " (TSO D 8.3.3)"));
            continue;
        }
        ++doppelte;
        if (std::find(lage.vereineDerStarter.begin(), lage.vereineDerStarter.end(), verein)
            != lage.vereineDerStarter.end())
            h.push_back(fehler("Zwei Wertungsrichter aus " + verein
                               + ", obwohl ein Paar dieses Vereins startet (TSO D 8.3.3)"));
    }
    if (doppelte > 1)
        h.push_back(fehler("Mehr als einmal zwei Wertungsrichter eines Vereins (TSO D 8.3.3)"));
    return h;
}

std::vector<Pruefhinweis> pruefeWertungsrichterAusfall(int vorher, int ausgefallen, int soll,
                                                       const Regelwerk &fassung)
{
    std::vector<Pruefhinweis> h;
    const int rest = vorher - ausgefallen;
    h.push_back(warnung("Austausch von Wertungsrichtern während des Turniers ist nicht zulässig ("
                        + tsoFundstelle(fassung, Fundstelle::KeinAustauschWertungsrichter)
                        + "); Weiterwerten mit den übrigen ist möglich, Vermerk im Turnierbericht ("
                        + fundstelle(fassung, Fundstelle::Turnierbericht) + ")"));
    if (rest < 3)
        h.push_back(fehler("Nur noch " + zahl(rest) + " Wertungsrichter: keine gültige Wertung "
                                                      "möglich (mindestens drei, D 8.1.5)"));
    else if (rest % 2 == 0)
        h.push_back(fehler("Nur noch " + zahl(rest)
                           + " Wertungsrichter (gerade Zahl): Mehrheiten können unentschieden "
                             "bleiben; die TSO sieht für Einzelwettbewerbe nur ungerade Zahlen vor ("
                           + fundstelle(fassung, Fundstelle::WertungsrichterZahl) + ", "
                           + fundstelle(fassung, Fundstelle::GenehmigungWrZahl) + ")"));
    else if (soll > 0 && rest < soll)
        h.push_back(warnung("Nur noch " + zahl(rest) + " statt " + zahl(soll)
                            + " Wertungsrichter: weniger als die Sollzahl nur mit Genehmigung ("
                            + fundstelle(fassung, Fundstelle::GenehmigungWrZahl) + ")"));
    return h;
}

Ersatzpruefung pruefeWertungsrichterErsatz(bool begonnen, bool chairperson, const Regelwerk &fassung)
{
    Ersatzpruefung e;
    // Zuständigkeit aus dem Regelwerk (zustaendig.ersatzVorBeginn/-NachBeginn).
    const std::string &wer = begonnen ? fassung.regeln.zustaendig.ersatzNachBeginn : fassung.regeln.zustaendig.ersatzVorBeginn;
    if (wer == "turnierleiter" && begonnen) {
        e.regel = Ersatzregel::TurnierleiterDarf;
        e.text = "Nach diesem Regelwerk setzt der Turnierleiter auch nach Turnierbeginn einen Ersatzwertungsrichter ein ("
                 + tsoFundstelle(fassung, Fundstelle::ErsatzBeiTurnierbeginn) + ").";
        return e;
    }
    if (wer == "turnierleiter") {
        e.regel = Ersatzregel::TurnierleiterDarf;
        e.text = "Vor Turnierbeginn setzt der Turnierleiter einen Ersatzwertungsrichter ein ("
                 + tsoFundstelle(fassung, Fundstelle::ErsatzBeiTurnierbeginn) + ").";
        return e;
    }
    const std::string kein = begonnen ? "Nach Turnierbeginn dürfen Wertungsrichter nicht ausgetauscht werden ("
                                            + tsoFundstelle(fassung, Fundstelle::KeinAustauschWertungsrichter) + "). "
                                      : std::string();
    if (chairperson) {
        e.regel = Ersatzregel::NurDurchChairperson;
        e.text = kein + "Einen Ersatzwertungsrichter kann nur die Chairperson einsetzen ("
                 + fundstelle(fassung, Fundstelle::ErsatzDurchChairperson)
                 + "); ihre Entscheidung wird mit Begründung im Turnierbericht vermerkt ("
                 + fundstelle(fassung, Fundstelle::ChairpersonVermerk) + ", "
                 + fundstelle(fassung, Fundstelle::Turnierbericht) + ").";
    } else {
        e.regel = Ersatzregel::Gesperrt;
        e.text = kein + "Es ist keine Chairperson benannt, die einen Ersatz einsetzen könnte ("
                 + fundstelle(fassung, Fundstelle::ErsatzDurchChairperson)
                 + "). Möglich ist nur, mit den verbliebenen Wertungsrichtern weiterzuwerten.";
    }
    return e;
}

WrZahlPruefung pruefeWertungsrichterzahl(int n, const std::vector<int> &zulaessig, bool genehmigung,
                                         const std::string &formName, const Regelwerk &fassung)
{
    WrZahlPruefung p;
    if (zulaessig.empty() || n < 3 || n % 2 == 0 || !genehmigung)
        return p; // nicht hinterlegt, ungültig (eigener Fehler) oder keine Genehmigung vorgesehen
    if (std::find(zulaessig.begin(), zulaessig.end(), n) != zulaessig.end())
        return p;
    const int groesste = *std::max_element(zulaessig.begin(), zulaessig.end());
    if (n > groesste)
        return p; // mehr als vorgesehen: Hinweis aus pruefeWertungsgericht (D 8.1.7)
    std::string zahlen;
    for (std::size_t i = 0; i < zulaessig.size(); ++i)
        zahlen += (i ? (i + 1 == zulaessig.size() ? " oder " : ", ") : "") + zahl(zulaessig[i]);
    p.status = WrZahl::GenehmigungNoetig;
    p.text = zahl(n) + " Wertungsrichter" + (formName.empty() ? std::string() : " (" + formName + ")")
             + ": vorgesehen sind " + zahlen + " ("
             + fundstelle(fassung, Fundstelle::WertungsrichterZahl)
             + "). Eine andere ungerade Zahl ist nur in Ausnahmefällen mit Genehmigung des "
               "LTV-Sportwarts oder der Chairperson zulässig ("
             + tsoFundstelle(fassung, Fundstelle::GenehmigungWrZahl) + ").";
    return p;
}

std::vector<std::string> pruefeWertungsrichterSpalten(const Kreuzwertungen &w, int wr)
{
    std::vector<std::string> h;
    for (std::size_t t = 0; t < w.size(); ++t)
        for (std::size_t s = 0; s < w[t].size(); ++s)
            if (static_cast<int>(w[t][s].size()) != wr)
                h.push_back("Tanz " + zahl(static_cast<int>(t) + 1) + ", Starter "
                            + zahl(static_cast<int>(s) + 1) + ": "
                            + zahl(static_cast<int>(w[t][s].size())) + " statt " + zahl(wr)
                            + " Wertungen");
    return h;
}

std::vector<std::string> pruefeKreuzzahl(const Kreuzwertungen &w, int soll)
{
    std::vector<std::string> h;
    for (std::size_t t = 0; t < w.size(); ++t) {
        std::size_t wr = 0;
        for (const auto &zeile : w[t])
            wr = std::max(wr, zeile.size());
        for (std::size_t j = 0; j < wr; ++j) {
            int kreuze = 0;
            for (const auto &zeile : w[t])
                kreuze += j < zeile.size() && zeile[j] ? 1 : 0;
            if (kreuze != soll)
                h.push_back("Tanz " + zahl(static_cast<int>(t) + 1) + ", WR "
                            + zahl(static_cast<int>(j) + 1) + ": " + zahl(kreuze) + " statt "
                            + zahl(soll) + " Kreuze (TSO F I 6.7.3)");
        }
    }
    return h;
}

} // namespace tz
