#include "esvimport.h"

#include <QSet>

#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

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

bool esvIstJmd(const QString &wettbewerbsart)
{
    static const QStringList arten{QStringLiteral("FormationJMD"), QStringLiteral("SmallGroup"), QStringLiteral("Solo"),
                                   QStringLiteral("SoloMaennlich"), QStringLiteral("SoloWeiblich"), QStringLiteral("Duo")};
    return arten.contains(wettbewerbsart);
}

bool esvIstGruppe(const QString &wettbewerbsart)
{
    return wettbewerbsart == QLatin1String("FormationStdLat") || wettbewerbsart == QLatin1String("FormationJMD")
           || wettbewerbsart == QLatin1String("SmallGroup");
}

QString esvWettbewerbsartIntern(const QString &schluessel)
{
    if (schluessel.isEmpty() || schluessel == QLatin1String("Einzel"))
        return QStringLiteral("Einzel");
    if (schluessel == QLatin1String("FormationStdLat"))
        return QStringLiteral("Formation");
    return schluessel; // JMD: der Schlüssel der ESV, so kennt ihn auch die Ergebnisdatei (esv/zuordnung.h)
}

QString esvWettbewerbsartLang(const QString &schluessel)
{
    static const QList<std::pair<const char *, const char *>> tabelle{
        {"FormationStdLat", "Formation"}, {"FormationJMD", "Formation JMD"}, {"SmallGroup", "Small Group"},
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
    return QStringList{esvWettbewerbsartLang(t.wettbewerbsart), esvStartgruppeLang(t.startgruppe), esvLigaLang(t.startklasseLiga),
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
    else if (esvIstJmd(art))
        arten = {QStringLiteral("JMD"), QStringLiteral("Jazz")};
    else
        return nein(EsvVeranstaltungslader::tr("Wettbewerbsart „%1“ übernimmt das Programm aus der ESV noch nicht.").arg(t.wettbewerbsart));
    if (!arten.contains(t.turnierart))
        return nein(EsvVeranstaltungslader::tr("Turnierart „%1“ führt das Programm in dieser Wettbewerbsart nicht.").arg(t.turnierart));
    return true;
}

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
    QStringList ohneAblauf; // JMD-Turniere, für die das Regelwerk keinen Ablauf führt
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
        const bool einzel = art == QLatin1String("Einzel"), jmd = esvIstJmd(art);
        t.wettbewerbsart = ss(esvWettbewerbsartIntern(art));
        t.turnierform = ss(esvTurnierformIntern(et));
        t.startgruppe = ss(esvStartgruppeLang(et.startgruppe));
        t.startklasse = ss(esvLigaLang(et.startklasseLiga));
        t.turnierart = ss(esvTurnierartLang(et.turnierart));
        t.datum = ss((et.von.isValid() ? et.von.date() : e.von).toString(Qt::ISODate));
        t.uhrzeit = ss(uhrzeit(et.startzeitKorrigiert.isEmpty() ? et.startzeit : et.startzeitKorrigiert));
        t.turnierNummer = std::to_string(et.id); // ESV-Turnier-ID, Schlüssel für den Ergebnis-Upload
        t.zulassung = ss(et.zulassung.join(QStringLiteral(", ")));
        t.flaecheId = flaechen.value(et.flaeche);
        t.ablauf.turnierrang = et.turnierrang == 1 ? "I" : et.turnierrang == 2 ? "II" : "";
        const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
        if (w)
            t.taenze = w->taenzeFuer(t.turnierart, t.startklasse);
        if (!einzel) {
            // Formation und JMD zeigen eine Choreografie je Runde.
            if (t.taenze.empty())
                t.taenze = {"Vortrag"};
            if (jmd && !w)
                ohneAblauf << kurz;
            // Die ESV kennt bei der 2. Bundesliga keine Staffel; das Regelwerk führt sie je Staffel.
            if (w && std::find(w->startklassen.begin(), w->startklassen.end(), t.startklasse) == w->startklassen.end())
                b.hinweise << L::tr("%1: Die Liga „%2“ führt das Regelwerk so nicht (z. B. Staffel der 2. Bundesliga); bitte in den Turnierdaten wählen.")
                                  .arg(kurz, QString::fromStdString(t.startklasse));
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
    if (!ohneAblauf.isEmpty())
        b.hinweise << L::tr("JMD (%1): Turnier, Starter und Meldungen sind angelegt. Einen Ablauf für JMD hat das Regelwerk des Programms noch "
                            "nicht; diese Turniere lassen sich vorbereiten, aber noch nicht nach Regelwerk durchführen.")
                          .arg(ohneAblauf.join(QStringLiteral(", ")));
    // Wertungsrichter der Veranstaltung, die noch keinem Turnier zugeteilt sind, stehen trotzdem bereit.
    for (const auto &l : e.wertungsrichter)
        richterId(l.id);

    if (daten.startliste.status == 0)
        b.hinweise << L::tr("Die Turniermeldungen haben bei der ESV noch nicht begonnen; die Startliste ist leer oder unvollständig.");
    else if (daten.startliste.status == 1)
        b.hinweise << L::tr("Der Meldestand der ESV ist noch nicht final. Den finalen Stand gibt es frühestens am Tag vor dem Turnier.");

    int personenWeggelassen = 0;
    for (const EsvStarter &es : daten.startliste.starter) {
        QList<const EsvMeldung *> hier;
        for (const EsvMeldung &m : es.meldungen)
            if (turnierIndex.contains(m.turnierId))
                hier << &m;
        if (hier.isEmpty())
            continue;
        bool gruppe = es.team || es.personen.size() > 2;
        for (const EsvMeldung *m : hier)
            gruppe = gruppe || gruppenturniere.contains(m->turnierId);
        if (!gruppe && es.personen.isEmpty()) {
            b.hinweise << L::tr("Starter %1 der ESV kommt ohne Personen und ohne Team; nicht übernommen.").arg(es.id);
            continue;
        }
        Starter s;
        s.id = naechsteId(v.starter);
        s.art = gruppe ? StarterArt::Team : es.personen.size() == 1 ? StarterArt::Einzel : StarterArt::Paar;
        if (gruppe) {
            // Mannschaft: Name, Verein, Trainer und Musiktitel. Die Aufstellung (Personen) führt das Datenmodell nicht.
            s.teamname = ss(es.teamName.isEmpty() ? es.club.name : es.teamName);
            s.trainer = ss(es.trainer);
            s.musikthema = ss(es.musikTitel);
            personenWeggelassen += static_cast<int>(es.personen.size());
        }
        const auto person = [](const EsvPerson &p) {
            return Person{ss(QStringList{p.titel, p.vorname}.join(QLatin1Char(' ')).simplified()), ss(p.nachname), ss(p.id), ss(p.wdsfMin)};
        };
        // Reihenfolge der ESV; bei einem gemischten Paar der Herr zuerst.
        if (!gruppe) {
            EsvPerson erste = es.personen.first(), zweite = es.personen.value(1);
            if (es.personen.size() == 2 && erste.geschlecht == QLatin1String("w") && zweite.geschlecht == QLatin1String("m"))
                std::swap(erste, zweite);
            s.partner = person(erste);
            if (es.personen.size() == 2)
                s.partnerin = person(zweite);
        }
        s.verein = vereinAus(es.club, es.staat.isEmpty() ? QStringLiteral("GER") : es.staat);
        s.paarId = std::to_string(es.id);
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
            s.startbuch.push_back(st);
        }
        v.starter.push_back(s);
        ++b.starter;
        const QString name = QString::fromStdString(anzeigename(s));
        for (const EsvMeldung *em : hier) {
            Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex.value(em->turnierId))];
            if (meldungVon(t, s.id))
                continue;
            Meldung &m = melde(v, t, s.id);
            m.meldedatum = ss(em->bestaetigt.toString(Qt::ISODate));
            if (!em->meldung)
                m.status = Meldestatus::Abgemeldet;
            else
                ++b.meldungen;
            if (em->startNr > 0 && !setzeStartnummer(v, t, s.id, em->startNr))
                b.hinweise << L::tr("%1: Startnummer %2 der ESV ist schon vergeben; es bleibt bei %3.").arg(name).arg(em->startNr).arg(m.startnummer);
            if (em->startsperre && em->meldung)
                b.hinweise << L::tr("%1 hat laut ESV eine Startsperre (%2 %3 %4).")
                                  .arg(name, QString::fromStdString(t.startgruppe), QString::fromStdString(t.startklasse),
                                       QString::fromStdString(t.turnierart));
        }
    }
    if (personenWeggelassen > 0)
        b.hinweise << L::tr("Formationen und Gruppen sind mit Name, Verein, Trainer und Musiktitel übernommen. Die Aufstellung "
                            "(%1 Personen laut ESV) führt das Programm nicht.").arg(personenWeggelassen);
    b.wertungsrichter = static_cast<int>(v.wertungsrichter.size());
    normalisiere(v);
    if (bericht)
        *bericht = b;
    return v;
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
    return p.name != vorher.name || p.verein.name != vorher.verein.name || p.verein.ltv != vorher.verein.ltv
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
            emit datenGeladen(m_daten);
    });
    m_client.startliste(veranstaltung, [this, lauf, fehler](const EsvErgebnis<EsvStartliste> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        m_daten.startliste = e.wert;
        if (--m_offen == 0)
            emit datenGeladen(m_daten);
    });
}

} // namespace tz
