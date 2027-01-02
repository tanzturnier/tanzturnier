#include "videolagen.h"

#include "daten/regelwerkdatei.h"
#include "demodaten.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/regelfassung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace tz {

namespace {

const QStringList kNationen = {QStringLiteral("ITA"), QStringLiteral("GER"), QStringLiteral("POL"), QStringLiteral("SUI"), QStringLiteral("DEN"),
                               QStringLiteral("LTU"), QStringLiteral("NEP"), QStringLiteral("JPN"), QStringLiteral("UKR")};
const std::vector<std::string> kZehn = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep",
                                        "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};

enum class Lageergebnis { Unbekannt, Gestellt, Fehler };

Lageergebnis abgelehnt(const QString &warum, QString *grund)
{
    *grund = warum;
    return Lageergebnis::Fehler;
}

Turnier &erstes(Veranstaltung &v) { return v.turniere.at(0); }
Runde &endrunde(Veranstaltung &v) { return erstes(v).runden.back(); }

void leere(Runde &r)
{
    for (TanzWertungen &tanz : r.wertungen)
        for (std::vector<int> &paar : tanz)
            std::fill(paar.begin(), paar.end(), 0);
}

// Jedes Paar bekommt von allen den Platz seiner Stelle im Feld.
void werteNachStelle(TanzWertungen &tanz)
{
    for (std::size_t i = 0; i < tanz.size(); ++i)
        std::fill(tanz[i].begin(), tanz[i].end(), static_cast<int>(i) + 1);
}

// --- Lagen ohne weitere Angaben ---

void letzterTanzOffen(Veranstaltung &v)
{
    for (auto &zeile : endrunde(v).wertungen.back())
        std::fill(zeile.begin(), zeile.end(), 0);
}

void eineWertungFehlt(Veranstaltung &v) { endrunde(v).wertungen.at(0).at(0).at(0) = 0; }

void wertungNachgetragen(Veranstaltung &v)
{
    const Veranstaltung ganz = druckDemo();
    endrunde(v).wertungen = ganz.turniere.at(0).runden.back().wertungen;
}

void nurVorrunde(Veranstaltung &v)
{
    erstes(v).runden.resize(1);
    erstes(v).runden[0].schnitt = 0;
}

void nurVorrundeMitSchnitt(Veranstaltung &v)
{
    const int n = static_cast<int>(endrunde(v).startnummern.size());
    erstes(v).runden.resize(1);
    erstes(v).runden[0].schnitt = n;
}

void hoffnungsrunde(Veranstaltung &v)
{
    const Runde vr = erstes(v).runden.at(0);
    const Runde danach = druckDemo().turniere.at(0).runden.at(1);
    Runde hr = danach;
    hr.art = Rundenart::Zwischenrunde;
    hr.startnummern.clear();
    for (int x : vr.startnummern)
        if (std::find(danach.startnummern.begin(), danach.startnummern.end(), x) == danach.startnummern.end())
            hr.startnummern.push_back(x);
    erstes(v).runden = {vr, hr};
}

void rundeNachHoffnungsrunde(Veranstaltung &v)
{
    hoffnungsrunde(v);
    Runde folge = druckDemo().turniere.at(0).runden.at(1);
    folge.startnummern.push_back(endrunde(v).startnummern.at(0));
    erstes(v).runden.push_back(folge);
}

void teilePlatzEins(Veranstaltung &v)
{
    Runde &r = endrunde(v);
    if (r.wertungen.size() % 2 == 1) {
        r.taenze = effektiveTaenze(erstes(v), r);
        r.taenze.pop_back();
        r.wertungen.pop_back();
    }
    for (std::size_t d = 0; d < r.wertungen.size(); ++d)
        for (std::size_t i = 0; i < r.wertungen[d].size(); ++i)
            for (int &x : r.wertungen[d][i])
                x = i > 1 ? static_cast<int>(i) + 1 : (i + d) % 2 == 0 ? 1 : 2;
}

void stichrundeOffen(Veranstaltung &v)
{
    teilePlatzEins(v);
    Turnier &t = erstes(v);
    const Runde &r = endrunde(v);
    Stichrunde s;
    s.zweck = Stichrundenzweck::PlatzEins;
    s.nachRunde = static_cast<int>(t.runden.size()) - 1;
    s.startnummern = {r.startnummern.at(0), r.startnummern.at(1)};
    std::sort(s.startnummern.begin(), s.startnummern.end());
    s.platzVon = 1;
    s.platzBis = 2;
    s.freiePlaetze = 1;
    s.taenze = {t.taenze.at(0)};
    s.wertungsrichterIds = effektiveWertungsrichter(t, r);
    s.wertungen.assign(1, TanzWertungen(2, std::vector<int>(s.wertungsrichterIds.size(), 0)));
    t.stichrunden.push_back(s);
}

void stichrundeGewertet(Veranstaltung &v)
{
    for (std::size_t i = 0; i < 2; ++i)
        for (int &x : erstes(v).stichrunden.at(0).wertungen.at(0).at(i))
            x = static_cast<int>(i) + 1;
}

void disqualifikation(Veranstaltung &v)
{
    Runde &r = endrunde(v);
    Rundenausfall a;
    a.startnummer = r.startnummern.at(0);
    a.art = Ausfallart::Disqualifikation;
    r.ausfaelle.push_back(a);
    for (TanzWertungen &tanz : r.wertungen)
        for (std::size_t k = 0; k < tanz.at(0).size(); ++k) {
            for (std::size_t i = 1; i < tanz.size(); ++i)
                if (tanz[i][k] > tanz[0][k])
                    --tanz[i][k];
            tanz[0][k] = static_cast<int>(tanz.size());
        }
}

void ergebnisKorrigiert(Veranstaltung &v)
{
    for (TanzWertungen &tanz : endrunde(v).wertungen)
        std::swap(tanz.at(0), tanz.at(1));
}

void vereinsnameKorrigiert(Veranstaltung &v)
{
    for (Starter &x : v.starter)
        x.verein.name += " e. V.";
}

void startnummernGetauscht(Veranstaltung &v) { std::swap(erstes(v).meldungen.at(0).starterId, erstes(v).meldungen.at(1).starterId); }

void neuAusgelost(Veranstaltung &v)
{
    auto &g = erstes(v).runden.front().auslosung.gruppen.at(0);
    std::swap(g.at(0).front(), g.at(1).front());
}

// Zweite Endrunde aus den Übrigen der Vorrunde, vor der Endrunde getanzt.
void kleinesFinale(Veranstaltung &v)
{
    const std::vector<int> &weiter = endrunde(v).startnummern;
    Runde klein = endrunde(v);
    klein.startnummern.clear();
    for (int x : erstes(v).runden.front().startnummern)
        if (std::find(weiter.begin(), weiter.end(), x) == weiter.end())
            klein.startnummern.push_back(x);
    klein.feldAus.runde = 0;
    klein.feldAus.liste = Feldliste::Uebrige;
    for (TanzWertungen &tanz : klein.wertungen) {
        tanz.resize(klein.startnummern.size());
        werteNachStelle(tanz);
    }
    erstes(v).runden.insert(erstes(v).runden.end() - 1, klein);
}

void zehnTaenze(Veranstaltung &v)
{
    Runde &r = endrunde(v);
    const auto fuenf = r.wertungen;
    erstes(v).taenze = r.taenze = kZehn;
    for (std::size_t i = 0; r.wertungen.size() < kZehn.size(); ++i)
        r.wertungen.push_back(fuenf.at(i % fuenf.size()));
}

void langeNamen(Veranstaltung &v)
{
    for (Starter &s : v.starter) {
        s.partner.vorname = "Maximilian-Alexander";
        s.partner.nachname = "von Hohenberg-Schwarzenfeld";
        s.partnerin.vorname = "Annemarie-Charlotte";
        s.partnerin.nachname = "Müller-Lüdenscheidt";
        s.verein.name = "Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.";
    }
}

void sehrLangeNamen(Veranstaltung &v)
{
    for (Starter &s : v.starter) {
        s.partner = {"Maximilian-Alexander", "von der Hohenberg-Schwarzenfeld-Wittgenstein", "", ""};
        s.partnerin = {"Annemarie-Charlotte", "Müller-Lüdenscheidt-Obermusterhausen", "", ""};
    }
}

void eigeneKurznamen(Veranstaltung &v)
{
    for (Starter &s : v.starter)
        s.kurzname = s.art == StarterArt::Team ? "Blau-Weiß-Rot " + s.teamname.substr(s.teamname.size() - 1) : "Max und Annemarie";
}

void setzeHerkunft(Veranstaltung &v, bool wdsf)
{
    for (std::size_t i = 0; i < v.starter.size(); ++i) {
        v.starter[i].verein.nation = wdsf ? kNationen.at(static_cast<qsizetype>(i) % kNationen.size()).toStdString() : "GER";
        v.starter[i].verein.ltv = i % 2 ? "HTV" : "TBW";
    }
    for (Wertungsrichter &w : v.wertungsrichter)
        w.verein.nation = wdsf ? "SUI" : "GER";
}

void wdsfTurnier(Veranstaltung &v)
{
    erstes(v).zulassung = "WDSF Open";
    setzeHerkunft(v, true);
}

void dtvTurnier(Veranstaltung &v) { setzeHerkunft(v, false); }

void unbekannteNation(Veranstaltung &v)
{
    erstes(v).zulassung = "WDSF Open";
    for (Starter &s : v.starter)
        s.verein.nation = "XXX";
}

void zweiGruppen(Veranstaltung &v) // eine Einteilung für alle Tänze
{
    Runde &vr = erstes(v).runden.front();
    const auto mitte = vr.startnummern.begin() + static_cast<std::ptrdiff_t>(vr.startnummern.size() / 2);
    vr.auslosung = {};
    vr.auslosung.herkunft = Losherkunft::VonHand;
    vr.auslosung.jeTanz = false;
    vr.auslosung.gruppen = {{{vr.startnummern.begin(), mitte}, {mitte, vr.startnummern.end()}}};
}

void alleRollen(Veranstaltung &v) // auch Chairperson und Musik
{
    const auto neu = [&](int id, const char *funktion, const char *person) {
        Funktionaer f;
        f.id = id;
        f.funktion = funktion;
        f.name = person;
        v.funktionaere.push_back(f);
        return id;
    };
    erstes(v).rollen.chairmanId = neu(9501, "", "Chris Beispiel");
    erstes(v).rollen.musikIds = {neu(9502, "", "Robin Probe")};
}

void laeuftIn(Veranstaltung &v, int runde)
{
    erstes(v).ablauf.zustand = Ablaufzustand::Laeuft;
    erstes(v).ablauf.runde = runde;
}

void laeuftInVorrunde(Veranstaltung &v) { laeuftIn(v, 0); }
void laeuftInEndrunde(Veranstaltung &v) { laeuftIn(v, static_cast<int>(erstes(v).runden.size()) - 1); }

void absoluteWertungVollstaendig(Veranstaltung &v)
{
    Runde &r = endrunde(v);
    for (int d = 1; d < static_cast<int>(effektiveTaenze(erstes(v), r).size()); ++d)
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            for (int id : erstes(v).wertungsrichterIds)
                setzeAjsWertung(r.ajs, d, r.startnummern[i], id, 925 - static_cast<int>(i) * 25, 900 - static_cast<int>(i) * 25);
}

void punkteKorrigiert(Veranstaltung &v) { setzeAjsAbzug(endrunde(v).ajs, 1, endrunde(v).startnummern[1], 1000); }

Lageergebnis einfacheLage(Veranstaltung &v, const QString &name)
{
    static const std::vector<std::pair<QString, void (*)(Veranstaltung &)>> lagen = {
        {QStringLiteral("letzter Tanz offen"), letzterTanzOffen},
        {QStringLiteral("eine Wertung fehlt"), eineWertungFehlt},
        {QStringLiteral("Wertung nachgetragen"), wertungNachgetragen},
        {QStringLiteral("nur Vorrunde"), nurVorrunde},
        {QStringLiteral("nur Vorrunde, Schnitt vorbelegt"), nurVorrundeMitSchnitt},
        {QStringLiteral("nur Hoffnungsrunde angelegt"), hoffnungsrunde},
        {QStringLiteral("Runde nach der Hoffnungsrunde angelegt"), rundeNachHoffnungsrunde},
        {QStringLiteral("Platz 1 geteilt"), teilePlatzEins},
        {QStringLiteral("Stichrunde offen"), stichrundeOffen},
        {QStringLiteral("Stichrunde gewertet"), stichrundeGewertet},
        {QStringLiteral("Disqualifikation in der Endrunde"), disqualifikation},
        {QStringLiteral("Ergebnis korrigiert"), ergebnisKorrigiert},
        {QStringLiteral("Vereinsname korrigiert"), vereinsnameKorrigiert},
        {QStringLiteral("Startnummern getauscht"), startnummernGetauscht},
        {QStringLiteral("Vorrunde neu ausgelost"), neuAusgelost},
        {QStringLiteral("Kleines Finale"), kleinesFinale},
        {QStringLiteral("zehn Tänze"), zehnTaenze},
        {QStringLiteral("lange Namen"), langeNamen},
        {QStringLiteral("sehr lange Namen"), sehrLangeNamen},
        {QStringLiteral("eigene Kurznamen"), eigeneKurznamen},
        {QStringLiteral("WDSF-Turnier"), wdsfTurnier},
        {QStringLiteral("DTV-Turnier mit Landesverbänden"), dtvTurnier},
        {QStringLiteral("unbekannte Nation"), unbekannteNation},
        {QStringLiteral("Vorrunde in zwei Gruppen"), zweiGruppen},
        {QStringLiteral("alle Rollen besetzt"), alleRollen},
        {QStringLiteral("Turnier läuft in der Vorrunde"), laeuftInVorrunde},
        {QStringLiteral("Turnier läuft in der Endrunde"), laeuftInEndrunde},
        {QStringLiteral("absolute Wertung vollständig"), absoluteWertungVollstaendig},
        {QStringLiteral("Punkte korrigiert"), punkteKorrigiert},
    };
    const auto it = std::find_if(lagen.begin(), lagen.end(), [&name](const auto &x) { return x.first == name; });
    if (it == lagen.end())
        return Lageergebnis::Unbekannt;
    it->second(v);
    return Lageergebnis::Gestellt;
}

// --- „30 von 48 Paaren weiter“ ---

Lageergebnis schnittlage(Veranstaltung &v, const QString &name)
{
    static const QRegularExpression schnitt(QStringLiteral("^(\\d+) von (\\d+) Paaren weiter$"));
    const QRegularExpressionMatch treffer = schnitt.match(name);
    if (!treffer.hasMatch())
        return Lageergebnis::Unbekannt;
    const std::size_t weiter = treffer.captured(1).toUInt();
    const int alle = treffer.captured(2).toInt();
    Turnier &t = erstes(v);
    Runde vr = t.runden.front(), zr = vr;
    const Starter muster = v.starter.at(0);
    const Meldung vorlage = t.meldungen.at(0);
    v.starter.clear();
    t.meldungen.clear();
    vr.startnummern.clear();
    for (int i = 0; i < alle; ++i) {
        Starter s = muster;
        s.id = 500 + i;
        s.partner.nachname = "Muster" + std::to_string(i + 1);
        v.starter.push_back(s);
        Meldung m = vorlage;
        m.starterId = s.id;
        m.startnummer = 141 + i;
        t.meldungen.push_back(m);
        vr.startnummern.push_back(m.startnummer);
    }
    for (TanzWertungen &tanz : vr.wertungen) {
        const std::size_t wr = tanz.at(0).size();
        tanz.assign(static_cast<std::size_t>(alle), std::vector<int>(wr, 0));
        for (std::size_t i = 0; i < weiter; ++i)
            std::fill(tanz[i].begin(), tanz[i].end(), 1);
    }
    vr.auslosung = {};
    vr.zuQualifizieren = static_cast<int>(weiter);
    zr.art = Rundenart::Zwischenrunde;
    zr.startnummern.assign(vr.startnummern.begin(), vr.startnummern.begin() + static_cast<std::ptrdiff_t>(weiter));
    zr.wertungen.clear();
    zr.erfassteZettel.clear();
    zr.auslosung = {};
    t.runden = {vr, zr};
    return Lageergebnis::Gestellt;
}

// --- „Ablauf: …“, geführter Ablauf an einem Schritt ---

// Das erste Turnier bleibt, wie es war; dahinter läuft ein zweites.
void naechstesTurnier(Veranstaltung &v, const Turnierablauf &vorher)
{
    erstes(v).ablauf = vorher;
    Turnier x = erstes(v);
    x.id = 7777;
    x.titel = "Hauptgruppe B Standard";
    x.stichrunden.clear();
    x.runden.resize(1);
    leere(x.runden[0]);
    x.ablauf = {};
    x.ablauf.zustand = Ablaufzustand::Laeuft;
    x.ablauf.schritt = Ablaufschritt::Wertung;
    x.ablauf.runde = 0;
    v.turniere.push_back(x);
}

// Schritte, die das Turnier abschließen oder wieder öffnen.
bool abschlussschritt(Turnier &t, const QString &schritt, const QDateTime &jetzt)
{
    const auto text = [](const QDateTime &z) { return z.toString(Qt::ISODate).toStdString(); };
    Turnierablauf &a = t.ablauf;
    if (schritt == QStringLiteral("Turnier abgeschlossen") || schritt == QStringLiteral("vor einer Stunde abgeschlossen")) {
        a.ende = text(jetzt.addSecs(schritt.startsWith(QLatin1Char('v')) ? -3600 : -5));
        schliesseTurnierAb(t, a.ende);
        vermerke(t, a.ende, "Abschluss", "Turnier abgeschlossen.");
    } else if (schritt == QStringLiteral("nach Korrektur neu abgeschlossen")) { // das alte Ende bleibt stehen
        a.ende = text(jetzt.addSecs(-3600));
        oeffneTurnierWieder(t, text(jetzt), "Platz berichtigt");
        schliesseTurnierAb(t, text(jetzt));
        vermerke(t, text(jetzt), "Abschluss", "Turnier abgeschlossen.");
    } else if (schritt == QStringLiteral("wieder geöffnet")) {
        oeffneTurnierWieder(t, text(jetzt), "Platz berichtigt");
    } else {
        return false;
    }
    return true;
}

Lageergebnis ablauflage(Veranstaltung &v, const QString &name, const QDateTime &jetzt, QString *grund)
{
    if (!name.startsWith(QStringLiteral("Ablauf: ")))
        return Lageergebnis::Unbekannt;
    Turnier &t = erstes(v);
    Turnierablauf &a = t.ablauf;
    const Turnierablauf vorher = a;
    laeuftInEndrunde(v);
    const QString schritt = name.mid(8);
    if (schritt == QStringLiteral("Check-in")) {
        a.schritt = Ablaufschritt::Checkin;
        a.runde = -1;
    } else if (schritt == QStringLiteral("Vorrunde wird gewertet")) {
        a.schritt = Ablaufschritt::Wertung;
        a.runde = 0;
        t.runden.resize(1);
        leere(t.runden[0]);
    } else if (schritt == QStringLiteral("zurück an der Vorrunde")) {
        a.schritt = Ablaufschritt::Wertung;
        a.runde = 0;
    } else if (schritt == QStringLiteral("Qualifikation der Vorrunde")) {
        a.schritt = Ablaufschritt::Qualifikation;
        a.runde = 0;
    } else if (schritt == QStringLiteral("Endrunde angelegt")) {
        a.schritt = Ablaufschritt::Rundenermittlung;
    } else if (schritt == QStringLiteral("Endrunde wird gewertet")) {
        a.schritt = Ablaufschritt::Wertung;
    } else if (schritt == QStringLiteral("Endrunde ausgewertet")) {
        a.schritt = Ablaufschritt::Endrundenergebnis;
    } else if (schritt == QStringLiteral("nächstes Turnier wird gewertet")) {
        naechstesTurnier(v, vorher);
    } else if (!abschlussschritt(t, schritt, jetzt)) {
        return abgelehnt(QStringLiteral("Unbekannter Schritt „%1“.").arg(schritt), grund);
    }
    return Lageergebnis::Gestellt;
}

// --- Zeitplan: heute, erster Block begonnen vor fünf Minuten ---

void zeitplanEntwurf(Veranstaltung &v, const QDateTime &jetzt)
{
    const std::string tag = jetzt.date().toString(Qt::ISODate).toStdString();
    for (Turnier &x : v.turniere) {
        x.datum = tag;
        x.uhrzeit.clear();
        if (!x.runden.empty()) {
            x.runden.resize(1);
            x.runden.front().wertungen.clear();
            x.runden.front().erfassteZettel.clear();
        }
        x.ablauf = {};
    }
    Zeitplanposition show;
    show.art = Positionsart::FreierBlock;
    show.titel = "Show";
    show.dauer = 900;
    fuegePositionEin(v, show, tag, 1, 0);
    for (const Turnier &x : std::vector<Turnier>(v.turniere))
        planeTurnierEin(v, x.id, tag, 1);
    zeitplantag(v.zeitplan, tag, 1).beginn = jetzt.addSecs(-600).time().toString(QStringLiteral("HH:mm")).toStdString();
}

Lageergebnis zeitplanlage(Veranstaltung &v, const QString &name, const QDateTime &jetzt)
{
    if (name == QLatin1String("Zeitplan im Entwurf")) {
        zeitplanEntwurf(v, jetzt);
        return Lageergebnis::Gestellt;
    }
    if (name != QStringLiteral("Zeitplan veröffentlicht"))
        return Lageergebnis::Unbekannt;
    const auto text = [](const QDateTime &z) { return z.toString(Qt::ISODate).left(19).toStdString(); };
    const std::string tag = jetzt.date().toString(Qt::ISODate).toStdString();
    veroeffentlicheZeitplan(v, text(jetzt.addDays(-1)));
    startePosition(v, zeitplantag(v.zeitplan, tag, 1).positionen.at(0).id, text(jetzt.addSecs(-300)));
    return Lageergebnis::Gestellt;
}

// --- Absolute Wertung: Tanz 1 ganz, im zweiten drei Paare ---

// Jeder Wert nur einmal je Wertungsrichter und Kriterium, Richter 1 bis 4 sehen Paar 2 vorn.
void werteMitSkating(const Turnier &t, Runde &r)
{
    const auto setze = [&](int tanz, std::size_t paar) {
        for (std::size_t w = 0; w < t.wertungsrichterIds.size(); ++w) {
            const std::size_t platz = w < 4 && paar < 2 ? 1 - paar : paar;
            std::vector<int> werte;
            for (std::size_t k = 0; k < ajsSpalten(r.ajs, tanz).size(); ++k)
                werte.push_back(900 - 20 * static_cast<int>(platz) - 10 * static_cast<int>(k));
            setzeAjsWerte(r.ajs, tanz, r.startnummern[paar], t.wertungsrichterIds[w], werte);
        }
    };
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        setze(0, i);
    for (std::size_t i = 0; i < 3; ++i)
        setze(1, i);
}

void werteAbsolut(const Turnier &t, Runde &r, bool zehn)
{
    const auto werte = [&](int tanz, std::size_t paar) {
        for (std::size_t w = 0; w < t.wertungsrichterIds.size(); ++w) {
            const int x = 925 - static_cast<int>(paar) * 25 + (static_cast<int>(w + paar) + tanz) % 3 * 25;
            setzeAjsWertung(r.ajs, tanz, r.startnummern[paar], t.wertungsrichterIds[w], x, x - 25);
        }
    };
    const int ganz = zehn ? 9 : 1;
    for (int d = 0; d < ganz; ++d)
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            werte(d, i);
    if (!zehn)
        for (std::size_t i = 0; i < 3; ++i)
            werte(1, i);
}

Lageergebnis ajsLage(Veranstaltung &v, const QString &name, QString *grund)
{
    const bool zehn = name == QStringLiteral("absolute Wertung über zehn Tänze");
    const std::string fassung = name == QLatin1String("AJS 24") ? "24" : "3.0";
    if (!zehn && fassung != "24" && name != QLatin1String("absolute Wertung"))
        return Lageergebnis::Unbekannt;
    meldeMitgelieferteRegelwerkeAn();
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    if (!wdsf)
        return abgelehnt(QStringLiteral("Regelwerk WDSF 2027 fehlt."), grund);
    Turnier &t = erstes(v);
    t.wertungsrichterIds.clear();
    for (int i = 0; i < (fassung == "3.0" ? 10 : 9); ++i) {
        Wertungsrichter x;
        x.id = 9000 + i;
        x.kennung = std::string(1, static_cast<char>('A' + i));
        v.wertungsrichter.push_back(x);
        t.wertungsrichterIds.push_back(x.id);
    }
    Runde &r = endrunde(v);
    r.wertungen.clear();
    r.erfassteZettel.clear();
    r.wertungsrichterIds.clear();
    if (zehn)
        t.taenze = r.taenze = kZehn;
    std::string f;
    if (!stelleRundeAufAjsUm(t, static_cast<int>(t.runden.size()) - 1, *wdsf, &f, fassung))
        return abgelehnt(QString::fromStdString(f), grund);
    if (ajsMitSkating(r.ajs.regeln)) {
        werteMitSkating(t, r);
    } else {
        r.ajs.toleranz = 120;
        werteAbsolut(t, r, zehn);
    }
    return Lageergebnis::Gestellt;
}

// --- Formationen ---

Lageergebnis formationsnamen(Veranstaltung &v, const QString &name)
{
    const bool musik = name.startsWith(QLatin1String("Formation mit Musik und Trainer"));
    if (!musik && !name.endsWith(QLatin1String("Formation lange Namen"))) // auch „WDSF-…“
        return Lageergebnis::Unbekannt;
    for (Starter &x : v.starter) {
        if (x.art != StarterArt::Team || x.id <= 9200)
            continue;
        if (musik) {
            x.musikthema = name.endsWith(QLatin1String("Text")) ? "Eine Reise durch vierzig Jahre Filmmusik aus aller Welt" : "Tanz der Beispiele";
            x.trainer = "Alex Beispiel, Kim Muster";
        } else {
            x.verein.name = "Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.";
            x.teamname = x.verein.name + " " + static_cast<char>('A' + x.id - 9201);
        }
    }
    return Lageergebnis::Gestellt;
}

// Macht aus dem ersten Turnier eines mit acht Formationen, noch ohne Runde.
// `herkunft` trägt am Verein Nation oder Landesverband ein.
void legeFormationenAn(Veranstaltung &v, int richter, void (*herkunft)(Verein &, int nr))
{
    Turnier &x = erstes(v);
    x.wettbewerbsart = "Formation";
    x.turnierart = "Latein";
    x.taenze = {"Vortrag"};
    x.runden.clear();
    x.stichrunden.clear();
    x.meldungen.clear();
    x.wertungsrichterIds.clear();
    for (int i = 0; i < richter; ++i) {
        Wertungsrichter w;
        w.id = 9100 + i;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = "Beispiel " + w.kennung;
        v.wertungsrichter.push_back(w);
        x.wertungsrichterIds.push_back(w.id);
    }
    for (int nr = 1; nr <= 8; ++nr) {
        Starter s;
        s.id = 9200 + nr;
        s.art = StarterArt::Team;
        s.verein.name = "TSC Beispielstadt " + std::to_string(nr);
        herkunft(s.verein, nr);
        s.teamname = s.verein.name + " A";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = nr;
        m.anwesenheit = Anwesenheit::Anwesend;
        x.meldungen.push_back(m);
    }
}

// Die ersten `bis` der Startfolge; gewertet wird, wer schon getanzt hat.
void werteWdsfFormation(Turnier &x, int ri, std::size_t bis)
{
    Runde &r = x.runden.at(static_cast<std::size_t>(ri));
    const std::vector<int> folge = startfolge(x, r);
    for (std::size_t i = 0; i < std::min(bis, folge.size()); ++i)
        for (std::size_t w = 0; w < x.wertungsrichterIds.size(); ++w) {
            const int p = 950 - folge[i] * 25 + static_cast<int>(w % 3) * 25;
            setzeAjsWertung(r.ajs, 0, folge[i], x.wertungsrichterIds[w], p, p - 25);
        }
}

// Weltmeisterschaft mit acht Formationen, absolute Wertung in allen Runden.
// Erste und zweite Runde gewertet, im Finale drei von sechs, dann alle.
Lageergebnis wdsfFormation(Veranstaltung &v, const QString &name, QString *grund)
{
    if (!name.startsWith(QLatin1String("WDSF-Formation")))
        return Lageergebnis::Unbekannt;
    Turnier &x = erstes(v);
    if (name != QLatin1String("WDSF-Formation")) {
        werteWdsfFormation(x, 2, 99);
        return Lageergebnis::Gestellt;
    }
    meldeMitgelieferteRegelwerkeAn();
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    v.regelwerk.wdsf = "2027";
    x.turnierform = "WDSF WM";
    x.titel = "World Championship Formation Latin";
    x.startgruppe = "Adult";
    x.startklasse.clear();
    x.datum = "2027-12-04";
    legeFormationenAn(v, 10, [](Verein &verein, int nr) { verein.nation = kNationen.at((nr - 1) % kNationen.size()).toStdString(); });
    std::string f = "Regelwerk WDSF 2027 fehlt.";
    for (int ri = 0; ri < 3; ++ri) {
        const bool ok = wdsf && (ri == 0 ? legeErsteRundeAn(x, true, *wdsf, &f)
                                         : legeFolgerundeNachAjsAn(x, ri - 1, ri == 1 ? 8 : 6, Rundenart::Endrunde, *wdsf, &f));
        if (!ok)
            return abgelehnt(QString::fromStdString(f), grund);
        x.runden.back().ajs.toleranz = ri == 0 ? 150 : ri == 1 ? 120 : 80;
        loseStartfolge(x, ri, 4720u + static_cast<unsigned>(ri), "2027-12-04T18:00:00");
        werteWdsfFormation(x, ri, ri == 2 ? 3 : 99);
    }
    return Lageergebnis::Gestellt;
}

Lageergebnis formationVorrunde(Veranstaltung &v, const Regelwerk *tso, QString *grund)
{
    Turnier &x = erstes(v);
    v.regelwerk.tso = "2027"; // Formation steht erst in dieser Fassung
    x.turnierform = "LT";
    x.titel = "Regionalliga Süd Latein";
    x.startgruppe = "Hauptgruppe";
    x.startklasse = "Regionalliga";
    x.datum = "2027-03-06";
    legeFormationenAn(v, 6, [](Verein &verein, int nr) { verein.ltv = nr % 2 ? "Bayern" : "TBW"; });
    std::string f = "Regelwerk DTV 2027 fehlt.";
    if (!tso || !legeErsteRundeAn(x, true, *tso, &f))
        return abgelehnt(QString::fromStdString(f), grund);
    loseStartfolge(x, 0, 4711, "2027-03-06T18:00:00");
    return Lageergebnis::Gestellt;
}

// Fünf von acht mit der Mehrheit der Kreuze.
Lageergebnis formationFinals(Turnier &x, const Regelwerk *tso, QString *grund)
{
    const int kreuze[] = {6, 6, 5, 4, 4, 3, 1, 1};
    for (std::size_t s = 0; s < 8; ++s)
        for (std::size_t w = 0; w < 6; ++w)
            x.runden[0].wertungen[0][s][w] = static_cast<int>(w) < kreuze[s] ? 1 : 0;
    std::string f = "Regelwerk DTV 2027 fehlt.";
    if (!tso || !legeNaechsteRundeAn(x, 0, 5, Rundenart::Endrunde, *tso, &f))
        return abgelehnt(QString::fromStdString(f), grund);
    loseStartfolge(x, 1, 4712, "2027-03-06T20:00:00");
    loseStartfolge(x, 2, 4713, "2027-03-06T20:30:00");
    return Lageergebnis::Gestellt;
}

// Ligaturnier mit acht Formationen.
Lageergebnis dtvFormation(Veranstaltung &v, const QString &name, QString *grund)
{
    if (!name.startsWith(QLatin1String("Formation")))
        return Lageergebnis::Unbekannt;
    meldeMitgelieferteRegelwerkeAn();
    const Regelwerk *tso = findeRegelwerk(Verband::DTV, "2027");
    Turnier &x = erstes(v);
    if (name == QLatin1String("Formation Vorrunde"))
        return formationVorrunde(v, tso, grund);
    if (name == QLatin1String("Formation Finals"))
        return formationFinals(x, tso, grund);
    if (name == QStringLiteral("Formation Großes Finale begonnen")) { // zwei von fünf gewertet
        Runde &r = x.runden.at(2);
        const std::vector<int> folge = startfolge(x, r);
        for (std::size_t s = 0; s < r.startnummern.size(); ++s)
            if (r.startnummern[s] == folge.at(0) || r.startnummern[s] == folge.at(1))
                std::fill(r.wertungen[0][s].begin(), r.wertungen[0][s].end(), static_cast<int>(s) + 1);
        return Lageergebnis::Gestellt;
    }
    // Kleines Finale gewertet, danach „Formation gewertet“ auch das Große.
    werteNachStelle(x.runden.at(name == QLatin1String("Formation gewertet") ? 2 : 1).wertungen[0]);
    return Lageergebnis::Gestellt;
}

} // namespace

bool stelleVideolage(Veranstaltung &v, const QString &name, const QDateTime &jetzt, QString *grund)
{
    Lageergebnis e = einfacheLage(v, name);
    if (e == Lageergebnis::Unbekannt)
        e = schnittlage(v, name);
    if (e == Lageergebnis::Unbekannt)
        e = ablauflage(v, name, jetzt, grund);
    if (e == Lageergebnis::Unbekannt)
        e = zeitplanlage(v, name, jetzt);
    if (e == Lageergebnis::Unbekannt)
        e = ajsLage(v, name, grund);
    // Die Namen vor den beiden Turnieren: „WDSF-Formation lange Namen“ beginnt wie eine WDSF-Formation.
    if (e == Lageergebnis::Unbekannt)
        e = formationsnamen(v, name);
    if (e == Lageergebnis::Unbekannt)
        e = wdsfFormation(v, name, grund);
    if (e == Lageergebnis::Unbekannt)
        e = dtvFormation(v, name, grund);
    if (e == Lageergebnis::Unbekannt)
        *grund = QStringLiteral("Unbekannte Lage „%1“.").arg(name);
    return e == Lageergebnis::Gestellt;
}

} // namespace tz
