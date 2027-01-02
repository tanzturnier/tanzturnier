#include "wdsfimport.h"

#include "abgleich/personenabgleich.h"
#include "daten/speicher.h"
#include "kern/ajs.h"
#include "kern/aufstellung.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"

#include <QRegularExpression>
#include <QHash>
#include <QDateTime>
#include <QJsonObject>
#include <QSet>

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <tuple>

namespace tz {

namespace {

std::string ss(const QString &s) { return s.toStdString(); }

// „JUNIOR II“ → „Junior II“, „UNDER 21“ → „Under 21“: Wörter mit großem
// Anfang, römische Zahlen bleiben groß.
QString wortweise(const QString &text)
{
    QStringList teile = text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (QString &t : teile) {
        static const QStringList gross{QStringLiteral("I"), QStringLiteral("II"), QStringLiteral("III"), QStringLiteral("IV"),
                                       QStringLiteral("V"), QStringLiteral("NS"), QStringLiteral("PD")};
        const QStringList stuecke = t.toUpper().split(QLatin1Char('/')); // zusammengelegte Gruppen: „JUVENILE I/II“
        if (std::all_of(stuecke.begin(), stuecke.end(), [](const QString &s) { return gross.contains(s); }))
            t = t.toUpper();
        else
            t = t.left(1).toUpper() + t.mid(1).toLower();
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
        {"OPEN WORLD CUP", "WDSF World Cup"}, // Caribbean Rules 1.56.1
        {"INTERNATIONAL INVITATIONAL", "WDSF International Invitational"},
    };
    for (const auto &[wdsf, form] : fest)
        if (a == QLatin1String(wdsf))
            return QString::fromLatin1(form);
    // Kontinente und Regionen stehen vorn: „EUROPE CHAMPIONSHIP“, „ASIA CUP“, „BALK CHAMPIONSHIP“,
    // bei offenen Meisterschaften mit „OPEN“ davor oder danach.
    static const QStringList kontinente{QStringLiteral("EUROPE"), QStringLiteral("EUROPEAN"), QStringLiteral("ASIA"),
                                        QStringLiteral("ASIAN"),  QStringLiteral("AFRICA"),   QStringLiteral("AMERICA"),
                                        QStringLiteral("PAN AMERICAN"), QStringLiteral("OCEANIA"), QStringLiteral("CONTINENTAL")};
    QStringList worte = a.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const bool offen = worte.removeAll(QStringLiteral("OPEN")) > 0;
    const QString ohneOpen = worte.join(QLatin1Char(' '));
    const bool kontinent = std::any_of(kontinente.begin(), kontinente.end(), [&](const QString &k) { return ohneOpen.startsWith(k + QLatin1Char(' ')); });
    if (offen && ohneOpen == QLatin1String("WORLD CHAMPIONSHIP"))
        return QStringLiteral("WDSF Open WM");
    if (ohneOpen.endsWith(QLatin1String(" CHAMPIONSHIP")))
        return !kontinent ? QStringLiteral("WDSF SubKM") : offen ? QStringLiteral("WDSF Open KM") : QStringLiteral("WDSF KM");
    if (ohneOpen.endsWith(QLatin1String(" CUP")) && kontinent)
        return QStringLiteral("WDSF Continental Cup");
    // Unbekanntes bleibt erkennbar und gilt über den Anfang „WDSF“ als WDSF-Turnier.
    return a.isEmpty() ? QStringLiteral("WDSF Open") : QStringLiteral("WDSF ") + wortweise(a);
}

namespace {
// Name ohne Ort und Datum („WDSF Open Solo Latin Female Junior I in Athens - Greece on …“).
QString nameOhneOrt(const WdsfWettbewerb &w)
{
    const qsizetype ende = w.name.indexOf(QStringLiteral(" in "));
    return (ende > 0 ? w.name.left(ende) : w.name).simplified();
}

// Disziplin und Name in Großbuchstaben, nur Wörter, mit Leerzeichen an den Rändern.
QString suchtext(const QString &text)
{
    QString s = text.toUpper();
    for (QChar &c : s)
        if (!c.isLetterOrNumber())
            c = QLatin1Char(' ');
    return QLatin1Char(' ') + s.simplified() + QLatin1Char(' ');
}
bool enthaeltWort(const QString &text, const char *wort) { return text.contains(QLatin1Char(' ') + QLatin1String(wort) + QLatin1Char(' ')); }

// „Solo weiblich“, „Duo“, „Trio mix“, „Small Team“ …, wie die Arten des Regelwerks enden; leer = keine.
QString kategorieIn(const QString &text)
{
    for (const auto &[wdsf, art] : {std::pair("SMALL TEAM", "Small Team"), std::pair("SMALL TEAMS", "Small Team"), std::pair("BIG TEAM", "Big Team"),
                                    std::pair("BIG TEAMS", "Big Team"), std::pair("LARGE TEAM", "Large Team"), std::pair("LARGE TEAMS", "Large Team"),
                                    std::pair("MEGA TEAM", "Mega Team"), std::pair("MEGA TEAMS", "Mega Team")})
        if (enthaeltWort(text, wdsf))
            return QLatin1String(art);
    const QString wer = enthaeltWort(text, "FEMALE") ? QStringLiteral(" weiblich")
                        : enthaeltWort(text, "MALE") ? QStringLiteral(" männlich")
                        : enthaeltWort(text, "MIX") || enthaeltWort(text, "MIXED") ? QStringLiteral(" mix") : QString();
    for (const char *art : {"SOLO", "DUO", "TRIO"})
        if (enthaeltWort(text, art))
            return wortweise(QLatin1String(art)) + wer;
    return {};
}
} // namespace

namespace {
// Ein Lauf von wdsfArtDesWettbewerbs(): sucht die Wörter der WDSF in Disziplin und Name, vom Besonderen zum Allgemeinen.
class Artsuche {
public:
    Artsuche(const WdsfWettbewerb &w, const Regelwerk &regeln)
        : m_w(w), m_regeln(regeln), m_disziplin(suchtext(w.disziplin)), m_text(suchtext(w.disziplin + QLatin1Char(' ') + nameOhneOrt(w))),
          m_kategorie(kategorieIn(m_text)), m_paartanz(paartanz()),
          m_caribbean(hat("CARIBBEAN") || hat("SALSA") || hat("BACHATA") || hat("MERENGUE"))
    {
    }
    WdsfArt suche() const;

private:
    bool hat(const char *wort) const { return enthaeltWort(m_text, wort); }
    QString paartanz() const;
    WdsfArt art(const QString &name, const QString &turnierart) const;
    WdsfArt mitKategorie(const QString &familie, const QString &turnierart) const;
    WdsfArt showDance() const;
    WdsfArt caribbean() const;
    std::optional<WdsfArt> street() const;
    std::optional<WdsfArt> buehne() const;
    WdsfArt solo() const;

    const WdsfWettbewerb &m_w;
    const Regelwerk &m_regeln;
    QString m_disziplin, m_text, m_kategorie, m_paartanz;
    bool m_caribbean;
};

QString Artsuche::paartanz() const
{
    for (const QString &text : {m_disziplin, m_text})
        for (const auto &[wdsf, turnierart] : {std::pair("LATIN", "Latein"), std::pair("STANDARD", "Standard")})
            if (enthaeltWort(text, wdsf))
                return QLatin1String(turnierart);
    return {};
}

// Nur, was das Regelwerk führt. Nennt es die Kategorie ohne Geschlecht („Stage Duo“), zählt auch das.
WdsfArt Artsuche::art(const QString &name, const QString &turnierart) const
{
    QStringList namen{name};
    if (name.endsWith(QLatin1String("weiblich")) || name.endsWith(QLatin1String("männlich")) || name.endsWith(QLatin1String("mix")))
        namen << name.section(QLatin1Char(' '), 0, -2);
    for (const QString &n : std::as_const(namen))
        if (const Wettbewerbsart *a = m_regeln.wettbewerbsart(ss(n)); a && a->turnierart(ss(turnierart)))
            return {ss(n), ss(turnierart)};
    return {};
}

WdsfArt Artsuche::mitKategorie(const QString &familie, const QString &turnierart) const
{
    return m_kategorie.isEmpty() ? WdsfArt{} : art(familie + QLatin1Char(' ') + m_kategorie, turnierart);
}

WdsfArt Artsuche::suche() const
{
    if (hat("SYNCHRO") || hat("SYNCHRONIZED") || hat("SYNCHRONISED"))
        return mitKategorie(QStringLiteral("Synchro"), m_paartanz);
    if (hat("CHOREOGRAPHIC"))
        return mitKategorie(QStringLiteral("Choreographic"), m_paartanz);
    if (hat("TEAM MATCH"))
        return art(QStringLiteral("Team Match"), m_paartanz);
    if (hat("SHOWDANCE") || hat("SHOW DANCE"))
        return showDance();
    if (hat("RUEDA"))
        return mitKategorie(QStringLiteral("Rueda de Casino"), QStringLiteral("Rueda de Casino"));
    if (hat("CARIBBEAN DANCES"))
        return art(QStringLiteral("Caribbean Dances"), QStringLiteral("Caribbean Dances"));
    if (hat("SHINE"))
        return mitKategorie(QStringLiteral("Caribbean Shine"), hat("BACHATA") ? QStringLiteral("Bachata Shine") : QStringLiteral("Salsa Shine"));
    if (m_caribbean)
        return caribbean();
    if (const auto a = street())
        return *a;
    if (const auto a = buehne())
        return *a;
    if (enthaeltWort(m_disziplin, "SMOOTH") && m_kategorie.isEmpty())
        return art(QStringLiteral("Einzel"), QStringLiteral("Smooth"));
    return wdsfSolo(m_w.disziplin) ? solo() : WdsfArt{};
}

WdsfArt Artsuche::showDance() const
{
    const QString caribbean = QStringLiteral("Caribbean Show Dance");
    if (m_caribbean)
        return m_kategorie.isEmpty() ? art(caribbean, caribbean) : mitKategorie(caribbean, caribbean);
    if (hat("STREET DANCE SHOW"))
        return mitKategorie(QStringLiteral("Street"), QStringLiteral("Street Dance Show"));
    if (!m_paartanz.isEmpty() && m_kategorie.isEmpty())
        return art(QStringLiteral("ShowDance"), m_paartanz);
    return mitKategorie(QStringLiteral("Stage Show Dance"), QStringLiteral("Show Dance"));
}

// „SALSA“ allein nennt nicht, ob auf 1 oder auf 2 getanzt wird.
WdsfArt Artsuche::caribbean() const
{
    if (!m_kategorie.isEmpty())
        return {};
    for (const auto &[wdsf, tanz] : {std::pair("SALSA ON 2", "Salsa on 2"), std::pair("SALSA TWO", "Salsa on 2"), std::pair("SALSA ON 1", "Salsa on 1"),
                                     std::pair("SALSA ONE", "Salsa on 1"), std::pair("BACHATA", "Bachata"), std::pair("MERENGUE", "Merengue")})
        if (hat(wdsf))
            return art(QStringLiteral("Caribbean Einzeltanz"), QLatin1String(tanz));
    return art(QStringLiteral("Caribbean Einzeltanz"), QString());
}

std::optional<WdsfArt> Artsuche::street() const
{
    if (hat("BREAKING"))
        return art(QStringLiteral("Breaking"), QStringLiteral("Breaking"));
    if (hat("DISCO") || hat("DISCO DANCE")) {
        const QString disco = hat("ACROBATIC") || hat("FREESTYLE") ? QStringLiteral("Acrobatic Disco Dance") : hat("SLOW") ? QStringLiteral("Disco Slow") : QStringLiteral("Disco Dance");
        return mitKategorie(disco, disco);
    }
    if (hat("HIP HOP") || hat("HIPHOP"))
        return hat("FREESTYLE") || hat("BATTLE") || hat("BATTLES") ? art(QStringLiteral("Hip Hop Freestyle"), QStringLiteral("Hip Hop Freestyle"))
                                                                  : mitKategorie(QStringLiteral("Hip Hop Choreography"), QStringLiteral("Hip Hop Choreography"));
    return std::nullopt;
}

std::optional<WdsfArt> Artsuche::buehne() const
{
    if (hat("FLAMENCO") && hat("TRIPLE"))
        return art(QStringLiteral("Flamenco Solo Triple Dance"), QStringLiteral("Flamenco"));
    if (hat("FLAMENCO") && m_kategorie.startsWith(QLatin1String("Duo")))
        return art(QStringLiteral("Flamenco Duo"), QStringLiteral("Flamenco"));
    for (const auto &disziplinName : {QStringLiteral("Electric Boogie"), QStringLiteral("Techno")}) // Solo und Duo in Heats, eigene Arten
        if (enthaeltWort(m_text, qPrintable(disziplinName.toUpper())) && !m_kategorie.endsWith(QLatin1String("Team")))
            return mitKategorie(disziplinName, disziplinName);
    for (const auto &[wdsf, familie, turnierart] :
         {std::tuple("JAZZ", "Stage", "Jazz"), std::tuple("CONTEMPORARY", "Stage", "Contemporary"), std::tuple("TAP", "Stage", "Tap"),
          std::tuple("BELLY DANCE", "Folklore", "Belly Dance"), std::tuple("FLAMENCO", "Folklore", "Flamenco"),
          std::tuple("STREET DANCE SHOW", "Street", "Street Dance Show"),
          std::tuple("TECHNO", "Street", "Techno")})
        if (hat(wdsf))
            return mitKategorie(QLatin1String(familie), QLatin1String(turnierart));
    return std::nullopt;
}

// Nur mit Geschlecht im Namen; Standard, Latein oder ein Tanz daraus.
WdsfArt Artsuche::solo() const
{
    if (!wdsfDisziplinBekannt(m_w.disziplin))
        return {};
    for (const auto &[wort, name] : {std::pair("FEMALE", "SoloWeiblich"), std::pair("MALE", "SoloMaennlich")})
        if (hat(wort))
            return art(QLatin1String(name), wdsfTurnierart(m_w.disziplin));
    return {};
}

// „MASTER CLASS“ und „RISING STAR“ der Professional Division, sonst die Form der Amateure mit „PD“.
std::string pdTurnierform(const std::string &form, const WdsfWettbewerb &w, const QString &text, bool risingStar)
{
    if (!enthaeltWort(text, "MASTER CLASS"))
        return risingStar ? "WDSF PD Open Rising Star" : form.starts_with("WDSF ") ? "WDSF PD " + form.substr(5) : form;
    if (form == "WDSF Open WM" || form == "WDSF WM")
        return "WDSF PD Open World Championship Master Class";
    if (form == "WDSF World Cup" || w.art.toUpper().contains(QLatin1String("WORLD CUP")))
        return "WDSF PD Open World Cup Master Class";
    return enthaeltWort(suchtext(w.art), "WORLD CHAMPIONSHIP") ? "WDSF PD Open World Championship Master Class" : "WDSF PD Open Master Class";
}
} // namespace

WdsfArt wdsfArtDesWettbewerbs(const WdsfWettbewerb &w, const Regelwerk &regeln)
{
    return Artsuche(w, regeln).suche();
}

std::pair<std::string, std::string> wdsfFormUndGruppe(const WdsfWettbewerb &w, const Regelwerk &regeln)
{
    std::string form = ss(wdsfTurnierform(w.art));
    const std::string gruppe = ss(wdsfStartgruppe(w.altersgruppe));
    // Das Einladungsturnier der Formationen führt das Regelwerk unter eigenem Namen, mit Kreuzen und Plätzen (WDSF Rules F.7).
    if (const Wettbewerbsart *formation = enthaeltWort(suchtext(w.disziplin), "FORMATION") ? regeln.wettbewerbsart("Formation") : nullptr;
        formation && form == "WDSF International Invitational" && !formation->turnierform(form) && formation->turnierform("WDSF Invitational"))
        form = "WDSF Invitational";
    const QString text = suchtext(w.disziplin + QLatin1Char(' ') + w.art + QLatin1Char(' ') + w.altersgruppe + QLatin1Char(' ') + nameOhneOrt(w));
    const Wettbewerbsart *einzel = regeln.wettbewerbsart("Einzel");
    const auto formGefuehrt = [&](const std::string &f) { return einzel && einzel->turnierform(f); };
    const auto gruppeGefuehrt = [&](const std::string &g) { return einzel && std::find(einzel->startgruppen.begin(), einzel->startgruppen.end(), g) != einzel->startgruppen.end(); };
    const bool risingStar = enthaeltWort(text, "RISING STAR") || enthaeltWort(text, "RISING STARS");
    if (!enthaeltWort(text, "PD") && !enthaeltWort(text, "PROFESSIONAL DIVISION"))
        return {risingStar && form == "WDSF Open" && formGefuehrt("WDSF Open Rising Stars") ? "WDSF Open Rising Stars" : form, gruppe};
    const std::string pd = pdTurnierform(form, w, text, risingStar);
    const std::string pdGruppe = gruppe.starts_with("PD ") ? gruppe : "PD " + gruppe;
    // „PD Adult“ gilt auch ohne passende Turnierform nicht für Amateure; nur Unbekanntes bleibt, wie es kam.
    return {formGefuehrt(pd) ? pd : form, gruppeGefuehrt(pdGruppe) ? pdGruppe : gruppe};
}

namespace {
bool inDeutschland(const WdsfWettbewerb &w)
{
    static const QStringList namen{QStringLiteral("GERMANY"), QStringLiteral("GER"), QStringLiteral("DE"), QStringLiteral("DEU"), QStringLiteral("DEUTSCHLAND")};
    return namen.contains(w.land.trimmed().toUpper());
}
} // namespace

QString wdsfErstEsvGrund(const WdsfWettbewerb &w, const Turnier &turnier)
{
    if (turnier.ausEsv || !inDeutschland(w))
        return {};
    return WdsfVeranstaltungslader::tr("Das Turnier findet in Deutschland statt. Es muss zuerst über „Aus der ESV …“ angelegt sein, erst danach lassen "
                                       "sich die Daten der WDSF dazuholen.");
}

bool wdsfWettbewerbUebernehmbar(const WdsfWettbewerb &w, QString *grund, bool ohneEsv)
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
    if (!ohneEsv && inDeutschland(w))
        return nein(WdsfVeranstaltungslader::tr("Turnier in Deutschland: zuerst über „Aus der ESV …“ anlegen."));
    return true;
}

namespace {

// Nummer der WDSF gerade nicht frei: nach dem Melden noch einmal alle zugleich.
struct OffeneNummer {
    int starter, nummer, bisher;
    QString name;
    bool gemeldet;
};

// Was die Schritte von uebernimmWdsfWettbewerb gemeinsam brauchen.
struct Startlistenlauf {
    Veranstaltung &v;
    Turnier &turnier;
    Turnier *ort; // wo die Meldungen stehen: bei einem kombinierten Partner das führende Turnier
    const WdsfWettbewerbsdaten &d;
    WdsfImportbericht &b;
    const std::function<QString(const QString &)> &nation;
    QString kurz;
    bool begonnen;
    bool teamturnier = false;
    QSet<int> vorher;  // vor der Übernahme gemeldete Starter
    QSet<int> inListe; // Starter aus der Startliste der WDSF
    QStringList mitSperre, nichtGemeldet, nichtImPartner;
    QStringList umgestellt; // „Name alt → neu“
    QList<OffeneNummer> offen;

    Verein herkunft(const QString &land) const
    {
        const QString k = nation ? nation(land) : QString();
        return Verein{ss(land), {}, ss(k.isEmpty() ? land : k)};
    }
    // Kombiniert: abgeglichen wird je Ursprungsturnier.
    bool eigene(const Meldung &m) const { return ursprungDerMeldung(*ort, m) == turnier.id; }
    Meldung *gemeldetVon(int starter) const
    {
        Meldung *m = meldungVon(*ort, starter);
        return m && (ort == &turnier || eigene(*m)) ? m : nullptr;
    }
    void merkeUmgestellt(const QString &name, int alt, int neu)
    {
        ++b.nummernGeaendert;
        umgestellt << QStringLiteral("%1 %2 → %3").arg(name).arg(alt).arg(neu);
    }
};

// Was fehlt, wird ergänzt; was schon eingetragen ist, bleibt.
bool ergaenze(std::string &feld, const std::string &wert)
{
    if (!feld.empty() || wert.empty())
        return false;
    feld = wert;
    return true;
}

std::string minText(int min) { return min ? std::to_string(min) : std::string(); }

// --- Turnier ---------------------------------------------------------------------

void ergaenzeWdsfNummer(const Startlistenlauf &l)
{
    Turnier &turnier = l.turnier;
    if (!turnier.wdsfNummer.empty() || l.d.wettbewerb.id <= 0)
        return;
    turnier.wdsfNummer = std::to_string(l.d.wettbewerb.id);
    // Früher stand sie in der Turniernummer; die gehört der Nummer des DTV.
    if (turnier.turnierNummer == turnier.wdsfNummer)
        turnier.turnierNummer.clear();
}

bool andererWettbewerb(const Turnier &turnier, const WdsfWettbewerb &w)
{
    // Ein Solo oder ShowDance unter der Nummer eines Einzels ist ebenso ein anderer Wettbewerb.
    static const QRegularExpression soloOderShow(QStringLiteral("\\bsolo\\b|show\\s*dance"), QRegularExpression::CaseInsensitiveOption);
    const bool einzel = turnier.wettbewerbsart.empty() || turnier.wettbewerbsart == "Einzel";
    return !w.disziplin.isEmpty()
           && ((wdsfDisziplinBekannt(w.disziplin) && ss(wdsfTurnierart(w.disziplin)) != turnier.turnierart) || (einzel && w.disziplin.contains(soloOderShow)));
}

// Aus der ESV angelegt: Turnierform und Altersgruppe der WDSF, danach richten sich Rundenplan und Wertung.
void gleicheTurnierformAb(const Startlistenlauf &l)
{
    Turnier &turnier = l.turnier;
    const WdsfWettbewerb &w = l.d.wettbewerb;
    if (!turnier.ausEsv)
        return;
    if (andererWettbewerb(turnier, w)) {
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Der Wettbewerb %2 der WDSF ist „%3“. Bitte die WDSF-Nummer prüfen.").arg(l.kurz).arg(w.id).arg(w.name);
    } else if (!w.art.isEmpty() && verbandDesTurniers(turnier) == Verband::DTV && !verbandswechselHindernis(l.v, turnier, true).empty()) {
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Das Turnier läuft weiter nach den Regeln des DTV, weil schon Runden angelegt sind oder es mit einem anderen kombiniert ist.").arg(l.kurz);
    } else if (!l.begonnen && !w.art.isEmpty() && !turnier.turnierform.starts_with("WDSF")) {
        turnier.turnierform = ss(wdsfTurnierform(w.art));
        if (verbandDesTurniers(turnier) != Verband::WDSF) // nur WDSF
            turnier.zulassung = turnier.zulassung.empty() ? "WDSF" : "WDSF, " + turnier.zulassung;
        auto [form, gruppe] = wdsfFormUndGruppe(w, regelnDesTurniers(l.v, turnier));
        turnier.turnierform = std::move(form);
        if (!w.altersgruppe.isEmpty())
            turnier.startgruppe = std::move(gruppe);
    }
}

void pruefeTurnierform(const Startlistenlauf &l)
{
    const Turnier &turnier = l.turnier;
    if (const Regelwerk &regeln = regelnDesTurniers(l.v, turnier); !l.begonnen && verbandDesTurniers(turnier) == Verband::WDSF) // nur WDSF
        if (const Wettbewerbsart *a = regeln.wettbewerbsart(turnier.wettbewerbsart); a && !turnier.turnierform.empty() && !a->turnierform(turnier.turnierform)) {
            const QString text = WdsfVeranstaltungslader::tr("Die Turnierform „%1“ führt das Regelwerk im Programm nicht. Die Zahl der Wertungsrichter wird dort nicht "
                                                             "geprüft. Bitte die Turnierform in den Turnierdaten wählen.").arg(QString::fromStdString(turnier.turnierform));
            if (!l.b.hinweise.contains(text)) // einmal je Form, nicht je Wettbewerb
                l.b.hinweise << text;
        }
}

// Kennungen der WDSF am Turnier festhalten; das Hochladen braucht sie. Die eines anderen Wettbewerbs verfallen.
void verwirfFremdeZuordnung(const Startlistenlauf &l)
{
    const int id = l.d.wettbewerb.id;
    if (id <= 0 || l.turnier.wdsfZuordnung.wettbewerb == id)
        return;
    l.turnier.wdsfZuordnung = {id, {}};
    for (Meldung &m : l.ort->meldungen)
        if (l.eigene(m))
            m.wdsfTeilnehmer = 0;
}

// --- Offizielle --------------------------------------------------------------------

// Ohne MIN bleibt die Kennung im Wettbewerb, vom letzten Abruf.
WdsfOffizielleneintrag bekannterOffizieller(const Turnier &turnier, int offizieller)
{
    for (const WdsfOffizielleneintrag &x : turnier.wdsfZuordnung.offizielle)
        if (x.id == offizieller)
            return x;
    return {};
}

Funktionaer *findeFunktionaer(const Startlistenlauf &l, const WdsfOffizieller &o)
{
    const std::string min = minText(o.min);
    Funktionaer *f = findeOffiziellen(l.v.funktionaere, {}, min);
    if (const int id = !f && min.empty() ? bekannterOffizieller(l.turnier, o.id).funktionaerId : 0)
        for (Funktionaer &x : l.v.funktionaere)
            if (x.id == id)
                f = &x;
    return f;
}

// Alle außer den Wertungsrichtern; Chairperson, Musik und Protokoll auch als Rolle im Turnier.
void uebernimmFunktionaer(const Startlistenlauf &l, const WdsfOffizieller &o, const QString &aufgabe, std::vector<WdsfOffizielleneintrag> &kennungen)
{
    Turnier &turnier = l.turnier;
    const std::string min = minText(o.min);
    const bool chair = aufgabe.startsWith(QLatin1String("chair"));
    Funktionaer *f = findeFunktionaer(l, o);
    if (!f) {
        Funktionaer neu;
        neu.id = naechsteId(l.v.funktionaere);
        neu.funktion = ss(chair ? QStringLiteral("Chairperson") : aufgabe == QLatin1String("scrutiny") ? QStringLiteral("Protokoll") : o.aufgabe);
        neu.name = ss(o.name);
        neu.verein = l.herkunft(o.land);
        neu.wdsfId = min;
        l.v.funktionaere.push_back(neu);
        f = &l.v.funktionaere.back();
        ++l.b.offizielleNeu;
    } else {
        if (f->verbandsId != min) // ältere Dateien führen die MIN als Verbands-ID
            ergaenze(f->wdsfId, min);
        ergaenze(f->verein.nation, l.herkunft(o.land).nation);
    }
    kennungen.push_back({o.id, 0, f->id});
    if (std::vector<int> *rolle = aufgabe == QLatin1String("dj")         ? &turnier.rollen.musikIds
                                  : aufgabe == QLatin1String("scrutiny") ? &turnier.rollen.protokollIds
                                                                         : nullptr;
        rolle && std::find(rolle->begin(), rolle->end(), f->id) == rolle->end())
        rolle->push_back(f->id);
    if (chair && turnier.rollen.chairmanId != f->id) {
        if (turnier.rollen.chairmanId == 0 || !l.begonnen)
            turnier.rollen.chairmanId = f->id;
        else
            l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Das Turnier läuft schon; die Chairperson bleibt, wie sie ist (WDSF: %2).").arg(l.kurz, o.name);
    }
}

Wertungsrichter *findeRichter(const Startlistenlauf &l, const WdsfOffizieller &o)
{
    const std::string min = minText(o.min);
    if (Wertungsrichter *x = findeOffiziellen(l.v.wertungsrichter, {}, min))
        return x;
    if (const int id = min.empty() ? bekannterOffizieller(l.turnier, o.id).wertungsrichterId : 0)
        for (Wertungsrichter &x : l.v.wertungsrichter)
            if (x.id == id)
                return &x;
    return nullptr;
}

// Ein laufendes Turnier behält sein Wertungsgericht: Die Spalten der Wertungen hängen daran.
void vergleicheGericht(const Startlistenlauf &l, const QList<WdsfOffizieller> &richter, std::vector<WdsfOffizielleneintrag> &kennungen)
{
    std::vector<int> gericht;
    bool neuePerson = false;
    QStringList namen;
    for (const WdsfOffizieller &o : richter) {
        const Wertungsrichter *r = findeRichter(l, o);
        neuePerson |= !r;
        if (r) {
            l.b.richterZuOffiziellem.insert(o.id, r->id);
            kennungen.push_back({o.id, r->id, 0});
        }
        gericht.push_back(r ? r->id : 0);
        namen << QStringLiteral("%1 %2").arg(o.kennung.toUpper(), o.name);
    }
    if (!richter.isEmpty() && (neuePerson || gericht != l.turnier.wertungsrichterIds))
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Das Turnier läuft schon; das Wertungsgericht bleibt, wie es ist. Die WDSF nennt: %2.")
                            .arg(l.kurz, namen.join(QStringLiteral(", ")));
}

// Legt die Person an oder ergänzt sie; liefert ihre ID.
int uebernimmRichter(const Startlistenlauf &l, const WdsfOffizieller &o, QStringList &andereBuchstaben)
{
    const std::string min = minText(o.min);
    Wertungsrichter *r = findeRichter(l, o);
    if (!r) {
        Wertungsrichter neu;
        neu.id = naechsteId(l.v.wertungsrichter);
        neu.kennung = ss(o.kennung.toUpper());
        neu.name = ss(o.name);
        neu.verein = l.herkunft(o.land);
        neu.wdsfId = min;
        l.v.wertungsrichter.push_back(neu);
        ++l.b.wertungsrichterNeu;
        return neu.id;
    }
    if (r->verbandsId != min)
        ergaenze(r->wdsfId, min);
    ergaenze(r->verein.nation, l.herkunft(o.land).nation);
    if (r->kennung.empty())
        r->kennung = ss(o.kennung.toUpper());
    else if (!o.kennung.isEmpty() && QString::fromStdString(r->kennung) != o.kennung.toUpper())
        andereBuchstaben << QStringLiteral("%1 %2 (%3)").arg(o.name, o.kennung.toUpper(), QString::fromStdString(r->kennung));
    return r->id;
}

void setzeGericht(const Startlistenlauf &l, const QList<WdsfOffizieller> &richter, std::vector<WdsfOffizielleneintrag> &kennungen)
{
    std::vector<int> gericht;
    QStringList andereBuchstaben;
    for (const WdsfOffizieller &o : richter) {
        const int id = uebernimmRichter(l, o, andereBuchstaben);
        gericht.push_back(id);
        l.b.richterZuOffiziellem.insert(o.id, id);
        kennungen.push_back({o.id, id, 0});
    }
    // Das Programm führt einen Buchstaben je Person für die ganze Veranstaltung, die
    // WDSF einen je Wettbewerb: eine Zeile je Turnier, nicht eine je Person.
    if (!andereBuchstaben.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Buchstaben bei der WDSF anders als im Programm (in Klammern): %2. Die Reihenfolge im "
                              "Wertungsgericht ist die der WDSF.")
                            .arg(l.kurz, andereBuchstaben.join(QStringLiteral(", ")));
    if (gericht != l.turnier.wertungsrichterIds) {
        setzeWertungsrichter(l.turnier, gericht);
        l.b.gerichtGesetzt = true;
    }
}

// Wertungsrichter nach Buchstabe, Chairperson als Rolle. Erkannt wird eine
// Person an der MIN, ohne MIN an der Kennung vom letzten Abruf.
void uebernimmOffizielle(const Startlistenlauf &l)
{
    QList<WdsfOffizieller> richter;
    std::vector<WdsfOffizielleneintrag> kennungen;
    for (const WdsfOffizieller &o : l.d.offizielle) {
        const QString aufgabe = o.aufgabe.simplified().toLower();
        if (aufgabe == QLatin1String("adjudicator"))
            richter << o;
        else
            uebernimmFunktionaer(l, o, aufgabe, kennungen);
    }
    std::stable_sort(richter.begin(), richter.end(), [](const WdsfOffizieller &x, const WdsfOffizieller &y) {
        return x.kennung.size() != y.kennung.size() ? x.kennung.size() < y.kennung.size() : x.kennung < y.kennung;
    });
    l.b.richterZuOffiziellem.clear();
    if (l.begonnen)
        vergleicheGericht(l, richter, kennungen);
    else if (!richter.isEmpty())
        setzeGericht(l, richter, kennungen);
    if (l.d.wettbewerb.id > 0 && !kennungen.empty())
        l.turnier.wdsfZuordnung.offizielle = kennungen;
}

// --- Starter -----------------------------------------------------------------------

Person personAus(const WdsfAthlet &a) { return Person{ss(a.vorname), ss(a.nachname), {}, minText(a.min)}; }

void fuelleTeam(Starter &s, const WdsfTeilnehmer &p)
{
    s.art = StarterArt::Team;
    s.teamname = ss(p.name);
    s.musikthema = ss(p.auftrittsname);
    for (const WdsfAthlet &a : p.athleten)
        s.aufstellung.push_back({personAus(a), {}, {}, false, false});
    if (p.athleten.isEmpty())
        for (const WdsfTeammitglied &m : p.mitglieder)
            if (m.min)
                s.aufstellung.push_back({Person{{}, {}, {}, std::to_string(m.min)}, {}, {}, false, false});
    s.verein.name = ss(p.name); // die WDSF führt das Team unter dem Namen seines Klubs
}

Starter starterAus(const Startlistenlauf &l, const WdsfTeilnehmer &p)
{
    Starter s;
    s.verein = l.herkunft(p.land);
    s.wdsfKennung = ss(p.paarId);
    if (p.art == WdsfTeilnehmerart::Team) {
        fuelleTeam(s, p);
        return s;
    }
    // Solistin und Paar sind verschiedene Starter, auch bei gleicher Person.
    s.art = p.art == WdsfTeilnehmerart::Einzel || p.athleten.size() == 1 ? StarterArt::Einzel : StarterArt::Paar;
    if (!p.athleten.isEmpty())
        s.partner = personAus(p.athleten.first());
    else
        s.partner.nachname = ss(p.name); // ohne Einzelabruf nur der ganze Name
    if (p.athleten.size() > 1)
        s.partnerin = personAus(p.athleten.at(1));
    return s;
}

// Bekannte Starter, auch die aus der ESV: an der Kennung der WDSF, an den MIN, nie am Namen.
Startertreffer findeTreffer(const Startlistenlauf &l, const WdsfTeilnehmer &p, const Starter &gesucht)
{
    const Startertreffer t = findeGleichenStarter(l.v, gesucht, &l.turnier);
    if (!t.starterId && p.id > 0) // ohne MIN: an der Teilnehmer-ID vom letzten Abruf
        for (const Meldung &m : l.ort->meldungen)
            if (const Starter *s = m.wdsfTeilnehmer == p.id && l.eigene(m) ? findeStarter(l.v, m.starterId) : nullptr; s && s->art == gesucht.art)
                return Startertreffer{s->id, Gleichheit::Kennung, false};
    return t;
}

bool gesperrtLautEsv(const Turnier &turnier, const Starter &s)
{
    return std::any_of(turnier.esvGesperrt.begin(), turnier.esvGesperrt.end(), [&](const Starter &x) {
        return gleichePersonen(x, s) != Gleichheit::Nein || (s.ausEsv && s.art == x.art && !s.paarId.empty() && s.paarId == x.paarId);
    });
}

std::string geschlechtAus(const WdsfTeammitglied &m)
{
    const QString g = m.geschlecht.left(1).toUpper(); // „Male“, „Female“
    return g == QLatin1String("M") ? "m" : g == QLatin1String("F") || g == QLatin1String("W") ? "w" : "";
}

Aktiver aktiverAusMitglied(const Startlistenlauf &l, const WdsfTeammitglied &m)
{
    // „Muster, Max“, sonst gilt das letzte Wort als Nachname
    const QString name = m.name.simplified();
    const qsizetype komma = name.indexOf(QLatin1Char(',')), leer = name.lastIndexOf(QLatin1Char(' '));
    Aktiver x;
    x.person.nachname = ss((komma >= 0 ? name.left(komma) : name.mid(leer + 1)).trimmed());
    x.person.vorname = ss((komma >= 0 ? name.mid(komma + 1) : name.left(std::max<qsizetype>(leer, 0))).trimmed());
    x.person.wdsfId = minText(m.min);
    x.geschlecht = geschlechtAus(m);
    x.nationalitaet = l.herkunft(m.staatsangehoerigkeit).nation;
    return x;
}

// Tänzerinnen und Tänzer eines Teams. Wer davon tanzt, sagt die WDSF nicht: Das wird je Runde aufgestellt.
std::vector<Aktiver> aktiveAus(const Startlistenlauf &l, const WdsfTeilnehmer &p)
{
    std::vector<Aktiver> liste;
    for (const WdsfAthlet &a : p.athleten) {
        Aktiver x;
        x.person = personAus(a);
        for (const WdsfTeammitglied &m : p.mitglieder)
            if (m.min > 0 && m.min == a.min) {
                x.geschlecht = geschlechtAus(m);
                x.nationalitaet = l.herkunft(m.staatsangehoerigkeit).nation;
            }
        liste.push_back(x);
    }
    if (p.athleten.isEmpty()) // die Meldung nennt niemanden: alle aktiven Mitglieder des Teams
        for (const WdsfTeammitglied &m : p.mitglieder)
            if (m.status.isEmpty() || m.status.compare(QLatin1String("Active"), Qt::CaseInsensitive) == 0)
                liste.push_back(aktiverAusMitglied(l, m));
    return liste;
}

// true: Am Team hat sich etwas geändert.
bool gleicheAufstellungAb(const Startlistenlauf &l, const WdsfTeilnehmer &p, const Starter &team)
{
    bool neuesDabei = false;
    const bool ersteListe = team.aufstellung.empty();
    for (const Aktiver &x : aktiveAus(l, p)) {
        const auto da = std::find_if(team.aufstellung.begin(), team.aufstellung.end(), [&](const Aktiver &y) {
            return !x.person.wdsfId.empty() && x.person.wdsfId == y.person.wdsfId;
        });
        if (da == team.aufstellung.end()) {
            // Ohne MIN nicht wiederzuerkennen: nur beim ersten Mal übernehmen, sonst stünde die Person doppelt.
            if (x.person.wdsfId.empty() && !ersteListe)
                continue;
            neuesDabei |= aendereAktive(l.v, {team.id, {}, x}) == Aktivenfehler::Keiner;
        } else {
            Aktiver y = *da;
            bool anders = ergaenze(y.person.wdsfId, x.person.wdsfId);
            anders |= ergaenze(y.geschlecht, x.geschlecht);
            anders |= ergaenze(y.nationalitaet, x.nationalitaet);
            neuesDabei |= anders && aendereAktive(l.v, {team.id, aktivenschluessel(*da), y}) == Aktivenfehler::Keiner;
        }
    }
    return neuesDabei;
}

int legeStarterAn(const Startlistenlauf &l, const WdsfTeilnehmer &p, const Starter &neu)
{
    l.v.starter.push_back(neu);
    Starter &s = l.v.starter.back();
    s.id = 0;
    s.id = naechsteId(l.v.starter);
    s.aufstellung.clear(); // diente nur dem Vergleich
    if (neu.art == StarterArt::Team)
        gleicheAufstellungAb(l, p, s);
    ++l.b.paare;
    return s.id;
}

bool ergaenzePerson(Person &ziel, const Person &x)
{
    bool neuesDabei = ergaenze(ziel.wdsfId, x.wdsfId);
    if (ziel.vorname.empty() && ziel.nachname.empty()) { // die ESV nennt nicht immer Namen
        neuesDabei |= ergaenze(ziel.vorname, x.vorname);
        neuesDabei |= ergaenze(ziel.nachname, x.nachname);
    }
    return neuesDabei;
}

void ergaenzeStarter(const Startlistenlauf &l, const WdsfTeilnehmer &p, const Starter &neu, const Startertreffer &treffer, Starter &s)
{
    if (treffer.art == Gleichheit::Teilweise)
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 als derselbe Starter geführt wie %3, erkannt nur an einem Teil der Nummern; bitte prüfen.")
                            .arg(l.kurz, p.name, QString::fromStdString(anzeigename(s)));
    if (!s.ausEsv && s.paarId == neu.wdsfKennung)
        s.paarId.clear(); // ältere Dateien führen die Team-ID der WDSF hier
    bool neuesDabei = ergaenze(s.wdsfKennung, neu.wdsfKennung);
    neuesDabei |= ergaenze(s.verein.nation, neu.verein.nation);
    if (neu.art == StarterArt::Team) {
        neuesDabei |= ergaenze(s.musikthema, neu.musikthema);
        neuesDabei |= gleicheAufstellungAb(l, p, s);
    }
    // Nur an der Kennung erkannt: Bei einem Paar der ESV ist offen, welche MIN zu wem gehört.
    const bool zuordenbar = !s.ausEsv || neu.art == StarterArt::Einzel || gleichePersonen(s, neu) != Gleichheit::Nein;
    if (!p.athleten.isEmpty() && neu.art == StarterArt::Paar && !zuordenbar) {
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 ist nur an der WDSF-Kennung erkannt; die MIN bitte selbst eintragen.").arg(l.kurz, p.name);
    } else if (!p.athleten.isEmpty() && neu.art != StarterArt::Team) {
        neuesDabei |= ergaenzePerson(s.partner, treffer.getauscht ? neu.partnerin : neu.partner);
        if (neu.art == StarterArt::Paar)
            neuesDabei |= ergaenzePerson(s.partnerin, treffer.getauscht ? neu.partner : neu.partnerin);
    }
    l.b.ergaenzt += neuesDabei;
}

// --- Meldungen und Startnummern -------------------------------------------------------

// Die Startnummer der WDSF für einen Starter.
struct Wunschnummer {
    bool zulaessig = false; // einstellige kommen von der WDSF selbst und gelten; vierstellige sind dort nicht zulässig
    bool frei = false;
};

// Schon gemeldete Paare zuerst und alle zugleich: Die Nummern können untereinander getauscht sein.
void gleicheBekannteNummernAb(Startlistenlauf &l)
{
    if (!l.ort->runden.empty() || l.begonnen)
        return;
    std::map<int, int> ziele, alt;
    std::map<int, QString> namen;
    for (const WdsfTeilnehmer &p : l.d.teilnehmer) {
        if (p.startnummer <= 0 || p.startnummer > kWdsfStartnummerBis)
            continue;
        const int id = findeTreffer(l, p, starterAus(l, p)).starterId;
        const Meldung *m = id ? l.gemeldetVon(id) : nullptr;
        if (m && findeStarter(l.v, id) && !nummerStehtFest(l.v, *l.ort, id)) {
            ziele.emplace(id, p.startnummer);
            alt.emplace(id, m->startnummer);
            namen.emplace(id, p.name);
        }
    }
    for (int id : setzeStartnummern(l.v, *l.ort, ziele))
        l.merkeUmgestellt(namen[id], alt[id], ziele[id]);
}

// Schon gemeldet: nur die Startnummer angleichen, solange nichts getanzt ist.
void gleicheNummerAb(Startlistenlauf &l, const WdsfTeilnehmer &p, int id, const Meldung &gemeldet, const Wunschnummer &wunsch)
{
    if (p.startnummer <= 0 || gemeldet.startnummer == p.startnummer)
        return;
    const int alt = gemeldet.startnummer;
    // Eingecheckt oder in einem anderen Turnier der Reichweite schon in einer Runde: Nummer bleibt.
    const bool aenderbar = !l.begonnen && l.ort->runden.empty() && wunsch.zulaessig && !nummerStehtFest(l.v, *l.ort, id);
    if (aenderbar && wunsch.frei && setzeStartnummer(l.v, *l.ort, id, p.startnummer))
        l.merkeUmgestellt(p.name, alt, p.startnummer);
    else if (aenderbar)
        l.offen << OffeneNummer{id, p.startnummer, alt, p.name, true};
    else
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 hat bei der WDSF die Startnummer %3, im Programm %4; nicht geändert.")
                            .arg(l.kurz, p.name).arg(p.startnummer).arg(alt);
}

// Nach dem Melden zurückgezogen oder disqualifiziert: nicht still ändern, sondern nennen.
void meldeStand(const Startlistenlauf &l, const WdsfTeilnehmer &p, int id)
{
    const QString stand = p.status.simplified().toLower();
    const Meldung *m = l.gemeldetVon(id);
    if (!m || m->status == Meldestatus::Abgemeldet)
        return;
    if (stand == QLatin1String("withdrawn"))
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 ist laut WDSF zurückgezogen; die Meldung bleibt, bitte prüfen.").arg(l.kurz, p.name);
    else if (stand == QLatin1String("disqualified"))
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 ist laut WDSF disqualifiziert; bitte prüfen.").arg(l.kurz, p.name);
}

// `bisher`: Nummer, die der Starter in einem anderen Turnier schon trägt (vielleicht gedruckt); 0 = keine.
void setzeNeueNummer(Startlistenlauf &l, const WdsfTeilnehmer &p, int id, const Meldung &m, int bisher, const Wunschnummer &wunsch)
{
    if (wunsch.frei && (m.startnummer == p.startnummer || !nummerStehtFest(l.v, l.turnier, id))) {
        if (setzeStartnummer(l.v, l.turnier, id, p.startnummer) && bisher > 0 && bisher != p.startnummer) {
            ++l.b.nummernGeaendert;
            l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 hat jetzt überall die Startnummer %3 der WDSF statt %4. Schon gedruckte Startnummer austauschen.")
                                .arg(l.kurz, p.name).arg(p.startnummer).arg(bisher);
        }
    } else if (p.startnummer > 0 && !wunsch.zulaessig)
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Startnummer %2 von %3 liegt über %4 und ist in WDSF-Turnieren nicht zulässig; das Paar hat die Nummer %5.")
                            .arg(l.kurz).arg(p.startnummer).arg(p.name).arg(kWdsfStartnummerBis).arg(m.startnummer);
    else if (wunsch.frei)
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 hat bei der WDSF die Startnummer %3, im Programm %4; nicht geändert.")
                            .arg(l.kurz, p.name).arg(p.startnummer).arg(m.startnummer);
    else if (p.startnummer > 0 && !nummerStehtFest(l.v, l.turnier, id))
        l.offen << OffeneNummer{id, p.startnummer, bisher, p.name, false};
    else if (p.startnummer > 0)
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Startnummer %2 von %3 ist schon vergeben; das Paar hat die Nummer %4.")
                            .arg(l.kurz).arg(p.startnummer).arg(p.name).arg(m.startnummer);
}

void meldeNeu(Startlistenlauf &l, const WdsfTeilnehmer &p, int id, const Wunschnummer &wunsch)
{
    Veranstaltung &v = l.v;
    if (const std::string grund = kombinationSperrtMeldung(v, l.turnier, id); !grund.empty()) { // kombinierter Partner
        l.b.hinweise << l.kurz + QStringLiteral(": ") + p.name + QStringLiteral(" – ") + QString::fromStdString(grund);
        return;
    }
    if (fuehrendesTurnier(v, l.turnier)) { // Nummern und Anwesenheit gleicht dieser Abruf nur im eigenen Turnier ab
        l.nichtImPartner << p.name;
        return;
    }
    int bisher = 0;
    for (const Turnier &x : v.turniere)
        if (const Meldung *a = gleicherNummernkreis(v, x, l.turnier) ? meldungVon(x, id) : nullptr; a && a->startnummer > 0)
            bisher = a->startnummer;
    Meldung &m = melde(v, l.turnier, id);
    setzeNeueNummer(l, p, id, m, bisher, wunsch);
    const QString status = p.status.simplified().toLower();
    if (status == QLatin1String("excused"))
        m.anwesenheit = Anwesenheit::FehltEntschuldigt;
    else if (status == QLatin1String("noshow"))
        m.anwesenheit = Anwesenheit::FehltUnentschuldigt;
    else if (status == QLatin1String("withdrawn"))
        m.status = Meldestatus::Abgemeldet;
    ++l.b.meldungen;
}

// false: Die Nummer der WDSF ist nicht frei; im zweiten Lauf noch einmal.
bool uebernimmTeilnehmer(Startlistenlauf &l, const WdsfTeilnehmer &p, bool zweiterLauf)
{
    const Starter neu = starterAus(l, p);
    const Startertreffer treffer = findeTreffer(l, p, neu);
    Starter *s = treffer.starterId ? findeStarter(l.v, treffer.starterId) : nullptr;
    const Meldung *gemeldet = s ? l.gemeldetVon(s->id) : nullptr;
    if (s)
        l.b.starterZuTeilnehmer.insert(p.id, s->id);
    if (s && l.inListe.contains(s->id) && gemeldet)
        return true; // doppelt in der Liste
    if (!gemeldet && (gesperrtLautEsv(l.turnier, neu) || (s && gesperrtLautEsv(l.turnier, *s)))) {
        l.mitSperre << p.name;
        return true;
    }
    Wunschnummer wunsch;
    wunsch.zulaessig = p.startnummer <= kWdsfStartnummerBis;
    wunsch.frei = wunsch.zulaessig && startnummerFrei(l.v, l.turnier, p.startnummer, s ? s->id : 0, s ? s->art : neu.art);
    if (!zweiterLauf && !wunsch.frei && !gemeldet)
        return false;
    if (!gemeldet && l.begonnen) {
        l.nichtGemeldet << p.name;
        return true;
    }
    if (s)
        ergaenzeStarter(l, p, neu, treffer, *s);
    const int id = s ? s->id : legeStarterAn(l, p, neu);
    l.inListe.insert(id);
    l.b.starterZuTeilnehmer.insert(p.id, id);
    if (gemeldet) {
        gleicheNummerAb(l, p, id, *gemeldet, wunsch);
        meldeStand(l, p, id);
    } else {
        meldeNeu(l, p, id, wunsch);
    }
    return true;
}

// Erst alle mit freier Nummer der WDSF, dann die übrigen: Eine vom Programm
// vergebene Nummer darf keinem späteren Paar die seine nehmen.
void uebernimmAlleTeilnehmer(Startlistenlauf &l)
{
    QList<const WdsfTeilnehmer *> spaeter;
    for (const WdsfTeilnehmer &p : l.d.teilnehmer) {
        // Teams nur in Wettbewerbe für Teams, Paare und Einzelne nur in die übrigen.
        if ((p.art == WdsfTeilnehmerart::Team) != l.teamturnier)
            l.b.hinweise << (l.teamturnier ? WdsfVeranstaltungslader::tr("%1: „%2“ ist kein Team und wurde nicht übernommen.") : WdsfVeranstaltungslader::tr("%1: Team „%2“ nicht übernommen."))
                                .arg(l.kurz, p.name);
        else if (!uebernimmTeilnehmer(l, p, false))
            spaeter << &p;
    }
    for (const WdsfTeilnehmer *p : spaeter)
        uebernimmTeilnehmer(l, *p, true);
}

void loeseOffeneNummern(Startlistenlauf &l)
{
    std::map<int, int> ziele;
    for (const OffeneNummer &o : std::as_const(l.offen))
        ziele.emplace(o.starter, o.nummer);
    const std::set<int> angeglichen = setzeStartnummern(l.v, *l.ort, ziele);
    for (const OffeneNummer &o : std::as_const(l.offen)) {
        const Meldung *m = l.gemeldetVon(o.starter);
        const int jetzt = (m ? m : meldungVon(l.turnier, o.starter))->startnummer;
        if (angeglichen.contains(o.starter)) {
            if (o.bisher > 0)
                l.merkeUmgestellt(o.name, o.bisher, jetzt);
        } else if (jetzt != o.nummer) {
            l.b.hinweise << (o.gemeldet ? WdsfVeranstaltungslader::tr("%1: %2 hat bei der WDSF die Startnummer %3, im Programm %4; nicht geändert.")
                                              .arg(l.kurz, o.name).arg(o.nummer).arg(jetzt)
                                        : WdsfVeranstaltungslader::tr("%1: Startnummer %2 von %3 ist schon vergeben; das Paar hat die Nummer %4.")
                                              .arg(l.kurz).arg(o.nummer).arg(o.name).arg(jetzt));
        }
    }
    if (!l.umgestellt.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Startnummern an die WDSF angeglichen: %2. Schon gedruckte Startnummern austauschen.")
                            .arg(l.kurz, l.umgestellt.join(QStringLiteral("; ")));
}

void merkeTeilnehmerkennungen(const Startlistenlauf &l)
{
    if (l.d.wettbewerb.id <= 0 || l.d.teilnehmer.isEmpty())
        return;
    for (Meldung &m : l.ort->meldungen) // wer bei der WDSF nicht mehr steht, hat dort auch keine Kennung
        if (l.eigene(m))
            m.wdsfTeilnehmer = 0;
    for (auto it = l.b.starterZuTeilnehmer.cbegin(); it != l.b.starterZuTeilnehmer.cend(); ++it)
        if (Meldung *m = l.gemeldetVon(it.value()); m && l.eigene(*m))
            m->wdsfTeilnehmer = it.key();
}

// --- Bericht -------------------------------------------------------------------------

void berichteAusgelassene(const Startlistenlauf &l)
{
    if (!l.nichtGemeldet.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Das Turnier läuft schon; nicht nachgemeldet: %2.").arg(l.kurz, l.nichtGemeldet.join(QStringLiteral("; ")));
    if (const Turnier *f = fuehrendesTurnier(l.v, l.turnier); f && !l.nichtImPartner.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: gemeinsam getanzt mit „%2“, deshalb nicht gemeldet: %3. Bitte dort „Paar nachmelden …“ wählen und dieses "
                                                    "Turnier angeben, oder unter „Starter“ anhaken.")
                            .arg(l.kurz, QString::fromStdString(f->titel.empty() ? f->startgruppe + " " + f->turnierart : f->titel), l.nichtImPartner.join(QStringLiteral("; ")));
    if (!l.mitSperre.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Startsperre laut ESV, nicht aus der Startliste der WDSF gemeldet: %2.").arg(l.kurz, l.mitSperre.join(QStringLiteral("; ")));
}

QString nummerUndName(const Meldung &m, const Starter &s)
{
    return QStringLiteral("%1 %2").arg(m.startnummer).arg(QString::fromStdString(anzeigename(s)));
}

// Aus der ESV ohne MIN: nicht abgleichbar, also vielleicht gerade ein zweites Mal angelegt.
void berichteOhneMin(const Startlistenlauf &l)
{
    QStringList ohneMin;
    for (const Meldung &m : l.ort->meldungen)
        if (const Starter *s = l.vorher.contains(m.starterId) && !l.inListe.contains(m.starterId) ? findeStarter(l.v, m.starterId) : nullptr; s && ohneWdsfNummer(*s))
            ohneMin << nummerUndName(m, *s);
    if (!ohneMin.isEmpty())
        l.b.hinweise.prepend(WdsfVeranstaltungslader::tr("%1: Diese Starter haben im Programm keine MIN (Teams: keine WDSF-Kennung) und lassen sich nicht mit der Startliste der WDSF "
                                   "abgleichen: %2. Stehen sie dort auch, sind sie danach doppelt: vorher MIN oder WDSF-Kennung eintragen.")
                                 .arg(l.kurz, ohneMin.join(QStringLiteral("; "))));
}

void berichteAuffaelliges(const Startlistenlauf &l)
{
    const Turnier &turnier = l.turnier;
    const WdsfWettbewerb &w = l.d.wettbewerb;
    static const QRegularExpression nurName(QStringLiteral("teacher\\W*(and|&|/)?\\W*student|\\bpro\\W?am\\b"), QRegularExpression::CaseInsensitiveOption);
    if ((turnier.wettbewerbsart.empty() || turnier.wettbewerbsart == "Einzel") && (w.name + QLatin1Char(' ') + w.disziplin).contains(nurName))
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: Laut Name ist „%2“ ein Teacher-and-Student- oder Pro-Am-Wettbewerb. Er läuft als gewöhnliches "
                                                    "Paarturnier; bitte prüfen.").arg(l.kurz, w.name);
    if (const QStringList doppelt = doppeltGemeldet(l.v, turnier); !doppelt.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: doppelt gemeldet (gleiche DTV-Nummer oder MIN), bitte prüfen: %2.").arg(l.kurz, doppelt.join(QStringLiteral("; ")));
}

// Wer im Programm gemeldet ist, bei der WDSF aber nicht, bleibt gemeldet und wird genannt.
void berichteNurHier(const Startlistenlauf &l)
{
    QStringList nurHier;
    for (const Meldung &m : l.ort->meldungen)
        if (l.vorher.contains(m.starterId) && !l.inListe.contains(m.starterId) && m.status != Meldestatus::Abgemeldet)
            if (const Starter *s = findeStarter(l.v, m.starterId))
                nurHier << nummerUndName(m, *s);
    if (!nurHier.isEmpty() && !l.d.teilnehmer.isEmpty())
        l.b.hinweise << WdsfVeranstaltungslader::tr("%1: gemeldet, aber nicht in der Startliste der WDSF: %2.").arg(l.kurz, nurHier.join(QStringLiteral("; ")));
}

void uebernimmStartliste(Startlistenlauf &l)
{
    // Teams tanzen auch außerhalb der Formation: Synchro, Choreographic, Stage, Hip Hop, Disco, Team Match …
    l.teamturnier = l.turnier.wettbewerbsart == "Formation" || starterartDesTurniers(l.turnier, regelnDesTurniers(l.v, l.turnier)) == StarterArt::Team;
    l.b.starterZuTeilnehmer.clear();
    gleicheBekannteNummernAb(l);
    const int meldungenVorher = l.b.meldungen;
    for (const Meldung &m : l.ort->meldungen)
        if (l.eigene(m))
            l.vorher.insert(m.starterId);
    uebernimmAlleTeilnehmer(l);
    loeseOffeneNummern(l);
    merkeTeilnehmerkennungen(l);
    berichteAusgelassene(l);
    if (l.b.meldungen > meldungenVorher)
        berichteOhneMin(l);
    berichteAuffaelliges(l);
    berichteNurHier(l);
}

} // namespace

void uebernimmWdsfWettbewerb(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, const WdsfUebernahme &was,
                             WdsfImportbericht &b, const std::function<QString(const QString &)> &nation)
{
    const QString kurz = QStringLiteral("%1 %2").arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart)).simplified();
    Turnier *ort = &turnier;
    if (const Turnier *f = fuehrendesTurnier(v, turnier))
        ort = &v.turniere[static_cast<std::size_t>(f - v.turniere.data())];
    Startlistenlauf l{v, turnier, ort, d, b, nation, kurz, !turnier.runden.empty()};
    ergaenzeWdsfNummer(l);
    gleicheTurnierformAb(l);
    pruefeTurnierform(l);
    verwirfFremdeZuordnung(l);
    if (was.offizielle)
        uebernimmOffizielle(l);
    if (was.startliste)
        uebernimmStartliste(l);
}

int wdsfWettbewerbsnummer(const Turnier &t)
{
    if (verbandDesTurniers(t) == Verband::TAF) // geht nie an die WDSF, auch nicht mit einer Nummer im Feld
        return 0;
    if (const int n = QString::fromStdString(t.wdsfNummer).trimmed().toInt(); n > 0)
        return n;
    if (!t.ausEsv && t.wdsfNummer.empty() && verbandDesTurniers(t) == Verband::WDSF)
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

void nimmHiesigesMit(const Turnier &vorher, Turnier &t, WdsfImportbericht &b);

void fuehreUebernahmeAus(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, WdsfUebernahme was, WdsfImportbericht &b,
                   const std::function<QString(const QString &)> &nation, const std::string &jetzt)
{
    const bool hatErgebnisse = std::any_of(d.teilnehmer.begin(), d.teilnehmer.end(), [](const WdsfTeilnehmer &p) { return !p.runden.isEmpty(); });
    const bool warAbgeschlossen = turnier.ablauf.zustand == Ablaufzustand::Abgeschlossen;
    std::optional<Turnier> bisher; // mit den Runden, an deren Stelle die der WDSF kommen
    if (was.ergebnisse) {
        was.offizielle = was.startliste = true; // ohne Paare und Gericht keine Wertungen
        if (!hatErgebnisse) {
            ++b.ohneErgebnisse;
        } else if (was.rundenErsetzen && static_cast<int>(turnier.runden.size()) > wdsfRundenzahl(d)) {
            // Hier ist das Turnier weiter als bei der WDSF: nichts verwerfen.
            was.ergebnisse = false;
            b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: Das Turnier hat hier %3 Runden, die WDSF erst %4; die Runden bleiben, wie sie sind.")
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart))
                              .arg(turnier.runden.size()).arg(wdsfRundenzahl(d));
        } else if (was.rundenErsetzen && !turnier.runden.empty()) {
            bisher = turnier;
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
        if (warAbgeschlossen && bisher && endergebnisSteht(turnier)
            && turnier.ablauf.zustand != Ablaufzustand::Abgeschlossen) {
            turnier.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            turnier.ablauf.schritt = Ablaufschritt::Turnierende;
            ++b.abgeschlossen;
        } else if (b.runden > vorher && turnier.ablauf.zustand != Ablaufzustand::Abgeschlossen && endergebnisSteht(turnier)) {
            b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: Das Endergebnis liegt vor. Bitte im Reiter „Abschluss“ selbst abschließen: Das gibt "
                                                      "das Ergebnis im Saal frei.")
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart));
        }
        if (bisher)
            nimmHiesigesMit(*bisher, turnier, b);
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

// --- Was hier anders steht als im Stand der WDSF, ohne das, was dort nur dazukommt. Verglichen wird über die Starter, denn die
// Übernahme gleicht Startnummern an.

int starterZu(const Turnier &t, int nr)
{
    const auto m = std::ranges::find(t.meldungen, nr, &Meldung::startnummer);
    return m == t.meldungen.end() ? 0 : m->starterId;
}

std::set<int> feldVon(const Turnier &t, const Runde &r)
{
    std::set<int> s;
    for (int nr : r.startnummern)
        s.insert(starterZu(t, nr));
    return s;
}

std::set<int> starterMitAusfall(const Turnier &t)
{
    std::set<int> s;
    for (const Runde &r : t.runden)
        for (const Rundenausfall &x : r.ausfaelle)
            s.insert(starterZu(t, x.startnummer));
    for (int nr : disqualifizierte(t))
        s.insert(starterZu(t, nr));
    return s;
}

int kreuzeVon(const Runde &r, std::size_t i)
{
    if (r.eingabeart == Eingabeart::Kreuzsumme)
        return i < r.kreuzsummen.size() ? r.kreuzsummen[i] : -1;
    int n = 0;
    for (const auto &tanz : r.wertungen)
        if (i < tanz.size())
            n += static_cast<int>(std::ranges::count_if(tanz[i], [](int w) { return w != 0; }));
    return n;
}

bool gewertet(const Runde &r, std::size_t i)
{
    return istAjsRunde(r) ? std::ranges::any_of(r.ajs.wertungen, [&](const AjsEintrag &e) { return e.startnummer == r.startnummern[i] && e.wert1 > 0; }) : kreuzeVon(r, i) > 0;
}

// Rohwerte, nicht Summen: AJS 24 zählt Kreuze im Vergleich mit dem Feld, ein noch unvollständiger Stand ändert sie bei allen.
std::vector<int> ajsRohwerte(const AjsRunde &a, const AjsEintrag &e) // AJS 24 je Komponente, denn zusammengefasste kommen einzeln zurück
{
    const std::array roh{e.wert1, e.wert2, e.wert3, e.wert4, e.wert5};
    std::vector<int> w(roh.begin(), roh.end());
    if (ajsMitSkating(a.regeln)) {
        w.clear();
        for (const AjsKomponentenregel &k : a.regeln.komponenten) {
            const int s = ajsSpalteDerKomponente(a, e.tanz, k);
            w.push_back(s >= 0 && s < static_cast<int>(roh.size()) ? roh[static_cast<std::size_t>(s)] : -1);
        }
    }
    if (std::ranges::all_of(w, [](int x) { return x <= 0; })) // lauter Nullen heißt bei der WDSF „nicht gewertet“
        w.clear();
    return w;
}

// Vergleicht die Wertungen der Runde `r` von hier mit `q` von dort.
class Wertungsvergleich {
public:
    Wertungsvergleich(const Turnier &hier, const Runde &r, const Turnier &dort, const Runde &q, std::set<int> &starter)
        : m_hier(hier), m_r(r), m_dort(dort), m_q(q), m_starter(starter), m_taenze(effektiveTaenze(hier, r)), m_taenzeDort(effektiveTaenze(dort, q))
    {
        for (std::size_t i = 0; i < q.startnummern.size(); ++i)
            m_zeile[starterZu(dort, q.startnummern[i])] = i;
    }
    void vergleiche();

private:
    void absoluteWertung();
    void abzug(const AjsEintrag &e, int starter);
    void kreuzsummen();
    void einzelwertungen();
    void zettel(std::size_t tanz, std::size_t richter, std::size_t tanzDort, std::size_t richterDort);

    // Zeile des Starters dort; leer = steht dort nicht in der Runde.
    std::optional<std::size_t> zeileDort(int starter) const
    {
        const auto z = m_zeile.find(starter);
        return z == m_zeile.end() ? std::nullopt : std::optional(z->second);
    }
    int tanzDort(int tanz) const
    {
        return tanz < std::ssize(m_taenze) ? static_cast<int>(std::ranges::find(m_taenzeDort, m_taenze[static_cast<std::size_t>(tanz)]) - m_taenzeDort.begin()) : -1;
    }
    static int wert(const Runde &x, std::size_t tanz, std::size_t i, std::size_t k)
    {
        return tanz < x.wertungen.size() && i < x.wertungen[tanz].size() && k < x.wertungen[tanz][i].size() ? x.wertungen[tanz][i][k] : 0;
    }

    const Turnier &m_hier;
    const Runde &m_r;
    const Turnier &m_dort;
    const Runde &m_q;
    std::set<int> &m_starter;
    std::vector<std::string> m_taenze, m_taenzeDort;
    std::map<int, std::size_t> m_zeile; // Starter -> Zeile dort
};

void Wertungsvergleich::vergleiche()
{
    if (m_r.verfahren != m_q.verfahren)
        for (int nr : m_r.startnummern)
            m_starter.insert(starterZu(m_hier, nr));
    else if (istAjsRunde(m_r))
        absoluteWertung();
    else if (m_r.eingabeart == Eingabeart::Kreuzsumme || m_q.eingabeart == Eingabeart::Kreuzsumme)
        kreuzsummen();
    else
        einzelwertungen();
}

void Wertungsvergleich::absoluteWertung()
{
    std::map<std::tuple<int, int, int>, std::vector<int>> da;
    for (const AjsEintrag &e : m_q.ajs.wertungen)
        da[{e.tanz, starterZu(m_dort, e.startnummer), e.wertungsrichterId}] = ajsRohwerte(m_q.ajs, e);
    for (const AjsEintrag &e : m_r.ajs.wertungen) {
        const int s = starterZu(m_hier, e.startnummer);
        if (!zeileDort(s))
            continue;
        const std::vector<int> w = ajsRohwerte(m_r.ajs, e);
        const auto d = da.find({tanzDort(e.tanz), s, e.wertungsrichterId});
        for (std::size_t k = 0; k < w.size(); ++k)
            if (w[k] >= 0 && (d == da.end() || k >= d->second.size() || d->second[k] != w[k]))
                m_starter.insert(s);
        if (!w.empty())
            abzug(e, s);
    }
}

// Abzug: auch ein hier zurückgenommener, außer der Tanz ist hier noch nicht von allen gewertet
void Wertungsvergleich::abzug(const AjsEintrag &e, int starter)
{
    const auto zettel = [](const Runde &x, int tanz, int nr) { return std::ranges::count_if(x.ajs.wertungen, [&](const AjsEintrag &y) { return y.tanz == tanz && y.startnummer == nr; }); };
    const int nummerDort = m_q.startnummern[*zeileDort(starter)], td = tanzDort(e.tanz);
    const int hierAb = ajsAbzug(m_r.ajs, e.tanz, e.startnummer), dortAb = ajsAbzug(m_q.ajs, td, nummerDort);
    if (hierAb != dortAb && (hierAb > 0 || zettel(m_r, e.tanz, e.startnummer) >= zettel(m_q, td, nummerDort)))
        m_starter.insert(starter);
}

void Wertungsvergleich::kreuzsummen()
{
    for (std::size_t i = 0; i < m_r.startnummern.size(); ++i) {
        const int s = starterZu(m_hier, m_r.startnummern[i]);
        if (const auto z = zeileDort(s); z && kreuzeVon(m_r, i) > 0 && kreuzeVon(m_r, i) != kreuzeVon(m_q, *z))
            m_starter.insert(s);
    }
}

void Wertungsvergleich::einzelwertungen()
{
    const std::vector<int> &richter = effektiveWertungsrichter(m_hier, m_r), &richterDort = effektiveWertungsrichter(m_dort, m_q);
    for (std::size_t tanz = 0; tanz < m_taenze.size(); ++tanz)
        for (std::size_t k = 0; k < richter.size(); ++k)
            zettel(tanz, k, static_cast<std::size_t>(tanzDort(static_cast<int>(tanz))),
                   static_cast<std::size_t>(std::ranges::find(richterDort, richter[k]) - richterDort.begin()));
}

// Ein Tanz eines Wertungsrichters; ein hier leerer Zettel ergibt nichts.
void Wertungsvergleich::zettel(std::size_t tanz, std::size_t richter, std::size_t tanzDort, std::size_t richterDort)
{
    bool belegt = false;
    for (std::size_t i = 0; i < m_r.startnummern.size(); ++i)
        belegt = belegt || wert(m_r, tanz, i, richter) != 0;
    if (!belegt)
        return;
    for (std::size_t i = 0; i < m_r.startnummern.size(); ++i) {
        const int s = starterZu(m_hier, m_r.startnummern[i]), w = wert(m_r, tanz, i, richter);
        const auto z = zeileDort(s);
        const bool leer = istPlatzierungsrunde(m_r) ? w == 0 : kreuzeVon(m_r, i) == 0;
        if (z && !leer && w != wert(m_q, tanzDort, *z, richterDort))
            m_starter.insert(s);
    }
}

// Starter mit anderen Wertungen. Was hier noch leer ist, zählt nicht als eigene Eingabe: ein Zettel (ein Tanz eines
// Wertungsrichters), ein Paar ohne jede Wertung, in der Endrunde ein einzelner Platz.
void andereWertungen(const Turnier &hier, const Runde &r, const Turnier &dort, const Runde &q, std::set<int> &starter)
{
    Wertungsvergleich(hier, r, dort, q, starter).vergleiche();
}

// Starter, die die WDSF als disqualifiziert führt: Dass sie dort in späteren Runden fehlen, ist keine eigene Eingabe.
std::set<int> disqualifiziertBeiDerWdsf(const Turnier &t, const WdsfWettbewerbsdaten &d)
{
    std::set<int> s;
    for (const WdsfTeilnehmer &p : d.teilnehmer)
        if (p.id > 0 && p.status.simplified().compare(QLatin1String("Disqualified"), Qt::CaseInsensitive) == 0)
            for (const Meldung &m : t.meldungen)
                if (m.wdsfTeilnehmer == p.id)
                    s.insert(m.starterId);
    return s;
}

// Starter mit einem anderen Platz im Endergebnis.
std::set<int> anderePlaetze(const Veranstaltung &v, const Turnier &hier, const Veranstaltung &vDort, const Turnier &dort)
{
    std::set<int> plaetze;
    std::map<int, std::pair<int, int>> platz;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(dort, regelnDesTurniers(vDort, dort)).zeilen)
        platz[starterZu(dort, z.startnummer)] = {z.platz.von, z.platz.bis};
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(hier, regelnDesTurniers(v, hier)).zeilen)
        if (const auto p = platz.find(starterZu(hier, z.startnummer)); p != platz.end() && p->second != std::pair(z.platz.von, z.platz.bis))
            plaetze.insert(p->first);
    return plaetze;
}

// Starter einer Runde hier, die dort in dieser Runde fehlen. Ohne Wertung nur, wer dort gar nicht vorkommt und wenn hier sonst
// keine Wertungen fehlen: Ein noch unvollständiger Stand führt auch Paare mit Freilos in der Runde.
std::set<int> nurHierGestartet(const Turnier &hier, const Turnier &dort, bool hierFehltNichts, const std::set<int> &disqualifiziertDort)
{
    std::set<int> gestartet, dabei; // dabei: dort in irgendeiner Runde
    for (const Runde &r : dort.runden)
        dabei.merge(feldVon(dort, r));
    for (std::size_t i = 0; i < hier.runden.size() && i < dort.runden.size(); ++i) {
        const Runde &r = hier.runden[i];
        const std::set<int> da = feldVon(dort, dort.runden[i]);
        for (std::size_t k = 0; k < r.startnummern.size(); ++k) {
            const int s = starterZu(hier, r.startnummern[k]);
            if (!da.contains(s) && !disqualifiziertDort.contains(s) && (gewertet(r, k) || (hierFehltNichts && !dabei.contains(s))))
                gestartet.insert(s);
        }
    }
    return gestartet;
}

bool gleicheFelder(const Turnier &hier, const Turnier &dort)
{
    return std::ranges::equal(hier.runden, dort.runden, [&](const Runde &r, const Runde &q) { return feldVon(hier, r) == feldVon(dort, q); });
}

// „was: Nr. 12, 15“, höchstens 30 Nummern; ohne Starter nichts.
void nenneStarter(QStringList &l, const Turnier &hier, const std::set<int> &starter, const QString &was)
{
    std::set<int> nummern;
    for (const Meldung &m : hier.meldungen)
        if (starter.contains(m.starterId))
            nummern.insert(m.startnummer);
    QStringList n;
    for (int nr : nummern)
        if (n.size() < 30)
            n << QString::number(nr);
    if (const auto rest = static_cast<qsizetype>(nummern.size()) - n.size(); rest > 0)
        n << WdsfVeranstaltungslader::tr("%1 weitere").arg(rest);
    if (!n.isEmpty())
        l << WdsfVeranstaltungslader::tr("%1: Nr. %2").arg(was, n.join(QStringLiteral(", ")));
}

// Wurde die Toleranz der AJS-Runde hier von Hand anders gesetzt als dort?
bool andereToleranz(const Turnier &hier, std::size_t runde, const Runde &q)
{
    const Runde &r = hier.runden[runde];
    return istAjsRunde(r) && istAjsRunde(q) && r.ajs.toleranz > 0 && r.ajs.toleranz != q.ajs.toleranz
           // Die Vorgabe des Regelwerks hat niemand eingetragen.
           && r.ajs.toleranz != ajsToleranzvorgabe(r.ajs.regeln, hier.turnierform, ajsRundentypImTurnier(r.ajs.regeln, hier, static_cast<int>(runde))).hundertstel;
}

// „Nr. 12, 15: …“ je Art der Abweichung; leer = keine.
QStringList abweichungen(const Veranstaltung &v, const Turnier &hier, const Veranstaltung &vDort, const Turnier &dort, const std::set<int> &toleranzGenannt,
                         const std::set<int> &disqualifiziertDort)
{
    std::set<int> stich, plaetze, wertungen, ausfall = starterMitAusfall(hier);
    for (int s : starterMitAusfall(dort))
        ausfall.erase(s);
    std::set<int> neue; // mit Wertungen von dort, die hier anders sind oder fehlen
    for (std::size_t i = 0; i < hier.runden.size() && i < dort.runden.size(); ++i) {
        andereWertungen(hier, hier.runden[i], dort, dort.runden[i], wertungen);
        andereWertungen(dort, dort.runden[i], hier, hier.runden[i], neue);
    }
    for (const Stichrunde &s : hier.stichrunden)
        for (int nr : s.startnummern)
            stich.insert(starterZu(hier, nr));
    // Plätze sagen nur dann etwas über eine eigene Eingabe, wenn hier keine Paare oder Wertungen fehlen, die erst jetzt dazukommen.
    if (gleicheFelder(hier, dort) && (neue.empty() || !wertungen.empty()) && endergebnisSteht(hier) && endergebnisSteht(dort))
        plaetze = anderePlaetze(v, hier, vDort, dort);
    QStringList l;
    nenneStarter(l, hier, ausfall, WdsfVeranstaltungslader::tr("nur hier ausgefallen oder disqualifiziert"));
    nenneStarter(l, hier, nurHierGestartet(hier, dort, neue.empty(), disqualifiziertDort), WdsfVeranstaltungslader::tr("nur hier gestartet"));
    nenneStarter(l, hier, stich, WdsfVeranstaltungslader::tr("nur hier in einer Stichrunde"));
    nenneStarter(l, hier, plaetze, WdsfVeranstaltungslader::tr("anderer Platz"));
    nenneStarter(l, hier, wertungen, WdsfVeranstaltungslader::tr("andere Wertungen"));
    for (std::size_t i = 0; i < hier.runden.size() && i < dort.runden.size(); ++i)
        if (toleranzGenannt.contains(static_cast<int>(i)) && andereToleranz(hier, i, dort.runden[i]))
            l << WdsfVeranstaltungslader::tr("andere Toleranz: %1").arg(QString::fromStdString(rundenName(hier, static_cast<int>(i))));
    return l;
}

// --- Was nur hier steht, über die Übernahme hinweg behalten.

// Baut aus der Runde der WDSF `q` und der hiesigen `r` eine; siehe mitHiesigem().
class Rundenmischung {
public:
    Rundenmischung(const Turnier &hier, const Runde &r, const Turnier &dort, const Runde &q, bool toleranzGenannt, QStringList &weg)
        : m_hier(hier), m_r(r), m_dort(dort), m_q(q), m_toleranzGenannt(toleranzGenannt), m_weg(weg), m_feld(q.startnummern.begin(), q.startnummern.end()),
          m_taenze(effektiveTaenze(dort, q)), m_richter(effektiveWertungsrichter(dort, q)),
          m_gleichesFeld(m_feld == std::set<int>(r.startnummern.begin(), r.startnummern.end())), m_gleicheTaenze(m_taenze == effektiveTaenze(hier, r))
    {
    }
    Runde mische();

private:
    bool gleicheBauart() const
    {
        return m_r.art == m_q.art && m_r.verfahren == m_q.verfahren && (!istAjsRunde(m_r) || ajsMitSkating(m_r.ajs.regeln) == ajsMitSkating(m_q.ajs.regeln));
    }
    Runde hiesigeMitWertungenVonDort() const;
    Runde dortigeMitAngabenVonHier() const;
    void uebernimmAjs(Runde &n) const;
    bool kreuzzahlGiltWeiter() const;
    void ohneUnpassendes(Runde &n);
    void ohneUnpassendeVermerke(Runde &n);
    void ohneUnpassendeAufstellungen(Runde &n);
    template <typename Liste, typename Passt> void siebe(Liste &liste, const QString &was, const Passt &passt);
    template <typename Liste> std::set<int> siebeTeams(Liste &liste) const;

    const Turnier &m_hier;
    const Runde &m_r;
    const Turnier &m_dort;
    const Runde &m_q;
    bool m_toleranzGenannt;
    QStringList &m_weg;
    std::set<int> m_feld;
    std::vector<std::string> m_taenze;
    std::vector<int> m_richter;
    bool m_gleichesFeld, m_gleicheTaenze;
};

Runde Rundenmischung::mische()
{
    Runde n = gleicheBauart() ? hiesigeMitWertungenVonDort() : dortigeMitAngabenVonHier();
    std::erase_if(n.digitalAbgegeben, [&](int id) { return std::ranges::find(m_richter, id) == m_richter.end(); });
    ohneUnpassendes(n);
    ohneUnpassendeVermerke(n);
    ohneUnpassendeAufstellungen(n);
    return n;
}

Runde Rundenmischung::hiesigeMitWertungenVonDort() const
{
    Runde n = m_r;
    n.startnummern = m_q.startnummern;
    n.wertungen = m_q.wertungen;
    n.taenze = m_q.taenze;
    n.wertungsrichterIds = m_q.wertungsrichterIds;
    n.eingabeart = m_q.eingabeart;
    n.kreuzsummen = m_q.kreuzsummen;
    n.erfassteZettel = m_q.erfassteZettel;
    n.zettelstandBekannt = m_q.zettelstandBekannt;
    n.erfassteTanzzettel.clear();
    n.zettelsummen.clear();
    if (n.maske == Eingabemaske::Summenzettel)
        n.maske = m_q.maske;
    n.ausfaelle = m_q.ausfaelle;
    n.feldBehalten = m_q.feldBehalten;
    uebernimmAjs(n);
    if (!kreuzzahlGiltWeiter())
        n.zuQualifizieren = m_q.zuQualifizieren;
    return n;
}

void Rundenmischung::uebernimmAjs(Runde &n) const
{
    n.ajs = m_q.ajs;
    n.ajs.regeln = m_r.ajs.regeln;
    n.ajs.regelwerk = m_r.ajs.regelwerk;
    if (m_r.ajs.toleranz > 0 && !m_toleranzGenannt)
        n.ajs.toleranz = m_r.ajs.toleranz;
    if (!m_gleicheTaenze)
        return;
    for (AjsAbzug &a : n.ajs.abzuege) // mit dem Grund von hier
        if (const auto x = std::ranges::find_if(m_r.ajs.abzuege, [&](const AjsAbzug &y) { return y.tanz == a.tanz && y.startnummer == a.startnummer && y.tausendstel == a.tausendstel; });
            x != m_r.ajs.abzuege.end())
            a = *x;
}

// Die verlangte Kreuzzahl nennt die WDSF nicht immer. Gingen die Zettel hier mit der Zahl auf, gilt sie weiter.
bool Rundenmischung::kreuzzahlGiltWeiter() const
{
    if (!m_gleichesFeld || m_r.zuQualifizieren <= 0)
        return false;
    return m_q.schnitt <= 0 || m_q.schnitt == m_r.schnitt || (!istAjsRunde(m_r) && werteRunde(m_hier, m_r).auswertbar);
}

Runde Rundenmischung::dortigeMitAngabenVonHier() const
{
    Runde n = m_q;
    n.eingabe = m_r.eingabe;
    n.auslosung = m_r.auslosung;
    n.partner = m_r.partner;
    n.lifts = m_r.lifts;
    n.schrittvermerke = m_r.schrittvermerke;
    n.verwarnungen = m_r.verwarnungen;
    n.trickvermerke = m_r.trickvermerke;
    n.nachgerueckt = m_r.nachgerueckt;
    n.schnittBegruendung = m_r.schnittBegruendung;
    n.schnittVorschlag = m_r.schnittVorschlag;
    n.beendet = m_r.beendet;
    n.istzeiten = m_r.istzeiten;
    n.aufstellungen = m_r.aufstellungen;
    n.digitaleAufstellungen = m_r.digitaleAufstellungen;
    return n;
}

// Auslosung, Solotänze und Begründung der Paarzahl gelten nur für dasselbe Feld, dieselben Tänze und denselben Schnitt.
void Rundenmischung::ohneUnpassendes(Runde &n)
{
    if (!m_gleichesFeld || !m_gleicheTaenze) {
        if (m_r.auslosung.herkunft != Losherkunft::Keine || !m_r.auslosung.gruppen.empty())
            m_weg << WdsfVeranstaltungslader::tr("Auslosung");
        n.auslosung = m_q.auslosung;
        n.partner = m_q.partner;
        n.direktWeiter = m_q.direktWeiter;
    }
    if (!m_gleicheTaenze) {
        if (!m_r.solotaenze.empty())
            m_weg << WdsfVeranstaltungslader::tr("Solotänze");
        n.solotaenze = m_q.solotaenze;
        n.duell = m_q.duell;
        n.tanzwahlVon = m_q.tanzwahlVon;
        if (n.istzeiten.size() > 1) { // je Tanz eine
            n.istzeiten.clear();
            m_weg << WdsfVeranstaltungslader::tr("Ist-Zeiten");
        }
    }
    n.schnitt = m_q.schnitt;
    if (m_q.schnitt != m_r.schnitt) {
        if (!m_r.schnittBegruendung.empty())
            m_weg << WdsfVeranstaltungslader::tr("Begründung der Paarzahl für die nächste Runde („%1“)").arg(QString::fromStdString(m_r.schnittBegruendung));
        n.schnittBegruendung.clear();
        n.schnittVorschlag = 0;
    }
}

// Behält, was `passt`; die Startnummern der übrigen stehen danach in `weg`.
template <typename Liste, typename Passt>
void Rundenmischung::siebe(Liste &liste, const QString &was, const Passt &passt)
{
    std::set<int> nummern;
    std::erase_if(liste, [&](const auto &x) {
        const bool raus = !passt(x);
        if (raus)
            nummern.insert(x.startnummer);
        return raus;
    });
    for (int nr : nummern)
        m_weg << WdsfVeranstaltungslader::tr("%1 Nr. %2").arg(was).arg(nr);
}

void Rundenmischung::ohneUnpassendeVermerke(Runde &n)
{
    const auto dabei = [&](const auto &x) { return m_feld.contains(x.startnummer); };
    siebe(n.lifts, WdsfVeranstaltungslader::tr("Lift"), [&](const Liftwertung &x) {
        return dabei(x) && std::ranges::find(m_taenze, x.tanz) != m_taenze.end() && std::ranges::find(m_richter, x.wertungsrichterId) != m_richter.end();
    });
    siebe(n.verwarnungen, WdsfVeranstaltungslader::tr("Verwarnung"), dabei);
    // Eine Disqualifikation steht bei der WDSF nicht; übernommen wird ihr Stand dann nur ausdrücklich.
    siebe(n.schrittvermerke, WdsfVeranstaltungslader::tr("Vermerk zur Schrittbegrenzung"), [&](const Schrittvermerk &x) { return dabei(x) && !x.disqualifikation; });
    siebe(n.trickvermerke, WdsfVeranstaltungslader::tr("Vermerk zur Trickbegrenzung"), [&](const Trickvermerk &x) { return dabei(x) && !x.disqualifikation; });
    siebe(n.nachgerueckt, WdsfVeranstaltungslader::tr("Nachrücker"), dabei);
}

// Nimmt Teams heraus, die nicht im Feld sind, und nennt ihre Startnummern.
template <typename Liste>
std::set<int> Rundenmischung::siebeTeams(Liste &liste) const
{
    std::set<int> nummern;
    std::erase_if(liste, [&](const auto &x) {
        const Meldung *m = meldungVon(m_dort, x.starterId);
        const bool raus = !m || !m_feld.contains(m->startnummer);
        if (raus && m)
            nummern.insert(m->startnummer);
        return raus;
    });
    return nummern;
}

void Rundenmischung::ohneUnpassendeAufstellungen(Runde &n)
{
    std::set<int> ohneAufstellung = siebeTeams(n.aufstellungen);
    ohneAufstellung.merge(siebeTeams(n.digitaleAufstellungen));
    for (int nr : ohneAufstellung)
        m_weg << WdsfVeranstaltungslader::tr("%1 Nr. %2").arg(WdsfVeranstaltungslader::tr("Aufstellung")).arg(nr);
}

// Runde der WDSF `q` mit dem, was nur an der hiesigen `r` steht und zu Feld, Tänzen und Wertungsgericht noch passt. Beide tragen
// dieselben Startnummern. `weg`: was nicht mehr passt.
Runde mitHiesigem(const Turnier &hier, const Runde &r, const Turnier &dort, const Runde &q, bool toleranzGenannt, QStringList &weg)
{
    return Rundenmischung(hier, r, dort, q, toleranzGenannt, weg).mische();
}

// Hat die WDSF zu Runde `r` nichts anderes und nichts weiter als `q`?
bool nichtsNeues(const Turnier &hier, const Runde &r, const Turnier &dort, const Runde &q, bool toleranzGenannt)
{
    if (r.art != q.art || r.verfahren != q.verfahren || !r.ausfaelle.empty() || feldVon(hier, r) != feldVon(dort, q)
        || std::ranges::any_of(r.schrittvermerke, &Schrittvermerk::disqualifikation) || std::ranges::any_of(r.trickvermerke, &Trickvermerk::disqualifikation))
        return false;
    std::set<int> anders;
    andereWertungen(hier, r, dort, q, anders);
    andereWertungen(dort, q, hier, r, anders);
    if (!anders.empty())
        return false;
    // Alles Übrige: Ändert die Übernahme nichts an der Runde, gibt es nichts Neues. So fehlt hier auch kein Feld, das sie künftig mitnimmt.
    QStringList weg;
    Runde vorher = r, danach = mitHiesigem(hier, r, dort, q, toleranzGenannt, weg);
    const auto gleichrichten = [](const Turnier &t, Runde &x) { // dasselbe, nur anders dargestellt, oder oben schon verglichen
        x.taenze = effektiveTaenze(t, x);
        x.wertungsrichterIds = effektiveWertungsrichter(t, x);
        std::ranges::sort(x.wertungsrichterIds);
        std::ranges::sort(x.ajs.ausgefallen);
        for (std::vector<int> &gruppe : x.ajs.gruppen)
            std::ranges::sort(gruppe);
        if (x.ajs.tanzarten.empty())
            x.ajs.tanzarten.assign(x.taenze.size(), AjsTanzart::Gruppe);
        const Runde leer;
        x.startnummern = leer.startnummern;
        x.wertungen = leer.wertungen;
        x.ajs.wertungen = leer.ajs.wertungen;
        x.ajs.abzuege = leer.ajs.abzuege;
        x.ajs.kriterien = leer.ajs.kriterien; // wie viele Werte einzeln gegeben sind, sagt die WDSF nicht
        x.eingabeart = leer.eingabeart;
        x.kreuzsummen = leer.kreuzsummen;
        x.maske = leer.maske;
        x.zettelsummen = leer.zettelsummen;
        x.erfassteTanzzettel = leer.erfassteTanzzettel;
        x.erfassteZettel = leer.erfassteZettel;
        x.zettelstandBekannt = leer.zettelstandBekannt;
        x.digitalAbgegeben = leer.digitalAbgegeben;
        x.feldBehalten = leer.feldBehalten; // setzt nimmHiesigesMit()
        x.schnitt = leer.schnitt;           // ebenso: Bei der letzten Runde weiß die WDSF noch nicht, wie viele weiterkommen
        x.zuQualifizieren = leer.zuQualifizieren;
        x.schnittBegruendung = leer.schnittBegruendung;
        x.schnittVorschlag = leer.schnittVorschlag;
    };
    gleichrichten(hier, vorher);
    gleichrichten(dort, danach);
    const auto text = [](Runde x) {
        Turnier t;
        t.runden.push_back(std::move(x));
        return turnierNachJson(t);
    };
    return text(std::move(vorher)) == text(std::move(danach));
}

// Ein Lauf von nimmHiesigesMit().
class Hiesiges {
public:
    Hiesiges(const Turnier &vorher, Turnier &t, WdsfImportbericht &b) : m_vorher(vorher), m_t(t), m_b(b), m_alt(vorher), m_wdsf(t) {}
    void nimmMit();

private:
    void nummeriereUm();
    bool neuZusammensetzen(std::size_t i) const;
    Runde zusammengesetzt(std::size_t i);
    Runde unveraendert(std::size_t i) const;
    void ohneAusgefallene();
    void behalteAblauf();
    bool toleranzGenannt(std::size_t i) const { return m_b.toleranzGenannt.contains(static_cast<int>(i)); }

    const Turnier &m_vorher;
    Turnier &m_t;
    WdsfImportbericht &m_b;
    Turnier m_alt; // `vorher` mit den Startnummern von jetzt
    const Turnier m_wdsf; // nur der Stand der WDSF
    bool m_andereNummern = false;
    std::vector<bool> m_gleich; // je Runde: nichts Neues
    bool m_allesGleich = false;
};

void Hiesiges::nummeriereUm()
{
    std::vector<std::tuple<int, int, int>> nummern; // alt, Zwischennummer, neu: Zwei Starter können getauscht haben
    for (const Meldung &m : m_vorher.meldungen)
        if (const Meldung *x = meldungVon(m_t, m.starterId); x && x->startnummer != m.startnummer)
            nummern.emplace_back(m.startnummer, 1000000 + static_cast<int>(nummern.size()), x->startnummer);
    for (const auto &[von, ueber, nach] : nummern) {
        for (const Runde &r : m_alt.runden)
            m_andereNummern = m_andereNummern || std::ranges::find(r.startnummern, von) != r.startnummern.end();
        ersetzeInRunden(m_alt, von, ueber);
    }
    for (const auto &[von, ueber, nach] : nummern)
        ersetzeInRunden(m_alt, ueber, nach);
    for (Meldung &m : m_alt.meldungen)
        if (const Meldung *x = meldungVon(m_t, m.starterId))
            m.startnummer = x->startnummer;
}

void Hiesiges::nimmMit()
{
    nummeriereUm();
    m_gleich.assign(m_wdsf.runden.size(), false);
    for (std::size_t i = 0; i < m_gleich.size() && i < m_alt.runden.size(); ++i)
        m_gleich[i] = nichtsNeues(m_alt, m_alt.runden[i], m_wdsf, m_wdsf.runden[i], toleranzGenannt(i));
    const auto gleiche = static_cast<int>(std::ranges::count(m_gleich, true));
    m_allesGleich = gleiche == std::ssize(m_alt.runden) && m_alt.runden.size() == m_wdsf.runden.size();
    for (std::size_t i = 0; i < m_gleich.size() && i < m_alt.runden.size(); ++i)
        m_t.runden[i] = neuZusammensetzen(i) ? zusammengesetzt(i) : unveraendert(i);
    m_b.rundenUnveraendert += gleiche;
    m_b.rundenVerworfen += static_cast<int>(m_alt.runden.size()) - gleiche;
    m_b.runden -= gleiche;
    if (!m_allesGleich)
        ohneAusgefallene();
    else if (m_vorher.stichrunden.empty()) // Stichrunden ersetzt nur, wer es ausdrücklich wählt
        behalteAblauf();
}

// Kommt danach etwas Neues, steht die Zahl der Weitergekommenen erst jetzt fest. Mit anderen Nummern gilt die Reihenfolge der WDSF.
bool Hiesiges::neuZusammensetzen(std::size_t i) const
{
    return !m_gleich[i] || m_andereNummern || (i + 1 < m_gleich.size() && !m_gleich[i + 1] && m_alt.runden[i].schnitt != m_wdsf.runden[i].schnitt);
}

Runde Hiesiges::zusammengesetzt(std::size_t i)
{
    const Runde &r = m_alt.runden[i];
    QStringList weg;
    Runde n = mitHiesigem(m_alt, r, m_wdsf, m_wdsf.runden[i], toleranzGenannt(i), weg);
    const QString gruppe = QString::fromStdString(m_t.startgruppe), art = QString::fromStdString(m_t.turnierart);
    const QString runde = QString::fromStdString(rundenName(m_wdsf, static_cast<int>(i)));
    if (istAjsRunde(r) && istAjsRunde(n) && r.ajs.toleranz > 0 && n.ajs.toleranz != r.ajs.toleranz)
        m_b.hinweise << WdsfVeranstaltungslader::tr("%1 %2, %3: Es gilt jetzt die Toleranz der WDSF, %4 statt %5.")
                            .arg(gruppe, art, runde, QString::fromStdString(ajsToleranzText(n.ajs.toleranz)), QString::fromStdString(ajsToleranzText(r.ajs.toleranz)));
    if (!weg.isEmpty())
        m_b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: %3 steht bei der WDSF anders als bisher hier. Das passt nicht mehr dazu und ist entfallen: %4.")
                            .arg(gruppe, art, runde, weg.join(QStringLiteral(", ")));
    return n;
}

Runde Hiesiges::unveraendert(std::size_t i) const
{
    const Runde &r = m_alt.runden[i];
    Runde n = r;
    if (i > 0 && !m_gleich[i - 1])
        n.feldBehalten = m_wdsf.runden[i].feldBehalten;
    if (!m_allesGleich) { // das Wertungsgericht des Turniers kann jetzt ein anderes sein
        if (const std::vector<int> richter = effektiveWertungsrichter(m_vorher, r); richter != effektiveWertungsrichter(m_t, n))
            n.wertungsrichterIds = richter;
    }
    return n;
}

// Wer hier ohne Ersatz ausgefallen ist, bleibt bei der WDSF gemeldet. Ins Wertungsgericht kommt er dadurch nicht zurück.
void Hiesiges::ohneAusgefallene()
{
    const std::vector<int> aus = ausgefalleneOhneErsatz(m_vorher);
    if (aus.empty())
        return;
    std::vector<std::vector<int>> gerichte;
    for (const Runde &r : m_t.runden)
        gerichte.push_back(effektiveWertungsrichter(m_t, r));
    std::erase_if(m_t.wertungsrichterIds, [&](int id) {
        return std::ranges::find(aus, id) != aus.end() && std::ranges::find(m_vorher.wertungsrichterIds, id) == m_vorher.wertungsrichterIds.end();
    });
    for (std::size_t i = 0; i < gerichte.size(); ++i)
        if (effektiveWertungsrichter(m_t, m_t.runden[i]) != gerichte[i])
            m_t.runden[i].wertungsrichterIds = gerichte[i];
    if (m_t.wertungsrichterIds == m_vorher.wertungsrichterIds)
        m_b.gerichtGesetzt = false;
}

void Hiesiges::behalteAblauf()
{
    if (m_b.gerichtGesetzt && m_t.wertungsrichterIds != m_vorher.wertungsrichterIds)
        m_b.gerichtGesetzt = false;
    m_t.wertungsrichterIds = m_vorher.wertungsrichterIds; // wie bei jedem Turnier, das schon läuft
    const Turnierablauf neu = std::exchange(m_t.ablauf, m_vorher.ablauf);
    if (neu.zustand == Ablaufzustand::Abgeschlossen && m_t.ablauf.zustand != Ablaufzustand::Abgeschlossen) {
        m_t.ablauf.zustand = neu.zustand;
        m_t.ablauf.schritt = neu.schritt;
        m_t.ablauf.runde = neu.runde;
        m_t.ablauf.beginn = neu.beginn;
    }
}

// Nach der Übernahme: Runden, zu denen die WDSF nichts Neues hat, stehen wieder da wie vorher. Die anderen behalten, was nur hier
// steht. Hat sie gar nichts Neues, bleibt auch der Ablauf; ist der Wettbewerb dort vorbei, wird nur abgeschlossen.
void nimmHiesigesMit(const Turnier &vorher, Turnier &t, WdsfImportbericht &b)
{
    Hiesiges(vorher, t, b).nimmMit();
}

// Stünde hier nach der Übernahme (`danach`) weniger als jetzt: Runden, Wertungen, das Endergebnis oder der Abschluss?
bool verliertDurch(const Turnier &danach, const Turnier &jetzt, bool richterFehlen)
{
    if (danach.runden.size() < jetzt.runden.size() || (endergebnisSteht(jetzt) && !endergebnisSteht(danach))
        || (jetzt.ablauf.zustand == Ablaufzustand::Abgeschlossen && danach.ablauf.zustand != Ablaufzustand::Abgeschlossen))
        return true;
    // Weniger Wertungen zählen nur als Lücke, solange der Stand der WDSF kein vollständiges Endergebnis ist oder ihr
    // Wertungsrichter fehlen. Sonst ist es eine Korrektur, etwa ein herausgenommener Wertungsrichter.
    if (endergebnisSteht(danach) && !richterFehlen)
        return false;
    for (std::size_t i = 0; i < jetzt.runden.size(); ++i)
        if (jetzt.runden[i].verfahren == danach.runden[i].verfahren && wertungsumfang(danach.runden[i]) < wertungsumfang(jetzt.runden[i]) - 1e-9)
            return true;
    return false;
}

} // namespace

void uebernimmWdsf(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, WdsfUebernahme was, WdsfImportbericht &b,
                   const std::function<QString(const QString &)> &nation, const std::string &jetzt)
{
    if (const QString grund = wdsfErstEsvGrund(d.wettbewerb, turnier); !was.ohneEsv && !grund.isEmpty()) {
        b.hinweise << grund;
        return;
    }
    // „Ersetzen“ erst an einer Kopie: Was hier steht, weicht nur einem Stand der WDSF, der mindestens so weit ist.
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return &t == &turnier; });
    if (was.ergebnisse && was.rundenErsetzen && !turnier.runden.empty() && it != v.turniere.end()
        && static_cast<int>(turnier.runden.size()) <= wdsfRundenzahl(d)) {
        Veranstaltung probe = v;
        Turnier &p = probe.turniere[static_cast<std::size_t>(it - v.turniere.begin())];
        WdsfImportbericht pb;
        fuehreUebernahmeAus(probe, p, d, was, pb, nation, jetzt);
        if (verliertDurch(p, turnier, !pb.nichtZugeordnet.isEmpty())) {
            was.ergebnisse = false;
            b.hinweise << WdsfVeranstaltungslader::tr("%1 %2: Der Stand der WDSF lässt sich nicht vollständig übernehmen (%3). Die Runden und "
                                                      "das Ergebnis hier bleiben, wie sie sind.")
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart),
                                   !pb.nichtZugeordnet.isEmpty()   ? pb.nichtZugeordnet
                                   : !pb.ohneEndergebnis.isEmpty() ? pb.ohneEndergebnis
                                                                   : WdsfVeranstaltungslader::tr("es fehlen Runden oder Wertungen"));
        } else if (const QStringList l = abweichungen(v, turnier, probe, p, pb.toleranzGenannt, disqualifiziertBeiDerWdsf(p, d)); !l.isEmpty()) {
            // Ob eine eigene Eingabe neuer ist oder eine Korrektur der WDSF, ist nicht zu erkennen: Das entscheidet ein Mensch.
            was.ergebnisse = was.auchAbweichende;
            b.hinweise << (was.auchAbweichende
                               ? WdsfVeranstaltungslader::tr("%1 %2: Hier stand etwas anderes als bei der WDSF (%3). Es gilt jetzt der Stand der WDSF.")
                               : WdsfVeranstaltungslader::tr("%1 %2: Hier steht etwas anderes als bei der WDSF (%3). Die Runden und das Ergebnis hier bleiben, wie sie "
                                                             "sind. Gilt der Stand der WDSF, „Auch Turniere ersetzen, die hier anders stehen“ ankreuzen."))
                              .arg(QString::fromStdString(turnier.startgruppe), QString::fromStdString(turnier.turnierart), l.join(QStringLiteral("; ")));
        }
    }
    fuehreUebernahmeAus(v, turnier, d, was, b, nation, jetzt);
}

namespace {

// Erster und letzter Tag; die Gruppe nennt nicht immer beide.
std::pair<QDate, QDate> zeitraum(const WdsfVeranstaltungsdaten &daten)
{
    QDate von = daten.gruppe.von, bis = daten.gruppe.bis;
    for (const auto &w : daten.wettbewerbe) {
        const QDate tag = w.wettbewerb.datum;
        if (tag.isValid() && (!von.isValid() || tag < von))
            von = tag;
        if (tag.isValid() && (!bis.isValid() || tag > bis))
            bis = tag;
    }
    return {von, bis};
}

// Teams der Bühnendisziplinen (Jazz, Show Dance, Modern) nennt die Disziplin nicht: Dort steht das Team in der
// Altersgruppe („JUVENILE T“) und im Namen („Small Team“), und gemeldet sind Teams.
bool sindTeams(const WdsfWettbewerbsdaten &d)
{
    if (d.teilnehmer.isEmpty())
        return d.wettbewerb.name.contains(QLatin1String(" Team "), Qt::CaseInsensitive) || d.wettbewerb.altersgruppe.simplified().toUpper().endsWith(QLatin1String(" T"));
    return std::all_of(d.teilnehmer.begin(), d.teilnehmer.end(), [](const WdsfTeilnehmer &p) { return p.art == WdsfTeilnehmerart::Team; });
}

// Solo, Einzeltanz und Paare derselben Altersgruppe stehen nebeneinander: Der Titel unterscheidet sie
// („WDSF Open Solo Latin Female Junior I“, „1 Dance Basic Solo Samba Female Youth“, ohne Ort und Datum).
// Reine Paarturniere in Standard, Latein und Kombination tragen keinen eigenen Titel.
bool brauchtTitel(const WdsfWettbewerb &w)
{
    const QString schlicht = w.disziplin.simplified().toUpper();
    return schlicht != QLatin1String("STANDARD") && schlicht != QLatin1String("LATIN") && schlicht != QLatin1String("TEN DANCE")
           && !(schlicht.contains(QLatin1String("FORMATION")) && wdsfDisziplinBekannt(w.disziplin));
}

// Ein Lauf von veranstaltungAusWdsf().
class Veranstaltungsanlage {
public:
    Veranstaltungsanlage(Veranstaltung &v, WdsfImportbericht &b) : m_v(v), m_b(b) {}
    void legeAn(const WdsfWettbewerbsdaten &d, const std::function<QString(const QString &)> &nation, bool ohneEsv);
    void nenneOffenes();

private:
    Turnier turnier(const WdsfWettbewerbsdaten &d);
    std::vector<std::string> taenzeFuer(const Turnier &t, const WdsfWettbewerb &w, const Regelwerk &regeln, bool eigeneArt) const;
    void benenne(Turnier &t, const WdsfWettbewerb &w);

    Veranstaltung &m_v;
    WdsfImportbericht &m_b;
    QStringList m_fremd; // Disziplinen, die das Regelwerk nicht führt
    int m_solo = 0;
};

void Veranstaltungsanlage::legeAn(const WdsfWettbewerbsdaten &d, const std::function<QString(const QString &)> &nation, bool ohneEsv)
{
    QString grund;
    if (!wdsfWettbewerbUebernehmbar(d.wettbewerb, &grund, ohneEsv)) {
        m_b.hinweise << WdsfVeranstaltungslader::tr("%1 nicht übernommen: %2").arg(d.wettbewerb.name, grund);
        return;
    }
    m_v.turniere.push_back(turnier(d));
    // Ergebnisse, soweit der Lader sie mitgebracht hat (WdsfUebernahme::ergebnisse beim Laden).
    WdsfUebernahme was;
    was.ohneEsv = ohneEsv;
    was.ergebnisse = std::any_of(d.teilnehmer.begin(), d.teilnehmer.end(), [](const WdsfTeilnehmer &p) { return !p.runden.isEmpty(); });
    uebernimmWdsf(m_v, m_v.turniere.back(), d, was, m_b, nation, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
    ++m_b.turniere;
}

Turnier Veranstaltungsanlage::turnier(const WdsfWettbewerbsdaten &d)
{
    const WdsfWettbewerb &w = d.wettbewerb;
    const bool bekannt = wdsfDisziplinBekannt(w.disziplin);
    Turnier t;
    t.id = naechsteId(m_v.turniere);
    t.wettbewerbsart = ss(wdsfWettbewerbsart(w.disziplin));
    if (!bekannt && sindTeams(d))
        t.wettbewerbsart = "Formation";
    t.turnierform = ss(wdsfTurnierform(w.art));
    t.datum = ss(w.datum.toString(Qt::ISODate));
    t.zulassung = "WDSF";
    // Solo, Synchro, ShowDance, Caribbean … sind seit der Fassung 2027 eigene Wettbewerbsarten.
    // Ältere Fassungen kennen sie nicht: dort bleibt „Einzel“ oder „Formation“.
    const Regelwerk &regeln = regelnDesTurniers(m_v, t);
    const WdsfArt art = wdsfArtDesWettbewerbs(w, regeln);
    const bool eigeneArt = !art.wettbewerbsart.empty();
    if (eigeneArt)
        t.wettbewerbsart = art.wettbewerbsart;
    std::tie(t.turnierform, t.startgruppe) = wdsfFormUndGruppe(w, regeln);
    t.turnierart = eigeneArt ? art.turnierart : ss(wdsfTurnierart(w.disziplin));
    t.taenze = taenzeFuer(t, w, regeln, eigeneArt);
    if (!eigeneArt && !bekannt && !m_fremd.contains(QString::fromStdString(t.turnierart)))
        m_fremd << QString::fromStdString(t.turnierart);
    t.wdsfNummer = std::to_string(w.id);
    if (brauchtTitel(w))
        benenne(t, w);
    return t;
}

std::vector<std::string> Veranstaltungsanlage::taenzeFuer(const Turnier &t, const WdsfWettbewerb &w, const Regelwerk &regeln, bool eigeneArt) const
{
    if (const QString einzeltanz = wdsfEinzeltanz(w.disziplin); !einzeltanz.isEmpty())
        return {ss(einzeltanz)};
    if (eigeneArt)
        return regeln.wettbewerbsart(t.wettbewerbsart)->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe); // Juvenile I: drei Tänze
    if (wdsfDisziplinBekannt(w.disziplin) || t.wettbewerbsart == "Formation")
        return taenze(QString::fromStdString(t.wettbewerbsart), QString::fromStdString(t.turnierart));
    return {t.turnierart};
}

void Veranstaltungsanlage::benenne(Turnier &t, const WdsfWettbewerb &w)
{
    const QString einzeltanz = wdsfEinzeltanz(w.disziplin);
    t.titel = ss(nameOhneOrt(w));
    if (t.titel.empty())
        t.titel = (wdsfSolo(w.disziplin) ? "Solo " : "") + (einzeltanz.isEmpty() ? t.turnierart : ss(einzeltanz)) + " " + t.startgruppe;
    m_solo += wdsfSolo(w.disziplin) && t.wettbewerbsart == "Einzel";
}

void Veranstaltungsanlage::nenneOffenes()
{
    if (!m_fremd.isEmpty())
        m_b.hinweise.prepend(WdsfVeranstaltungslader::tr("Diese Disziplinen führt das Regelwerk im Programm nicht: %1. Die Turniere sind mit einem "
                                                         "Tanz dieses Namens angelegt. Bitte Wettbewerbs- und Turnierart in den Turnierdaten wählen, vorher beginnt das Turnier nicht.")
                                 .arg(m_fremd.join(QStringLiteral(", "))));
    if (m_solo > 0)
        m_b.hinweise.prepend(WdsfVeranstaltungslader::tr("%n Solo-Wettbewerb(e) als Einzelturnier mit Solistinnen und Solisten angelegt, am Titel "
                                                         "erkennbar. Ob weiblich oder männlich, geht aus den Daten nicht hervor; bitte die Wettbewerbsart in den Turnierdaten wählen.",
                                                         nullptr, m_solo));
}

} // namespace

Veranstaltung veranstaltungAusWdsf(const WdsfVeranstaltungsdaten &daten, const QString &titel, WdsfImportbericht *bericht,
                                   const std::function<QString(const QString &)> &nation, bool ohneEsv)
{
    WdsfImportbericht b;
    Veranstaltung v;
    v.titel = ss(titel.trimmed());
    const auto [von, bis] = zeitraum(daten);
    v.datumVon = ss(von.toString(Qt::ISODate));
    v.datumBis = ss(bis.toString(Qt::ISODate));
    v.turnierstaette.ort = ss(daten.gruppe.ort);
    // Den Ausrichter nennt die WDSF nicht, wohl aber das Land; die Videoausgabe zeigt es neben dem Ort.
    if (const QString kuerzel = nation ? nation(daten.gruppe.land) : QString(); !kuerzel.isEmpty())
        v.ausrichter.nation = ss(kuerzel);
    // Die WDSF vergibt Startnummern je Wettbewerb; dieselbe Nummer kann in zwei
    // Wettbewerben verschiedene Paare meinen.
    v.startnummernModus = StartnummernModus::JeTurnier;
    belegeRegelwerkVor(v);

    QList<WdsfWettbewerbsdaten> sortiert = daten.wettbewerbe;
    std::stable_sort(sortiert.begin(), sortiert.end(),
                     [](const auto &a, const auto &b) { return a.wettbewerb.datum < b.wettbewerb.datum; });
    Veranstaltungsanlage anlage(v, b);
    for (const WdsfWettbewerbsdaten &d : sortiert)
        anlage.legeAn(d, nation, ohneEsv);
    anlage.nenneOffenes();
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
    m_client.wettbewerbe(f, [this, lauf, gruppe](const WdsfErgebnis<QList<WdsfWettbewerb>> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        QList<WdsfWettbewerb> l = e.wert;
        for (WdsfWettbewerb &w : l)
            if (w.land.isEmpty())
                w.land = gruppe.land;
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
    // Ob ein Wettbewerb geschlossen ist, entscheidet bei Ergebnissen über den Abschluss, Disziplin und Art prüft und braucht die
    // Startliste; „WDSF aktualisieren“ kennt nur die Nummer.
    const auto brauchtStatus = [&was](const WdsfWettbewerb &w) { return (was.ergebnisse && w.status.isEmpty()) || w.disziplin.isEmpty(); };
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
                WdsfWettbewerb &w = m_daten.wettbewerbe[i].wettbewerb;
                w.status = e.wert.status;
                if (w.disziplin.isEmpty()) {
                    w.name = e.wert.name;
                    w.disziplin = e.wert.disziplin;
                    w.altersgruppe = e.wert.altersgruppe;
                    w.art = e.wert.art;
                    w.land = e.wert.land;
                }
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
