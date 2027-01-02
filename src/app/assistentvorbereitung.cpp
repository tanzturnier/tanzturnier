#include "assistentvorbereitung.h"

#include "anzeigenamen.h"
#include "assistent/schema.h"
#include "assistentdiagnose.h"
#include "assistentschutz.h"
#include "assistentsperre.h"
#include "daten/speicher.h"
#include "diagnose/flugschreiber.h"
#include "kern/ablauf.h"
#include "kern/kombiniert.h"
#include "kern/planregeln.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"
#include "seiten.h"

#include <QCoreApplication>
#include <QDate>
#include <QJsonArray>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTime>

#include <algorithm>

namespace tz {

namespace {

QString tr(const char *t) { return QCoreApplication::translate("tz", t); }
QString q(const std::string &s) { return QString::fromStdString(s); }

const QString kVorhanden = QStringLiteral("vorhanden-");
const QString kWeg = QStringLiteral("[ausgeblendet]");
constexpr int kEintraegeHoechstens = 200;

QString bezug(int id) { return kVorhanden + QString::number(id); }
int vorhanden(const QString &s) { return s.startsWith(kVorhanden) ? s.mid(kVorhanden.size()).toInt() : 0; }

bool istTag(const QString &s) { return s.size() == 10 && QDate::fromString(s, Qt::ISODate).isValid(); }
bool istUhrzeit(const QString &s)
{
    static const QRegularExpression u(QStringLiteral("^([01]\\d|2[0-3]):[0-5]\\d$"));
    return u.match(s).hasMatch();
}
QString uhr(const std::string &iso) { return iso.size() >= 16 ? q(iso.substr(11, 5)) : QString(); }
QString tagtext(const QString &iso) { return QDate::fromString(iso, Qt::ISODate).toString(QStringLiteral("dd.MM.yyyy")); }

QJsonObject text(int min, int max, const char *zweck) { return {{"type", "string"}, {"minLength", min}, {"maxLength", max}, {"description", zweck}}; }
QJsonObject zahl(const char *art, double min, double max, const char *zweck) { return {{"type", art}, {"minimum", min}, {"maximum", max}, {"description", zweck}}; }
QJsonObject liste(const QJsonObject &je, int max, const char *zweck) { return {{"type", "array"}, {"maxItems", max}, {"items", je}, {"description", zweck}}; }
QJsonObject objekt(const QJsonObject &felder, const QJsonArray &pflicht) { return {{"type", "object"}, {"properties", felder}, {"required", pflicht}, {"additionalProperties", false}}; }

// Regelwerk zur Turnierform: Die Formen der WDSF beginnen mit „WDSF“, daran erkennt es auch der Kern.
Verband verbandDerForm(const QString &form)
{
    Turnier t;
    t.turnierform = form.toStdString();
    return verbandDesTurniers(t);
}

QStringList namen(const std::vector<std::string> &l)
{
    QStringList a;
    for (const std::string &x : l)
        a << q(x);
    return a;
}
// Werte des Regelwerks für den Assistenten: aus eigenen Regeldateien nur, was auch in einer mitgelieferten steht.
QStringList hinaus(const QStringList &l)
{
    QStringList a;
    for (const QString &x : l)
        if (bekannterBegriff(x))
            a << x;
    return a;
}

struct Fehlerliste {
    Vorbereitungsprobe &p;
    void form(const QString &wo, const QString &t)
    {
        p.formfehler = true;
        p.fehler << wo + QStringLiteral(": ") + t;
        p.fehlerAssistent << p.fehler.last();
    }
    void stand(const QString &t) { stand(t, t); }
    void stand(const QString &mensch, const QString &assistent) { p.fehler << mensch, p.fehlerAssistent << assistent; }
};

void unbekannt(Fehlerliste &f, const QString &wo, const char *feld, const QStringList &erlaubt)
{
    const QStringList e = hinaus(erlaubt);
    f.form(wo, QStringLiteral("%1 gibt es im geltenden Regelwerk nicht. Erlaubt: %2. Passt nichts davon, das Turnier weglassen und unter offene_fragen nennen.")
                   .arg(QLatin1String(feld), e.isEmpty() ? QStringLiteral("nichts, das Feld bleibt leer") : e.join(QStringLiteral(", "))));
}

QString turnierwer(const Veranstaltung &v, int id)
{
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        if (v.turniere[i].id == id)
            return anzeigeTitel(v.turniere[i], static_cast<int>(i));
    return {};
}
QString flaechenwer(const Veranstaltung &v, int id)
{
    const Flaeche *f = findeFlaeche(v, id);
    return f ? q(f->kuerzel) : tr("ohne Fläche");
}

bool eingeplant(const Zeitplan &z, int turnierId)
{
    return std::any_of(z.tage.begin(), z.tage.end(), [&](const Zeitplantag &t) {
        return std::any_of(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &p) { return p.turnierId == turnierId; });
    });
}

// Ganze Turniere und Blöcke einer Fläche mit Beginn und Ende, in der Reihenfolge des Plans.
QList<Vorbereitungszeile> zeilen(const Veranstaltung &v, const Zeitplantag &t, const Zeitplanrechnung &r, const std::function<bool(int)> &nimm)
{
    QList<Vorbereitungszeile> l;
    QMap<int, qsizetype> wo; // Turnier → Zeile
    for (const Zeitplanposition &p : t.positionen) {
        const Planzeit *z = r.zeit(p.id);
        if (!nimm(p.id) || !z)
            continue;
        if (p.art == Positionsart::FreierBlock) {
            // Die Pausen zwischen den Runden eines Turniers gehören zu ihm.
            const auto dieses = std::find_if(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &y) { return y.id == p.id; });
            const auto naechste = std::find_if(dieses, t.positionen.end(), [](const Zeitplanposition &y) { return y.art != Positionsart::FreierBlock; });
            if (p.startetVonSelbst && (p.titel == "Pause" || p.titel == "Umziehpause") && p.nichtVor.empty() && naechste != t.positionen.end() && wo.contains(naechste->turnierId))
                continue;
            l << Vorbereitungszeile{{}, q(p.titel), {}, 0, false, z->start, z->ende};
            continue;
        }
        if (!wo.contains(p.turnierId)) {
            wo[p.turnierId] = l.size();
            l << Vorbereitungszeile{bezug(p.turnierId), turnierwer(v, p.turnierId), {}, z->vorlaeufig ? 0 : z->paare, z->erwartet, z->start, z->ende};
        }
        Vorbereitungszeile &x = l[wo[p.turnierId]];
        x.ende = z->ende;
        const QString name = p.art == Positionsart::Siegerehrung ? tr("Siegerehrung") : anzeigePlanrunde(v, p.turnierId, p.runde, z->generalLook);
        x.runden += (x.runden.isEmpty() ? QString() : QStringLiteral(", ")) + name;
    }
    return l;
}

std::string endeDes(const Zeitplantag &t, const Zeitplanrechnung &r)
{
    std::string e;
    for (const Zeitplanposition &p : t.positionen)
        if (const Planzeit *z = r.zeit(p.id))
            e = std::max(e, z->ende);
    return e;
}

} // namespace

int Vorbereitungsprobe::zahl(Vorbereitungsbefund::Art a) const
{
    return static_cast<int>(std::count_if(befunde.begin(), befunde.end(), [a](const Vorbereitungsbefund &b) { return b.art == a; }));
}

bool unberuehrbar(const Turnier &t)
{
    return !t.runden.empty() || t.ablauf.schritt > Ablaufschritt::Pruefung || turnierstand(t).zustand != Turnierzustand::NichtBegonnen;
}

QJsonObject vorbereitungsfelder()
{
    static const QJsonObject o{
        {"flaechen", liste(objekt({{"kuerzel", text(1, 20, "kurzer Name, etwa „A“ oder „Saal 1“; darauf beziehen sich turniere und zeitplan")},
                                   {"belag", text(1, 40, "etwa „Parkett“")},
                                   {"laenge", zahl("number", 1, 200, "Meter")},
                                   {"breite", zahl("number", 1, 200, "Meter")},
                                   {"max_paare", zahl("integer", 1, 100, "so viele Paare tanzen höchstens zugleich")}},
                                  {"kuerzel"}),
                           10, "nur Flächen, die es in der Veranstaltung noch nicht gibt")},
        {"turniere", liste(objekt({{"kennung", text(1, 20, "frei gewählt, eindeutig im Vorschlag, etwa „t1“")},
                                   {"titel", text(1, 100, "nur, wenn die Ausschreibung einen eigenen Namen nennt, etwa „Maipokal“; ohne: Startgruppe, Klasse und Turnierart. Keine Personennamen")},
                                   {"wettbewerbsart", text(1, 60, "nach vorbereitung_regeln, etwa „Einzel“")},
                                   {"turnierform", text(1, 60, "Kürzel nach vorbereitung_regeln, etwa „OT“; Formen der WDSF beginnen mit „WDSF“")},
                                   {"startgruppe", text(1, 60, "genau wie im Regelwerk, etwa „Hauptgruppe“; Unbekanntes weist den ganzen Vorschlag ab. Fasst die Ausschreibung Gruppen zusammen (etwa „Kinder I/II“), nicht selbst aufteilen, sondern weglassen und unter offene_fragen nennen")},
                                   {"startklasse", text(1, 60, "etwa „B“; weglassen, wenn die Wettbewerbsart keine kennt")},
                                   {"turnierart", text(1, 60, "etwa „Standard“")},
                                   {"taenze", liste(text(1, 60, "Name nach vorbereitung_regeln"), 20, "nur bei Abweichung von den Tänzen des Regelwerks")},
                                   {"datum", text(10, 10, "JJJJ-MM-TT")},
                                   {"beginn", text(5, 5, "HH:MM, angekündigter Beginn; weglassen, wenn die Ausschreibung keinen nennt")},
                                   {"flaeche", text(1, 20, "Kürzel einer neuen Fläche oder „vorhanden-2“ aus vorbereitung_stand")},
                                   {"erwartete_paare", zahl("integer", 2, 500, "Zahl für den Zeitplan, bis Meldungen da sind; bei einer Spanne die obere. Nur, wenn der Anwender oder die Ausschreibung sie nennt; nicht schätzen, ohne es unter "
                                                                              "offene_fragen zu sagen")},
                                   {"zulassung", text(1, 60, "etwa „offen“ oder „nur Landesverband“, wenn genannt")}},
                                  {"kennung", "wettbewerbsart", "turnierform", "startgruppe", "turnierart", "datum"}),
                           60, "neue Turniere")},
        {"zeitplan", liste(objekt({{"tag", text(10, 10, "JJJJ-MM-TT")},
                                   {"flaeche", text(1, 20, "Kürzel einer neuen Fläche oder „vorhanden-2“; weglassen = ohne Fläche")},
                                   {"beginn", text(5, 5, "HH:MM, Beginn des ersten Eintrags")},
                                   {"eintraege", liste(objekt({{"turnier", text(1, 20, "kennung eines neuen Turniers oder „vorhanden-7“ aus vorbereitung_stand: alle Runden mit Pausen und Siegerehrung")},
                                                              {"block", text(1, 60, "statt turnier: freier Block, etwa „Eintanzen“, „Mittagspause“, „Show“")},
                                                              {"minuten", zahl("integer", 1, 600, "Dauer, nur bei block")},
                                                              {"nicht_vor", text(5, 5, "HH:MM, frühester Beginn, nur bei block; ein Turnier beginnt nicht vor seinem beginn")}},
                                                             {}),
                                                      100, "in der Reihenfolge des Ablaufs")}},
                                  {"tag", "eintraege"}),
                           40, "je Tag und Fläche ein Eintrag; wird hinten an einen vorhandenen Plan angehängt")},
        {"offene_fragen", liste(text(3, 300, "ein Satz für den Anwender"), 30, "was in der Ausschreibung fehlt, unklar ist oder angenommen wurde; nicht raten, sondern hier nennen")}};
    return o;
}

namespace {

using Befundart = Vorbereitungsbefund::Art;

struct Sammlung {
    QStringList wo, wer;
    void operator<<(const QPair<QString, QString> &x) { wo << x.first, wer << x.second; }
};

// Zwischenstand, während der Vorschlag auf der Kopie entsteht. Die Schritte sind freie Funktionen:
// In Methoden ordnete lupdate ihre Texte der Klasse zu statt dem Kontext `tz`.
struct Vorschlagsbau {
    const Veranstaltung &v; // wie sie ist
    Vorbereitungsprobe &p;
    Veranstaltung &n; // p.danach, die Kopie
    Fehlerliste f;
    QMap<QString, int> flaeche; // Bezug → Kennung
    QMap<QString, int> turnier; // Schlüssel → Kennung
    QDate von, bis;
    bool dtv = false;
    Sammlung ohneBeginn, ohnePaare, ohneFlaeche; // gesammelt: je Turnier ein Satz wäre bei zwanzig Turnieren unlesbar
    QSet<int> geplant;
    void sage(Befundart art, const QString &wo, const QString &wer, const QString &text, const QString &fundstelle = {}) { p.befunde << Vorbereitungsbefund{art, wo, wer, text, {}, fundstelle, false}; }
};

// Ein neues Turnier auf dem Weg in die Kopie.
struct Turnierangaben {
    QString schluessel, ort; // „t1“ und „turniere[0] (t1)“
    QJsonObject o;
    Verband verband;
    const Regelwerk &regeln;
    const Wettbewerbsart &wa;
    std::string gruppe, klasse, art;
    std::vector<std::string> soll; // Tänze nach dem Regelwerk
};

// Aufbau der Eingabe, bevor die Kopie entsteht.
bool formStimmt(Vorbereitungsprobe &p, const QJsonObject &inhalt)
{
    Fehlerliste f{p};
    // Auch beim Übernehmen: Die Vorschlagsdatei kann verändert sein.
    if (const QString x = assistent::schemafehler(objekt(vorbereitungsfelder(), {}), inhalt); !x.isEmpty()) {
        p.formfehler = true;
        p.fehler << x;
        p.fehlerAssistent << x;
        return false;
    }
    const QJsonArray plan = inhalt["zeitplan"].toArray();
    // Gerechnet wird im Oberflächen-Faden: begrenzen, was ein Aufruf kosten kann.
    if (qsizetype alle = 0; std::for_each(plan.begin(), plan.end(), [&alle](const QJsonValue &x) { alle += x["eintraege"].toArray().size(); }), alle > kEintraegeHoechstens) {
        f.form(QStringLiteral("zeitplan"), QStringLiteral("höchstens %1 eintraege insgesamt.").arg(kEintraegeHoechstens));
        return false;
    }
    if (inhalt["flaechen"].toArray().isEmpty() && inhalt["turniere"].toArray().isEmpty() && plan.isEmpty()) {
        f.form(QStringLiteral("Eingabe"), QStringLiteral("Der Vorschlag ist leer. Er braucht turniere, flaechen oder zeitplan."));
        return false;
    }
    return true;
}

// --- Flächen ---
void legeFlaecheAn(Vorschlagsbau &b, const QJsonObject &o, const QString &wo)
{
    const QString k = saubererText(o["kuerzel"].toString(), 20);
    if (k.isEmpty() || k.startsWith(kVorhanden) || b.flaeche.contains(k)) {
        b.f.form(wo, QStringLiteral("kuerzel ist leer, doppelt oder beginnt mit „vorhanden-“."));
        return;
    }
    if (o.contains(QLatin1String("laenge")) != o.contains(QLatin1String("breite")))
        b.f.form(wo, QStringLiteral("laenge und breite nur zusammen."));
    Flaeche x;
    x.id = naechsteId(b.n.flaechen);
    x.kuerzel = k.toStdString();
    x.belag = saubererText(o["belag"].toString(), 40).toStdString();
    x.laenge = o["laenge"].toDouble();
    x.breite = o["breite"].toDouble();
    x.maxPaare = o["max_paare"].toInt();
    if (std::any_of(b.v.flaechen.begin(), b.v.flaechen.end(), [&](const Flaeche &y) { return y.kuerzel == x.kuerzel; }))
        b.p.befunde << Vorbereitungsbefund{Befundart::Unklar, k, k, tr("Eine Fläche mit diesem Kürzel gibt es schon. Der Vorschlag legt eine zweite an."), {}, {}, true}; // dem Assistenten nicht: freier Text
    b.flaeche[k] = x.id;
    b.p.neueFlaechen << x.id;
    b.n.flaechen.push_back(x);
}

// Kennung zu einem Bezug aus dem Vorschlag; 0 heißt: unbekannt und vermerkt.
int flaecheZu(Vorschlagsbau &b, const QString &bezeichnung, const QString &ort)
{
    if (const auto it = b.flaeche.constFind(bezeichnung); it != b.flaeche.constEnd())
        return *it;
    if (vorhanden(bezeichnung))
        b.f.stand(tr("Eine Fläche, auf die sich der Vorschlag bezieht, gibt es nicht mehr."));
    else
        b.f.form(ort, QStringLiteral("flaeche ist weder unter flaechen angelegt noch in vorbereitung_stand genannt."));
    return 0;
}

// --- Turniere ---
void pruefeBegriffe(Vorschlagsbau &b, const Turnierangaben &a)
{
    QStringList formen, arten;
    for (const Turnierform &x : a.wa.turnierformen)
        formen << q(x.kuerzel);
    for (const Turnierart &x : a.wa.turnierarten)
        arten << q(x.name);
    if (!formen.contains(a.o["turnierform"].toString()))
        unbekannt(b.f, a.ort, "turnierform", formen);
    if (!namen(a.wa.startgruppen).contains(q(a.gruppe)))
        unbekannt(b.f, a.ort, "startgruppe", namen(a.wa.startgruppen));
    if (!a.klasse.empty() && !namen(a.wa.startklassen).contains(q(a.klasse)))
        unbekannt(b.f, a.ort, "startklasse", namen(a.wa.startklassen));
    if (!arten.contains(q(a.art)))
        unbekannt(b.f, a.ort, "turnierart", arten);
}

void setzeTaenze(Vorschlagsbau &b, const Turnierangaben &a, Turnier &t)
{
    if (!a.o.contains(QLatin1String("taenze"))) {
        t.taenze = a.soll;
        return;
    }
    const Turnierart *ta = a.wa.turnierart(a.art);
    for (const QJsonValue &x : a.o["taenze"].toArray()) {
        const std::string tanz = x.toString().toStdString();
        if (ta && std::find(ta->taenze.begin(), ta->taenze.end(), tanz) == ta->taenze.end())
            b.f.form(a.ort, QStringLiteral("taenze: Einen der Tänze kennt das Regelwerk in dieser Turnierart nicht. Erlaubt: %1.").arg(hinaus(namen(ta->taenze)).join(QStringLiteral(", "))));
        if (std::find(t.taenze.begin(), t.taenze.end(), tanz) != t.taenze.end())
            b.f.form(a.ort, QStringLiteral("taenze: Ein Tanz steht doppelt."));
        t.taenze.push_back(tanz);
    }
    if (t.taenze.empty())
        b.f.form(a.ort, QStringLiteral("taenze ist leer; weglassen heißt: nach dem Regelwerk."));
}

// Begriffe, Termin, Fläche und Tänze; false heißt: mindestens ein Fehler kam dazu.
bool pruefeAngaben(Vorschlagsbau &b, const Turnierangaben &a, Turnier &t)
{
    const qsizetype bisher = b.p.fehler.size();
    pruefeBegriffe(b, a);
    if (!istTag(a.o["datum"].toString()))
        b.f.form(a.ort, QStringLiteral("datum ist kein Tag in der Form JJJJ-MM-TT."));
    if (a.o.contains(QLatin1String("beginn")) && !istUhrzeit(a.o["beginn"].toString()))
        b.f.form(a.ort, QStringLiteral("beginn ist keine Uhrzeit in der Form HH:MM."));
    if (a.o.contains(QLatin1String("flaeche")))
        t.flaecheId = flaecheZu(b, a.o["flaeche"].toString(), a.ort);
    else if (b.n.flaechen.size() == 1)
        t.flaecheId = b.n.flaechen.front().id; // die einzige, wie bei „Neues Turnier“
    setzeTaenze(b, a, t);
    return b.p.fehler.size() == bisher;
}

void uebernimmAngaben(const Turnierangaben &a, Turnier &t)
{
    t.titel = saubererText(a.o["titel"].toString(), 100).toStdString();
    t.wettbewerbsart = a.wa.name;
    t.turnierform = a.o["turnierform"].toString().toStdString();
    t.startgruppe = a.gruppe;
    t.startklasse = a.klasse;
    t.turnierart = a.art;
    t.datum = a.o["datum"].toString().toStdString();
    t.uhrzeit = a.o["beginn"].toString().toStdString();
    t.zulassung = saubererText(a.o["zulassung"].toString(), 60).toStdString();
    t.erwartetePaare = a.o["erwartete_paare"].toInt();
}

// Liefert, ob in dieser Klasse ein einzelner Tanz ausgetragen wird.
bool pruefeKlasseUndTaenze(Vorschlagsbau &b, const Turnierangaben &a, const Turnier &t, const QString &wer)
{
    const QString &k = a.schluessel;
    const QString tso = a.verband == Verband::DTV && a.wa.name == "Einzel" && !a.regeln.eigen() ? QStringLiteral("TSO ") : QString(); // Teil F I gilt nur dafür
    if (!a.klasse.empty() && !a.wa.klasseZulaessig(a.gruppe, a.klasse))
        b.sage(Befundart::Verstoss, k, wer, tr("Die Klasse %1 gibt es in der Startgruppe %2 nach dem Regelwerk nicht.").arg(q(a.klasse), q(a.gruppe)), tso.isEmpty() ? tso : tso + QStringLiteral("F I 2.1"));
    if (a.klasse.empty() && !a.wa.startklassen.empty())
        b.sage(Befundart::Unklar, k, wer, tr("Die Startklasse fehlt."));
    // Veranstaltungen von vor Revision 2 (TSO 2026) und 6 (TSO 2027) tragen Regeldaten ohne `anzahl`: Dort gälten für E alle Tänze.
    const int anzahl = a.wa.tanzanzahl(a.art, a.klasse, a.gruppe);
    const bool einTanz = anzahl == 1 || (anzahl == 0 && !tso.isEmpty() && a.klasse == "E");
    const bool regelgerecht = einTanz ? t.taenze.size() == 1 && std::find(a.soll.begin(), a.soll.end(), t.taenze.front()) != a.soll.end() : a.wa.taenzeRegelgerecht(t.taenze, a.art, a.klasse, a.gruppe);
    if (einTanz && t.taenze.size() != 1)
        b.sage(Befundart::Unklar, k, wer, tr("In der Klasse E wird ein einzelner Tanz ausgetragen. Welcher, geht aus dem Vorschlag nicht hervor."), tso + QStringLiteral("F I 3.2"));
    else if (!a.soll.empty() && !regelgerecht)
        b.p.befunde << Vorbereitungsbefund{Befundart::Verstoss, k, wer, tr("Die Tänze weichen vom Regelwerk ab. Vorgesehen: %1.").arg(namen(a.soll).join(QStringLiteral(", "))),
                                           tr("Die Tänze weichen vom Regelwerk ab. Vorgesehen: %1.").arg(hinaus(namen(a.soll)).join(QStringLiteral(", "))), tso.isEmpty() ? tso : tso + QStringLiteral("F I 3.2"), false};
    return einTanz;
}

// Angezeigt wird überall der Titel; nennt er eine andere Gruppe oder Klasse, führt er in die Irre.
bool titelWiderspricht(const QString &titel, const Turnierangaben &a)
{
    if (titel.isEmpty())
        return false;
    QString gefunden;
    for (const std::string &g : a.wa.startgruppen)
        if (q(g).size() > gefunden.size() && QRegularExpression(QStringLiteral("\\b%1\\b(?! ?(I|V)+\\b)").arg(QRegularExpression::escape(q(g)))).match(titel).hasMatch())
            gefunden = q(g);
    if (gefunden.isEmpty())
        return false;
    QString andere;
    if (const auto m = QRegularExpression(QRegularExpression::escape(gefunden) + QStringLiteral(" ([A-Z])\\b")).match(titel); m.hasMatch())
        andere = m.captured(1);
    return gefunden != q(a.gruppe) || (!andere.isEmpty() && andere != q(a.klasse));
}

void pruefeDoppelt(Vorschlagsbau &b, const QString &k, const Turnier &t, const QString &wer, bool einTanz)
{
    const auto gleich = [&](const Turnier &x) {
        return x.id != t.id && x.ablauf.zustand != Ablaufzustand::Ausgefallen && x.wettbewerbsart == t.wettbewerbsart && x.startgruppe == t.startgruppe && x.startklasse == t.startklasse && x.turnierart == t.turnierart
               && x.datum == t.datum && (!einTanz || x.taenze == t.taenze);
    };
    const auto x = std::find_if(b.n.turniere.begin(), b.n.turniere.end(), gleich);
    if (x == b.n.turniere.end())
        return;
    const bool alt = std::any_of(b.v.turniere.begin(), b.v.turniere.end(), [&](const Turnier &y) { return y.id == x->id; });
    if (alt)
        b.p.rueckfragen << tr("Ein Turnier „%1“ gibt es an diesem Tag schon. Danach stünde es zweimal da.").arg(wer);
    b.sage(Befundart::Unklar, k, wer, alt ? tr("Ein Turnier mit derselben Startgruppe, Klasse und Turnierart gibt es an diesem Tag schon.") : tr("Dieses Turnier steht zweimal im Vorschlag."));
}

void beurteileTurnier(Vorschlagsbau &b, const Turnierangaben &a, const Turnier &t)
{
    const QString &k = a.schluessel;
    const QString wer = turnierwer(b.n, t.id);
    const bool einTanz = pruefeKlasseUndTaenze(b, a, t, wer);
    if (titelWiderspricht(q(t.titel), a))
        b.sage(Befundart::Unklar, k, wer, tr("Der eigene Titel nennt eine andere Startgruppe oder Klasse als das Turnier."));
    const QDate d = QDate::fromString(q(t.datum), Qt::ISODate);
    if (b.von.isValid() && (d < b.von || (b.bis.isValid() && d > b.bis)))
        b.sage(Befundart::Unklar, k, wer, tr("Der %1 liegt außerhalb der Veranstaltung.").arg(tagtext(q(t.datum))));
    pruefeDoppelt(b, k, t, wer, einTanz);
    if (t.uhrzeit.empty())
        b.ohneBeginn << qMakePair(k, wer);
    if (!t.erwartetePaare)
        b.ohnePaare << qMakePair(k, wer);
    if (!t.flaecheId && b.n.flaechen.size() > 1)
        b.ohneFlaeche << qMakePair(k, wer);
}

void legeTurnierAn(Vorschlagsbau &b, const QJsonObject &o, const QString &wo, const std::string &jetzt)
{
    static const QRegularExpression form(QStringLiteral("^[A-Za-z0-9_-]+$"));
    const QString k = o["kennung"].toString();
    if (!form.match(k).hasMatch() || k.startsWith(kVorhanden) || b.turnier.contains(k)) {
        b.f.form(wo, QStringLiteral("kennung braucht Buchstaben, Ziffern, - oder _, eindeutig und nicht „vorhanden-“ am Anfang."));
        return;
    }
    Turnier t;
    t.id = naechsteId(b.n.turniere);
    b.turnier[k] = t.id; // auch mit Fehlern, sonst käme jeder im Zeitplan noch einmal
    const QString ort = QStringLiteral("%1 (%2)").arg(wo, k);
    const Verband verband = verbandDerForm(o["turnierform"].toString());
    const Regelwerk &regeln = regelnDerVeranstaltung(b.v, verband);
    const Wettbewerbsart *wa = regeln.wettbewerbsart(o["wettbewerbsart"].toString().toStdString());
    if (!wa) {
        QStringList l;
        for (const Wettbewerbsart &x : regeln.wettbewerbsarten)
            l << q(x.name);
        unbekannt(b.f, ort, "wettbewerbsart", l);
        return;
    }
    const std::string gruppe = o["startgruppe"].toString().toStdString(), klasse = o["startklasse"].toString().toStdString(), art = o["turnierart"].toString().toStdString();
    const Turnierangaben a{k, ort, o, verband, regeln, *wa, gruppe, klasse, art, wa->taenzeFuer(art, klasse, gruppe)};
    if (!pruefeAngaben(b, a, t))
        return;
    uebernimmAngaben(a, t);
    if (verbandDesTurniers(t) != verband) { // „WDSF …“ in der Zulassung stellte das Turnier auf ein anderes Regelwerk
        b.f.form(ort, QStringLiteral("zulassung darf nicht mit „WDSF“ beginnen; dafür gibt es die Turnierformen der WDSF."));
        return;
    }
    vermerkeAssistent(t, jetzt);
    b.dtv |= verband == Verband::DTV;
    b.n.turniere.push_back(t);
    b.p.neueTurniere << t.id;
    beurteileTurnier(b, a, t);
}

// --- Zeitplan: nur anhängen ---
const Zeitplantag *findeTag(const Zeitplan &z, const std::string &tag, int flaecheId)
{
    const auto t = std::find_if(z.tage.begin(), z.tage.end(), [&](const Zeitplantag &y) { return y.tag == tag && y.flaecheId == flaecheId; });
    return t == z.tage.end() ? nullptr : &*t;
}

// Legt den Plantag an, falls er fehlt. Ein vorhandener behält seinen Beginn.
void beginneTag(Vorschlagsbau &b, const QString &tag, int flaecheId, const std::string &beginn)
{
    Zeitplantag &z = zeitplantag(b.n.zeitplan, tag.toStdString(), flaecheId);
    const QString wer = tr("%1, Fläche %2").arg(tagtext(tag), flaechenwer(b.n, flaecheId));
    const bool leer = z.positionen.empty();
    if (const Zeitplantag *da = findeTag(b.v.zeitplan, z.tag, flaecheId); leer && da)
        b.p.leereTage.append(QJsonObject{{"tag", tag}, {"flaeche", flaecheId}, {"beginn", q(da->beginn)}});
    if (beginn.empty() || beginn == z.beginn)
        return;
    if (leer && z.beginn.empty())
        z.beginn = beginn;
    else if (leer)
        b.sage(Befundart::Hinweis, tag, wer, tr("Für diesen Tag ist schon ein Beginn eingetragen: %1 Uhr. Er bleibt.").arg(q(z.beginn)));
    else
        b.sage(Befundart::Hinweis, tag, wer, tr("Dort steht schon ein Plan. Der Vorschlag wird hinten angehängt, der Beginn des Tages bleibt."));
}

void planeBlock(Vorschlagsbau &b, const QJsonObject &e, const QString &hier, const std::string &tag, int flaecheId)
{
    Zeitplanposition x;
    x.art = Positionsart::FreierBlock;
    x.titel = saubererText(e["block"].toString(), 60).toStdString();
    x.dauer = e["minuten"].toInt() * 60;
    x.nichtVor = e["nicht_vor"].toString().toStdString();
    x.startetVonSelbst = x.endetVonSelbst = true;
    if (x.titel.empty() || x.dauer <= 0 || (!x.nichtVor.empty() && !istUhrzeit(q(x.nichtVor)))) {
        b.f.form(hier, QStringLiteral("block braucht einen Namen und minuten; nicht_vor in der Form HH:MM."));
        return;
    }
    if (!fuegePositionEin(b.n, x, tag, flaecheId, 0))
        b.f.stand(tr("Der Zeitplan lässt sich an dieser Stelle nicht ergänzen."));
}

// Vorhandene Turniere, die ein Vorschlag nicht anfasst; false mit vermerktem Fehler.
bool darfEinplanen(Vorschlagsbau &b, const Turnier &t, const QString &k, const QString &titel)
{
    const QString kurz = titel.isEmpty() ? k : titel;
    if (unberuehrbar(t)) {
        const QString s = tr("%1: Das Turnier ist ausgelost, läuft oder ist beendet. Seinen Zeitplan ändert ein Vorschlag nicht.");
        b.f.stand(s.arg(kurz), s.arg(k));
        return false;
    }
    if (eingeplant(b.v.zeitplan, t.id)) {
        const QString s = tr("%1: Das Turnier steht schon im Zeitplan. Ein Vorschlag stellt einen vorhandenen Plan nicht um.");
        b.f.stand(s.arg(kurz), s.arg(k));
        return false;
    }
    return true;
}

// Fläche des Turniers gegen die des Plans. Ein neues ohne Fläche bekommt die des Plans.
bool gleicheFlaecheAb(Vorschlagsbau &b, Turnier &t, bool alt, int flaecheId, const QString &k, const QString &titel, const QString &hier)
{
    if (t.flaecheId == flaecheId)
        return true;
    if (alt) {
        b.sage(Befundart::Hinweis, k, titel, tr("Beim Turnier ist eine andere oder keine Fläche eingetragen."));
        return true;
    }
    if (t.flaecheId == 0) {
        t.flaecheId = flaecheId;
        return true;
    }
    b.f.form(hier, QStringLiteral("Beim Turnier steht eine andere flaeche als hier."));
    return false;
}

void planeTurnier(Vorschlagsbau &b, const QJsonObject &e, const QString &hier, const std::string &tag, int flaecheId)
{
    if (e.contains(QLatin1String("minuten")) || e.contains(QLatin1String("nicht_vor"))) {
        b.f.form(hier, QStringLiteral("minuten und nicht_vor gehören zu block; die Dauer eines Turniers rechnet Tanzturnier."));
        return;
    }
    const QString k = e["turnier"].toString();
    const int alt = vorhanden(k), id = alt ? alt : b.turnier.value(k);
    if (!id) {
        b.f.form(hier, QStringLiteral("turnier ist keine kennung aus turniere und keine Kennung aus vorbereitung_stand."));
        return;
    }
    const auto t = std::find_if(b.n.turniere.begin(), b.n.turniere.end(), [id](const Turnier &x) { return x.id == id; });
    if (t == b.n.turniere.end()) {
        b.f.stand(tr("Ein Turnier, das der Vorschlag einplant, gibt es nicht mehr."));
        return;
    }
    const QString titel = turnierwer(b.n, id);
    if (b.geplant.contains(id)) {
        b.f.form(hier, QStringLiteral("Das Turnier steht zweimal im Zeitplan."));
        return;
    }
    b.geplant << id;
    if (alt && !darfEinplanen(b, *t, k, titel))
        return;
    if (!t->datum.empty() && t->datum != tag) {
        b.f.form(hier, QStringLiteral("Das Turnier hat ein anderes Datum als dieser Tag."));
        return;
    }
    if (!gleicheFlaecheAb(b, *t, alt != 0, flaecheId, k, titel, hier))
        return;
    if (!planeTurnierEin(b.n, id, tag, flaecheId))
        b.sage(Befundart::Unklar, k, titel,
               fuehrendesTurnier(b.n, *t) ? tr("Das Turnier wird in einem anderen mitgetanzt und hat keinen eigenen Platz im Zeitplan.")
                                          : tr("Nicht eingeplant: Für diese Zahl der Paare kennt das Regelwerk keine Rundenfolge."));
}

// Ein Eintrag aus `zeitplan`. Nach dem ersten Fehler wird nur noch geprüft, nichts mehr eingeplant.
void planeTag(Vorschlagsbau &b, const QJsonObject &o, const QString &wo, QSet<QString> &benutzt)
{
    const QString tag = o["tag"].toString(), fl = o["flaeche"].toString();
    if (!istTag(tag))
        b.f.form(wo, QStringLiteral("tag ist kein Tag in der Form JJJJ-MM-TT."));
    if (o.contains(QLatin1String("beginn")) && !istUhrzeit(o["beginn"].toString()))
        b.f.form(wo, QStringLiteral("beginn ist keine Uhrzeit in der Form HH:MM."));
    const int fid = !fl.isEmpty() ? flaecheZu(b, fl, wo) : b.n.flaechen.size() == 1 ? b.n.flaechen.front().id : 0;
    const QString stelle = tag + QLatin1Char(' ') + QString::number(fid);
    if (b.p.fehler.isEmpty() && benutzt.contains(stelle))
        b.f.form(wo, QStringLiteral("Tag und Fläche stehen schon in einem früheren Eintrag; dort zusammenfassen."));
    benutzt << stelle;
    const QJsonArray eintraege = o["eintraege"].toArray();
    if (eintraege.isEmpty())
        b.f.form(wo, QStringLiteral("eintraege ist leer."));
    if (!b.p.fehler.isEmpty())
        return;

    beginneTag(b, tag, fid, o["beginn"].toString().toStdString());
    for (qsizetype j = 0; j < eintraege.size(); ++j) {
        const QJsonObject e = eintraege.at(j).toObject();
        const QString hier = QStringLiteral("%1.eintraege[%2]").arg(wo).arg(j);
        const bool istTurnier = e.contains(QLatin1String("turnier"));
        if (istTurnier == e.contains(QLatin1String("block")))
            b.f.form(hier, QStringLiteral("genau eines von turnier und block."));
        else if (istTurnier)
            planeTurnier(b, e, hier, tag.toStdString(), fid);
        else
            planeBlock(b, e, hier, tag.toStdString(), fid);
    }
}

// Ein Tag, in dem doch nichts steht, bleibt nicht leer zurück; ein schon vorher leerer bleibt, wie er war.
void raeumeLeereTage(Vorschlagsbau &b)
{
    std::erase_if(b.n.zeitplan.tage, [&](const Zeitplantag &t) { return t.positionen.empty() && !findeTag(b.v.zeitplan, t.tag, t.flaecheId); });
    for (Zeitplantag &t : b.n.zeitplan.tage)
        if (const Zeitplantag *x = findeTag(b.v.zeitplan, t.tag, t.flaecheId); t.positionen.empty() && x)
            t.beginn = x->beginn;
}

// --- Gesammelte Lücken ---
void nenneLuecken(Vorschlagsbau &b, bool mitPlan, const std::string &heute)
{
    const auto gesammelt = [&b](const Sammlung &l, const QString &t) {
        if (!l.wo.isEmpty())
            b.sage(Befundart::Unklar, l.wo.join(QStringLiteral(", ")), l.wer.join(QStringLiteral(", ")), t);
    };
    gesammelt(b.ohneBeginn, tr("Der Beginn fehlt."));
    gesammelt(b.ohnePaare, tr("Die erwartete Zahl der Paare fehlt. Bis Meldungen da sind, rechnet der Zeitplan mit der kürzesten Rundenfolge."));
    gesammelt(b.ohneFlaeche, tr("Die Fläche fehlt."));
    Sammlung ungeplant;
    if (mitPlan)
        for (const int id : std::as_const(b.p.neueTurniere))
            if (!b.geplant.contains(id))
                ungeplant << qMakePair(b.turnier.key(id), turnierwer(b.n, id));
    gesammelt(ungeplant, tr("Steht nicht im Zeitplan."));
    if (std::any_of(b.n.turniere.begin(), b.n.turniere.end(), [&](const Turnier &t) { return b.p.neueTurniere.contains(t.id) && t.datum < heute; }))
        b.sage(Befundart::Hinweis, {}, {}, tr("Mindestens ein Turniertag liegt in der Vergangenheit."));
}

// Turniere kommen nur beim Anlegen einer Veranstaltung aus der ESV, nie nachträglich.
void nenneEsv(Vorschlagsbau &b)
{
    const QString s = b.v.esv.veranstaltung
                          ? tr("Diese Veranstaltung stammt aus der ESV, die neuen Turniere nicht. Für sie gibt es dort keine Startliste, und ihre Ergebnisse lassen sich nicht an die ESV senden. Steht ein Turnier in der ESV und fehlt hier, "
                               "legen Sie die Veranstaltung noch einmal aus der ESV an.")
                          : tr("Stehen diese Turniere in der ESV des DTV oder kommen sie noch dorthin, legen Sie stattdessen die ganze Veranstaltung mit „Aus der ESV …“ an. Nachträglich geht das nicht: Zu hier angelegten Turnieren gibt es keine "
                               "Startliste aus der ESV, und ihre Ergebnisse lassen sich nicht dorthin senden.");
    b.sage(Befundart::Hinweis, {}, {}, s);
    b.p.rueckfragen << s;
}

// --- Zeiten und Regeln ---
// Kennung für den Assistenten: die aus dem Vorschlag, sonst „vorhanden-3“.
QString schluesselZu(const Vorschlagsbau &b, int turnierId)
{
    const QString k = b.turnier.key(turnierId);
    return k.isEmpty() ? bezug(turnierId) : k;
}

// Vorhandene Turniere, die noch nicht im Zeitplan stehen, kennt die Planrechnung nicht.
void nenneUeberschneidungen(Vorschlagsbau &b, const Zeitplantag &t, const Vorbereitungstag &x)
{
    const auto betroffen = [&](const Turnier &y) {
        return t.flaecheId && y.flaecheId == t.flaecheId && y.datum == t.tag && istUhrzeit(q(y.uhrzeit)) && !eingeplant(b.n.zeitplan, y.id) && !fuehrendesTurnier(b.v, y) && y.ablauf.zustand != Ablaufzustand::Ausgefallen;
    };
    for (const Turnier &y : b.v.turniere) {
        if (!betroffen(y))
            continue;
        const std::string start = y.datum + "T" + y.uhrzeit;
        if (std::any_of(x.zeilen.cbegin(), x.zeilen.cend(), [&](const Vorbereitungszeile &z) { return !z.beginn.empty() && z.beginn.substr(0, 16) <= start && start < z.ende.substr(0, 16); }))
            b.sage(Befundart::Unklar, bezug(y.id), turnierwer(b.n, y.id), tr("Dieses vorhandene Turnier beginnt um %1 Uhr auf derselben Fläche. Der Vorschlag belegt sie dann schon.").arg(q(y.uhrzeit)));
    }
}

void zeigeTag(Vorschlagsbau &b, const Zeitplantag &t, const Zeitplanrechnung &r, const QSet<int> &neu)
{
    Vorbereitungstag x;
    x.zeilen = zeilen(b.n, t, r, [&](int id) { return neu.contains(id); });
    if (x.zeilen.isEmpty())
        return;
    for (Vorbereitungszeile &y : x.zeilen)
        if (!y.wo.isEmpty())
            y.wo = schluesselZu(b, vorhanden(y.wo));
    x.tag = q(t.tag);
    x.flaeche = flaechenwer(b.n, t.flaecheId);
    x.flaechenbezug = b.flaeche.key(t.flaecheId);
    x.ergaenzt = !neu.contains(t.positionen.front().id);
    x.beginn = x.zeilen.front().beginn;
    x.ende = endeDes(t, r);
    const QString wer = tr("%1, Fläche %2").arg(tagtext(x.tag), x.flaeche);
    if (x.ende.empty())
        b.sage(Befundart::Unklar, x.tag, wer, tr("Der Beginn des Tages fehlt, deshalb gibt es keine Uhrzeiten."));
    else if (x.ende.substr(0, 10) > t.tag)
        b.sage(Befundart::Unklar, x.tag, wer, tr("Der Plan reicht über Mitternacht, bis %1 Uhr.").arg(uhr(x.ende)));
    nenneUeberschneidungen(b, t, x);
    b.p.tage << x;
}

void nennePlanbefund(Vorschlagsbau &b, const Planbefund &x, const QString &fundstelle)
{
    const auto pos = findePosition(b.n.zeitplan, x.positionId);
    QString runde;
    if (pos && pos->art != Positionsart::FreierBlock)
        runde = pos->art == Positionsart::Siegerehrung ? tr("Siegerehrung") : anzeigePlanrunde(b.n, x.turnierId, pos->runde);
    QString wer;
    if (x.turnierId)
        wer = turnierwer(b.n, x.turnierId) + (runde.isEmpty() ? QString() : QStringLiteral(", ") + runde);
    else if (pos)
        wer = q(pos->titel);
    const QString satz1 = kernmeldungOhnePersonen(q(x.text));
    b.p.befunde << Vorbereitungsbefund{x.verstoss ? Befundart::Verstoss : Befundart::Hinweis, x.turnierId ? schluesselZu(b, x.turnierId) : QString(), wer, kernText(x.text),
                                       runde.isEmpty() ? satz1 : runde + QStringLiteral(": ") + satz1, fundstelle, satz1.startsWith(QStringLiteral("[Meldung ausgeblendet"))};
}

void rechneZeitplan(Vorschlagsbau &b)
{
    const QSet<int> neu(b.p.neuePositionen.cbegin(), b.p.neuePositionen.cend());
    const Zeitplanrechnung r = berechneZeitplan(b.n);
    for (const Zeitplantag &t : b.n.zeitplan.tage)
        zeigeTag(b, t, r, neu);
    // Reicht der Anhang in ein Turnier, dessen Verstoß schon vorher bestand, gehört er nicht zum Vorschlag.
    // „Nicht vor“ steht nur drin, weil das Turnier einen Beginn hat: beide Sätze sagen dasselbe.
    for (const Regelergebnis &e : pruefePlanregeln(b.n))
        for (const Planbefund &x : e.befunde)
            if (neu.contains(x.positionId))
                nennePlanbefund(b, x, kernText(e.fundstelle));
}

} // namespace

Vorbereitungsprobe pruefeVorbereitung(const Veranstaltung &v, const QJsonObject &inhalt, const std::string &jetzt)
{
    Vorbereitungsprobe p;
    if (!formStimmt(p, inhalt))
        return p;
    p.danach = v;
    Vorschlagsbau b{.v = v, .p = p, .n = p.danach, .f = {p}};
    for (const Flaeche &x : v.flaechen)
        b.flaeche[bezug(x.id)] = x.id;
    const QJsonArray flaechen = inhalt["flaechen"].toArray(), turniere = inhalt["turniere"].toArray(), plan = inhalt["zeitplan"].toArray();
    for (qsizetype i = 0; i < flaechen.size(); ++i)
        legeFlaecheAn(b, flaechen.at(i).toObject(), QStringLiteral("flaechen[%1]").arg(i));

    b.von = QDate::fromString(q(v.datumVon), Qt::ISODate);
    b.bis = QDate::fromString(q(v.datumBis.empty() ? v.datumVon : v.datumBis), Qt::ISODate);
    if (!turniere.isEmpty() && !b.von.isValid())
        b.sage(Befundart::Unklar, {}, {}, tr("Die Veranstaltung hat noch kein Datum. Tragen Sie es unter „Veranstaltung“ ein."));
    for (qsizetype i = 0; i < turniere.size(); ++i)
        legeTurnierAn(b, turniere.at(i).toObject(), QStringLiteral("turniere[%1]").arg(i), jetzt);
    if (!p.fehler.isEmpty())
        return p;

    const int abPosition = naechstePositionId(b.n.zeitplan);
    QSet<QString> benutzt;
    for (qsizetype i = 0; i < plan.size(); ++i)
        planeTag(b, plan.at(i).toObject(), QStringLiteral("zeitplan[%1]").arg(i), benutzt);
    if (!p.fehler.isEmpty())
        return p;
    raeumeLeereTage(b);
    for (const Zeitplantag &t : b.n.zeitplan.tage)
        for (const Zeitplanposition &x : t.positionen)
            if (x.id >= abPosition)
                p.neuePositionen << x.id;

    nenneLuecken(b, !plan.isEmpty(), jetzt.substr(0, 10));
    if (b.dtv)
        nenneEsv(b);
    if (p.neuePositionen.isEmpty())
        return p;
    rechneZeitplan(b);
    std::stable_sort(p.befunde.begin(), p.befunde.end(), [](const Vorbereitungsbefund &x, const Vorbereitungsbefund &y) { return x.art < y.art; });
    return p;
}

// --- Antworten an den Assistenten ----------------------------------------------------

namespace {

QJsonArray felder(const QStringList &l) { return QJsonArray::fromStringList(hinaus(l)); }
// Aus einer eigenen Regeldatei gehen nur bekannte Begriffe hinaus, aus einer mitgelieferten alle.
QJsonArray tanzliste(const std::vector<std::string> &l, bool eigen) { return eigen ? felder(namen(l)) : QJsonArray::fromStringList(namen(l)); }

QJsonArray turnierformen(const Wettbewerbsart &w, bool eigen)
{
    QJsonArray formen;
    for (const Turnierform &f : w.turnierformen)
        if (bekannterBegriff(q(f.kuerzel)))
            formen.append(eigen ? QJsonObject{{"kuerzel", q(f.kuerzel)}} : QJsonObject{{"kuerzel", q(f.kuerzel)}, {"name", q(f.name)}});
    return formen;
}

QJsonArray turnierarten(const Wettbewerbsart &w, bool eigen)
{
    QJsonArray arten;
    for (const Turnierart &a : w.turnierarten)
        if (bekannterBegriff(q(a.name)))
            arten.append(QJsonObject{{"name", q(a.name)}, {"taenze", tanzliste(a.taenze, eigen)}});
    return arten;
}

// Mehrere Einträge je Turnierart: alle Klassen der Gruppe.
QJsonObject klassenJeGruppe(const Wettbewerbsart &w)
{
    QJsonObject klassen;
    for (const Gruppenklassen &g : w.startklassenJeGruppe) {
        if (!bekannterBegriff(q(g.startgruppe)))
            continue;
        QJsonArray l = klassen[q(g.startgruppe)].toArray();
        for (const QJsonValue &k : felder(namen(g.klassen)))
            if (!l.contains(k))
                l.append(k);
        klassen[q(g.startgruppe)] = l;
    }
    return klassen;
}

QJsonArray wenigerTaenze(const Wettbewerbsart &w, bool eigen)
{
    QJsonArray ohne;
    for (const Klassentaenze &k : w.taenzeJeKlasse) {
        if (!bekannterBegriff(q(k.turnierart)))
            continue;
        QJsonObject y{{"turnierart", q(k.turnierart)}, {"taenze_entfallen", tanzliste(k.ohne, eigen)}};
        if (k.anzahl > 0)
            y["anzahl_taenze"] = k.anzahl; // so viele der übrigen Tänze
        if (!k.klasse.empty() && bekannterBegriff(q(k.klasse)))
            y["startklasse"] = q(k.klasse);
        if (!k.startgruppe.empty() && bekannterBegriff(q(k.startgruppe)))
            y["startgruppe"] = q(k.startgruppe);
        ohne.append(y);
    }
    return ohne;
}

// Regeln eines Verbands; leer, wenn er die Wettbewerbsart nicht kennt.
QJsonObject verbandsregeln(const Regelwerk &r, Verband verband, const QString &art)
{
    if (r.fehlt)
        return {{"fehlt", "Das Regelwerk dieser Veranstaltung ist nicht geladen. Turniere dieses Verbands lassen sich nicht vorschlagen."}};
    const bool eigen = r.eigen();
    QJsonObject x{{"regelwerk", eigen ? QStringLiteral("eigene Regeldatei; Bezeichnungen, die nur dort stehen, fehlen hier") : q(r.anzeigename)}};
    if (art.isEmpty()) {
        QStringList alle;
        for (const Wettbewerbsart &w : r.wettbewerbsarten)
            alle << q(w.name);
        x["wettbewerbsarten"] = felder(alle);
        return x;
    }
    const Wettbewerbsart *w = r.wettbewerbsart(art.toStdString());
    if (!w || !bekannterBegriff(art))
        return {};
    x["wettbewerbsart"] = art;
    x["turnierformen"] = turnierformen(*w, eigen);
    x["startgruppen"] = felder(namen(w->startgruppen));
    x["startklassen"] = felder(namen(w->startklassen));
    if (const QJsonObject klassen = klassenJeGruppe(*w); !klassen.isEmpty())
        x["startklassen_je_gruppe"] = klassen;
    x["turnierarten"] = turnierarten(*w, eigen);
    if (const QJsonArray ohne = wenigerTaenze(*w, eigen); !ohne.isEmpty())
        x["weniger_taenze"] = ohne;
    if (verband == Verband::DTV && art == QLatin1String("Einzel") && !eigen) {
        x["fundstellen"] = QJsonObject{{"startklassen_je_gruppe", "TSO F I 2.1"}, {"weniger_taenze", "TSO F I 3.2"}};
        x["klasse_e"] = "Je Turnier ein einzelner Tanz (TSO F I 3.2): unter taenze genau diesen nennen. Fehlt er in der Ausschreibung, unter offene_fragen fragen.";
    }
    return x;
}

} // namespace

QJsonObject vorbereitungRegeln(const Veranstaltung &v, const QString &verband, const QString &art)
{
    QJsonObject o;
    for (const Verband b : {Verband::DTV, Verband::WDSF}) {
        const QString kennung = QString::fromLatin1(verbandKennung(b));
        if (!verband.isEmpty() && verband != kennung)
            continue;
        if (const QJsonObject x = verbandsregeln(regelnDerVeranstaltung(v, b), b, art); !x.isEmpty())
            o[kennung] = x;
    }
    if (o.isEmpty())
        o["hinweis"] = "Diese Wettbewerbsart kennt das geltende Regelwerk nicht. Ohne wettbewerbsart kommt die Liste.";
    return o;
}

namespace {

// Titel freier Blöcke sind Freitext; hinaus gehen nur die, die das Programm selbst anbietet.
QString blockOhneFreitext(const QString &t)
{
    static const QStringList bekannt = {QStringLiteral("Pause"), QStringLiteral("Umziehpause"), QStringLiteral("Ehrung"), QStringLiteral("Eintanzen"), QStringLiteral("Show"), QStringLiteral("Eigener Block")};
    return bekannt.contains(t) ? t : kWeg;
}

QString gemeldet(const Turnier &t)
{
    const auto n = t.meldungen.size();
    return n < 6 ? QStringLiteral("weniger als 6") : QString::number(n); // auch bei keiner: Sonst hieße „lässt sich nicht einplanen“ genau eine
}

} // namespace

Veranstaltung ohnePersonen(const Veranstaltung &v)
{
    Veranstaltung o = v;
    o.starter.clear();
    o.wertungsrichter.clear();
    for (Turnier &t : o.turniere) {
        t.wertungsrichterIds.clear();
        const std::size_t gemeldet = t.meldungen.size(), startend = nummernErsteRunde(t, t.ablauf.schritt > Ablaufschritt::Checkin).size();
        std::size_t zahl = gemeldet;
        if (gemeldet < 2 || (rechnetMitErwarteten(t) && gemeldet < 6))
            zahl = 0;
        else if (std::min(gemeldet, startend) < 6)
            zahl = 6;
        if (!t.runden.empty() && zahl >= 6 && std::min(gemeldet, startend) >= 6) { // die Runden bleiben, ihre Nummern auch; nur die Personen gehen
            for (std::size_t i = 0; i < t.meldungen.size(); ++i)
                t.meldungen[i].starterId = -(t.id * 1000 + static_cast<int>(i) + 1);
            continue;
        }
        t.runden.clear();
        t.meldungen.assign(zahl, Meldung{});
        for (std::size_t i = 0; i < zahl; ++i) {
            t.meldungen[i].starterId = -(t.id * 1000 + static_cast<int>(i) + 1);
            t.meldungen[i].startnummer = static_cast<int>(i) + 1;
            t.meldungen[i].anwesenheit = Anwesenheit::Anwesend;
        }
    }
    return o;
}

namespace {

QJsonArray flaechenstand(const Veranstaltung &v)
{
    QJsonArray flaechen;
    for (const Flaeche &f : v.flaechen) {
        QJsonObject x{{"kennung", bezug(f.id)}, {"platz_in_der_liste", flaechen.size() + 1}};
        if (f.laenge > 0) {
            x["laenge"] = f.laenge;
            x["breite"] = f.breite;
        }
        if (f.maxPaare > 0)
            x["max_paare"] = f.maxPaare;
        flaechen.append(x);
    }
    return flaechen;
}

const char *planstand(const Veranstaltung &v, const Turnier &t)
{
    if (eingeplant(v.zeitplan, t.id))
        return "steht schon im Zeitplan";
    if (unberuehrbar(t))
        return "nicht möglich: ausgelost, läuft oder beendet";
    if (fuehrendesTurnier(v, t))
        return "nicht möglich: wird in einem anderen mitgetanzt";
    if (t.meldungen.size() < 2 && t.erwartetePaare < 2)
        return "lässt sich einplanen, ohne Meldungen vorläufig mit der kürzesten Rundenfolge; genauer wird es, wenn der Anwender beim Turnier „Erwartete Paare“ einträgt";
    return "lässt sich einplanen";
}

QJsonArray turnierliste(const Veranstaltung &v)
{
    QJsonArray turniere;
    for (const Turnier &t : v.turniere) {
        QJsonObject x{{"kennung", bezug(t.id)},
                      {"nummer", turniere.size() + 1},
                      {"turnier", turnierOhneTitel(t)},
                      {"meldungen", gemeldet(t)},
                      {"zeitplan", planstand(v, t)}};
        if (istTag(q(t.datum)))
            x["datum"] = q(t.datum);
        if (istUhrzeit(q(t.uhrzeit)))
            x["beginn"] = q(t.uhrzeit);
        if (t.flaecheId)
            x["flaeche"] = bezug(t.flaecheId);
        if (t.erwartetePaare)
            x["erwartete_paare"] = t.erwartetePaare;
        turniere.append(x);
    }
    return turniere;
}

void setzeZeiten(QJsonObject &x, const Vorbereitungszeile &z)
{
    if (z.beginn.empty())
        return;
    x["von"] = uhr(z.beginn);
    x["bis"] = uhr(z.ende);
}

QJsonArray planliste(const Veranstaltung &v)
{
    QJsonArray plan;
    const Zeitplanrechnung r = berechneZeitplan(ohnePersonen(v));
    for (const Zeitplantag &t : v.zeitplan.tage) {
        if (t.positionen.empty() || !istTag(q(t.tag)))
            continue;
        QJsonArray l;
        for (const Vorbereitungszeile &z : zeilen(v, t, r, [](int) { return true; })) {
            QJsonObject x = z.wo.isEmpty() ? QJsonObject{{"block", blockOhneFreitext(z.titel)}} : QJsonObject{{"turnier", z.wo}};
            setzeZeiten(x, z);
            l.append(x);
        }
        QJsonObject x{{"tag", q(t.tag)}, {"eintraege", l}};
        if (t.flaecheId)
            x["flaeche"] = bezug(t.flaecheId);
        if (const QString e = uhr(endeDes(t, r)); !e.isEmpty())
            x["ende"] = e;
        plan.append(x);
    }
    return plan;
}

} // namespace

QJsonObject vorbereitungStand(const Veranstaltung &v)
{
    QJsonObject o{{"flaechen", flaechenstand(v)}, {"turniere", turnierliste(v)}, {"zeitplan", planliste(v)}, {"aus_der_esv", v.esv.veranstaltung != 0}};
    if (istTag(q(v.datumVon)))
        o["von"] = q(v.datumVon);
    else
        o["datum_fehlt"] = "Die Veranstaltung hat noch kein Datum. Der Anwender trägt es unter „Veranstaltung“ ein.";
    if (istTag(q(v.datumBis)))
        o["bis"] = q(v.datumBis);
    if (!v.flaechen.empty())
        o["hinweis"] = "Kürzel von Flächen, eigene Titel und Namen von Blöcken zeigt Tanzturnier nicht. Meint der Anwender eine bestimmte Fläche, nach dem Platz in der Liste fragen.";
    return o;
}

namespace {

QJsonObject ergebnistag(const Vorbereitungstag &t)
{
    QJsonArray l;
    for (const Vorbereitungszeile &z : t.zeilen) {
        QJsonObject x = z.wo.isEmpty() ? QJsonObject{{"block", z.titel}} : QJsonObject{{"turnier", z.wo}, {"runden", z.runden}};
        if (z.erwartet) // sonst ist es bei wenigen Meldungen die Zahl aus ohnePersonen; Meldungen nennt vorbereitung_stand
            x["paare"] = z.paare;
        setzeZeiten(x, z);
        l.append(x);
    }
    QJsonObject x{{"tag", t.tag}, {"eintraege", l}};
    if (!t.flaechenbezug.isEmpty())
        x["flaeche"] = t.flaechenbezug;
    if (!t.ende.empty())
        x["ende"] = uhr(t.ende);
    if (t.ergaenzt)
        x["angehaengt"] = true;
    return x;
}

QJsonArray befundliste(const Vorbereitungsprobe &p, Vorbereitungsbefund::Art art)
{
    QJsonArray l;
    for (const Vorbereitungsbefund &b : p.befunde) {
        if (b.nurMensch || b.art != art)
            continue;
        QJsonObject x{{"text", b.assistent.isEmpty() ? b.text : b.assistent}};
        if (!b.wo.isEmpty())
            x["wo"] = b.wo;
        if (!b.fundstelle.isEmpty())
            x["fundstelle"] = b.fundstelle;
        l.append(x);
    }
    return l;
}

} // namespace

QJsonObject vorbereitungErgebnis(const Vorbereitungsprobe &p)
{
    using Art = Vorbereitungsbefund::Art;
    QJsonArray tage;
    for (const Vorbereitungstag &t : p.tage)
        tage.append(ergebnistag(t));
    QJsonObject o{{"neue_turniere", p.neueTurniere.size()}, {"neue_flaechen", p.neueFlaechen.size()}, {"zeitplan", tage}};
    for (const auto &[art, feld] : {std::pair{Art::Verstoss, QLatin1String("verstoesse")}, {Art::Unklar, QLatin1String("unklar")}, {Art::Hinweis, QLatin1String("hinweise")}})
        if (const QJsonArray l = befundliste(p, art); !l.isEmpty())
            o[feld] = l;
    return o;
}

// --- Übernehmen und Rückgängig ----------------------------------------------------------

namespace {

std::string jetztText() { return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(); }

// Die Einträge mit diesen Kennungen, wie sie in der Datei stehen.
QJsonArray mitKennung(const QJsonArray &a, const QList<int> &ids)
{
    QJsonArray l;
    for (const QJsonValue &x : a)
        if (ids.contains(x["id"].toInt()))
            l.append(x);
    return l;
}
QJsonArray positionen(const QJsonObject &v)
{
    QJsonArray l;
    for (const QJsonValue &t : v["zeitplan"]["tage"].toArray())
        for (const QJsonValue &p : t["positionen"].toArray())
            l.append(p);
    return l;
}
QList<int> kennungen(const QJsonArray &a)
{
    QList<int> l;
    for (const QJsonValue &x : a)
        l << x["id"].toInt();
    return l;
}

bool nein(QString *fehler, const QString &grund)
{
    if (fehler)
        *fehler = grund;
    return false;
}

void nimmTeile(Veranstaltung &v, Veranstaltung &&kopie)
{
    v.flaechen = std::move(kopie.flaechen);
    v.turniere = std::move(kopie.turniere);
    v.zeitplan = std::move(kopie.zeitplan);
    v.assistentProtokoll = std::move(kopie.assistentProtokoll);
}

// Warum sich das Übernommene nicht mehr zurücknehmen lässt: Es ist nicht mehr, wie es dazukam. Leer = alles wie damals.
QString zugangGeaendert(const Veranstaltung &v, const Vorbereitungszugang &z, const QJsonObject &zugang)
{
    const QJsonObject jetzt = nachJson(v);
    if (const QJsonArray da = mitKennung(jetzt["turniere"].toArray(), z.turniere); da != zugang["turniere"].toArray()) {
        for (const QJsonValue &t : zugang["turniere"].toArray())
            if (!da.contains(t)) {
                const QString wer = turnierwer(v, t["id"].toInt());
                return wer.isEmpty() ? tr("Ein übernommenes Turnier wurde seither gelöscht.") : tr("„%1“ wurde seit dem Übernehmen bearbeitet.").arg(wer);
            }
        return tr("Die Turnierliste wurde seit dem Übernehmen umgestellt.");
    }
    // Die Reihenfolge im Plan darf sich geändert haben, der Inhalt der Blöcke nicht.
    const QJsonArray plan = mitKennung(positionen(jetzt), z.positionen);
    for (const QJsonValue &a : zugang["positionen"].toArray())
        if (!plan.contains(a))
            return tr("Der Zeitplan wurde seit dem Übernehmen bearbeitet.");
    if (mitKennung(jetzt["flaechen"].toArray(), z.flaechen) != zugang["flaechen"].toArray())
        return tr("Eine übernommene Fläche wurde seither bearbeitet.");
    return {};
}

// Anderes, das inzwischen an den übernommenen Turnieren und Flächen hängt. Leer = nichts.
QString zugangGebraucht(const Veranstaltung &v, const Vorbereitungszugang &z)
{
    for (const Turnier &t : v.turniere) {
        if (z.turniere.contains(t.id))
            continue;
        if (z.flaechen.contains(t.flaecheId))
            return tr("„%1“ findet auf einer der übernommenen Flächen statt.").arg(turnierwer(v, t.id));
        for (const int id : t.kombination.mitTurnierIds)
            if (z.turniere.contains(id))
                return tr("„%1“ ist mit einem der übernommenen Turniere kombiniert.").arg(turnierwer(v, t.id));
    }
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &y : t.positionen)
            if (!z.positionen.contains(y.id) && (z.turniere.contains(y.turnierId) || z.flaechen.contains(t.flaecheId)))
                return tr("Der Zeitplan wurde seit dem Übernehmen bearbeitet.");
    return {};
}

// Nimmt die Positionen heraus. Ein Tag, der erst durch den Vorschlag entstand, geht mit; ein leerer von vorher bleibt mit seinem Beginn.
void raeumePlan(std::vector<Zeitplantag> &tage, const QList<int> &positionen, const QJsonArray &leer)
{
    for (Zeitplantag &t : tage) {
        if (std::none_of(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &y) { return positionen.contains(y.id); }))
            continue;
        std::erase_if(t.positionen, [&](const Zeitplanposition &y) { return positionen.contains(y.id); });
        if (!t.positionen.empty())
            continue;
        const auto da = std::find_if(leer.begin(), leer.end(), [&](const QJsonValue &y) { return y["tag"].toString() == q(t.tag) && y["flaeche"].toInt() == t.flaecheId; });
        if (da == leer.end())
            t.tag.clear(); // gleich weg
        else
            t.beginn = da->toObject()["beginn"].toString().toStdString();
    }
    std::erase_if(tage, [](const Zeitplantag &t) { return t.tag.empty() && t.positionen.empty(); });
}

} // namespace

QJsonObject zugangAus(const Vorbereitungsprobe &p)
{
    const QJsonObject neu = nachJson(p.danach);
    return {{"flaechen", mitKennung(neu["flaechen"].toArray(), p.neueFlaechen)},
            {"turniere", mitKennung(neu["turniere"].toArray(), p.neueTurniere)},
            {"positionen", mitKennung(positionen(neu), p.neuePositionen)},
            {"leere_tage", p.leereTage}};
}

bool uebernimmVorbereitung(Veranstaltung &v, Vorbereitungsvorschlag &x, QString *fehler)
{
    if (x.stand != Vorbereitungsvorschlag::Stand::Offen)
        return nein(fehler, tr("Der Vorschlag ist schon übernommen."));
    Vorbereitungsprobe p = pruefeVorbereitung(v, x.inhalt, jetztText());
    if (p.formfehler) {
        Flugschreiber::vermerke(QStringLiteral("Vorschlag %1 abgelehnt: %2 Angaben passen nicht").arg(x.kennung).arg(p.fehler.size()));
        return nein(fehler, tr("Der Vorschlag passt nicht mehr zum Regelwerk oder zu den Turnieren dieser Veranstaltung. Bitten Sie den Assistenten um einen neuen."));
    }
    if (!p.fehler.isEmpty())
        return nein(fehler, tr("Die Veranstaltung hat sich seit dem Vorschlag geändert. Übernommen wurde nichts.") + QStringLiteral("\n\n") + p.fehler.join(QLatin1Char('\n')));
    Veranstaltung &kopie = p.danach;
    QStringList was;
    if (!p.neueTurniere.isEmpty())
        was << QStringLiteral("Turniere: %1").arg(p.neueTurniere.size());
    if (!p.neueFlaechen.isEmpty())
        was << QStringLiteral("Flächen: %1").arg(p.neueFlaechen.size());
    if (!p.neuePositionen.isEmpty())
        was << QStringLiteral("Zeitplan ergänzt");
    if (was.isEmpty())
        return nein(fehler, tr("Der Vorschlag enthält nichts, was sich übernehmen ließe."));
    kopie.assistentProtokoll.push_back({jetztText(), "Vorbereitung", "übernommen", was.join(QStringLiteral(", ")).toStdString()});
    if (const QString feld = gesperrteVorbereitung(v, kopie); !feld.isEmpty()) {
        Flugschreiber::vermerke(QStringLiteral("FEHLER Sperre des Assistenten: %1").arg(feld));
        return nein(fehler, tr("Der Vorschlag würde gesperrte Angaben ändern und wurde nicht übernommen."));
    }
    x.zugang = zugangAus(p);
    x.stand = Vorbereitungsvorschlag::Stand::Uebernommen;
    nimmTeile(v, std::move(kopie));
    return true;
}

bool nimmVorbereitungZurueck(Veranstaltung &v, const Vorbereitungsvorschlag &x, QString *fehler)
{
    const Vorbereitungszugang z{kennungen(x.zugang["flaechen"].toArray()), kennungen(x.zugang["turniere"].toArray()), kennungen(x.zugang["positionen"].toArray())};
    if (z.flaechen.isEmpty() && z.turniere.isEmpty() && z.positionen.isEmpty())
        return nein(fehler, tr("Hier ist nichts rückgängig zu machen."));
    QString grund = zugangGeaendert(v, z, x.zugang);
    if (grund.isEmpty())
        grund = zugangGebraucht(v, z);
    if (!grund.isEmpty())
        return nein(fehler, grund + QLatin1Char(' ') + tr("Damit diese Arbeit nicht verloren geht, löschen Sie bei Bedarf selbst, was Sie nicht brauchen."));

    Veranstaltung kopie = v;
    raeumePlan(kopie.zeitplan.tage, z.positionen, x.zugang["leere_tage"].toArray());
    std::erase_if(kopie.turniere, [&](const Turnier &t) { return z.turniere.contains(t.id); });
    std::erase_if(kopie.flaechen, [&](const Flaeche &t) { return z.flaechen.contains(t.id); });
    kopie.assistentProtokoll.push_back({jetztText(), "Vorbereitung", "zurückgenommen", QStringLiteral("Turniere: %1, Flächen: %2").arg(z.turniere.size()).arg(z.flaechen.size()).toStdString()});
    if (const QString feld = gesperrteVorbereitung(v, kopie, &z); !feld.isEmpty()) {
        Flugschreiber::vermerke(QStringLiteral("FEHLER Sperre des Assistenten: %1").arg(feld));
        return nein(fehler, tr("Das lässt sich nicht rückgängig machen."));
    }
    nimmTeile(v, std::move(kopie));
    return true;
}

} // namespace tz
