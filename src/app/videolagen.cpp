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
#include <vector>

namespace tz {

namespace {

const QStringList kNationen = {QStringLiteral("ITA"), QStringLiteral("GER"), QStringLiteral("POL"), QStringLiteral("SUI"), QStringLiteral("DEN"),
                               QStringLiteral("LTU"), QStringLiteral("NEP"), QStringLiteral("JPN"), QStringLiteral("UKR")};
const std::vector<std::string> kZehn = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep",
                                        "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};

// Endrunde auf absolute Wertung: Tanz 1 ganz, im zweiten drei Paare.
bool ajs(Veranstaltung &v, bool zehn, QString *grund, const std::string &fassung = "3.0")
{
    const auto t = [&v]() -> Turnier & { return v.turniere.at(0); };
    const auto endrunde = [&]() -> Runde & { return t().runden.back(); };
    meldeMitgelieferteRegelwerkeAn();
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    if (!wdsf) {
        *grund = QStringLiteral("Regelwerk WDSF 2027 fehlt.");
        return false;
    }
    t().wertungsrichterIds.clear();
    for (int i = 0; i < (fassung == "3.0" ? 10 : 9); ++i) {
        Wertungsrichter x;
        x.id = 9000 + i;
        x.kennung = std::string(1, static_cast<char>('A' + i));
        v.wertungsrichter.push_back(x);
        t().wertungsrichterIds.push_back(x.id);
    }
    Runde &r = endrunde();
    r.wertungen.clear();
    r.erfassteZettel.clear();
    r.wertungsrichterIds.clear();
    if (zehn)
        t().taenze = r.taenze = kZehn;
    std::string f;
    if (!stelleRundeAufAjsUm(t(), static_cast<int>(t().runden.size()) - 1, *wdsf, &f, fassung)) {
        *grund = QString::fromStdString(f);
        return false;
    }
    if (ajsMitSkating(r.ajs.regeln)) { // jeder Wert nur einmal je Wertungsrichter und Kriterium, Richter 1 bis 4 sehen Paar 2 vorn
        const auto setze = [&](int tanz, std::size_t paar) {
            for (std::size_t w = 0; w < t().wertungsrichterIds.size(); ++w) {
                const std::size_t platz = w < 4 && paar < 2 ? 1 - paar : paar;
                std::vector<int> werte;
                for (std::size_t k = 0; k < ajsSpalten(r.ajs, tanz).size(); ++k)
                    werte.push_back(900 - 20 * static_cast<int>(platz) - 10 * static_cast<int>(k));
                setzeAjsWerte(r.ajs, tanz, r.startnummern[paar], t().wertungsrichterIds[w], werte);
            }
        };
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            setze(0, i);
        for (std::size_t i = 0; i < 3; ++i)
            setze(1, i);
        return true;
    }
    r.ajs.toleranz = 120;
    const auto werte = [&](int tanz, std::size_t paar) {
        for (std::size_t w = 0; w < t().wertungsrichterIds.size(); ++w) {
            const int x = 925 - static_cast<int>(paar) * 25 + (static_cast<int>(w + paar) + tanz) % 3 * 25;
            setzeAjsWertung(r.ajs, tanz, r.startnummern[paar], t().wertungsrichterIds[w], x, x - 25);
        }
    };
    const int ganz = zehn ? 9 : 1;
    for (int d = 0; d < ganz; ++d)
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            werte(d, i);
    if (!zehn)
        for (std::size_t i = 0; i < 3; ++i)
            werte(1, i);
    return true;
}

} // namespace

bool stelleVideolage(Veranstaltung &v, const QString &name, const QDateTime &jetzt, QString *grund)
{
    const auto t = [&v]() -> Turnier & { return v.turniere.at(0); };
    const auto endrunde = [&]() -> Runde & { return t().runden.back(); };
    const auto teilePlatzEins = [&] {
        Runde &r = endrunde();
        if (r.wertungen.size() % 2 == 1) {
            r.taenze = effektiveTaenze(t(), r);
            r.taenze.pop_back();
            r.wertungen.pop_back();
        }
        for (std::size_t d = 0; d < r.wertungen.size(); ++d)
            for (std::size_t i = 0; i < r.wertungen[d].size(); ++i)
                for (int &x : r.wertungen[d][i])
                    x = i > 1 ? static_cast<int>(i) + 1 : (i + d) % 2 == 0 ? 1 : 2;
    };
    if (name == QLatin1String("letzter Tanz offen")) {
        for (auto &zeile : endrunde().wertungen.back())
            std::fill(zeile.begin(), zeile.end(), 0);
    } else if (name == QLatin1String("eine Wertung fehlt")) {
        endrunde().wertungen.at(0).at(0).at(0) = 0;
    } else if (name == QLatin1String("Wertung nachgetragen")) {
        const Veranstaltung ganz = druckDemo();
        endrunde().wertungen = ganz.turniere.at(0).runden.back().wertungen;
    } else if (name == QLatin1String("nur Vorrunde") || name == QLatin1String("nur Vorrunde, Schnitt vorbelegt")) {
        const int n = static_cast<int>(endrunde().startnummern.size());
        t().runden.resize(1);
        t().runden[0].schnitt = name.endsWith(QLatin1String("vorbelegt")) ? n : 0;
    } else if (name == QLatin1String("nur Hoffnungsrunde angelegt") || name == QLatin1String("Runde nach der Hoffnungsrunde angelegt")) {
        const Runde vr = t().runden.at(0);
        const Runde danach = druckDemo().turniere.at(0).runden.at(1);
        Runde hr = danach;
        hr.art = Rundenart::Zwischenrunde;
        hr.startnummern.clear();
        for (int x : vr.startnummern)
            if (std::find(danach.startnummern.begin(), danach.startnummern.end(), x) == danach.startnummern.end())
                hr.startnummern.push_back(x);
        t().runden = {vr, hr};
        if (name.startsWith(QLatin1String("Runde nach"))) {
            Runde folge = danach;
            folge.startnummern.push_back(hr.startnummern.at(0));
            t().runden.push_back(folge);
        }
    } else if (name == QLatin1String("Platz 1 geteilt")) {
        teilePlatzEins();
    } else if (name == QLatin1String("Stichrunde offen")) {
        teilePlatzEins();
        const Runde &r = endrunde();
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.nachRunde = static_cast<int>(t().runden.size()) - 1;
        s.startnummern = {r.startnummern.at(0), r.startnummern.at(1)};
        std::sort(s.startnummern.begin(), s.startnummern.end());
        s.platzVon = 1;
        s.platzBis = 2;
        s.freiePlaetze = 1;
        s.taenze = {t().taenze.at(0)};
        s.wertungsrichterIds = effektiveWertungsrichter(t(), r);
        s.wertungen.assign(1, TanzWertungen(2, std::vector<int>(s.wertungsrichterIds.size(), 0)));
        t().stichrunden.push_back(s);
    } else if (name == QLatin1String("Stichrunde gewertet")) {
        for (std::size_t i = 0; i < 2; ++i)
            for (int &x : t().stichrunden.at(0).wertungen.at(0).at(i))
                x = static_cast<int>(i) + 1;
    } else if (name == QLatin1String("Disqualifikation in der Endrunde")) {
        Runde &r = endrunde();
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
    } else if (name == QLatin1String("Ergebnis korrigiert")) {
        for (TanzWertungen &tanz : endrunde().wertungen)
            std::swap(tanz.at(0), tanz.at(1));
    } else if (name == QLatin1String("Vereinsname korrigiert")) {
        for (Starter &x : v.starter)
            x.verein.name += " e. V.";
    } else if (name == QLatin1String("Startnummern getauscht")) {
        std::swap(t().meldungen.at(0).starterId, t().meldungen.at(1).starterId);
    } else if (name == QLatin1String("Vorrunde neu ausgelost")) {
        auto &g = t().runden.front().auslosung.gruppen.at(0);
        std::swap(g.at(0).front(), g.at(1).front());
    } else if (name == QLatin1String("Kleines Finale")) {
        // Zweite Endrunde aus den Übrigen der Vorrunde, vor der Endrunde getanzt.
        Runde klein = endrunde();
        klein.startnummern.clear();
        for (int x : t().runden.front().startnummern)
            if (std::find(endrunde().startnummern.begin(), endrunde().startnummern.end(), x) == endrunde().startnummern.end())
                klein.startnummern.push_back(x);
        klein.feldAus.runde = 0;
        klein.feldAus.liste = Feldliste::Uebrige;
        for (TanzWertungen &tanz : klein.wertungen) {
            tanz.resize(klein.startnummern.size());
            for (std::size_t i = 0; i < tanz.size(); ++i)
                std::fill(tanz[i].begin(), tanz[i].end(), static_cast<int>(i) + 1);
        }
        t().runden.insert(t().runden.end() - 1, klein);
    } else if (name == QStringLiteral("zehn Tänze")) {
        Runde &r = endrunde();
        const auto fuenf = r.wertungen;
        t().taenze = r.taenze = kZehn;
        for (std::size_t i = 0; r.wertungen.size() < kZehn.size(); ++i)
            r.wertungen.push_back(fuenf.at(i % fuenf.size()));
    } else if (name == QLatin1String("lange Namen")) {
        for (Starter &s : v.starter) {
            s.partner.vorname = "Maximilian-Alexander";
            s.partner.nachname = "von Hohenberg-Schwarzenfeld";
            s.partnerin.vorname = "Annemarie-Charlotte";
            s.partnerin.nachname = "Müller-Lüdenscheidt";
            s.verein.name = "Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.";
        }
    } else if (name == QLatin1String("sehr lange Namen")) {
        for (Starter &s : v.starter) {
            s.partner = {"Maximilian-Alexander", "von der Hohenberg-Schwarzenfeld-Wittgenstein", "", ""};
            s.partnerin = {"Annemarie-Charlotte", "Müller-Lüdenscheidt-Obermusterhausen", "", ""};
        }
    } else if (name == QLatin1String("eigene Kurznamen")) {
        for (Starter &s : v.starter)
            s.kurzname = s.art == StarterArt::Team ? "Blau-Weiß-Rot " + s.teamname.substr(s.teamname.size() - 1) : "Max und Annemarie";
    } else if (name == QLatin1String("WDSF-Turnier") || name == QStringLiteral("DTV-Turnier mit Landesverbänden")) {
        const bool wdsf = name.startsWith(QLatin1String("WDSF"));
        if (wdsf)
            t().zulassung = "WDSF Open";
        for (std::size_t i = 0; i < v.starter.size(); ++i) {
            v.starter[i].verein.nation = wdsf ? kNationen.at(static_cast<qsizetype>(i) % kNationen.size()).toStdString() : "GER";
            v.starter[i].verein.ltv = i % 2 ? "HTV" : "TBW";
        }
        for (Wertungsrichter &w : v.wertungsrichter)
            w.verein.nation = wdsf ? "SUI" : "GER";
    } else if (name == QLatin1String("unbekannte Nation")) {
        t().zulassung = "WDSF Open";
        for (Starter &s : v.starter)
            s.verein.nation = "XXX";
    } else if (static const QRegularExpression schnitt(QStringLiteral("^(\\d+) von (\\d+) Paaren weiter$")); schnitt.match(name).hasMatch()) {
        const std::size_t weiter = schnitt.match(name).captured(1).toUInt();
        const int alle = schnitt.match(name).captured(2).toInt();
        Runde vr = t().runden.front(), zr = vr;
        const Starter muster = v.starter.at(0);
        const Meldung vorlage = t().meldungen.at(0);
        v.starter.clear();
        t().meldungen.clear();
        vr.startnummern.clear();
        for (int i = 0; i < alle; ++i) {
            Starter s = muster;
            s.id = 500 + i;
            s.partner.nachname = "Muster" + std::to_string(i + 1);
            v.starter.push_back(s);
            Meldung m = vorlage;
            m.starterId = s.id;
            m.startnummer = 141 + i;
            t().meldungen.push_back(m);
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
        t().runden = {vr, zr};
    } else if (name == QStringLiteral("Vorrunde in zwei Gruppen")) { // eine Einteilung für alle Tänze
        Runde &vr = t().runden.front();
        const auto mitte = vr.startnummern.begin() + static_cast<std::ptrdiff_t>(vr.startnummern.size() / 2);
        vr.auslosung = {};
        vr.auslosung.herkunft = Losherkunft::VonHand;
        vr.auslosung.jeTanz = false;
        vr.auslosung.gruppen = {{{vr.startnummern.begin(), mitte}, {mitte, vr.startnummern.end()}}};
    } else if (name == QStringLiteral("alle Rollen besetzt")) { // auch Chairperson und Musik
        const auto neu = [&](int id, const char *funktion, const char *person) {
            Funktionaer f;
            f.id = id;
            f.funktion = funktion;
            f.name = person;
            v.funktionaere.push_back(f);
            return id;
        };
        t().rollen.chairmanId = neu(9501, "", "Chris Beispiel");
        t().rollen.musikIds = {neu(9502, "", "Robin Probe")};
    } else if (name == QStringLiteral("Turnier läuft in der Vorrunde") || name == QStringLiteral("Turnier läuft in der Endrunde")) {
        t().ablauf.zustand = Ablaufzustand::Laeuft;
        t().ablauf.runde = name.endsWith(QLatin1String("Vorrunde")) ? 0 : static_cast<int>(t().runden.size()) - 1;
    } else if (name.startsWith(QStringLiteral("Ablauf: "))) { // geführter Ablauf an einem Schritt
        Turnierablauf &a = t().ablauf;
        const Turnierablauf vorher = a;
        a.zustand = Ablaufzustand::Laeuft;
        a.runde = static_cast<int>(t().runden.size()) - 1;
        const QString schritt = name.mid(8);
        if (schritt == QStringLiteral("Check-in")) {
            a.schritt = Ablaufschritt::Checkin;
            a.runde = -1;
        } else if (schritt == QStringLiteral("Vorrunde wird gewertet")) {
            a.schritt = Ablaufschritt::Wertung;
            a.runde = 0;
            t().runden.resize(1);
            for (auto &tanz : t().runden[0].wertungen)
                for (auto &paar : tanz)
                    std::fill(paar.begin(), paar.end(), 0);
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
        } else if (schritt == QStringLiteral("Turnier abgeschlossen") || schritt == QStringLiteral("vor einer Stunde abgeschlossen")) {
            a.ende = jetzt.addSecs(schritt.startsWith(QLatin1Char('v')) ? -3600 : -5).toString(Qt::ISODate).toStdString();
            schliesseTurnierAb(t(), a.ende);
            vermerke(t(), a.ende, "Abschluss", "Turnier abgeschlossen.");
        } else if (schritt == QStringLiteral("nach Korrektur neu abgeschlossen")) { // das alte Ende bleibt stehen
            a.ende = jetzt.addSecs(-3600).toString(Qt::ISODate).toStdString();
            const std::string zeit = jetzt.toString(Qt::ISODate).toStdString();
            oeffneTurnierWieder(t(), zeit, "Platz berichtigt");
            schliesseTurnierAb(t(), zeit);
            vermerke(t(), zeit, "Abschluss", "Turnier abgeschlossen.");
        } else if (schritt == QStringLiteral("wieder geöffnet")) {
            oeffneTurnierWieder(t(), jetzt.toString(Qt::ISODate).toStdString(), "Platz berichtigt");
        } else if (schritt == QStringLiteral("nächstes Turnier wird gewertet")) { // das erste bleibt, wie es war
            a = vorher;
            Turnier x = t();
            x.id = 7777;
            x.titel = "Hauptgruppe B Standard";
            x.stichrunden.clear();
            x.runden.resize(1);
            for (auto &tanz : x.runden[0].wertungen)
                for (auto &paar : tanz)
                    std::fill(paar.begin(), paar.end(), 0);
            x.ablauf = {};
            x.ablauf.zustand = Ablaufzustand::Laeuft;
            x.ablauf.schritt = Ablaufschritt::Wertung;
            x.ablauf.runde = 0;
            v.turniere.push_back(x);
        } else {
            *grund = QStringLiteral("Unbekannter Schritt „%1“.").arg(schritt);
            return false;
        }
    } else if (name == QLatin1String("Zeitplan im Entwurf") || name == QStringLiteral("Zeitplan veröffentlicht")) {
        // Heute, erster Block begonnen vor fünf Minuten.
        const std::string tag = jetzt.date().toString(Qt::ISODate).toStdString();
        if (name.endsWith(QLatin1String("Entwurf"))) {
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
        } else {
            veroeffentlicheZeitplan(v, jetzt.addDays(-1).toString(Qt::ISODate).left(19).toStdString());
            startePosition(v, zeitplantag(v.zeitplan, tag, 1).positionen.at(0).id, jetzt.addSecs(-300).toString(Qt::ISODate).left(19).toStdString());
        }
    } else if (name == QLatin1String("absolute Wertung") || name == QStringLiteral("absolute Wertung über zehn Tänze")) {
        if (!ajs(v, name.endsWith(QStringLiteral("Tänze")), grund))
            return false;
    } else if (name == QLatin1String("AJS 24")) {
        if (!ajs(v, false, grund, "24"))
            return false;
    } else if (name == QStringLiteral("absolute Wertung vollständig")) {
        Runde &r = endrunde();
        for (int d = 1; d < static_cast<int>(effektiveTaenze(t(), r).size()); ++d)
            for (std::size_t i = 0; i < r.startnummern.size(); ++i)
                for (int id : t().wertungsrichterIds)
                    setzeAjsWertung(r.ajs, d, r.startnummern[i], id, 925 - static_cast<int>(i) * 25, 900 - static_cast<int>(i) * 25);
    } else if (name == QLatin1String("Punkte korrigiert")) {
        setzeAjsAbzug(endrunde().ajs, 1, endrunde().startnummern[1], 1000);
    } else if (name.startsWith(QLatin1String("Formation mit Musik und Trainer"))) {
        for (Starter &x : v.starter)
            if (x.art == StarterArt::Team && x.id > 9200) {
                x.musikthema = name.endsWith(QLatin1String("Text")) ? "Eine Reise durch vierzig Jahre Filmmusik aus aller Welt" : "Tanz der Beispiele";
                x.trainer = "Alex Beispiel, Kim Muster";
            }
    } else if (name.endsWith(QLatin1String("Formation lange Namen"))) { // auch „WDSF-…“
        for (Starter &x : v.starter)
            if (x.art == StarterArt::Team && x.id > 9200) {
                x.verein.name = "Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.";
                x.teamname = x.verein.name + " " + static_cast<char>('A' + x.id - 9201);
            }
    } else if (name.startsWith(QLatin1String("WDSF-Formation"))) {
        // Weltmeisterschaft mit acht Formationen, absolute Wertung in allen Runden.
        // Erste und zweite Runde gewertet, im Finale drei von sechs, dann alle.
        Turnier &x = t();
        const auto werte = [&x](int ri, std::size_t bis) {
            Runde &r = x.runden.at(static_cast<std::size_t>(ri));
            const std::vector<int> folge = startfolge(x, r); // gewertet wird, wer schon getanzt hat
            for (std::size_t i = 0; i < std::min(bis, folge.size()); ++i)
                for (std::size_t w = 0; w < x.wertungsrichterIds.size(); ++w) {
                    const int p = 950 - folge[i] * 25 + static_cast<int>(w % 3) * 25;
                    setzeAjsWertung(r.ajs, 0, folge[i], x.wertungsrichterIds[w], p, p - 25);
                }
        };
        if (name == QLatin1String("WDSF-Formation")) {
            meldeMitgelieferteRegelwerkeAn();
            const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
            v.regelwerk.wdsf = "2027";
            x.wettbewerbsart = "Formation";
            x.turnierform = "WDSF WM";
            x.titel = "World Championship Formation Latin";
            x.startgruppe = "Adult";
            x.startklasse.clear();
            x.turnierart = "Latein";
            x.datum = "2027-12-04";
            x.taenze = {"Vortrag"};
            x.runden.clear();
            x.stichrunden.clear();
            x.meldungen.clear();
            x.wertungsrichterIds.clear();
            for (int i = 0; i < 10; ++i) {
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
                s.verein.nation = kNationen.at((nr - 1) % kNationen.size()).toStdString();
                s.teamname = s.verein.name + " A";
                v.starter.push_back(s);
                Meldung m;
                m.starterId = s.id;
                m.startnummer = nr;
                m.anwesenheit = Anwesenheit::Anwesend;
                x.meldungen.push_back(m);
            }
            std::string f = "Regelwerk WDSF 2027 fehlt.";
            for (int ri = 0; ri < 3; ++ri) {
                const bool ok = wdsf && (ri == 0 ? legeErsteRundeAn(x, true, *wdsf, &f)
                                                 : legeFolgerundeNachAjsAn(x, ri - 1, ri == 1 ? 8 : 6, Rundenart::Endrunde, *wdsf, &f));
                if (!ok) {
                    *grund = QString::fromStdString(f);
                    return false;
                }
                x.runden.back().ajs.toleranz = ri == 0 ? 150 : ri == 1 ? 120 : 80;
                loseStartfolge(x, ri, 4720u + static_cast<unsigned>(ri), "2027-12-04T18:00:00");
                werte(ri, ri == 2 ? 3 : 99);
            }
        } else {
            werte(2, 99);
        }
    } else if (name.startsWith(QLatin1String("Formation"))) {
        // Ligaturnier mit acht Formationen, fünf davon mit der Mehrheit der Kreuze.
        meldeMitgelieferteRegelwerkeAn();
        const Regelwerk *tso = findeRegelwerk(Verband::DTV, "2027");
        std::string f = "Regelwerk DTV 2027 fehlt.";
        Turnier &x = t();
        if (name == QLatin1String("Formation Vorrunde")) {
            v.regelwerk.tso = "2027"; // Formation steht erst in dieser Fassung
            x.wettbewerbsart = "Formation";
            x.turnierform = "LT";
            x.titel = "Regionalliga Süd Latein";
            x.startgruppe = "Hauptgruppe";
            x.startklasse = "Regionalliga";
            x.turnierart = "Latein";
            x.datum = "2027-03-06";
            x.taenze = {"Vortrag"};
            x.runden.clear();
            x.stichrunden.clear();
            x.meldungen.clear();
            x.wertungsrichterIds.clear();
            for (int i = 0; i < 6; ++i) {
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
                s.verein.ltv = nr % 2 ? "Bayern" : "TBW";
                s.teamname = s.verein.name + " A";
                v.starter.push_back(s);
                Meldung m;
                m.starterId = s.id;
                m.startnummer = nr;
                m.anwesenheit = Anwesenheit::Anwesend;
                x.meldungen.push_back(m);
            }
            if (!tso || !legeErsteRundeAn(x, true, *tso, &f)) {
                *grund = QString::fromStdString(f);
                return false;
            }
            loseStartfolge(x, 0, 4711, "2027-03-06T18:00:00");
        } else if (name == QLatin1String("Formation Finals")) {
            const int kreuze[] = {6, 6, 5, 4, 4, 3, 1, 1};
            for (std::size_t s = 0; s < 8; ++s)
                for (std::size_t w = 0; w < 6; ++w)
                    x.runden[0].wertungen[0][s][w] = static_cast<int>(w) < kreuze[s] ? 1 : 0;
            if (!tso || !legeNaechsteRundeAn(x, 0, 5, Rundenart::Endrunde, *tso, &f)) {
                *grund = QString::fromStdString(f);
                return false;
            }
            loseStartfolge(x, 1, 4712, "2027-03-06T20:00:00");
            loseStartfolge(x, 2, 4713, "2027-03-06T20:30:00");
        } else {
            if (name == QStringLiteral("Formation Großes Finale begonnen")) { // zwei von fünf gewertet
                Runde &r = x.runden.at(2);
                const std::vector<int> folge = startfolge(x, r);
                for (std::size_t s = 0; s < r.startnummern.size(); ++s)
                    if (r.startnummern[s] == folge.at(0) || r.startnummern[s] == folge.at(1))
                        std::fill(r.wertungen[0][s].begin(), r.wertungen[0][s].end(), static_cast<int>(s) + 1);
                return true;
            }
            // Kleines Finale gewertet, danach „Formation gewertet“ auch das Große.
            Runde &r = x.runden.at(name == QLatin1String("Formation gewertet") ? 2 : 1);
            for (std::size_t s = 0; s < r.wertungen[0].size(); ++s)
                std::fill(r.wertungen[0][s].begin(), r.wertungen[0][s].end(), static_cast<int>(s) + 1);
        }
    } else {
        *grund = QStringLiteral("Unbekannte Lage „%1“.").arg(name);
        return false;
    }
    return true;
}

} // namespace tz
