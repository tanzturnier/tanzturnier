#include "speicher.h"
#include "kern/ajs.h"
#include "kern/qsatz.h"

#include <algorithm>
#include <cmath>

#include <QFileInfo>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStorageInfo>
#include <QSet>

#include "daten/layoutdatei.h"
#include "daten/regelwerkdatei.h"
#include "daten/sicherung.h"
#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/jmc.h"
#include "kern/phasenstand.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <map>
#include <optional>
#include <set>

namespace tz {
namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }
std::string s(const QJsonValue &v) { return v.toString().toStdString(); }

void setzeFehler(QString *fehler, const QString &text)
{
    if (fehler)
        *fehler = text;
}

QJsonObject json(const Person &p)
{
    QJsonObject o{{"vorname", q(p.vorname)}, {"nachname", q(p.nachname)}};
    if (!p.dtvId.empty())
        o["dtvId"] = q(p.dtvId);
    if (!p.wdsfId.empty())
        o["wdsfId"] = q(p.wdsfId);
    return o;
}
Person person(const QJsonValue &v)
{
    const auto o = v.toObject();
    Person p;
    p.vorname = s(o["vorname"]);
    p.nachname = s(o["nachname"]);
    p.dtvId = s(o["dtvId"]);
    p.wdsfId = s(o["wdsfId"]);
    return p;
}

QJsonObject json(const Verein &v)
{
    QJsonObject o{{"name", q(v.name)}, {"ltv", q(v.ltv)}};
    if (!v.nation.empty())
        o["nation"] = q(v.nation);
    return o;
}
Verein verein(const QJsonValue &v)
{
    const auto o = v.toObject();
    Verein x;
    x.name = s(o["name"]);
    x.ltv = s(o["ltv"]);
    x.nation = s(o["nation"]);
    return x;
}

const char *kRundenart[] = {"vorrunde", "zwischenrunde", "endrunde"};
const char *kStarterArt[] = {"paar", "einzel", "team"};
const char *kMeldestatus[] = {"regulaer", "nachgemeldet", "abgemeldet"};
const char *kAnwesenheit[] = {"offen", "anwesend", "fehltEntschuldigt", "fehltUnentschuldigt"};
const char *kWrAnwesenheit[] = {"offen", "anwesend", "abgemeldet"};
const char *kGebuehrart[] = {"vorgabe", "befreit", "abweichend"};
const char *kZahlart[] = {"bar", "ueberweisung", "sonstige"};

// Cent-Beträge: ganzzahlig lesen (toInteger, 64 Bit); fehlt/ungültig → 0.
Cent cent(const QJsonValue &w) { return static_cast<Cent>(w.toInteger(0)); }
const char *kEingabe[] = {"papier", "digital"};
const char *kLosherkunft[] = {"keine", "ausgelost", "von-hand", "extern"};
const char *kModus[] = {"einheitlich", "jeTurnier", "jeTag"};
const char *kAusfallart[] = {"nichtAngetreten", "aufgabe", "verletzung", "disqualifikation"};
const char *kEingabeart[] = {"einzelkreuze", "kreuzsumme"};
const char *kEingabemaske[] = {"zettel", "tanz", "tanz-offen", "summenzettel"};
const char *kZustand[] = {"", "nichtBegonnen", "laeuft", "abgeschlossen", "ausgefallen"};
const char *kSchritt[] = {"pruefung", "checkin", "rundenermittlung", "wertung", "qualifikation", "endrundenergebnis",
                          "turnierende"};
// Format 3 (Regel-Engine Schritt 6): Phase und Schnappschuss je Runde. Diese
// Listen werden beim Laden streng geprüft (unbekannt = Ablehnung mit Feldpfad,
// kein Rückfall auf den ersten Wert).
const char *kPhasentyp[] = {"sichtung", "auswahl", "platzierung"}; // Reihenfolge wie Phasentyp
const char *kFeldliste[] = {"gewaehlte", "uebrige"};               // Reihenfolge wie Feldliste
const char *kFacette[] = {"auswertung", "planung", "auswahl", "platzierung", "startfolge", "gleichstand"}; // wie Facette


const char *kPositionsart[] = {"runde", "tanz", "siegerehrung", "frei"}; // wie Positionsart

QJsonArray json(const std::vector<int> &liste);
QJsonArray json(const std::vector<std::string> &liste);
std::vector<std::string> texte(const QJsonValue &v);

template <size_t N>
int index(const char *const (&namen)[N], const QString &wert, int ersatz)
{
    for (size_t i = 0; i < N; ++i)
        if (wert == QLatin1String(namen[i]))
            return static_cast<int>(i);
    return ersatz;
}

// --- Zeitplan (docs/zeitplan.md, additiv 2026-12-24) ------------------------
// Geschrieben wird nur, was von der Vorgabe abweicht.
QJsonObject json(const Istzeit &i)
{
    QJsonObject o{{"start", q(i.start)}};
    if (!i.ende.empty())
        o["ende"] = q(i.ende);
    if (i.geschaetzt)
        o["geschaetzt"] = true;
    return o;
}
Istzeit istzeit(const QJsonValue &v)
{
    const auto o = v.toObject();
    return {s(o["start"]), s(o["ende"]), o["geschaetzt"].toBool()};
}

// Feldnamen der Zeitvorgaben (Sekunden bzw. Anzahl), gleich für beide Ebenen.
// `kleinster`: kleinere Werte in der Datei sind unbrauchbar und fallen weg.
struct Vorgabefeld {
    const char *name;
    int Zeitvorgaben::*allgemein;
    std::optional<int> ZeitvorgabenTurnier::*jeTurnier;
    int kleinster;
};
const Vorgabefeld kVorgabefelder[] = {
    {"faktorErsteRunde", &Zeitvorgaben::faktorErsteRunde, &ZeitvorgabenTurnier::faktorErsteRunde, 0},
    {"faktorZwischenrunde", &Zeitvorgaben::faktorZwischenrunde, &ZeitvorgabenTurnier::faktorZwischenrunde, 0},
    {"faktorEndrunde", &Zeitvorgaben::faktorEndrunde, &ZeitvorgabenTurnier::faktorEndrunde, 0},
    {"faktorGeneralLook", &Zeitvorgaben::faktorGeneralLook, &ZeitvorgabenTurnier::faktorGeneralLook, 0},
    {"paareJeGruppe", &Zeitvorgaben::paareJeGruppe, &ZeitvorgabenTurnier::paareJeGruppe, 1},
    {"zuschlagVorstellung", &Zeitvorgaben::zuschlagVorstellung, &ZeitvorgabenTurnier::zuschlagVorstellung, 0},
    {"siegerehrung", &Zeitvorgaben::siegerehrung, &ZeitvorgabenTurnier::siegerehrung, 0},
    {"aufteilenAbGruppen", &Zeitvorgaben::aufteilenAbGruppen, &ZeitvorgabenTurnier::aufteilenAbGruppen, 0},
    {"umziehpause", &Zeitvorgaben::umziehpause, &ZeitvorgabenTurnier::umziehpause, 0},
};
QJsonObject json(const ZeitvorgabenTurnier &z)
{
    QJsonObject o;
    for (const Vorgabefeld &f : kVorgabefelder)
        if (const auto &w = z.*f.jeTurnier)
            o[QLatin1String(f.name)] = *w;
    return o;
}
ZeitvorgabenTurnier zeitvorgabenTurnier(const QJsonObject &o)
{
    ZeitvorgabenTurnier z;
    for (const Vorgabefeld &f : kVorgabefelder)
        if (const int w = o[QLatin1String(f.name)].toInt(-1); w >= f.kleinster)
            z.*f.jeTurnier = w;
    return z;
}

QJsonObject json(const Zeitplanposition &p)
{
    QJsonObject o{{"id", p.id}, {"art", kPositionsart[static_cast<int>(p.art)]}};
    if (p.turnierId != 0)
        o["turnier"] = p.turnierId;
    if (!p.runde.empty())
        o["runde"] = q(p.runde);
    if (p.tanz >= 0)
        o["tanz"] = p.tanz;
    if (!p.titel.empty())
        o["titel"] = q(p.titel);
    if (!p.taenze.empty())
        o["taenze"] = json(p.taenze);
    if (p.gruppen > 0)
        o["gruppen"] = p.gruppen;
    if (p.paareJeGruppe > 0)
        o["paareJeGruppe"] = p.paareJeGruppe;
    if (p.dauer >= 0)
        o["dauer"] = p.dauer;
    if (!p.nichtVor.empty())
        o["nichtVor"] = q(p.nichtVor);
    if (!p.veroeffentlicht.empty())
        o["veroeffentlicht"] = q(p.veroeffentlicht);
    if (p.startetVonSelbst)
        o["startetVonSelbst"] = true;
    if (p.endetVonSelbst)
        o["endetVonSelbst"] = true;
    if (p.mindestdauer >= 0)
        o["mindestdauer"] = p.mindestdauer;
    if (p.ist != Istzeit{})
        o["ist"] = json(p.ist);
    return o;
}
Zeitplanposition zeitplanposition(const QJsonValue &v)
{
    const auto o = v.toObject();
    Zeitplanposition p;
    p.id = o["id"].toInt();
    // Unbekannte Art (neuerer Stand): als freier Block, damit die Zeit belegt bleibt.
    p.art = static_cast<Positionsart>(index(kPositionsart, o["art"].toString(), 3));
    p.turnierId = o["turnier"].toInt();
    p.runde = s(o["runde"]);
    p.tanz = o["tanz"].toInt(-1);
    p.titel = s(o["titel"]);
    p.taenze = texte(o["taenze"]);
    p.gruppen = std::max(0, o["gruppen"].toInt());
    p.paareJeGruppe = std::max(0, o["paareJeGruppe"].toInt());
    p.dauer = std::max(-1, o["dauer"].toInt(-1));
    p.nichtVor = s(o["nichtVor"]);
    p.veroeffentlicht = s(o["veroeffentlicht"]);
    p.startetVonSelbst = o["startetVonSelbst"].toBool();
    p.endetVonSelbst = o["endetVonSelbst"].toBool();
    p.mindestdauer = std::max(-1, o["mindestdauer"].toInt(-1));
    p.ist = istzeit(o["ist"]);
    return p;
}

QJsonObject json(const Zeitplan &z)
{
    QJsonObject vorgaben;
    for (const Vorgabefeld &f : kVorgabefelder)
        vorgaben[QLatin1String(f.name)] = z.vorgaben.*f.allgemein;
    QJsonArray tage;
    for (const Zeitplantag &t : z.tage) {
        QJsonArray positionen;
        for (const Zeitplanposition &p : t.positionen)
            positionen.append(json(p));
        tage.append(QJsonObject{{"tag", q(t.tag)}, {"flaeche", t.flaecheId}, {"beginn", q(t.beginn)}, {"positionen", positionen}});
    }
    QJsonObject o{{"vorgaben", vorgaben}, {"tage", tage}};
    QJsonArray hinweise;
    for (const Zeitplanhinweis &h : z.hinweise) {
        QJsonObject j{{"text", q(h.text)}};
        if (!h.textEn.empty())
            j["textEn"] = q(h.textEn);
        if (!h.bis.empty())
            j["bis"] = q(h.bis);
        hinweise.append(j);
    }
    if (!hinweise.isEmpty())
        o["hinweise"] = hinweise;
    if (!z.veroeffentlichtUm.empty())
        o["veroeffentlichtUm"] = q(z.veroeffentlichtUm);
    return o;
}
Zeitplan zeitplan(const QJsonObject &o)
{
    Zeitplan z;
    const auto vorgaben = o["vorgaben"].toObject();
    for (const Vorgabefeld &f : kVorgabefelder)
        if (const int w = vorgaben[QLatin1String(f.name)].toInt(-1); w >= f.kleinster)
            z.vorgaben.*f.allgemein = w;
    for (const auto &e : o["tage"].toArray()) {
        const auto j = e.toObject();
        Zeitplantag t{s(j["tag"]), j["flaeche"].toInt(), s(j["beginn"]), {}};
        for (const auto &p : j["positionen"].toArray())
            t.positionen.push_back(zeitplanposition(p));
        z.tage.push_back(std::move(t));
    }
    for (const auto &e : o["hinweise"].toArray())
        z.hinweise.push_back({s(e.toObject()["text"]), s(e.toObject()["textEn"]), s(e.toObject()["bis"])});
    z.veroeffentlichtUm = s(o["veroeffentlichtUm"]);
    return z;
}

QJsonArray json3(const std::vector<std::vector<std::vector<int>>> &w)
{
    QJsonArray a;
    for (const auto &tanz : w) {
        QJsonArray t;
        for (const auto &zeile : tanz)
            t.append(json(zeile));
        a.append(t);
    }
    return a;
}

// Wert eines kanonisch gespeicherten Parameters (wie Bausteinbezug::parameter);
// Gegenstück zu kompakterWert (daten/regelwerkdatei.h).
QJsonValue wertAusKompakt(const std::string &k)
{
    return QJsonDocument::fromJson("[" + QByteArray::fromStdString(k) + "]").array().first();
}

QJsonObject json(const Rundenschnappschuss &x)
{
    QJsonArray bausteine;
    for (const Bausteinvermerk &b : x.bausteine) {
        QJsonObject e{{"facette", kFacette[static_cast<int>(b.facette)]}, {"baustein", QString::fromStdString(b.kennung)}};
        if (!b.parameter.empty()) {
            QJsonObject par;
            for (const auto &[name, wert] : b.parameter)
                par[QString::fromStdString(name)] = wertAusKompakt(wert);
            e["parameter"] = par;
        }
        bausteine.append(e);
    }
    QJsonObject o{{"bausteine", bausteine}};
    if (!x.ablauf.empty())
        o["ablauf"] = QString::fromStdString(x.ablauf);
    if (!x.wertung.empty())
        o["wertung"] = QString::fromStdString(x.wertung);
    if (x.abgeleitet)
        o["abgeleitet"] = true;
    return o;
}

// Liest einen geprüften Schnappschuss (pruefeRundenfelder).
Rundenschnappschuss schnappschuss(const QJsonObject &o)
{
    Rundenschnappschuss x;
    x.ablauf = o["ablauf"].toString().toStdString();
    x.wertung = o["wertung"].toString().toStdString();
    x.abgeleitet = o["abgeleitet"].toBool(false);
    for (const auto &e : o["bausteine"].toArray()) {
        const QJsonObject j = e.toObject();
        Bausteinvermerk b;
        b.facette = static_cast<Facette>(index(kFacette, j["facette"].toString(), 0));
        b.kennung = j["baustein"].toString().toStdString();
        const QJsonObject par = j["parameter"].toObject();
        for (auto it = par.begin(); it != par.end(); ++it)
            b.parameter.emplace_back(it.key().toStdString(), kompakterWert(it.value()).toStdString());
        x.bausteine.push_back(std::move(b));
    }
    return x;
}

QJsonArray json(const std::vector<std::string> &liste)
{
    QJsonArray a;
    for (const auto &e : liste)
        a.append(q(e));
    return a;
}
std::vector<std::string> texte(const QJsonValue &v)
{
    std::vector<std::string> liste;
    for (const auto &e : v.toArray())
        liste.push_back(s(e));
    return liste;
}

QJsonArray json(const std::vector<int> &liste)
{
    QJsonArray a;
    for (int e : liste)
        a.append(e);
    return a;
}
std::vector<int> zahlen(const QJsonValue &v)
{
    std::vector<int> liste;
    for (const auto &e : v.toArray())
        liste.push_back(e.toInt());
    return liste;
}

const char *kAbrufstand[] = {"vorschau", "uebernommen", "keine", "konflikt", "veraltet"};
QJsonArray json(const std::vector<DigitaleAufstellung> &liste)
{
    QJsonArray l;
    for (const DigitaleAufstellung &a : liste)
        l.append(QJsonObject{{"starter", a.starterId}, {"stand", kAbrufstand[static_cast<int>(a.stand)]}, {"kuerzel", q(a.kuerzel)},
                             {"startkarte", a.startkarte}, {"version", a.version}, {"erstelltAm", q(a.erstelltAm)}, {"abgerufen", q(a.abgerufen)},
                             {"meldung", q(a.meldung)}, {"einsatz", json(a.einsatz)}, {"ersatz", json(a.ersatz)}});
    return l;
}
std::vector<DigitaleAufstellung> digitaleAufstellungen(const QJsonValue &v)
{
    std::vector<DigitaleAufstellung> l;
    for (const auto &e : v.toArray()) {
        const auto o = e.toObject();
        l.push_back({o["starter"].toInt(), static_cast<Abrufstand>(index(kAbrufstand, o["stand"].toString(), 0)), s(o["kuerzel"]),
                     o["startkarte"].toInt(-1), o["version"].toInt(), s(o["erstelltAm"]), s(o["abgerufen"]), s(o["meldung"]), texte(o["einsatz"]),
                     texte(o["ersatz"])});
    }
    return l;
}
QJsonArray ausfaelleJson(const std::vector<Rundenausfall> &l)
{
    QJsonArray a;
    for (const auto &x : l) {
        QJsonObject j{{"startnummer", x.startnummer},
                      {"abTanz", x.abTanz},
                      {"art", kAusfallart[static_cast<int>(x.art)]},
                      {"entschuldigt", x.entschuldigt},
                      {"begruendung", q(x.begruendung)}};
        if (!x.gruppen.empty())
            j["gruppen"] = json(x.gruppen);
        if (x.sperre) // additiv 2026-12-29
            j["sperre"] = true;
        a.append(j);
    }
    return a;
}

std::vector<Rundenausfall> ausfaelleAus(const QJsonValue &w)
{
    std::vector<Rundenausfall> l;
    for (const auto &e : w.toArray()) {
        const auto j = e.toObject();
        l.push_back({j["startnummer"].toInt(), j["abTanz"].toInt(),
                     static_cast<Ausfallart>(index(kAusfallart, j["art"].toString(), 0)),
                     j["entschuldigt"].toBool(), s(j["begruendung"]), zahlen(j["gruppen"]), j["sperre"].toBool()});
    }
    return l;
}

// Je Element ein Eintrag.
template <typename Liste, typename Eintrag>
QJsonArray jsonListe(const Liste &liste, Eintrag eintrag)
{
    QJsonArray a;
    for (const auto &x : liste)
        a.append(eintrag(x));
    return a;
}

QJsonObject json(const Wrgruppe &g)
{
    return {{"name", q(g.name)}, {"gebiete", json(g.gebiete)}, {"wertungsrichter", json(g.wertungsrichterIds)}};
}
QJsonArray json(const std::vector<Wrgruppe> &liste)
{
    return jsonListe(liste, [](const Wrgruppe &g) { return json(g); });
}

// Geschrieben wird nur, was gesetzt ist: Fehlende Felder lesen sich als Vorgabe.
void setzeText(QJsonObject &o, const char *feld, const std::string &wert)
{
    if (!wert.empty())
        o[QLatin1String(feld)] = q(wert);
}
void setzeWahr(QJsonObject &o, const char *feld, bool wert)
{
    if (wert)
        o[QLatin1String(feld)] = true;
}
template <typename Liste>
void setzeListe(QJsonObject &o, const char *feld, const Liste &liste)
{
    if (!liste.empty())
        o[QLatin1String(feld)] = json(liste);
}
template <typename Liste, typename Eintrag>
void setzeListe(QJsonObject &o, const char *feld, const Liste &liste, Eintrag eintrag)
{
    if (!liste.empty())
        o[QLatin1String(feld)] = jsonListe(liste, eintrag);
}

// Eingabeweg, Masken und der Stand der Zettel.
void erfassungInsJson(QJsonObject &o, const Runde &r)
{
    if (r.eingabeart != Eingabeart::Einzelkreuze)
        o["eingabeart"] = kEingabeart[static_cast<int>(r.eingabeart)];
    setzeListe(o, "kreuzsummen", r.kreuzsummen);
    if (r.maske != Eingabemaske::Zettel)
        o["eingabemaske"] = kEingabemaske[static_cast<int>(r.maske)];
    setzeListe(o, "erfassteTanzzettel", r.erfassteTanzzettel,
               [](const auto &x) { return QJsonObject{{"wertungsrichter", x.wertungsrichterId}, {"tanz", q(x.tanz)}}; });
    setzeListe(o, "zettelsummen", r.zettelsummen, [](const auto &x) { return QJsonArray{x.wertungsrichterId, x.startnummer, x.summe}; });
    setzeListe(o, "erfassteZettel", r.erfassteZettel);
    setzeListe(o, "digitalAbgegeben", r.digitalAbgegeben); // additiv 2026-12-30
    setzeWahr(o, "zettelstandBekannt", r.zettelstandBekannt);
}

// Was zu einzelnen Startern vermerkt ist: Ausfälle, Nachrücker, Verwarnungen, Aufstellungen.
void startervermerkeInsJson(QJsonObject &o, const Runde &r)
{
    const auto vermerk = [](const auto &x) {
        return QJsonObject{{"startnummer", x.startnummer}, {"art", x.disqualifikation ? "Disqualifikation" : "Verwarnung"}};
    };
    if (!r.ausfaelle.empty())
        o["ausfaelle"] = ausfaelleJson(r.ausfaelle);
    setzeListe(o, "nachgerueckt", r.nachgerueckt, [](const auto &x) { return QJsonObject{{"startnummer", x.startnummer}, {"fuer", x.fuer}}; });
    setzeListe(o, "lifts", r.lifts, [](const auto &x) {
        return QJsonObject{{"startnummer", x.startnummer}, {"tanz", q(x.tanz)}, {"wertungsrichter", x.wertungsrichterId}};
    });
    setzeListe(o, "schrittvermerke", r.schrittvermerke, vermerk); // F I 10.2 (additiv)
    setzeListe(o, "verwarnungen", r.verwarnungen, // TAF H.9 (additiv 2026-12-29)
               [](const auto &x) { return QJsonObject{{"startnummer", x.startnummer}, {"grund", q(x.grund)}}; });
    setzeListe(o, "trickvermerke", r.trickvermerke, vermerk); // G I 8.3.1 (additiv 2026-12-27)
    setzeListe(o, "aufstellungen", r.aufstellungen, // Formation, Gruppe (additiv 2026-12-26)
               [](const auto &x) { return QJsonObject{{"starter", x.starterId}, {"aktive", json(x.aktive)}}; });
    setzeListe(o, "digitaleAufstellungen", r.digitaleAufstellungen); // additiv 2026-12-28
}

QJsonArray json(const AjsEintrag &w)
{
    QJsonArray e{w.tanz, w.startnummer, w.wertungsrichterId, w.wert1};
    // Offene Werte vor einem gesetzten bleiben als -1 stehen (Solotanz: erst der zweite Wert).
    int spalten = kAjsWerteHoechstens;
    while (spalten > 1 && ajsWert(&w, spalten - 1) < 0)
        --spalten;
    for (int s = 1; s < spalten; ++s)
        e.append(ajsWert(&w, s));
    return e;
}

QJsonObject json(const AjsRunde &a)
{
    QJsonObject o{{"regeln", a.regelnUnlesbar.empty() ? ajsRegelnJson(a.regeln)
                                                      : QJsonDocument::fromJson(QByteArray::fromStdString(a.regelnUnlesbar)).object()},
                  {"regelwerk", q(a.regelwerk)},
                  {"toleranz", a.toleranz},
                  {"gruppen", jsonListe(a.gruppen, [](const auto &g) { return json(g); })},
                  {"tanzarten", jsonListe(a.tanzarten, [](AjsTanzart x) { return x == AjsTanzart::Solo ? "solo" : "gruppe"; })},
                  {"ausgefallen", json(a.ausgefallen)},
                  {"wertungen", jsonListe(a.wertungen, [](const AjsEintrag &w) { return json(w); })},
                  {"abzuege", jsonListe(a.abzuege, [](const auto &x) {
                       return QJsonObject{{"tanz", x.tanz}, {"startnummer", x.startnummer}, {"tausendstel", x.tausendstel}, {"grund", q(x.grund)}};
                   })}};
    if (a.kriterien > 0) // nur AJS mit Skating
        o["kriterien"] = a.kriterien;
    return o;
}

// Wer in der Runde tanzt und wie es danach weitergeht.
void feldUndSchnittInsJson(QJsonObject &o, const Runde &r)
{
    if (r.zielzahl != 0)
        o["zielzahl"] = r.zielzahl;
    setzeListe(o, "kreuzeAusRunden", r.kreuzeAusRunden);
    setzeListe(o, "feldBehalten", r.feldBehalten);
    if (r.schnitt > 0)
        o["schnitt"] = r.schnitt;
    if (r.schnittVorschlag > 0)
        o["schnittVorschlag"] = r.schnittVorschlag;
    setzeText(o, "schnittBegruendung", r.schnittBegruendung);
    if (r.feldAus.runde >= 0)
        o["feldAus"] = QJsonObject{{"runde", r.feldAus.runde}, {"liste", kFeldliste[static_cast<int>(r.feldAus.liste)]}};
    setzeListe(o, "direktWeiter", r.direktWeiter); // Hoffnungsrunde (Format 4)
    setzeWahr(o, "siegerWeiter", r.siegerWeiter);  // Kleines Finale
}

// Phase und Schnappschuss (Format 3, Regel-Engine Schritt 6): nur, was
// gesetzt ist; fehlt = wie bisher aus Rundenart und Lage abgeleitet.
void phaseInsJson(QJsonObject &o, const Runde &r)
{
    setzeText(o, "phase", r.phase);
    if (r.phasentyp)
        o["phasentyp"] = kPhasentyp[static_cast<int>(*r.phasentyp)];
    if (!r.plaetze.leer()) {
        QJsonObject p;
        if (r.plaetze.ab > 0)
            p["ab"] = r.plaetze.ab;
        setzeText(p, "anschliessendAn", r.plaetze.anschliessendAn);
        o["plaetze"] = p;
    }
    if (!r.schnappschuss.leer())
        o["schnappschuss"] = json(r.schnappschuss);
}

// Vortragswettbewerbe und TAF (Formation, additiv 2026-12-24): nur, was gesetzt ist.
void vortragInsJson(QJsonObject &o, const Runde &r)
{
    setzeText(o, "bezeichnung", r.bezeichnung);
    setzeText(o, "auswertung", r.auswertung);
    setzeWahr(o, "einzelvortrag", r.einzelvortrag);
    setzeWahr(o, "folgeNachNummer", r.folgeNachNummer);
    setzeWahr(o, "begegnungen", r.begegnungen);
    setzeListe(o, "partner", r.partner, [](const auto &tanz) { // je Tanz [Startnummer, Partner, Gruppe, gewertet]
        return jsonListe(tanz, [](const Partnerzuteilung &p) { return QJsonArray{p.startnummer, p.partner, p.gruppe, p.gewertet ? 1 : 0}; });
    });
    setzeListe(o, "gebiete", r.gebiete);
    setzeListe(o, "solotaenze", r.solotaenze);
    setzeWahr(o, "duell", r.duell);
    setzeListe(o, "wrGruppen", r.wrGruppen);
    setzeText(o, "gleichstandGruppe", r.gleichstandGruppe);
}

QJsonObject json(const Runde &r)
{
    QJsonObject o{{"art", kRundenart[static_cast<int>(r.art)]},
                  {"startnummern", json(r.startnummern)},
                  {"wertungen", json3(r.wertungen)},
                  {"zuQualifizieren", r.zuQualifizieren},
                  {"eingabe", kEingabe[static_cast<int>(r.eingabe)]}};
    setzeListe(o, "taenze", r.taenze);
    setzeText(o, "tanzwahlVon", r.tanzwahlVon);
    setzeListe(o, "wertungsrichter", r.wertungsrichterIds);
    // Auslosung (additiv, ältere Dateien haben keine): je Tanz die Gruppen.
    if (r.auslosung.herkunft != Losherkunft::Keine)
        o["auslosung"] = QJsonObject{{"herkunft", kLosherkunft[static_cast<int>(r.auslosung.herkunft)]},
                                     {"gruppen", json3(r.auslosung.gruppen)},
                                     {"jeTanz", r.auslosung.jeTanz},
                                     {"startwert", r.auslosung.startwert},
                                     {"zeitpunkt", q(r.auslosung.zeitpunkt)}};
    erfassungInsJson(o, r);
    startervermerkeInsJson(o, r);
    feldUndSchnittInsJson(o, r);
    // Absolute Wertung (additiv 2026-12-20): Verfahren, Kopie der AJS-Regeln
    // der Runde, Festlegung und Einzelwertungen (Hundertstel).
    if (r.verfahren == Wertungsverfahren::Ajs) {
        o["verfahren"] = QStringLiteral("ajs");
        o["ajs"] = json(r.ajs);
    }
    phaseInsJson(o, r);
    vortragInsJson(o, r);
    setzeText(o, "beendet", r.beendet);
    setzeListe(o, "istzeiten", r.istzeiten, [](const Istzeit &i) { return json(i); }); // Zeitplan (additiv 2026-12-24)
    return o;
}

// Je Tanz und Starter (oder Gruppe) eine Zahlenliste; Gegenstück zu json3.
std::vector<std::vector<std::vector<int>>> zahlen3(const QJsonValue &v)
{
    std::vector<std::vector<std::vector<int>>> w;
    for (const auto &tanz : v.toArray()) {
        std::vector<std::vector<int>> zeilen;
        for (const auto &zeile : tanz.toArray())
            zeilen.push_back(zahlen(zeile));
        w.push_back(std::move(zeilen));
    }
    return w;
}

std::vector<Wrgruppe> wrGruppen(const QJsonValue &v)
{
    std::vector<Wrgruppe> l;
    for (const auto &e : v.toArray()) {
        const auto j = e.toObject();
        l.push_back({s(j["name"]), texte(j["gebiete"]), zahlen(j["wertungsrichter"])});
    }
    return l;
}

Rundenauslosung auslosung(const QJsonObject &a)
{
    Rundenauslosung x;
    x.herkunft = static_cast<Losherkunft>(index(kLosherkunft, a["herkunft"].toString(), 0));
    x.gruppen = zahlen3(a["gruppen"]);
    x.jeTanz = a["jeTanz"].toBool(true);
    x.startwert = a["startwert"].toInt();
    x.zeitpunkt = s(a["zeitpunkt"]);
    if (x.gruppen.empty())
        x.herkunft = Losherkunft::Keine;
    return x;
}

void erfassungAusJson(const QJsonObject &o, Runde &r)
{
    r.eingabeart = static_cast<Eingabeart>(index(kEingabeart, o["eingabeart"].toString(), 0));
    r.kreuzsummen = zahlen(o["kreuzsummen"]);
    r.maske = static_cast<Eingabemaske>(index(kEingabemaske, o["eingabemaske"].toString(), 0));
    for (const auto &e : o["erfassteTanzzettel"].toArray())
        r.erfassteTanzzettel.push_back({e.toObject()["wertungsrichter"].toInt(), s(e.toObject()["tanz"])});
    for (const auto &e : o["zettelsummen"].toArray())
        r.zettelsummen.push_back({e.toArray().at(0).toInt(), e.toArray().at(1).toInt(), e.toArray().at(2).toInt(-1)});
    r.erfassteZettel = zahlen(o["erfassteZettel"]);
    r.digitalAbgegeben = zahlen(o["digitalAbgegeben"]);
    r.zettelstandBekannt = o["zettelstandBekannt"].toBool();
}

void startervermerkeAusJson(const QJsonObject &o, Runde &r)
{
    r.ausfaelle = ausfaelleAus(o["ausfaelle"]);
    for (const auto &e : o["nachgerueckt"].toArray())
        r.nachgerueckt.push_back({e.toObject()["startnummer"].toInt(), e.toObject()["fuer"].toInt()});
    for (const auto &e : o["lifts"].toArray()) {
        const auto j = e.toObject();
        r.lifts.push_back({j["startnummer"].toInt(), s(j["tanz"]), j["wertungsrichter"].toInt()});
    }
    for (const auto &e : o["schrittvermerke"].toArray())
        r.schrittvermerke.push_back({e.toObject()["startnummer"].toInt(), e.toObject()["art"].toString() == "Disqualifikation"});
    for (const auto &e : o["verwarnungen"].toArray())
        r.verwarnungen.push_back({e.toObject()["startnummer"].toInt(), s(e.toObject()["grund"])});
    for (const auto &e : o["trickvermerke"].toArray())
        r.trickvermerke.push_back({e.toObject()["startnummer"].toInt(), e.toObject()["art"].toString() == "Disqualifikation"});
    for (const auto &e : o["aufstellungen"].toArray())
        r.aufstellungen.push_back({e.toObject()["starter"].toInt(), texte(e.toObject()["aktive"])});
    r.digitaleAufstellungen = digitaleAufstellungen(o["digitaleAufstellungen"]);
}

AjsRunde ajsRunde(const QJsonObject &a)
{
    AjsRunde x;
    const QJsonObject regeln = a["regeln"].toObject();
    QStringList f;
    if (!leseAjsRegeln(regeln, x.regeln, &f, QStringLiteral("runde.ajs.regeln"))) {
        // werteAjs meldet „nicht umgesetzt“ bzw. „keine AJS-Regeldaten“, statt anders zu rechnen;
        // der Block bleibt unverändert erhalten und wird so wieder geschrieben.
        x.regeln.vorhanden = false;
        x.regeln.fassung = s(regeln["fassung"]);
        x.regeln.verfahren = s(regeln["verfahren"]);
        x.regelnUnlesbar = QJsonDocument(regeln).toJson(QJsonDocument::Compact).toStdString();
    }
    x.regelwerk = s(a["regelwerk"]);
    x.toleranz = a["toleranz"].toInt();
    x.kriterien = a["kriterien"].toInt();
    for (const auto &g : a["gruppen"].toArray())
        x.gruppen.push_back(zahlen(g));
    for (const auto &t : a["tanzarten"].toArray())
        x.tanzarten.push_back(t.toString() == QLatin1String("solo") ? AjsTanzart::Solo : AjsTanzart::Gruppe);
    x.ausgefallen = zahlen(a["ausgefallen"]);
    for (const auto &w : a["wertungen"].toArray()) {
        const auto e = w.toArray();
        x.wertungen.push_back({e.at(0).toInt(), e.at(1).toInt(), e.at(2).toInt(), e.at(3).toInt(-1),
                               e.at(4).toInt(-1), e.at(5).toInt(-1), e.at(6).toInt(-1), e.at(7).toInt(-1)});
    }
    for (const auto &w : a["abzuege"].toArray()) {
        const auto j = w.toObject();
        x.abzuege.push_back({j["tanz"].toInt(), j["startnummer"].toInt(), j["tausendstel"].toInt(), s(j["grund"])});
    }
    return x;
}

// Format 3 (geprüft in pruefeRundenfelder, bevor gelesen wird).
void phaseAusJson(const QJsonObject &o, Runde &r)
{
    r.phase = s(o["phase"]);
    if (o.contains("phasentyp"))
        r.phasentyp = static_cast<Phasentyp>(index(kPhasentyp, o["phasentyp"].toString(), 1));
    if (o.contains("plaetze")) {
        const auto p = o["plaetze"].toObject();
        r.plaetze.ab = p["ab"].toInt();
        r.plaetze.anschliessendAn = s(p["anschliessendAn"]);
    }
    if (o.contains("feldAus")) {
        const auto f = o["feldAus"].toObject();
        r.feldAus.runde = f["runde"].toInt(-1);
        r.feldAus.liste = static_cast<Feldliste>(index(kFeldliste, f["liste"].toString(), 0));
    }
    r.direktWeiter = zahlen(o["direktWeiter"]);
    r.siegerWeiter = o["siegerWeiter"].toBool();
    if (o.contains("schnappschuss"))
        r.schnappschuss = schnappschuss(o["schnappschuss"].toObject());
}

void vortragAusJson(const QJsonObject &o, Runde &r)
{
    r.bezeichnung = s(o["bezeichnung"]);
    r.auswertung = s(o["auswertung"]);
    r.einzelvortrag = o["einzelvortrag"].toBool();
    r.folgeNachNummer = o["folgeNachNummer"].toBool();
    r.begegnungen = o["begegnungen"].toBool();
    for (const QJsonValue &tanz : o["partner"].toArray()) {
        std::vector<Partnerzuteilung> l;
        for (const QJsonValue &x : tanz.toArray()) {
            const QJsonArray p = x.toArray();
            l.push_back({p.at(0).toInt(), p.at(1).toInt(), p.at(2).toInt(), p.at(3).toInt() != 0});
        }
        r.partner.push_back(std::move(l));
    }
    r.gebiete = texte(o["gebiete"]);
    r.solotaenze = texte(o["solotaenze"]);
    r.duell = o["duell"].toBool();
    r.wrGruppen = wrGruppen(o["wrGruppen"]);
    r.gleichstandGruppe = s(o["gleichstandGruppe"]);
}

Runde runde(const QJsonValue &v, int format)
{
    const auto o = v.toObject();
    Runde r;
    r.art = static_cast<Rundenart>(index(kRundenart, o["art"].toString(), 2));
    r.startnummern = zahlen(o["startnummern"]);
    r.wertungen = zahlen3(o["wertungen"]);
    r.zuQualifizieren = o["zuQualifizieren"].toInt();
    if (format >= 2) {
        r.taenze = texte(o["taenze"]);
        r.tanzwahlVon = s(o["tanzwahlVon"]);
        r.wertungsrichterIds = zahlen(o["wertungsrichter"]);
        r.eingabe = static_cast<Eingabeweg>(index(kEingabe, o["eingabe"].toString(), 0));
    }
    if (o.contains("auslosung"))
        r.auslosung = auslosung(o["auslosung"].toObject());
    erfassungAusJson(o, r);
    startervermerkeAusJson(o, r);
    r.zielzahl = o["zielzahl"].toInt();
    r.kreuzeAusRunden = zahlen(o["kreuzeAusRunden"]);
    r.feldBehalten = zahlen(o["feldBehalten"]);
    r.schnitt = o["schnitt"].toInt();
    r.schnittBegruendung = s(o["schnittBegruendung"]);
    r.schnittVorschlag = o["schnittVorschlag"].toInt();
    r.beendet = s(o["beendet"]);
    if (o["verfahren"].toString() == QLatin1String("ajs")) {
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs = ajsRunde(o["ajs"].toObject());
    }
    phaseAusJson(o, r);
    vortragAusJson(o, r);
    for (const auto &e : o["istzeiten"].toArray()) // fehlt in alten Dateien: keine
        r.istzeiten.push_back(istzeit(e));
    return r;
}

// Ein Wert, wie er in der Fehlermeldung steht.
QString wertText(const QJsonValue &w)
{
    return w.isString() ? w.toString() : QString::fromUtf8(QJsonDocument(QJsonArray{w}).toJson(QJsonDocument::Compact));
}

template <std::size_t N>
bool bekannterName(const char *const (&namen)[N], const QJsonValue &w)
{
    return w.isString() && std::any_of(std::begin(namen), std::end(namen), [&](const char *n) { return w.toString() == QLatin1String(n); });
}

bool ganzeZahl(const QJsonValue &w)
{
    return w.isDouble() && w.toDouble() == w.toInt();
}

// Ab Format 3 (Review-Fund 5): fehlende oder unbekannte Rundenart und
// unbekannte Ausfallart ablehnen statt still als Endrunde bzw. „nicht
// angetreten“ zu lesen. Format 1/2 bleiben beim bisherigen Ersatz.
QString pruefePflichtnamen(const QJsonObject &ro)
{
    if (!bekannterName(kRundenart, ro["art"]))
        return ro.contains(QLatin1String("art")) ? QSATZ(".art: unbekannte Rundenart „%1“").arg(wertText(ro["art"]))
                                                 : QSATZ(".art: fehlt (Pflichtfeld ab Format 3)");
    const QJsonArray ausfaelle = ro["ausfaelle"].toArray();
    for (int k = 0; k < ausfaelle.size(); ++k) {
        const QJsonValue a = ausfaelle[k].toObject()["art"];
        if (!bekannterName(kAusfallart, a))
            return a.isUndefined() ? QSATZ(".ausfaelle[%1].art: fehlt (Pflichtfeld ab Format 3)").arg(k)
                                   : QSATZ(".ausfaelle[%1].art: unbekannte Ausfallart „%2“").arg(k).arg(wertText(a));
    }
    return {};
}

QString pruefePlaetze(const QJsonValue &plaetze)
{
    const QJsonObject p = plaetze.toObject();
    const QJsonValue ab = p["ab"], an = p["anschliessendAn"];
    if (!plaetze.isObject() || (ab.isUndefined() && an.isUndefined()))
        return QSATZ(".plaetze: weder „ab“ noch „anschliessendAn“");
    if (!ab.isUndefined() && (!ganzeZahl(ab) || ab.toInt() < 1))
        return QSATZ(".plaetze.ab: keine Platzzahl ab 1 (%1)").arg(wertText(ab));
    if (!an.isUndefined() && (!an.isString() || an.toString().isEmpty()))
        return QSATZ(".plaetze.anschliessendAn: keine Phasenkennung (%1)").arg(wertText(an));
    return {};
}

QString pruefePhase(const QJsonObject &ro)
{
    if (ro.contains(QLatin1String("phase")) && (!ro["phase"].isString() || ro["phase"].toString().isEmpty()))
        return QSATZ(".phase: keine Phasenkennung (%1)").arg(wertText(ro["phase"]));
    if (ro.contains(QLatin1String("phasentyp")) && !bekannterName(kPhasentyp, ro["phasentyp"]))
        return QSATZ(".phasentyp: unbekannter Phasentyp „%1“").arg(wertText(ro["phasentyp"]));
    return ro.contains(QLatin1String("plaetze")) ? pruefePlaetze(ro["plaetze"]) : QString();
}

QString pruefeFeldAus(const QJsonObject &ro, int ri)
{
    if (!ro.contains(QLatin1String("feldAus")))
        return {};
    const QJsonObject f = ro["feldAus"].toObject();
    const QJsonValue rn = f["runde"];
    if (!ganzeZahl(rn) || rn.toInt() < 0 || rn.toInt() >= ri)
        return QSATZ(".feldAus.runde: keine frühere Runde (%1)").arg(wertText(rn));
    if (!bekannterName(kFeldliste, f["liste"]))
        return QSATZ(".feldAus.liste: unbekannte Liste „%1“").arg(wertText(f["liste"]));
    return {};
}

QString pruefeDirektWeiter(const QJsonObject &ro, int ri)
{
    if (!ro.contains(QLatin1String("direktWeiter")))
        return {};
    // Wer an der Hoffnungsrunde vorbeigeht, tanzt sie nicht; beides zugleich ergäbe doppelte Plätze.
    const QJsonArray direkt = ro["direktWeiter"].toArray(), feld = ro["startnummern"].toArray();
    if (ri < 1 || direkt.isEmpty() || ro["art"].toString() == QLatin1String("endrunde"))
        return QSATZ(".direktWeiter: nur an einer Hoffnungsrunde, mit mindestens einer Startnummer");
    QSet<int> gesehen;
    for (const QJsonValue &nr : direkt) {
        if (!ganzeZahl(nr) || nr.toInt() < 1 || gesehen.contains(nr.toInt()))
            return QSATZ(".direktWeiter: keine oder doppelte Startnummer (%1)").arg(wertText(nr));
        if (feld.contains(nr))
            return QSATZ(".direktWeiter: Startnummer %1 tanzt die Hoffnungsrunde selbst").arg(wertText(nr));
        gesehen.insert(nr.toInt());
    }
    return {};
}

QString pruefeKreuzeAusRunden(const QJsonObject &ro, int ri)
{
    const QJsonValue l = ro["kreuzeAusRunden"];
    if (l.isUndefined())
        return {};
    // Sonst zählte eine Runde doppelt oder eine, die es nicht gibt.
    QSet<int> gesehen;
    if (!l.isArray() || l.toArray().isEmpty())
        return QSATZ(".kreuzeAusRunden: keine frühere Runde (%1)").arg(wertText(l));
    for (const QJsonValue &n : l.toArray()) {
        if (!ganzeZahl(n) || n.toInt() < 0 || n.toInt() >= ri || gesehen.contains(n.toInt()))
            return QSATZ(".kreuzeAusRunden: keine frühere Runde (%1)").arg(wertText(n));
        gesehen.insert(n.toInt());
    }
    return {};
}

// Herkunft des Feldes und Übergang in die nächste Runde.
QString pruefeUebergang(const QJsonObject &ro, int ri)
{
    if (const QString f = pruefeFeldAus(ro, ri); !f.isEmpty())
        return f;
    if (ro.contains(QLatin1String("siegerWeiter")) && (ri < 1 || ro["art"].toString() != QLatin1String("endrunde")))
        return QSATZ(".siegerWeiter: nur am Kleinen Finale");
    if (const QString f = pruefeDirektWeiter(ro, ri); !f.isEmpty())
        return f;
    if (const QJsonValue z = ro["zielzahl"]; !z.isUndefined() && (!ganzeZahl(z) || z.toInt() < -1 || z.toInt() == 0))
        return QSATZ(".zielzahl: weder -1 noch eine Zahl ab 1 (%1)").arg(wertText(z));
    return pruefeKreuzeAusRunden(ro, ri);
}

QString pruefeBaustein(const QJsonObject &b)
{
    if (!bekannterName(kFacette, b["facette"]))
        return QSATZ(".facette: unbekannte Facette „%1“").arg(wertText(b["facette"]));
    const std::string kennung = b["baustein"].toString().toStdString();
    const Bausteinbeschreibung *x = findeBaustein(kennung);
    if (!x)
        return QSATZ(".baustein: unbekannter Baustein „%1“").arg(wertText(b["baustein"]));
    if (!x->umgesetzt)
        return QSATZ(".baustein: Baustein „%1“ ist in diesem Programmstand nicht umgesetzt").arg(wertText(b["baustein"]));
    if (QLatin1String(kFacette[static_cast<int>(x->facette)]) != b["facette"].toString())
        return QSATZ(".facette: Baustein „%1“ rechnet für die Facette %2, nicht „%3“")
            .arg(wertText(b["baustein"]), QLatin1String(kFacette[static_cast<int>(x->facette)]), b["facette"].toString());
    if (b.contains(QLatin1String("parameter")) && !b["parameter"].isObject())
        return QSATZ(".parameter: kein Objekt");
    return {};
}

QString pruefeSchnappschuss(const QJsonObject &ro)
{
    if (!ro.contains(QLatin1String("schnappschuss")))
        return {};
    if (!ro["schnappschuss"].isObject())
        return QSATZ(".schnappschuss: kein Objekt");
    const QJsonArray bausteine = ro["schnappschuss"].toObject()["bausteine"].toArray();
    for (int k = 0; k < bausteine.size(); ++k)
        if (const QString f = pruefeBaustein(bausteine[k].toObject()); !f.isEmpty())
            return QStringLiteral(".schnappschuss.bausteine[%1]").arg(k) + f;
    return {};
}

// Strenge Prüfung der Format-3-Felder einer Runde (Regel-Engine-Entwurf 4.5,
// Schritt 6): ein unbekannter Phasentyp, eine unbekannte Liste in feldAus oder
// ein Baustein im Schnappschuss, den dieser Programmstand nicht umgesetzt hat,
// würde sonst still anders gelesen. Leer = in Ordnung; sonst Feldpfad und Grund.
// `ri`: Index der Runde (feldAus muss auf eine frühere zeigen).
QString pruefeRundenfelder(const QJsonObject &ro, int ri, int format)
{
    if (const QString f = format >= 3 ? pruefePflichtnamen(ro) : QString(); !f.isEmpty())
        return f;
    if (const QString f = pruefePhase(ro); !f.isEmpty())
        return f;
    if (const QString f = pruefeUebergang(ro, ri); !f.isEmpty())
        return f;
    return pruefeSchnappschuss(ro);
}

// Gemeinsame Stammfelder eines Turniers (v1 und v2).
void stammfelder(const QJsonObject &o, Turnier &t, int format)
{
    t.id = o["id"].toInt();
    t.titel = s(o["titel"]);
    t.wettbewerbsart = jmcStattJmd(s(o["wettbewerbsart"]));
    t.turnierform = s(o["turnierform"]);
    t.startgruppe = s(o["startgruppe"]);
    t.startklasse = s(o["startklasse"]);
    t.turnierart = jmcStattJmd(s(o["turnierart"]));
    t.taenze = texte(o["taenze"]);
    for (const auto &e : o["runden"].toArray())
        t.runden.push_back(runde(e, format));
}

QJsonObject json(const Turnierablauf &a)
{
    QJsonArray vermerke;
    for (const auto &v : a.vermerke)
        vermerke.append(QJsonObject{{"zeitpunkt", q(v.zeitpunkt)}, {"art", q(v.art)}, {"text", q(v.text)}});
    QJsonObject o{{"zustand", kZustand[static_cast<int>(a.zustand)]},
            {"schritt", kSchritt[static_cast<int>(a.schritt)]},
            {"runde", a.runde},
            {"beginn", q(a.beginn)},
            {"ende", q(a.ende)},
            {"zuschauer", a.zuschauer},
            {"vorkommnisse", q(a.vorkommnisse)},
            {"turnierrang", q(a.turnierrang)},
            {"abweichungGenehmigt", a.abweichungGenehmigt},
            {"genehmigungDurch", q(a.genehmigungDurch)},
            {"papierhaft", a.papierhaft},
            {"unterschrieben", a.unterschrieben},
            {"zettelZurEinsendung", a.zettelZurEinsendung},
            {"berichtErstellt", a.berichtErstellt},
            {"esvErstellt", a.esvErstellt},
            {"esvStichrunden", a.esvStichrunden},
            {"ergebnislisteErstellt", a.ergebnislisteErstellt},
            {"bestaetigtePunkte", json(a.bestaetigtePunkte)},
            {"vermerke", vermerke}};
    if (a.esvAngenommen) // additiv 2027-01-01
        o["esvAngenommen"] = true;
    if (!a.wdsfHochgeladen.empty()) // additiv 2027-01-01
        o["wdsfHochgeladen"] = q(a.wdsfHochgeladen);
    if (a.genehmigteZahl > 0) // additiv 2026-12-29
        o["genehmigteZahl"] = a.genehmigteZahl;
    if (!a.platzGeteilt.empty()) // Entscheidung bei Gleichstand (additiv 2026-12-25)
        o["platzGeteilt"] = json(a.platzGeteilt);
    if (!a.gerichtswechsel.empty()) { // Rücknahme von Ausfall und Ersatz (additiv 2026-12-25)
        auto listen = [](const std::vector<std::vector<int>> &l) {
            QJsonArray x;
            for (const auto &g : l)
                x.append(json(g));
            return x;
        };
        QJsonArray wechsel;
        for (const Gerichtswechsel &w : a.gerichtswechsel) {
            QJsonArray gruppen;
            for (const auto &g : w.gruppen)
                gruppen.append(QJsonObject{{"runde", g.runde}, {"ajs", listen(g.ajs)}, {"wr", listen(g.wr)}});
            QJsonObject x{{"alt", w.altId},
                          {"neu", w.neuId},
                          {"abRunde", w.abRunde},
                          {"vorher", json(w.vorher)},
                          {"nachher", json(w.nachher)},
                          {"gruppen", gruppen}};
            if (!w.entschiedenVon.empty())
                x["entschiedenVon"] = q(w.entschiedenVon);
            if (const auto &g = w.gestrichen; g.runde >= 0) {
                QJsonArray lt;
                for (const auto &tanz : g.liftTanz)
                    lt.append(q(tanz));
                x["gestrichen"] = QJsonObject{{"runde", g.runde}, {"wertungsrichter", json(g.wertungsrichterIds)}, {"startnummern", json(g.startnummern)},
                                              {"werte", listen(g.werte)}, {"liftTanz", lt}, {"liftPaar", json(g.liftPaar)},
                                              {"kreuzsummen", json(g.kreuzsummen)}, {"wrGruppen", json(g.wrGruppen)},
                                              {"erfasst", g.erfasst}, {"ajs", g.ajs}};
            }
            wechsel.append(x);
        }
        o["gerichtswechsel"] = wechsel;
    }
    if (!a.ajsAusgefallen.empty())
        o["ajsAusgefallen"] = json(a.ajsAusgefallen);
    return o;
}
Turnierablauf ablauf(const QJsonValue &v)
{
    const auto o = v.toObject();
    Turnierablauf a;
    if (o.isEmpty())
        return a;
    a.zustand = static_cast<Ablaufzustand>(index(kZustand, o["zustand"].toString(), 0));
    a.schritt = static_cast<Ablaufschritt>(index(kSchritt, o["schritt"].toString(), 0));
    a.runde = std::clamp(o["runde"].toInt(-1), -1, 999); // beschädigte Datei: Rechnen mit dem Index darf nicht überlaufen
    a.beginn = s(o["beginn"]);
    a.ende = s(o["ende"]);
    a.zuschauer = o["zuschauer"].toInt();
    a.vorkommnisse = s(o["vorkommnisse"]);
    a.turnierrang = s(o["turnierrang"]);
    a.abweichungGenehmigt = o["abweichungGenehmigt"].toBool();
    a.genehmigungDurch = o["genehmigungDurch"].toString().toStdString();
    a.genehmigteZahl = o["genehmigteZahl"].toInt();
    a.papierhaft = o["papierhaft"].toBool(); // fehlt in älteren Dateien: nicht papierhaft
    a.unterschrieben = o["unterschrieben"].toBool();
    a.zettelZurEinsendung = o["zettelZurEinsendung"].toBool();
    a.berichtErstellt = o["berichtErstellt"].toBool();
    a.esvStichrunden = o["esvStichrunden"].toInt(-1);
    a.esvErstellt = o["esvErstellt"].toBool(); // fehlt in älteren Dateien: noch nicht erstellt
    a.esvAngenommen = o["esvAngenommen"].toBool();
    a.wdsfHochgeladen = s(o["wdsfHochgeladen"]);
    a.ergebnislisteErstellt = o["ergebnislisteErstellt"].toBool();
    a.bestaetigtePunkte = texte(o["bestaetigtePunkte"]);
    for (const auto &e : o["vermerke"].toArray()) {
        const auto j = e.toObject();
        a.vermerke.push_back({s(j["zeitpunkt"]), s(j["art"]), s(j["text"])});
    }
    a.platzGeteilt = zahlen(o["platzGeteilt"]);
    a.ajsAusgefallen = zahlen(o["ajsAusgefallen"]);
    for (const auto &e : o["gerichtswechsel"].toArray()) {
        const auto j = e.toObject();
        auto listen = [](const QJsonValue &l) {
            std::vector<std::vector<int>> x;
            for (const auto &g : l.toArray())
                x.push_back(zahlen(g));
            return x;
        };
        Gerichtswechsel w{j["alt"].toInt(), j["neu"].toInt(), std::max(0, j["abRunde"].toInt()), zahlen(j["vorher"]), zahlen(j["nachher"]), {}, s(j["entschiedenVon"]), {}};
        if (const auto g = j["gestrichen"].toObject(); !g.isEmpty())
            w.gestrichen = {g["runde"].toInt(-1), zahlen(g["wertungsrichter"]), zahlen(g["startnummern"]), listen(g["werte"]), texte(g["liftTanz"]),
                            zahlen(g["liftPaar"]), zahlen(g["kreuzsummen"]), zahlen(g["wrGruppen"]), g["erfasst"].toBool(), g["ajs"].toBool()};
        for (const auto &g : j["gruppen"].toArray())
            w.gruppen.push_back({g.toObject()["runde"].toInt(), listen(g.toObject()["ajs"]), listen(g.toObject()["wr"])});
        a.gerichtswechsel.push_back(std::move(w));
    }
    return a;
}

bool abgeschlossenMitDisqualifikation(const Turnier &t)
{
    return t.ablauf.zustand == Ablaufzustand::Abgeschlossen && verbandDesTurniers(t) == Verband::DTV && !disqualifizierte(t).empty();
}

// Plätze nach heutiger Zählung (C 19.1); braucht kFormatStichrundenausfall
bool dqPlatzFrei(const Turnier &t) { return !t.dqAufruecken && abgeschlossenMitDisqualifikation(t); }

QJsonObject json(const Turnier &t)
{
    QJsonArray meldungen;
    for (const auto &m : t.meldungen) {
        QJsonObject o{{"starter", m.starterId},
                      {"startnummer", m.startnummer},
                      {"status", kMeldestatus[static_cast<int>(m.status)]},
                      {"anwesenheit", kAnwesenheit[static_cast<int>(m.anwesenheit)]},
                      {"gesetztFuerRunde", m.gesetztFuerRunde}};
        if (!m.meldedatum.empty())
            o["meldedatum"] = q(m.meldedatum);
        if (m.sonderstart != Sonderstart::Keine) // F I 6.6 (additiv)
            o["sonderstart"] = m.sonderstart == Sonderstart::Aufsteiger ? "Aufsteiger" : "Sieger";
        if (!m.eingechecktUm.empty()) // Check-in-Zeitpunkt (additiv 2026-12-20)
            o["eingechecktUm"] = q(m.eingechecktUm);
        if (m.beschluss.erfasst) // Aufstieg durch Beschluss, F I 7.2.4 (additiv 2026-12-20)
            o["aufstiegDurchBeschluss"] = QJsonObject{{"bemerkung", q(m.beschluss.bemerkung)},
                                                      {"erfasstUm", q(m.beschluss.erfasstUm)}};
        if (m.gebuehr.art != Gebuehrart::Vorgabe) { // Startgeld (additiv 2026-12-20)
            QJsonObject g{{"art", kGebuehrart[static_cast<int>(m.gebuehr.art)]}};
            if (m.gebuehr.art == Gebuehrart::Abweichend)
                g["betrag"] = static_cast<qint64>(m.gebuehr.betrag);
            o["startgeld"] = g;
        }
        if (m.ursprungTurnierId != 0) // kombiniertes Turnier, F I 6.1 (additiv 2026-12-21)
            o["ursprung"] = m.ursprungTurnierId;
        if (m.weltranglistenplatz != 0) // WDSF-Weltrangliste (additiv 2026-12-24)
            o["weltranglistenplatz"] = m.weltranglistenplatz;
        if (m.wdsfTeilnehmer != 0) // Kennung bei der WDSF (additiv 2026-12-25)
            o["wdsfTeilnehmer"] = m.wdsfTeilnehmer;
        if (m.ausEsv) // aus der Startliste der ESV (additiv 2026-12-26)
            o["ausEsv"] = true;
        if (m.nachmeldungOffen) // noch zu bestätigen (additiv 2026-12-30)
            o["nachmeldungOffen"] = true;
        if (m.abmeldungAusEsv) // additiv 2027-01-01
            o["abmeldungAusEsv"] = true;
        meldungen.append(o);
    }
    QJsonArray runden;
    for (const auto &r : t.runden)
        runden.append(json(r));
    QJsonObject o{{"id", t.id},
            {"titel", q(t.titel)},
            {"wettbewerbsart", q(t.wettbewerbsart)},
            {"turnierform", q(t.turnierform)},
            {"startgruppe", q(t.startgruppe)},
            {"startklasse", q(t.startklasse)},
            {"turnierart", q(t.turnierart)},
            {"taenze", json(t.taenze)},
            {"datum", q(t.datum)},
            {"uhrzeit", q(t.uhrzeit)},
            {"turnierNummer", q(t.turnierNummer)},
            {"kuerzel", q(t.kuerzel)},
            {"zulassung", q(t.zulassung)},
            {"flaeche", t.flaecheId},
            {"meldungen", meldungen},
            {"wertungsrichter", json(t.wertungsrichterIds)},
            {"losart", static_cast<int>(t.losart)},
            {"rollen", [&] {
                 const std::vector<int> &pr = t.rollen.protokollIds;
                 QJsonObject r{{"turnierleiter", t.rollen.turnierleiterId},
                               {"beisitzer", json(t.rollen.beisitzerIds)},
                               {"protokoll", pr.empty() ? 0 : pr.front()}, // ältere Programme lesen nur diese eine Person
                               {"chairman", t.rollen.chairmanId}};
                 if (pr.size() > 1)
                     r["protokollWeitere"] = json(std::vector<int>(pr.begin() + 1, pr.end()));
                 if (!t.rollen.musikIds.empty())
                     r["musik"] = json(t.rollen.musikIds);
                 return r;
             }()},
            {"runden", runden},
            {"ablauf", json(t.ablauf)},
            {"stichrunden", [&] {
                 QJsonArray a;
                 for (const auto &x : t.stichrunden) {
                     QJsonObject j{{"nachRunde", x.nachRunde},
                                          {"startnummern", json(x.startnummern)},
                                          {"freiePlaetze", x.freiePlaetze},
                                          {"wertungen", json3(x.wertungen)},
                                          {"zweck", x.zweck == Stichrundenzweck::PlatzEins       ? "PlatzEins"
                                                     : x.zweck == Stichrundenzweck::Qualifikation ? "Qualifikation"
                                                     : x.zweck == Stichrundenzweck::Relegation    ? "Relegation"
                                                     : x.zweck == Stichrundenzweck::Schnitt       ? "Schnitt"
                                                                                                  : "Meisterschaft"},
                                          {"platzVon", x.platzVon},
                                          {"platzBis", x.platzBis},
                                          {"taenze", json(x.taenze)},
                                          {"wertungsrichter", json(x.wertungsrichterIds)},
                                          {"erfassteZettel", json(x.erfassteZettel)},
                                          {"angesetzt", QString::fromStdString(x.angesetzt)},
                                          {"angesetztDurch", QString::fromStdString(x.angesetztDurch)}};
                     if (!x.wrGruppen.empty()) {
                         QJsonArray gruppen;
                         for (const Wrgruppe &g : x.wrGruppen)
                             gruppen.append(QJsonObject{{"name", q(g.name)}, {"gebiete", json(g.gebiete)}, {"wertungsrichter", json(g.wertungsrichterIds)}});
                         j["wrGruppen"] = gruppen;
                         j["gleichstandGruppe"] = q(x.gleichstandGruppe);
                     }
                     if (x.siegerDisqualifiziert)
                         j["siegerDisqualifiziert"] = true;
                     if (x.wiederholung > 0)
                         j["wiederholung"] = x.wiederholung;
                     if (!x.ausfaelle.empty())
                         j["ausfaelle"] = ausfaelleJson(x.ausfaelle);
                     a.append(j);
                 }
                 return a;
             }()},
            {"meisterschaftsplaetze", t.meisterschaftsplaetze}};
    if (!t.verband.empty()) // TAF (additiv 2026-12-29); die Datei bekommt dann kFormatTaf
        o["verband"] = q(t.verband);
    if (!t.relegation.empty()) // Relegation bei der DM JMC (additiv 2026-12-29)
        o["relegation"] = json(t.relegation);
    if (t.losartGewaehlt) // additiv 2026-12-29
        o["losartGewaehlt"] = true;
    if (!t.wdsfNummer.empty()) // Nummer des Wettbewerbs bei der WDSF (additiv 2026-12-24)
        o["wdsfNummer"] = q(t.wdsfNummer);
    if (t.wdsfZuordnung.wettbewerb != 0) { // Kennungen bei der WDSF (additiv 2026-12-25)
        QJsonArray offizielle;
        for (const WdsfOffizielleneintrag &e : t.wdsfZuordnung.offizielle) {
            QJsonObject x{{"id", e.id}};
            if (e.wertungsrichterId != 0)
                x["wertungsrichter"] = e.wertungsrichterId;
            if (e.funktionaerId != 0)
                x["funktionaer"] = e.funktionaerId;
            offizielle.append(x);
        }
        o["wdsfZuordnung"] = QJsonObject{{"wettbewerb", t.wdsfZuordnung.wettbewerb}, {"offizielle", offizielle}};
    }
    if (!t.weltranglisteStand.empty()) // WDSF-Weltrangliste (additiv 2026-12-24)
        o["weltranglisteStand"] = q(t.weltranglisteStand);
    if (t.startgeld != 0 || t.nachmeldezuschlag != 0) // Startgeld in Cent (additiv 2026-12-20)
        o["startgeld"] = QJsonObject{{"gebuehr", static_cast<qint64>(t.startgeld)},
                                     {"nachmeldezuschlag", static_cast<qint64>(t.nachmeldezuschlag)}};
    if (t.kombination.gesetzt()) { // kombiniertes Turnier, F I 6.1/6.2 (additiv 2026-12-21)
        QJsonObject k{{"mit", json(t.kombination.mitTurnierIds)}};
        if (!t.kombination.genehmigtVon.empty())
            k["genehmigtVon"] = q(t.kombination.genehmigtVon);
        if (!t.kombination.genehmigtAm.empty())
            k["genehmigtAm"] = q(t.kombination.genehmigtAm);
        o["kombination"] = k;
    }
    if (!t.trickProbe.empty()) // Starter mit Verwarnung aus der Probe, G I 8.3.1 (additiv 2026-12-27)
        o["trickProbe"] = json(t.trickProbe);
    if (!t.videovorlage.empty()) // additiv 2026-12-29
        o["videovorlage"] = q(t.videovorlage);
    if (t.zeitvorgaben != ZeitvorgabenTurnier{}) // Zeitplan (additiv 2026-12-24)
        o["zeitvorgaben"] = json(t.zeitvorgaben);
    if (t.erwartetePaare > 0) // additiv 2026-12-27
        o["erwartetePaare"] = t.erwartetePaare;
    if (t.siegerehrungIst != Istzeit{})
        o["siegerehrungIst"] = json(t.siegerehrungIst);
    if (t.ausEsv) // additiv 2026-12-26
        o["ausEsv"] = true;
    if (t.esvNachmeldung)
        o["esvNachmeldung"] = true;
    if (!t.esvRanglistenId.empty()) // additiv 2026-12-30
        o["esvRanglistenId"] = q(t.esvRanglistenId);
    if (!t.esvWettbewerbsart.empty()) // additiv 2027-01-01
        o["esvWettbewerbsart"] = q(t.esvWettbewerbsart);
    if (dqPlatzFrei(t))
        o["dqPlatzFrei"] = true;
    if (!t.esvGesperrt.empty()) { // additiv 2026-12-28
        QJsonArray l;
        for (const Starter &x : t.esvGesperrt)
            l.append(QJsonObject{{"art", kStarterArt[static_cast<int>(x.art)]}, {"partner", json(x.partner)}, {"partnerin", json(x.partnerin)},
                                 {"teamname", q(x.teamname)}, {"paarId", q(x.paarId)}});
        o["esvGesperrt"] = l;
    }
    if (t.digitaleAufstellung) // additiv 2026-12-28
        o["digitaleAufstellung"] = true;
    if (!t.letzteAufstellungen.empty())
        o["letzteAufstellungen"] = json(t.letzteAufstellungen);
    if (!t.startkarten.empty()) {
        QJsonArray l;
        for (const auto &x : t.startkarten)
            l.append(QJsonObject{{"starter", x.starterId}, {"version", x.version}});
        o["startkarten"] = l;
    }
    if (!t.ersatzleute.empty()) { // additiv 2026-12-28
        QJsonArray l;
        for (const auto &x : t.ersatzleute)
            l.append(QJsonObject{{"starter", x.starterId}, {"aktive", json(x.aktive)}});
        o["ersatzleute"] = l;
    }
    return o;
}
Turnier turnier(const QJsonValue &v)
{
    const auto o = v.toObject();
    Turnier t;
    stammfelder(o, t, 2);
    t.datum = s(o["datum"]);
    t.uhrzeit = s(o["uhrzeit"]);
    t.turnierNummer = s(o["turnierNummer"]);
    t.verband = s(o["verband"]);       // fehlt bei DTV und WDSF
    t.wdsfNummer = s(o["wdsfNummer"]); // fehlt in alten Dateien: leer
    t.weltranglisteStand = s(o["weltranglisteStand"]); // fehlt in alten Dateien: leer
    const QJsonObject zuordnung = o["wdsfZuordnung"].toObject(); // fehlt in alten Dateien: nichts zugeordnet
    t.wdsfZuordnung.wettbewerb = zuordnung["wettbewerb"].toInt();
    for (const auto &e : zuordnung["offizielle"].toArray()) {
        const auto j = e.toObject();
        t.wdsfZuordnung.offizielle.push_back({j["id"].toInt(), j["wertungsrichter"].toInt(), j["funktionaer"].toInt()});
    }
    t.ausEsv = o["ausEsv"].toBool();                 // fehlt in alten Dateien: nein
    t.esvNachmeldung = o["esvNachmeldung"].toBool(); // ebenso
    t.esvRanglistenId = s(o["esvRanglistenId"]);
    t.esvWettbewerbsart = s(o["esvWettbewerbsart"]);
    t.digitaleAufstellung = o["digitaleAufstellung"].toBool();
    t.letzteAufstellungen = digitaleAufstellungen(o["letzteAufstellungen"]);
    for (const auto &e : o["startkarten"].toArray())
        t.startkarten.push_back({e.toObject()["starter"].toInt(), e.toObject()["version"].toInt()});
    for (const auto &e : o["ersatzleute"].toArray())
        t.ersatzleute.push_back({e.toObject()["starter"].toInt(), texte(e.toObject()["aktive"])});
    for (const auto &e : o["esvGesperrt"].toArray()) {
        const auto j = e.toObject();
        Starter x;
        x.art = static_cast<StarterArt>(index(kStarterArt, j["art"].toString(), 0));
        x.partner = person(j["partner"]);
        x.partnerin = person(j["partnerin"]);
        x.teamname = s(j["teamname"]);
        x.paarId = s(j["paarId"]);
        x.ausEsv = true;
        t.esvGesperrt.push_back(std::move(x));
    }
    t.kuerzel = s(o["kuerzel"]);
    t.zulassung = s(o["zulassung"]);
    t.flaecheId = o["flaeche"].toInt();
    for (const auto &e : o["meldungen"].toArray()) {
        const auto j = e.toObject();
        Meldung m;
        m.starterId = j["starter"].toInt();
        m.startnummer = j["startnummer"].toInt();
        m.status = static_cast<Meldestatus>(index(kMeldestatus, j["status"].toString(), 0));
        m.anwesenheit = static_cast<Anwesenheit>(index(kAnwesenheit, j["anwesenheit"].toString(), 0));
        m.gesetztFuerRunde = j["gesetztFuerRunde"].toInt();
        m.meldedatum = s(j["meldedatum"]);
        if (j["sonderstart"].toString() == "Sieger")
            m.sonderstart = Sonderstart::MittanzenderSieger;
        else if (j["sonderstart"].toString() == "Aufsteiger")
            m.sonderstart = Sonderstart::Aufsteiger;
        m.eingechecktUm = s(j["eingechecktUm"]); // fehlt in alten Dateien: leer
        m.weltranglistenplatz = j["weltranglistenplatz"].toInt(); // fehlt: 0
        m.wdsfTeilnehmer = j["wdsfTeilnehmer"].toInt();           // fehlt: 0
        m.ausEsv = j["ausEsv"].toBool();
        m.nachmeldungOffen = j["nachmeldungOffen"].toBool();
        m.abmeldungAusEsv = j["abmeldungAusEsv"].toBool();
        if (const QJsonValue b = j["aufstiegDurchBeschluss"]; b.isObject()) { // fehlt in alten Dateien: keiner
            m.beschluss.erfasst = true;
            m.beschluss.bemerkung = s(b.toObject()["bemerkung"]);
            m.beschluss.erfasstUm = s(b.toObject()["erfasstUm"]);
        }
        if (const auto g = j["startgeld"].toObject(); !g.isEmpty()) { // fehlt: Vorgabe des Turniers
            m.gebuehr.art = static_cast<Gebuehrart>(index(kGebuehrart, g["art"].toString(), 0));
            m.gebuehr.betrag = m.gebuehr.art == Gebuehrart::Abweichend ? std::max<Cent>(0, cent(g["betrag"])) : 0;
        }
        m.ursprungTurnierId = j["ursprung"].toInt(); // fehlt: gehört zu diesem Turnier (geprüft in pruefeKombinationsfelder)
        t.meldungen.push_back(m);
    }
    t.wertungsrichterIds = zahlen(o["wertungsrichter"]);
    t.losart = static_cast<Losart>(std::clamp(o["losart"].toInt(), 0, 2));
    t.losartGewaehlt = o["losartGewaehlt"].toBool() || t.losart != Losart::JeTanz; // ältere Dateien: nur die Abweichung war eine Wahl
    const auto r = o["rollen"].toObject();
    t.rollen.turnierleiterId = r["turnierleiter"].toInt();
    t.rollen.beisitzerIds = zahlen(r["beisitzer"]);
    if (const int erster = r["protokoll"].toInt())
        t.rollen.protokollIds.push_back(erster);
    for (int id : zahlen(r["protokollWeitere"])) // fehlt in alten Dateien
        t.rollen.protokollIds.push_back(id);
    t.rollen.musikIds = zahlen(r["musik"]);
    t.rollen.chairmanId = r["chairman"].toInt();
    t.ablauf = ablauf(o["ablauf"]);
    for (const auto &e : o["stichrunden"].toArray()) {
        const auto j = e.toObject();
        Stichrunde x;
        x.nachRunde = j["nachRunde"].toInt();
        x.startnummern = zahlen(j["startnummern"]);
        x.freiePlaetze = j["freiePlaetze"].toInt();
        for (const auto &tanz : j["wertungen"].toArray()) {
            std::vector<std::vector<int>> st;
            for (const auto &zeile : tanz.toArray())
                st.push_back(zahlen(zeile));
            x.wertungen.push_back(std::move(st));
        }
        const QString zweck = j["zweck"].toString();
        x.zweck = zweck == "PlatzEins"       ? Stichrundenzweck::PlatzEins
                  : zweck == "Qualifikation" ? Stichrundenzweck::Qualifikation
                  : zweck == "Relegation"    ? Stichrundenzweck::Relegation
                  : zweck == "Schnitt"       ? Stichrundenzweck::Schnitt
                                             : Stichrundenzweck::Meisterschaft;
        x.platzVon = j["platzVon"].toInt();
        x.platzBis = j["platzBis"].toInt();
        x.taenze = texte(j["taenze"]);
        x.wertungsrichterIds = zahlen(j["wertungsrichter"]);
        x.erfassteZettel = zahlen(j["erfassteZettel"]);
        x.angesetzt = s(j["angesetzt"]);
        x.angesetztDurch = s(j["angesetztDurch"]);
        x.siegerDisqualifiziert = j["siegerDisqualifiziert"].toBool();
        x.wiederholung = std::max(0, j["wiederholung"].toInt());
        for (const auto &w : j["wrGruppen"].toArray()) { // fehlt in alten Dateien
            const auto g = w.toObject();
            x.wrGruppen.push_back({s(g["name"]), texte(g["gebiete"]), zahlen(g["wertungsrichter"])});
        }
        x.gleichstandGruppe = s(j["gleichstandGruppe"]);
        x.ausfaelle = ausfaelleAus(j["ausfaelle"]); // fehlt vor 2026-12-31
        t.stichrunden.push_back(std::move(x));
    }
    t.meisterschaftsplaetze = o["meisterschaftsplaetze"].toInt();
    t.relegation = zahlen(o["relegation"]);
    t.trickProbe = zahlen(o["trickProbe"]);
    t.videovorlage = o["videovorlage"].toString().toStdString();
    const auto sg = o["startgeld"].toObject(); // fehlt in alten Dateien: kein Startgeld
    t.startgeld = std::max<Cent>(0, cent(sg["gebuehr"]));
    t.nachmeldezuschlag = std::max<Cent>(0, cent(sg["nachmeldezuschlag"]));
    if (const QJsonObject k = o["kombination"].toObject(); !k.isEmpty()) { // fehlt: nicht kombiniert
        t.kombination.mitTurnierIds = zahlen(k["mit"]);
        t.kombination.genehmigtVon = s(k["genehmigtVon"]);
        t.kombination.genehmigtAm = s(k["genehmigtAm"]);
    }
    t.zeitvorgaben = zeitvorgabenTurnier(o["zeitvorgaben"].toObject()); // fehlt: Vorgaben der Veranstaltung
    t.erwartetePaare = std::clamp(o["erwartetePaare"].toInt(), 0, 999);
    t.siegerehrungIst = istzeit(o["siegerehrungIst"]);
    t.dqAufruecken = !o["dqPlatzFrei"].toBool() && abgeschlossenMitDisqualifikation(t); // fehlt: abgeschlossen mit der alten Zählung
    return t;
}

bool andereTurnierId(const QJsonValue &w, int eigene)
{
    return w.isDouble() && w.toDouble() == std::floor(w.toDouble()) && w.toInt() > 0 && w.toInt() != eigene;
}

QString pruefeKombination(const QJsonValue &kv, int eigene)
{
    if (!kv.isObject())
        return QSATZ(".kombination: Objekt erwartet");
    const QJsonObject k = kv.toObject();
    for (auto it = k.begin(); it != k.end(); ++it)
        if (it.key() != QLatin1String("mit") && it.key() != QLatin1String("genehmigtVon") && it.key() != QLatin1String("genehmigtAm"))
            return QSATZ(".kombination.%1: unbekanntes Feld").arg(it.key());
    const QJsonArray mit = k["mit"].toArray();
    if (!k["mit"].isArray() || mit.isEmpty())
        return QSATZ(".kombination.mit: Liste von Turnier-IDs erwartet");
    QSet<int> gesehen;
    for (int i = 0; i < mit.size(); ++i) {
        if (!andereTurnierId(mit[i], eigene))
            return QSATZ(".kombination.mit[%1]: Turnier-ID (> 0, nicht das Turnier selbst) erwartet").arg(i);
        if (gesehen.contains(mit[i].toInt()))
            return QSATZ(".kombination.mit[%1]: Turnier %2 doppelt").arg(i).arg(mit[i].toInt());
        gesehen.insert(mit[i].toInt());
    }
    for (const char *f : {"genehmigtVon", "genehmigtAm"})
        if (k.contains(QLatin1String(f)) && !k[QLatin1String(f)].isString())
            return QSATZ(".kombination.%1: Text erwartet").arg(QLatin1String(f));
    return {};
}

// Strenge Prüfung der Felder kombinierter Turniere (additiv 2026-12-21): nur
// die Form, keine Verweise auf andere Turniere – der Netzabgleich liest ein
// Turnier allein (netzbetrieb turnierAus). Verweise prüft kern/kombiniert.h.
QString pruefeKombinationsfelder(const QJsonObject &to)
{
    const int eigene = to["id"].toInt();
    if (to.contains(QLatin1String("kombination")))
        if (const QString f = pruefeKombination(to["kombination"], eigene); !f.isEmpty())
            return f;
    const QJsonArray meldungen = to["meldungen"].toArray();
    for (int i = 0; i < meldungen.size(); ++i) {
        const QJsonObject m = meldungen[i].toObject();
        if (m.contains(QLatin1String("ursprung")) && !andereTurnierId(m["ursprung"], eigene))
            return QSATZ(".meldungen[%1].ursprung: Turnier-ID (> 0, nicht das Turnier selbst) erwartet").arg(i);
    }
    return {};
}

// --- Version 1: Starter und Wertungsrichter hingen am Turnier ----------------
//
// Überführung: Starter und Wertungsrichter wandern in die zentralen Listen,
// jedes Turnier bekommt Meldungen bzw. eine Zuteilung in der alten Reihenfolge
// (die Spalten der Wertungen bleiben gültig). Gleiche Personen bzw. Paare in
// verschiedenen Turnieren werden zusammengeführt; Einträge ohne Namen und
// zwei Einträge desselben Turniers nie.

bool gleichePerson(const Person &a, const Person &b)
{
    return a.vorname == b.vorname && a.nachname == b.nachname;
}
bool gleicherVerein(const Verein &a, const Verein &b) { return a.name == b.name && a.ltv == b.ltv; }
bool ohneName(const Person &p) { return p.vorname.empty() && p.nachname.empty(); }

void migriereV1(const QJsonObject &o, Veranstaltung &v)
{
    for (const auto &e : o["funktionaere"].toArray()) {
        const auto j = e.toObject();
        Funktionaer f;
        f.id = naechsteId(v.funktionaere);
        f.funktion = s(j["rolle"]);
        f.name = s(j["name"]);
        f.verein = verein(j["club"]);
        v.funktionaere.push_back(std::move(f));
    }

    std::map<int, std::set<size_t>> wrTurniere;      // WR-ID → Turniere, in denen er steht
    std::map<int, std::set<size_t>> starterTurniere; // Starter-ID → Turniere
    bool kennungenEindeutig = true;
    for (const auto &e : o["turniere"].toArray()) {
        const auto jt = e.toObject();
        const size_t ti = v.turniere.size();
        Turnier t;
        stammfelder(jt, t, 1);

        for (const auto &x : jt["wertungsrichter"].toArray()) {
            const auto j = x.toObject();
            Wertungsrichter w;
            w.kennung = s(j["kennung"]);
            w.name = s(j["name"]);
            w.verein = verein(j["club"]);
            int id = 0;
            if (!w.name.empty())
                for (const auto &p : v.wertungsrichter)
                    if (p.name == w.name && gleicherVerein(p.verein, w.verein) && !wrTurniere[p.id].count(ti)) {
                        id = p.id;
                        kennungenEindeutig = kennungenEindeutig && p.kennung == w.kennung;
                        break;
                    }
            if (id == 0) {
                id = w.id = naechsteId(v.wertungsrichter);
                v.wertungsrichter.push_back(w);
            }
            wrTurniere[id].insert(ti);
            t.wertungsrichterIds.push_back(id);
        }

        for (const auto &x : jt["starter"].toArray()) {
            const auto j = x.toObject();
            Starter st;
            st.partner = person(j["partner"]);
            st.partnerin = person(j["partnerin"]);
            st.art = ohneName(st.partnerin) && !ohneName(st.partner) ? StarterArt::Einzel : StarterArt::Paar;
            st.verein = verein(j["club"]);
            st.verein.nation = s(j["staat"]);
            int id = 0;
            if (!ohneName(st.partner) || !ohneName(st.partnerin))
                for (const auto &p : v.starter)
                    if (gleichePerson(p.partner, st.partner) && gleichePerson(p.partnerin, st.partnerin)
                        && gleicherVerein(p.verein, st.verein) && !starterTurniere[p.id].count(ti)) {
                        id = p.id;
                        break;
                    }
            if (id == 0) {
                id = st.id = naechsteId(v.starter);
                v.starter.push_back(st);
            }
            starterTurniere[id].insert(ti);
            Meldung m;
            m.starterId = id;
            m.startnummer = j["startnummer"].toInt();
            const QString status = j["status"].toString();
            if (status == QLatin1String("anwesend"))
                m.anwesenheit = Anwesenheit::Anwesend;
            else if (status == QLatin1String("entschuldigt"))
                m.anwesenheit = Anwesenheit::FehltEntschuldigt;
            else if (status == QLatin1String("fehlt"))
                m.anwesenheit = Anwesenheit::FehltUnentschuldigt;
            t.meldungen.push_back(m);
        }
        v.turniere.push_back(std::move(t));
    }

    // Kennungen der zentralen Liste müssen eindeutig sein.
    std::set<std::string> kennungen;
    for (const auto &w : v.wertungsrichter)
        kennungenEindeutig = kennungenEindeutig && !w.kennung.empty() && kennungen.insert(w.kennung).second;
    if (!kennungenEindeutig)
        vergebeKennungen(v);

    // Modus aus den Daten ableiten, nicht vorgeben.
    v.startnummernModus = StartnummernModus::JeTurnier;
    if (einheitlichMoeglich(v)) {
        v.startnummernModus = StartnummernModus::Einheitlich;
        for (const auto &t : v.turniere)
            for (const auto &m : t.meldungen)
                if (Starter *st = findeStarter(v, m.starterId); st && m.startnummer > 0)
                    st->globaleNummer = m.startnummer;
    }
}

} // namespace

namespace {

// Fassung je Verband: Kennung, Prüfsumme und Inhalt (Reproduzierbarkeit, ADR
// „Regelwerk als Daten“). Seit 2026-12-21 auch bei mitgelieferten Fassungen
// (Regel-Engine-Entwurf 4.2, Entscheidung 3); `<k>Mitgeliefert` kennzeichnet
// sie, fehlt das Feld, war es eine eigene Fassung. Ist die Fassung geladen,
// gelten ihre Werte; sonst die gespeicherten, unverändert (Summe, Inhalt und
// Kennzeichen, wie gelesen).
void fassungInsJson(QJsonObject &o, const Veranstaltung &v, Verband verband)
{
    const Fassungsfelder &feld = fassungsfelder(verband);
    const char *k = feld.schluessel;
    o[QLatin1String(k)] = q(fassungDerVeranstaltung(v, verband));
    std::string summe = v.regelwerk.*feld.pruefsumme;
    std::string inhalt = v.regelwerk.*feld.inhalt;
    bool mitgeliefert = v.regelwerk.*feld.mitgeliefert;
    const Regelwerk &r = regelnDerVeranstaltung(v, verband);
    std::string rechengrundlage;
    // Gespeicherter Stand nicht geladen (Altdatei mit unbekannter Summe, die
    // noch nicht über die Rückfrage beim Öffnen lief; abgelehnte Einbettung;
    // Fassung nicht installiert): nichts still ersetzen, die gespeicherten
    // Angaben bleiben, wie sie sind – auch der abgelehnte Inhalt und sein
    // Kennzeichen (sonst gingen sie beim nächsten Speichern oder im Netz verloren).
    const bool standUnbekannt = !summe.empty() && summe != r.pruefsumme;
    if (!r.fehlt && !standUnbekannt) {
        summe = r.pruefsumme;
        inhalt = r.inhalt;
        // Eingebetteter Stand: gelesenes Kennzeichen zurückschreiben, auch wenn es
        // hier nicht belegt war (Rechner ohne die mitgelieferte Fassung soll es im
        // Mehrplatzbetrieb nicht für alle tilgen); wirksam ist es nur geprüft.
        mitgeliefert = r.herkunft == Regelherkunft::Eingebettet ? r.mitgeliefertStand || mitgeliefert : !r.eigen();
        rechengrundlage = r.pruefsummeRechengrundlage;
    }
    if (!summe.empty())
        o[QStringLiteral("%1Pruefsumme").arg(QLatin1String(k))] = q(summe);
    if (!rechengrundlage.empty()) // zweite Summe, nur zur Anzeige und zum Vergleich (Entscheidung 5)
        o[QStringLiteral("%1PruefsummeRechengrundlage").arg(QLatin1String(k))] = q(rechengrundlage);
    if (!inhalt.empty()) {
        o[QStringLiteral("%1Inhalt").arg(QLatin1String(k))] = QJsonDocument::fromJson(QByteArray::fromStdString(inhalt)).object();
        if (mitgeliefert)
            o[QStringLiteral("%1Mitgeliefert").arg(QLatin1String(k))] = true;
    }
}

QJsonObject regelwerkJson(const Veranstaltung &v)
{
    QJsonObject o;
    for (const Verband verband : verbaendeDerVeranstaltung(v))
        fassungInsJson(o, v, verband);
    return o;
}

// Eingebettete Fassung prüfen und anmelden.
// - Abgelehnt: Objekt (kompakt), Kennzeichen und Prüfsumme bleiben unverändert
//   im Modell und werden so zurückgeschrieben; die Prüfsumme verweist dann auf
//   nichts (Hinweis beim Öffnen).
// - Geladen: maßgeblich ist die aus dem Inhalt berechnete Prüfsumme; weicht
//   die gespeicherte ab, wird sie ersetzt und ein Hinweis gesetzt (sonst fände
//   regelnDerVeranstaltung die Einbettung nicht).
// - Kennzeichen „mitgeliefert“ gilt nur, wenn zu Verband und Kennung eine
//   mitgelieferte Fassung installiert ist; sonst eigen (sichere Richtung:
//   „angepasstes Regelwerk“, ESV-Warnung). Das gelesene Kennzeichen bleibt im
//   Modell und wird zurückgeschrieben (fassungInsJson).
void eingebetteteFassung(const QJsonObject &r, Verband verband, Regelwerksfassung &f)
{
    const Fassungsfelder &feld = fassungsfelder(verband);
    const QString k = QLatin1String(feld.schluessel);
    std::string &summe = f.*feld.pruefsumme;
    std::string &inhalt = f.*feld.inhalt;
    bool &mitgeliefert = f.*feld.mitgeliefert;
    std::string &fehler = f.*feld.einbettungFehler;
    std::string &hinweis = f.*feld.einbettungHinweis;
    mitgeliefert = r[k + QStringLiteral("Mitgeliefert")].toBool(false);
    inhalt.clear();
    fehler.clear();
    hinweis.clear();
    const QJsonValue i = r[k + QStringLiteral("Inhalt")];
    if (!i.isObject())
        return;
    const QByteArray roh = QJsonDocument(i.toObject()).toJson(QJsonDocument::Compact);
    Regelwerk rw;
    QString meldung;
    if (!ladeRegelwerk(roh, rw, &meldung)) {
        fehler = QSATZ("Eingebettetes Regelwerk abgelehnt: %1").arg(meldung).toStdString();
        inhalt = roh.toStdString();
        return;
    }
    QStringList h;
    if (summe != rw.pruefsumme) {
        h << (summe.empty()
                  ? QSATZ("Zum eingebetteten Stand fehlte die Prüfsumme; sie wurde aus dem Inhalt berechnet.")
                  : QSATZ("Die gespeicherte Prüfsumme (%1…) passt nicht zum eingebetteten Stand; maßgeblich ist "
                                   "die aus dem Inhalt berechnete (%2…).")
                        .arg(QString::fromStdString(summe.substr(0, 12)),
                             QString::fromStdString(rw.pruefsumme.substr(0, 12))));
        summe = rw.pruefsumme;
    }
    bool mitgeliefertGilt = mitgeliefert;
    if (mitgeliefertGilt) {
        Verband rv = verband;
        const Regelwerk *m = verbandAusKennung(rw.verband, rv) ? findeRegelwerk(rv, rw.fassung) : nullptr;
        if (!m || m->herkunft != Regelherkunft::Mitgeliefert) {
            mitgeliefertGilt = false;
            h << QSATZ("Der gespeicherte Stand ist als mitgeliefert gekennzeichnet, zu „%1“ ist aber keine "
                                "mitgelieferte Fassung installiert; er gilt als angepasstes Regelwerk.")
                     .arg(QString::fromStdString(rw.anzeigename.empty() ? rw.fassung : rw.anzeigename));
        }
    }
    rw.herkunft = Regelherkunft::Eingebettet;
    rw.mitgeliefertStand = mitgeliefertGilt;
    inhalt = rw.inhalt;
    hinweis = h.join(u' ').toStdString();
    registriereRegelwerk(std::move(rw));
}

} // namespace

QJsonObject zahlungNachJson(const Zahlung &z)
{
    QJsonObject o{{"kennung", q(z.kennung)},
                  {"starter", z.starterId},
                  {"betrag", static_cast<qint64>(z.betrag)},
                  {"art", kZahlart[static_cast<int>(z.art)]},
                  {"zeitpunkt", q(z.zeitpunkt)},
                  {"rechner", q(z.rechner)},
                  {"benutzer", q(z.benutzer)}};
    if (!z.ruecknahmeVon.empty())
        o["ruecknahmeVon"] = q(z.ruecknahmeVon);
    if (!z.vermerk.empty())
        o["vermerk"] = q(z.vermerk);
    return o;
}

bool zahlungAusJson(const QJsonObject &o, Zahlung &z)
{
    z = {};
    z.kennung = s(o["kennung"]);
    z.starterId = o["starter"].toInt();
    z.betrag = cent(o["betrag"]);
    z.art = static_cast<Zahlart>(index(kZahlart, o["art"].toString(), 0));
    z.zeitpunkt = s(o["zeitpunkt"]);
    z.rechner = s(o["rechner"]);
    z.benutzer = s(o["benutzer"]);
    z.ruecknahmeVon = s(o["ruecknahmeVon"]);
    z.vermerk = s(o["vermerk"]);
    return !z.kennung.empty() && z.starterId > 0 && z.betrag != 0;
}

static QJsonObject startbuchNachJson(const Startbuchstand &b)
{
    QJsonObject x{{"turnierart", q(b.turnierart)},
                  {"startgruppe", q(b.startgruppe)},
                  {"startklasse", q(b.startklasse)},
                  {"punkte", b.punkte},
                  {"platzierungen", b.platzierungen},
                  {"zielPunkte", b.zielPunkte},
                  {"zielPlatzierungen", b.zielPlatzierungen},
                  {"platzierungBis", b.platzierungBis},
                  {"quelle", q(b.quelle)},
                  {"stand", q(b.stand)}};
    if (b.verwarnungSchritt) // additiv 2026-12-26
        x["verwarnungSchritt"] = true;
    return x;
}

static Startbuchstand startbuchAusJson(const QJsonObject &x)
{
    Startbuchstand sb;
    sb.turnierart = jmcStattJmd(s(x["turnierart"]));
    sb.startgruppe = s(x["startgruppe"]);
    sb.startklasse = s(x["startklasse"]);
    sb.punkte = x["punkte"].toInt(-1);
    sb.platzierungen = x["platzierungen"].toInt(-1);
    sb.zielPunkte = x["zielPunkte"].toInt(-1);
    sb.zielPlatzierungen = x["zielPlatzierungen"].toInt(-1);
    sb.platzierungBis = x["platzierungBis"].toInt();
    sb.quelle = s(x["quelle"]);
    sb.stand = s(x["stand"]);
    sb.verwarnungSchritt = x["verwarnungSchritt"].toBool();
    return sb;
}

QJsonObject checkinbuchungNachJson(const Checkinbuchung &b)
{
    QJsonObject o{{"kennung", q(b.kennung)}, {"zeitpunkt", q(b.zeitpunkt)}};
    if (b.wertungsrichterId > 0) {
        o["wertungsrichter"] = b.wertungsrichterId;
        o["tag"] = q(b.tag);
        o["vorher"] = kWrAnwesenheit[static_cast<int>(b.wrVorher)];
        o["neu"] = kWrAnwesenheit[static_cast<int>(b.wrNeu)];
        return o;
    }
    QJsonArray l;
    for (const Checkinbuchung::Eintrag &e : b.eintraege) {
        QJsonObject x{{"turnier", e.turnierId}};
        if (e.ruecknahme) {
            x["ruecknahme"] = true; // ohne Zustände: Ein älterer Hauptrechner lehnt die Buchung ab
        } else if (e.nachmeldung) {
            x["nachmeldung"] = true;
            x["sonderstart"] = static_cast<int>(e.sonderstart);
        } else {
            x["vorher"] = kAnwesenheit[static_cast<int>(e.vorher)];
            x["neu"] = kAnwesenheit[static_cast<int>(e.neu)];
        }
        l.append(x);
    }
    o["starter"] = b.starterId;
    o["eintraege"] = l;
    if (!b.startbuch.empty()) {
        QJsonArray buch;
        for (const Startbuchstand &x : b.startbuch)
            buch.append(startbuchNachJson(x));
        o["startbuch"] = buch;
        QJsonArray vorher;
        for (const Startbuchstand &x : b.startbuchVorher)
            vorher.append(startbuchNachJson(x));
        o["startbuchVorher"] = vorher;
    }
    return o;
}

bool checkinbuchungAusJson(const QJsonObject &o, Checkinbuchung &b)
{
    // Unbekannte Zustände ablehnen, nicht als „offen“ lesen: Das löschte einen Check-in.
    bool ok = true;
    const auto zustand = [&ok](const auto &namen, const QJsonValue &w) {
        const int i = index(namen, w.toString(), -1);
        ok = ok && i >= 0;
        return std::max(0, i);
    };
    b = {};
    b.kennung = s(o["kennung"]);
    b.zeitpunkt = s(o["zeitpunkt"]);
    b.wertungsrichterId = o["wertungsrichter"].toInt();
    if (b.wertungsrichterId > 0) {
        b.tag = s(o["tag"]);
        b.wrVorher = static_cast<WrAnwesenheit>(zustand(kWrAnwesenheit, o["vorher"]));
        b.wrNeu = static_cast<WrAnwesenheit>(zustand(kWrAnwesenheit, o["neu"]));
        return ok && !b.kennung.empty() && !b.tag.empty();
    }
    b.starterId = o["starter"].toInt();
    for (const auto &w : o["eintraege"].toArray()) {
        const QJsonObject x = w.toObject();
        Checkinbuchung::Eintrag e;
        e.turnierId = x["turnier"].toInt();
        e.nachmeldung = x["nachmeldung"].toBool();
        e.ruecknahme = x["ruecknahme"].toBool();
        if (e.ruecknahme) {
            e.vorher = e.neu = Anwesenheit::Offen;
        } else if (e.nachmeldung) {
            const int art = x["sonderstart"].toInt();
            ok = ok && art >= 0 && art <= static_cast<int>(Sonderstart::Aufsteiger);
            e.sonderstart = static_cast<Sonderstart>(art);
            e.vorher = e.neu = Anwesenheit::Offen;
        } else {
            e.vorher = static_cast<Anwesenheit>(zustand(kAnwesenheit, x["vorher"]));
            e.neu = static_cast<Anwesenheit>(zustand(kAnwesenheit, x["neu"]));
        }
        b.eintraege.push_back(e);
    }
    for (const auto &w : o["startbuch"].toArray())
        b.startbuch.push_back(startbuchAusJson(w.toObject()));
    for (const auto &w : o["startbuchVorher"].toArray())
        b.startbuchVorher.push_back(startbuchAusJson(w.toObject()));
    return ok && !b.kennung.empty() && b.starterId > 0 && !b.eintraege.empty();
}

QJsonObject turnierNachJson(const Turnier &t)
{
    return json(t);
}

static bool mitNichtAngetretenen(const Veranstaltung &v)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) {
            return std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [](const Rundenausfall &a) { return a.art == Ausfallart::NichtAngetreten && a.abTanz <= 0; });
        });
    });
}

QJsonObject nachJson(const Veranstaltung &v)
{
    QJsonArray starter;
    for (const auto &st : v.starter) {
        QJsonObject o{{"id", st.id},
                      {"art", kStarterArt[static_cast<int>(st.art)]},
                      {"partner", json(st.partner)},
                      {"partnerin", json(st.partnerin)},
                      {"club", json(st.verein)},
                      {"globaleNummer", st.globaleNummer}};
        if (!st.teamname.empty())
            o["teamname"] = q(st.teamname);
        if (!st.kurzname.empty()) // additiv 2026-12-29
            o["kurzname"] = q(st.kurzname);
        if (st.gesperrt) // additiv 2026-12-29
            o["gesperrt"] = true;
        if (!st.trainer.empty())
            o["trainer"] = q(st.trainer);
        if (!st.musikthema.empty())
            o["musikthema"] = q(st.musikthema);
        if (!st.paarId.empty())
            o["paarId"] = q(st.paarId);
        if (!st.wdsfKennung.empty()) // additiv 2026-12-28
            o["wdsfKennung"] = q(st.wdsfKennung);
        if (st.zulassung == Startzulassung::DvetEquality) // Equality-Paar (additiv 2026-12-21)
            o["zulassung"] = QStringLiteral("dvet-equality");
        if (!st.startbuch.empty()) { // Startbuch wie geliefert (additiv 2026-12-20)
            QJsonArray buch;
            for (const Startbuchstand &b : st.startbuch)
                buch.append(startbuchNachJson(b));
            o["startbuch"] = buch;
        }
        if (st.ausEsv) // additiv 2026-12-26
            o["ausEsv"] = true;
        if (!st.aufstellung.empty()) { // Formation, Gruppe (additiv 2026-12-26)
            QJsonArray aktive;
            for (const Aktiver &a : st.aufstellung) {
                QJsonObject x{{"person", json(a.person)},
                              {"geschlecht", q(a.geschlecht)},
                              {"nationalitaet", q(a.nationalitaet)},
                              {"startet", a.startet}};
                if (a.vonHand) // additiv 2026-12-28
                    x["vonHand"] = true;
                aktive.append(x);
            }
            o["aufstellung"] = QJsonObject{{"aktive", aktive},
                                           {"min", st.aufstellungMin},
                                           {"max", st.aufstellungMax},
                                           {"ausland", st.aufstellungAusland}};
        }
        if (st.startkarte >= 0) // additiv 2026-12-28
            o["startkarte"] = st.startkarte;
        if (st.startkarteEsv >= 0)
            o["startkarteEsv"] = st.startkarteEsv;
        starter.append(o);
    }
    const auto lizenzstand = [](const EsvLizenzstand &l) {
        QJsonArray a;
        for (const std::string &x : l.lizenzen)
            a.append(q(x));
        QJsonObject o{{"lizenzen", a}, {"abgerufen", q(l.abgerufen)}, {"jahr", l.jahr}};
        if (l.unbekannt)
            o["unbekannt"] = true;
        if (!l.quelle.empty())
            o["quelle"] = q(l.quelle);
        return o;
    };
    const auto wdsfstand = [](const WdsfLizenzstand &l) {
        QJsonArray a;
        for (const WdsfLizenzeintrag &x : l.lizenzen) {
            QJsonObject e{{"art", q(x.art)}};
            const std::pair<const char *, const std::string *> felder[] = {{"status", &x.status},
                                                                           {"division", &x.division},
                                                                           {"gueltigBis", &x.gueltigBis},
                                                                           {"ranglisteGesperrtBis", &x.ranglisteGesperrtBis},
                                                                           {"meisterschaftGesperrtBis", &x.meisterschaftGesperrtBis}};
            for (const auto &[name, wert] : felder)
                if (!wert->empty())
                    e[QLatin1String(name)] = q(*wert);
            a.append(e);
        }
        QJsonObject o{{"min", l.min}, {"lizenzen", a}, {"abgerufen", q(l.abgerufen)}};
        if (l.unbekannt)
            o["unbekannt"] = true;
        return o;
    };
    const auto verfuegbar = [](const std::vector<Verfuegbarkeit> &l) {
        QJsonArray a;
        for (const Verfuegbarkeit &x : l) {
            QJsonObject o{{"tag", q(x.tag)}};
            if (x.abwesend)
                o["abwesend"] = true;
            if (!x.von.empty())
                o["von"] = q(x.von);
            if (!x.bis.empty())
                o["bis"] = q(x.bis);
            a.append(o);
        }
        return a;
    };
    QJsonArray wertungsrichter;
    for (const auto &w : v.wertungsrichter) {
        QJsonObject o{{"id", w.id},
                      {"kennung", q(w.kennung)},
                      {"name", q(w.name)},
                      {"club", json(w.verein)},
                      {"verbandsId", q(w.verbandsId)}};
        if (!w.sprache.empty())
            o["sprache"] = q(w.sprache);
        if (!w.wdsfId.empty())
            o["wdsfId"] = q(w.wdsfId);
        if (!w.esvLizenzen.abgerufen.empty())
            o["esvLizenzen"] = lizenzstand(w.esvLizenzen);
        if (!w.wdsfLizenzen.abgerufen.empty())
            o["wdsfLizenzen"] = wdsfstand(w.wdsfLizenzen);
        if (w.ausEsv)
            o["ausEsv"] = true;
        if (!w.verfuegbar.empty())
            o["verfuegbar"] = verfuegbar(w.verfuegbar);
        wertungsrichter.append(o);
    }
    QJsonArray funktionaere;
    for (const auto &f : v.funktionaere) {
        QJsonObject o{{"id", f.id}, {"funktion", q(f.funktion)}, {"name", q(f.name)}, {"club", json(f.verein)}, {"verbandsId", q(f.verbandsId)}};
        if (!f.wdsfId.empty())
            o["wdsfId"] = q(f.wdsfId);
        if (!f.esvLizenzen.abgerufen.empty())
            o["esvLizenzen"] = lizenzstand(f.esvLizenzen);
        if (!f.wdsfLizenzen.abgerufen.empty())
            o["wdsfLizenzen"] = wdsfstand(f.wdsfLizenzen);
        if (f.ausEsv)
            o["ausEsv"] = true;
        if (!f.verfuegbar.empty())
            o["verfuegbar"] = verfuegbar(f.verfuegbar);
        funktionaere.append(o);
    }
    QJsonArray flaechen;
    for (const auto &f : v.flaechen) {
        QJsonObject x{{"id", f.id},
                      {"kuerzel", q(f.kuerzel)},
                      {"belag", q(f.belag)},
                      {"laenge", f.laenge},
                      {"breite", f.breite},
                      {"halle", q(f.halle)}};
        if (f.maxPaare > 0) // Zeitplan (additiv 2026-12-24)
            x["maxPaare"] = f.maxPaare;
        flaechen.append(x);
    }
    QJsonArray panels;
    for (const auto &p : v.panels)
        panels.append(QJsonObject{{"id", p.id}, {"name", q(p.name)}, {"wertungsrichter", json(p.wertungsrichterIds)}});
    QJsonArray turniere;
    for (const auto &t : v.turniere)
        turniere.append(json(t));
    // Nur mit einer angelegten Hoffnungsrunde die höhere Nummer: alle anderen Dateien liest ein älterer Stand weiter.
    const bool hoffnung = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return !r.direktWeiter.empty(); });
    });
    // Ebenso mit einem TAF-Turnier: Ein älterer Stand hielte es für eines des DTV und böte das Senden an die ESV an.
    const bool taf = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) { return !t.verband.empty(); });
    // Ebenso mit einer Sperre oder einem Duell-Finale: Ein älterer Stand zeigte das gesperrte Paar öffentlich und verlöre beide Felder.
    const bool neu = std::any_of(v.starter.begin(), v.starter.end(), [](const Starter &s) { return s.gesperrt; })
                     || std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
                            return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) {
                                return r.duell || std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [](const Rundenausfall &x) { return x.sperre; });
                            });
                        });
    // Ebenso mit offener Nachmeldung, digital unterschriebenen Bögen oder Rangliste: Ein älterer Stand löschte die Felder beim Speichern.
    const bool geschuetzt = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        return !t.esvRanglistenId.empty()
               || std::any_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.nachmeldungOffen; })
               || std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return !r.digitalAbgegeben.empty(); });
    });
    // Ebenso mit einem Ausfall in der Stichrunde: Ein älterer Stand hielte die gemeinsamen letzten Plätze für Eingabefehler, ließe
    // die Stichrunde nicht gelten und löschte den Vermerk beim Speichern. Ebenso mit dqPlatzFrei: Ohne das Feld rückten die Paare wieder auf.
    const bool platzangaben = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        return dqPlatzFrei(t) || std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [](const Stichrunde &x) { return !x.ausfaelle.empty(); });
    });
    // Ebenso mit eigener Zielzahl oder Kreuzen aus mehreren Runden (Diamond Cup): Ein älterer Stand ließe andere Paare weiter.
    const bool zielzahl = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return r.zielzahl != 0 || !r.kreuzeAusRunden.empty(); });
    });
    // Ebenso mit den Merkern von ESV und WDSF und den übernommenen Aufstellungen im Netzstand: Ein älterer Stand löschte sie beim Speichern.
    const bool schnittstellen = !v.netz.teams.empty() || std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        return !t.esvWettbewerbsart.empty() || t.ablauf.esvAngenommen || !t.ablauf.wdsfHochgeladen.empty()
               || std::any_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.abmeldungAusEsv; });
    });
    QJsonObject o{{"format", schnittstellen ? kFormatSchnittstellen : zielzahl ? kFormatZielzahl : platzangaben ? kFormatStichrundenausfall : geschuetzt ? kFormatNachmeldungUnterschrift : neu ? kFormatSperreDuell : taf ? kFormatTaf : hoffnung ? kFormatHoffnungsrunde : kFormatVersion},
            {"kennung", q(v.kennung)}, // Mehrplatz: stabile Veranstaltungskennung (additiv)
            {"titel", q(v.titel)},
            {"datumVon", q(v.datumVon)},
            {"datumBis", q(v.datumBis)},
            {"turnierstaette", QJsonObject{{"name", q(v.turnierstaette.name)},
                                           {"anschrift", q(v.turnierstaette.anschrift)},
                                           {"plz", q(v.turnierstaette.plz)},
                                           {"ort", q(v.turnierstaette.ort)}}},
            {"veranstalter", json(v.veranstalter)},
            {"ausrichter", json(v.ausrichter)},
            {"startnummernModus", kModus[static_cast<int>(v.startnummernModus)]},
            {"aufstiegBerechnen", v.aufstiegBerechnen},
            // Regelwerksfassungen (ADR 2026-12-19); leer gespeichert wird nie, sondern
            // die aus dem Datum abgeleitete Fassung.
            {"regelwerk", regelwerkJson(v)},
            {"checkin", QJsonObject{{"nachmeldung", static_cast<int>(v.checkin.nachmeldung)},
                                    {"entschuldigteEinchecken", v.checkin.entschuldigteEinchecken},
                                    {"codeSchluessel", q(v.checkin.codeSchluessel)}, // additiv 2026-12-28
                                    {"wertungsrichter", [&] { // je Tag (additiv 2026-12-20)
                                         QJsonArray a;
                                         for (const WrCheckin &w : v.wrCheckin)
                                             a.append(QJsonObject{{"wertungsrichter", w.wertungsrichterId},
                                                                  {"tag", q(w.tag)},
                                                                  {"zustand", kWrAnwesenheit[static_cast<int>(w.zustand)]},
                                                                  {"seit", q(w.seit)}});
                                         return a;
                                     }()}}},
            {"urkunden", QJsonObject{{"aufVordruck", v.urkunden.aufVordruck},
                                     {"obenMm", v.urkunden.obenMm},
                                     {"linksMm", v.urkunden.linksMm},
                                     {"rechtsMm", v.urkunden.rechtsMm},
                                     {"bild", q(v.urkunden.bildPfad)}}},
            {"starter", starter},
            {"wertungsrichter", wertungsrichter},
            {"funktionaere", funktionaere},
            {"flaechen", flaechen},
            {"panels", panels},
            {"turniere", turniere}};
    if (!v.chairKennwort.wert.empty()) // Kennwort der Chairperson, gesalzen und gestreckt (additiv 2026-12-26)
        o["chairKennwort"] = QJsonObject{{"salz", q(v.chairKennwort.salz)}, {"wert", q(v.chairKennwort.wert)}, {"durchlaeufe", v.chairKennwort.durchlaeufe}};
    if (!v.zahlungen.empty()) { // Startgeld-Buchungen (additiv 2026-12-20)
        QJsonArray z;
        for (const Zahlung &x : v.zahlungen)
            z.append(zahlungNachJson(x));
        o["zahlungen"] = z;
    }
    if (!v.errechneteKombinationen.empty()) { // additiv 2026-12-27, kern/errechnetekombination.h
        QJsonArray l;
        for (const ErrechneteKombination &k : v.errechneteKombinationen) {
            QJsonObject x{{"id", k.id}, {"standard", k.standardId}, {"latein", k.lateinId}};
            if (!k.titel.empty())
                x["titel"] = q(k.titel);
            l.append(x);
        }
        o["errechneteKombinationen"] = l;
    }
    if (v.esv != EsvStand{}) // additiv 2026-12-26
        o["esv"] = QJsonObject{{"veranstaltung", v.esv.veranstaltung}, {"status", v.esv.status}, {"geladen", q(v.esv.geladen)}};
    if (v.netz != Netzstand{}) { // Mehrplatz (additiv 2026-12-30); die Amtszeit als Text wie im Netzprotokoll
        QJsonObject staende;
        for (const auto &[turnier, rechner] : v.netz.staende) {
            QJsonObject r;
            for (const auto &[kennung, summe] : rechner)
                r[q(kennung)] = q(summe);
            staende[QString::number(turnier)] = r;
        }
        QJsonObject netz{{"amtszeit", QString::number(v.netz.amtszeit)}, {"staende", staende}};
        for (const auto &[feld, liste] : {std::pair{"checkins", &v.netz.checkins}, std::pair{"teams", &v.netz.teams}}) {
            QJsonObject l;
            for (const auto &[kennung, auftrag] : *liste)
                l[q(kennung)] = q(auftrag);
            if (!l.isEmpty())
                netz[QLatin1String(feld)] = l;
        }
        o["netz"] = netz;
    }
    if (!v.alteZaehlung && mitNichtAngetretenen(v)) // additiv 2026-12-30: nicht Angetretene zählen hier schon nicht mehr mit
        o["zaehlung"] = 1;
    if (v.zeitplan != Zeitplan{}) // Zeitplan (additiv 2026-12-24, docs/zeitplan.md)
        o["zeitplan"] = json(v.zeitplan);
    if (v.startnummernWdsfZuerst) // nur abweichend von der Vorgabe (additiv 2026-12-25)
        o["startnummernWdsfZuerst"] = true;
    if (v.startnummernUebrigeAb != 1000)
        o["startnummernUebrigeAb"] = v.startnummernUebrigeAb;
    if (v.startnummernDreistellig) // additiv 2026-12-29
        o["startnummernDreistellig"] = true;
    layoutsInsJson(v, o); // Designer-Layouts (additiv 2026-12-20, daten/layoutdatei.h)
    if (!v.videovorlagen.empty() || !v.videovorlage.empty()) { // Videovorlagen (additiv 2026-12-24)
        QJsonArray vorlagen;
        for (const Videovorlagedaten &x : v.videovorlagen)
            vorlagen.append(QJsonObject{{"kennung", QString::fromStdString(x.kennung)},
                                        {"name", QString::fromStdString(x.name)},
                                        {"inhalt", QJsonDocument::fromJson(QByteArray::fromStdString(x.inhalt)).object()}});
        o["videovorlagen"] = vorlagen;
        o["videovorlage"] = QString::fromStdString(v.videovorlage);
    }
    if (!v.assistentProtokoll.empty()) { // KI-Assistent (additiv 2026-12-27, ADR-37)
        QJsonArray a;
        for (const Assistenteintrag &x : v.assistentProtokoll)
            a.append(QJsonObject{{"zeitpunkt", q(x.zeitpunkt)}, {"bereich", q(x.bereich)}, {"aktion", q(x.aktion)}, {"text", q(x.text)}, {"durch", "Assistent"}});
        o["assistentProtokoll"] = a;
    }
    return o;
}

static QString alsText(const QJsonValue &w)
{
    return w.isString() ? w.toString() : QString::fromUtf8(QJsonDocument(QJsonArray{w}).toJson(QJsonDocument::Compact)).left(40);
}

static bool zahlOderLeer(const QJsonValue &w)
{
    return w.isUndefined() || w.isNull() || w.toInteger(1) == w.toInteger(2); // die Vorgabe kommt nur zurück, wenn es keine ganze Zahl ist
}

// Erster falscher Wert einer `tiefe`-fach geschachtelten Zahlenliste (Wertungen je Tanz, Paar und Wertungsrichter) mit
// seiner Stelle, z. B. „[0][3][1]“. Die Stelle entsteht erst im Fehlerfall: Das läuft beim Start über alle Dateien.
static std::optional<std::pair<QJsonValue, QString>> falscheZahl(const QJsonValue &w, int tiefe)
{
    if (tiefe == 0)
        return zahlOderLeer(w) ? std::nullopt : std::optional(std::pair(w, QString()));
    const QJsonArray l = w.toArray();
    for (qsizetype i = 0; i < l.size(); ++i)
        if (auto f = falscheZahl(l[i], tiefe - 1)) {
            f->second.prepend(QStringLiteral("[%1]").arg(i));
            return f;
        }
    return std::nullopt;
}

// Meldungen, aber kein einziger der gemeldeten Starter: Die Starterliste fehlt. Nur für ganze Dateien; im Netz geht ein
// Turnier ohne seine Starter auf den Weg. Ein einzelner fehlender Starter hindert das Öffnen nicht.
static bool starterlisteFehlt(const QJsonObject &o, QString *fehler)
{
    if (o["format"].toInt() < 2)
        return false;
    QSet<int> da;
    for (const QJsonValue s : o["starter"].toArray())
        da.insert(s["id"].toInt());
    qsizetype meldungen = 0;
    for (const QJsonValue t : o["turniere"].toArray())
        for (const QJsonValue m : t["meldungen"].toArray()) {
            if (da.contains(m["starter"].toInt()))
                return false;
            ++meldungen;
        }
    if (meldungen)
        setzeFehler(fehler, QSATZ("Die Datei enthält %1 Meldungen, aber keinen der gemeldeten Starter. Sie ist beschädigt.").arg(meldungen));
    return meldungen > 0;
}

// Alles, woran ausJson eine Datei ablehnt.
static bool pruefeAufbau(const QJsonObject &o, QString *fehler)
{
    const int format = o["format"].toInt();
    if (format > kFormatHoechstens) {
        // Kein Versuch, Teile zu lesen: ein neueres Format kann Runden enthalten,
        // die dieser Stand falsch rechnen würde (Regel-Engine-Entwurf 4.4, R7).
        setzeFehler(fehler, QSATZ("Formatversion %1: Die Datei stammt aus einem neueren Programmstand (dieser liest "
                                           "bis Format %2). Bitte mit dem neueren Programm öffnen.")
                                .arg(format)
                                .arg(kFormatHoechstens));
        return false;
    }
    if (format < 1) {
        setzeFehler(fehler, QSATZ("Unbekannte Formatversion %1").arg(format));
        return false;
    }
    // Beschädigt: Eine Liste, die keine ist, läse sich als leer, und das nächste Speichern schriebe das fest.
    const auto keineListe = [fehler](const QJsonObject &x, const QString &pfad, std::initializer_list<const char *> felder) {
        for (const char *feld : felder)
            if (const QJsonValue w = x[QLatin1String(feld)]; !w.isUndefined() && !w.isNull() && !w.isArray()) {
                setzeFehler(fehler, QSATZ("Feld %1 ist keine Liste. Die Datei ist beschädigt.").arg(pfad + QLatin1String(feld)));
                return true;
            }
        return false;
    };
    // Ebenso ein Eintrag, der kein Objekt ist, und eine Zahl, die keine ist: Sie läsen sich als leer und 0. Fehlt ein
    // Feld oder ist es null, gilt es wie bisher als 0. Format 1 kennt andere Felder und bleibt, wie es ist.
    const auto keineEintraege = [fehler](const QJsonObject &x, const QString &pfad, std::initializer_list<const char *> felder) {
        for (const char *feld : felder) {
            const QJsonArray l = x[QLatin1String(feld)].toArray();
            for (qsizetype i = 0; i < l.size(); ++i)
                if (!l[i].isObject()) {
                    setzeFehler(fehler, QSATZ("Feld %1 ist kein Eintrag, sondern „%2“. Die Datei ist beschädigt.")
                                            .arg(QStringLiteral("%1%2[%3]").arg(pfad, QLatin1String(feld)).arg(i), alsText(l[i])));
                    return true;
                }
        }
        return false;
    };
    const auto keineZahl = [fehler](const QJsonValue &w, const QString &pfad) {
        if (zahlOderLeer(w))
            return false;
        setzeFehler(fehler, QSATZ("Feld %1 ist keine ganze Zahl, sondern „%2“. Die Datei ist beschädigt.").arg(pfad, alsText(w)));
        return true;
    };
    const auto keineZahlen = [&keineZahl](const QJsonObject &x, const QString &pfad, std::initializer_list<const char *> felder) {
        return std::any_of(felder.begin(), felder.end(), [&](const char *feld) { return keineZahl(x[QLatin1String(feld)], pfad + QLatin1String(feld)); });
    };
    const auto keineZahlenliste = [&keineZahl](const QJsonObject &x, const QString &pfad, const char *feld, int tiefe = 1) {
        const auto f = falscheZahl(x[QLatin1String(feld)], tiefe);
        return f && keineZahl(f->first, pfad + QLatin1String(feld) + f->second);
    };
    if (keineListe(o, {}, {"turniere", "starter", "wertungsrichter", "funktionaere", "flaechen", "panels", "errechneteKombinationen", "zahlungen", "videovorlagen", "assistentProtokoll"}))
        return false;
    if (format >= 2) {
        if (keineEintraege(o, {}, {"starter", "wertungsrichter", "funktionaere", "flaechen", "panels", "zahlungen"}))
            return false;
        for (const char *feld : {"starter", "wertungsrichter", "funktionaere", "flaechen", "panels", "zahlungen"}) {
            const QJsonArray l = o[QLatin1String(feld)].toArray();
            for (qsizetype i = 0; i < l.size(); ++i)
                if (keineZahlen(l[i].toObject(), QStringLiteral("%1[%2].").arg(QLatin1String(feld)).arg(i), {"id", "globaleNummer", "starter", "betrag"}))
                    return false;
        }
    }
    {
        const QJsonArray l = o["turniere"].toArray();
        for (qsizetype i = 0; i < l.size(); ++i) {
            const QString pfad = QStringLiteral("turniere[%1].").arg(i);
            if (!l[i].isObject()) {
                setzeFehler(fehler, QSATZ("Feld %1 ist kein Turnier. Die Datei ist beschädigt.").arg(pfad.chopped(1)));
                return false;
            }
            const QJsonObject t = l[i].toObject();
            if (keineListe(t, pfad, {"taenze", "wertungsrichter", "meldungen", "runden"}))
                return false;
            if (format >= 2) {
                if (keineEintraege(t, pfad, {"meldungen", "runden"}) || keineZahlen(t, pfad, {"id", "flaeche"})
                    || keineZahlenliste(t, pfad, "wertungsrichter"))
                    return false;
                const QJsonArray meldungen = t["meldungen"].toArray();
                for (qsizetype j = 0; j < meldungen.size(); ++j)
                    if (keineZahlen(meldungen[j].toObject(), pfad + QStringLiteral("meldungen[%1].").arg(j), {"starter", "startnummer", "gesetztFuerRunde"}))
                        return false;
            }
            const QJsonArray runden = t["runden"].toArray();
            for (qsizetype j = 0; j < runden.size(); ++j) {
                const QJsonObject r = runden[j].toObject();
                const QString rundenpfad = pfad + QStringLiteral("runden[%1].").arg(j);
                if (keineListe(r, rundenpfad, {"startnummern", "wertungen", "ausfaelle", "kreuzsummen", "wertungsrichter", "taenze"}))
                    return false;
                if (format >= 2 && (keineZahlen(r, rundenpfad, {"zuQualifizieren"})
                                    || keineZahlenliste(r, rundenpfad, "startnummern")
                                    || keineZahlenliste(r, rundenpfad, "wertungsrichter")
                                    || keineZahlenliste(r, rundenpfad, "wertungen", 3)))
                    return false;
            }
        }
    }
    // Ein unbekannter Verband liefe sonst als DTV-Turnier und ginge an die ESV.
    {
        const QJsonArray l = o["turniere"].toArray();
        for (qsizetype i = 0; i < l.size(); ++i)
            if (const QString verband = l[i].toObject()["verband"].toString(); !verband.isEmpty() && verband != QLatin1String("TAF")) {
                setzeFehler(fehler, QSATZ("Feld turniere[%1].verband: unbekannter Verband „%2“").arg(i).arg(verband));
                return false;
            }
    }
    // Unbekanntes Wertungsverfahren einer Runde: ablehnen statt still als
    // Kreuze/Skating lesen (Regel-Engine-Entwurf 5.2 Schritt 0). Bekannt:
    // fehlt = Kreuze/Skating, "ajs" = absolute Wertung (ADR-18).
    const QJsonArray turniere = o["turniere"].toArray();
    for (int i = 0; i < turniere.size(); ++i) {
        if (const QString f = pruefeKombinationsfelder(turniere[i].toObject()); !f.isEmpty()) {
            setzeFehler(fehler, QSATZ("Feld turniere[%1]%2. Die Datei ist beschädigt oder stammt aus einem neueren "
                                               "Programmstand.")
                                    .arg(i)
                                    .arg(f));
            return false;
        }
        const QJsonArray runden = turniere[i].toObject()["runden"].toArray();
        for (int j = 0; j < runden.size(); ++j) {
            const QJsonObject ro = runden[j].toObject();
            if (const QString f = pruefeRundenfelder(ro, j, format); !f.isEmpty()) {
                setzeFehler(fehler, QSATZ("Feld turniere[%1].runden[%2]%3. Die Datei stammt vermutlich aus einem "
                                                   "neueren Programmstand; dieser kann die Runde nicht richtig rechnen. "
                                                   "Bitte mit dem neueren Programm öffnen.")
                                        .arg(i)
                                        .arg(j)
                                        .arg(f));
                return false;
            }
            if (!ro.contains(QLatin1String("verfahren")) || ro["verfahren"].toString() == QLatin1String("ajs"))
                continue;
            const QJsonValue w = ro["verfahren"];
            setzeFehler(fehler, QSATZ("Feld turniere[%1].runden[%2].verfahren: unbekanntes Wertungsverfahren „%3“. "
                                               "Die Datei stammt vermutlich aus einem neueren Programmstand; dieser kann die "
                                               "Runde nicht richtig rechnen. Bitte mit dem neueren Programm öffnen.")
                                    .arg(i)
                                    .arg(j)
                                    .arg(w.isString() ? w.toString() : QString::fromUtf8(QJsonDocument(QJsonArray{w}).toJson(QJsonDocument::Compact))));
            return false;
        }
    }
    return true;
}

static bool ausJsonOhneFassung(const QJsonObject &o, Veranstaltung &v, QString *fehler)
{
    if (!pruefeAufbau(o, fehler))
        return false;
    const int format = o["format"].toInt();
    v = {};
    v.kennung = s(o["kennung"]); // fehlt in alten Dateien: leer
    v.titel = s(o["titel"]);
    v.datumVon = s(o["datumVon"]);
    v.datumBis = s(o["datumBis"]);
    const auto ts = o["turnierstaette"].toObject();
    v.turnierstaette = {s(ts["name"]), s(ts["anschrift"]), s(ts["plz"]), s(ts["ort"])};
    v.veranstalter = verein(o["veranstalter"]);
    v.ausrichter = verein(o["ausrichter"]);
    if (format == 1) {
        migriereV1(o, v);
        return true;
    }
    v.startnummernModus = static_cast<StartnummernModus>(index(kModus, o["startnummernModus"].toString(), 0));
    v.startnummernWdsfZuerst = o["startnummernWdsfZuerst"].toBool(false);
    v.startnummernUebrigeAb = std::clamp(o["startnummernUebrigeAb"].toInt(1000), 1, kStartnummerMax);
    v.startnummernDreistellig = o["startnummernDreistellig"].toBool(false);
    v.aufstiegBerechnen = o["aufstiegBerechnen"].toBool(false);
    if (const auto k = o["chairKennwort"].toObject(); !k.isEmpty())
        v.chairKennwort = {s(k["salz"]), s(k["wert"]), k["durchlaeufe"].toInt()};
    if (const auto e = o["esv"].toObject(); !e.isEmpty()) // fehlt: nicht aus der ESV
        v.esv = {e["veranstaltung"].toInt(), e["status"].toInt(-1), s(e["geladen"])};
    if (const auto n = o["netz"].toObject(); !n.isEmpty()) { // fehlt: nie bereitgestellt oder älterer Programmstand
        v.netz.amtszeit = n["amtszeit"].toString().toULongLong();
        const auto staende = n["staende"].toObject();
        for (auto t = staende.begin(); t != staende.end(); ++t) {
            const auto rechner = t.value().toObject();
            for (auto r = rechner.begin(); r != rechner.end(); ++r)
                v.netz.staende[t.key().toInt()][r.key().toStdString()] = s(r.value());
        }
        for (const auto &[feld, liste] : {std::pair{"checkins", &v.netz.checkins}, std::pair{"teams", &v.netz.teams}}) {
            const auto l = n[QLatin1String(feld)].toObject(); // fehlt: keine, oder älterer Programmstand
            for (auto c = l.begin(); c != l.end(); ++c)
                (*liste)[c.key().toStdString()] = s(c.value());
        }
    }
    if (o.contains("checkin")) {
        const auto c = o["checkin"].toObject();
        v.checkin.nachmeldung = static_cast<Nachmeldemodus>(std::clamp(c["nachmeldung"].toInt(1), 0, 2));
        v.checkin.entschuldigteEinchecken = c["entschuldigteEinchecken"].toBool();
        v.checkin.codeSchluessel = s(c["codeSchluessel"]); // fehlt in alten Dateien
        for (const auto &e : c["wertungsrichter"].toArray()) { // fehlt in alten Dateien
            const auto j = e.toObject();
            WrCheckin w;
            w.wertungsrichterId = j["wertungsrichter"].toInt();
            w.tag = s(j["tag"]);
            w.zustand = static_cast<WrAnwesenheit>(index(kWrAnwesenheit, j["zustand"].toString(), 0));
            w.seit = s(j["seit"]);
            v.wrCheckin.push_back(std::move(w));
        }
    }
    if (o.contains("urkunden")) {
        const auto u = o["urkunden"].toObject();
        v.urkunden.aufVordruck = u["aufVordruck"].toBool();
        v.urkunden.obenMm = u["obenMm"].toDouble(v.urkunden.obenMm);
        v.urkunden.linksMm = u["linksMm"].toDouble(v.urkunden.linksMm);
        v.urkunden.rechtsMm = u["rechtsMm"].toDouble(v.urkunden.rechtsMm);
        v.urkunden.bildPfad = s(u["bild"]);
    }
    for (const auto &e : o["starter"].toArray()) {
        const auto j = e.toObject();
        Starter st;
        st.id = j["id"].toInt();
        st.art = static_cast<StarterArt>(index(kStarterArt, j["art"].toString(), 0));
        st.partner = person(j["partner"]);
        st.partnerin = person(j["partnerin"]);
        st.teamname = s(j["teamname"]);
        st.kurzname = s(j["kurzname"]);
        st.gesperrt = j["gesperrt"].toBool();
        st.trainer = s(j["trainer"]);
        st.musikthema = s(j["musikthema"]);
        st.verein = verein(j["club"]);
        st.globaleNummer = j["globaleNummer"].toInt();
        st.paarId = s(j["paarId"]);
        st.wdsfKennung = s(j["wdsfKennung"]);
        // Dateien vor dem 2026-12-28 führen die Paarkennung der WDSF als Paar-ID.
        if (st.wdsfKennung.empty() && (st.paarId.starts_with("rls-") || st.paarId.starts_with("wdsf-")))
            st.wdsfKennung = std::exchange(st.paarId, {});
        if (j["zulassung"].toString() == QLatin1String("dvet-equality"))
            st.zulassung = Startzulassung::DvetEquality;
        for (const auto &b : j["startbuch"].toArray()) {
            st.startbuch.push_back(startbuchAusJson(b.toObject()));
        }
        st.ausEsv = j["ausEsv"].toBool();
        if (const auto a = j["aufstellung"].toObject(); !a.isEmpty()) { // fehlt: keine Aufstellung
            for (const auto &x : a["aktive"].toArray()) {
                const auto p = x.toObject();
                st.aufstellung.push_back({person(p["person"]), s(p["geschlecht"]), s(p["nationalitaet"]), p["startet"].toBool(), p["vonHand"].toBool()});
            }
            st.aufstellungMin = a["min"].toInt(-1);
            st.aufstellungMax = a["max"].toInt(-1);
            st.aufstellungAusland = a["ausland"].toInt(-1);
        }
        st.startkarte = j["startkarte"].toInt(-1);
        st.startkarteEsv = j["startkarteEsv"].toInt(-1);
        v.starter.push_back(std::move(st));
    }
    const auto lizenzstand = [](const QJsonValue &w) {
        EsvLizenzstand l;
        const QJsonObject o = w.toObject();
        l.abgerufen = s(o["abgerufen"]);
        if (l.abgerufen.empty())
            return l; // nie abgefragt
        for (const auto &x : o["lizenzen"].toArray())
            l.lizenzen.push_back(jmcStattJmd(s(x)));
        l.jahr = o["jahr"].toInt();
        l.unbekannt = o["unbekannt"].toBool();
        l.quelle = s(o["quelle"]);
        return l;
    };
    const auto wdsfstand = [](const QJsonValue &w) {
        WdsfLizenzstand l;
        const QJsonObject o = w.toObject();
        l.abgerufen = s(o["abgerufen"]);
        if (l.abgerufen.empty())
            return l; // nie abgefragt
        l.min = o["min"].toInt();
        for (const auto &e : o["lizenzen"].toArray()) {
            const QJsonObject x = e.toObject();
            l.lizenzen.push_back({s(x["art"]), s(x["status"]), s(x["division"]), s(x["gueltigBis"]), s(x["ranglisteGesperrtBis"]),
                                  s(x["meisterschaftGesperrtBis"])});
        }
        l.unbekannt = o["unbekannt"].toBool();
        return l;
    };
    const auto verfuegbar = [](const QJsonValue &w) {
        std::vector<Verfuegbarkeit> l;
        for (const auto &e : w.toArray()) {
            const QJsonObject x = e.toObject();
            if (Verfuegbarkeit a{s(x["tag"]), x["abwesend"].toBool(), s(x["von"]), s(x["bis"])}; !a.tag.empty())
                l.push_back(std::move(a));
        }
        return l;
    };
    for (const auto &e : o["wertungsrichter"].toArray()) {
        const auto j = e.toObject();
        Wertungsrichter w;
        w.id = j["id"].toInt();
        w.kennung = s(j["kennung"]);
        w.name = s(j["name"]);
        w.verein = verein(j["club"]);
        w.verbandsId = s(j["verbandsId"]);
        w.wdsfId = s(j["wdsfId"]);
        w.esvLizenzen = lizenzstand(j["esvLizenzen"]);
        w.wdsfLizenzen = wdsfstand(j["wdsfLizenzen"]);
        w.ausEsv = j["ausEsv"].toBool();
        w.verfuegbar = verfuegbar(j["verfuegbar"]);
        if (const std::string sprache = s(j["sprache"]); sprache == "de" || sprache == "en")
            w.sprache = sprache; // fehlt oder unbekannt: nach der Nation
        v.wertungsrichter.push_back(std::move(w));
    }
    for (const auto &e : o["funktionaere"].toArray()) {
        const auto j = e.toObject();
        Funktionaer f;
        f.id = j["id"].toInt();
        f.funktion = s(j["funktion"]);
        f.name = s(j["name"]);
        f.verein = verein(j["club"]);
        f.verbandsId = s(j["verbandsId"]);
        f.wdsfId = s(j["wdsfId"]);
        f.esvLizenzen = lizenzstand(j["esvLizenzen"]);
        f.wdsfLizenzen = wdsfstand(j["wdsfLizenzen"]);
        f.ausEsv = j["ausEsv"].toBool();
        f.verfuegbar = verfuegbar(j["verfuegbar"]);
        v.funktionaere.push_back(std::move(f));
    }
    for (const auto &e : o["flaechen"].toArray()) {
        const auto j = e.toObject();
        Flaeche f;
        f.id = j["id"].toInt();
        f.kuerzel = s(j["kuerzel"]);
        f.belag = s(j["belag"]);
        f.laenge = j["laenge"].toDouble();
        f.breite = j["breite"].toDouble();
        f.halle = s(j["halle"]);
        f.maxPaare = std::max(0, j["maxPaare"].toInt()); // fehlt in alten Dateien: nicht festgelegt
        v.flaechen.push_back(std::move(f));
    }
    for (const auto &e : o["panels"].toArray()) {
        const auto j = e.toObject();
        v.panels.push_back({j["id"].toInt(), s(j["name"]), zahlen(j["wertungsrichter"])});
    }
    for (const auto &e : o["turniere"].toArray())
        v.turniere.push_back(turnier(e));
    v.alteZaehlung = !o.contains("zaehlung") && mitNichtAngetretenen(v);
    v.errechneteKombinationen.clear();
    for (const auto &e : o["errechneteKombinationen"].toArray()) { // fehlt in alten Dateien: keine
        const auto j = e.toObject();
        v.errechneteKombinationen.push_back({j["id"].toInt(), s(j["titel"]), j["standard"].toInt(), j["latein"].toInt()});
    }
    for (const auto &e : o["zahlungen"].toArray()) { // fehlt in alten Dateien: nichts bezahlt
        Zahlung z;
        if (zahlungAusJson(e.toObject(), z))
            v.zahlungen.push_back(std::move(z));
    }
    v.zeitplan = zeitplan(o["zeitplan"].toObject()); // fehlt in alten Dateien: leerer Entwurf
    layoutsAusJson(o, v); // fehlt in alten Dateien: keine Layouts, feste Ausgabe
    v.videovorlagen.clear(); // fehlt in alten Dateien: Auslieferungszustand
    for (const auto &e : o["videovorlagen"].toArray()) {
        const QJsonObject x = e.toObject();
        v.videovorlagen.push_back({x["kennung"].toString().toStdString(), x["name"].toString().toStdString(),
                                   QJsonDocument(x["inhalt"].toObject()).toJson(QJsonDocument::Compact).toStdString()});
    }
    v.videovorlage = o["videovorlage"].toString().toStdString();
    if (!istVideosatz(v.videovorlage) // mitgeliefert: steht nicht in der Datei
        && std::none_of(v.videovorlagen.begin(), v.videovorlagen.end(),
                     [&v](const Videovorlagedaten &x) { return x.kennung == v.videovorlage; }))
        v.videovorlage.clear(); // Verweis auf eine fehlende Vorlage: Auslieferungszustand
    v.assistentProtokoll.clear();
    for (const auto &e : o["assistentProtokoll"].toArray()) {
        const QJsonObject x = e.toObject();
        v.assistentProtokoll.push_back({s(x["zeitpunkt"]), s(x["bereich"]), s(x["aktion"]), s(x["text"])});
    }
    return true;
}

bool ausJson(const QJsonObject &o, Veranstaltung &v, QString *fehler)
{
    if (!ausJsonOhneFassung(o, v, fehler))
        return false;
    // Alte Dateien ohne Feld: Fassung aus dem Veranstaltungsdatum (erster Tag,
    // sonst frühestes Turnier, sonst neueste Fassung).
    const auto r = o["regelwerk"].toObject();
    v.regelwerk.tso = s(r["tso"]);
    v.regelwerk.wdsf = s(r["wdsf"]);
    if (v.regelwerk.wdsf == "unversioniert") // Platzhalter bis 2026-12-19
        v.regelwerk.wdsf.clear();
    v.regelwerk.tsoPruefsumme = s(r["tsoPruefsumme"]);
    v.regelwerk.wdsfPruefsumme = s(r["wdsfPruefsumme"]);
    v.regelwerk.taf = s(r["taf"]);
    v.regelwerk.tafPruefsumme = s(r["tafPruefsumme"]);
    for (const Verband verband : kVerbaende)
        eingebetteteFassung(r, verband, v.regelwerk);
    // Frühere Dateien konnten für 2025/26 nur die mitgelieferte Fassung 2027 speichern.
    constexpr auto alteWdsf2027 = "817c6e78a0e8550707dc9051abf7e6fb78dc64a6426a28bd62875571aa60378c";
    const std::string datum = bezugsdatum(v);
    if (v.regelwerk.wdsf == "2027" && v.regelwerk.wdsfInhalt.empty()
        && (v.regelwerk.wdsfPruefsumme.empty() || v.regelwerk.wdsfPruefsumme == alteWdsf2027)
        && datum >= "2025-01-01" && datum < "2027-01-01") {
        v.regelwerk.wdsf.clear();
        v.regelwerk.wdsfPruefsumme.clear();
    }
    belegeRegelwerkVor(v);
    // Altdatei (Format 1/2): Phase und Schnappschuss je Runde aus der heutigen
    // Ableitung bzw. dem Regelwerk der Veranstaltung ergänzen (Regel-Engine-
    // Entwurf 4.4, Schritt 6; kern/phasenstand.h). Format 3 bleibt, wie gelesen.
    if (o["format"].toInt() < 3)
        ergaenzePhasenstand(v);
    return true;
}

QString mitPlattenursache(const QString &pfad, const QString &fehler)
{
    const QString w = plattenWarnung(pfad);
    return w.isEmpty() ? fehler : fehler + u' ' + w;
}

std::function<qint64(const QString &)> &freierPlatzErsatz()
{
    static std::function<qint64(const QString &)> ersatz;
    return ersatz;
}

QByteArray ohneKennwortPruefwert(const QByteArray &datei)
{
    QJsonObject o = QJsonDocument::fromJson(datei).object();
    if (!o.contains(QLatin1String("chairKennwort")))
        return datei;
    o.remove(QLatin1String("chairKennwort"));
    return QJsonDocument(o).toJson();
}

QString plattenWarnung(const QString &pfad)
{
    const QString ordner = QFileInfo(pfad).absolutePath();
    const qint64 frei = freierPlatzErsatz() ? freierPlatzErsatz()(ordner) : QStorageInfo(ordner).bytesAvailable();
    if (frei < 0 || frei >= kPlatzWarngrenze)
        return {};
    return QSATZ("Die Platte ist fast voll: nur noch %1 MB frei.").arg(frei / (1024 * 1024));
}

void nurFuerBesitzer(QFileDevice &f)
{
#ifndef Q_OS_WIN // unter Windows regelt das der Benutzerordner
    // Fehlschläge (FAT-Stick) sind kein Grund, nicht zu speichern.
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#else
    Q_UNUSED(f)
#endif
}

bool speichere(const Veranstaltung &v, const QString &pfad, QString *fehler, QByteArray *geschrieben)
{
    QSaveFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) {
        setzeFehler(fehler, mitPlattenursache(pfad, datei.errorString()));
        return false;
    }
    nurFuerBesitzer(datei);
    const QByteArray inhalt = QJsonDocument(nachJson(v)).toJson(QJsonDocument::Indented);
    datei.write(inhalt);
    if (!datei.commit()) {
        setzeFehler(fehler, mitPlattenursache(pfad, datei.errorString()));
        return false;
    }
    if (geschrieben)
        *geschrieben = inhalt;
    return true;
}

static std::optional<QJsonObject> liesObjekt(const QString &pfad, QString *fehler)
{
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) {
        setzeFehler(fehler, datei.errorString());
        return {};
    }
    const auto doc = QJsonDocument::fromJson(datei.readAll());
    if (!doc.isObject()) { // leer, abgeschnitten oder etwas anderes
        const QString name = QFileInfo(pfad).fileName(), ordner = sicherungsordner(pfad);
        setzeFehler(fehler, QFileInfo::exists(ordner) ? QSATZ("„%1“ ist leer oder beschädigt. Sicherungen davon liegen im Ordner „%2“.").arg(name, QFileInfo(ordner).fileName())
                                                      : QSATZ("„%1“ ist leer oder beschädigt.").arg(name));
        return {};
    }
    return doc.object();
}

bool ausDatei(const QJsonObject &o, Veranstaltung &v, QString *fehler)
{
    return pruefeAufbau(o, fehler) && !starterlisteFehlt(o, fehler) && ausJson(o, v, fehler);
}

bool lade(const QString &pfad, Veranstaltung &v, QString *fehler)
{
    const auto o = liesObjekt(pfad, fehler);
    return o && ausDatei(*o, v, fehler);
}

bool ladeKopf(const QString &pfad, Veranstaltungskopf &k, QString *fehler)
{
    const auto o = liesObjekt(pfad, fehler);
    if (!o)
        return false;
    k.neueresFormat = (*o)["format"].toInt() > kFormatHoechstens;
    if (!pruefeAufbau(*o, fehler) || starterlisteFehlt(*o, fehler))
        return false;
    k.kennung = (*o)["kennung"].toString();
    k.titel = (*o)["titel"].toString();
    k.datumVon = (*o)["datumVon"].toString();
    k.datumBis = (*o)["datumBis"].toString();
    k.ort = (*o)["turnierstaette"]["ort"].toString();
    k.turniere = static_cast<int>((*o)["turniere"].toArray().size());
    return true;
}

bool ladeAufstiegstabelle(const QByteArray &daten, Aufstiegstabelle &t, QString *fehler)
{
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(daten, &pe);
    if (!doc.isObject()) {
        setzeFehler(fehler, pe.errorString());
        return false;
    }
    const auto o = doc.object();
    t = {};
    t.stand = s(o["stand"]);
    t.gueltigBis = s(o["gueltigBis"]);
    t.fassung = s(o["fassung"]);
    t.klassenfolge = texte(o["klassenfolge"]);
    t.klassenOhnePunkte = texte(o["klassenOhnePunkte"]);
    t.punkteHoechstens = o["punkteHoechstens"].toInt(20);
    const auto rang = o["turnierrang"].toObject();
    t.ersterOrdnung = texte(rang["I"]);
    t.zweiterOrdnung = texte(rang["II"]);
    for (const auto &e : o["regeln"].toArray()) {
        const auto j = e.toObject();
        t.regeln.push_back({s(j["startgruppe"]), s(j["turnierart"]), s(j["inKlasse"]), j["platzierungen"].toInt(),
                            j["bisPlatz"].toInt(), j["punkte"].toInt()});
    }
    if (t.regeln.empty() || t.klassenfolge.empty()) {
        setzeFehler(fehler, QSATZ("Aufstiegstabelle ohne Regeln oder Klassenfolge"));
        return false;
    }
    return true;
}

} // namespace tz
