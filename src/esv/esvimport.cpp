#include "esvimport.h"

#include <QSet>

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

QString esvTurnierartLang(const QString &schluessel)
{
    const QString s = schluessel.trimmed();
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
    return (wettbewerbsart == QLatin1String("Solo") || wettbewerbsart == QLatin1String("Duo"))
           && (turnierart == QLatin1String("Std") || turnierart == QLatin1String("Lat"));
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
    // Ligaturnier der 1. Bundesliga: eigene Form mit acht Wertungsrichtern (TSO D 8.1.9).
    if (t.wettbewerbsart == QLatin1String("FormationStdLat") && t.turnierform == QLatin1String("LT") && t.startklasseLiga == QLatin1String("1BL"))
        return QStringLiteral("LT1");
    return t.turnierform;
}

QString esvTurnierKurz(const EsvTurnier &t)
{
    const bool synchro = t.wettbewerbsart == QLatin1String("Duo") && esvIstSoloDuoStdLat(t.wettbewerbsart, t.turnierart);
    return QStringList{synchro ? QStringLiteral("Synchro Duo") : esvWettbewerbsartLang(t.wettbewerbsart), esvStartgruppeLang(t.startgruppe), esvLigaLang(t.startklasseLiga),
                       esvTurnierartLang(t.turnierart)}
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
    if (!arten.contains(t.turnierart))
        return nein(EsvVeranstaltungslader::tr("Turnierart „%1“ führt das Programm in dieser Wettbewerbsart nicht.").arg(t.turnierart));
    return true;
}

namespace {

// Stammdaten, Startbuch und Aufstellung eines Starters der ESV; id, Nummer und Meldungen bleiben, wie sie sind.
// `gruppenturnier`: gemeldet zu Formation oder Small Group. false: ohne Personen und ohne Team geliefert.
bool fuelleStarter(Starter &s, const EsvStarter &es, bool gruppenturnier)
{
    const bool gruppe = gruppenturnier || es.team || es.personen.size() > 2;
    if (!gruppe && es.personen.isEmpty())
        return false;
    s.ausEsv = true;
    s.art = gruppe ? StarterArt::Team : es.personen.size() == 1 ? StarterArt::Einzel : StarterArt::Paar;
    const auto person = [](const EsvPerson &p) {
        return Person{ss(QStringList{p.titel, p.vorname}.join(QLatin1Char(' ')).simplified()), ss(p.nachname), ss(p.id), ss(p.wdsfMin)};
    };
    const Starter vorher = s; // was die ESV nicht nennt, darf ein erneuter Abruf nicht löschen
    s.partner = {};
    s.partnerin = {};
    s.aufstellung.clear();
    s.aufstellungMin = s.aufstellungMax = s.aufstellungAusland = -1;
    if (gruppe) {
        s.teamname = ss(es.teamName.isEmpty() ? es.club.name : es.teamName);
        s.trainer = es.trainer.isEmpty() ? vorher.trainer : ss(es.trainer);
        s.musikthema = es.musikTitel.isEmpty() ? vorher.musikthema : ss(es.musikTitel);
        for (const EsvPerson &p : es.personen)
            s.aufstellung.push_back({person(p), ss(p.geschlecht), ss(p.nationalitaet), p.startaufstellung, false});
        if (es.personen.isEmpty() && aktiveBearbeitbar(vorher))
            s.aufstellung = vorher.aufstellung; // von Hand eingetragen
        s.aufstellungMin = es.aufstellungMin;
        s.aufstellungMax = es.aufstellungMax;
        s.aufstellungAusland = es.aufstellungAusland;
    } else {
        // Reihenfolge der ESV; bei einem gemischten Paar der Herr zuerst.
        EsvPerson erste = es.personen.first(), zweite = es.personen.value(1);
        if (es.personen.size() == 2 && erste.geschlecht == QLatin1String("w") && zweite.geschlecht == QLatin1String("m"))
            std::swap(erste, zweite);
        s.partner = person(erste);
        if (es.personen.size() == 2)
            s.partnerin = person(zweite);
        for (const auto &[neu, alt] : {std::pair{&s.partner, &vorher.partner}, std::pair{&s.partnerin, &vorher.partnerin}})
            if (neu->wdsfId.empty() && neu->dtvId == alt->dtvId)
                neu->wdsfId = alt->wdsfId;
    }
    s.verein = vereinAus(es.club, es.staat.isEmpty() ? QStringLiteral("GER") : es.staat);
    s.paarId = std::to_string(es.id);
    s.startbuch.clear();
    for (const EsvStartbuch &sb : es.startbuch) {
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
        s.startbuch.push_back(st);
    }
    return true;
}

QString starterKurz(const EsvStarter &es)
{
    Starter s;
    return fuelleStarter(s, es, false) ? QString::fromStdString(anzeigename(s)) : QString::number(es.id);
}

QString turnierKurz(const Turnier &t)
{
    return QStringLiteral("%1 %2 %3")
        .arg(QString::fromStdString(t.startgruppe), QString::fromStdString(t.startklasse), QString::fromStdString(t.turnierart))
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

} // namespace

Veranstaltung veranstaltungAusEsv(const EsvVeranstaltungsdaten &daten, const QList<int> &auswahl, EsvImportbericht *bericht)
{
    using L = EsvVeranstaltungslader;
    const EsvVeranstaltung &e = daten.veranstaltung;
    EsvImportbericht b;
    Veranstaltung v;
    v.titel = ss(e.titel.isEmpty() ? QStringLiteral("%1 %2").arg(e.staetteOrt).arg(e.von.year()).simplified() : e.titel);
    v.datumVon = ss(e.von.toString(Qt::ISODate));
    v.datumBis = ss((e.bis.isValid() ? e.bis : e.von).toString(Qt::ISODate));
    v.turnierstaette = {ss(e.staetteName), ss(e.staetteAnschrift), ss(e.staettePlz), ss(e.staetteOrt)};
    v.veranstalter = vereinAus(e.veranstalter, QStringLiteral("GER"));
    v.ausrichter = vereinAus(e.ausrichter, QStringLiteral("GER"));
    v.esv = {e.id, daten.startliste.status, ss(QDateTime::currentDateTime().toString(Qt::ISODate))};
    belegeRegelwerkVor(v);
    if (!e.bemerkung.isEmpty())
        b.hinweise << L::tr("Bemerkung der ESV zur Veranstaltung: %1").arg(e.bemerkung);

    QHash<QString, int> flaechen;
    for (const EsvFlaeche &f : e.flaechen) {
        Flaeche neu;
        neu.id = naechsteId(v.flaechen);
        neu.kuerzel = ss(f.id);
        neu.belag = ss(f.typ);
        neu.laenge = f.laenge;
        neu.breite = f.breite;
        v.flaechen.push_back(neu);
        flaechen.insert(f.id, neu.id);
    }

    // Lizenzträger der Veranstaltung nach Personen-ID; Turniere nennen nur die IDs.
    QHash<QString, EsvLizenztraeger> personen;
    for (const auto &l : e.wertungsrichter)
        personen.insert(l.id, l);
    for (const auto &l : e.funktionaere)
        personen.insert(l.id, l);
    QHash<QString, int> richter, funktionaere; // Personen-ID → id im Programm
    const auto richterId = [&](const QString &pid) {
        if (pid.isEmpty())
            return 0;
        int &id = richter[pid];
        if (!id) {
            const EsvLizenztraeger l = personen.value(pid);
            Wertungsrichter r;
            r.id = id = naechsteId(v.wertungsrichter);
            r.kennung = wrKennung(static_cast<int>(v.wertungsrichter.size()));
            r.name = ss(l.id.isEmpty() ? pid : ganzerName(l.titel, l.vorname, l.nachname));
            r.verein = vereinAus(l.club, l.staat.isEmpty() ? QStringLiteral("GER") : l.staat);
            r.verbandsId = ss(pid);
            r.wdsfId = ss(l.wdsfMin);
            r.ausEsv = !l.id.isEmpty();
            v.wertungsrichter.push_back(r);
            if (l.id.isEmpty())
                b.hinweise << L::tr("Wertungsrichter %1: Die ESV nennt nur die Nummer; den Namen bitte nachtragen.").arg(pid);
        }
        return id;
    };
    const auto funktionaerId = [&](const QString &pid, const QString &funktion) {
        if (pid.isEmpty())
            return 0;
        int &id = funktionaere[pid];
        if (!id) {
            const EsvLizenztraeger l = personen.value(pid);
            Funktionaer f;
            f.id = id = naechsteId(v.funktionaere);
            f.funktion = ss(funktion);
            f.name = ss(l.id.isEmpty() ? pid : ganzerName(l.titel, l.vorname, l.nachname));
            f.verein = vereinAus(l.club, l.staat.isEmpty() ? QStringLiteral("GER") : l.staat);
            f.verbandsId = ss(pid);
            f.wdsfId = ss(l.wdsfMin);
            f.ausEsv = !l.id.isEmpty();
            v.funktionaere.push_back(f);
            if (l.id.isEmpty())
                b.hinweise << L::tr("%1 %2: Die ESV nennt nur die Nummer; den Namen bitte nachtragen.").arg(funktion, pid);
        }
        return id;
    };

    QList<EsvTurnier> sortiert = e.turniere;
    std::stable_sort(sortiert.begin(), sortiert.end(), [](const EsvTurnier &x, const EsvTurnier &y) {
        const QString zx = uhrzeit(x.startzeitKorrigiert.isEmpty() ? x.startzeit : x.startzeitKorrigiert);
        const QString zy = uhrzeit(y.startzeitKorrigiert.isEmpty() ? y.startzeit : y.startzeitKorrigiert);
        return x.von.date() != y.von.date() ? x.von.date() < y.von.date() : zx < zy;
    });
    QHash<int, int> turnierIndex; // ESV-Turnier-ID → Index in v.turniere
    QSet<int> gruppenturniere; // Formation, Small Group: Starter sind Teams
    QStringList ohneSoloDuo; // Solo/Synchro Duo Standard/Latein, ohne dass das Regelwerk sie führt
    QStringList ohneAblauf; // JMC-Turniere, für die das Regelwerk keinen Ablauf führt
    for (const EsvTurnier &et : sortiert) {
        if (!auswahl.isEmpty() && !auswahl.contains(et.id))
            continue;
        const QString kurz = esvTurnierKurz(et);
        QString grund;
        if (!esvTurnierUebernehmbar(et, &grund)) {
            b.hinweise << L::tr("%1 nicht übernommen: %2").arg(kurz, grund);
            continue;
        }
        Turnier t;
        t.id = naechsteId(v.turniere);
        t.titel = ss(et.titel);
        const QString art = et.wettbewerbsart.isEmpty() ? QStringLiteral("Einzel") : et.wettbewerbsart;
        const bool einzel = art == QLatin1String("Einzel"), jmc = esvIstJmc(art, et.turnierart),
                   soloDuo = esvIstSoloDuoStdLat(art, et.turnierart);
        t.wettbewerbsart = ss(esvWettbewerbsartIntern(art, et.turnierart));
        t.turnierform = ss(esvTurnierformIntern(et));
        t.startgruppe = ss(esvStartgruppeLang(et.startgruppe));
        t.startklasse = ss(esvLigaLang(et.startklasseLiga));
        t.turnierart = ss(esvTurnierartLang(et.turnierart));
        t.datum = ss((et.von.isValid() ? et.von.date() : e.von).toString(Qt::ISODate));
        t.uhrzeit = ss(uhrzeit(et.startzeitKorrigiert.isEmpty() ? et.startzeit : et.startzeitKorrigiert));
        t.ausEsv = true;
        t.esvNachmeldung = daten.startliste.nachmeldungen.contains(et.id);
        t.turnierNummer = std::to_string(et.id); // ESV-Turnier-ID, Schlüssel für den Ergebnis-Upload
        t.zulassung = ss(et.zulassung.join(QStringLiteral(", ")));
        t.flaecheId = flaechen.value(et.flaeche);
        t.ablauf.turnierrang = et.turnierrang == 1 ? "I" : et.turnierrang == 2 ? "II" : "";
        const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
        if (w)
            t.taenze = w->vorbelegteTaenze(t.turnierart, t.startklasse, t.startgruppe);
        if (soloDuo && !w)
            ohneSoloDuo << kurz;
        if (!einzel && !soloDuo) {
            // Formation und JMC zeigen eine Choreografie je Runde.
            if (t.taenze.empty())
                t.taenze = {"Vortrag"};
            if (jmc && !w)
                ohneAblauf << kurz;
            // Die ESV kennt bei der 2. Bundesliga keine Staffel; das Regelwerk führt sie je Staffel.
            if (w && std::find(w->startklassen.begin(), w->startklassen.end(), t.startklasse) == w->startklassen.end())
                b.hinweise << L::tr("%1: Die Liga „%2“ führt das Regelwerk so nicht (z. B. Staffel der 2. Bundesliga); bitte in den Turnierdaten wählen.")
                                  .arg(kurz, QString::fromStdString(t.startklasse));
        } else if (const int n = w ? w->tanzanzahl(t.turnierart, t.startklasse) : 0; n && t.taenze.empty()) {
            // Klasse E: Die ESV nennt den Tanz nicht (nur Standard oder Latein), also ist er zu wählen.
            b.hinweise << L::tr("%1: Die ESV nennt den Tanz nicht. Bitte in den Turnierdaten wählen (Anzahl nach dem Regelwerk: %2).").arg(kurz).arg(n);
        } else if (t.taenze.empty()) {
            // Ohne Regelwerk alle Tänze der Turnierart; D- und C-Klassen tanzen weniger.
            static const std::vector<std::string> standard{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
            static const std::vector<std::string> latein{"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
            if (t.turnierart != "Latein")
                t.taenze = standard;
            if (t.turnierart != "Standard")
                t.taenze.insert(t.taenze.end(), latein.begin(), latein.end());
            b.hinweise << L::tr("%1: Die Tänze der Klasse ließen sich nicht bestimmen, bitte prüfen.").arg(kurz);
        }
        if (!et.startgebuehr.isEmpty()) {
            if (const Cent c = cent(et.startgebuehr); c >= 0)
                t.startgeld = c;
            else
                b.hinweise << L::tr("%1: Startgebühr laut ESV „%2“, bitte von Hand eintragen.").arg(kurz, et.startgebuehr);
        }
        if (!et.bemerkungen.isEmpty())
            b.hinweise << L::tr("%1: Bemerkung der ESV: %2").arg(kurz, et.bemerkungen);
        for (const QString &pid : et.wertungsrichter)
            if (const int id = richterId(pid); id && std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), id) == t.wertungsrichterIds.end())
                t.wertungsrichterIds.push_back(id);
        t.rollen.turnierleiterId = funktionaerId(et.turnierleiter, L::tr("Turnierleiter"));
        if (const int id = funktionaerId(et.beisitzer, L::tr("Beisitzer")))
            t.rollen.beisitzerIds.push_back(id);
        t.rollen.chairmanId = funktionaerId(et.chairman, L::tr("Chairperson"));
        turnierIndex.insert(et.id, static_cast<int>(v.turniere.size()));
        if (esvIstGruppe(art))
            gruppenturniere.insert(et.id);
        v.turniere.push_back(std::move(t));
        ++b.turniere;
    }
    if (!ohneSoloDuo.isEmpty())
        b.hinweise << L::tr("Solo und Synchro Duo Standard/Latein (%1): Turnier, Starter und Meldungen sind angelegt. Das gewählte "
                            "Regelwerk führt diese Wettbewerbsarten nicht; zum Durchführen bitte die TSO 2027 wählen.")
                          .arg(ohneSoloDuo.join(QStringLiteral(", ")));
    if (!ohneAblauf.isEmpty())
        b.hinweise << L::tr("JMC (%1): Turnier, Starter und Meldungen sind angelegt. Das gewählte Regelwerk führt JMC nicht; zum Durchführen "
                            "bitte die TSO 2027 wählen.")
                          .arg(ohneAblauf.join(QStringLiteral(", ")));
    // Wertungsrichter der Veranstaltung, die noch keinem Turnier zugeteilt sind, stehen trotzdem bereit.
    for (const auto &l : e.wertungsrichter)
        richterId(l.id);

    if (daten.startliste.status == 0)
        b.hinweise << L::tr("Die Turniermeldungen haben bei der ESV noch nicht begonnen; die Startliste ist leer oder unvollständig.");
    else if (daten.startliste.status == 1)
        b.hinweise << L::tr("Der Meldestand der ESV ist noch nicht final. Den finalen Stand gibt es frühestens am Tag vor dem Turnier.");

    for (const EsvStarter &es : daten.startliste.starter) {
        // Meldungen mit Startsperre kommen gar nicht erst in die Startliste (Zertifizierungsanforderung 1.2.4).
        QList<const EsvMeldung *> hier;
        Starter neu;
        for (const EsvMeldung &m : es.meldungen) {
            if (!turnierIndex.contains(m.turnierId))
                continue;
            if (m.startsperre)
                b.hinweise << gesperrtText(es, v.turniere[static_cast<std::size_t>(turnierIndex.value(m.turnierId))]);
            else
                hier << &m;
        }
        if (hier.isEmpty())
            continue;
        bool gruppe = false;
        for (const EsvMeldung *m : hier)
            gruppe = gruppe || gruppenturniere.contains(m->turnierId);
        if (!fuelleStarter(neu, es, gruppe)) {
            b.hinweise << L::tr("Starter %1 der ESV kommt ohne Personen und ohne Team; nicht übernommen.").arg(es.id);
            continue;
        }
        neu.id = naechsteId(v.starter);
        const Starter s = neu;
        v.starter.push_back(s);
        ++b.starter;
        const QString name = QString::fromStdString(anzeigename(s));
        for (const EsvMeldung *em : hier) {
            Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex.value(em->turnierId))];
            if (meldungVon(t, s.id))
                continue;
            Meldung &m = melde(v, t, s.id);
            m.ausEsv = true;
            m.meldedatum = ss(em->bestaetigt.toString(Qt::ISODate));
            if (!em->meldung)
                m.status = Meldestatus::Abgemeldet;
            else
                ++b.meldungen;
            if (em->startNr > 0 && !setzeStartnummer(v, t, s.id, em->startNr))
                b.hinweise << L::tr("%1: Startnummer %2 der ESV ist schon vergeben; es bleibt bei %3.").arg(name).arg(em->startNr).arg(m.startnummer);
        }
    }
    b.wertungsrichter = static_cast<int>(v.wertungsrichter.size());
    merkeLizenzen(v, daten);
    normalisiere(v);
    if (bericht)
        *bericht = b;
    return v;
}

// --- Startliste erneut laden --------------------------------------------------

namespace {
bool gestartet(const Turnier &t)
{
    return turnierHatBegonnen(t) || t.ablauf.zustand == Ablaufzustand::Laeuft || t.ablauf.zustand == Ablaufzustand::Abgeschlossen;
}

// Wo die Meldungen eines Turniers stehen: im Turnier selbst oder, kombiniert, im führenden mit seiner ID als Ursprung.
struct Meldeort {
    Turnier *turnier = nullptr;
    int ursprung = 0;
};
Meldeort meldeort(Veranstaltung &v, Turnier &t)
{
    if (const Turnier *f = fuehrendesTurnier(v, t); f && f->id != t.id)
        for (Turnier &x : v.turniere)
            if (x.id == f->id)
                return {&x, t.id};
    return {&t, 0};
}
} // namespace

QString esvMeldestandText(int status)
{
    using L = EsvVeranstaltungslader;
    return status == 0 ? L::tr("Meldungen noch nicht begonnen") : status == 1 ? L::tr("nicht final") : status == 2 ? L::tr("final") : L::tr("unbekannt");
}

bool esvMeldestandFehlt(const Veranstaltung &v, const QDate &heute)
{
    const QDate von = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate);
    const QDate bis = QDate::fromString(QString::fromStdString(v.datumBis), Qt::ISODate);
    return v.esv.veranstaltung > 0 && v.esv.status != 2 && von.isValid() && heute >= von.addDays(-1) && heute <= (bis.isValid() ? std::max(von, bis) : von);
}

QString esvAbgleichGrund(const Veranstaltung &v)
{
    using L = EsvVeranstaltungslader;
    if (v.esv.veranstaltung <= 0)
        return L::tr("Diese Veranstaltung wurde nicht aus der ESV angelegt. Startlisten gibt es nur für Veranstaltungen, die über "
                     "„Aus der ESV …“ angelegt sind.");
    if (v.esv.status == 2)
        for (const Turnier &t : v.turniere)
            if (gestartet(t))
                return L::tr("Der finale Meldestand ist geladen und %1 hat begonnen. Ab dann lässt sich die Startliste nicht mehr neu laden.")
                    .arg(turnierKurz(t));
    return {};
}

EsvAbgleichbericht aktualisiereAusEsv(Veranstaltung &v, const EsvVeranstaltungsdaten &daten)
{
    using L = EsvVeranstaltungslader;
    EsvAbgleichbericht b;
    b.fehler = esvAbgleichGrund(v);
    if (b.fehler.isEmpty() && daten.startliste.starter.isEmpty())
        b.fehler = L::tr("Die ESV liefert eine leere Startliste. Der vorhandene Stand bleibt.");
    if (!b.fehler.isEmpty())
        return b;

    QHash<int, int> turniere; // ESV-Turnier-ID → Index
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        Turnier &t = v.turniere[i];
        if (!t.ausEsv)
            continue;
        const int nummer = QString::fromStdString(t.turnierNummer).toInt();
        turniere.insert(nummer, static_cast<int>(i));
        t.esvNachmeldung = daten.startliste.nachmeldungen.contains(nummer);
    }
    const auto vorhanden = [&](const EsvStarter &es, const Starter &neu) -> int {
        for (const Starter &s : v.starter)
            if (s.ausEsv && s.paarId == std::to_string(es.id))
                return s.id;
        // Von Hand gemeldet und jetzt auch bei der ESV: über die DTV-Nummern.
        for (const Starter &s : v.starter)
            if (!s.ausEsv && s.art == neu.art && s.art != StarterArt::Team && !s.partner.dtvId.empty() && s.partner.dtvId == neu.partner.dtvId
                && s.partnerin.dtvId == neu.partnerin.dtvId)
                return s.id;
        return 0;
    };

    std::set<std::pair<int, int>> genannt; // Turnier-ID, Starter-ID
    for (const EsvStarter &es : daten.startliste.starter) {
        bool gruppe = false, betrifft = false;
        for (const EsvMeldung &m : es.meldungen)
            if (const auto it = turniere.constFind(m.turnierId); it != turniere.constEnd()) {
                const std::string &art = v.turniere[static_cast<std::size_t>(*it)].wettbewerbsart;
                betrifft = true;
                gruppe = gruppe || art == "Formation" || art == "FormationJMC" || art == "SmallGroup";
            }
        Starter neu;
        if (!betrifft)
            continue;
        if (!fuelleStarter(neu, es, gruppe)) {
            b.hinweise << L::tr("Starter %1 der ESV kommt ohne Personen und ohne Team; nicht übernommen.").arg(es.id);
            continue;
        }
        int id = vorhanden(es, neu);
        if (id) {
            fuelleStarter(*findeStarter(v, id), es, gruppe);
            ++b.aktualisiert;
        }
        const QString name = QString::fromStdString(anzeigename(neu));
        for (const EsvMeldung &em : es.meldungen) {
            const auto it = turniere.constFind(em.turnierId);
            if (it == turniere.constEnd())
                continue;
            Turnier &t = v.turniere[static_cast<std::size_t>(*it)];
            const Meldeort ort = meldeort(v, t);
            Meldung *m = id ? meldungVon(*ort.turnier, id) : nullptr;
            if (m && m->ursprungTurnierId != ort.ursprung) {
                b.hinweise << L::tr("%1 ist im kombinierten Turnier schon gemeldet; die Meldung zu %2 bleibt weg.").arg(name, turnierKurz(t));
                continue;
            }
            if (m)
                genannt.insert({t.id, id});
            if (gestartet(*ort.turnier)) {
                if (!m || em.startsperre || em.meldung == (m->status == Meldestatus::Abgemeldet))
                    b.hinweise << L::tr("%1: %2 hat begonnen, die Meldung bleibt dort unverändert.").arg(name, turnierKurz(t));
                continue;
            }
            if (em.startsperre) {
                b.hinweise << gesperrtText(es, t);
                if (m) {
                    entferneMeldung(*ort.turnier, id);
                    ++b.gesperrt;
                }
                continue;
            }
            if (m) {
                if (!em.meldung && m->status != Meldestatus::Abgemeldet) {
                    if (m->anwesenheit == Anwesenheit::Anwesend) {
                        b.hinweise << L::tr("%1: laut ESV zu %2 abgemeldet, hier aber eingecheckt; bitte prüfen.").arg(name, turnierKurz(t));
                    } else {
                        m->status = Meldestatus::Abgemeldet;
                        ++b.abgemeldet;
                    }
                } else if (em.meldung && m->status == Meldestatus::Abgemeldet) {
                    // Entschuldigt im Programm geht vor (1.2.3, 1.2.10).
                    b.hinweise << L::tr("%1: im Programm zu %2 abgemeldet, laut ESV gemeldet; die Abmeldung bleibt.").arg(name, turnierKurz(t));
                }
                m->ausEsv = true;
                m->meldedatum = ss(em.bestaetigt.toString(Qt::ISODate));
                continue;
            }
            if (!id) {
                neu.id = id = naechsteId(v.starter);
                v.starter.push_back(neu);
            }
            Meldung &dazu = melde(v, *ort.turnier, id);
            dazu.ursprungTurnierId = ort.ursprung;
            dazu.ausEsv = true;
            dazu.meldedatum = ss(em.bestaetigt.toString(Qt::ISODate));
            dazu.status = em.meldung ? Meldestatus::Regulaer : Meldestatus::Abgemeldet;
            genannt.insert({t.id, id});
            ++(em.meldung ? b.neu : b.abgemeldet);
            if (em.startNr > 0 && !setzeStartnummer(v, *ort.turnier, id, em.startNr))
                b.hinweise << L::tr("%1: Startnummer %2 der ESV ist schon vergeben; es bleibt bei %3.").arg(name).arg(em.startNr).arg(dazu.startnummer);
        }
    }

    // Was die ESV nicht mehr nennt, fällt weg; von Hand Gemeldetes und begonnene Turniere bleiben.
    for (const int index : std::as_const(turniere)) {
        Turnier &t = v.turniere[static_cast<std::size_t>(index)];
        const Meldeort ort = meldeort(v, t);
        if (gestartet(*ort.turnier))
            continue;
        std::vector<int> weg;
        for (const Meldung &m : ort.turnier->meldungen)
            if (m.ausEsv && m.ursprungTurnierId == ort.ursprung && !genannt.count({t.id, m.starterId}))
                weg.push_back(m.starterId);
        for (const int id : weg) {
            const Meldung *m = meldungVon(*ort.turnier, id);
            const QString name = QString::fromStdString(anzeigename(*findeStarter(v, id)));
            if (m->anwesenheit == Anwesenheit::Anwesend) {
                b.hinweise << L::tr("%1: laut ESV nicht mehr zu %2 gemeldet, hier aber eingecheckt; bitte prüfen.").arg(name, turnierKurz(t));
                continue;
            }
            entferneMeldung(*ort.turnier, id);
            b.hinweise << L::tr("%1: laut ESV nicht mehr zu %2 gemeldet, Meldung entfernt.").arg(name, turnierKurz(t));
            ++b.entfernt;
        }
    }
    // Starter der ESV ohne eine einzige Meldung, sofern keine Buchung an ihnen hängt.
    std::vector<int> ohne;
    for (const Starter &s : v.starter)
        if (s.ausEsv && std::none_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return meldungVon(t, s.id) != nullptr; })
            && zahlungenDesStarters(v, s.id).empty())
            ohne.push_back(s.id);
    for (const int id : ohne)
        entferneStarter(v, id);

    for (const EsvTurnier &et : daten.veranstaltung.turniere)
        if (!turniere.contains(et.id) && esvTurnierUebernehmbar(et))
            b.hinweise << L::tr("%1 (ESV-Nr. %2) steht bei der ESV, aber nicht in dieser Veranstaltung.").arg(esvTurnierKurz(et)).arg(et.id);
    v.esv.status = daten.startliste.status;
    v.esv.geladen = ss(QDateTime::currentDateTime().toString(Qt::ISODate));
    merkeLizenzen(v, daten);
    normalisiere(v);
    return b;
}

QString esvWettbewerbsartSchluessel(const Turnier &t)
{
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
    // Ab jetzt in der Oberfläche gesperrt, aber nur, wenn die ESV die Person auch benennt (1.6.2 liefert keine Namen)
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
    m_client.veranstaltung(veranstaltung, [this, lauf, fehler](const EsvErgebnis<EsvVeranstaltung> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        m_daten.veranstaltung = e.wert;
        if (--m_offen == 0)
            ladeZusatz(lauf);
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
    // Das Lizenzjahr ist das der Veranstaltung; 1.6.2 kennt nur das laufende.
    const int jahr = m_client.version() == esv::Version::V1_6_2 || !m_daten.veranstaltung.von.isValid() ? QDate::currentDate().year()
                                                                                                        : m_daten.veranstaltung.von.year();
    QStringList arten;
    for (const EsvTurnier &t : m_daten.veranstaltung.turniere)
        if (const QString art = t.wettbewerbsart.isEmpty() ? QStringLiteral("Einzel") : t.wettbewerbsart;
            m_daten.startliste.nachmeldungen.contains(t.id) && !arten.contains(art) && esvTurnierUebernehmbar(t))
            arten << art;
    const auto fertig = [this, lauf, arten] {
        m_daten.lizenztraeger = m_lizenztraeger;
        m_daten.lizenzjahr = m_lizenzjahr;
        ladeNachmelder(lauf, arten);
    };
    if (m_lizenzjahr == jahr && !m_lizenztraeger.isEmpty())
        return fertig();
    m_client.funktionaere(jahr, [this, lauf, jahr, fertig](const EsvErgebnis<QList<EsvLizenztraeger>> &e) {
        if (lauf != m_lauf)
            return;
        m_lizenztraeger = e.ok() ? e.wert : QList<EsvLizenztraeger>();
        m_lizenzjahr = m_lizenztraeger.isEmpty() ? 0 : jahr;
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
