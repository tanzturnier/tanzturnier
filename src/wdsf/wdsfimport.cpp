#include "wdsfimport.h"

#include "kern/ajs.h"
#include "kern/aufstellung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QHash>
#include <QDateTime>
#include <QSet>

#include <algorithm>
#include <set>

namespace tz {

namespace {

std::string ss(const QString &s) { return s.toStdString(); }

// „JUNIOR II“ → „Junior II“, „UNDER 21“ → „Under 21“: Wörter mit großem
// Anfang, römische Zahlen bleiben groß.
QString wortweise(const QString &gross)
{
    QStringList teile = gross.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (QString &t : teile) {
        static const QStringList roemisch{QStringLiteral("I"), QStringLiteral("II"), QStringLiteral("III"), QStringLiteral("IV"),
                                          QStringLiteral("V"), QStringLiteral("NS")};
        if (!roemisch.contains(t.toUpper()))
            t = t.left(1).toUpper() + t.mid(1).toLower();
        else
            t = t.toUpper();
    }
    return teile.join(QLatin1Char(' '));
}

const std::vector<std::string> kStandard{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
const std::vector<std::string> kLatein{"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};

std::vector<std::string> taenze(const QString &wettbewerbsart, const QString &turnierart)
{
    if (wettbewerbsart == QLatin1String("Formation"))
        return {"Vortrag"};
    if (turnierart == QLatin1String("Standard"))
        return kStandard;
    if (turnierart == QLatin1String("Latein"))
        return kLatein;
    std::vector<std::string> alle = kStandard;
    alle.insert(alle.end(), kLatein.begin(), kLatein.end());
    return alle;
}



// Disziplin ohne die Zusätze, die nichts an den Tänzen ändern: „PD“ (Professional
// Division), „RISING STAR“, „SOLO“ und „FORMATION“.
QString disziplinKern(const QString &disziplin)
{
    QString d = disziplin.simplified().toUpper();
    d.remove(QLatin1String("FORMATION"));
    d = d.simplified();
    for (bool weiter = true; weiter;) {
        weiter = false;
        for (const char *vor : {"PD ", "RISING STAR ", "SOLO "})
            if (d.startsWith(QLatin1String(vor))) {
                d = d.mid(qstrlen(vor)).simplified();
                weiter = true;
            }
    }
    return d;
}

} // namespace

QString wdsfWettbewerbsart(const QString &disziplin)
{
    const QString d = disziplin.simplified().toUpper();
    return d.contains(QLatin1String("FORMATION")) ? QStringLiteral("Formation") : QStringLiteral("Einzel");
}

bool wdsfSolo(const QString &disziplin)
{
    const QString d = disziplin.simplified().toUpper();
    return d.startsWith(QLatin1String("SOLO ")) || d.contains(QLatin1String(" SOLO"));
}

QString wdsfEinzeltanz(const QString &disziplin)
{
    static const QHash<QString, QString> tanz{
        {QStringLiteral("WALTZ"), QStringLiteral("Langsamer Walzer")},     {QStringLiteral("SLOW WALTZ"), QStringLiteral("Langsamer Walzer")},
        {QStringLiteral("TANGO"), QStringLiteral("Tango")},                {QStringLiteral("VIENNESE WALTZ"), QStringLiteral("Wiener Walzer")},
        {QStringLiteral("SLOW FOXTROT"), QStringLiteral("Slowfox")},       {QStringLiteral("FOXTROT"), QStringLiteral("Slowfox")},
        {QStringLiteral("SLOWFOX"), QStringLiteral("Slowfox")},            {QStringLiteral("QUICKSTEP"), QStringLiteral("Quickstep")},
        {QStringLiteral("SAMBA"), QStringLiteral("Samba")},                {QStringLiteral("CHA CHA CHA"), QStringLiteral("Cha-Cha-Cha")},
        {QStringLiteral("CHA-CHA-CHA"), QStringLiteral("Cha-Cha-Cha")},    {QStringLiteral("RUMBA"), QStringLiteral("Rumba")},
        {QStringLiteral("PASO DOBLE"), QStringLiteral("Paso Doble")},      {QStringLiteral("JIVE"), QStringLiteral("Jive")}};
    return tanz.value(disziplinKern(disziplin));
}

bool wdsfDisziplinBekannt(const QString &disziplin)
{
    const QString d = disziplinKern(disziplin);
    return d == QLatin1String("STANDARD") || d == QLatin1String("LATIN")
           || (d == QLatin1String("TEN DANCE") && wdsfWettbewerbsart(disziplin) == QLatin1String("Einzel")) || !wdsfEinzeltanz(disziplin).isEmpty();
}

QString wdsfTurnierart(const QString &disziplin)
{
    // Wettbewerbe über einen einzelnen Tanz („SAMBA“, „SOLO TANGO“) zählen zur Turnierart des Tanzes.
    if (const QString tanz = wdsfEinzeltanz(disziplin); !tanz.isEmpty())
        return std::find(kLatein.begin(), kLatein.end(), tanz.toStdString()) != kLatein.end() ? QStringLiteral("Latein") : QStringLiteral("Standard");
    const QString d = disziplinKern(disziplin);
    if (d == QLatin1String("STANDARD"))
        return QStringLiteral("Standard");
    if (d == QLatin1String("LATIN"))
        return QStringLiteral("Latein");
    if (d == QLatin1String("TEN DANCE"))
        return wdsfWettbewerbsart(disziplin) == QLatin1String("Einzel") ? QStringLiteral("Kombination") : QString();
    // Alles andere (Salsa Shine, Bachata, Jazz, Show Dance …) führt das Regelwerk nicht: Die Turnierart
    // trägt den Namen der Disziplin, das Turnier bekommt einen Tanz dieses Namens.
    return wortweise(d);
}

QString wdsfStartgruppe(const QString &altersgruppe)
{
    return wortweise(altersgruppe);
}

QString wdsfTurnierform(const QString &art)
{
    const QString a = art.simplified().toUpper();
    static const QList<std::pair<const char *, const char *>> fest{
        {"OPEN", "WDSF Open"},
        {"INTERNATIONAL OPEN", "WDSF International Open"},
        {"WORLD OPEN", "WDSF World Open"},
        {"WORLD OPEN NS", "WDSF World Open"},
        {"GRAND SLAM", "WDSF Grand Slam"},
        {"SUPER GRAND PRIX", "WDSF Super Grand Prix"},
        {"WORLD CHAMPIONSHIP", "WDSF WM"},
        {"WORLD CUP", "WDSF World Cup"},
        {"INTERNATIONAL INVITATIONAL", "WDSF International Invitational"},
    };
    for (const auto &[wdsf, form] : fest)
        if (a == QLatin1String(wdsf))
            return QString::fromLatin1(form);
    // Kontinente und Regionen stehen vorn: „EUROPE CHAMPIONSHIP“, „ASIA CUP“, „BALK CHAMPIONSHIP“.
    static const QStringList kontinente{QStringLiteral("EUROPE"), QStringLiteral("EUROPEAN"), QStringLiteral("ASIA"),
                                        QStringLiteral("ASIAN"),  QStringLiteral("AFRICA"),   QStringLiteral("AMERICA"),
                                        QStringLiteral("PAN AMERICAN"), QStringLiteral("OCEANIA"), QStringLiteral("CONTINENTAL")};
    const bool kontinent = std::any_of(kontinente.begin(), kontinente.end(), [&](const QString &k) { return a.startsWith(k + QLatin1Char(' ')); });
    if (a.endsWith(QLatin1String(" CHAMPIONSHIP")))
        return kontinent ? QStringLiteral("WDSF KM") : QStringLiteral("WDSF SubKM");
    if (a.endsWith(QLatin1String(" CUP")) && kontinent)
        return QStringLiteral("WDSF Continental Cup");
    // Unbekanntes bleibt erkennbar und gilt über den Anfang „WDSF“ als WDSF-Turnier.
    return a.isEmpty() ? QStringLiteral("WDSF Open") : QStringLiteral("WDSF ") + wortweise(a);
}

bool wdsfWettbewerbUebernehmbar(const WdsfWettbewerb &w, QString *grund)
{
    const auto nein = [&](const QString &g) {
        if (grund)
            *grund = g;
        return false;
    };
    if (wdsfTurnierart(w.disziplin).isEmpty())
        return nein(WdsfVeranstaltungslader::tr("Disziplin „%1“ führt das Programm nicht.").arg(w.disziplin));
    if (w.status.compare(QLatin1String("Canceled"), Qt::CaseInsensitive) == 0)
        return nein(WdsfVeranstaltungslader::tr("Der Wettbewerb ist abgesagt."));
    return true;
}

void uebernimmWdsfWettbewerb(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, const WdsfUebernahme &was,
                             WdsfImportbericht &b, const std::function<QString(const QString &)> &nation)
{
    using L = WdsfVeranstaltungslader;
    const QString kurz = QStringLiteral("%1 %2").arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart)).simplified();
    const auto herkunft = [&](const QString &land) {
        const QString k = nation ? nation(land) : QString();
        return Verein{ss(land), {}, ss(k.isEmpty() ? land : k)};
    };
    const auto gleich = [](const std::string &a, const QString &b) {
        return !b.isEmpty() && QString::fromStdString(a).simplified().compare(b.simplified(), Qt::CaseInsensitive) == 0;
    };
    // Was fehlt, wird ergänzt; was schon eingetragen ist, bleibt.
    const auto ergaenze = [&](std::string &feld, const std::string &wert) {
        if (!feld.empty() || wert.empty())
            return false;
        feld = wert;
        return true;
    };
    const bool begonnen = !turnier.runden.empty();
    if (turnier.wdsfNummer.empty() && d.wettbewerb.id > 0) {
        turnier.wdsfNummer = std::to_string(d.wettbewerb.id);
        // Früher stand sie in der Turniernummer; die gehört der Nummer des DTV.
        if (turnier.turnierNummer == turnier.wdsfNummer)
            turnier.turnierNummer.clear();
    }
    // Kennungen der WDSF am Turnier festhalten; das Hochladen braucht sie. Die eines anderen Wettbewerbs verfallen.
    if (d.wettbewerb.id > 0 && turnier.wdsfZuordnung.wettbewerb != d.wettbewerb.id) {
        turnier.wdsfZuordnung = {d.wettbewerb.id, {}};
        for (Meldung &m : turnier.meldungen)
            m.wdsfTeilnehmer = 0;
    }

    if (was.offizielle) {
        // Wertungsrichter nach Buchstabe, Chairperson als Rolle. Erkannt wird eine
        // Person an der MIN, ohne MIN am Namen.
        QList<WdsfOffizieller> richter;
        std::vector<WdsfOffizielleneintrag> kennungen;
        for (const WdsfOffizieller &o : d.offizielle) {
            const QString aufgabe = o.aufgabe.simplified().toLower();
            if (aufgabe == QLatin1String("adjudicator")) {
                richter << o;
                continue;
            }
            const std::string min = o.min ? std::to_string(o.min) : std::string();
            Funktionaer *f = nullptr;
            for (Funktionaer &x : v.funktionaere)
                if ((!min.empty() && (x.wdsfId == min || x.verbandsId == min)) || ((x.wdsfId.empty() && x.verbandsId.empty()) || min.empty() ? gleich(x.name, o.name) : false)) {
                    f = &x;
                    break;
                }
            const bool chair = aufgabe.startsWith(QLatin1String("chair"));
            if (!f) {
                Funktionaer neu;
                neu.id = naechsteId(v.funktionaere);
                neu.funktion = ss(chair ? QStringLiteral("Chairperson") : o.aufgabe);
                neu.name = ss(o.name);
                neu.verein = herkunft(o.land);
                neu.wdsfId = min;
                v.funktionaere.push_back(neu);
                f = &v.funktionaere.back();
                ++b.offizielleNeu;
            } else {
                if (f->verbandsId != min) // ältere Dateien führen die MIN als Verbands-ID
                    ergaenze(f->wdsfId, min);
                ergaenze(f->verein.nation, herkunft(o.land).nation);
            }
            kennungen.push_back({o.id, 0, f->id});
            if (aufgabe == QLatin1String("dj")
                && std::find(turnier.rollen.musikIds.begin(), turnier.rollen.musikIds.end(), f->id) == turnier.rollen.musikIds.end())
                turnier.rollen.musikIds.push_back(f->id);
            if (chair && turnier.rollen.chairmanId != f->id) {
                if (turnier.rollen.chairmanId == 0 || !begonnen)
                    turnier.rollen.chairmanId = f->id;
                else
                    b.hinweise << L::tr("%1: Das Turnier läuft schon; die Chairperson bleibt, wie sie ist (WDSF: %2).").arg(kurz, o.name);
            }
        }
        std::stable_sort(richter.begin(), richter.end(), [](const WdsfOffizieller &x, const WdsfOffizieller &y) {
            return x.kennung.size() != y.kennung.size() ? x.kennung.size() < y.kennung.size() : x.kennung < y.kennung;
        });
        // Ein laufendes Turnier behält sein Wertungsgericht: Die Spalten der Wertungen hängen daran.
        std::vector<int> gericht;
        bool neuePerson = false;
        b.richterZuOffiziellem.clear();
        const auto finde = [&](const WdsfOffizieller &o) -> Wertungsrichter * {
            const std::string min = o.min ? std::to_string(o.min) : std::string();
            for (Wertungsrichter &x : v.wertungsrichter)
                if ((!min.empty() && (x.wdsfId == min || x.verbandsId == min)) || ((x.wdsfId.empty() && x.verbandsId.empty()) || min.empty() ? gleich(x.name, o.name) : false))
                    return &x;
            return nullptr;
        };
        if (begonnen) {
            for (const WdsfOffizieller &o : richter) {
                const Wertungsrichter *r = finde(o);
                neuePerson |= !r;
                if (r) {
                    b.richterZuOffiziellem.insert(o.id, r->id);
                    kennungen.push_back({o.id, r->id, 0});
                }
                gericht.push_back(r ? r->id : 0);
            }
            if (!richter.isEmpty() && (neuePerson || gericht != turnier.wertungsrichterIds))
                b.hinweise << L::tr("%1: Das Turnier läuft schon; das Wertungsgericht bleibt, wie es ist. Die WDSF nennt: %2.")
                                  .arg(kurz, [&] {
                                      QStringList l;
                                      for (const WdsfOffizieller &o : richter)
                                          l << QStringLiteral("%1 %2").arg(o.kennung.toUpper(), o.name);
                                      return l.join(QStringLiteral(", "));
                                  }());
        } else if (!richter.isEmpty()) {
            QStringList andereBuchstaben;
            for (const WdsfOffizieller &o : richter) {
                Wertungsrichter *r = finde(o);
                const std::string min = o.min ? std::to_string(o.min) : std::string();
                if (!r) {
                    Wertungsrichter neu;
                    neu.id = naechsteId(v.wertungsrichter);
                    neu.kennung = ss(o.kennung.toUpper());
                    neu.name = ss(o.name);
                    neu.verein = herkunft(o.land);
                    neu.wdsfId = min;
                    v.wertungsrichter.push_back(neu);
                    r = &v.wertungsrichter.back();
                    ++b.wertungsrichterNeu;
                } else {
                    if (r->verbandsId != min)
                        ergaenze(r->wdsfId, min);
                    ergaenze(r->verein.nation, herkunft(o.land).nation);
                    if (r->kennung.empty())
                        r->kennung = ss(o.kennung.toUpper());
                    else if (!o.kennung.isEmpty() && QString::fromStdString(r->kennung) != o.kennung.toUpper())
                        andereBuchstaben << QStringLiteral("%1 %2 (%3)").arg(o.name, o.kennung.toUpper(), QString::fromStdString(r->kennung));
                }
                gericht.push_back(r->id);
                b.richterZuOffiziellem.insert(o.id, r->id);
                kennungen.push_back({o.id, r->id, 0});
            }
            // Das Programm führt einen Buchstaben je Person für die ganze Veranstaltung, die
            // WDSF einen je Wettbewerb: eine Zeile je Turnier, nicht eine je Person.
            if (!andereBuchstaben.isEmpty())
                b.hinweise << L::tr("%1: Buchstaben bei der WDSF anders als im Programm (in Klammern): %2. Die Reihenfolge im "
                                    "Wertungsgericht ist die der WDSF.")
                                  .arg(kurz, andereBuchstaben.join(QStringLiteral(", ")));
            if (gericht != turnier.wertungsrichterIds) {
                setzeWertungsrichter(turnier, gericht);
                b.gerichtGesetzt = true;
            }
        }
        if (d.wettbewerb.id > 0 && !kennungen.empty())
            turnier.wdsfZuordnung.offizielle = kennungen;
    }

    if (!was.startliste)
        return;
    // Bekannte Starter: an der Paar-ID der WDSF, an den beiden MIN, sonst an den Namen.
    const bool formation = turnier.wettbewerbsart == "Formation";
    const auto findeStarterZu = [&](const WdsfTeilnehmer &p) -> Starter * {
        const std::string paarId = ss(p.paarId);
        if (p.art == WdsfTeilnehmerart::Team) { // an der Team-ID der WDSF, sonst an Name und Land
            if (!paarId.empty())
                for (Starter &s : v.starter)
                    if (s.art == StarterArt::Team && s.paarId == paarId)
                        return &s;
            const std::string land = herkunft(p.land).nation;
            for (Starter &s : v.starter)
                if (s.art == StarterArt::Team && (s.paarId.empty() || paarId.empty()) && gleich(s.teamname, p.name)
                    && (s.verein.nation.empty() || s.verein.nation == land))
                    return &s;
            return nullptr;
        }
        // Solistin und Paar sind verschiedene Starter, auch bei gleicher Person.
        const StarterArt art = p.art == WdsfTeilnehmerart::Einzel || p.athleten.size() == 1 ? StarterArt::Einzel : StarterArt::Paar;
        const std::string min1 = !p.athleten.isEmpty() && p.athleten.first().min ? std::to_string(p.athleten.first().min) : std::string();
        const std::string min2 = p.athleten.size() > 1 && p.athleten.at(1).min ? std::to_string(p.athleten.at(1).min) : std::string();
        if (!paarId.empty())
            for (Starter &s : v.starter)
                if (s.art == art && s.paarId == paarId)
                    return &s;
        if (!min1.empty())
            for (Starter &s : v.starter)
                if (s.art == art && s.partner.wdsfId == min1 && (art == StarterArt::Einzel || s.partnerin.wdsfId == min2))
                    return &s;
        for (Starter &s : v.starter) {
            if (s.art != art)
                continue;
            // Namen zählen nur, wenn keine Kennung widerspricht.
            if ((!s.paarId.empty() && !paarId.empty()) || (!s.partner.wdsfId.empty() && !min1.empty()))
                continue;
            if (p.athleten.isEmpty()) {
                if (gleich(s.partner.nachname, p.name) && s.partner.vorname.empty())
                    return &s;
                continue;
            }
            const WdsfAthlet &a = p.athleten.first();
            const bool erster = gleich(s.partner.vorname, a.vorname) && gleich(s.partner.nachname, a.nachname);
            const bool zweiter = p.athleten.size() < 2 ? true
                                                       : gleich(s.partnerin.vorname, p.athleten.at(1).vorname)
                                                             && gleich(s.partnerin.nachname, p.athleten.at(1).nachname);
            if (erster && zweiter)
                return &s;
        }
        return nullptr;
    };
    QSet<int> inListe;
    QStringList nichtGemeldet;
    b.starterZuTeilnehmer.clear();
    QStringList umgestellt; // „Name alt → neu“
    const auto merkeUmgestellt = [&](const QString &name, int alt, int neu) {
        ++b.nummernGeaendert;
        umgestellt << QStringLiteral("%1 %2 → %3").arg(name).arg(alt).arg(neu);
    };
    // Nummer der WDSF gerade nicht frei: nach dem Melden noch einmal alle zugleich.
    struct Offen {
        int starter, nummer, bisher;
        QString name;
        bool gemeldet;
    };
    QList<Offen> offen;
    // Schon gemeldete Paare zuerst und alle zugleich: Die Nummern können untereinander getauscht sein.
    if (!begonnen) {
        std::map<int, int> ziele, alt;
        std::map<int, QString> namen;
        for (const WdsfTeilnehmer &p : d.teilnehmer)
            if (const Starter *s = p.startnummer > 0 && p.startnummer <= kWdsfStartnummerBis ? findeStarterZu(p) : nullptr;
                s && meldungVon(turnier, s->id) && !nummerStehtFest(v, turnier, s->id)) {
                ziele.emplace(s->id, p.startnummer);
                alt.emplace(s->id, meldungVon(turnier, s->id)->startnummer);
                namen.emplace(s->id, p.name);
            }
        for (int id : setzeStartnummern(v, turnier, ziele))
            merkeUmgestellt(namen[id], alt[id], ziele[id]);
    }
    // Erst alle mit freier Nummer der WDSF, dann die übrigen: Eine vom Programm
    // vergebene Nummer darf keinem späteren Paar die seine nehmen.
    const auto uebernimm = [&](const WdsfTeilnehmer &p, bool zweiterLauf) {
        Starter *s = findeStarterZu(p);
        Meldung *gemeldet = s ? meldungVon(turnier, s->id) : nullptr;
        if (s)
            b.starterZuTeilnehmer.insert(p.id, s->id);
        if (s && inListe.contains(s->id) && gemeldet)
            return true; // doppelt in der Liste
        const StarterArt art = p.art == WdsfTeilnehmerart::Team ? StarterArt::Team
                               : p.art == WdsfTeilnehmerart::Einzel || p.athleten.size() == 1 ? StarterArt::Einzel
                                                                                               : StarterArt::Paar;
        // Einstellige Nummern kommen von der WDSF selbst und gelten; vierstellige sind dort nicht zulässig.
        const bool zulaessig = p.startnummer <= kWdsfStartnummerBis;
        const bool nummerFrei = zulaessig && startnummerFrei(v, turnier, p.startnummer, s ? s->id : 0, s ? s->art : art);
        if (!zweiterLauf && !nummerFrei && !gemeldet)
            return false;
        if (!gemeldet && begonnen) {
            nichtGemeldet << p.name;
            return true;
        }
        const auto person = [](const WdsfAthlet &a) {
            return Person{ss(a.vorname), ss(a.nachname), {}, a.min ? std::to_string(a.min) : std::string()};
        };
        // Tänzerinnen und Tänzer eines Teams. Wer davon tanzt, sagt die WDSF nicht: Das wird je Runde aufgestellt.
        const auto geschlecht = [](const WdsfTeammitglied &m) {
            const QString g = m.geschlecht.left(1).toUpper(); // „Male“, „Female“
            return std::string(g == QLatin1String("M") ? "m" : g == QLatin1String("F") || g == QLatin1String("W") ? "w" : "");
        };
        const auto mitglieder = [&](Starter &team) {
            std::vector<Aktiver> liste;
            for (const WdsfAthlet &a : p.athleten) {
                Aktiver x;
                x.person = person(a);
                for (const WdsfTeammitglied &m : p.mitglieder)
                    if (m.min > 0 && m.min == a.min) {
                        x.geschlecht = geschlecht(m);
                        x.nationalitaet = herkunft(m.staatsangehoerigkeit).nation;
                    }
                liste.push_back(x);
            }
            if (p.athleten.isEmpty()) // die Meldung nennt niemanden: alle aktiven Mitglieder des Teams
                for (const WdsfTeammitglied &m : p.mitglieder) {
                    if (!m.status.isEmpty() && m.status.compare(QLatin1String("Active"), Qt::CaseInsensitive) != 0)
                        continue;
                    // „Muster, Max“, sonst gilt das letzte Wort als Nachname
                    const QString name = m.name.simplified();
                    const qsizetype komma = name.indexOf(QLatin1Char(',')), leer = name.lastIndexOf(QLatin1Char(' '));
                    Aktiver x;
                    x.person.nachname = ss((komma >= 0 ? name.left(komma) : name.mid(leer + 1)).trimmed());
                    x.person.vorname = ss((komma >= 0 ? name.mid(komma + 1) : name.left(std::max<qsizetype>(leer, 0))).trimmed());
                    x.person.wdsfId = m.min ? std::to_string(m.min) : std::string();
                    x.geschlecht = geschlecht(m);
                    x.nationalitaet = herkunft(m.staatsangehoerigkeit).nation;
                    liste.push_back(x);
                }
            bool neuesDabei = false;
            for (const Aktiver &x : liste) {
                const auto da = std::find_if(team.aufstellung.begin(), team.aufstellung.end(), [&](const Aktiver &y) {
                    return !x.person.wdsfId.empty() && !y.person.wdsfId.empty()
                               ? x.person.wdsfId == y.person.wdsfId
                               : x.person.nachname == y.person.nachname && x.person.vorname == y.person.vorname;
                });
                if (da == team.aufstellung.end()) {
                    neuesDabei |= aendereAktive(v, {team.id, {}, x}) == Aktivenfehler::Keiner;
                } else {
                    Aktiver y = *da;
                    bool anders = ergaenze(y.person.wdsfId, x.person.wdsfId);
                    anders |= ergaenze(y.geschlecht, x.geschlecht);
                    anders |= ergaenze(y.nationalitaet, x.nationalitaet);
                    neuesDabei |= anders && aendereAktive(v, {team.id, aktivenschluessel(*da), y}) == Aktivenfehler::Keiner;
                }
            }
            return neuesDabei;
        };
        if (!s && p.art == WdsfTeilnehmerart::Team) {
            Starter neu;
            neu.id = naechsteId(v.starter);
            neu.art = StarterArt::Team;
            neu.teamname = ss(p.name);
            neu.musikthema = ss(p.auftrittsname);
            neu.verein = herkunft(p.land);
            neu.verein.name = ss(p.name); // die WDSF führt das Team unter dem Namen seines Klubs
            neu.paarId = ss(p.paarId);
            v.starter.push_back(neu);
            s = &v.starter.back();
            mitglieder(*s);
            ++b.paare;
        } else if (s && p.art == WdsfTeilnehmerart::Team) {
            bool neuesDabei = ergaenze(s->paarId, ss(p.paarId));
            neuesDabei |= ergaenze(s->musikthema, ss(p.auftrittsname));
            neuesDabei |= ergaenze(s->verein.nation, herkunft(p.land).nation);
            neuesDabei |= mitglieder(*s);
            b.ergaenzt += neuesDabei;
        } else if (!s) {
            Starter neu;
            neu.id = naechsteId(v.starter);
            neu.art = art;
            if (!p.athleten.isEmpty())
                neu.partner = person(p.athleten.first());
            else
                neu.partner.nachname = ss(p.name); // ohne Einzelabruf nur der ganze Name
            if (p.athleten.size() > 1)
                neu.partnerin = person(p.athleten.at(1));
            neu.verein = herkunft(p.land);
            neu.paarId = ss(p.paarId);
            v.starter.push_back(neu);
            s = &v.starter.back();
            ++b.paare;
        } else {
            bool neuesDabei = ergaenze(s->paarId, ss(p.paarId));
            if (!p.athleten.isEmpty())
                neuesDabei |= ergaenze(s->partner.wdsfId, person(p.athleten.first()).wdsfId);
            if (p.athleten.size() > 1)
                neuesDabei |= ergaenze(s->partnerin.wdsfId, person(p.athleten.at(1)).wdsfId);
            neuesDabei |= ergaenze(s->verein.nation, herkunft(p.land).nation);
            b.ergaenzt += neuesDabei;
        }
        const int id = s->id;
        inListe.insert(id);
        b.starterZuTeilnehmer.insert(p.id, id);
        if (gemeldet) {
            // Schon gemeldet: nur die Startnummer angleichen, solange nichts getanzt ist.
            if (p.startnummer > 0 && gemeldet->startnummer != p.startnummer) {
                const int alt = gemeldet->startnummer;
                // Eingecheckt oder in einem anderen Turnier der Reichweite schon in einer Runde: Nummer bleibt.
                const bool aenderbar = !begonnen && zulaessig && !nummerStehtFest(v, turnier, id);
                if (aenderbar && nummerFrei && setzeStartnummer(v, turnier, id, p.startnummer))
                    merkeUmgestellt(p.name, alt, p.startnummer);
                else if (aenderbar)
                    offen << Offen{id, p.startnummer, alt, p.name, true};
                else
                    b.hinweise << L::tr("%1: %2 hat bei der WDSF die Startnummer %3, im Programm %4; nicht geändert.")
                                      .arg(kurz, p.name).arg(p.startnummer).arg(alt);
            }
            return true;
        }
        // Nummer, die der Starter in einem anderen Turnier schon trägt (vielleicht gedruckt).
        int bisher = 0;
        for (const Turnier &x : v.turniere)
            if (const Meldung *a = gleicherNummernkreis(v, x, turnier) ? meldungVon(x, id) : nullptr; a && a->startnummer > 0)
                bisher = a->startnummer;
        Meldung &m = melde(v, turnier, id);
        if (nummerFrei && (m.startnummer == p.startnummer || !nummerStehtFest(v, turnier, id))) {
            if (setzeStartnummer(v, turnier, id, p.startnummer) && bisher > 0 && bisher != p.startnummer) {
                ++b.nummernGeaendert;
                b.hinweise << L::tr("%1: %2 hat jetzt überall die Startnummer %3 der WDSF statt %4. Schon gedruckte Startnummer austauschen.")
                                  .arg(kurz, p.name).arg(p.startnummer).arg(bisher);
            }
        } else if (p.startnummer > 0 && !zulaessig)
            b.hinweise << L::tr("%1: Startnummer %2 von %3 liegt über %4 und ist in WDSF-Turnieren nicht zulässig; das Paar hat die Nummer %5.")
                              .arg(kurz).arg(p.startnummer).arg(p.name).arg(kWdsfStartnummerBis).arg(m.startnummer);
        else if (nummerFrei)
            b.hinweise << L::tr("%1: %2 hat bei der WDSF die Startnummer %3, im Programm %4; nicht geändert.")
                              .arg(kurz, p.name).arg(p.startnummer).arg(m.startnummer);
        else if (p.startnummer > 0 && !nummerStehtFest(v, turnier, id))
            offen << Offen{id, p.startnummer, bisher, p.name, false};
        else if (p.startnummer > 0)
            b.hinweise << L::tr("%1: Startnummer %2 von %3 ist schon vergeben; das Paar hat die Nummer %4.")
                              .arg(kurz).arg(p.startnummer).arg(p.name).arg(m.startnummer);
        const QString status = p.status.simplified().toLower();
        if (status == QLatin1String("excused"))
            m.anwesenheit = Anwesenheit::FehltEntschuldigt;
        else if (status == QLatin1String("noshow"))
            m.anwesenheit = Anwesenheit::FehltUnentschuldigt;
        else if (status == QLatin1String("withdrawn"))
            m.status = Meldestatus::Abgemeldet;
        ++b.meldungen;
        return true;
    };
    QSet<int> vorher;
    for (const Meldung &m : turnier.meldungen)
        vorher.insert(m.starterId);
    QList<const WdsfTeilnehmer *> spaeter;
    for (const WdsfTeilnehmer &p : d.teilnehmer) {
        // Teams nur ins Formationsturnier, Paare nur ins Paarturnier.
        if ((p.art == WdsfTeilnehmerart::Team) != formation)
            b.hinweise << (formation ? L::tr("%1: „%2“ ist kein Team und wurde nicht übernommen.") : L::tr("%1: Team „%2“ nicht übernommen."))
                              .arg(kurz, p.name);
        else if (!uebernimm(p, false))
            spaeter << &p;
    }
    for (const WdsfTeilnehmer *p : spaeter)
        uebernimm(*p, true);
    std::map<int, int> ziele;
    for (const Offen &o : std::as_const(offen))
        ziele.emplace(o.starter, o.nummer);
    const std::set<int> angeglichen = setzeStartnummern(v, turnier, ziele);
    for (const Offen &o : std::as_const(offen)) {
        const int jetzt = meldungVon(turnier, o.starter)->startnummer;
        if (angeglichen.contains(o.starter)) {
            if (o.bisher > 0)
                merkeUmgestellt(o.name, o.bisher, jetzt);
        } else if (jetzt != o.nummer) {
            b.hinweise << (o.gemeldet ? L::tr("%1: %2 hat bei der WDSF die Startnummer %3, im Programm %4; nicht geändert.")
                                            .arg(kurz, o.name).arg(o.nummer).arg(jetzt)
                                      : L::tr("%1: Startnummer %2 von %3 ist schon vergeben; das Paar hat die Nummer %4.")
                                            .arg(kurz).arg(o.nummer).arg(o.name).arg(jetzt));
        }
    }
    if (!umgestellt.isEmpty())
        b.hinweise << L::tr("%1: Startnummern an die WDSF angeglichen: %2. Schon gedruckte Startnummern austauschen.")
                          .arg(kurz, umgestellt.join(QStringLiteral("; ")));
    if (d.wettbewerb.id > 0 && !d.teilnehmer.isEmpty()) {
        for (Meldung &m : turnier.meldungen) // wer bei der WDSF nicht mehr steht, hat dort auch keine Kennung
            m.wdsfTeilnehmer = 0;
        for (auto it = b.starterZuTeilnehmer.cbegin(); it != b.starterZuTeilnehmer.cend(); ++it)
            if (Meldung *m = meldungVon(turnier, it.value()))
                m->wdsfTeilnehmer = it.key();
    }
    if (!nichtGemeldet.isEmpty())
        b.hinweise << L::tr("%1: Das Turnier läuft schon; nicht nachgemeldet: %2.").arg(kurz, nichtGemeldet.join(QStringLiteral("; ")));
    // Wer im Programm gemeldet ist, bei der WDSF aber nicht, bleibt gemeldet und wird genannt.
    QStringList nurHier;
    for (const Meldung &m : turnier.meldungen)
        if (vorher.contains(m.starterId) && !inListe.contains(m.starterId) && m.status != Meldestatus::Abgemeldet)
            if (const Starter *s = findeStarter(v, m.starterId))
                nurHier << QStringLiteral("%1 %2").arg(m.startnummer).arg(QString::fromStdString(anzeigename(*s)));
    if (!nurHier.isEmpty() && !d.teilnehmer.isEmpty())
        b.hinweise << L::tr("%1: gemeldet, aber nicht in der Startliste der WDSF: %2.").arg(kurz, nurHier.join(QStringLiteral("; ")));
}

int wdsfWettbewerbsnummer(const Turnier &t)
{
    if (const int n = QString::fromStdString(t.wdsfNummer).trimmed().toInt(); n > 0)
        return n;
    if (t.wdsfNummer.empty() && verbandDesTurniers(t) == Verband::WDSF)
        return std::max(QString::fromStdString(t.turnierNummer).trimmed().toInt(), 0);
    return 0;
}

int wdsfRundenzahl(const WdsfWettbewerbsdaten &d)
{
    QSet<QString> namen;
    for (const WdsfTeilnehmer &p : d.teilnehmer)
        for (const WdsfRunde &r : p.runden)
            namen.insert(r.name);
    return static_cast<int>(namen.size());
}

namespace {

void fuehreUebernahmeAus(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, WdsfUebernahme was, WdsfImportbericht &b,
                   const std::function<QString(const QString &)> &nation, const std::string &jetzt)
{
    const bool hatErgebnisse = std::any_of(d.teilnehmer.begin(), d.teilnehmer.end(), [](const WdsfTeilnehmer &p) { return !p.runden.isEmpty(); });
    const bool warAbgeschlossen = turnier.ablauf.zustand == Ablaufzustand::Abgeschlossen;
    if (was.ergebnisse) {
        was.offizielle = was.startliste = true; // ohne Paare und Gericht keine Wertungen
        if (!hatErgebnisse) {
            b.hinweise << WdsfVeranstaltungslader::tr("Die WDSF führt zu diesem Wettbewerb noch keine Ergebnisse.");
        } else if (was.rundenErsetzen && static_cast<int>(turnier.runden.size()) > wdsfRundenzahl(d)) {
            // Hier ist das Turnier weiter als bei der WDSF: nichts verwerfen.
            was.ergebnisse = false;
            b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: Das Turnier hat hier %3 Runden, die WDSF erst %4; die Runden bleiben, wie sie sind.")
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart))
                              .arg(turnier.runden.size()).arg(wdsfRundenzahl(d));
        } else if (was.rundenErsetzen && !turnier.runden.empty()) {
            b.rundenVerworfen = static_cast<int>(turnier.runden.size());
            turnier.runden.clear();
            turnier.stichrunden.clear();
            turnier.ablauf.runde = -1;
            turnier.ablauf.schritt = Ablaufschritt::Checkin;
            if (turnier.ablauf.zustand == Ablaufzustand::Abgeschlossen)
                turnier.ablauf.zustand = Ablaufzustand::Laeuft; // sonst wäre das Wertungsgericht gesperrt
        }
    }
    uebernimmWdsfWettbewerb(v, turnier, d, was, b, nation);
    if (was.ergebnisse && hatErgebnisse) {
        const int vorher = b.runden;
        uebernimmWdsfErgebnisse(v, turnier, d, regelnDesTurniers(v, turnier), b, jetzt);
        b.turniereMitErgebnissen += b.runden > vorher;
        // Hier schon abgeschlossen: Das Auffrischen öffnet das Turnier nicht wieder.
        if (warAbgeschlossen && b.rundenVerworfen > 0 && endergebnisSteht(turnier)
            && turnier.ablauf.zustand != Ablaufzustand::Abgeschlossen) {
            turnier.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            turnier.ablauf.schritt = Ablaufschritt::Turnierende;
            ++b.abgeschlossen;
        } else if (b.runden > vorher && turnier.ablauf.zustand != Ablaufzustand::Abgeschlossen && endergebnisSteht(turnier)) {
            b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: Das Endergebnis liegt vor. Bitte im Reiter „Ablauf“ selbst abschließen: Das gibt "
                                                      "das Ergebnis im Saal frei.")
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart));
        }
    }
}

// Wie viel gewertet ist, unabhängig von der Größe des Feldes. Kreuze: Zettel (Tanz und Wertungsrichter) mit
// mindestens einem Kreuz, denn eine Korrektur darf die Zahl der Kreuze ändern; sonst Wertungen je Starter.
double wertungsumfang(const Runde &r)
{
    if (r.startnummern.empty())
        return 0;
    const double starter = static_cast<double>(r.startnummern.size());
    if (istAjsRunde(r))
        return static_cast<double>(r.ajs.wertungen.size()) / starter;
    int werte = 0, zettel = 0;
    for (const auto &tanz : r.wertungen) {
        std::set<std::size_t> richter;
        for (const auto &zeile : tanz)
            for (std::size_t k = 0; k < zeile.size(); ++k)
                if (zeile[k] != 0) {
                    ++werte;
                    richter.insert(k);
                }
        zettel += static_cast<int>(richter.size());
    }
    return istPlatzierungsrunde(r) ? werte / starter : zettel;
}

} // namespace

void uebernimmWdsf(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, WdsfUebernahme was, WdsfImportbericht &b,
                   const std::function<QString(const QString &)> &nation, const std::string &jetzt)
{
    // „Ersetzen“ erst an einer Kopie: Was hier steht, weicht nur einem Stand der WDSF, der mindestens so weit ist.
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return &t == &turnier; });
    if (was.ergebnisse && was.rundenErsetzen && !turnier.runden.empty() && it != v.turniere.end()
        && static_cast<int>(turnier.runden.size()) <= wdsfRundenzahl(d)) {
        Veranstaltung probe = v;
        Turnier &p = probe.turniere[static_cast<std::size_t>(it - v.turniere.begin())];
        WdsfImportbericht pb;
        fuehreUebernahmeAus(probe, p, d, was, pb, nation, jetzt);
        const bool abgeschlossenVerloren =
            turnier.ablauf.zustand == Ablaufzustand::Abgeschlossen && p.ablauf.zustand != Ablaufzustand::Abgeschlossen;
        // Weniger Wertungen zählen nur als Lücke, solange der Stand der WDSF kein vollständiges Endergebnis ist oder ihr
        // Wertungsrichter fehlen. Sonst ist es eine Korrektur, etwa ein herausgenommener Wertungsrichter.
        const bool lueckenhaft = !endergebnisSteht(p) || !pb.nichtZugeordnet.isEmpty();
        bool wenigerWertungen = false;
        for (std::size_t i = 0; lueckenhaft && i < turnier.runden.size() && i < p.runden.size(); ++i)
            wenigerWertungen = wenigerWertungen
                               || (turnier.runden[i].verfahren == p.runden[i].verfahren
                                   && wertungsumfang(p.runden[i]) < wertungsumfang(turnier.runden[i]) - 1e-9);
        if (p.runden.size() < turnier.runden.size() || wenigerWertungen || (endergebnisSteht(turnier) && !endergebnisSteht(p)) || abgeschlossenVerloren) {
            was.ergebnisse = false;
            b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: Der Stand der WDSF lässt sich nicht vollständig übernehmen (%3). Die Runden und "
                                                      "das Ergebnis hier bleiben, wie sie sind.")
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart),
                                   !pb.nichtZugeordnet.isEmpty()   ? pb.nichtZugeordnet
                                   : !pb.ohneEndergebnis.isEmpty() ? pb.ohneEndergebnis
                                                                   : WdsfVeranstaltungslader::tr("es fehlen Runden oder Wertungen"));
        }
    }
    fuehreUebernahmeAus(v, turnier, d, was, b, nation, jetzt);
}

Veranstaltung veranstaltungAusWdsf(const WdsfVeranstaltungsdaten &daten, const QString &titel, WdsfImportbericht *bericht,
                                   const std::function<QString(const QString &)> &nation)
{
    WdsfImportbericht b;
    Veranstaltung v;
    v.titel = ss(titel.trimmed());
    QDate von = daten.gruppe.von, bis = daten.gruppe.bis;
    for (const auto &w : daten.wettbewerbe) { // die Gruppe nennt nicht immer beide Tage
        if (w.wettbewerb.datum.isValid() && (!von.isValid() || w.wettbewerb.datum < von))
            von = w.wettbewerb.datum;
        if (w.wettbewerb.datum.isValid() && (!bis.isValid() || w.wettbewerb.datum > bis))
            bis = w.wettbewerb.datum;
    }
    v.datumVon = ss(von.toString(Qt::ISODate));
    v.datumBis = ss(bis.toString(Qt::ISODate));
    v.turnierstaette.ort = ss(daten.gruppe.ort);
    // Die WDSF vergibt Startnummern je Wettbewerb; dieselbe Nummer kann in zwei
    // Wettbewerben verschiedene Paare meinen.
    v.startnummernModus = StartnummernModus::JeTurnier;
    belegeRegelwerkVor(v);

    int solo = 0;
    QList<WdsfWettbewerbsdaten> sortiert = daten.wettbewerbe;
    std::stable_sort(sortiert.begin(), sortiert.end(),
                     [](const auto &a, const auto &b) { return a.wettbewerb.datum < b.wettbewerb.datum; });

    QStringList fremd; // Disziplinen, die das Regelwerk nicht führt
    for (const WdsfWettbewerbsdaten &d : sortiert) {
        const WdsfWettbewerb &w = d.wettbewerb;
        QString grund;
        if (!wdsfWettbewerbUebernehmbar(w, &grund)) {
            b.hinweise << WdsfVeranstaltungslader::tr("%1 nicht übernommen: %2").arg(w.name, grund);
            continue;
        }
        Turnier t;
        t.id = naechsteId(v.turniere);
        t.wettbewerbsart = ss(wdsfWettbewerbsart(w.disziplin));
        // Teams der Bühnendisziplinen (Jazz, Show Dance, Modern) nennt die Disziplin nicht: Dort steht das Team in der
        // Altersgruppe („JUVENILE T“) und im Namen („Small Team“), und gemeldet sind Teams.
        const bool teams = d.teilnehmer.isEmpty()
                               ? w.name.contains(QLatin1String(" Team "), Qt::CaseInsensitive) || w.altersgruppe.simplified().toUpper().endsWith(QLatin1String(" T"))
                               : std::all_of(d.teilnehmer.begin(), d.teilnehmer.end(), [](const WdsfTeilnehmer &p) { return p.art == WdsfTeilnehmerart::Team; });
        if (teams && !wdsfDisziplinBekannt(w.disziplin))
            t.wettbewerbsart = "Formation";
        t.datum = ss(w.datum.toString(Qt::ISODate));
        t.zulassung = "WDSF";
        // Solo ist seit der Fassung 2027 eine eigene Wettbewerbsart (nur Skating). Ältere Fassungen kennen sie nicht: dort bleibt „Einzel“.
        if (wdsfSolo(w.disziplin)) {
            const QString name = QLatin1Char(' ') + w.name.simplified().toUpper() + QLatin1Char(' ');
            const std::string art = name.contains(QLatin1String(" FEMALE ")) ? "SoloWeiblich" : name.contains(QLatin1String(" MALE ")) ? "SoloMaennlich" : "";
            if (!art.empty() && regelnDesTurniers(v, t).wettbewerbsart(art))
                t.wettbewerbsart = art;
        }
        t.turnierform = ss(wdsfTurnierform(w.art));
        t.startgruppe = ss(wdsfStartgruppe(w.altersgruppe));
        t.turnierart = ss(wdsfTurnierart(w.disziplin));
        const QString einzeltanz = wdsfEinzeltanz(w.disziplin);
        const bool bekannt = wdsfDisziplinBekannt(w.disziplin) || t.wettbewerbsart == "Formation";
        t.taenze = !einzeltanz.isEmpty() ? std::vector<std::string>{ss(einzeltanz)}
                   : t.wettbewerbsart.starts_with("Solo") && bekannt
                       ? regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart)->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe) // Juvenile I: drei Tänze
                   : bekannt             ? taenze(QString::fromStdString(t.wettbewerbsart), QString::fromStdString(t.turnierart))
                                         : std::vector<std::string>{t.turnierart};
        if (!wdsfDisziplinBekannt(w.disziplin) && !fremd.contains(QString::fromStdString(t.turnierart)))
            fremd << QString::fromStdString(t.turnierart);
        t.wdsfNummer = std::to_string(w.id);
        // Reine Paarturniere in Standard, Latein und Kombination tragen keinen eigenen Titel.
        const QString schlicht = w.disziplin.simplified().toUpper();
        if (schlicht != QLatin1String("STANDARD") && schlicht != QLatin1String("LATIN") && schlicht != QLatin1String("TEN DANCE")
            && !(schlicht.contains(QLatin1String("FORMATION")) && wdsfDisziplinBekannt(w.disziplin))) {
            // Solo, Einzeltanz und Paare derselben Altersgruppe stehen nebeneinander: Der Titel unterscheidet sie
            // („WDSF Open Solo Latin Female Junior I“, „1 Dance Basic Solo Samba Female Youth“, ohne Ort und Datum).
            const qsizetype ende = w.name.indexOf(QStringLiteral(" in "));
            t.titel = ss((ende > 0 ? w.name.left(ende) : w.name).simplified());
            if (t.titel.empty())
                t.titel = (wdsfSolo(w.disziplin) ? "Solo " : "") + (einzeltanz.isEmpty() ? t.turnierart : ss(einzeltanz)) + " " + t.startgruppe;
            solo += wdsfSolo(w.disziplin);
        }
        v.turniere.push_back(std::move(t));
        // Ergebnisse, soweit der Lader sie mitgebracht hat (WdsfUebernahme::ergebnisse beim Laden).
        WdsfUebernahme was;
        was.ergebnisse = std::any_of(d.teilnehmer.begin(), d.teilnehmer.end(), [](const WdsfTeilnehmer &p) { return !p.runden.isEmpty(); });
        uebernimmWdsf(v, v.turniere.back(), d, was, b, nation, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
        ++b.turniere;
    }
    if (!fremd.isEmpty())
        b.hinweise.prepend(WdsfVeranstaltungslader::tr("Diese Disziplinen führt das Regelwerk im Programm nicht: %1. Die Turniere sind mit einem "
                                                       "Tanz dieses Namens angelegt; Tänze, Runden und Wertungsverfahren bitte selbst festlegen.")
                               .arg(fremd.join(QStringLiteral(", "))));
    if (solo > 0)
        b.hinweise.prepend(WdsfVeranstaltungslader::tr("%n Solo-Wettbewerb(e) als Einzelturnier mit Solistinnen und Solisten angelegt, am Titel "
                                                       "erkennbar. Das WDSF-Regelwerk im Programm kennt Solo nicht eigens; Tänze und Runden bitte prüfen.",
                                                       nullptr, solo));
    b.wertungsrichter = static_cast<int>(v.wertungsrichter.size());
    normalisiere(v);
    if (bericht)
        *bericht = b;
    return v;
}

// --- Lader ------------------------------------------------------------------

WdsfVeranstaltungslader::WdsfVeranstaltungslader(WdsfClient &client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfVeranstaltungslader::abbrechen()
{
    ++m_lauf;
    m_client.abbrechen();
}

void WdsfVeranstaltungslader::fehler(const WdsfFehler &f)
{
    if (m_gescheitert)
        return;
    m_gescheitert = true;
    ++m_lauf;
    m_client.abbrechen(); // der Rest wäre umsonst
    emit fehlgeschlagen(f.text);
}

void WdsfVeranstaltungslader::ladeWettbewerbe(const WdsfGruppe &gruppe)
{
    const int lauf = ++m_lauf;
    m_gescheitert = false;
    WdsfWettbewerbFilter f;
    f.gruppe = gruppe.id;
    m_client.wettbewerbe(f, [this, lauf](const WdsfErgebnis<QList<WdsfWettbewerb>> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        QList<WdsfWettbewerb> l = e.wert;
        std::stable_sort(l.begin(), l.end(), [](const WdsfWettbewerb &a, const WdsfWettbewerb &b) { return a.datum < b.datum; });
        emit wettbewerbeGeladen(l);
    });
}

void WdsfVeranstaltungslader::schritt()
{
    emit fortschritt(m_gesamt - m_offen, m_gesamt);
    if (m_offen == 0)
        emit datenGeladen(m_daten);
}

void WdsfVeranstaltungslader::ladeDaten(const WdsfGruppe &gruppe, const QList<WdsfWettbewerb> &wettbewerbe, const WdsfUebernahme &was)
{
    const int lauf = ++m_lauf;
    m_gescheitert = false;
    m_daten = {};
    m_daten.gruppe = gruppe;
    m_mitErgebnissen = was.ergebnisse;
    for (const WdsfWettbewerb &w : wettbewerbe)
        m_daten.wettbewerbe << WdsfWettbewerbsdaten{w, {}, {}};
    // Je Wettbewerb zwei Listen; die Teilnehmer kommen dazu, sobald ihre Zahl feststeht.
    m_offen = m_gesamt = (int(was.offizielle) + int(was.startliste)) * static_cast<int>(wettbewerbe.size());
    // Ob ein Wettbewerb geschlossen ist, entscheidet bei Ergebnissen über den Abschluss; „WDSF aktualisieren“ kennt nur die Nummer.
    const auto brauchtStatus = [&was](const WdsfWettbewerb &w) { return was.ergebnisse && w.status.isEmpty(); };
    const int statusabrufe = static_cast<int>(std::count_if(wettbewerbe.begin(), wettbewerbe.end(), brauchtStatus));
    m_offen += statusabrufe;
    m_gesamt += statusabrufe;
    if (m_gesamt == 0) {
        QMetaObject::invokeMethod(this, [this, lauf] {
            if (lauf == m_lauf)
                schritt();
        }, Qt::QueuedConnection);
        return;
    }
    for (qsizetype i = 0; i < wettbewerbe.size(); ++i) {
        const int id = wettbewerbe.at(i).id;
        if (brauchtStatus(wettbewerbe.at(i)))
            m_client.wettbewerb(id, [this, lauf, i](const WdsfErgebnis<WdsfWettbewerb> &e) {
                if (lauf != m_lauf)
                    return;
                if (!e.ok())
                    return fehler(e.fehler);
                m_daten.wettbewerbe[i].wettbewerb.status = e.wert.status;
                --m_offen;
                schritt();
            });
        if (was.offizielle)
            m_client.offizielleGanz(id, [this, lauf, i](const WdsfErgebnis<QList<WdsfOffizieller>> &e) {
            if (lauf != m_lauf)
                return;
            if (!e.ok())
                return fehler(e.fehler);
            m_daten.wettbewerbe[i].offizielle = e.wert;
            --m_offen;
            schritt();
        });
        if (was.startliste)
            m_client.teilnehmerliste(id, [this, lauf, i](const WdsfErgebnis<QList<WdsfTeilnehmer>> &e) {
            if (lauf != m_lauf)
                return;
            if (!e.ok())
                return fehler(e.fehler);
            m_daten.wettbewerbe[i].teilnehmer = e.wert;
            m_offen += static_cast<int>(e.wert.size()) - 1;
            m_gesamt += static_cast<int>(e.wert.size());
            for (qsizetype k = 0; k < e.wert.size(); ++k)
                m_client.teilnehmer(e.wert.at(k).id, [this, lauf, i, k](const WdsfErgebnis<WdsfTeilnehmer> &t) {
                    if (lauf != m_lauf)
                        return;
                    if (!t.ok())
                        return fehler(t.fehler);
                    // Startnummer und Status stehen verlässlich in der Liste.
                    WdsfTeilnehmer ganz = t.wert;
                    const WdsfTeilnehmer &kurz = m_daten.wettbewerbe[i].teilnehmer[k];
                    ganz.art = kurz.art;
                    if (ganz.name.isEmpty())
                        ganz.name = kurz.name;
                    if (ganz.startnummer == 0)
                        ganz.startnummer = kurz.startnummer;
                    if (ganz.status.isEmpty())
                        ganz.status = kurz.status;
                    if (!m_mitErgebnissen)
                        ganz.runden.clear();
                    m_daten.wettbewerbe[i].teilnehmer[k] = ganz;
                    const int teamId = ganz.art == WdsfTeilnehmerart::Team ? ganz.paarId.toInt() : 0;
                    if (teamId <= 0) {
                        --m_offen;
                        return schritt();
                    }
                    // Geschlecht und Staatsangehörigkeit stehen nur beim Team. Scheitert das, bleibt es bei den Namen der Meldung.
                    m_client.team(teamId, [this, lauf, i, k](const WdsfErgebnis<WdsfTeam> &g) {
                        if (lauf != m_lauf)
                            return;
                        if (g.ok())
                            m_daten.wettbewerbe[i].teilnehmer[k].mitglieder = g.wert.mitglieder;
                        --m_offen;
                        schritt();
                    });
                });
            schritt();
        });
    }
}

} // namespace tz
