#include "esv/zuordnung.h"

#include <QStringList>

#include <utility>

namespace tz::esv {

namespace {

QString normiert(const std::string &s)
{
    QString x = QString::fromStdString(s);
    x.remove(QLatin1Char('.'));
    x.remove(QLatin1Char(' '));
    return x;
}

// Sucht `s` ohne Punkte/Leerzeichen und ohne Groß-/Kleinschreibung in `liste`
// und liefert den Schlüssel in der Schreibweise der ESV.
QString suche(const std::string &s, const QStringList &liste)
{
    const QString x = normiert(s);
    for (const QString &k : liste)
        if (x.compare(k, Qt::CaseInsensitive) == 0)
            return k;
    return {};
}

} // namespace

// ---------------------------------------------------------------------------
// Tänze. Enum `tanz` (common.json): LW TG WW SF QU SB CC RB PD JV STD LAT JMC
// JAZZ DF SA. Unsere Namen wie in regelwerk/dtv-tso-<fassung>.json.
QString tanzKuerzel(const std::string &tanz)
{
    static const std::pair<const char *, const char *> tabelle[] = {
        {"Langsamer Walzer", "LW"}, {"Tango", "TG"},       {"Wiener Walzer", "WW"},
        {"Slowfox", "SF"},          {"Quickstep", "QU"},   {"Samba", "SB"},
        {"Cha-Cha-Cha", "CC"},      {"Cha Cha Cha", "CC"}, {"Rumba", "RB"},
        {"Paso Doble", "PD"},       {"Jive", "JV"},
    };
    const QString t = QString::fromStdString(tanz).trimmed();
    for (const auto &[name, kuerzel] : tabelle)
        if (t.compare(QLatin1String(name), Qt::CaseInsensitive) == 0)
            return QLatin1String(kuerzel);
    // Bereits als Kürzel gespeichert.
    static const QStringList kuerzel = {"LW", "TG", "WW", "SF", "QU", "SB", "CC", "RB",
                                        "PD", "JV", "STD", "LAT", "JMC", "JAZZ", "DF", "SA"};
    return suche(tanz, kuerzel);
}

QString tanzKuerzel(const std::string &tanz, const std::string &turnierart)
{
    if (tanz != "Vortrag")
        return tanzKuerzel(tanz);
    static const std::pair<const char *, const char *> tabelle[] = {{"Standard", "STD"}, {"Latein", "LAT"}, {"JMC", "JMC"}, {"Jazz", "JAZZ"}};
    for (const auto &[art, kuerzel] : tabelle)
        if (turnierart == art)
            return QLatin1String(kuerzel);
    return {};
}

// Enum `startgruppe`. Unsere Schreibweise "Hgr.", "Hgr. II", "Sen. I", "Jun. II"
// wird ohne Punkte/Leerzeichen verglichen. Kombinationen ("Jug./Hgr.") sind
// kein einzelner Schlüssel → leer.
QString startgruppe(const std::string &s)
{
    static const QStringList liste = {"KinI", "KinII", "Kin",  "JunI", "JunII", "Jug",
                                      "Hgr",  "HgrII", "SenI", "SenII", "SenIII", "SenIV",
                                      "U21",  "MCI",   "MCII", "G55",  "Ls66"};
    // Ein WDSF-Turnier führt die Startgruppe der WDSF; die ESV kennt nur ihre eigenen.
    static const std::pair<const char *, const char *> wdsf[] = {
        {"Juvenile I", "KinI"}, {"Juvenile II", "KinII"}, {"Junior I", "JunI"}, {"Junior II", "JunII"}, {"Youth", "Jug"}, {"Under 21", "U21"},
        {"Adult", "Hgr"}, {"Senior I", "SenI"}, {"Senior II", "SenII"}, {"Senior III", "SenIII"}, {"Senior IV", "SenIV"}};
    for (const auto &[name, schluessel] : wdsf)
        if (normiert(s).compare(normiert(name), Qt::CaseInsensitive) == 0)
            return QString::fromLatin1(schluessel);
    return suche(s, liste);
}

// Enum `startklasse` (nur Klassen, keine Ligen).
QString startklasse(const std::string &s)
{
    static const QStringList liste = {"BSW", "D", "C", "B", "A", "S", "PD"};
    return suche(s, liste);
}

// Auch die Arten der WDSF (regelwerk/wdsf-2027.json). „SoloWeiblich“ und „SoloMaennlich“ sind beim DTV eigene
// Schlüssel; nur bei WDSF-Turnieren in Standard/Latein reicht der Aufrufer die Turnierart mit.
bool istSoloDuoStdLat(const std::string &wettbewerbsart, const std::string &turnierart)
{
    if (wettbewerbsart == "SoloStdLat" || wettbewerbsart.starts_with("Synchro Duo"))
        return true;
    return (turnierart == "Standard" || turnierart == "Latein") && (wettbewerbsart == "SoloWeiblich" || wettbewerbsart == "SoloMaennlich");
}

// Enum `wettbewerbsart`. Nur eindeutige Zuordnungen; "Formation" allein ist
// zweideutig (Std/Lat oder JMC) und bleibt unbekannt.
QString wettbewerbsart(const std::string &s)
{
    if (normiert(s).isEmpty())
        return QStringLiteral("Einzel");
    if (istSoloDuoStdLat(s, {})) // Annahme, docs/wettbewerbsarten/solo-synchro-dtv.md
        return s == "SoloStdLat" ? QStringLiteral("Solo") : QStringLiteral("Duo");
    static const QStringList liste = {"Einzel", "FormationStdLat", "Mannschaft", "Solo", "SoloMaennlich",
                                      "SoloWeiblich", "Duo", "SmallGroup", "FormationJMC"};
    const QString k = suche(s, liste);
    if (!k.isEmpty())
        return k;
    if (normiert(s).compare(QStringLiteral("Paar"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Einzel");
    return {};
}

QString wettbewerbsart(const std::string &s, const std::string &turnierart, bool wdsf)
{
    if (wdsf && istSoloDuoStdLat(s, turnierart) && s.starts_with("Solo")) // Annahme: WDSF-Solo wie das DTV-Solo (SD-1)
        return QStringLiteral("Solo");
    if (s == "Formation" && (turnierart == "Standard" || turnierart == "Latein"))
        return QStringLiteral("FormationStdLat");
    return wettbewerbsart(s);
}

bool istGruppenwettbewerb(const QString &wa)
{
    return wa == QLatin1String("FormationStdLat") || wa == QLatin1String("FormationJMC") || wa == QLatin1String("SmallGroup");
}

// Enum `ltv-schluessel`.
QString landesverband(const std::string &s)
{
    static const QStringList liste = {"HATV", "HTV", "LTVBerlin", "LTVBr", "LTVBremen", "LTVB",
                                      "LTVS", "NTV", "SLT",       "TBW",   "TMV",       "TNW",
                                      "TRP",  "TSH", "TTSV",      "LTVSA"};
    return suche(s, liste);
}

// Wertungstyp (Doku „Wertungstyp [typ]“): K Kreuze, M Mannschaftspunkte,
// P Finalplätze, FK/FP Formation, JK/JP JMC, JS Judging System.
QString wertungstyp(const QString &wa, Rundenart art)
{
    const bool platz = art == Rundenart::Endrunde;
    if (wa == QLatin1String("Einzel"))
        return platz ? QStringLiteral("P") : QStringLiteral("K");
    if (wa == QLatin1String("FormationStdLat"))
        return platz ? QStringLiteral("FP") : QStringLiteral("FK");
    if (wa == QLatin1String("FormationJMC") || wa == QLatin1String("Solo") || wa == QLatin1String("SoloMaennlich")
        || wa == QLatin1String("SoloWeiblich") || wa == QLatin1String("Duo") || wa == QLatin1String("SmallGroup"))
        return platz ? QStringLiteral("JP") : QStringLiteral("JK");
    return {}; // Mannschaft (M) und Unbekanntes: nicht abbildbar
}

bool istPlatzwertung(const QString &typ)
{
    return typ == QLatin1String("P") || typ == QLatin1String("FP") || typ == QLatin1String("JP");
}

QJsonValue rundenschluessel(Rundenart art, int nummer)
{
    if (art == Rundenart::Endrunde)
        return QStringLiteral("F");
    if (nummer >= 1 && nummer <= 9)
        return nummer;
    return QJsonValue(QJsonValue::Null);
}

std::optional<int> teilnahmestatus(const Meldung &m, bool inEinerRunde)
{
    switch (m.anwesenheit) {
    case Anwesenheit::Anwesend:
        return 1;
    case Anwesenheit::FehltEntschuldigt:
        return 2;
    case Anwesenheit::FehltUnentschuldigt:
        return 3;
    case Anwesenheit::Offen:
        break;
    }
    if (inEinerRunde)
        return 1;
    // Abmeldung vor dem Turnier: als „fehlt entschuldigt“ (Annahme, Doku
    // regelt Abmeldungen im Ergebnis nicht).
    if (m.status == Meldestatus::Abgemeldet)
        return 2;
    return std::nullopt;
}

int meldungstyp(const Meldung &m)
{
    // C 16.3.4 / F I 6.6: mittanzende Sieger und Aufsteiger sind Nachmeldungen
    // mit eigenem Typ.
    if (m.sonderstart == Sonderstart::MittanzenderSieger)
        return 3;
    if (m.sonderstart == Sonderstart::Aufsteiger)
        return 4;
    return m.status == Meldestatus::Nachgemeldet ? 2 : 1;
}

int verwarnungDisqualifikation(bool disqualifiziert)
{
    return disqualifiziert ? 3 : 0;
}

int sterneVon(const Meldung &m) { return m.gesetztFuerRunde >= 3 ? 2 : m.gesetztFuerRunde == 2 ? 1 : 0; }

} // namespace tz::esv
