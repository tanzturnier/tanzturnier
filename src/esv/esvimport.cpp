#include "esvimport.h"
#include "zuordnung.h"

#include <QSet>

#include "abgleich/personenabgleich.h"
#include "kern/aufstellung.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>

namespace tz {

namespace {

std::string ss(const QString &s) { return s.toStdString(); }

QString ganzerName(const QString &titel, const QString &vorname, const QString &nachname)
{
    return QStringList{titel, vorname, nachname}.join(QLatin1Char(' ')).simplified();
}

Verein vereinAus(const EsvVerein &c, const QString &staat)
{
    return Verein{ss(c.name), ss(c.ltv.name), ss(staat.toUpper())};
}

// „14:00“, „14.00 Uhr“, „14:00:00“ → „14:00“; Unlesbares leer.
QString uhrzeit(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("(\\d{1,2})[:.](\\d{2})"));
    const auto m = re.match(s);
    if (!m.hasMatch() || m.captured(1).toInt() > 23 || m.captured(2).toInt() > 59)
        return {};
    return QStringLiteral("%1:%2").arg(m.captured(1).toInt(), 2, 10, QLatin1Char('0')).arg(m.captured(2));
}

// Startgebühr: Zahl in Euro („12.5“, „12,50“) → Cent; freier Text → -1.
Cent cent(const QString &s)
{
    bool ok = false;
    const double euro = QString(s).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    return ok && euro >= 0 && euro < 1.0e6 ? static_cast<Cent>(std::llround(euro * 100)) : -1;
}

} // namespace

QString esvStartgruppeLang(const QString &schluessel)
{
    static const QList<std::pair<const char *, const char *>> tabelle{
        {"KinI", "Kinder I"},       {"KinII", "Kinder II"},      {"Kin", "Kinder"},           {"JunI", "Junioren I"},
        {"JunII", "Junioren II"},   {"Jug", "Jugend"},           {"Hgr", "Hauptgruppe"},      {"HgrII", "Hauptgruppe II"},
        {"SenI", "Senioren I"},     {"SenII", "Senioren II"},    {"SenIII", "Senioren III"},  {"SenIV", "Senioren IV"},
        {"U21", "Unter 21"},        {"MCI", "Masterclass I"},    {"MCII", "Masterclass II"},  {"G55", "Senioren Gold"},
        {"Ls66", "Senioren Diamond"}};
    QStringList teile;
    for (const QString &teil : schluessel.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        QString lang = teil.trimmed();
        for (const auto &[kurz, name] : tabelle)
            if (lang.compare(QLatin1String(kurz), Qt::CaseInsensitive) == 0) {
                lang = QString::fromLatin1(name);
                break;
            }
        teile << lang;
    }
    return teile.join(QLatin1Char('/'));
}

QString esvEinzeltanz(const QString &schluessel, QString *turnierart)
{
    struct Tanz {
        const char *kurz, *name, *art;
    };
    static const Tanz tabelle[] = {
        {"LW", "Langsamer Walzer", "Standard"}, {"TG", "Tango", "Standard"},     {"WW", "Wiener Walzer", "Standard"},
        {"SF", "Slowfox", "Standard"},          {"QU", "Quickstep", "Standard"}, {"QS", "Quickstep", "Standard"}, // QS: Kürzel der TSO
        {"SB", "Samba", "Latein"},              {"CC", "Cha-Cha-Cha", "Latein"}, {"RB", "Rumba", "Latein"},
        {"PD", "Paso Doble", "Latein"},         {"JV", "Jive", "Latein"}};
    const QString s = schluessel.trimmed();
    for (const Tanz &t : tabelle)
        if (s.compare(QLatin1String(t.kurz), Qt::CaseInsensitive) == 0) {
            if (turnierart)
                *turnierart = QString::fromLatin1(t.art);
            return QString::fromLatin1(t.name);
        }
    return {};
}

QString esvTurnierartLang(const QString &schluessel)
{
    const QString s = schluessel.trimmed();
    if (QString art; !esvEinzeltanz(s, &art).isEmpty())
        return art;
    return s == QLatin1String("Std") ? QStringLiteral("Standard")
           : s == QLatin1String("Lat") ? QStringLiteral("Latein")
           : s == QLatin1String("Kmb") ? QStringLiteral("Kombination")
                                       : s;
}

QString esvLigaLang(const QString &schluessel)
{
    static const QList<std::pair<const char *, const char *>> tabelle{{"1BL", "1. Bundesliga"}, {"2BL", "2. Bundesliga"}, {"RL", "Regionalliga"},
                                                                      {"OL", "Oberliga"},       {"LL", "Landesliga"},     {"VL", "Verbandsliga"}};
    const QString s = schluessel.trimmed();
    for (const auto &[kurz, name] : tabelle)
        if (s.compare(QLatin1String(kurz), Qt::CaseInsensitive) == 0)
            return QString::fromUtf8(name);
    return s;
}

bool esvIstSoloDuoStdLat(const QString &wettbewerbsart, const QString &turnierart)
{
    return (wettbewerbsart == QLatin1String("Solo") || wettbewerbsart == QLatin1String("SoloMaennlich")
            || wettbewerbsart == QLatin1String("SoloWeiblich") || wettbewerbsart == QLatin1String("Duo"))
           && (turnierart == QLatin1String("Std") || turnierart == QLatin1String("Lat") || !esvEinzeltanz(turnierart).isEmpty());
}

bool esvIstJmc(const QString &wettbewerbsart, const QString &turnierart)
{
    if (esvIstSoloDuoStdLat(wettbewerbsart, turnierart))
        return false;
    static const QStringList arten{QStringLiteral("FormationJMC"), QStringLiteral("SmallGroup"), QStringLiteral("Solo"),
                                   QStringLiteral("SoloMaennlich"), QStringLiteral("SoloWeiblich"), QStringLiteral("Duo")};
    return arten.contains(wettbewerbsart);
}

bool esvIstGruppe(const QString &wettbewerbsart)
{
    return wettbewerbsart == QLatin1String("FormationStdLat") || wettbewerbsart == QLatin1String("FormationJMC")
           || wettbewerbsart == QLatin1String("SmallGroup");
}

QString esvWettbewerbsartIntern(const QString &schluessel, const QString &turnierart)
{
    if (esvIstSoloDuoStdLat(schluessel, turnierart))
        return schluessel == QLatin1String("Duo") ? QStringLiteral("Synchro Duo") : QStringLiteral("SoloStdLat");
    if (schluessel.isEmpty() || schluessel == QLatin1String("Einzel"))
        return QStringLiteral("Einzel");
    if (schluessel == QLatin1String("FormationStdLat"))
        return QStringLiteral("Formation");
    return schluessel; // JMC: der Schlüssel der ESV, so kennt ihn auch die Ergebnisdatei (esv/zuordnung.h)
}

QString esvWettbewerbsartLang(const QString &schluessel)
{
    static const QList<std::pair<const char *, const char *>> tabelle{
        {"FormationStdLat", "Formation"}, {"FormationJMC", "Formation JMC"}, {"SmallGroup", "Small Group"},
        {"Solo", "Solo"},                 {"SoloMaennlich", "Solo männlich"}, {"SoloWeiblich", "Solo weiblich"},
        {"Duo", "Duo"},                   {"Mannschaft", "Mannschaft"}};
    for (const auto &[kurz, name] : tabelle)
        if (schluessel == QLatin1String(kurz))
            return QString::fromUtf8(name);
    return schluessel == QLatin1String("Einzel") ? QString() : schluessel;
}

QString esvTurnierformIntern(const EsvTurnier &t)
{
    // Die ESV nennt das Einladungsturnier ET; im Regelwerk des Programms heißt es EL (ET ist dort der Einzeltanzwettbewerb).
    if (t.turnierform == QLatin1String("ET"))
        return QStringLiteral("EL");
    // Liga- und Aufstiegsturnier der 1. Bundesliga: eigene Formen mit acht Wertungsrichtern (TSO D 8.1.9).
    if (t.wettbewerbsart == QLatin1String("FormationStdLat") && (t.turnierform == QLatin1String("LT") || t.turnierform == QLatin1String("AT"))
        && t.startklasseLiga == QLatin1String("1BL"))
        return t.turnierform + QStringLiteral("1");
    return t.turnierform;
}

QString esvTurnierKurz(const EsvTurnier &t)
{
    const QString tanz = esvEinzeltanz(t.turnierart); // Klasse E: „Hauptgruppe E Tango“
    const bool synchro = t.wettbewerbsart == QLatin1String("Duo") && esvIstSoloDuoStdLat(t.wettbewerbsart, t.turnierart);
    return QStringList{synchro ? QStringLiteral("Synchro Duo") : esvWettbewerbsartLang(t.wettbewerbsart), esvStartgruppeLang(t.startgruppe), esvLigaLang(t.startklasseLiga),
                       tanz.isEmpty() ? esvTurnierartLang(t.turnierart) : tanz}
        .join(QLatin1Char(' '))
        .simplified();
}

bool esvTurnierUebernehmbar(const EsvTurnier &t, QString *grund)
{
    const auto nein = [&](const QString &g) {
        if (grund)
            *grund = g;
        return false;
    };
    const QString art = t.wettbewerbsart.isEmpty() ? QStringLiteral("Einzel") : t.wettbewerbsart;
    QStringList arten;
    if (art == QLatin1String("Einzel"))
        arten = {QStringLiteral("Std"), QStringLiteral("Lat"), QStringLiteral("Kmb")};
    else if (art == QLatin1String("FormationStdLat"))
        arten = {QStringLiteral("Std"), QStringLiteral("Lat")};
    else if (esvIstSoloDuoStdLat(art, t.turnierart))
        return true;
    else if (esvIstJmc(art))
        arten = {QStringLiteral("JMC"), QStringLiteral("Jazz")};
    else
        return nein(EsvVeranstaltungslader::tr("Wettbewerbsart „%1“ übernimmt das Programm aus der ESV noch nicht.").arg(t.wettbewerbsart));
    if (art == QLatin1String("Einzel") && !esvEinzeltanz(t.turnierart).isEmpty()) // Klasse E
        return true;
    if (!arten.contains(t.turnierart))
        return nein(EsvVeranstaltungslader::tr("Turnierart „%1“ führt das Programm in dieser Wettbewerbsart nicht.").arg(t.turnierart));
    return true;
}

namespace {

Person personAus(const EsvPerson &p)
{
    return Person{ss(QStringList{p.titel, p.vorname}.join(QLatin1Char(' ')).simplified()), ss(p.nachname), ss(p.id), ss(p.wdsfMin)};
}

// Name, Musik und Aufstellung eines Teams; `vorher` ist der bisherige Stand.
void fuelleTeam(Starter &s, const EsvStarter &es, const Starter &vorher)
{
    s.teamname = ss(es.teamName.isEmpty() ? es.club.name : es.teamName);
    s.trainer = es.trainer.isEmpty() ? vorher.trainer : ss(es.trainer);
    s.musikthema = es.musikTitel.isEmpty() ? vorher.musikthema : ss(es.musikTitel);
    for (const EsvPerson &p : es.personen)
        s.aufstellung.push_back({personAus(p), ss(p.geschlecht), ss(p.nationalitaet), p.startaufstellung, false});
    if (es.personen.isEmpty() && aktiveBearbeitbar(vorher))
        s.aufstellung = vorher.aufstellung; // von Hand eingetragen
    s.aufstellungMin = es.aufstellungMin;
    s.aufstellungMax = es.aufstellungMax;
    s.aufstellungAusland = es.aufstellungAusland;
    // Die geprüfte Startkarte bleibt, auch wenn die ESV inzwischen eine neuere führt.
    if (const bool dieselbe = vorher.paarId == std::to_string(es.id); !dieselbe || vorher.startkarte < 0)
        s.startkarte = es.aufstellungVersion;
    s.startkarteEsv = es.aufstellungVersion;
}

void fuellePersonen(Starter &s, const EsvStarter &es, const Starter &vorher)
{
    // Reihenfolge der ESV; bei einem gemischten Paar der Herr zuerst.
    EsvPerson erste = es.personen.first(), zweite = es.personen.value(1);
    if (es.personen.size() == 2 && erste.geschlecht == QLatin1String("w") && zweite.geschlecht == QLatin1String("m"))
        std::swap(erste, zweite);
    s.partner = personAus(erste);
    if (es.personen.size() == 2)
        s.partnerin = personAus(zweite);
    for (const auto &[neu, alt] : {std::pair{&s.partner, &vorher.partner}, std::pair{&s.partnerin, &vorher.partnerin}})
        if (neu->wdsfId.empty() && neu->dtvId == alt->dtvId)
            neu->wdsfId = alt->wdsfId;
}

Startbuchstand startbuchAus(const EsvStartbuch &sb)
{
    Startbuchstand st;
    st.turnierart = ss(esvTurnierartLang(sb.turnierart));
    st.startgruppe = ss(esvStartgruppeLang(sb.startgruppe));
    st.startklasse = ss(sb.startklasse.isEmpty() ? esvLigaLang(sb.startliga) : sb.startklasse); // Formation: die Liga
    st.punkte = sb.punkteIst;
    st.platzierungen = sb.platzierungenIst;
    st.zielPunkte = sb.punkteZiel;
    st.zielPlatzierungen = sb.platzierungenZiel;
    st.platzierungBis = std::max(0, sb.platzierungBis);
    st.quelle = "Startliste ESV";
    st.stand = ss(QDate::currentDate().toString(Qt::ISODate));
    st.verwarnungSchritt = sb.verwarnungSchrittbegrenzung;
    return st;
}

// Stammdaten, Startbuch und Aufstellung eines Starters der ESV; id, Nummer und Meldungen bleiben, wie sie sind.
// `gruppenturnier`: gemeldet zu Formation oder Small Group. false: ohne Personen und ohne Team geliefert.
bool fuelleStarter(Starter &s, const EsvStarter &es, bool gruppenturnier)
{
    const bool gruppe = gruppenturnier || es.team || es.personen.size() > 2;
    if (!gruppe && es.personen.isEmpty())
        return false;
    s.ausEsv = true;
    s.art = gruppe ? StarterArt::Team : es.personen.size() == 1 ? StarterArt::Einzel : StarterArt::Paar;
    const Starter vorher = s; // was die ESV nicht nennt, darf ein erneuter Abruf nicht löschen
    s.partner = {};
    s.partnerin = {};
    s.aufstellung.clear();
    s.aufstellungMin = s.aufstellungMax = s.aufstellungAusland = -1;
    if (gruppe)
        fuelleTeam(s, es, vorher);
    else
        fuellePersonen(s, es, vorher);
    s.verein = vereinAus(es.club, es.staat.isEmpty() ? QStringLiteral("GER") : es.staat);
    s.paarId = std::to_string(es.id);
    s.startbuch.clear();
    for (const EsvStartbuch &sb : es.startbuch)
        s.startbuch.push_back(startbuchAus(sb));
    return true;
}

QString starterKurz(const EsvStarter &es)
{
    Starter s;
    return fuelleStarter(s, es, false) ? QString::fromStdString(anzeigename(s)) : QString::number(es.id);
}

bool gestartet(const Turnier &t);

bool enthaelt(const std::vector<Aktiver> &l, const std::string &schluessel)
{
    return std::ranges::any_of(l, [&](const Aktiver &a) { return aktivenschluessel(a) == schluessel; });
}

// Wer für das Team in begonnenen Turnieren schon getanzt hat; nichts, wenn keines begonnen hat.
std::optional<std::set<std::string>> schonGetanzt(const Veranstaltung &v, int starterId)
{
    std::optional<std::set<std::string>> getanzt;
    for (const Turnier &t : v.turniere) {
        if (!meldungVon(t, starterId) || !gestartet(t))
            continue;
        if (!getanzt)
            getanzt.emplace();
        for (const Runde &r : t.runden)
            for (const Rundenaufstellung &a : r.aufstellungen)
                if (a.starterId == starterId)
                    getanzt->insert(a.aktive.begin(), a.aktive.end());
    }
    return getanzt;
}

// Team: Wer hier aufgestellt ist, bleibt es, soweit die ESV ihn noch nennt; neue Startende der ESV rücken vor Beginn nur ein, wenn
// das ihre Vorgabe ergibt (ein Tausch ohne eigene Wahl). Hat ein Turnier des Teams begonnen, bleibt auch in der Liste, wer getanzt hat.
// false: Die Aufstellung weicht jetzt von der ESV ab.
bool behalteAufstellung(const Veranstaltung &v, Starter &s, const Starter &vorher)
{
    const std::vector<std::string> bisher = aufgestellte(vorher);
    const std::set<std::string> gewaehlt(bisher.begin(), bisher.end());
    const std::optional<std::set<std::string>> getanzt = schonGetanzt(v, s.id);
    if (getanzt)
        for (const Aktiver &a : vorher.aufstellung)
            if (const std::string k = aktivenschluessel(a); (gewaehlt.contains(k) || getanzt->contains(k)) && !enthaelt(s.aufstellung, k)) {
                s.aufstellung.push_back(a);
                s.aufstellung.back().startet = false; // laut ESV
            }
    if (gewaehlt.empty())
        return true;
    std::set<std::string> esv, bleibt, mitNeuen;
    for (const Aktiver &a : s.aufstellung) {
        const std::string k = aktivenschluessel(a);
        if (a.startet)
            esv.insert(k);
        if (gewaehlt.contains(k))
            bleibt.insert(k);
        if (gewaehlt.contains(k) || (a.startet && !enthaelt(vorher.aufstellung, k)))
            mitNeuen.insert(k);
    }
    if (bleibt.empty() || bleibt == esv || (!getanzt && mitNeuen == esv))
        return true;
    for (Aktiver &a : s.aufstellung)
        a.startet = bleibt.contains(aktivenschluessel(a));
    return false;
}

// Von der ESV geliefert und schon im Programm: Stammdaten der ESV, aber was nur die WDSF nennt, bleibt.
// false: Die Aufstellung des Teams bleibt anders als bei der ESV.
bool ergaenzeStarter(Veranstaltung &v, Starter &s, const Starter &neu, const EsvStarter &es, bool gruppe)
{
    const Starter vorher = s;
    bool getauscht = false;
    const bool dieselben = gleichePersonen(vorher, neu, &getauscht) != Gleichheit::Nein;
    fuelleStarter(s, es, gruppe);
    if (s.verein.name.empty())
        s.verein = vorher.verein;
    if (es.staat.isEmpty() && !vorher.verein.nation.empty())
        s.verein.nation = vorher.verein.nation;
    if (s.art == StarterArt::Team) {
        // Ältere Dateien führen die Team-ID der WDSF in der Paar-ID.
        const bool vonWdsf = std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) {
            const Meldung *m = meldungVon(t, s.id);
            return m && m->wdsfTeilnehmer > 0;
        });
        if (!vorher.ausEsv && s.wdsfKennung.empty() && vonWdsf)
            s.wdsfKennung = vorher.paarId;
        return es.personen.isEmpty() || behalteAufstellung(v, s, vorher);
    }
    if (!dieselben)
        return true;
    const auto ergaenze = [](Person &p, const Person &alt) {
        if (p.wdsfId.empty())
            p.wdsfId = alt.wdsfId;
        if (p.vorname.empty() && p.nachname.empty()) {
            p.vorname = alt.vorname;
            p.nachname = alt.nachname;
        }
    };
    ergaenze(s.partner, getauscht ? vorher.partnerin : vorher.partner);
    ergaenze(s.partnerin, getauscht ? vorher.partner : vorher.partnerin);
    return true;
}

bool istWdsfTurnier(const Turnier &t) { return !t.wdsfNummer.empty() || verbandDesTurniers(t) == Verband::WDSF; }

// WDSF-Nummer der ESV am Turnier. Es gilt dann als WDSF-Turnier, mit der Startgruppe in deren Schreibweise. Geht das nicht
// mehr, bleibt es beim DTV: false.
bool setzeWdsfNummer(const Veranstaltung &v, Turnier &t, const EsvTurnier &et)
{
    if (et.wdsfTurnierId <= 0)
        return true;
    t.wdsfNummer = std::to_string(et.wdsfTurnierId);
    if (verbandDesTurniers(t) != Verband::WDSF && !verbandswechselHindernis(v, t, true).empty()) // nur WDSF
        return false;
    if (turnierHatBegonnen(t))
        return true;
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        t.zulassung = t.zulassung.empty() ? "WDSF" : "WDSF, " + t.zulassung;
    if (const QString g = wdsfGruppeZurDtvGruppe(QString::fromStdString(t.startgruppe)); !g.isEmpty())
        t.startgruppe = ss(g);
    return true;
}

QString turnierKurz(const Turnier &t)
{
    return QStringLiteral("%1 %2 %3")
        .arg(QString::fromStdString(t.startgruppe), QString::fromStdString(t.startklasse), QString::fromStdString(artImNamen(t)))
        .simplified();
}

QString gesperrtText(const EsvStarter &es, const Turnier &t)
{
    return EsvVeranstaltungslader::tr("%1: Startsperre laut ESV, Meldung zu %2 entfernt.").arg(starterKurz(es), turnierKurz(t));
}

// Lizenzen aller Beteiligten mit DTV-ID aus der Gesamtliste; ohne ID wird nichts geprüft (1.4.2).
void merkeLizenzen(Veranstaltung &v, const EsvVeranstaltungsdaten &daten)
{
    if (daten.lizenztraeger.isEmpty())
        return;
    QHash<QString, const EsvLizenztraeger *> nach;
    for (const EsvLizenztraeger &l : daten.lizenztraeger)
        nach.insert(l.id, &l);
    const auto merke = [&](const std::string &id, EsvLizenzstand &ziel) {
        if (id.empty())
            return;
        if (daten.lizenzjahr != daten.lizenzjahrGefragt && !ziel.abgerufen.empty() && ziel.jahr == daten.lizenzjahrGefragt)
            return; // der Stand für das richtige Jahr geht vor
        const EsvLizenztraeger *l = nach.value(QString::fromStdString(id));
        ziel = {};
        ziel.abgerufen = ss(QDate::currentDate().toString(Qt::ISODate));
        ziel.jahr = daten.lizenzjahr;
        ziel.unbekannt = !l;
        for (const QString &x : l ? l->lizenzen : QStringList())
            ziel.lizenzen.push_back(ss(x));
    };
    for (Wertungsrichter &w : v.wertungsrichter)
        merke(w.verbandsId, w.esvLizenzen);
    for (Funktionaer &f : v.funktionaere)
        merke(f.verbandsId, f.esvLizenzen);
}

// Flächen der ESV, die es noch nicht gibt; Kürzel → id im Programm.
QHash<QString, int> legeFlaechenAn(Veranstaltung &v, const EsvVeranstaltung &e)
{
    QHash<QString, int> ids;
    for (const EsvFlaeche &f : e.flaechen) {
        const auto da = std::find_if(v.flaechen.begin(), v.flaechen.end(), [&](const Flaeche &x) { return x.kuerzel == ss(f.id); });
        if (da != v.flaechen.end()) {
            ids.insert(f.id, da->id);
            continue;
        }
        Flaeche neu;
        neu.id = naechsteId(v.flaechen);
        neu.kuerzel = ss(f.id);
        neu.belag = ss(f.typ);
        neu.laenge = f.laenge;
        neu.breite = f.breite;
        v.flaechen.push_back(neu);
        ids.insert(f.id, neu.id);
    }
    return ids;
}

// Wertungsrichter und Funktionäre der ESV anlegen oder unter den vorhandenen (von der WDSF) wiederfinden.
class Offiziellenanlage {
public:
    Offiziellenanlage(Veranstaltung &v, const EsvVeranstaltung &e, QStringList &hinweise) : m_v(v), m_hinweise(hinweise)
    {
        // Lizenzträger der Veranstaltung nach Personen-ID; Turniere nennen nur die IDs.
        for (const auto &l : e.wertungsrichter)
            m_personen.insert(l.id, l);
        for (const auto &l : e.funktionaere)
            m_personen.insert(l.id, l);
    }
    int richter(const QString &pid)
    {
        if (pid.isEmpty())
            return 0;
        const EsvLizenztraeger l = person(pid);
        if (const Wertungsrichter *da = vorhanden(m_v.wertungsrichter, l))
            return da->id;
        Wertungsrichter r = neu<Wertungsrichter>(l);
        r.id = naechsteId(m_v.wertungsrichter);
        const auto vergeben = [&](const std::string &k) {
            return std::any_of(m_v.wertungsrichter.begin(), m_v.wertungsrichter.end(), [&](const Wertungsrichter &x) { return x.kennung == k; });
        };
        int stelle = static_cast<int>(m_v.wertungsrichter.size());
        while (vergeben(r.kennung = wrKennung(stelle)))
            ++stelle;
        m_v.wertungsrichter.push_back(r);
        if (!r.ausEsv)
            m_hinweise << EsvVeranstaltungslader::tr("Wertungsrichter %1").arg(pid);
        return r.id;
    }
    int funktionaer(const QString &pid, const QString &funktion)
    {
        if (pid.isEmpty())
            return 0;
        const EsvLizenztraeger l = person(pid);
        if (const Funktionaer *da = vorhanden(m_v.funktionaere, l))
            return da->id;
        Funktionaer f = neu<Funktionaer>(l);
        f.id = naechsteId(m_v.funktionaere);
        f.funktion = ss(funktion);
        m_v.funktionaere.push_back(f);
        if (!f.ausEsv)
            m_hinweise << QStringLiteral("%1 %2").arg(funktion, pid);
        return f.id;
    }

private:
    EsvLizenztraeger person(const QString &pid) const
    {
        EsvLizenztraeger l = m_personen.value(pid);
        l.id = pid;
        return l;
    }
    template <typename P>
    P neu(const EsvLizenztraeger &l) const
    {
        P p;
        const bool benannt = m_personen.contains(l.id);
        p.name = ss(benannt ? ganzerName(l.titel, l.vorname, l.nachname) : l.id);
        p.verein = vereinAus(l.club, l.staat.isEmpty() ? QStringLiteral("GER") : l.staat);
        p.verbandsId = ss(l.id);
        p.wdsfId = ss(l.wdsfMin);
        p.ausEsv = benannt;
        return p;
    }
    template <typename P>
    P *vorhanden(std::vector<P> &liste, const EsvLizenztraeger &l)
    {
        return findeOffiziellen(liste, ss(l.id), ss(l.wdsfMin));
    }

    Veranstaltung &m_v;
    QStringList &m_hinweise;
    QHash<QString, EsvLizenztraeger> m_personen;
};

// Die geltende Startzeit: die korrigierte, sonst die angesetzte.
QString startzeit(const EsvTurnier &et) { return uhrzeit(et.startzeitKorrigiert.isEmpty() ? et.startzeit : et.startzeitKorrigiert); }

// Das Turnier, das aus diesem der ESV angelegt ist.
bool ausDiesem(const Turnier &t, const EsvTurnier &et) { return t.ausEsv && t.turnierNummer == std::to_string(et.id); }

// Was die ESV an einem Turnier anders führt als hier: nur nennen, eingetragen bleibt der hiesige Stand. Bei
// WDSF-Turnieren kommen Klasse und Wertungsgericht von der WDSF.
class Turniervergleich {
public:
    Turniervergleich(Veranstaltung &v, const EsvVeranstaltung &e, QStringList &hinweise) : m_v(v), m_hinweise(hinweise)
    {
        for (const auto &l : e.wertungsrichter)
            m_personen.insert(l.id, l);
        for (const auto &l : e.funktionaere)
            m_personen.insert(l.id, l);
    }
    void vergleiche(const Turnier &t, const EsvTurnier &et)
    {
        angabe(t, EsvVeranstaltungslader::tr("Startzeit"), startzeit(et), t.uhrzeit);
        if (et.von.isValid())
            angabe(t, EsvVeranstaltungslader::tr("Datum"), et.von.date().toString(Qt::ISODate), t.datum);
        if (!istWdsfTurnier(t)) {
            angabe(t, EsvVeranstaltungslader::tr("Startgruppe"), esvStartgruppeLang(et.startgruppe), t.startgruppe);
            angabe(t, EsvVeranstaltungslader::tr("Startklasse"), esvLigaLang(et.startklasseLiga), t.startklasse);
            wertungsgericht(t, et);
        }
        rolle(t, EsvVeranstaltungslader::tr("Turnierleiter"), et.turnierleiter, {t.rollen.turnierleiterId});
        rolle(t, EsvVeranstaltungslader::tr("Beisitzer"), et.beisitzer, t.rollen.beisitzerIds);
        rolle(t, EsvVeranstaltungslader::tr("Chairperson"), et.chairman, {t.rollen.chairmanId});
    }

private:
    QString name(const QString &pid) const
    {
        const EsvLizenztraeger l = m_personen.value(pid);
        const QString n = ganzerName(l.titel, l.vorname, l.nachname);
        return n.isEmpty() ? pid : n;
    }
    template <typename P>
    int hier(std::vector<P> &liste, const QString &pid) const
    {
        const auto *p = findeOffiziellen(liste, ss(pid), ss(m_personen.value(pid).wdsfMin));
        return p ? p->id : -1;
    }
    template <typename P>
    static QString namen(const std::vector<P> &liste, const std::vector<int> &ids)
    {
        QStringList l;
        for (const P &p : liste)
            if (std::find(ids.begin(), ids.end(), p.id) != ids.end())
                l << QString::fromStdString(p.name);
        return l.join(QStringLiteral(", "));
    }
    void nenne(const Turnier &t, const QString &was, const QString &dort, const QString &da)
    {
        m_hinweise << EsvVeranstaltungslader::tr("%1: %2 laut ESV jetzt „%3“, eingetragen ist „%4“; bitte prüfen.").arg(turnierKurz(t), was, dort, da);
    }
    void angabe(const Turnier &t, const QString &was, const QString &dort, const std::string &da)
    {
        if (!dort.isEmpty() && dort != QString::fromStdString(da))
            nenne(t, was, dort, QString::fromStdString(da));
    }
    void wertungsgericht(const Turnier &t, const EsvTurnier &et)
    {
        std::set<int> dort;
        QStringList l;
        for (const QString &pid : et.wertungsrichter) {
            dort.insert(hier(m_v.wertungsrichter, pid));
            l << name(pid);
        }
        if (!l.isEmpty() && dort != std::set<int>(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end()))
            nenne(t, EsvVeranstaltungslader::tr("Wertungsrichter"), l.join(QStringLiteral(", ")), namen(m_v.wertungsrichter, t.wertungsrichterIds));
    }
    void rolle(const Turnier &t, const QString &was, const QString &pid, const std::vector<int> &ids)
    {
        if (!pid.isEmpty() && std::find(ids.begin(), ids.end(), hier(m_v.funktionaere, pid)) == ids.end())
            nenne(t, was, name(pid), namen(m_v.funktionaere, ids));
    }

    Veranstaltung &m_v;
    QStringList &m_hinweise;
    QHash<QString, EsvLizenztraeger> m_personen;
};

void nenneGeaendert(Veranstaltung &v, const EsvVeranstaltung &e, QStringList &hinweise)
{
    Turniervergleich vergleich(v, e, hinweise);
    for (const Turnier &t : v.turniere)
        for (const EsvTurnier &et : e.turniere)
            if (ausDiesem(t, et))
                vergleich.vergleiche(t, et);
}

struct EsvZuordnung {
    const EsvMeldung *meldung = nullptr;
    int starterId = 0;
    std::size_t turnier = 0; // Index in Veranstaltung::turniere
};

// Passen die Startnummern der ESV nur, wenn jedes Turnier für sich zählt? Dann hat ein Starter in
// zwei Turnieren verschiedene Nummern, oder zwei Starter derselben Art haben in verschiedenen
// Turnieren dieselbe. Doppelte Nummern innerhalb eines Turniers zählen hier nicht.
bool zaehltJeTurnier(const Veranstaltung &v, const QList<EsvZuordnung> &meldungen)
{
    QHash<int, int> nummerVon; // Starter-ID → Nummer
    QHash<std::pair<int, int>, EsvZuordnung> traeger; // Starterart, Nummer → erste Meldung damit
    for (const EsvZuordnung &z : meldungen) {
        const int nummer = z.meldung->startNr;
        if (nummer <= 0)
            continue;
        if (nummerVon.value(z.starterId, nummer) != nummer)
            return true;
        nummerVon.insert(z.starterId, nummer);
        const std::pair<int, int> schluessel{static_cast<int>(findeStarter(v, z.starterId)->art), nummer};
        const auto it = traeger.constFind(schluessel);
        if (it == traeger.constEnd())
            traeger.insert(schluessel, z);
        else if (it->starterId != z.starterId && it->turnier != z.turnier)
            return true;
    }
    return false;
}

// Turniere einer Sorte; der Bericht am Ende macht daraus eine Zeile. Einmal der Name, einmal mit Tag und ESV-Nr.,
// weil Turniere gleich heißen können.
struct Betroffen {
    QStringList namen, einzeln;
};

// Wie ein Turnier der ESV im Bericht heißt.
struct Turniernennung {
    QString kurz, lang;

    Turniernennung(const EsvTurnier &et, const QDate &beginn) : kurz(esvTurnierKurz(et))
    {
        const QDate tag = et.von.isValid() ? et.von.date() : beginn;
        QStringList angaben{tag.toString(QStringLiteral("dd.MM.")), startzeit(et), QStringLiteral("ESV-Nr. %1").arg(et.id)};
        angaben.removeAll(QString());
        lang = QStringLiteral("%1 (%2)").arg(kurz, angaben.join(QStringLiteral(", ")));
    }
    void merke(Betroffen &x, const QString &dazu = {}) const
    {
        x.namen << kurz;
        x.einzeln << (dazu.isEmpty() ? lang : QStringLiteral("%1: %2").arg(lang, dazu));
    }
};

QString wettbewerbsartDerEsv(const EsvTurnier &et) { return et.wettbewerbsart.isEmpty() ? QStringLiteral("Einzel") : et.wettbewerbsart; }

// Ohne Regelwerk alle Tänze der Turnierart; D- und C-Klassen tanzen weniger.
std::vector<std::string> alleTaenze(const std::string &turnierart)
{
    static const std::vector<std::string> standard{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    static const std::vector<std::string> latein{"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
    std::vector<std::string> taenze;
    if (turnierart != "Latein")
        taenze = standard;
    if (turnierart != "Standard")
        taenze.insert(taenze.end(), latein.begin(), latein.end());
    return taenze;
}

// Legt eine Veranstaltung aus den Daten der ESV an und führt den Bericht darüber.
class Veranstaltungsanlage {
public:
    explicit Veranstaltungsanlage(const EsvVeranstaltungsdaten &daten) : m_daten(daten), m_e(daten.veranstaltung), m_offizielle(m_v, m_e, m_nurNummer)
    {
        m_v.titel = ss(m_e.titel.isEmpty() ? QStringLiteral("%1 %2").arg(m_e.staetteOrt).arg(m_e.von.year()).simplified() : m_e.titel);
        m_v.datumVon = ss(m_e.von.toString(Qt::ISODate));
        m_v.datumBis = ss((m_e.bis.isValid() ? m_e.bis : m_e.von).toString(Qt::ISODate));
        m_v.turnierstaette = {ss(m_e.staetteName), ss(m_e.staetteAnschrift), ss(m_e.staettePlz), ss(m_e.staetteOrt)};
        m_v.veranstalter = vereinAus(m_e.veranstalter, QStringLiteral("GER"));
        m_v.ausrichter = vereinAus(m_e.ausrichter, QStringLiteral("GER"));
        m_v.esv = {m_e.id, daten.startliste.status, ss(QDateTime::currentDateTime().toString(Qt::ISODate))};
        belegeRegelwerkVor(m_v);
        m_flaechen = legeFlaechenAn(m_v, m_e);
    }
    Veranstaltungsanlage(const Veranstaltungsanlage &) = delete; // m_offizielle verweist auf m_v
    Veranstaltungsanlage &operator=(const Veranstaltungsanlage &) = delete;

    Veranstaltung lege(const QList<int> &auswahl)
    {
        uebernimmTurniere(auswahl);
        for (const EsvStarter &es : m_daten.startliste.starter)
            uebernimmStarter(es);
        uebernimmMeldungen();
        m_b.wertungsrichter = static_cast<int>(m_v.wertungsrichter.size());
        merkeLizenzen(m_v, m_daten);
        normalisiere(m_v);
        return m_v;
    }
    // Erst was fehlt, dann was zu tun ist, dann der Stand.
    EsvImportbericht bericht()
    {
        berichteFehlendes();
        berichteAufgaben();
        berichteStand();
        for (const Importpunkt &p : std::as_const(m_b.punkte))
            m_b.hinweise << importText(p);
        return m_b;
    }

private:
    void uebernimmTurniere(const QList<int> &auswahl)
    {
        QList<EsvTurnier> sortiert = m_e.turniere;
        std::stable_sort(sortiert.begin(), sortiert.end(), [](const EsvTurnier &x, const EsvTurnier &y) {
            return x.von.date() != y.von.date() ? x.von.date() < y.von.date() : startzeit(x) < startzeit(y);
        });
        for (const EsvTurnier &et : std::as_const(sortiert))
            if (auswahl.isEmpty() || auswahl.contains(et.id))
                uebernimmTurnier(et);
        // Wertungsrichter der Veranstaltung, die noch keinem Turnier zugeteilt sind, stehen trotzdem bereit.
        for (const auto &l : m_e.wertungsrichter)
            m_offizielle.richter(l.id);
    }
    void uebernimmTurnier(const EsvTurnier &et)
    {
        const Turniernennung nennung(et, m_e.von);
        QString grund;
        if (!esvTurnierUebernehmbar(et, &grund)) {
            nennung.merke(m_nichtUebernommen, grund);
            return;
        }
        Turnier t = grunddaten(et);
        if (!t.wdsfNummer.empty())
            nennung.merke(m_wdsf);
        belegeTaenze(t, et, nennung);
        if (!et.startgebuehr.isEmpty()) {
            if (const Cent c = cent(et.startgebuehr); c >= 0)
                t.startgeld = c;
            else
                nennung.merke(m_gebuehren, QStringLiteral("„%1“").arg(et.startgebuehr));
        }
        if (!et.bemerkungen.isEmpty())
            m_bemerkungen << QStringLiteral("%1: %2").arg(nennung.lang, et.bemerkungen);
        teileOffizielleZu(t, et);
        m_turnierIndex.insert(et.id, static_cast<int>(m_v.turniere.size()));
        if (esvIstGruppe(wettbewerbsartDerEsv(et)))
            m_gruppenturniere.insert(et.id);
        m_v.turniere.push_back(std::move(t));
        ++m_b.turniere;
    }
    Turnier grunddaten(const EsvTurnier &et) const
    {
        Turnier t;
        t.id = naechsteId(m_v.turniere);
        t.titel = ss(et.titel);
        const QString art = wettbewerbsartDerEsv(et);
        t.wettbewerbsart = ss(esvWettbewerbsartIntern(art, et.turnierart));
        t.turnierform = ss(esvTurnierformIntern(et));
        t.startgruppe = ss(esvStartgruppeLang(et.startgruppe));
        t.startklasse = ss(esvLigaLang(et.startklasseLiga));
        t.turnierart = ss(esvTurnierartLang(et.turnierart));
        if (esvIstSoloDuoStdLat(art, et.turnierart))
            t.esvWettbewerbsart = ss(art); // die Kennung gibt die ESV vor, sie geht so zurück
        t.datum = ss((et.von.isValid() ? et.von.date() : m_e.von).toString(Qt::ISODate));
        t.uhrzeit = ss(startzeit(et));
        t.ausEsv = true;
        t.esvNachmeldung = m_daten.startliste.nachmeldungen.contains(et.id);
        t.digitaleAufstellung = m_daten.startliste.digitaleStartaufstellung.contains(et.id);
        t.turnierNummer = std::to_string(et.id); // ESV-Turnier-ID, Schlüssel für den Ergebnis-Upload
        t.zulassung = ss(et.zulassung.join(QStringLiteral(", ")));
        t.esvRanglistenId = ss(et.ranglistenId);
        setzeWdsfNummer(m_v, t, et);
        t.flaecheId = m_flaechen.value(et.flaeche);
        t.ablauf.turnierrang = et.turnierrang == 1 ? "I" : et.turnierrang == 2 ? "II" : "";
        return t;
    }
    void belegeTaenze(Turnier &t, const EsvTurnier &et, const Turniernennung &nennung)
    {
        const QString art = wettbewerbsartDerEsv(et);
        const bool einzel = art == QLatin1String("Einzel"), soloDuo = esvIstSoloDuoStdLat(art, et.turnierart);
        const Wettbewerbsart *w = regelnDesTurniers(m_v, t).wettbewerbsart(t.wettbewerbsart);
        // Klasse E: Die ESV nennt den einen Tanz (TSO F I 3.2) als Turnierart, z. B. „TG“.
        if (const QString tanz = einzel || soloDuo ? esvEinzeltanz(et.turnierart) : QString(); !tanz.isEmpty())
            t.taenze = {ss(tanz)};
        else if (w)
            t.taenze = w->vorbelegteTaenze(t.turnierart, t.startklasse, t.startgruppe);
        if (soloDuo && !w)
            nennung.merke(verbandDesTurniers(t) == Verband::WDSF ? m_wdsfSolo : m_dtvSolo);
        if (!einzel && !soloDuo) {
            belegeVortrag(t, w, esvIstJmc(art, et.turnierart), nennung);
            return;
        }
        if (!t.taenze.empty())
            return;
        if (const int n = w ? w->tanzanzahl(t.turnierart, t.startklasse) : 0) {
            // Klasse E nur mit Standard oder Latein statt eines Tanzes: Dann ist er zu wählen.
            nennung.merke(m_tanzWaehlen, EsvVeranstaltungslader::tr("Anzahl nach dem Regelwerk: %1").arg(n));
            return;
        }
        t.taenze = alleTaenze(t.turnierart);
        if (!soloDuo || w) // sonst steht es schon beim Regelwerk
            nennung.merke(m_taenzePruefen);
    }
    // Formation und JMC zeigen eine Choreografie je Runde.
    void belegeVortrag(Turnier &t, const Wettbewerbsart *w, bool jmc, const Turniernennung &nennung)
    {
        if (t.taenze.empty())
            t.taenze = {"Vortrag"};
        if (jmc && !w)
            nennung.merke(m_jmcOhne);
        // Die ESV kennt bei der 2. Bundesliga keine Staffel; das Regelwerk führt sie je Staffel.
        if (w && std::find(w->startklassen.begin(), w->startklassen.end(), t.startklasse) == w->startklassen.end())
            nennung.merke(m_ligen, QStringLiteral("„%1“").arg(QString::fromStdString(t.startklasse)));
    }
    void teileOffizielleZu(Turnier &t, const EsvTurnier &et)
    {
        for (const QString &pid : et.wertungsrichter)
            if (const int id = m_offizielle.richter(pid); id && std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), id) == t.wertungsrichterIds.end())
                t.wertungsrichterIds.push_back(id);
        t.rollen.turnierleiterId = m_offizielle.funktionaer(et.turnierleiter, EsvVeranstaltungslader::tr("Turnierleiter"));
        if (const int id = m_offizielle.funktionaer(et.beisitzer, EsvVeranstaltungslader::tr("Beisitzer")))
            t.rollen.beisitzerIds.push_back(id);
        t.rollen.chairmanId = m_offizielle.funktionaer(et.chairman, EsvVeranstaltungslader::tr("Chairperson"));
    }

    void uebernimmStarter(const EsvStarter &es)
    {
        // Meldungen mit Startsperre kommen gar nicht erst in die Startliste (Zertifizierungsanforderung 1.2.4).
        QList<const EsvMeldung *> hier;
        bool gruppe = false;
        for (const EsvMeldung &m : es.meldungen) {
            if (!m_turnierIndex.contains(m.turnierId))
                continue;
            if (m.startsperre) {
                merkeGesperrt(es, m);
                continue;
            }
            hier << &m;
            gruppe = gruppe || m_gruppenturniere.contains(m.turnierId);
        }
        if (hier.isEmpty())
            return;
        Starter neu;
        if (!fuelleStarter(neu, es, gruppe)) {
            m_ohneNamen << QStringLiteral("Starter-ID %1").arg(es.id);
            return;
        }
        neu.id = naechsteId(m_v.starter);
        m_v.starter.push_back(neu);
        ++m_b.starter;
        for (const EsvMeldung *em : std::as_const(hier))
            m_meldungen << EsvZuordnung{em, neu.id, static_cast<std::size_t>(m_turnierIndex.value(em->turnierId))};
    }
    void merkeGesperrt(const EsvStarter &es, const EsvMeldung &m)
    {
        Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnierIndex.value(m.turnierId))];
        m_gesperrt << EsvVeranstaltungslader::tr("%1 zu %2").arg(starterKurz(es), turnierKurz(t));
        if (Starter x; istWdsfTurnier(t) && fuelleStarter(x, es, m_gruppenturniere.contains(m.turnierId)))
            t.esvGesperrt.push_back(x);
    }
    void uebernimmMeldungen()
    {
        m_nummernJeTurnier = zaehltJeTurnier(m_v, m_meldungen);
        if (m_nummernJeTurnier)
            m_v.startnummernModus = StartnummernModus::JeTurnier;
        // Erst die Meldungen mit Nummer der ESV, damit keine selbst vergebene Nummer im Weg ist.
        std::stable_partition(m_meldungen.begin(), m_meldungen.end(), [](const EsvZuordnung &z) { return z.meldung->startNr > 0; });
        for (const EsvZuordnung &z : std::as_const(m_meldungen))
            uebernimmMeldung(z);
        // Reihenfolge der Startliste wiederherstellen; die IDs steigen mit ihr.
        for (Turnier &t : m_v.turniere)
            std::stable_sort(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &x, const Meldung &y) { return x.starterId < y.starterId; });
    }
    void uebernimmMeldung(const EsvZuordnung &z)
    {
        const EsvMeldung &em = *z.meldung;
        Turnier &t = m_v.turniere[z.turnier];
        if (meldungVon(t, z.starterId))
            return;
        Meldung &m = melde(m_v, t, z.starterId);
        m.ausEsv = true;
        m.meldedatum = ss(em.bestaetigt.toString(Qt::ISODate));
        if (em.meldung) {
            ++m_b.meldungen;
        } else {
            m.status = Meldestatus::Abgemeldet;
            m.abmeldungAusEsv = true;
        }
        if (em.startNr > 0 && !setzeStartnummer(m_v, t, z.starterId, em.startNr))
            m_andereNummer << EsvVeranstaltungslader::tr("%1: Startnummer %2 der ESV ist schon vergeben; es bleibt bei %3.")
                                  .arg(QString::fromStdString(anzeigename(*findeStarter(m_v, z.starterId)))).arg(em.startNr).arg(m.startnummer);
    }

    void punkt(const QString &text, const QStringList &einzelheiten = {}) { m_b.punkte << Importpunkt{text, einzelheiten}; }
    static QString zahl(qsizetype n) { return EsvVeranstaltungslader::tr("%1 Turniere").arg(n); }
    void turniere(const Betroffen &x, const QString &satz)
    {
        if (!x.namen.isEmpty())
            punkt(satz.arg(importNennung(x.namen, zahl(x.namen.size()))), x.einzeln);
    }
    void liste(const QStringList &l, const QString &satz, const QString &mehrere)
    {
        if (!l.isEmpty())
            punkt(satz.arg(importNennung(l, mehrere.arg(l.size()))), l.size() > 3 ? l : QStringList());
    }
    void berichteFehlendes()
    {
        turniere(m_nichtUebernommen, EsvVeranstaltungslader::tr("Nicht übernommen: %1."));
        liste(m_gesperrt, EsvVeranstaltungslader::tr("Wegen Startsperre nicht übernommen: %1."), EsvVeranstaltungslader::tr("%1 Meldungen"));
        liste(m_ohneNamen, EsvVeranstaltungslader::tr("Von der ESV ohne Namen geliefert und nicht übernommen: %1."), EsvVeranstaltungslader::tr("%1 Starter"));
        if (!m_andereNummer.isEmpty())
            punkt(EsvVeranstaltungslader::tr("Andere Startnummer als bei der ESV, weil die Nummer schon vergeben ist: %1 Starter.").arg(m_andereNummer.size()), m_andereNummer);
        for (const QString &h : m_daten.hinweise)
            punkt(h);
    }
    void berichteAufgaben()
    {
        turniere(m_wdsf, EsvVeranstaltungslader::tr("WDSF: %1. „WDSF aktualisieren“ unten in der Statusleiste holt Offizielle und Startlisten dazu."));
        // Turniere der WDSF rechnen nach deren Regelwerk; eine andere TSO hilft ihnen nicht.
        turniere(m_wdsfSolo, EsvVeranstaltungslader::tr("Solo und Synchro Duo der WDSF: %1. Bitte Wettbewerbsart und Tänze in den Turnierdaten wählen."));
        turniere(m_dtvSolo, EsvVeranstaltungslader::tr("Solo und Synchro Duo: %1. Das gewählte Regelwerk führt sie nicht; bitte die TSO 2027 wählen und die Tänze prüfen."));
        turniere(m_jmcOhne, EsvVeranstaltungslader::tr("JMC: %1. Das gewählte Regelwerk führt JMC nicht; bitte die TSO 2027 wählen."));
        turniere(m_ligen, EsvVeranstaltungslader::tr("Liga oder Staffel in den Turnierdaten wählen, das Regelwerk führt die der ESV so nicht: %1."));
        turniere(m_tanzWaehlen, EsvVeranstaltungslader::tr("Die ESV nennt den Tanz nicht, bitte in den Turnierdaten wählen: %1."));
        turniere(m_taenzePruefen, EsvVeranstaltungslader::tr("Tänze in den Turnierdaten prüfen, eingetragen sind alle der Turnierart: %1."));
        turniere(m_gebuehren, EsvVeranstaltungslader::tr("Startgebühr von Hand eintragen, die ESV nennt sie nur als Text: %1."));
        liste(m_nurNummer, EsvVeranstaltungslader::tr("Namen nachtragen, die ESV nennt nur die Nummer: %1."), EsvVeranstaltungslader::tr("%1 Offizielle"));
    }
    void berichteStand()
    {
        if (!m_e.bemerkung.isEmpty()) {
            const bool kurz = m_e.bemerkung.size() <= 120 && !m_e.bemerkung.contains(QLatin1Char('\n'));
            punkt(kurz ? EsvVeranstaltungslader::tr("Bemerkung der ESV: %1").arg(m_e.bemerkung)
                       : EsvVeranstaltungslader::tr("Die ESV hat eine längere Bemerkung zur Veranstaltung, siehe Einzelheiten."),
                  kurz ? QStringList() : QStringList{m_e.bemerkung});
        }
        if (!m_bemerkungen.isEmpty())
            punkt(EsvVeranstaltungslader::tr("Bemerkungen der ESV zu %1, siehe Einzelheiten.").arg(zahl(m_bemerkungen.size())), m_bemerkungen);
        if (m_daten.startliste.status == 0)
            punkt(EsvVeranstaltungslader::tr("Die Meldungen haben bei der ESV noch nicht begonnen; die Startliste ist leer oder unvollständig."));
        else if (m_daten.startliste.status == 1)
            punkt(EsvVeranstaltungslader::tr("Der Meldestand ist noch nicht final. Den finalen gibt es frühestens am Tag vor dem Turnier."));
        if (m_nummernJeTurnier)
            punkt({}, {EsvVeranstaltungslader::tr("Die ESV nummeriert jedes Turnier für sich. Die Startnummern sind so übernommen; dieselbe Nummer kann "
                                                  "deshalb in mehreren Turnieren vorkommen.")});
    }

    const EsvVeranstaltungsdaten &m_daten;
    const EsvVeranstaltung &m_e;
    Veranstaltung m_v;
    EsvImportbericht m_b;
    Betroffen m_nichtUebernommen, m_ligen, m_tanzWaehlen, m_taenzePruefen, m_wdsfSolo, m_dtvSolo, m_jmcOhne, m_gebuehren, m_wdsf;
    QStringList m_nurNummer, m_bemerkungen, m_gesperrt, m_ohneNamen, m_andereNummer;
    QHash<QString, int> m_flaechen;
    Offiziellenanlage m_offizielle;
    QHash<int, int> m_turnierIndex; // ESV-Turnier-ID → Index in turniere
    QSet<int> m_gruppenturniere; // Formation, Small Group: Starter sind Teams
    QList<EsvZuordnung> m_meldungen;
    bool m_nummernJeTurnier = false;
};

} // namespace

Veranstaltung veranstaltungAusEsv(const EsvVeranstaltungsdaten &daten, const QList<int> &auswahl, EsvImportbericht *bericht)
{
    Veranstaltungsanlage anlage(daten);
    Veranstaltung v = anlage.lege(auswahl);
    if (bericht)
        *bericht = anlage.bericht();
    return v;
}

// --- Startliste erneut laden --------------------------------------------------

namespace {
bool gestartet(const Turnier &t)
{
    return turnierHatBegonnen(t) || t.ablauf.zustand == Ablaufzustand::Laeuft || t.ablauf.zustand == Ablaufzustand::Abgeschlossen;
}

// Wo die Meldungen eines Turniers stehen: im Turnier selbst oder, kombiniert, im führenden mit seiner ID als Ursprung.
struct Meldestelle {
    Turnier *turnier = nullptr;
    int ursprung = 0;
};
Meldestelle meldestelle(Veranstaltung &v, Turnier &t)
{
    Turnier &ort = meldeort(v, t);
    return {&ort, &ort == &t ? 0 : t.id};
}
} // namespace

QString esvMeldestandText(int status)
{
    return status == 0 ? EsvVeranstaltungslader::tr("Meldungen noch nicht begonnen") : status == 1 ? EsvVeranstaltungslader::tr("nicht final") : status == 2 ? EsvVeranstaltungslader::tr("final") : EsvVeranstaltungslader::tr("unbekannt");
}

bool esvMeldestandFehlt(const Veranstaltung &v, const QDate &heute)
{
    const QDate von = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate);
    const QDate bis = QDate::fromString(QString::fromStdString(v.datumBis), Qt::ISODate);
    return v.esv.veranstaltung > 0 && v.esv.status != 2 && von.isValid() && heute >= von.addDays(-1) && heute <= (bis.isValid() ? std::max(von, bis) : von);
}

QString esvAbgleichGrund(const Veranstaltung &v)
{
    if (v.esv.veranstaltung <= 0)
        return EsvVeranstaltungslader::tr("Diese Veranstaltung wurde nicht aus der ESV angelegt. Startlisten gibt es nur für Veranstaltungen, die über "
                     "„Aus der ESV …“ angelegt sind.");
    if (v.esv.status == 2)
        for (const Turnier &t : v.turniere)
            if (gestartet(t))
                return EsvVeranstaltungslader::tr("Der finale Meldestand ist geladen und %1 hat begonnen. Ab dann lässt sich die Startliste nicht mehr neu laden.")
                    .arg(turnierKurz(t));
    return {};
}

namespace {

// Ein Starter der ESV beim Abgleich: wie ihn die ESV führt und unter welcher id er hier steht (0: noch nicht).
struct Listenstarter {
    const EsvStarter &es;
    Starter neu;
    QString name;
    bool gruppe = false;
    int id = 0;
};

// Die neu geladene Startliste der ESV mit der Veranstaltung abgleichen.
class Startlistenabgleich {
public:
    Startlistenabgleich(Veranstaltung &v, const EsvVeranstaltungsdaten &daten, EsvAbgleichbericht &bericht) : m_v(v), m_daten(daten), m_b(bericht) {}

    void gleicheAb()
    {
        uebernimmKennungen();
        nenneGeaendert(m_v, m_daten.veranstaltung, m_b.hinweise);
        sammleTurniere();
        for (const EsvStarter &es : m_daten.startliste.starter)
            gleicheStarterAb(es);
        for (const int index : std::as_const(m_turniere))
            entferneNichtGenannte(m_v.turniere[static_cast<std::size_t>(index)]);
        entferneOhneMeldung();
        nenneOffenes();
        m_v.esv.status = m_daten.startliste.status;
        m_v.esv.geladen = ss(QDateTime::currentDateTime().toString(Qt::ISODate));
        merkeLizenzen(m_v, m_daten);
        normalisiere(m_v);
    }

private:
    Turnier *turnier(int esvId)
    {
        const auto it = m_turniere.constFind(esvId);
        return it == m_turniere.constEnd() ? nullptr : &m_v.turniere[static_cast<std::size_t>(*it)];
    }

    void uebernimmKennungen()
    {
        for (Turnier &t : m_v.turniere)
            for (const EsvTurnier &et : m_daten.veranstaltung.turniere)
                if (ausDiesem(t, et) && !et.ranglistenId.isEmpty())
                    t.esvRanglistenId = ss(et.ranglistenId);
        // Die WDSF-Nummer kann bei der ESV nachträglich dazukommen.
        for (Turnier &t : m_v.turniere)
            for (const EsvTurnier &et : m_daten.veranstaltung.turniere)
                if (ausDiesem(t, et) && et.wdsfTurnierId > 0)
                    uebernimmWdsfNummer(t, et);
    }
    void uebernimmWdsfNummer(Turnier &t, const EsvTurnier &et)
    {
        if (t.wdsfNummer.empty()) {
            const bool passt = setzeWdsfNummer(m_v, t, et);
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: WDSF-Nummer %2 aus der ESV übernommen.").arg(turnierKurz(t)).arg(et.wdsfTurnierId);
            if (!passt)
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: Das Turnier läuft weiter nach den Regeln des DTV, weil schon Runden angelegt sind oder es mit einem anderen kombiniert ist.").arg(turnierKurz(t));
        } else if (t.wdsfNummer != std::to_string(et.wdsfTurnierId)) {
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: Die ESV nennt die WDSF-Nummer %2, eingetragen ist %3; bitte prüfen.")
                                .arg(turnierKurz(t)).arg(et.wdsfTurnierId).arg(QString::fromStdString(t.wdsfNummer));
        }
    }
    void sammleTurniere()
    {
        for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
            Turnier &t = m_v.turniere[i];
            if (!t.ausEsv)
                continue;
            const int nummer = QString::fromStdString(t.turnierNummer).toInt();
            m_turniere.insert(nummer, static_cast<int>(i));
            t.esvNachmeldung = m_daten.startliste.nachmeldungen.contains(nummer);
            t.digitaleAufstellung = m_daten.startliste.digitaleStartaufstellung.contains(nummer);
            t.esvGesperrt.clear();
        }
    }

    void gleicheStarterAb(const EsvStarter &es)
    {
        Listenstarter l{es, {}, {}};
        bool betrifft = false;
        for (const EsvMeldung &m : es.meldungen)
            if (const Turnier *t = turnier(m.turnierId)) {
                betrifft = true;
                l.gruppe = l.gruppe || t->wettbewerbsart == "Formation" || t->wettbewerbsart == "FormationJMC" || t->wettbewerbsart == "SmallGroup";
            }
        if (!betrifft)
            return;
        if (!fuelleStarter(l.neu, es, l.gruppe)) {
            m_b.hinweise << EsvVeranstaltungslader::tr("Starter %1 der ESV kommt ohne Personen und ohne Team; nicht übernommen.").arg(es.id);
            return;
        }
        l.name = QString::fromStdString(anzeigename(l.neu));
        const Startertreffer treffer = findeTreffer(l);
        l.id = treffer.starterId;
        if (l.id) {
            aktualisiereStarter(l, treffer.art);
            nenneNeueStartkarte(l);
        }
        for (const EsvMeldung &em : es.meldungen)
            if (Turnier *t = turnier(em.turnierId))
                gleicheMeldungAb(l, em, *t);
    }
    // Schon da: an der Starter-ID; von Hand oder von der WDSF gemeldet: an DTV-Nummern und MIN.
    Startertreffer findeTreffer(const Listenstarter &l)
    {
        Startertreffer treffer;
        for (const EsvMeldung &m : l.es.meldungen)
            if (Turnier *t = turnier(m.turnierId)) {
                const Startertreffer x = findeGleichenStarter(m_v, l.neu, meldestelle(m_v, *t).turnier);
                if (x.art > treffer.art)
                    treffer = x;
            }
        return treffer;
    }
    void aktualisiereStarter(const Listenstarter &l, Gleichheit art)
    {
        Starter &s = *findeStarter(m_v, l.id);
        if (art == Gleichheit::Teilweise)
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: als derselbe Starter geführt wie %2, erkannt nur an einem Teil der Nummern; bitte prüfen.")
                                .arg(l.name, QString::fromStdString(anzeigename(s)));
        const std::string bisher = anzeigename(s);
        if (!ergaenzeStarter(m_v, s, l.neu, l.es, l.gruppe))
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: Die hier gewählte Aufstellung bleibt, sie weicht von der ESV ab; bitte unter „Aufstellungen …“ prüfen.")
                                .arg(l.name);
        if (anzeigename(s) != bisher)
            s.kurzname.clear(); // von Hand zum alten Namen eingetragen
        ++m_b.aktualisiert;
    }
    void nenneNeueStartkarte(const Listenstarter &l)
    {
        const Starter &s = *findeStarter(m_v, l.id);
        for (const EsvMeldung &m : l.es.meldungen) {
            Turnier *t = turnier(m.turnierId);
            if (!t || !m_daten.startliste.digitaleStartaufstellung.contains(m.turnierId))
                continue;
            if (const int geprueft = vorliegendeStartkarte(*meldestelle(m_v, *t).turnier, s); s.startkarteEsv > geprueft) {
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: Die ESV führt Startkarte Version %2, geprüft ist Version %3. Sie gilt weiter, bis unter "
                                                           "„Aufstellungen …“ die neue als geprüft bestätigt ist.")
                                    .arg(l.name).arg(s.startkarteEsv).arg(geprueft);
                return;
            }
        }
    }

    void gleicheMeldungAb(Listenstarter &l, const EsvMeldung &em, Turnier &t)
    {
        const Meldestelle ort = meldestelle(m_v, t);
        Meldung *m = l.id ? meldungVon(*ort.turnier, l.id) : nullptr;
        if (m && umgemeldet(l, em, ort, *m)) {
            // Ab- oder nachgemeldet bleibt sie; eine Abmeldung aus der ESV hebt der Abgleich unten auf.
            m->ursprungTurnierId = ort.ursprung;
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: bei der ESV zu %2 umgemeldet.").arg(l.name, turnierKurz(t));
        }
        if (m && m->ursprungTurnierId != ort.ursprung) {
            m_b.hinweise << EsvVeranstaltungslader::tr("%1 ist im kombinierten Turnier schon gemeldet; die Meldung zu %2 bleibt weg.").arg(l.name, turnierKurz(t));
            return;
        }
        // In einer älteren Datei im Partner liegen geblieben: hier nicht noch einmal anlegen.
        if (!m && l.id && !kombinationSperrtMeldung(m_v, t, l.id).empty()) {
            m_b.hinweise << l.name + QStringLiteral(": ") + QString::fromStdString(kombinationSperrtMeldung(m_v, t, l.id));
            return;
        }
        if (!m && l.id && !gestartet(*ort.turnier) && meldungVon(t, l.id))
            m = &melde(m_v, t, l.id);
        if (m)
            m_genannt.insert({t.id, l.id});
        if (gestartet(*ort.turnier)) {
            if (!m || em.startsperre || em.meldung == (m->status == Meldestatus::Abgemeldet))
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: %2 hat begonnen, die Meldung bleibt dort unverändert.").arg(l.name, turnierKurz(t));
        } else if (em.startsperre) {
            sperre(l, t, ort, m != nullptr);
        } else if (m) {
            uebernimmMeldestand(l, em, t, *m);
        } else {
            meldeNeu(l, em, t, ort);
        }
    }
    // Bei der ESV von einem der gemeinsam getanzten Turniere in das andere umgemeldet.
    bool umgemeldet(const Listenstarter &l, const EsvMeldung &em, const Meldestelle &ort, const Meldung &m)
    {
        if (m.ursprungTurnierId == ort.ursprung || !m.ausEsv || !em.meldung || em.startsperre || gestartet(*ort.turnier))
            return false;
        return std::none_of(l.es.meldungen.begin(), l.es.meldungen.end(), [&](const EsvMeldung &x) {
            const Turnier *t = turnier(x.turnierId);
            return x.meldung && t && t->id == ursprungDerMeldung(*ort.turnier, m);
        });
    }
    void sperre(const Listenstarter &l, Turnier &t, const Meldestelle &ort, bool gemeldet)
    {
        m_b.hinweise << gesperrtText(l.es, t);
        if (istWdsfTurnier(t))
            t.esvGesperrt.push_back(l.neu);
        if (gemeldet) {
            entferneMeldung(*ort.turnier, l.id);
            ++m_b.gesperrt;
        }
    }
    void uebernimmMeldestand(const Listenstarter &l, const EsvMeldung &em, const Turnier &t, Meldung &m)
    {
        const bool abgemeldet = m.status == Meldestatus::Abgemeldet;
        if (!em.meldung && !abgemeldet) {
            if (m.anwesenheit == Anwesenheit::Anwesend) {
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: laut ESV zu %2 abgemeldet, hier aber eingecheckt; bitte prüfen.").arg(l.name, turnierKurz(t));
            } else {
                m.status = Meldestatus::Abgemeldet;
                m.abmeldungAusEsv = true;
                ++m_b.abgemeldet;
            }
        } else if (em.meldung && abgemeldet && m.abmeldungAusEsv) {
            m.status = Meldestatus::Regulaer;
            ++m_b.neu;
        } else if (em.meldung && abgemeldet) {
            // Entschuldigt im Programm geht vor (1.2.3, 1.2.10).
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: im Programm zu %2 abgemeldet, laut ESV gemeldet; die Abmeldung bleibt.").arg(l.name, turnierKurz(t));
        }
        m.ausEsv = true;
        m.meldedatum = ss(em.bestaetigt.toString(Qt::ISODate));
        if (m.status != Meldestatus::Abgemeldet)
            m.abmeldungAusEsv = false;
    }
    void meldeNeu(Listenstarter &l, const EsvMeldung &em, Turnier &t, const Meldestelle &ort)
    {
        if (!l.id) {
            l.neu.id = l.id = naechsteId(m_v.starter);
            m_v.starter.push_back(l.neu);
        }
        const auto nurWdsf = [&](const Meldung &x) {
            const Starter *s = findeStarter(m_v, x.starterId);
            return x.wdsfTeilnehmer > 0 && s && !s->ausEsv;
        };
        if (em.meldung && istWdsfTurnier(t) && ohneWdsfNummer(*findeStarter(m_v, l.id)) && !m_ohneMin.contains(l.name)
            && std::any_of(ort.turnier->meldungen.begin(), ort.turnier->meldungen.end(), nurWdsf))
            m_ohneMin << l.name;
        Meldung &dazu = melde(m_v, t, l.id);
        dazu.ausEsv = true;
        dazu.meldedatum = ss(em.bestaetigt.toString(Qt::ISODate));
        dazu.status = em.meldung ? Meldestatus::Regulaer : Meldestatus::Abgemeldet;
        dazu.abmeldungAusEsv = !em.meldung;
        m_genannt.insert({t.id, l.id});
        ++(em.meldung ? m_b.neu : m_b.abgemeldet);
        if (em.startNr > 0 && !setzeStartnummer(m_v, *ort.turnier, l.id, em.startNr))
            m_b.hinweise << EsvVeranstaltungslader::tr("%1: Startnummer %2 der ESV ist schon vergeben; es bleibt bei %3.").arg(l.name).arg(em.startNr).arg(dazu.startnummer);
    }

    // Was die ESV nicht mehr nennt, fällt weg; von Hand Gemeldetes und begonnene Turniere bleiben.
    void entferneNichtGenannte(Turnier &t)
    {
        const Meldestelle ort = meldestelle(m_v, t);
        if (gestartet(*ort.turnier))
            return;
        std::vector<int> weg;
        for (const Meldung &m : ort.turnier->meldungen)
            if (m.ausEsv && m.ursprungTurnierId == ort.ursprung && !m_genannt.count({t.id, m.starterId}))
                weg.push_back(m.starterId);
        for (const int id : weg) {
            Meldung *m = meldungVon(*ort.turnier, id);
            const QString name = QString::fromStdString(anzeigename(*findeStarter(m_v, id)));
            if (m->anwesenheit == Anwesenheit::Anwesend) {
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: laut ESV nicht mehr zu %2 gemeldet, hier aber eingecheckt; bitte prüfen.").arg(name, turnierKurz(t));
            } else if (m->wdsfTeilnehmer > 0) {
                m->ausEsv = false;
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: laut ESV nicht mehr zu %2 gemeldet, steht aber in der Startliste der WDSF; die Meldung bleibt.").arg(name, turnierKurz(t));
            } else {
                entferneMeldung(*ort.turnier, id);
                m_b.hinweise << EsvVeranstaltungslader::tr("%1: laut ESV nicht mehr zu %2 gemeldet, Meldung entfernt.").arg(name, turnierKurz(t));
                ++m_b.entfernt;
            }
        }
    }
    // Starter der ESV ohne eine einzige Meldung, sofern keine Buchung an ihnen hängt.
    void entferneOhneMeldung()
    {
        std::vector<int> ohne;
        for (const Starter &s : m_v.starter)
            if (s.ausEsv && std::none_of(m_v.turniere.begin(), m_v.turniere.end(), [&](const Turnier &t) { return meldungVon(t, s.id) != nullptr; })
                && zahlungenDesStarters(m_v, s.id).empty())
                ohne.push_back(s.id);
        for (const int id : ohne)
            entferneStarter(m_v, id);
    }
    void nenneOffenes()
    {
        for (const EsvTurnier &et : m_daten.veranstaltung.turniere)
            if (!m_turniere.contains(et.id) && esvTurnierUebernehmbar(et))
                m_b.hinweise << EsvVeranstaltungslader::tr("%1 (ESV-Nr. %2) steht bei der ESV, aber nicht in dieser Veranstaltung.").arg(esvTurnierKurz(et)).arg(et.id);
        if (!m_ohneMin.isEmpty())
            m_b.hinweise.prepend(EsvVeranstaltungslader::tr("Die ESV nennt zu diesen Startern keine MIN (bei Teams: im Programm fehlt die WDSF-Kennung): %1. Sie lassen sich nicht "
                                     "mit der Startliste der WDSF abgleichen und werden neu angelegt. Stehen sie dort auch, sind sie danach doppelt: "
                                     "vorher beim Starter der WDSF die DTV-Nummern oder die Paar- bzw. Teamnummer nachtragen.")
                                   .arg(m_ohneMin.join(QStringLiteral("; "))));
        for (const int index : std::as_const(m_turniere))
            if (const Turnier &t = m_v.turniere[static_cast<std::size_t>(index)]; istWdsfTurnier(t))
                if (const QStringList l = doppeltGemeldet(m_v, t); !l.isEmpty())
                    m_b.hinweise << EsvVeranstaltungslader::tr("%1: doppelt gemeldet (gleiche DTV-Nummer oder MIN), bitte prüfen: %2.").arg(turnierKurz(t), l.join(QStringLiteral("; ")));
    }

    Veranstaltung &m_v;
    const EsvVeranstaltungsdaten &m_daten;
    EsvAbgleichbericht &m_b;
    QHash<int, int> m_turniere; // ESV-Turnier-ID → Index
    QStringList m_ohneMin; // neu aus der ESV in ein Turnier mit Startern der WDSF, ohne gemeinsame Nummer
    std::set<std::pair<int, int>> m_genannt; // Turnier-ID, Starter-ID
};

} // namespace

EsvAbgleichbericht aktualisiereAusEsv(Veranstaltung &v, const EsvVeranstaltungsdaten &daten)
{
    EsvAbgleichbericht b;
    b.fehler = esvAbgleichGrund(v);
    if (b.fehler.isEmpty() && daten.startliste.starter.isEmpty())
        b.fehler = EsvVeranstaltungslader::tr("Die ESV liefert eine leere Startliste. Der vorhandene Stand bleibt.");
    if (b.fehler.isEmpty())
        Startlistenabgleich(v, daten, b).gleicheAb();
    return b;
}

QString esvWettbewerbsartSchluessel(const Turnier &t)
{
    if (t.ausEsv && esv::istSoloDuoStdLat(t.wettbewerbsart, t.turnierart)) {
        if (!t.esvWettbewerbsart.empty())
            return QString::fromStdString(t.esvWettbewerbsart);
        // Vor dem Feld geladen: Damals kamen nur „Solo“ und „Duo“; die WDSF kann die Art seitdem umbenannt haben.
        return t.wettbewerbsart.starts_with("Synchro Duo") ? QStringLiteral("Duo") : QStringLiteral("Solo");
    }
    if (!t.esvWettbewerbsart.empty() && esv::istSoloDuoStdLat(t.wettbewerbsart, t.turnierart))
        return QString::fromStdString(t.esvWettbewerbsart);
    return t.wettbewerbsart == "SoloStdLat" ? QStringLiteral("Solo")
           : t.wettbewerbsart == "Synchro Duo" ? QStringLiteral("Duo")
           : t.wettbewerbsart.empty() ? QStringLiteral("Einzel")
           : t.wettbewerbsart == "Formation" ? QStringLiteral("FormationStdLat") : QString::fromStdString(t.wettbewerbsart);
}

bool uebernimmNachmelder(Starter &s, const EsvStarter &es, const Turnier &t)
{
    Starter neu = s;
    if (!fuelleStarter(neu, es, esvIstGruppe(esvWettbewerbsartSchluessel(t))))
        return false;
    const auto benannt = [](const EsvPerson &p) { return !p.nachname.isEmpty(); };
    if (neu.art != StarterArt::Team && !std::all_of(es.personen.begin(), es.personen.end(), benannt)) {
        // Nur Nummern und Startbuch; der eingetragene Name bleibt, auch in der getauschten Reihenfolge
        const bool gleichherum = s.partner.dtvId.empty() || s.partner.dtvId == neu.partner.dtvId;
        const Person &a = gleichherum ? s.partner : s.partnerin, &b = gleichherum ? s.partnerin : s.partner;
        neu.partner.vorname = a.vorname;
        neu.partner.nachname = a.nachname;
        neu.partnerin.vorname = b.vorname;
        neu.partnerin.nachname = b.nachname;
        neu.ausEsv = s.ausEsv;
    }
    if (neu.verein.name.empty())
        neu.verein = s.verein;
    s = neu;
    return true;
}

bool istDerselbeStarter(const Starter &s, const EsvStarter &es)
{
    if (!s.paarId.empty() && s.paarId == std::to_string(es.id))
        return true;
    std::set<std::string> hier, dort;
    for (const Person *p : {&s.partner, &s.partnerin})
        if (!p->dtvId.empty())
            hier.insert(p->dtvId);
    for (const EsvPerson &p : es.personen)
        dort.insert(ss(p.id));
    return !hier.empty() && hier == dort;
}

namespace {
template <typename P>
bool uebernimm(P &p, const EsvLizenztraeger &l)
{
    const P vorher = p;
    const auto setze = [](std::string &ziel, const QString &wert) {
        if (!wert.trimmed().isEmpty())
            ziel = ss(wert.trimmed());
    };
    setze(p.name, ganzerName(l.titel, l.vorname, l.nachname));
    setze(p.verein.name, l.club.name);
    setze(p.verein.ltv, l.club.ltv.name);
    setze(p.verein.nation, l.staat.toUpper());
    setze(p.wdsfId, l.wdsfMin);
    // Ab jetzt in der Oberfläche gesperrt, aber nur, wenn die ESV die Person auch benennt
    p.ausEsv = p.ausEsv || !l.nachname.trimmed().isEmpty();
    return p.ausEsv != vorher.ausEsv || p.name != vorher.name || p.verein.name != vorher.verein.name || p.verein.ltv != vorher.verein.ltv
           || p.verein.nation != vorher.verein.nation || p.wdsfId != vorher.wdsfId;
}
} // namespace

bool uebernimmEsvStammdaten(Wertungsrichter &w, const EsvLizenztraeger &l) { return uebernimm(w, l); }
bool uebernimmEsvStammdaten(Funktionaer &f, const EsvLizenztraeger &l) { return uebernimm(f, l); }

// --- Lader ------------------------------------------------------------------

EsvVeranstaltungslader::EsvVeranstaltungslader(EsvClient &client, QObject *eltern) : QObject(eltern), m_client(client) {}

void EsvVeranstaltungslader::abbrechen()
{
    ++m_lauf;
    m_client.abbrechen();
}

void EsvVeranstaltungslader::ladeListe()
{
    const int lauf = ++m_lauf;
    emit schritt(tr("Lade die Veranstaltungen von der ESV …"));
    m_client.veranstaltungen([this, lauf](const EsvErgebnis<QList<EsvVeranstaltungKurz>> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok()) {
            emit fehlgeschlagen(e.fehler.text);
            return;
        }
        QList<EsvVeranstaltungKurz> l = e.wert;
        std::stable_sort(l.begin(), l.end(), [](const EsvVeranstaltungKurz &a, const EsvVeranstaltungKurz &b) { return a.von < b.von; });
        emit listeGeladen(l);
    });
}

void EsvVeranstaltungslader::ladeDaten(int veranstaltung)
{
    const int lauf = ++m_lauf;
    m_daten = {};
    m_offen = 2;
    const auto fehler = [this](const EsvFehler &f) {
        ++m_lauf;
        m_client.abbrechen(); // der Rest wäre umsonst
        emit fehlgeschlagen(f.text);
    };
    emit schritt(tr("Lade die Turniere von der ESV …"));
    m_client.veranstaltung(veranstaltung, [this, lauf, fehler](const EsvErgebnis<EsvVeranstaltung> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        m_daten.veranstaltung = e.wert;
        if (--m_offen == 0)
            return ladeZusatz(lauf);
        emit schritt(tr("Lade die Startliste von der ESV …")); // wartet schon in der Schlange
    });
    m_client.startliste(veranstaltung, [this, lauf, fehler](const EsvErgebnis<EsvStartliste> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        m_daten.startliste = e.wert;
        if (--m_offen == 0)
            ladeZusatz(lauf);
    });
}

void EsvVeranstaltungslader::ladeZusatz(int lauf)
{
    // Das Lizenzjahr ist das der Veranstaltung.
    const int jahr = m_daten.veranstaltung.von.isValid() ? m_daten.veranstaltung.von.year() : QDate::currentDate().year();
    QStringList arten;
    for (const EsvTurnier &t : m_daten.veranstaltung.turniere)
        if (const QString art = t.wettbewerbsart.isEmpty() ? QStringLiteral("Einzel") : t.wettbewerbsart;
            m_daten.startliste.nachmeldungen.contains(t.id) && !arten.contains(art) && esvTurnierUebernehmbar(t))
            arten << art;
    const auto fertig = [this, lauf, arten] {
        m_daten.lizenztraeger = m_lizenztraeger;
        m_daten.lizenzjahr = m_lizenzjahr;
        m_daten.lizenzjahrGefragt = m_lizenzjahrGefragt;
        if (!m_jahrhinweis.isEmpty())
            m_daten.hinweise << m_jahrhinweis;
        ladeNachmelder(lauf, arten);
    };
    if (m_lizenzjahrGefragt == jahr && !m_lizenztraeger.isEmpty())
        return fertig();
    emit schritt(tr("Lade die Lizenzträger von der ESV …"));
    m_client.funktionaere(jahr, [this, lauf, jahr, fertig](const EsvErgebnis<QList<EsvLizenztraeger>> &e) {
        if (lauf != m_lauf)
            return;
        m_lizenztraeger = e.ok() ? e.wert : QList<EsvLizenztraeger>();
        m_lizenzjahr = m_lizenztraeger.isEmpty() ? 0 : e.jahr;
        m_lizenzjahrGefragt = m_lizenztraeger.isEmpty() ? 0 : jahr;
        m_jahrhinweis = esvJahrhinweis(m_lizenzjahrGefragt, m_lizenzjahr, e.ablehnung);
        if (m_lizenztraeger.isEmpty())
            m_daten.hinweise << tr("Die Lizenzträger der ESV ließen sich nicht laden: %1").arg(e.ok() ? tr("Die Liste ist leer.") : e.fehler.text);
        fertig();
    });
}

void EsvVeranstaltungslader::ladeNachmelder(int lauf, QStringList arten)
{
    if (arten.isEmpty()) {
        emit datenGeladen(m_daten);
        return;
    }
    const QString art = arten.takeFirst();
    emit schritt(tr("Lade die Starterliste „%1“ für Nachmeldungen …").arg(art));
    m_client.startlisteWettbewerbsart(art, [this, lauf, art, arten](const EsvErgebnis<EsvStartliste> &e) {
        if (lauf != m_lauf)
            return;
        if (e.ok())
            m_daten.nachmelder.insert(art, e.wert.starter);
        else
            m_daten.hinweise << tr("Die Starterliste „%1“ für Nachmeldungen ließ sich nicht laden: %2").arg(art, e.fehler.text);
        ladeNachmelder(lauf, arten);
    });
}

} // namespace tz
